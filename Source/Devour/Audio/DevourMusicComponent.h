#pragma once

#include "CoreMinimal.h"
#include "Components/ActorComponent.h"
#include "DevourMusicComponent.generated.h"

class USoundBase;
class UAudioComponent;

// looping level music that follows the music slider. the game mode owns one. assign the sounds on the game mode blueprint,
// or import beds named A_Amb_L1, A_Amb_L2, A_Amb_L3, A_Amb_Boss_P1 and A_Amb_Boss_P2 into /Game/Devour/Audio/Music and they are found by name.
// with nothing assigned or imported it stays silent
UCLASS(ClassGroup = (Devour), meta = (BlueprintSpawnableComponent))
class UDevourMusicComponent : public UActorComponent
{
	GENERATED_BODY()

public:

	UDevourMusicComponent();

	/** plays during waves and exploration */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Music")
	TObjectPtr<USoundBase> LevelMusic;

	/** replaces the level music while a boss is alive */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Music")
	TObjectPtr<USoundBase> BossMusic;

	UPROPERTY(EditAnywhere, Category = "Music", meta = (ClampMin = 0, Units = "s"))
	float FadeTime = 1.5f;

	/** switches between the level and boss tracks with a crossfade. does nothing if that track is already playing */
	UFUNCTION(BlueprintCallable, Category = "Music")
	void SetBossMusic(bool bBoss);

	bool IsPlayingBossMusic() const { return bBossPlaying; }

	/** the boss changed phase. with no BossMusic assigned, phase two swaps to the second boss bed (A_Amb_Boss_P2) */
	void SetBossPhase(int32 Phase);

protected:

	virtual void BeginPlay() override;
	virtual void EndPlay(const EEndPlayReason::Type EndPlayReason) override;

private:

	void StartTrack(USoundBase* Sound);
	void ApplyVolume();

	UPROPERTY(Transient)
	TObjectPtr<UAudioComponent> Player;

	FDelegateHandle VolumeHandle;
	bool bBossPlaying = false;
	int32 BossPhase = 1;

	/** the level or boss bed by file name from /Game/Devour/Audio/Music, used when nothing is assigned on the game mode. null if not imported */
	USoundBase* FindBed(const TCHAR* Name) const;
	USoundBase* PickLevelBed() const;
	USoundBase* PickBossBed() const;
};
