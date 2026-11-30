#include "DevourBossAIController.h"
#include "DevourBoss.h"
#include "DevourHealthComponent.h"
#include "Kismet/GameplayStatics.h"

ADevourBossAIController::ADevourBossAIController()
{
	// the arena is closed, so once the player is inside the boss never needs to give up or wait to notice them
	AggroRange = 6000.0f;
	LoseRange = 12000.0f;
}

void ADevourBossAIController::Think()
{
	ADevourBoss* Boss = Cast<ADevourBoss>(GetPawn());
	if (Boss && !Boss->GetHealth()->IsDead())
	{
		// a pattern owns the boss until it ends, no walking off mid slam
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
