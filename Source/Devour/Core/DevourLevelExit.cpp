#include "DevourLevelExit.h"
#include "DevourCharacter.h"
#include "DevourGameInstance.h"
#include "Combat/DevourHealthComponent.h"
#include "Combat/DevourMeleeComponent.h"
#include "Combat/DevourWaveComponent.h"
#include "Components/BoxComponent.h"
#include "Engine/World.h"
#include "GameFramework/GameModeBase.h"
#include "Misc/PackageName.h"

ADevourLevelExit::ADevourLevelExit()
{
	PrimaryActorTick.bCanEverTick = false;
	UBoxComponent* Marker = CreateDefaultSubobject<UBoxComponent>(TEXT("ExitInteraction"));
	SetRootComponent(Marker);
	Marker->SetBoxExtent(FVector(180, 180, 140));
	Marker->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	Marker->SetGenerateOverlapEvents(false);
}

bool ADevourLevelExit::IsInRange(const ADevourCharacter* Player) const
{
	if (!IsValid(Player) || Player->GetWorld() != GetWorld() ||
		FVector::DistSquared(Player->GetActorLocation(), GetActorLocation()) > FMath::Square(InteractionRange)) return false;
	FCollisionQueryParams Params(SCENE_QUERY_STAT(DevourExitVisibility), true, Player);
	Params.AddIgnoredActor(this);
	for (const AActor* Part : DoorParts) if (Part) Params.AddIgnoredActor(Part);
	FHitResult Hit;
	return !GetWorld()->LineTraceSingleByChannel(Hit, Player->GetActorLocation(), GetActorLocation(), ECC_Visibility, Params);
}

bool ADevourLevelExit::IsEncounterComplete() const
{
	if (!bRequireWaveCompletion) return true;
	const AGameModeBase* Mode = GetWorld()->GetAuthGameMode();
	const UDevourWaveComponent* Waves = Mode ? Mode->FindComponentByClass<UDevourWaveComponent>() : nullptr;
	return Waves && Waves->GetWaveState() == EDevourWaveState::Completed;
}

bool ADevourLevelExit::IsTargetValid() const
{
	const UDevourGameInstance* GI = Cast<UDevourGameInstance>(GetGameInstance());
	return GI && GI->Levels.IsValidIndex(TargetLevelIndex) && !GI->Levels[TargetLevelIndex].Level.IsNull() &&
		FPackageName::DoesPackageExist(GI->Levels[TargetLevelIndex].Level.GetLongPackageName());
}

bool ADevourLevelExit::CanInteract(const ADevourCharacter* Player) const
{
	return HasAuthority() && !bTravelRequested && IsTargetValid() && IsInRange(Player) && IsEncounterComplete() &&
		!Player->GetHealth()->IsDead() && !Player->IsDevouring() &&
		!Player->GetMelee()->IsAttacking() && !Player->GetAberrations()->IsChanneling();
}

FText ADevourLevelExit::GetInteractionPrompt(const ADevourCharacter* Player) const
{
	if (!IsTargetValid()) return NSLOCTEXT("DevourHUD", "ExitUnavailable", "Exit unavailable");
	if (!IsEncounterComplete()) return NSLOCTEXT("DevourHUD", "ExitLocked", "Clear tutorial waves and devour elites to unlock this door");
	const UDevourGameInstance* GI = CastChecked<UDevourGameInstance>(GetGameInstance());
	return FText::Format(NSLOCTEXT("DevourHUD", "EnterNextLevel", "[F] Enter {0}"), GI->Levels[TargetLevelIndex].DisplayName);
}

bool ADevourLevelExit::TryInteract(ADevourCharacter* Player)
{
	if (!CanInteract(Player)) return false;
	UDevourGameInstance* GI = CastChecked<UDevourGameInstance>(GetGameInstance());
	GI->UnlockLevel(TargetLevelIndex);
	bTravelRequested = GI->OpenLevelByIndex(TargetLevelIndex);
	return bTravelRequested;
}
