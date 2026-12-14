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
#include "UI/DevourEndingScreen.h"
#include "Bot/DevourBotSubsystem.h"
#include "DevourCharacter.h"
#include "GameFramework/PlayerController.h"
#include "Kismet/GameplayStatics.h"

ADevourGameMode::ADevourGameMode()
{
	Waves = CreateDefaultSubobject<UDevourWaveComponent>(TEXT("Waves"));
	Music = CreateDefaultSubobject<UDevourMusicComponent>(TEXT("Music"));
}

void ADevourGameMode::BeginPlay()
{
	Super::BeginPlay();

	Waves->OnEncounterCompleted.AddUObject(this, &ADevourGameMode::HandleEncounterCompleted);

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

void ADevourGameMode::HandleEncounterCompleted()
{
	const UDevourGameInstance* GI = Cast<UDevourGameInstance>(GetGameInstance());
	if (!GI || GI->Levels.IsEmpty() || UGameplayStatics::GetCurrentLevelName(this) != GI->Levels.Last().Level.GetAssetName())
	{
		return;
	}
	const APlayerController* PC = UGameplayStatics::GetPlayerController(this, 0);
	const UDevourBotSubsystem* Bot = GI->GetSubsystem<UDevourBotSubsystem>();
	if (!PC || !PC->IsLocalController() || (Bot && Bot->IsRunning()))
	{
		return;
	}

	// the fight is won, a leftover attack on the floor must not kill them now.
	// on the pawn and not the health component, a roll ending would clear that one
	if (APawn* Player = PC->GetPawn())
	{
		Player->SetCanBeDamaged(false);
	}
	GetWorldTimerManager().ClearTimer(StingerTimer);
	// long enough for the falls banner to be read
	GetWorldTimerManager().SetTimer(EndingTimer, this, &ADevourGameMode::TryStartEnding, 4.0f, false);
}

void ADevourGameMode::TryStartEnding()
{
	// a card holding the pause also freezes this timer, so only the devour needs polling
	const UDevourGameInstance* GI = Cast<UDevourGameInstance>(GetGameInstance());
	const ADevourCharacter* Player = Cast<ADevourCharacter>(UGameplayStatics::GetPlayerPawn(this, 0));
	if ((GI && GI->IsPauseHeld()) || (Player && Player->IsDevouring()))
	{
		GetWorldTimerManager().SetTimer(EndingTimer, this, &ADevourGameMode::TryStartEnding, 0.5f, false);
		return;
	}
	if (UDevourEndingScreen::Show(this))
	{
		Music->StopForEnding();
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
