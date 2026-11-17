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

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Waves")
	TObjectPtr<UDevourWaveComponent> Waves;
};



