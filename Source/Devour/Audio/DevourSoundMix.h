#pragma once

#include "CoreMinimal.h"
#include "Engine/DeveloperSettings.h"
#include "DevourSoundMix.generated.h"

// per sound volume trims set on the sound board (F7), saved to Config/DefaultDevourSoundMix.ini so they go in git.
// also editable under Project Settings > Game > Devour Sound Mix
UCLASS(config = DevourSoundMix, defaultconfig, meta = (DisplayName = "Devour Sound Mix"))
class UDevourSoundMix : public UDeveloperSettings
{
	GENERATED_BODY()

public:

	static constexpr float MaxTrim = 2.0f;

	/** sound name to volume multiplier. 1 is the designed loudness, and sounds left at 1 are not listed */
	UPROPERTY(config, EditAnywhere, Category = "Mix", meta = (ClampMin = 0, ClampMax = 2))
	TMap<FName, float> Volumes;

	virtual FName GetCategoryName() const override { return TEXT("Game"); }

	static float GetTrim(FName Sound);
	static void SetTrim(FName Sound, float Trim);

	/** writes the ini. false when the file could not be written, for example when it is read only */
	static bool Save();
};
