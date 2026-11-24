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

	/** kill score per enemy class, written by the player's progression component */
	UPROPERTY(BlueprintReadOnly, Category = "Progression")
	TMap<EDevourForm, int32> ClassScores;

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

private:

	// keyed by package name so reordering Levels doesn't shuffle unlocks
	TSet<FName> UnlockedLevels;
};
