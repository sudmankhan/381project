#pragma once

#include "CoreMinimal.h"
#include "Subsystems/GameInstanceSubsystem.h"
#include "Audio/DevourAudio.h"
#include "DevourSoundSubsystem.generated.h"

class USoundBase;
class UAudioComponent;
class USoundAttenuation;

USTRUCT()
struct FDevourSoundVariants
{
	GENERATED_BODY()

	UPROPERTY(Transient)
	TArray<TObjectPtr<USoundBase>> Sounds;
};

// holds the loaded sounds for the sound table. lives as long as the game instance, so every level shares it
UCLASS()
class UDevourSoundSubsystem : public UGameInstanceSubsystem
{
	GENERATED_BODY()

public:

	/** a random variation of the event, loading the assets the first time. null when nothing is imported for it */
	USoundBase* Pick(DevourAudio::ESound Sound);

	/** every imported variation of the event */
	TArray<USoundBase*> GetVariants(DevourAudio::ESound Sound);

	/** sounds assigned on blueprints that have played this session, so the sound board can list them */
	TSet<FSoftObjectPath> DirectSounds;

	/** distance falloff for placed sounds. the far one is for the boss and other things that should carry across the level */
	USoundAttenuation* GetAttenuation(bool bFar) const { return bFar ? FarAttenuation : NearAttenuation; }

	/** false when the event played too recently, per the row's throttle. also stamps the time when it returns true */
	bool PassesThrottle(DevourAudio::ESound Sound, float MinInterval);

	struct FLoop
	{
		TWeakObjectPtr<const AActor> Owner;
		DevourAudio::ESound Sound = DevourAudio::ESound::Count;
		TWeakObjectPtr<UAudioComponent> Component;
		float BaseVolume = 1.0f;   // before the sound board trim
	};
	TArray<FLoop> Loops;

	virtual void Initialize(FSubsystemCollectionBase& Collection) override;

private:

	UPROPERTY(Transient)
	TObjectPtr<USoundAttenuation> NearAttenuation;

	UPROPERTY(Transient)
	TObjectPtr<USoundAttenuation> FarAttenuation;

	void Load(DevourAudio::ESound Sound);

	// keyed by the event's number. a wrapper struct because a map can't hold an array directly
	UPROPERTY(Transient)
	TMap<int32, FDevourSoundVariants> Loaded;

	bool bLoaded[static_cast<int32>(DevourAudio::ESound::Count)] = {};
	double LastPlayed[static_cast<int32>(DevourAudio::ESound::Count)] = {};
};
