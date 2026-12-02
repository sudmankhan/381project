#include "DevourEnemyAnimComponent.h"
#include "Audio/DevourAudio.h"
#include "Animation/AnimSequence.h"
#include "Components/SkeletalMeshComponent.h"
#include "GameFramework/Character.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "Kismet/GameplayStatics.h"
#include "Sound/SoundBase.h"
#include "TimerManager.h"

UDevourEnemyAnimComponent::UDevourEnemyAnimComponent()
{
	PrimaryComponentTick.bCanEverTick = false;
}

USkeletalMeshComponent* UDevourEnemyAnimComponent::GetMesh() const
{
	const ACharacter* Owner = Cast<ACharacter>(GetOwner());
	return Owner ? Owner->GetMesh() : nullptr;
}

void UDevourEnemyAnimComponent::Init(const FDevourEnemyAnimSet& InSet)
{
	Set = InSet;
	USkeletalMeshComponent* Mesh = GetMesh();
	UWorld* World = GetWorld();
	if (!Set.IsUsed() || !Mesh || !World)
	{
		return;
	}

	bActive = true;
	// single node mode ignores the anim blueprint, which was built for the mannequin
	Mesh->SetAnimationMode(EAnimationMode::AnimationSingleNode);
	Current = Set.Idle;
	Mesh->PlayAnimation(Set.Idle, true);

	World->GetTimerManager().SetTimer(LocomotionTimer, this, &UDevourEnemyAnimComponent::UpdateLocomotion, 0.1f, true);
	if (Set.IdleSound)
	{
		// first one a little late so a whole wave doesn't open with a chorus
		World->GetTimerManager().SetTimer(IdleSoundTimer, this, &UDevourEnemyAnimComponent::IdleSoundTick,
			FMath::FRandRange(Set.IdleSoundGap.X, Set.IdleSoundGap.Y), false);
	}
}

void UDevourEnemyAnimComponent::EndPlay(const EEndPlayReason::Type EndPlayReason)
{
	if (const UWorld* World = GetWorld())
	{
		FTimerManager& Timers = World->GetTimerManager();
		Timers.ClearTimer(LocomotionTimer);
		Timers.ClearTimer(ActionTimer);
		Timers.ClearTimer(IdleSoundTimer);
	}
	Super::EndPlay(EndPlayReason);
}

void UDevourEnemyAnimComponent::UpdateLocomotion()
{
	USkeletalMeshComponent* Mesh = GetMesh();
	const ACharacter* Owner = Cast<ACharacter>(GetOwner());
	if (!bActive || bDead || bInAction || !Mesh || !Owner)
	{
		return;
	}

	const float Speed = Owner->GetVelocity().Size2D();
	const bool bMoving = Speed > 20.0f && Set.Move;
	UAnimSequence* Wanted = bMoving ? Set.Move.Get() : Set.Idle.Get();
	if (Current.Get() != Wanted)
	{
		Current = Wanted;
		Mesh->PlayAnimation(Wanted, true);
	}
	// scale the stride to the walk speed so feet roughly match the ground
	Mesh->SetPlayRate(bMoving ? FMath::Clamp(Speed / Set.MoveReferenceSpeed, 0.5f, 2.0f) : 1.0f);
}

void UDevourEnemyAnimComponent::PlayAction(UAnimSequence* Clip, float Duration)
{
	USkeletalMeshComponent* Mesh = GetMesh();
	UWorld* World = GetWorld();
	if (!bActive || bDead || !Clip || !Mesh || !World)
	{
		return;
	}

	bInAction = true;
	Current = Clip;
	Mesh->PlayAnimation(Clip, false);
	const float Length = Clip->GetPlayLength();
	// duration of 0 plays at normal speed
	Mesh->SetPlayRate(Duration > 0.0f && Length > 0.0f ? FMath::Clamp(Length / Duration, 0.4f, 3.0f) : 1.0f);
	const float Hold = Duration > 0.0f ? Duration : Length;
	World->GetTimerManager().SetTimer(ActionTimer, this, &UDevourEnemyAnimComponent::ActionDone, FMath::Max(Hold, 0.05f), false);
}

void UDevourEnemyAnimComponent::ActionDone()
{
	bInAction = false;
	// next locomotion tick picks idle or move, but don't wait for it
	UpdateLocomotion();
}

void UDevourEnemyAnimComponent::PlayAttack(float Duration)
{
	if (!bActive || Set.Attacks.IsEmpty())
	{
		return;
	}
	PlaySound(Set.AttackSound);
	PlayAction(Set.Attacks[FMath::RandRange(0, Set.Attacks.Num() - 1)], Duration);
}

void UDevourEnemyAnimComponent::PlayHit(bool bHeavy)
{
	if (!bActive)
	{
		return;
	}
	UAnimSequence* Clip = bHeavy && Set.HitHeavy ? Set.HitHeavy.Get() : Set.HitLight.Get();
	PlayAction(Clip, 0.0f);
}

void UDevourEnemyAnimComponent::PlayBlock()
{
	PlaySound(Set.BlockSound);
}

bool UDevourEnemyAnimComponent::PlayDeath()
{
	USkeletalMeshComponent* Mesh = GetMesh();
	if (!bActive || bDead)
	{
		return false;
	}
	bDead = true;
	if (UWorld* World = GetWorld())
	{
		FTimerManager& Timers = World->GetTimerManager();
		Timers.ClearTimer(LocomotionTimer);
		Timers.ClearTimer(ActionTimer);
		Timers.ClearTimer(IdleSoundTimer);
	}
	PlaySound(Set.DeathSound);
	if (Set.Death && Mesh)
	{
		Mesh->SetPlayRate(1.0f);
		Mesh->PlayAnimation(Set.Death, false);
		return true;
	}
	return false;
}

void UDevourEnemyAnimComponent::IdleSoundTick()
{
	UWorld* World = GetWorld();
	if (!World || bDead)
	{
		return;
	}
	PlaySound(Set.IdleSound);
	World->GetTimerManager().SetTimer(IdleSoundTimer, this, &UDevourEnemyAnimComponent::IdleSoundTick,
		FMath::FRandRange(Set.IdleSoundGap.X, Set.IdleSoundGap.Y), false);
}

void UDevourEnemyAnimComponent::PlaySound(USoundBase* Sound) const
{
	if (Sound && GetOwner())
	{
		DevourAudio::PlaySfxAtLocation(this, Sound, GetOwner()->GetActorLocation());
	}
}
