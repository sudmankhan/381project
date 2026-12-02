#include "DevourHitFeedbackComponent.h"
#include "DevourCharacter.h"
#include "DevourHealthComponent.h"
#include "DevourDamageNumber.h"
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
