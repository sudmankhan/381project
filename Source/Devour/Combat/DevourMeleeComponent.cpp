#include "DevourMeleeComponent.h"
#include "DevourHealthComponent.h"
#include "AnimNotify_DevourHit.h"
#include "DevourEnemy.h"
#include "Audio/DevourAudio.h"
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
	if (ActiveComboLink)
	{
		if (ACharacter* Character = Cast<ACharacter>(GetOwner())) Character->StopAnimMontage(ActiveComboLink);
	}
	ActiveComboLink = nullptr;
	bIsLinkingCombo = false;
	NextComboAttack = 0;
	ComboExpiresAt = 0.0;
	bComboInputQueued = false;
	bComboTransitionOpen = false;
	if (UWorld* World = GetWorld())
	{
		World->GetTimerManager().ClearTimer(ComboTransitionTimer);
		World->GetTimerManager().ClearTimer(ComboLinkTimer);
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
	CommittedTarget.Reset();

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
	SwingStartedAt = World->GetTimeSeconds();
	CommittedOrigin = Owner->GetActorLocation();
	CommittedForward = Owner->GetActorForwardVector();
	bActiveAberration = bAberration;
	bIsAttacking = true;
	bHitResolved = false;
	bNotifyDriven = false;
	bComboTransitionOpen = false;

	// the swing sound. aberrations and the boss have their own, enemies whoosh when the hit lands, so only plain player swings play here
	if (!bAberration)
	{
		switch (DevourAudio::Classify(Owner))
		{
		case DevourAudio::EKind::Player:
			// the last hit of the combo is the heavy one
			DevourAudio::PlayFrom(Owner, ComboAttacks.Num() > 1 && NextComboAttack >= ComboAttacks.Num() - 1 ? DevourAudio::ESound::PlayerSwingHeavy : DevourAudio::ESound::PlayerSwing);
			break;
		default:
			break;
		}
	}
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
					const float AttackLength = ActiveAttack.AttackAnimationLength > 0.0f
						? FMath::Min(ActiveAttack.AttackAnimationLength, Duration) : Duration;
					Timers.SetTimer(ComboTransitionTimer, this, &UDevourMeleeComponent::OpenComboTransition,
						FMath::Max(AttackLength / Rate * FMath::Clamp(ComboTransitionFraction, 0.1f, 1.0f), KINDA_SMALL_NUMBER), false);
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

bool UDevourMeleeComponent::TryAttackWithTarget(const FDevourMeleeAttack& InAttack, AActor* Target, bool bAberration)
{
	// a swing already running keeps its own target
	if (bIsAttacking)
	{
		return false;
	}
	CommittedTarget = Target;
	if (!TryAttackWith(InAttack, bAberration))
	{
		CommittedTarget.Reset();
		return false;
	}
	return true;
}

void UDevourMeleeComponent::DrawHitShape(const FDevourMeleeAttack& InAttack, const FColor& Color, float Duration) const
{
#if ENABLE_DRAW_DEBUG
	const AActor* Owner = GetOwner();
	if (!Owner || !GetWorld())
	{
		return;
	}
	const FVector Forward = Owner->GetActorForwardVector();
	if (InAttack.Shape == EDevourHitShape::Box)
	{
		DrawDebugBox(GetWorld(), Owner->GetActorLocation() + Forward * InAttack.BoxLength * RangeMultiplier * 0.5f,
			FVector(InAttack.BoxLength * RangeMultiplier * 0.5f, InAttack.BoxWidth * 0.5f, 60.0f), Forward.ToOrientationQuat(), Color, false, Duration, 0, 2.0f);
	}
	else
	{
		DrawDebugSphere(GetWorld(), Owner->GetActorLocation() + Forward * InAttack.Range * RangeMultiplier, InAttack.Radius, 24, Color, false, Duration, 0, 2.0f);
	}
#endif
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
		const bool bComboSwing = !ComboAttacks.IsEmpty() && (!bIsAttacking || !bActiveAberration);
		const float MontageLength = DisplayAttack.Montage->GetPlayLength();
		const float AnimationLength = bComboSwing && DisplayAttack.AttackAnimationLength > 0.0f
			? FMath::Min(DisplayAttack.AttackAnimationLength, MontageLength) : MontageLength;
		const float ClipTime = AnimationLength / FMath::Max(DisplayAttack.PlayRate * AttackSpeedMultiplier, 0.01f);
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
		// committed swings use the pose from when they began, the rest read it now
		const FVector Origin = ActiveAttack.bCommitAim ? CommittedOrigin : Owner->GetActorLocation();
		const FVector Forward = ActiveAttack.bCommitAim ? CommittedForward : Owner->GetActorForwardVector();

		TArray<AActor*> Targets;
		FVector Center = Origin;
		if (ActiveAttack.bUndodgeable)
		{
			// range was checked when the swing began. it lands on that target wherever they ended up
			if (AActor* Locked = CommittedTarget.Get())
			{
				const UDevourHealthComponent* LockedHealth = Locked->FindComponentByClass<UDevourHealthComponent>();
				if (!LockedHealth || !LockedHealth->IsDead())
				{
					Targets.Add(Locked);
				}
			}
		}
		else
		{
			FCollisionQueryParams Params(SCENE_QUERY_STAT(DevourMelee), false, Owner);
			TArray<FOverlapResult> Overlaps;
			if (ActiveAttack.Shape == EDevourHitShape::Box)
			{
				const float Length = ActiveAttack.BoxLength * (bActiveAberration ? 1.0f : RangeMultiplier);
				Center = Origin + Forward * Length * 0.5f;
				World->OverlapMultiByObjectType(Overlaps, Center, Forward.ToOrientationQuat(), FCollisionObjectQueryParams(ECC_Pawn),
					FCollisionShape::MakeBox(FVector(Length * 0.5f, ActiveAttack.BoxWidth * 0.5f, 100.0f)), Params);
			}
			else
			{
				// the cleave swing already carries its own reach, don't stack the buff on it
				const float Reach = ActiveAttack.Range * (bActiveAberration ? 1.0f : RangeMultiplier);
				Center = Origin + Forward * Reach;
				World->OverlapMultiByObjectType(Overlaps, Center, FQuat::Identity,
					FCollisionObjectQueryParams(ECC_Pawn), FCollisionShape::MakeSphere(ActiveAttack.Radius), Params);
			}

			// one actor can show up multiple times (capsule + mesh)
			for (const FOverlapResult& Overlap : Overlaps)
			{
				if (AActor* Candidate = Overlap.GetActor())
				{
					Targets.AddUnique(Candidate);
				}
			}

			// nearest first so a capped swing takes the front of the line
			Targets.Sort([&Origin](const AActor& A, const AActor& B)
			{
				return FVector::DistSquared2D(A.GetActorLocation(), Origin) < FVector::DistSquared2D(B.GetActorLocation(), Origin);
			});
		}

		const bool bOwnerIsEnemy = Owner->IsA<ADevourEnemy>();
		const DevourAudio::EKind OwnerKind = DevourAudio::Classify(Owner);
		// a plain enemy swing whooshes whether or not it connects. the boss has its own sounds
		if (OwnerKind == DevourAudio::EKind::Enemy)
		{
			DevourAudio::PlayFrom(Owner, DevourAudio::ESound::EnemySwing);
		}
		int32 HitCount = 0;
		for (AActor* Target : Targets)
		{
			if (ActiveAttack.MaxTargets > 0 && HitCount >= ActiveAttack.MaxTargets)
			{
				break;
			}
			// enemies don't hurt each other
			if (bOwnerIsEnemy && Target->IsA<ADevourEnemy>())
			{
				continue;
			}
			++HitCount;

			const TSubclassOf<UDamageType> DamageClass = ActiveAttack.bUndodgeable ? TSubclassOf<UDamageType>(UDevourUndodgeableDamage::StaticClass()) : TSubclassOf<UDamageType>(UDamageType::StaticClass());
			UGameplayStatics::ApplyDamage(Target, (ActiveAttack.Damage + FlatDamageBonus) * DamageMultiplier, Owner->GetInstigatorController(), Owner, DamageClass);

			// the impact, heard from the target. aberration hits land heavier
			if (OwnerKind == DevourAudio::EKind::Player || OwnerKind == DevourAudio::EKind::Enemy)
			{
				const bool bHeavy = OwnerKind == DevourAudio::EKind::Player && bActiveAberration;
				DevourAudio::PlayFrom(Target, bHeavy ? DevourAudio::ESound::HitHeavy : DevourAudio::ESound::HitFlesh);
			}

			// only bulwark sources carry an impulse. don't launch the dying, ragdoll takes over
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
		// aberration swings always show their volume, in a different color so they're easy to tell apart
		if ((bDebugDraw || bActiveAberration) && !ActiveAttack.bUndodgeable)
		{
			const FColor Color = bActiveAberration ? (HitCount > 0 ? FColor::Magenta : FColor::Purple) : (HitCount > 0 ? FColor::Red : FColor::Yellow);
			if (ActiveAttack.Shape == EDevourHitShape::Box)
			{
				DrawDebugBox(World, Center, FVector(ActiveAttack.BoxLength * 0.5f, ActiveAttack.BoxWidth * 0.5f, 100.0f), Forward.ToOrientationQuat(), Color, false, 0.75f, 0, bActiveAberration ? 3.0f : 1.0f);
			}
			else
			{
				DrawDebugSphere(World, Center, ActiveAttack.Radius, 24, Color, false, 0.75f, 0, bActiveAberration ? 3.0f : 1.0f);
			}
		}
#endif

		OnSwingResolved.Broadcast(HitCount, bActiveAberration);
	}
	CommittedTarget.Reset();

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
	if (!bIsAttacking || !bComboInputQueued || !bComboTransitionOpen || !bHitResolved || bActiveAberration || bIsLinkingCombo)
	{
		return;
	}
	UWorld* World = GetWorld();
	World->GetTimerManager().ClearTimer(HitTimer);
	World->GetTimerManager().ClearTimer(RecoveryTimer);
	World->GetTimerManager().ClearTimer(ComboTransitionTimer);
	bComboInputQueued = false;
	const float LinkWindow = ActiveAttack.AttackAnimationLength * ComboTransitionFraction
		/ FMath::Max(ActiveAttack.PlayRate * AttackSpeedMultiplier, 0.01f);
	// A late click after the return-to-idle has begun should not rewind the pose
	// to the earlier connector entry point.
	if (ActiveAttack.ComboLinkMontage && World->GetTimeSeconds() - SwingStartedAt <= LinkWindow + 0.12f / AttackSpeedMultiplier)
	{
		if (ACharacter* Character = Cast<ACharacter>(GetOwner()))
		{
			// This replaces the abrupt mirrored-side/loop jump, not an extra attack.
			const float Duration = Character->PlayAnimMontage(ActiveAttack.ComboLinkMontage, AttackSpeedMultiplier);
			if (Duration > 0.0f)
			{
				ActiveComboLink = ActiveAttack.ComboLinkMontage;
				bIsLinkingCombo = true;
				World->GetTimerManager().SetTimer(ComboLinkTimer, this, &UDevourMeleeComponent::FinishComboLink,
					Duration / AttackSpeedMultiplier, false);
				return;
			}
		}
	}
	// Other pairs still blend directly into the next swing.
	bIsAttacking = false;
	ComboExpiresAt = World->GetTimeSeconds() + ComboResetTime;
	TryAttack();
}

void UDevourMeleeComponent::FinishComboLink()
{
	const bool bQueueFollowingSwing = bComboInputQueued;
	bComboInputQueued = false;
	bIsLinkingCombo = false;
	ActiveComboLink = nullptr;
	bIsAttacking = false;
	ComboExpiresAt = GetWorld()->GetTimeSeconds() + ComboResetTime;
	// The first queued click already committed this next attack. Further clicks
	// during the connector retain the usual one-swing input buffer.
	if (TryAttack() && bQueueFollowingSwing) bComboInputQueued = true;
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
		World->GetTimerManager().ClearTimer(ComboLinkTimer);
	}
	Super::EndPlay(EndPlayReason);
}
