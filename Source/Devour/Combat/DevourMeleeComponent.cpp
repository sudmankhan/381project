#include "DevourMeleeComponent.h"
#include "DevourHealthComponent.h"
#include "AnimNotify_DevourHit.h"
#include "DevourEnemy.h"
#include "Animation/AnimMontage.h"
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
	return TryAttackWith(Attack);
}

bool UDevourMeleeComponent::TryAttackWith(const FDevourMeleeAttack& InAttack, bool bAberration)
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

	// snapshot so a one-off (aberration) swing doesn't touch the form's numbers
	ActiveAttack = InAttack;
	bActiveAberration = bAberration;
	bIsAttacking = true;
	bHitResolved = false;
	bNotifyDriven = false;
	OnAttackStarted.Broadcast();

	FTimerManager& Timers = World->GetTimerManager();

	if (ActiveAttack.Montage)
	{
		if (ACharacter* Character = Cast<ACharacter>(Owner))
		{
			const float Rate = ActiveAttack.PlayRate * AttackSpeedMultiplier;
			const float Duration = Character->PlayAnimMontage(ActiveAttack.Montage, Rate);

			// notify lands the hit, we only lock until the clip is done
			if (Duration > 0.0f && HasHitNotify(ActiveAttack.Montage))
			{
				bNotifyDriven = true;
				// playanimmontage returns the unscaled clip length
				Timers.SetTimer(RecoveryTimer, this, &UDevourMeleeComponent::EndAttack, Duration / Rate + ActiveAttack.RecoveryTime / AttackSpeedMultiplier, false);
				return true;
			}
		}
	}

	if (ActiveAttack.WindupTime > 0.0f)
	{
		Timers.SetTimer(HitTimer, this, &UDevourMeleeComponent::ResolveHit, ActiveAttack.WindupTime / AttackSpeedMultiplier, false);
	}
	else
	{
		ResolveHit();
	}

	return true;
}

bool UDevourMeleeComponent::HasHitNotify(const UAnimMontage* Montage)
{
	for (const FAnimNotifyEvent& Event : Montage->Notifies)
	{
		if (Event.Notify && Event.Notify->IsA<UAnimNotify_DevourHit>())
		{
			return true;
		}
	}
	return false;
}

float UDevourMeleeComponent::GetSwingTime() const
{
	if (Attack.Montage && HasHitNotify(Attack.Montage))
	{
		return Attack.Montage->GetPlayLength() / FMath::Max(Attack.PlayRate * AttackSpeedMultiplier, 0.01f) + Attack.RecoveryTime / AttackSpeedMultiplier;
	}
	return (Attack.WindupTime + Attack.RecoveryTime) / AttackSpeedMultiplier;
}

void UDevourMeleeComponent::SetRangeMultiplier(float Multiplier)
{
	RangeMultiplier = FMath::Max(Multiplier, 0.1f);
}

void UDevourMeleeComponent::SetAttackSpeedMultiplier(float Multiplier)
{
	// zero would divide the timers
	AttackSpeedMultiplier = FMath::Max(Multiplier, 0.1f);
}

void UDevourMeleeComponent::ResolveHit()
{
	AActor* Owner = GetOwner();
	UWorld* World = GetWorld();
	if (!Owner || !World || !bIsAttacking || bHitResolved)
	{
		return;
	}
	bHitResolved = true;

	// died mid windup, swing whiffs
	const UDevourHealthComponent* OwnerHealth = Owner->FindComponentByClass<UDevourHealthComponent>();
	const bool bOwnerAlive = !OwnerHealth || !OwnerHealth->IsDead();

	if (bOwnerAlive)
	{
		const FVector Forward = Owner->GetActorForwardVector();
		// the cleave swing already carries its own reach, don't stack the buff on it
		const float Reach = ActiveAttack.Range * (bActiveAberration ? 1.0f : RangeMultiplier);
		const FVector Center = Owner->GetActorLocation() + Forward * Reach;

		FCollisionQueryParams Params(SCENE_QUERY_STAT(DevourMelee), false, Owner);
		TArray<FOverlapResult> Overlaps;
		World->OverlapMultiByObjectType(Overlaps, Center, FQuat::Identity,
			FCollisionObjectQueryParams(ECC_Pawn), FCollisionShape::MakeSphere(ActiveAttack.Radius), Params);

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

			// enemies don't hurt each other
			if (Owner->IsA<ADevourEnemy>() && Target->IsA<ADevourEnemy>())
			{
				continue;
			}

			UGameplayStatics::ApplyDamage(Target, ActiveAttack.Damage, Owner->GetInstigatorController(), Owner, UDamageType::StaticClass());

			// don't launch the dying, ragdoll takes over
			const UDevourHealthComponent* TargetHealth = Target->FindComponentByClass<UDevourHealthComponent>();
			const bool bTargetDead = TargetHealth && TargetHealth->IsDead();
			if (ACharacter* TargetCharacter = Cast<ACharacter>(Target); TargetCharacter && !bTargetDead && ActiveAttack.KnockbackImpulse > 0.0f)
			{
				const FVector Away = (Target->GetActorLocation() - Owner->GetActorLocation()).GetSafeNormal2D();
				TargetCharacter->LaunchCharacter(Away * ActiveAttack.KnockbackImpulse + FVector(0.0f, 0.0f, ActiveAttack.KnockbackImpulse * 0.25f), true, true);
			}

			OnAttackHit.Broadcast(Target, Target->GetActorLocation());
		}

#if ENABLE_DRAW_DEBUG
		// aberration swings always show their sphere, in a different color so they're easy to tell apart
		if (bDebugDraw || bActiveAberration)
		{
			const FColor Color = bActiveAberration ? (Hit.Num() > 0 ? FColor::Magenta : FColor::Purple) : (Hit.Num() > 0 ? FColor::Red : FColor::Yellow);
			DrawDebugSphere(World, Center, ActiveAttack.Radius, 24, Color, false, 0.75f, 0, bActiveAberration ? 3.0f : 1.0f);
		}
#endif

		OnSwingResolved.Broadcast(Hit.Num(), bActiveAberration);
	}

	// notify path already scheduled the unlock in TryAttack
	if (!bNotifyDriven)
	{
		World->GetTimerManager().SetTimer(RecoveryTimer, this, &UDevourMeleeComponent::EndAttack, FMath::Max(ActiveAttack.RecoveryTime / AttackSpeedMultiplier, KINDA_SMALL_NUMBER), false);
	}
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
