#pragma once

#include "CoreMinimal.h"
#include "Engine/GameInstance.h"
#include "Combat/DevourFormComponent.h"
#include "Combat/DevourAberrationComponent.h"
#include "DevourGameInstance.generated.h"

class UWorld;

// one row per playable level. add a row = new button in level select, nothing else to touch
USTRUCT(BlueprintType)
struct FDevourLevelInfo
{
	GENERATED_BODY()

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Level")
	FText DisplayName;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Level")
	TSoftObjectPtr<UWorld> Level;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Level")
	bool bUnlockedByDefault = false;
};

DECLARE_DYNAMIC_MULTICAST_DELEGATE(FDevourUnlocksChanged);

// lives across level loads, so unlocks survive. not saved to disk yet
UCLASS()
class UDevourGameInstance : public UGameInstance
{
	GENERATED_BODY()

public:

	UDevourGameInstance();

	/** order here is the order in level select */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Levels")
	TArray<FDevourLevelInfo> Levels;

	UPROPERTY(BlueprintAssignable, Category = "Levels")
	FDevourUnlocksChanged OnUnlocksChanged;

	/** aberration rank per enemy class, written by the player's progression component */
	UPROPERTY(BlueprintReadOnly, Category = "Progression")
	TMap<EDevourForm, int32> ClassRanks;

	/** forms opened by clearing waves, written by the player's form component */
	TSet<EDevourForm> UnlockedForms;

	/** Learned powers remain available throughout the run, including level travel. */
	UPROPERTY(BlueprintReadOnly, Category = "Progression")
	TSet<EDevourAberration> UnlockedAberrations;

	UPROPERTY(BlueprintReadOnly, Category = "Progression")
	EDevourAberration EquippedAberration = EDevourAberration::None;

	/** waves cleared this session across all levels, drives the enemy threat curve */
	UPROPERTY(BlueprintReadOnly, Category = "Progression")
	int32 WavesCleared = 0;

	/** the tutorial power cards already shown this session, by order. each is shown the first time that order is devoured */
	TSet<EDevourForm> TutorialCardsSeen;

	/** every kill, any class. drives the flat hp and damage bonus */
	UPROPERTY(BlueprintReadOnly, Category = "Progression")
	int32 TotalKills = 0;

	UFUNCTION(BlueprintPure, Category = "Levels")
	bool IsLevelUnlocked(int32 Index) const;

	UFUNCTION(BlueprintCallable, Category = "Levels")
	void UnlockLevel(int32 Index);

	/** debug. false if nothing left to unlock */
	UFUNCTION(BlueprintCallable, Category = "Levels")
	bool UnlockNextLevel();

	/** bails if locked or bad index */
	UFUNCTION(BlueprintCallable, Category = "Levels")
	bool OpenLevelByIndex(int32 Index);

	/** remembers the progression as it is right now. the game mode calls this when a level begins, before the player has earned anything in it */
	void TakeLevelSnapshot();

	// ---- settings the menus edit. in memory for now, Phase 7 saves them ----

	/** 0 to 1, applied to the whole audio device so every sound follows it */
	UPROPERTY(BlueprintReadWrite, Category = "Settings")
	float MasterVolume = 1.0f;

	/** 0 to 1, the sfx helpers multiply by this */
	UPROPERTY(BlueprintReadWrite, Category = "Settings")
	float SfxVolume = 0.52f;

	/** 0 to 1, the music player multiplies by this */
	UPROPERTY(BlueprintReadWrite, Category = "Settings")
	float MusicVolume = 0.78f;

	/** multiplies look input. 1 is the default feel */
	UPROPERTY(BlueprintReadWrite, Category = "Settings", meta = (ClampMin = 0.1, ClampMax = 3))
	float MouseSensitivity = 1.0f;

	/** how far back the camera sits, the menu calls it fov */
	UPROPERTY(BlueprintReadWrite, Category = "Settings", meta = (ClampMin = 400, ClampMax = 800))
	float CameraDistance = 500.0f;

	/** how low the player sits on screen. 0 is centred, 1 is the full lift */
	UPROPERTY(BlueprintReadWrite, Category = "Settings", meta = (ClampMin = 0, ClampMax = 1))
	float CameraHeight = 0.45f;

	/** floor shapes for the player's own powers */
	UPROPERTY(BlueprintReadWrite, Category = "Settings")
	bool bShowSelfRange = true;

	/** floor shapes warning of enemy and boss attacks */
	UPROPERTY(BlueprintReadWrite, Category = "Settings")
	bool bShowEnemyRange = true;

	/** pushes the master volume to the audio device. call after changing it, music and sfx are read when they play */
	void ApplyAudioSettings();

	/** fires after the music volume changes so a playing track can follow it */
	DECLARE_MULTICAST_DELEGATE(FOnVolumesChanged);
	FOnVolumesChanged OnVolumesChanged;

	// ---- pause sources ----
	// popups, the pause menu and lore cards each hold a named pause. the game is paused while any is held, so
	// overlapping popups work and one closing can't unpause another. pausing the world freezes the between wave
	// timer, spawn timers, enemy ai and player input in one go

	void PushPause(FName Source);
	void PopPause(FName Source);

	/** drops every pause and unpauses. level changes call this so a held pause can't carry into the next level */
	void ClearPauses();

	bool IsPauseHeld() const { return PauseSources.Num() > 0; }

	/** takes the snapshot once per world. the game mode and the player both ask, so a blueprint that skips a parent BeginPlay can't lose it */
	void EnsureLevelSnapshot(const UWorld* World);

	/** puts the progression back to the last snapshot, so dying wipes what that attempt earned. false if there was no snapshot to restore */
	bool RestoreLevelSnapshot();

	bool HasLevelSnapshot() const { return Snapshot.bValid; }

	/** called as a boss wave begins, so dying to it doesn't replay the whole level */
	void SaveBossCheckpoint(const UWorld* World, int32 Wave);

	/** rolls progression back to the boss wave and marks the reload to start there. false if this level has no checkpoint */
	bool RestoreBossCheckpoint(const UWorld* World);

	/** the wave a reload should start on, 0 for a fresh entry. a fresh entry forgets any old checkpoint */
	int32 TakeResumeWave();

	/** back to a brand new game: progression, checkpoints and level unlocks. settings stay */
	void ResetRun();

private:

	// the fields a death reload rolls back. level unlocks are not in here, travelling to a level is not an attempt that can fail
	struct FProgressSnapshot
	{
		TMap<EDevourForm, int32> ClassRanks;
		TSet<EDevourForm> UnlockedForms;
		TSet<EDevourAberration> UnlockedAberrations;
		EDevourAberration EquippedAberration = EDevourAberration::None;
		int32 WavesCleared = 0;
		int32 TotalKills = 0;
		bool bValid = false;
	};
	FProgressSnapshot Snapshot;

	FProgressSnapshot CaptureProgress() const;
	void ApplyProgress(const FProgressSnapshot& From);

	FProgressSnapshot BossSnapshot;
	FString BossLevel;
	int32 BossWave = 0;
	bool bResumeAtBoss = false;

	// source name -> how many times it is held
	TMap<FName, int32> PauseSources;
	void RefreshPause();
	TWeakObjectPtr<const UWorld> SnapshotWorld;

	// keyed by package name so reordering Levels doesn't shuffle unlocks
	TSet<FName> UnlockedLevels;
};
