#pragma once

#include "CoreMinimal.h"
#include "Components/ActorComponent.h"
#include "DevourFormComponent.h"
#include "DevourAberrationComponent.h"
#include "DevourProgressionComponent.generated.h"

DECLARE_DYNAMIC_MULTICAST_DELEGATE_TwoParams(FDevourRankUp, EDevourForm, EnemyClass, int32, NewRank);

// aberration ranks and the flat kill bonus. a rank comes only from devouring an elite: devouring one that gives cleave
// ranks up cleave, and so on. ranks live in the game instance so they carry across levels
UCLASS(ClassGroup = (Devour), meta = (BlueprintSpawnableComponent))
class UDevourProgressionComponent : public UActorComponent
{
	GENERATED_BODY()

public:

	UDevourProgressionComponent();

	/** highest rank each aberration can reach, one elite devoured per rank */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Progression", meta = (ClampMin = 0))
	int32 MaxRank = 3;

	/** every kill of any class gives these, stacking forever */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Progression|Flat", meta = (ClampMin = 0))
	float MaxHealthPerKill = 0.0f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Progression|Flat", meta = (ClampMin = 0))
	float DamagePerKill = 0.15f;

	/** kills past this stop adding flat health and damage, so long runs don't snowball. 0 = no cap */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Progression|Flat", meta = (ClampMin = 0))
	int32 BonusKillCap = 40;

	UPROPERTY(BlueprintAssignable, Category = "Progression")
	FDevourRankUp OnRankUp;

	/** any kill, only feeds the flat bonus */
	UFUNCTION(BlueprintCallable, Category = "Progression")
	void RegisterKill();

	/** one rank for this aberration, called when its elite is devoured. false for none or when already maxed */
	UFUNCTION(BlueprintCallable, Category = "Progression")
	bool RankUp(EDevourAberration Aberration);

	UFUNCTION(BlueprintPure, Category = "Progression")
	int32 GetRank(EDevourForm EnemyClass) const;

	UFUNCTION(BlueprintPure, Category = "Progression")
	int32 GetTotalKills() const { return TotalKills; }

	UFUNCTION(BlueprintPure, Category = "Progression")
	float GetBonusMaxHealth() const { return CappedKills() * MaxHealthPerKill; }

	UFUNCTION(BlueprintPure, Category = "Progression")
	float GetBonusDamage() const { return CappedKills() * DamagePerKill; }

	UFUNCTION(BlueprintPure, Category = "Progression")
	int32 GetMaxRank() const { return MaxRank; }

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
	TMap<EDevourForm, int32> Ranks;
};
