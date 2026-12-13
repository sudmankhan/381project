#include "DevourHitFeedbackComponent.h"
#include "DevourCharacter.h"
#include "DevourHealthComponent.h"
#include "DevourDamageNumber.h"
#include "Audio/DevourAudio.h"
#include "Components/SkeletalMeshComponent.h"
#include "Engine/World.h"
#include "GameFramework/Character.h"
#include "Materials/MaterialInterface.h"
#include "UObject/ConstructorHelpers.h"

UDevourHitFeedbackComponent::UDevourHitFeedbackComponent()
{
	PrimaryComponentTick.bCanEverTick = false;

	// made by the editor script, missing just means no flash
	static ConstructorHelpers::FObjectFinder<UMaterialInterface> FlashFinder(TEXT("/Game/Devour/Materials/M_DevourHitFlash"));
	FlashMaterial = FlashFinder.Succeeded() ? FlashFinder.Object : nullptr;
}

void UDevourHitFeedbackComponent::BeginPlay()
{
	Super::BeginPlay();

	if (AActor* Owner = GetOwner())
	{
		if (UDevourHealthComponent* Health = Owner->FindComponentByClass<UDevourHealthComponent>())
		{
			Health->OnHealthChanged.AddDynamic(this, &UDevourHitFeedbackComponent::HandleHealthChanged);
		}
	}
}

void UDevourHitFeedbackComponent::HandleHealthChanged(UDevourHealthComponent* HealthComp, float NewHealth, float Delta)
{
	// heals don't flash
	if (Delta >= 0.0f)
	{
		return;
	}

	AActor* Owner = GetOwner();
	UWorld* World = GetWorld();
	if (!Owner || !World)
	{
		return;
	}

	// the voice of the thing that was hit. the killing blow plays the death sound instead of a hurt. the boss's own
	// death is handled in the boss, so it only grunts here
	const bool bKilled = NewHealth <= 0.0f;
	switch (DevourAudio::Classify(Owner))
	{
	case DevourAudio::EKind::Player:
		DevourAudio::PlayFrom(Owner, bKilled ? DevourAudio::ESound::PlayerDeath : DevourAudio::ESound::PlayerHurt);
		break;
	case DevourAudio::EKind::Enemy:
		DevourAudio::PlayFrom(Owner, bKilled ? DevourAudio::ESound::EnemyDeath : DevourAudio::ESound::EnemyHurt);
		break;
	case DevourAudio::EKind::Boss:
		// it takes a lot of hits, a grunt on each one wears thin. random gap so it doesn't sound like a metronome
		if (!bKilled && --HitsUntilGrunt <= 0)
		{
			DevourAudio::PlayFrom(Owner, DevourAudio::ESound::BossHurt);
			HitsUntilGrunt = FMath::RandRange(3, 6);
		}
		break;
	default:
		break;
	}

	if (const ACharacter* Character = Cast<ACharacter>(Owner); Character && FlashMaterial && FlashTime > 0.0f)
	{
		const ADevourCharacter* Player = Cast<ADevourCharacter>(Character);
		if (USkeletalMeshComponent* Body = Player ? Player->GetVisualMesh() : Character->GetMesh())
		{
			Body->SetOverlayMaterial(FlashMaterial);
			// restarts if hit again mid flash
			World->GetTimerManager().SetTimer(FlashTimer, this, &UDevourHitFeedbackComponent::ClearFlash, FlashTime, false);
		}
	}

	if (bShowNumbers)
	{
		const FVector Jitter(FMath::FRandRange(-25.0f, 25.0f), FMath::FRandRange(-25.0f, 25.0f), 0.0f);
		FActorSpawnParameters Params;
		Params.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
		if (ADevourDamageNumber* Number = World->SpawnActor<ADevourDamageNumber>(Owner->GetActorLocation() + FVector(0.0f, 0.0f, 110.0f) + Jitter, FRotator::ZeroRotator, Params))
		{
			// player damage reads red, everything else white
			const APawn* Pawn = Cast<APawn>(Owner);
			Number->Init(-Delta, Pawn && Pawn->IsPlayerControlled() ? FColor(255, 70, 70) : FColor::White);
		}
	}
}

void UDevourHitFeedbackComponent::ClearFlash()
{
	if (const ACharacter* Character = Cast<ACharacter>(GetOwner()))
	{
		const ADevourCharacter* Player = Cast<ADevourCharacter>(Character);
		if (USkeletalMeshComponent* Body = Player ? Player->GetVisualMesh() : Character->GetMesh())
		{
			Body->SetOverlayMaterial(RestingOverlay);
		}
	}
}

void UDevourHitFeedbackComponent::SetRestingOverlay(UMaterialInterface* Overlay)
{
	RestingOverlay = Overlay;
	// only show it now if no flash is mid way, the flash puts it back when it ends
	if (const ACharacter* Character = Cast<ACharacter>(GetOwner()); Character && !GetWorld()->GetTimerManager().IsTimerActive(FlashTimer))
	{
		if (USkeletalMeshComponent* Body = Character->GetMesh())
		{
			Body->SetOverlayMaterial(RestingOverlay);
		}
	}
}

void UDevourHitFeedbackComponent::EndPlay(const EEndPlayReason::Type EndPlayReason)
{
	if (UWorld* World = GetWorld())
	{
		World->GetTimerManager().ClearTimer(FlashTimer);
	}
	Super::EndPlay(EndPlayReason);
}
