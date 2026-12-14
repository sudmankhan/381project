#pragma once

#include "CoreMinimal.h"
#include "Components/ActorComponent.h"
#include "DevourEnemy.h"
#include "DevourMeleeComponent.h"
#include "DevourWaveComponent.generated.h"

class ADevourEnemySpawner;
class ADevourWaveDirector;

UENUM(BlueprintType)
enum class EDevourWaveState : uint8
{
	Waiting, Fighting, BetweenWaves, Completed, Defeated, SpawnBlocked,
	// wave is clear but a designated elite corpse still has to be devoured
	AwaitingDevour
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
	// spawner entries use the enemy class's own melee numbers
	UPROPERTY() bool bFromSpawner = false;
	UPROPERTY() bool bRequiresDevour = false;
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
	TArray<int32> WaveEnemyCounts = { 1, 5, 7, 9 };
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Waves", meta = (ClampMin = "0.1"))
	float BetweenWaveDelay = 5.0f;
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Waves", meta = (ClampMin = "0.1"))
	float SpawnInterval = 0.6f;

	// enemy threat: grows with every wave cleared, fast at first then flattening toward the max bonuses.
	// threat = 1 - e^(-rate * wavesCleared), so 0 at the start and approaching 1
	/** how quickly the curve flattens. slow so it keeps climbing all game, about half after the tutorial and 80% at the boss */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Waves|Scaling", meta = (ClampMin = 0))
	float ThreatRate = 0.08f;

	/** added to the multiplier at full threat, 0.6 = enemies end up with 1.6x health */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Waves|Scaling", meta = (ClampMin = 0))
	float MaxHealthBonus = 0.6f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Waves|Scaling", meta = (ClampMin = 0))
	float MaxDamageBonus = 0.3f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Waves|Scaling", meta = (ClampMin = 0))
	float MaxSpeedBonus = 0.15f;

	/** elites feel the curve this much harder, 1.25 = a quarter more of every bonus */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Waves|Scaling", meta = (ClampMin = 1))
	float EliteThreatScale = 1.3f;

	/** how long the player gets to walk to a gate corpse before it gets dragged over to them */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Waves", meta = (ClampMin = "1", Units = "s"))
	float CorpsePullDelay = 15.0f;

	/** fires once, when the last wave clears. can land mid devour, so listeners should wait before taking the screen */
	FSimpleMulticastDelegate OnEncounterCompleted;

	/** testing only, behind the Devour.ClearLevel console command: ends the level as if the last wave just died */
	void ForceComplete();

	/** the dead elite holding up the next wave, null if there isn't one */
	ADevourEnemy* GetGateCorpse() const;

	/** 0 to 1 */
	UFUNCTION(BlueprintPure, Category = "Waves|Scaling")
	float GetThreat() const;

	UFUNCTION(BlueprintPure, Category = "Waves")
	int32 GetCurrentWave() const { return CurrentWave; }
	/** highest spawner wave when the level has spawners, otherwise the length of WaveEnemyCounts */
	UFUNCTION(BlueprintPure, Category = "Waves")
	int32 GetTotalWaves() const;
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
	void PullGateCorpse();
	void ApplyThreat(ADevourEnemy* Enemy) const;
	UFUNCTION() void EnemyDied(UDevourHealthComponent* Health, AActor* Killer);
	UFUNCTION() void EnemyDestroyed(AActor* Enemy);
	UFUNCTION() void PlayerDied(UDevourHealthComponent* Health, AActor* Killer);
	UPROPERTY(Transient) TArray<FDevourWaveSpawn> SpawnLocations;
	// spawner mode: this wave's queue, built from the level's ADevourEnemySpawner actors
	UPROPERTY(Transient) TArray<FDevourWaveSpawn> WaveQueue;
	UPROPERTY(Transient) TArray<TObjectPtr<ADevourEnemySpawner>> Spawners;
	UPROPERTY(Transient) TObjectPtr<ADevourWaveDirector> Director;
	bool bUseSpawners = false;
	int32 SpawnerWaveCount = 0;
	UPROPERTY(Transient) TSet<TObjectPtr<ADevourEnemy>> ActiveEnemies;
	// designated elites, alive or dead. the next wave waits until each one is gone (devoured)
	UPROPERTY(Transient) TSet<TObjectPtr<ADevourEnemy>> GateEnemies;
	// classes spawned this wave, unlocked as forms when it clears
	TSet<EDevourForm> WaveForms;
	FTimerHandle WaveTimer;
	FTimerHandle SpawnTimer;
	FTimerHandle CorpseTimer;
	EDevourWaveState State = EDevourWaveState::Waiting;
	int32 CurrentWave = 0;
	int32 PendingSpawns = 0;
	int32 SpawnIndex = 0;
	int32 FailedSpawnAttempts = 0;
};
