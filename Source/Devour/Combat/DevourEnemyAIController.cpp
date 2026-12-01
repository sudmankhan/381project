#include "DevourEnemyAIController.h"
#include "DevourEnemy.h"
#include "DevourHealthComponent.h"
#include "DevourMeleeComponent.h"
#include "DevourWaveDirector.h"
#include "EngineUtils.h"
#include "Engine/World.h"
#include "TimerManager.h"
#include "Kismet/GameplayStatics.h"
#include "Navigation/PathFollowingComponent.h"
#include "DrawDebugHelpers.h"
#include "Devour.h"

ADevourEnemyAIController::ADevourEnemyAIController()
{
	PrimaryActorTick.bCanEverTick = false;
}

void ADevourEnemyAIController::OnPossess(APawn* InPawn)
{
	Super::OnPossess(InPawn);

	State = EDevourAIState::Idle;
	// random start so a crowd doesn't all think on the same frame
	const float Jitter = FMath::FRandRange(0.0f, ThinkInterval);
	GetWorldTimerManager().SetTimer(ThinkTimer, this, &ADevourEnemyAIController::Think, ThinkInterval, true, Jitter);
}

void ADevourEnemyAIController::OnUnPossess()
{
	GetWorldTimerManager().ClearTimer(ThinkTimer);
	Super::OnUnPossess();
}

void ADevourEnemyAIController::SetState(EDevourAIState NewState, float Duration)
{
	State = NewState;
	// the stuck check only means something over an unbroken chase
	NextProgressCheck = 0.0;
	StateEndTime = GetWorld()->GetTimeSeconds() + Duration;
}

bool ADevourEnemyAIController::FindCoverPosition(const ADevourEnemy* Enemy, const AActor* Target, FVector& OutPosition) const
{
	// stand between the player and the closest ally that isn't a guard itself
	const ADevourEnemy* Ally = nullptr;
	float BestDist = Enemy->GetGuardAllyRange();
	for (TActorIterator<ADevourEnemy> It(GetWorld()); It; ++It)
	{
		const ADevourEnemy* Other = *It;
		if (Other == Enemy || Other->IsBulwark() || Other->IsPassive() || Other->GetHealth()->IsDead())
		{
			continue;
		}
		const float D = FVector::Dist2D(Other->GetActorLocation(), Enemy->GetActorLocation());
		if (D < BestDist)
		{
			BestDist = D;
			Ally = Other;
		}
	}
	if (!Ally)
	{
		return false;
	}
	const FVector ToPlayer = (Target->GetActorLocation() - Ally->GetActorLocation()).GetSafeNormal2D();
	OutPosition = Ally->GetActorLocation() + ToPlayer * Enemy->GetGuardCoverDistance();
	OutPosition.Z = Enemy->GetActorLocation().Z;
	return true;
}

bool ADevourEnemyAIController::HasAttackSlot(const ADevourEnemy* Enemy)
{
	// elites are the threat, the cap only holds back the crowd
	if (Enemy->GetTier() == EDevourEnemyTier::Elite)
	{
		return true;
	}

	if (!bDirectorSearched)
	{
		bDirectorSearched = true;
		for (TActorIterator<ADevourWaveDirector> It(GetWorld()); It; ++It)
		{
			Director = *It;
			break;
		}
	}
	const int32 Max = Director.IsValid() ? Director->MaxAttackers : 0;
	if (Max <= 0)
	{
		return true;
	}

	int32 Attacking = 0;
	for (TActorIterator<ADevourEnemyAIController> It(GetWorld()); It; ++It)
	{
		if (*It != this && It->GetState() == EDevourAIState::Attack)
		{
			++Attacking;
		}
	}
	return Attacking < Max;
}

void ADevourEnemyAIController::NotifyDied()
{
	GetWorldTimerManager().ClearTimer(ThinkTimer);
	StopMovement();
	State = EDevourAIState::Dead;
}

void ADevourEnemyAIController::Think()
{
	ADevourEnemy* Enemy = Cast<ADevourEnemy>(GetPawn());
	UWorld* World = GetWorld();
	if (!Enemy || !World || State == EDevourAIState::Dead || Enemy->IsPassive())
	{
		return;
	}

	const double Now = World->GetTimeSeconds();

#if ENABLE_DRAW_DEBUG
	if (bDebugAI)
	{
		const UEnum* StateEnum = StaticEnum<EDevourAIState>();
		DrawDebugString(World, Enemy->GetActorLocation() + FVector(0.0f, 0.0f, 140.0f),
			StateEnum ? StateEnum->GetNameStringByValue(static_cast<int64>(State)) : TEXT("?"), nullptr, FColor::Yellow, ThinkInterval * 1.5f);
	}
#endif

	UDevourMeleeComponent* Melee = Enemy->GetMelee();

	// nothing here is interrupted by damage: a swing or lunge always plays out, then recover waits out its timer
	if (State == EDevourAIState::Attack)
	{
		if (!Melee->IsAttacking())
		{
			float Rest = RecoverDelay;
			if (bRestAfterSwing)
			{
				// an elite spends its aberration then stands down, nothing new starts until the rest is over
				bRestAfterSwing = false;
				Rest = FMath::Max(RecoverDelay, Enemy->GetAberrationRest());
				NextAutoTime = FMath::Max(NextAutoTime, Now + Rest);
				NextSpecialTime = FMath::Max(NextSpecialTime, Now + Rest);
			}
			SetState(EDevourAIState::Recover, Rest);
		}
		return;
	}
	if (State == EDevourAIState::Recover)
	{
		if (Now >= StateEndTime)
		{
			SetState(EDevourAIState::Chase);
		}
		return;
	}
	// crouch and dash run on the enemy's timers, we just wait them out
	if (State == EDevourAIState::Lunge)
	{
		if (Now >= StateEndTime && !Enemy->IsLunging())
		{
			SetState(EDevourAIState::Chase);
		}
		return;
	}

	APawn* Target = UGameplayStatics::GetPlayerPawn(this, 0);
	const UDevourHealthComponent* TargetHealth = Target ? Target->FindComponentByClass<UDevourHealthComponent>() : nullptr;
	if (!Target || (TargetHealth && TargetHealth->IsDead()))
	{
		if (State != EDevourAIState::Idle)
		{
			StopMovement();
			SetState(EDevourAIState::Idle);
		}
		return;
	}

	const float Dist = FVector::Dist2D(Enemy->GetActorLocation(), Target->GetActorLocation());

	if (State == EDevourAIState::Idle)
	{
		if (Dist > AggroRange)
		{
			return;
		}
		SetState(EDevourAIState::Chase);
	}

	// chase
	if (Dist > LoseRange)
	{
		StopMovement();
		SetState(EDevourAIState::Idle);
		return;
	}

	// range gate: a swing only begins from inside the reach. an elite that is out of reach never hits, so kiting is fair.
	// once begun it is committed, see the melee component's undodgeable and commit flags
	const float AttackReach = Enemy->GetAutoReach();
	const bool bSpecialReady = Enemy->HasSpecial() && Now >= NextSpecialTime;
	const bool bInSpecialRange = bSpecialReady && Dist <= Enemy->GetSpecialReach();
	if (bInSpecialRange || Dist <= AttackReach)
	{
		StopMovement();
		const FVector ToTarget = Target->GetActorLocation() - Enemy->GetActorLocation();
		Enemy->SetActorRotation(FRotator(0.0f, ToTarget.Rotation().Yaw, 0.0f));
		// attacker cap full, wait here facing them until a slot frees up
		if (!HasAttackSlot(Enemy))
		{
			return;
		}

		bool bStarted = false;
		if (bInSpecialRange)
		{
			// aberration: dodgeable, but it keeps charging at where it was aimed even if the player leaves
			bStarted = Melee->TryAttackWithTarget(Enemy->BuildSpecialAttack(), Target);
			if (bStarted)
			{
				NextSpecialTime = Now + Enemy->GetSpecialCooldown();
				NextAutoTime = FMath::Max(NextAutoTime, Now + Enemy->GetAutoInterval());
				bRestAfterSwing = true;
			}
		}
		else if (Now >= NextAutoTime)
		{
			bStarted = Melee->TryAttackWithTarget(Enemy->BuildAutoAttack(), Target);
			if (bStarted)
			{
				NextAutoTime = Now + Enemy->GetAutoInterval();
			}
		}
		if (bStarted)
		{
			SetState(EDevourAIState::Attack);
		}
		return;
	}

	// bulwarks cover their allies instead of rushing in: stand between the player and the nearest ally, shield toward the player
	if (Enemy->IsBulwark())
	{
		FVector Cover;
		if (FindCoverPosition(Enemy, Target, Cover))
		{
			const FVector ToTarget = Target->GetActorLocation() - Enemy->GetActorLocation();
			if (FVector::Dist2D(Enemy->GetActorLocation(), Cover) > 90.0f)
			{
				if (GetMoveStatus() != EPathFollowingStatus::Moving || Now >= NextRepathTime)
				{
					NextRepathTime = Now + 0.4;
					MoveToLocation(Cover, 40.0f);
				}
			}
			else
			{
				// in position, hold the guard stance toward the player
				StopMovement();
				Enemy->SetActorRotation(FRotator(0.0f, ToTarget.Rotation().Yaw, 0.0f));
			}
			return;
		}
	}

	// beasts close the gap with a lunge when the player is in the sweet spot
	if (Enemy->CanLunge() && Now >= NextLungeTime && Dist >= Enemy->GetLungeRangeMin() && Dist <= Enemy->GetLungeRangeMax())
	{
		StopMovement();
		NextLungeTime = Now + Enemy->GetLungeCooldown();
		Enemy->StartLunge(Target);
		SetState(EDevourAIState::Lunge, Enemy->GetLungeTotalTime());
		return;
	}

	if (GetMoveStatus() != EPathFollowingStatus::Moving || Now >= NextRepathTime)
	{
		NextRepathTime = Now + 0.4;
		// progress check for the hook below: a chase that isn't closing in for a second is blocked
		bool bBlocked = false;
		if (Now >= NextProgressCheck)
		{
			const FVector Here = Enemy->GetActorLocation();
			bBlocked = NextProgressCheck > 0.0 && FVector::Dist2D(Here, LastProgressPos) < 40.0f;
			LastProgressPos = Here;
			NextProgressCheck = Now + 1.0;
		}
		const EPathFollowingRequestResult::Type Result = MoveToActor(Target, AttackReach * 0.7f);
		if (Result == EPathFollowingRequestResult::Failed || bBlocked)
		{
			OnChaseBlocked(Enemy, Target, Result == EPathFollowingRequestResult::Failed);
		}
		if (Result == EPathFollowingRequestResult::Failed && !bWarnedNoPath)
		{
			bWarnedNoPath = true;
			// positions let us tell if one side is off the navmesh (compare against the green area)
			UE_LOG(LogDevour, Warning, TEXT("%s can't path to the player. enemy at %s, player at %s. is there a navmesh bounds volume covering both, with the navmesh built in the play world?"),
				*GetNameSafe(Enemy), *Enemy->GetActorLocation().ToCompactString(), *Target->GetActorLocation().ToCompactString());
		}
	}
}
