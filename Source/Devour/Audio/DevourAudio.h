#pragma once

#include "CoreMinimal.h"
#include "UObject/SoftObjectPath.h"

class USoundBase;
class AActor;
class UAudioComponent;

// every sound effect goes through here so the effects slider in the pause menu applies to all of them
namespace DevourAudio
{
	/** the effects volume the player chose, 1 when there is no game instance */
	float GetSfxVolume(const UObject* WorldContext);

	void PlaySfxAtLocation(const UObject* WorldContext, USoundBase* Sound, const FVector& Location, float VolumeMultiplier = 1.0f);

	void PlaySfx2D(const UObject* WorldContext, USoundBase* Sound, float VolumeMultiplier = 1.0f);

	// ---- the sound table ----
	// each event has one row in DevourAudio.cpp (file name, volume, pitch range, throttle, 2D or 3D).
	// the sounds are found by name, so nothing has to be wired by hand: import a sound into
	// /Game/Devour/Audio/SFX with the row's name (A_Hit_Flesh) or numbered variations (A_Hit_Flesh_01, _02 ...) and it plays.
	// an event with no sound imported is silent, never an error
	enum class ESound : uint8
	{
		PlayerFoot, PlayerLand, PlayerRoll, PlayerSwing, PlayerSwingHeavy, HitFlesh, HitHeavy, PlayerHurt, PlayerDeath,
		AberCleave, AberFeast, AberQuake, AberCarapace, AberEquip, FormSwitch,
		DevourLoop, DevourComplete, DevourDenied,
		EnemySpawn, EnemySwing, EnemyHurt, EnemyDeath,
		BossIntro, BossWindup, BossImpact, BossSpin, BossLaser, BossWalls, BossSummon, BossHurt, BossMaskShatter, BossEnrage, BossDeath,
		WaveStart, WaveClear, ExitOpen,
		UiHover, UiClick, UiPause, UiLoreOpen, UiLoreClose, UiBanner, UiDeath,
		ScreamL1, ScreamL2, ScreamL3, ScreamDeath, ScreamDeathDeep, ScreamThreat, ScreamElite, ScreamRespawn,
		StingPool,
		AmbTension, AmbLowHealth,
		Count
	};

	enum class EKind : uint8 { Other, Player, Enemy, Boss };

	/** what an actor is for sound purposes. the boss counts as a boss, not an enemy */
	EKind Classify(const AActor* Actor);

	/** plays the event at a world position, or flat if the event is a 2D one */
	void Play(const UObject* WorldContext, ESound Sound, const FVector& Location, float VolumeMultiplier = 1.0f);

	/** plays the event at an actor's position. a null actor plays it flat */
	void PlayFrom(const AActor* Source, ESound Sound, float VolumeMultiplier = 1.0f);

	/** plays the event flat, for the UI and for events that belong to the whole screen */
	void Play2D(const UObject* WorldContext, ESound Sound, float VolumeMultiplier = 1.0f);

	/** true when a sound asset is imported for this event */
	bool Has(const UObject* WorldContext, ESound Sound);

	/** a looping event that follows an actor. the sound asset itself must be set to loop. one per actor and event */
	void StartLoop(AActor* Owner, ESound Sound, float FadeInTime = 0.0f);
	void StopLoop(const AActor* Owner, ESound Sound, float FadeOutTime = 0.3f);
	void StopAllLoops(const AActor* Owner, float FadeOutTime = 0.3f);

	/** the sound table row for the level a scream belongs to: tutorial, level 2, level 3. none for any other level */
	bool GetLevelScream(const FString& LevelKey, ESound& Out);

	// ---- the sound board ----

	/** one volume control: a sound table event, or a sound assigned directly on a blueprint */
	struct FMixEntry
	{
		FName Key;                      // what its trim is saved under in UDevourSoundMix: the asset name without _01
		FString Group;
		FString Label;
		ESound Sound = ESound::Count;   // Count for a blueprint sound
		FSoftObjectPath Asset;          // only for a blueprint sound
		int32 Variants = 0;             // 0 when nothing is imported
	};

	/** every sound effect, in board order: the sound table, then the blueprint sounds */
	TArray<FMixEntry> GetMixEntries(const UObject* WorldContext);

	/** the volume an entry previews at right now, with its trim and the player's slider */
	float GetPreviewVolume(const UObject* WorldContext, const FMixEntry& Entry);

	/** plays an entry flat, even while paused. Variant wraps around. null when there is nothing to play */
	UAudioComponent* PlayPreview(const UObject* WorldContext, const FMixEntry& Entry, int32 Variant);

	/** pushes changed trims to loops that are already playing */
	void RefreshLoopVolumes(const UObject* WorldContext);
}
