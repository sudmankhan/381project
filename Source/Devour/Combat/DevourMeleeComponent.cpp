#include "DevourMeleeComponent.h"
#include "DevourHealthComponent.h"
#include "Engine/World.h"
#include "Engine/OverlapResult.h"
#include "GameFramework/Character.h"
#include "GameFramework/DamageType.h"
#include "Kismet/GameplayStatics.h"
#include "DrawDebugHelpers.h"

UDevourMeleeComponent::UDevourMeleeComponent()
{
	PrimaryComponentTick.bCanEverTick = false;
}

bool UDevourMeleeComponent::TryAttack()
{
	AActor* Owner = GetOwner();
	UWorld* World = GetWorld();
	if (!Owner || !World || bIsAttacking)
	{
		return false;
	}

	if (const UDevourHealthComponent* Health = Owner->FindComponentByClass<UDevourHealthComponent>())
	{
		if (Health->IsDead())
		{
			return false;
		}
	}

	bIsAttacking = true;
	OnAttackStarted.Broadcast();

	if (Attack.Montage)
	{
		if (ACharacter* Character = Cast<ACharacter>(Owner))
		{
			Character->PlayAnimMontage(Attack.Montage);
		}
	}

	FTimerManager& Timers = World->GetTimerManager();
	if (Attack.WindupTime > 0.0f)
	{
		Timers.SetTimer(HitTimer, this, &UDevourMeleeComponent::ResolveHit, Attack.WindupTime, false);
	}
	else
	{
		ResolveHit();
	}

	return true;
}

void UDevourMeleeComponent::ResolveHit()
{
	AActor* Owner = GetOwner();
	UWorld* World = GetWorld();
	if (!Owner || !World)
	{
		return;
	}

	// died mid windup, swing whiffs
	const UDevourHealthComponent* OwnerHealth = Owner->FindComponentByClass<UDevourHealthComponent>();
	const bool bOwnerAlive = !OwnerHealth || !OwnerHealth->IsDead();

	if (bOwnerAlive)
	{
		const FVector Forward = Owner->GetActorForwardVector();
		const FVector Center = Owner->GetActorLocation() + Forward * Attack.Range;

		FCollisionQueryParams Params(SCENE_QUERY_STAT(DevourMelee), false, Owner);
		TArray<FOverlapResult> Overlaps;
		World->OverlapMultiByObjectType(Overlaps, Center, FQuat::Identity,
			FCollisionObjectQueryParams(ECC_Pawn), FCollisionShape::MakeSphere(Attack.Radius), Params);

		// one actor can show up multiple times (capsule + mesh)
		TSet<AActor*> Hit;
		for (const FOverlapResult& Overlap : Overlaps)
		{
			AActor* Target = Overlap.GetActor();
			if (!Target || Hit.Contains(Target))
			{
				continue;
			}
			Hit.Add(Target);

			UGameplayStatics::ApplyDamage(Target, Attack.Damage, Owner->GetInstigatorController(), Owner, UDamageType::StaticClass());

			// don't launch the dying, ragdoll takes over
			const UDevourHealthComponent* TargetHealth = Target->FindComponentByClass<UDevourHealthComponent>();
			const bool bTargetDead = TargetHealth && TargetHealth->IsDead();
			if (ACharacter* TargetCharacter = Cast<ACharacter>(Target); TargetCharacter && !bTargetDead && Attack.KnockbackImpulse > 0.0f)
			{
				const FVector Away = (Target->GetActorLocation() - Owner->GetActorLocation()).GetSafeNormal2D();
				TargetCharacter->LaunchCharacter(Away * Attack.KnockbackImpulse + FVector(0.0f, 0.0f, Attack.KnockbackImpulse * 0.25f), true, true);
			}

			OnAttackHit.Broadcast(Target, Target->GetActorLocation());
		}

#if ENABLE_DRAW_DEBUG
		if (bDebugDraw)
		{
			DrawDebugSphere(World, Center, Attack.Radius, 16, Hit.Num() > 0 ? FColor::Red : FColor::Yellow, false, 0.5f);
		}
#endif
	}

	World->GetTimerManager().SetTimer(RecoveryTimer, this, &UDevourMeleeComponent::EndAttack, FMath::Max(Attack.RecoveryTime, KINDA_SMALL_NUMBER), false);
}

void UDevourMeleeComponent::EndAttack()
{
	bIsAttacking = false;
}

void UDevourMeleeComponent::EndPlay(const EEndPlayReason::Type EndPlayReason)
{
	if (UWorld* World = GetWorld())
	{
		World->GetTimerManager().ClearTimer(HitTimer);
		World->GetTimerManager().ClearTimer(RecoveryTimer);
	}
	Super::EndPlay(EndPlayReason);
}
