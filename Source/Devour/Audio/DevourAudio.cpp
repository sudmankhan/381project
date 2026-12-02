#include "DevourAudio.h"
#include "Core/DevourGameInstance.h"
#include "Engine/World.h"
#include "Kismet/GameplayStatics.h"
#include "Sound/SoundBase.h"

namespace DevourAudio
{
	float GetSfxVolume(const UObject* WorldContext)
	{
		const UWorld* World = WorldContext ? WorldContext->GetWorld() : nullptr;
		const UDevourGameInstance* GI = World ? Cast<UDevourGameInstance>(World->GetGameInstance()) : nullptr;
		return GI ? GI->SfxVolume : 1.0f;
	}

	void PlaySfxAtLocation(const UObject* WorldContext, USoundBase* Sound, const FVector& Location, float VolumeMultiplier)
	{
		const float Volume = VolumeMultiplier * GetSfxVolume(WorldContext);
		if (Sound && Volume > KINDA_SMALL_NUMBER)
		{
			UGameplayStatics::PlaySoundAtLocation(WorldContext, Sound, Location, Volume);
		}
	}

	void PlaySfx2D(const UObject* WorldContext, USoundBase* Sound, float VolumeMultiplier)
	{
		const float Volume = VolumeMultiplier * GetSfxVolume(WorldContext);
		if (Sound && Volume > KINDA_SMALL_NUMBER)
		{
			UGameplayStatics::PlaySound2D(WorldContext, Sound, Volume);
		}
	}
}
