// Copyright Epic Games, Inc. All Rights Reserved.

#include "DevourGameMode.h"
#include "Combat/DevourWaveComponent.h"
#include "Audio/DevourMusicComponent.h"
#include "Audio/DevourAudio.h"
#include "GameFramework/Pawn.h"
#include "TimerManager.h"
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

		// the level screams as it starts, a beat after the title so it lands in the first quiet moment
		DevourAudio::ESound LevelScream;
		if (DevourAudio::GetLevelScream(UGameplayStatics::GetCurrentLevelName(this), LevelScream))
		{
			FTimerHandle ScreamHandle;
			GetWorldTimerManager().SetTimer(ScreamHandle, FTimerDelegate::CreateWeakLambda(this, [this, LevelScream]()
			{
				DevourAudio::Play2D(this, LevelScream);
			}), 1.2f, false);
		}

	// ambient stingers, only if the sounds are imported
	GetWorldTimerManager().SetTimer(StingerTimer, this, &ADevourGameMode::PlayStinger, FMath::FRandRange(20.0f, 40.0f), false);
	}
}

void ADevourGameMode::PlayStinger()
{
	if (const APawn* Player = UGameplayStatics::GetPlayerPawn(this, 0))
	{
		// somewhere out of sight around the player, never on top of them
		const FVector Direction = FRotator(0.0f, FMath::FRandRange(0.0f, 360.0f), 0.0f).Vector();
		DevourAudio::Play(this, DevourAudio::ESound::StingPool, Player->GetActorLocation() + Direction * FMath::FRandRange(1500.0f, 3500.0f));
	}
	GetWorldTimerManager().SetTimer(StingerTimer, this, &ADevourGameMode::PlayStinger, FMath::FRandRange(20.0f, 60.0f), false);
}
