#pragma once

#include "CoreMinimal.h"
#include "Components/ActorComponent.h"
#include "DevourFormComponent.h"
#include "DevourAberrationComponent.h"
#include "DevourProgressionComponent.generated.h"

DECLARE_DYNAMIC_MULTICAST_DELEGATE_TwoParams(FDevourRankUp, EDevourForm, EnemyClass, int32, NewRank);

// per class kill score. killing an executioner grows cleave, beast grows feast, mauler grows quake, bulwark grows carapace.
// scores live in the game instance so they carry across levels
UCLASS(ClassGroup = (Devour), meta = (BlueprintSpawnableComponent))
class UDevourProgressionComponent : public UActorComponent
{
	GENERATED_BODY()

public:

	UDevourProgressionComponent();

	/** score needed for rank 1, 2, 3... length is the max rank */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Progression")
	TArray<int32> RankScores = { 5, 15, 30 };

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Progression", meta = (ClampMin = 0))
	int32 RegularKillPoints = 1;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Progression", meta = (ClampMin = 0))
	int32 EliteKillPoints = 3;

	/** every kill of any class gives these, stacking forever */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Progression|Flat", meta = (ClampMin = 0))
	float MaxHealthPerKill = 2.0f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Progression|Flat", meta = (ClampMin = 0))
	float DamagePerKill = 0.15f;

	/** kills past this stop adding flat health and damage, so long runs don't snowball. 0 = no cap */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Progression|Flat", meta = (ClampMin = 0))
	int32 BonusKillCap = 40;

	UPROPERTY(BlueprintAssignable, Category = "Progression")
	FDevourRankUp OnRankUp;

	/** flat bonus always applies. the class score only counts for the four classes, base never scores */
	UFUNCTION(BlueprintCallable, Category = "Progression")
	void RegisterKill(EDevourForm EnemyClass, bool bElite);

	UFUNCTION(BlueprintPure, Category = "Progression")
	int32 GetScore(EDevourForm EnemyClass) const;

	UFUNCTION(BlueprintPure, Category = "Progression")
	int32 GetRank(EDevourForm EnemyClass) const;

	UFUNCTION(BlueprintPure, Category = "Progression")
	int32 GetTotalKills() const { return TotalKills; }

	UFUNCTION(BlueprintPure, Category = "Progression")
	float GetBonusMaxHealth() const { return CappedKills() * MaxHealthPerKill; }

	UFUNCTION(BlueprintPure, Category = "Progression")
	float GetBonusDamage() const { return CappedKills() * DamagePerKill; }

	UFUNCTION(BlueprintPure, Category = "Progression")
	int32 GetMaxRank() const { return RankScores.Num(); }

	/** score for the next rank, or -1 when maxed */
	UFUNCTION(BlueprintPure, Category = "Progression")
	int32 GetNextRankScore(EDevourForm EnemyClass) const;

	/** rank of the class that feeds this aberration. 0 for none */
	UFUNCTION(BlueprintPure, Category = "Progression")
	int32 GetRankForAberration(EDevourAberration Aberration) const;

	static EDevourForm ClassForAberration(EDevourAberration Aberration);
	static EDevourAberration AberrationForClass(EDevourForm EnemyClass);

protected:

	virtual void BeginPlay() override;

private:

	void Save() const;

	int32 TotalKills = 0;

	int32 CappedKills() const { return BonusKillCap > 0 ? FMath::Min(TotalKills, BonusKillCap) : TotalKills; }

	UPROPERTY(Transient)
	TMap<EDevourForm, int32> Scores;
};
