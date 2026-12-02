// Copyright Epic Games, Inc. All Rights Reserved.

#include "DevourGameMode.h"
#include "Combat/DevourWaveComponent.h"
#include "Audio/DevourMusicComponent.h"
#include "Core/DevourGameInstance.h"
#include "Core/DevourLore.h"
#include "UI/DevourLoreCard.h"
#include "Kismet/GameplayStatics.h"

ADevourGameMode::ADevourGameMode()
{
	Waves = CreateDefaultSubobject<UDevourWaveComponent>(TEXT("Waves"));
	Music = CreateDefaultSubobject<UDevourMusicComponent>(TEXT("Music"));
}

void ADevourGameMode::BeginPlay()
{
	Super::BeginPlay();

	// the progression the player walks in with. dying and respawning restores exactly this
	if (UDevourGameInstance* GI = Cast<UDevourGameInstance>(GetGameInstance()))
	{
		GI->EnsureLevelSnapshot(GetWorld());
		GI->ApplyAudioSettings();

		// a title card for the level, only on a fresh entry. the snapshot is already taken so a respawn reload shows it again, which is fine
		DevourLore::FLevelCard Card;
		if (DevourLore::GetLevelCard(UGameplayStatics::GetCurrentLevelName(this), Card))
		{
			UDevourLoreCard::ShowToast(this, Card.Title, Card.Line, 5.0f);
		}
	}
}
