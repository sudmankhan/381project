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
	UWorld* World = GetWorld();
	if (!World)
	{
		return false;
	}
	if (bIsAttacking)
	{
		if (!ComboAttacks.IsEmpty() && !bActiveAberration)
		{
			bComboInputQueued = true;
			TryAdvanceCombo();
			return true;
		}
		return false;
	}
	if (ComboAttacks.IsEmpty())
	{
		return TryAttackWith(Attack);
	}
	if (World->GetTimeSeconds() > ComboExpiresAt)
	{
		NextComboAttack = 0;
	}
	if (!TryAttackWith(ComboAttacks[NextComboAttack]))
	{
		return false;
	}
	NextComboAttack = (NextComboAttack + 1) % ComboAttacks.Num();
	return true;
}

void UDevourMeleeComponent::BeginPlay()
{
	Super::BeginPlay();
	if (UDevourHealthComponent* Health = GetOwner()->FindComponentByClass<UDevourHealthComponent>())
	{
		Health->OnDeath.AddDynamic(this, &UDevourMeleeComponent::HandleOwnerDeath);
	}
}

void UDevourMeleeComponent::ConfigureCombo(const TArray<FDevourMeleeAttack>& Attacks)
{
	ComboAttacks = Attacks;
	ResetCombo();
}

void UDevourMeleeComponent::ResetCombo()
{
	NextComboAttack = 0;
	ComboExpiresAt = 0.0;
	bComboInputQueued = false;
	bComboTransitionOpen = false;
	if (UWorld* World = GetWorld())
	{
		World->GetTimerManager().ClearTimer(ComboTransitionTimer);
	}
}

void UDevourMeleeComponent::HandleOwnerDeath(UDevourHealthComponent* HealthComp, AActor* Killer)
{
	ResetCombo();
	bIsAttacking = false;
	GetWorld()->GetTimerManager().ClearTimer(HitTimer);
	GetWorld()->GetTimerManager().ClearTimer(RecoveryTimer);
}

bool UDevourMeleeComponent::CancelAttack()
{
	UWorld* World = GetWorld();
	if (!World || !bIsAttacking)
	{
		return false;
	}

	// a stale hit timer would still land damage mid stagger
	FTimerManager& Timers = World->GetTimerManager();
	Timers.ClearTimer(HitTimer);
	Timers.ClearTimer(RecoveryTimer);
	ResetCombo();
	bIsAttacking = false;
	bHitResolved = true;

	if (ActiveAttack.Montage)
	{
		if (ACharacter* Character = Cast<ACharacter>(GetOwner()))
		{
			Character->StopAnimMontage(ActiveAttack.Montage);
		}
	}
	OnAttackCancelled.Broadcast();
	return true;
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
	if (bAberration)
	{
		ResetCombo();
	}
	ActiveAttack = InAttack;
	bActiveAberration = bAberration;
	bIsAttacking = true;
	bHitResolved = false;
	bNotifyDriven = false;
	bComboTransitionOpen = false;
	OnAttackStarted.Broadcast();

	FTimerManager& Timers = World->GetTimerManager();

	if (ActiveAttack.Montage)
	{
		if (ACharacter* Character = Cast<ACharacter>(Owner))
		{
			const float Rate = FMath::Max(ActiveAttack.PlayRate * AttackSpeedMultiplier, 0.01f);
			const float Duration = Character->PlayAnimMontage(ActiveAttack.Montage, Rate);

			// notify lands the hit, we only lock until the clip is done
			if (Duration > 0.0f)
			{
				bNotifyDriven = HasHitNotify(ActiveAttack.Montage);
				// playanimmontage returns the unscaled clip length
				Timers.SetTimer(RecoveryTimer, this, &UDevourMeleeComponent::EndAttack, Duration / Rate + ActiveAttack.RecoveryTime / AttackSpeedMultiplier, false);
				if (!ComboAttacks.IsEmpty() && !bAberration)
				{
					Timers.SetTimer(ComboTransitionTimer, this, &UDevourMeleeComponent::OpenComboTransition,
						FMath::Max(Duration / Rate * FMath::Clamp(ComboTransitionFraction, 0.1f, 1.0f), KINDA_SMALL_NUMBER), false);
				}
				if (!bNotifyDriven)
				{
					const float HitDelay = FMath::Clamp(ActiveAttack.WindupTime / AttackSpeedMultiplier, KINDA_SMALL_NUMBER, Duration / Rate);
					Timers.SetTimer(HitTimer, this, &UDevourMeleeComponent::ResolveHit, HitDelay, false);
				}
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
	// Dynamic montages retain their sequence's notifies on the sequence itself.
	for (const FSlotAnimationTrack& Track : Montage->SlotAnimTracks)
	{
		for (const FAnimSegment& Segment : Track.AnimTrack.AnimSegments)
		{
			if (const UAnimSequenceBase* Sequence = Segment.GetAnimReference())
			{
				for (const FAnimNotifyEvent& Event : Sequence->Notifies)
				{
					if (Event.Notify && Event.Notify->IsA<UAnimNotify_DevourHit>())
					{
						return true;
					}
				}
			}
		}
	}
	return false;
}

float UDevourMeleeComponent::GetSwingTime() const
{
	const FDevourMeleeAttack& DisplayAttack = bIsAttacking ? ActiveAttack :
		(ComboAttacks.IsValidIndex(NextComboAttack) ? ComboAttacks[NextComboAttack] : Attack);
	if (DisplayAttack.Montage)
	{
		const float ClipTime = DisplayAttack.Montage->GetPlayLength() / FMath::Max(DisplayAttack.PlayRate * AttackSpeedMultiplier, 0.01f);
		const bool bComboSwing = !ComboAttacks.IsEmpty() && (!bIsAttacking || !bActiveAberration);
		return bComboSwing ? ClipTime * FMath::Clamp(ComboTransitionFraction, 0.1f, 1.0f)
			: ClipTime + DisplayAttack.RecoveryTime / AttackSpeedMultiplier;
	}
	return (DisplayAttack.WindupTime + DisplayAttack.RecoveryTime) / AttackSpeedMultiplier;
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

			UGameplayStatics::ApplyDamage(Target, (ActiveAttack.Damage + FlatDamageBonus) * DamageMultiplier, Owner->GetInstigatorController(), Owner, UDamageType::StaticClass());

			// don't launch the dying, ragdoll takes over
			const UDevourHealthComponent* TargetHealth = Target->FindComponentByClass<UDevourHealthComponent>();
			const bool bTargetDead = TargetHealth && TargetHealth->IsDead();
			if (ACharacter* TargetCharacter = Cast<ACharacter>(Target); TargetCharacter && !bTargetDead && ActiveAttack.KnockbackImpulse > 0.0f)
			{
				const FVector Away = (Target->GetActorLocation() - Owner->GetActorLocation()).GetSafeNormal2D();
				TargetCharacter->LaunchCharacter(Away * ActiveAttack.KnockbackImpulse + FVector(0.0f, 0.0f, ActiveAttack.KnockbackImpulse * KnockbackLift), true, true);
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

	// Successful montage playback already scheduled recovery for the full clip.
	if (!World->GetTimerManager().IsTimerActive(RecoveryTimer))
	{
		World->GetTimerManager().SetTimer(RecoveryTimer, this, &UDevourMeleeComponent::EndAttack, FMath::Max(ActiveAttack.RecoveryTime / AttackSpeedMultiplier, KINDA_SMALL_NUMBER), false);
	}
	TryAdvanceCombo();
}

void UDevourMeleeComponent::ResolveAnimationHit(const UAnimSequenceBase* Animation)
{
	// An outgoing montage can still emit notifies while blending into the next attack.
	if (!ActiveAttack.Montage || !Animation)
	{
		return;
	}
	if (Animation == ActiveAttack.Montage)
	{
		ResolveHit();
		return;
	}
	for (const FSlotAnimationTrack& Track : ActiveAttack.Montage->SlotAnimTracks)
	{
		for (const FAnimSegment& Segment : Track.AnimTrack.AnimSegments)
		{
			if (Segment.GetAnimReference() == Animation)
			{
				ResolveHit();
				return;
			}
		}
	}
}

void UDevourMeleeComponent::OpenComboTransition()
{
	bComboTransitionOpen = true;
	TryAdvanceCombo();
}

void UDevourMeleeComponent::TryAdvanceCombo()
{
	if (!bIsAttacking || !bComboInputQueued || !bComboTransitionOpen || !bHitResolved || bActiveAberration)
	{
		return;
	}
	// Starting the next montage blends directly from the current pose, before recovery to idle.
	UWorld* World = GetWorld();
	World->GetTimerManager().ClearTimer(HitTimer);
	World->GetTimerManager().ClearTimer(RecoveryTimer);
	World->GetTimerManager().ClearTimer(ComboTransitionTimer);
	bComboInputQueued = false;
	bIsAttacking = false;
	ComboExpiresAt = World->GetTimeSeconds() + ComboResetTime;
	TryAttack();
}

void UDevourMeleeComponent::EndAttack()
{
	GetWorld()->GetTimerManager().ClearTimer(HitTimer);
	GetWorld()->GetTimerManager().ClearTimer(ComboTransitionTimer);
	bComboTransitionOpen = false;
	bIsAttacking = false;
	ComboExpiresAt = GetWorld()->GetTimeSeconds() + ComboResetTime;
	const bool bStartNext = bComboInputQueued;
	bComboInputQueued = false;
	if (bStartNext)
	{
		TryAttack();
	}
}

void UDevourMeleeComponent::EndPlay(const EEndPlayReason::Type EndPlayReason)
{
	if (UWorld* World = GetWorld())
	{
		World->GetTimerManager().ClearTimer(HitTimer);
		World->GetTimerManager().ClearTimer(RecoveryTimer);
		World->GetTimerManager().ClearTimer(ComboTransitionTimer);
	}
	Super::EndPlay(EndPlayReason);
}
