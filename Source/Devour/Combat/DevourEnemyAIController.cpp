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
#include "NavigationSystem.h"
#include "Navigation/CrowdFollowingComponent.h"

namespace
{
	// rings around the player. only the inner one is inside every class's reach, the rest wait behind it
	constexpr int32 NumRings = 3;
	constexpr float RingRadius[NumRings] = { 135.0f, 250.0f, 365.0f };
	constexpr int32 RingSpots[NumRings] = { 9, 15, 22 };
	// further out than this everyone just runs at the player
	constexpr float SurroundRange = 700.0f;

	void SplitSpot(int32 Spot, int32& Ring, int32& Index)
	{
		Ring = 0;
		while (Ring < NumRings - 1 && Spot >= RingSpots[Ring])
		{
			Spot -= RingSpots[Ring++];
		}
		Index = Spot;
	}

	// offset per ring so the back row looks through the gaps
	float SpotAngle(int32 Ring, int32 Index)
	{
		return 360.0f * Index / RingSpots[Ring] + 13.0f * Ring;
	}
}

ADevourEnemyAIController::ADevourEnemyAIController(const FObjectInitializer& ObjectInitializer)
	// detour crowd, so mobs steer around each other instead of shoving into one pile
	: Super(ObjectInitializer.SetDefaultSubobjectClass<UCrowdFollowingComponent>(TEXT("PathFollowingComponent")))
{
	PrimaryActorTick.bCanEverTick = false;

	if (UCrowdFollowingComponent* Crowd = Cast<UCrowdFollowingComponent>(GetPathFollowingComponent()))
	{
		Crowd->SetCrowdSeparation(true, false);
		Crowd->SetCrowdSeparationWeight(2.0f, false);
		Crowd->SetCrowdAvoidanceQuality(ECrowdAvoidanceQuality::Good, false);
		Crowd->SetCrowdCollisionQueryRange(400.0f, false);
	}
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
	// same for the walk to a spot, time spent swinging isn't being stuck
	NextSpotCheck = GetWorld()->GetTimeSeconds() + 1.2;
	LastSpotPos = GetPawn() ? GetPawn()->GetActorLocation() : FVector::ZeroVector;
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
		if (D >= BestDist)
		{
			continue;
		}
		// nothing to cover through a wall or cell bars, and holding that spot would plug the doorway.
		// with no navmesh at all the raycast can't say, so let it through
		FVector Hit;
		const UNavigationSystemV1* Nav = FNavigationSystem::GetCurrent<UNavigationSystemV1>(GetWorld());
		if (Nav && Nav->GetDefaultNavDataInstance()
			&& UNavigationSystemV1::NavigationRaycast(GetWorld(), Other->GetActorLocation(), Target->GetActorLocation(), Hit))
		{
			continue;
		}
		BestDist = D;
		Ally = Other;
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

bool ADevourEnemyAIController::FindRingPoint(const FVector& Center, float AngleDeg, float Radius, FVector& OutPoint) const
{
	const UNavigationSystemV1* Nav = FNavigationSystem::GetCurrent<UNavigationSystemV1>(GetWorld());
	FNavLocation Point;
	const FVector Wanted = Center + FRotator(0.0f, AngleDeg, 0.0f).Vector() * Radius;
	if (!Nav || !Nav->ProjectPointToNavigation(Wanted, Point, FVector(30.0f, 30.0f, 200.0f)))
	{
		return false;
	}
	FVector Hit;
	if (UNavigationSystemV1::NavigationRaycast(GetWorld(), Center, Point.Location, Hit))
	{
		return false;
	}
	OutPoint = Point.Location;
	return true;
}

bool ADevourEnemyAIController::ClaimSpot(const ADevourEnemy* Enemy, const AActor* Target, FVector& OutSpot)
{
	const UNavigationSystemV1* Nav = FNavigationSystem::GetCurrent<UNavigationSystemV1>(GetWorld());
	// from the floor under the player, they may be mid jump or roll
	FNavLocation Center;
	if (!Nav || !Nav->ProjectPointToNavigation(Target->GetActorLocation(), Center, FVector(100.0f, 100.0f, 300.0f)))
	{
		return false;
	}

	// elites have to be able to get to the front, so a regular's spot counts as free to them
	const bool bElite = Enemy->GetTier() == EDevourEnemyTier::Elite;
	TSet<int32> Taken;
	for (TActorIterator<ADevourEnemyAIController> It(GetWorld()); It; ++It)
	{
		const ADevourEnemy* Other = Cast<ADevourEnemy>(It->GetPawn());
		if (*It != this && It->Spot != INDEX_NONE && Other
			&& (!bElite || Other->GetTier() == EDevourEnemyTier::Elite))
		{
			Taken.Add(It->Spot);
		}
	}

	int32 Ring = NumRings;
	int32 Index = 0;
	if (Spot != INDEX_NONE)
	{
		SplitSpot(Spot, Ring, Index);
		if (Taken.Contains(Spot) || !FindRingPoint(Center.Location, SpotAngle(Ring, Index), RingRadius[Ring], OutSpot))
		{
			Spot = INDEX_NONE;
			Ring = NumRings;
		}
	}

	// only look further in than what we have, so nobody shuffles sideways for nothing
	const FVector Here = Enemy->GetActorLocation();
	const bool bSkipping = GetWorld()->GetTimeSeconds() < SkipSpotUntil;
	TArray<TPair<float, int32>> Options;
	int32 Candidate = 0;
	for (int32 r = 0; r < NumRings; ++r)
	{
		for (int32 i = 0; i < RingSpots[r]; ++i, ++Candidate)
		{
			if (r >= Ring || Taken.Contains(Candidate) || (bSkipping && Candidate == SkippedSpot))
			{
				continue;
			}
			const FVector Pos = Center.Location + FRotator(0.0f, SpotAngle(r, i), 0.0f).Vector() * RingRadius[r];
			// inner rings first however far round they are, that's what closes the circle
			Options.Emplace(r * 10000.0f + FVector::Dist2D(Here, Pos), Candidate);
		}
	}
	Options.Sort([](const TPair<float, int32>& A, const TPair<float, int32>& B) { return A.Key < B.Key; });
	for (const TPair<float, int32>& Option : Options)
	{
		int32 r, i;
		SplitSpot(Option.Value, r, i);
		FVector Point;
		if (FindRingPoint(Center.Location, SpotAngle(r, i), RingRadius[r], Point))
		{
			Spot = Option.Value;
			OutSpot = Point;
			break;
		}
	}
	return Spot != INDEX_NONE;
}

bool ADevourEnemyAIController::Surround(ADevourEnemy* Enemy, const AActor* Target)
{
	const double Now = GetWorld()->GetTimeSeconds();
	if (Now < NextSpotTime)
	{
		return Spot != INDEX_NONE;
	}
	NextSpotTime = Now + 0.25;

	const int32 OldSpot = Spot;
	FVector Goal;
	if (!ClaimSpot(Enemy, Target, Goal))
	{
		return false;
	}

	const FVector Here = Enemy->GetActorLocation();
	const bool bThere = FVector::Dist2D(Here, Goal) < 50.0f;

	// a spot we haven't got any closer to in a while is blocked, try another
	if (Spot != OldSpot || bThere)
	{
		NextSpotCheck = Now + 1.2;
		LastSpotPos = Here;
	}
	else if (Now >= NextSpotCheck)
	{
		if (FVector::Dist2D(Here, LastSpotPos) < 40.0f)
		{
			SkippedSpot = Spot;
			SkipSpotUntil = Now + 3.0;
			Spot = INDEX_NONE;
			return false;
		}
		NextSpotCheck = Now + 1.2;
		LastSpotPos = Here;
	}

	if (bThere)
	{
		StopMovement();
		const FVector ToTarget = Target->GetActorLocation() - Here;
		Enemy->SetActorRotation(FRotator(0.0f, ToTarget.Rotation().Yaw, 0.0f));
		return true;
	}

	// a spot on the far side means going round, not through the player
	const FVector Center = Target->GetActorLocation();
	const float Bearing = (Here - Center).Rotation().Yaw;
	const float Turn = FMath::FindDeltaAngleDegrees(Bearing, (Goal - Center).Rotation().Yaw);
	FVector Waypoint;
	if (FMath::Abs(Turn) > 70.0f && FVector::Dist2D(Here, Center) < 450.0f
		&& FindRingPoint(Center, Bearing + FMath::Sign(Turn) * 55.0f, FMath::Max(FVector::Dist2D(Goal, Center), 220.0f), Waypoint))
	{
		Goal = Waypoint;
	}

	// no stop on overlap, or they settle a body width short and the ring closes up
	MoveToLocation(Goal, 15.0f, false);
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
	Spot = INDEX_NONE;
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
		Spot = INDEX_NONE;
		return;
	}

	const float Dist = FVector::Dist2D(Enemy->GetActorLocation(), Target->GetActorLocation());

	if (State == EDevourAIState::Idle)
	{
		if (Dist > AggroRange && !Enemy->IsHunting())
		{
			return;
		}
		SetState(EDevourAIState::Chase);
		// the body is slimmed after possession, tell the crowd
		if (const UCrowdFollowingComponent* Crowd = Cast<UCrowdFollowingComponent>(GetPathFollowingComponent()))
		{
			Crowd->UpdateCrowdAgentParams();
		}
	}

	// chase
	if (Dist > LoseRange && !Enemy->IsHunting())
	{
		StopMovement();
		Spot = INDEX_NONE;
		SetState(EDevourAIState::Idle);
		return;
	}

	// range gate: a swing only begins from inside the reach. once begun it is committed to where it was aimed,
	// so rolling through it or leaving the marker both dodge it
	const float AttackReach = Enemy->GetAutoReach();
	const bool bSpecialReady = Enemy->HasSpecial() && Now >= NextSpecialTime;
	const bool bInSpecialRange = bSpecialReady && Dist <= Enemy->GetSpecialReach();
	const bool bInReach = bInSpecialRange || Dist <= AttackReach;
	// with the attacker cap full or the auto still cooling they fall through and take up a place instead of freezing here
	if (bInReach && (bInSpecialRange || Now >= NextAutoTime) && HasAttackSlot(Enemy))
	{
		StopMovement();
		const FVector ToTarget = Target->GetActorLocation() - Enemy->GetActorLocation();
		Enemy->SetActorRotation(FRotator(0.0f, ToTarget.Rotation().Yaw, 0.0f));

		bool bStarted = false;
		if (bInSpecialRange)
		{
			// aberration: it keeps charging at where it was aimed even if the player leaves
			bStarted = Melee->TryAttackWith(Enemy->BuildSpecialAttack());
			if (bStarted)
			{
				NextSpecialTime = Now + Enemy->GetSpecialCooldown();
				NextAutoTime = FMath::Max(NextAutoTime, Now + Enemy->GetAutoInterval());
				bRestAfterSwing = true;
			}
		}
		else if (Now >= NextAutoTime)
		{
			bStarted = Melee->TryAttackWith(Enemy->BuildAutoAttack());
			if (bStarted)
			{
				NextAutoTime = Now + Enemy->GetAutoInterval();
			}
		}
		if (bStarted)
		{
			SetState(EDevourAIState::Attack);
			return;
		}
	}

	// bulwarks cover their allies instead of rushing in: stand between the player and the nearest ally, shield toward the player
	if (!bInReach && Enemy->IsBulwark())
	{
		FVector Cover;
		if (FindCoverPosition(Enemy, Target, Cover))
		{
			Spot = INDEX_NONE;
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

	if (bSurround && Dist <= SurroundRange && Surround(Enemy, Target))
	{
		return;
	}
	Spot = INDEX_NONE;

	// nowhere to spread to (no navmesh, or every place is taken): hold and face them
	if (bInReach)
	{
		StopMovement();
		const FVector ToTarget = Target->GetActorLocation() - Enemy->GetActorLocation();
		Enemy->SetActorRotation(FRotator(0.0f, ToTarget.Rotation().Yaw, 0.0f));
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
