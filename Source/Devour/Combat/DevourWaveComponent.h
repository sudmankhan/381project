#pragma once

#include "CoreMinimal.h"
#include "Components/ActorComponent.h"
#include "DevourEnemy.h"
#include "DevourMeleeComponent.h"
#include "DevourWaveComponent.generated.h"

UENUM(BlueprintType)
enum class EDevourWaveState : uint8
{
	Waiting, Fighting, BetweenWaves, Completed, Defeated, SpawnBlocked
};

// Runtime snapshot of the level's enemy placements. Corpses are never used as spawn templates.
USTRUCT()
struct FDevourWaveSpawn
{
	GENERATED_BODY()
	UPROPERTY() TSubclassOf<ADevourEnemy> EnemyClass;
	UPROPERTY() FTransform Transform;
	UPROPERTY() EDevourEnemyTier Tier = EDevourEnemyTier::Regular;
	UPROPERTY() EDevourForm Form = EDevourForm::Base;
	UPROPERTY() EDevourAberration Aberration = EDevourAberration::None;
	UPROPERTY() float MaxHealth = 50.0f;
	UPROPERTY() FDevourMeleeAttack Attack;
};

/** Three-wave encounter, using the level's existing enemies and their spawn locations. */
UCLASS(ClassGroup = (Devour), meta = (BlueprintSpawnableComponent))
class UDevourWaveComponent : public UActorComponent
{
	GENERATED_BODY()
public:
	UDevourWaveComponent();
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Waves")
	bool bEnabled = true;
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Waves")
	TArray<int32> WaveEnemyCounts = { 5, 7, 9 };
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Waves", meta = (ClampMin = "0.1"))
	float BetweenWaveDelay = 5.0f;
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Waves", meta = (ClampMin = "0.1"))
	float SpawnInterval = 0.6f;

	UFUNCTION(BlueprintPure, Category = "Waves")
	int32 GetCurrentWave() const { return CurrentWave; }
	UFUNCTION(BlueprintPure, Category = "Waves")
	int32 GetTotalWaves() const { return WaveEnemyCounts.Num(); }
	UFUNCTION(BlueprintPure, Category = "Waves")
	int32 GetEnemiesRemaining() const { return ActiveEnemies.Num() + PendingSpawns; }
	UFUNCTION(BlueprintPure, Category = "Waves")
	EDevourWaveState GetWaveState() const { return State; }
	UFUNCTION(BlueprintPure, Category = "Waves")
	float GetNextWaveTimeRemaining() const;

protected:
	virtual void BeginPlay() override;
	virtual void EndPlay(const EEndPlayReason::Type Reason) override;
private:
	void InitializeEncounter();
	void BeginNextWave();
	void SpawnNextEnemy();
	void TrackEnemy(ADevourEnemy* Enemy);
	void CheckWaveCleared();
	UFUNCTION() void EnemyDied(UDevourHealthComponent* Health, AActor* Killer);
	UFUNCTION() void EnemyDestroyed(AActor* Enemy);
	UFUNCTION() void PlayerDied(UDevourHealthComponent* Health, AActor* Killer);
	UPROPERTY(Transient) TArray<FDevourWaveSpawn> SpawnLocations;
	UPROPERTY(Transient) TSet<TObjectPtr<ADevourEnemy>> ActiveEnemies;
	FTimerHandle WaveTimer;
	FTimerHandle SpawnTimer;
	EDevourWaveState State = EDevourWaveState::Waiting;
	int32 CurrentWave = 0;
	int32 PendingSpawns = 0;
	int32 SpawnIndex = 0;
	int32 FailedSpawnAttempts = 0;
};
