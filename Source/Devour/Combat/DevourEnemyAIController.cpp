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
	StateEndTime = GetWorld()->GetTimeSeconds() + Duration;
}

bool ADevourEnemyAIController::NotifyStaggered(float Duration, bool bHeavy)
{
	ADevourEnemy* Enemy = Cast<ADevourEnemy>(GetPawn());
	if (!Enemy || Enemy->IsPassive() || State == EDevourAIState::Dead || State == EDevourAIState::Stagger)
	{
		return true;
	}

	if (State == EDevourAIState::Attack || State == EDevourAIState::Lunge)
	{
		// light hits don't break a swing or a lunge windup, and the react anim would fake it
		if (!bHeavy)
		{
			return false;
		}
		if (UDevourMeleeComponent* Melee = Enemy->GetMelee())
		{
			Melee->CancelAttack();
		}
		if (State == EDevourAIState::Lunge)
		{
			Enemy->CancelLunge();
		}
	}

	StopMovement();
	SetState(EDevourAIState::Stagger, Duration);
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

	// stagger and recover just wait out their timers
	if (State == EDevourAIState::Stagger)
	{
		if (Now >= StateEndTime)
		{
			SetState(EDevourAIState::Chase);
		}
		return;
	}
	if (State == EDevourAIState::Attack)
	{
		if (!Melee->IsAttacking())
		{
			SetState(EDevourAIState::Recover, RecoverDelay);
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

	// sphere sits Range out front with Radius, half the radius leaves margin so swings connect
	const float AttackReach = Melee->Attack.Range + Melee->Attack.Radius * 0.5f;
	if (Dist <= AttackReach)
	{
		StopMovement();
		const FVector ToTarget = Target->GetActorLocation() - Enemy->GetActorLocation();
		Enemy->SetActorRotation(FRotator(0.0f, ToTarget.Rotation().Yaw, 0.0f));
		// attacker cap full, wait here facing them until a slot frees up
		if (!HasAttackSlot(Enemy))
		{
			return;
		}

		bool bStarted;
		if (Enemy->HasSpecial() && Now >= NextSpecialTime)
		{
			bStarted = Melee->TryAttackWith(Enemy->BuildSpecialAttack());
			if (bStarted)
			{
				NextSpecialTime = Now + Enemy->GetSpecialCooldown();
			}
		}
		else
		{
			bStarted = Melee->TryAttack();
		}
		if (bStarted)
		{
			SetState(EDevourAIState::Attack);
		}
		return;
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
		const EPathFollowingRequestResult::Type Result = MoveToActor(Target, AttackReach * 0.7f);
		if (Result == EPathFollowingRequestResult::Failed && !bWarnedNoPath)
		{
			bWarnedNoPath = true;
			// positions let us tell if one side is off the navmesh (compare against the green area)
			UE_LOG(LogDevour, Warning, TEXT("%s can't path to the player. enemy at %s, player at %s. is there a navmesh bounds volume covering both, with the navmesh built in the play world?"),
				*GetNameSafe(Enemy), *Enemy->GetActorLocation().ToCompactString(), *Target->GetActorLocation().ToCompactString());
		}
	}
}
