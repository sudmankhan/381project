#pragma once

#include "CoreMinimal.h"
#include "Components/ActorComponent.h"
#include "DevourMusicComponent.generated.h"

class USoundBase;
class UAudioComponent;

// music that follows the music slider. the game mode and the menu game mode each own one.
// tracks are found by name in /Game/Devour/Audio/Music: A_Music_Menu, A_Music_L1, A_Music_L2, A_Music_L3, A_Music_Boss1 and A_Music_Boss2.
// Tools/Import-Music.py puts them there. a missing track just stays silent
UCLASS(ClassGroup = (Devour))
class UDevourMusicComponent : public UActorComponent
{
	GENERATED_BODY()

public:

	UDevourMusicComponent();

	/** boss tracks take turns back to back while on. off goes back to the level track after the usual gap */
	void SetBossMusic(bool bBoss);

	bool IsPlayingBossMusic() const { return bBossPlaying; }

	/** fades out and stays out, so nothing creeps back in over the ending */
	void StopForEnding();

protected:

	virtual void BeginPlay() override;
	virtual void EndPlay(const EEndPlayReason::Type EndPlayReason) override;

private:

	/** plays the next track after a wait, right away with zero */
	void PlayAfter(float Delay);
	void PlayNext();
	void StopTrack();
	void HandleFinished(UAudioComponent* Finished);
	void WatchForBoss();
	void ApplyVolume();
	float GetVolume() const;

	/** by file name, null if not imported */
	USoundBase* FindTrack(const TCHAR* Name) const;

	UPROPERTY(Transient)
	TObjectPtr<UAudioComponent> Player;

	/** the menu or this level's track */
	UPROPERTY(Transient)
	TObjectPtr<USoundBase> LevelTrack;

	UPROPERTY(Transient)
	TArray<TObjectPtr<USoundBase>> BossTracks;

	FDelegateHandle VolumeHandle;
	FTimerHandle NextTimer;
	FTimerHandle BossTimer;
	bool bMenu = false;
	bool bBossPlaying = false;
	bool bEnded = false;
	int32 BossIndex = 0;
};
