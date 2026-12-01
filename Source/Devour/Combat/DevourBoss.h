#pragma once

#include "CoreMinimal.h"
#include "DevourEnemy.h"
#include "DevourBoss.generated.h"

class UMaterialInstanceDynamic;
struct FOverlapResult;

UENUM(BlueprintType)
enum class EDevourBossPattern : uint8
{
	Combo,
	GroundSlam,
	Spin,
	LeapSlam,
	SummonAdds
};

// one entry of the boss move list. the ai picks from whatever fits the range and phase
USTRUCT(BlueprintType)
struct FDevourBossPattern
{
	GENERATED_BODY()

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Pattern")
	EDevourBossPattern Type = EDevourBossPattern::Combo;

	/** player has to be at least this far (cm) */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Pattern", meta = (ClampMin = 0, Units = "cm"))
	float MinRange = 0.0f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Pattern", meta = (ClampMin = 0, Units = "cm"))
	float MaxRange = 600.0f;

	/** seconds before this move can be picked again */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Pattern", meta = (ClampMin = 0, Units = "s"))
	float Cooldown = 6.0f;

	/** 1 is available from the start, 2 only once the boss is enraged */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Pattern", meta = (ClampMin = 1, ClampMax = 2))
	int32 MinPhase = 1;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Pattern", meta = (ClampMin = 0))
	float Weight = 1.0f;
};

// final level boss. a wave row like any enemy, but it never flinches, never leaves a corpse to devour,
// and picks timed patterns instead of only swinging. killing it completes the wave so the exit opens
UCLASS()
class ADevourBoss : public ADevourEnemy
{
	GENERATED_BODY()

public:

	ADevourBoss();

	/** ai asks this while chasing. starts one fitting pattern and returns true, or false if nothing fits right now */
	bool TryStartPattern(float DistanceToTarget);

	UFUNCTION(BlueprintPure, Category = "Boss")
	bool IsPatternActive() const { return bPatternActive; }

	/** 1 or 2 */
	UFUNCTION(BlueprintPure, Category = "Boss")
	int32 GetPhase() const { return Phase; }

	UFUNCTION(BlueprintPure, Category = "Boss")
	FText GetBossName() const { return BossName; }

	/** bp hook for the phase change roar, vfx and so on */
	UFUNCTION(BlueprintImplementableEvent, Category = "Boss")
	void OnPhaseChanged(int32 NewPhase);

	/** bp hook when a pattern starts, for animation and sfx */
	UFUNCTION(BlueprintImplementableEvent, Category = "Boss")
	void OnPatternStarted(EDevourBossPattern Pattern);

protected:

	virtual void BeginPlay() override;

	virtual void EndPlay(const EEndPlayReason::Type EndPlayReason) override;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Boss")
	FText BossName = NSLOCTEXT("DevourBoss", "BossName", "The Devourer");

	/** actor scale on spawn, reach is set by the numbers below not the scale */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Boss", meta = (ClampMin = 0.5))
	float BossScale = 1.6f;

	/** enrage at this share of max health */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Boss|Phase", meta = (ClampMin = 0, ClampMax = 1))
	float PhaseTwoHealth = 0.5f;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Boss|Phase", meta = (ClampMin = 1))
	float PhaseTwoSpeedMultiplier = 1.2f;

	/** cooldowns and the gap between moves are multiplied by this in phase two */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Boss|Phase", meta = (ClampMin = 0.1, ClampMax = 1))
	float PhaseTwoCooldownScale = 0.7f;

	/** downtime after a move ends. the boss chases and uses its normal swing until the gap is up. phase two scales it down */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Boss|Pattern", meta = (ClampMin = 0, Units = "s"))
	float PatternGap = 10.0f;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Boss|Pattern")
	TArray<FDevourBossPattern> Patterns;

	/** draws the current move's name over the boss, for testing */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Boss|Debug")
	bool bDebugPatterns = true;

	// combo: a charge up (the tell, until there's an animation), then three rapid swings and a long recovery
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Boss|Combo", meta = (ClampMin = 1))
	int32 ComboSwings = 3;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Boss|Combo", meta = (ClampMin = 0.1))
	float ComboDamage = 0.8f;

	/** the boss glows and builds up for this long before the first swing */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Boss|Combo", meta = (ClampMin = 0.1, Units = "s"))
	float ComboChargeTime = 1.0f;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Boss|Combo")
	FLinearColor ChargeColor = FLinearColor(1.0f, 0.35f, 0.05f);

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Boss|Combo", meta = (ClampMin = 0.1))
	float ComboWindup = 0.3f;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Boss|Combo", meta = (ClampMin = 0, Units = "s"))
	float ComboSwingRecovery = 0.1f;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Boss|Combo", meta = (ClampMin = 0, Units = "s"))
	float ComboFinisherRecovery = 1.0f;

	// ground slam: a rectangle straight ahead of the boss
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Boss|Slam", meta = (ClampMin = 0, Units = "cm"))
	float SlamLength = 700.0f;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Boss|Slam", meta = (ClampMin = 0, Units = "cm"))
	float SlamWidth = 320.0f;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Boss|Slam", meta = (ClampMin = 0, Units = "cm/s"))
	float SlamKnockback = 900.0f;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Boss|Slam", meta = (ClampMin = 0.1))
	float SlamDamage = 1.8f;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Boss|Slam", meta = (ClampMin = 0.1, Units = "s"))
	float SlamWindup = 1.4f;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Boss|Slam", meta = (ClampMin = 0, Units = "s"))
	float SlamRecovery = 1.2f;

	// spin: warning ring, then the boss turns and hits everything near it a few times
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Boss|Spin", meta = (ClampMin = 0, Units = "cm"))
	float SpinRadius = 380.0f;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Boss|Spin", meta = (ClampMin = 0.1))
	float SpinDamage = 0.7f;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Boss|Spin", meta = (ClampMin = 0.1, Units = "s"))
	float SpinWindup = 0.7f;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Boss|Spin", meta = (ClampMin = 0.2, Units = "s"))
	float SpinDuration = 1.6f;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Boss|Spin", meta = (ClampMin = 0.1, Units = "s"))
	float SpinHitInterval = 0.4f;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Boss|Spin", meta = (ClampMin = 0, Units = "cm/s"))
	float SpinKnockback = 500.0f;

	// leap: marks where the player stands, then jumps there and lands with a ring
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Boss|Leap", meta = (ClampMin = 0, Units = "cm"))
	float LeapRadius = 340.0f;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Boss|Leap", meta = (ClampMin = 0.1))
	float LeapDamage = 1.6f;

	/** time the marker sits on the floor before the jump */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Boss|Leap", meta = (ClampMin = 0.1, Units = "s"))
	float LeapWindup = 1.1f;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Boss|Leap", meta = (ClampMin = 0.2, Units = "s"))
	float LeapAirTime = 0.7f;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Boss|Leap", meta = (ClampMin = 0, Units = "cm"))
	float LeapHeight = 450.0f;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Boss|Leap", meta = (ClampMin = 0, Units = "s"))
	float LeapRecovery = 1.2f;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Boss|Leap", meta = (ClampMin = 0, Units = "cm/s"))
	float LeapKnockback = 800.0f;

	// summon: the boss calls a few regular enemies around itself. they aren't wave rows, they go when the boss does
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Boss|Summon")
	TSubclassOf<ADevourEnemy> AddClass;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Boss|Summon", meta = (ClampMin = 1))
	int32 AddsPerSummon = 2;

	/** phase two calls this many extra */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Boss|Summon", meta = (ClampMin = 0))
	int32 PhaseTwoExtraAdds = 1;

	/** no summon while this many are still alive */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Boss|Summon", meta = (ClampMin = 1))
	int32 MaxLivingAdds = 4;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Boss|Summon", meta = (ClampMin = 0, Units = "cm"))
	float SummonRadius = 450.0f;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Boss|Summon", meta = (ClampMin = 0.1, Units = "s"))
	float SummonWindup = 1.2f;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Boss|Summon", meta = (ClampMin = 0, Units = "s"))
	float SummonRecovery = 1.0f;

private:

	void BeginLeapSlam();
	void LeapJump();
	void LeapLand();

	void BeginSummon();
	void SummonSpawn();
	int32 CountLivingAdds();

	FVector LeapTarget = FVector::ZeroVector;
	TArray<TWeakObjectPtr<ADevourEnemy>> Adds;

	UFUNCTION()
	void HandleBossHealth(UDevourHealthComponent* HealthComp, float NewHealth, float Delta);

	UFUNCTION()
	void HandleBossDeath(UDevourHealthComponent* HealthComp, AActor* Killer);

	void EnterPhaseTwo();
	void FinishPattern();
	void FaceTarget();
	float CooldownScale() const { return Phase >= 2 ? PhaseTwoCooldownScale : 1.0f; }

	void BeginCombo();
	void RunComboSwing();
	void TickCharge();
	void EndCharge();

	void BeginGroundSlam();
	void SlamHit();

	/** debug label over the boss. replaces the previous one */
	void ShowLabel(const FString& Text, float Duration);

	/** damages everything in the overlaps that isn't an enemy. knockback goes along Direction, or away from the boss when it's zero */
	void DamageOverlaps(const TArray<FOverlapResult>& Overlaps, float Damage, float Knockback, const FVector& Direction);

	void BeginSpin();
	void StartSpinning();
	void TickSpin();
	void SpinHit();

	/** warning disc on the floor under the boss, fades toward red over Lifetime */
	void SpawnRing(float Radius, float Lifetime, const FVector* Center = nullptr);

	int32 Phase = 1;
	bool bPatternActive = false;
	bool bDead = false;
	int32 ComboStep = 0;
	int32 LastPattern = -1;
	double NextPatternTime = 0.0;
	TMap<EDevourBossPattern, double> ReadyTime;

	FTimerHandle PatternTimer;
	FTimerHandle SpinTimer;
	FTimerHandle ChargeTimer;
	float ChargeElapsed = 0.0f;

	UPROPERTY(Transient)
	TObjectPtr<UMaterialInstanceDynamic> ChargeMaterial;
	float SpinElapsed = 0.0f;
	float SpinNextHit = 0.0f;
};
