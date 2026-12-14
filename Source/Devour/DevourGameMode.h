// Copyright Epic Games, Inc. All Rights Reserved.

#pragma once

#include "CoreMinimal.h"
#include "GameFramework/GameModeBase.h"
#include "DevourGameMode.generated.h"

class UDevourWaveComponent;

/**
 *  Simple GameMode for a third person game
 */
UCLASS(abstract)
class ADevourGameMode : public AGameModeBase
{
	GENERATED_BODY()

public:
	
	/** Constructor */
	ADevourGameMode();

protected:

	/** a level has begun: remember the progression so a death reload can roll back to it */
	virtual void BeginPlay() override;

	/** a random far off sound from a random direction, then schedules the next one */
	void PlayStinger();

	FTimerHandle StingerTimer;

	/** clearing the last level ends the game, earlier levels are the door's business */
	void HandleEncounterCompleted();

	/** shows the ending once nothing else has the screen, otherwise tries again shortly */
	void TryStartEnding();

	FTimerHandle EndingTimer;

public:

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Waves")
	TObjectPtr<UDevourWaveComponent> Waves;

	/** level and boss music. assign the tracks on the game mode blueprint */
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Audio")
	TObjectPtr<class UDevourMusicComponent> Music;
};



