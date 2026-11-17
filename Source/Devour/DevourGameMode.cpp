// Copyright Epic Games, Inc. All Rights Reserved.

#include "DevourGameMode.h"
#include "Combat/DevourWaveComponent.h"

ADevourGameMode::ADevourGameMode()
{
	Waves = CreateDefaultSubobject<UDevourWaveComponent>(TEXT("Waves"));
}
