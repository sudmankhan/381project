#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "DevourEnemy.h"
#include "DevourWaveDirector.generated.h"

class UArrowComponent;

// one row of the wave list: a group of enemies that spawn together in one wave
USTRUCT(BlueprintType)
struct FDevourWaveEntry
{
	GENERATED_BODY()

	/** which wave, 1 based. several rows can share a wave */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Wave", meta = (ClampMin = 1))
	int32 Wave = 1;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Wave")
	TSubclassOf<ADevourEnemy> EnemyClass;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Wave", meta = (ClampMin = 1))
	int32 Count = 1;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Wave")
	EDevourEnemyTier Tier = EDevourEnemyTier::Regular;

	/** class marker. kills of it score toward that class, and an elite gives it up when devoured */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Wave")
	EDevourForm GrantedForm = EDevourForm::Base;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Wave")
	EDevourAberration GrantedAberration = EDevourAberration::None;

	/** 0 keeps the enemy class's own max health */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Wave", meta = (ClampMin = 0))
	float MaxHealth = 0.0f;

	/** tutorial gate: the next wave waits until this one's corpse is devoured. needs Tier = Elite */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Wave")
	bool bRequiresDevour = false;

	/** where this row spawns, pick actors in the level (target points work). empty uses the director's default points */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Wave")
	TArray<TObjectPtr<AActor>> SpawnPoints;
};

// place one per level. holds every wave in one list, so waves are edited in one place.
// takes priority over spawner actors and over placed enemies
UCLASS()
class ADevourWaveDirector : public AActor
{
	GENERATED_BODY()

public:

	ADevourWaveDirector();

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Waves")
	TArray<FDevourWaveEntry> Entries;

	/** used by rows with no points of their own. if this is empty too, the director's own location is used */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Waves")
	TArray<TObjectPtr<AActor>> DefaultSpawnPoints;

	/** most regular enemies swinging at once, the rest wait their turn. elites ignore it. 0 means no cap */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Waves", meta = (ClampMin = 0))
	int32 MaxAttackers = 2;

	int32 GetLastWave() const;

	/** the Nth enemy of a row cycles through that row's points */
	FTransform GetSpawnTransform(const FDevourWaveEntry& Entry, int32 Index) const;

private:

	UPROPERTY(VisibleAnywhere)
	TObjectPtr<UArrowComponent> Arrow;
};
