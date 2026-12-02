#pragma once

#include "CoreMinimal.h"

class USoundBase;

// every sound effect goes through here so the effects slider in the pause menu applies to all of them
namespace DevourAudio
{
	/** the effects volume the player chose, 1 when there is no game instance */
	float GetSfxVolume(const UObject* WorldContext);

	void PlaySfxAtLocation(const UObject* WorldContext, USoundBase* Sound, const FVector& Location, float VolumeMultiplier = 1.0f);

	void PlaySfx2D(const UObject* WorldContext, USoundBase* Sound, float VolumeMultiplier = 1.0f);
}
