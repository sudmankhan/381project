#include "DevourBossAIController.h"
#include "DevourBoss.h"
#include "DevourHealthComponent.h"
#include "NavigationSystem.h"
#include "Navigation/CrowdFollowingComponent.h"
#include "Navigation/PathFollowingComponent.h"
#include "Kismet/GameplayStatics.h"

ADevourBossAIController::ADevourBossAIController()
{
	// the arena is closed, so once the player is inside the boss never needs to give up or wait to notice them
	AggroRange = 6000.0f;
	LoseRange = 12000.0f;

	// one big body with moves of its own, no ring and no crowd steering
	bSurround = false;
	if (UCrowdFollowingComponent* Crowd = Cast<UCrowdFollowingComponent>(GetPathFollowingComponent()))
	{
		Crowd->SetCrowdSimulationState(ECrowdSimulationState::Disabled);
	}
}

void ADevourBossAIController::OnChaseBlocked(ADevourEnemy* Enemy, APawn* Target, bool bNoPath)
{
	UNavigationSystemV1* Nav = FNavigationSystem::GetCurrent<UNavigationSystemV1>(GetWorld());
	const FVector Here = Enemy->GetActorLocation();
	FNavLocation Goal;

	if (Nav && bNoPath)
	{
		// the player is somewhere the boss can't path to. stand at the closest valid point to them
		if (Nav->ProjectPointToNavigation(Target->GetActorLocation(), Goal, FVector(1500.0f, 1500.0f, 800.0f)))
		{
			MoveToLocation(Goal.Location, 80.0f);
			return;
		}
	}
	else if (Nav && Nav->GetRandomReachablePointInRadius(Here, 700.0f, Goal))
	{
		// stuck on a wall the navmesh doesn't carry. a sidestep to somewhere reachable, the next repath routes from there
		MoveToLocation(Goal.Location, 80.0f);
		return;
	}

	// no navmesh data to lean on, walk straight at the player
	const FVector Dir = (Target->GetActorLocation() - Here).GetSafeNormal2D();
	Enemy->AddMovementInput(Dir, 1.0f);
}

void ADevourBossAIController::Think()
{
	ADevourBoss* Boss = Cast<ADevourBoss>(GetPawn());
	if (Boss && !Boss->GetHealth()->IsDead())
	{
		// the spin is the one move that travels: keep driving at the player while it whirls
		if (Boss->IsSpinning())
		{
			APawn* Target = UGameplayStatics::GetPlayerPawn(this, 0);
			if (Target && GetMoveStatus() != EPathFollowingStatus::Moving
				&& MoveToActor(Target, 10.0f) == EPathFollowingRequestResult::Failed)
			{
				OnChaseBlocked(Boss, Target, true);
			}
			return;
		}

		// any other pattern owns the boss until it ends, no walking off mid slam
		if (Boss->IsPatternActive())
		{
			StopMovement();
			return;
		}

		// patterns only start from the chase, the base controller still does idle and aggro
		if (GetState() == EDevourAIState::Chase)
		{
			const APawn* Target = UGameplayStatics::GetPlayerPawn(this, 0);
			const UDevourHealthComponent* TargetHealth = Target ? Target->FindComponentByClass<UDevourHealthComponent>() : nullptr;
			if (Target && !(TargetHealth && TargetHealth->IsDead()))
			{
				const float Dist = FVector::Dist2D(Boss->GetActorLocation(), Target->GetActorLocation());
				if (Boss->TryStartPattern(Dist))
				{
					StopMovement();
					return;
				}
			}
		}
	}
	Super::Think();
}
