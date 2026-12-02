#pragma once

#include "CoreMinimal.h"
#include "DevourEnemy.h"
#include "DevourBoss.generated.h"

class UAnimSequence;
class UMaterialInstanceDynamic;
class ADevourBossWall;
class ADevourGroundMarker;
struct FOverlapResult;

UENUM(BlueprintType)
enum class EDevourBossPattern : uint8
{
	Combo,
	GroundSlam,
	Spin,
	LeapSlam,
	SummonAdds,
	RaiseWalls,
	Laser360
};

// how close the player has to be for a move. when it happens is up to the phase's move order
USTRUCT(BlueprintType)
struct FDevourBossPattern
{
	GENERATED_BODY()

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Pattern")
	EDevourBossPattern Type = EDevourBossPattern::Combo;

	/** the boss chases until the player is this close, then starts the move */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Pattern", meta = (ClampMin = 0, Units = "cm"))
	float MaxRange = 600.0f;
};

// final level boss. a wave row like any enemy, but it never flinches, never leaves a corpse to devour,
// and runs a fixed order of special moves on top of its swing. killing it completes the wave so the exit opens
UCLASS()
class ADevourBoss : public ADevourEnemy
{
	GENERATED_BODY()

public:

	ADevourBoss();

	/** ai asks this while chasing. starts the next move in the order and returns true, or false if it isn't time or the player is too far for it */
	bool TryStartPattern(float DistanceToTarget);

	/** starts one move right now, ignoring range, timing and the order. for tests and bp debugging */
	bool ForcePattern(EDevourBossPattern Type);

	UFUNCTION(BlueprintPure, Category = "Boss")
	bool IsPatternActive() const { return bPatternActive; }

	/** true while the spin itself is going, the ai keeps driving at the player through it */
	bool IsSpinning() const { return bSpinning; }

	/** the move running now, or the last one that ran */
	EDevourBossPattern GetLastPattern() const { return LastPattern; }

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
	float PhaseTwoHealth = 0.6f;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Boss|Phase", meta = (ClampMin = 1))
	float PhaseTwoSpeedMultiplier = 1.2f;

	/** the gap between moves is multiplied by this in phase two */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Boss|Phase", meta = (ClampMin = 0.1, ClampMax = 1))
	float PhaseTwoCooldownScale = 0.7f;

	/** downtime after a move ends. the boss chases and uses its normal swing until the gap is up. phase two scales it down */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Boss|Pattern", meta = (ClampMin = 0, Units = "s"))
	float PatternGap = 10.0f;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Boss|Pattern")
	TArray<FDevourBossPattern> Patterns;

	/** the special moves in the order they happen, looping. the same every fight */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Boss|Pattern")
	TArray<EDevourBossPattern> PhaseOneOrder;

	/** takes over from its first entry once the boss is enraged */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Boss|Pattern")
	TArray<EDevourBossPattern> PhaseTwoOrder;

	/** draws the current move's name over the boss, for testing */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Boss|Debug")
	bool bDebugPatterns = true;

	// combo: a charge up (the tell, until there's an animation), then three swings, each with its own marker, and a long recovery
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Boss|Combo", meta = (ClampMin = 1))
	int32 ComboSwings = 3;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Boss|Combo", meta = (ClampMin = 0.1))
	float ComboDamage = 1.5f;

	/** the boss glows and builds up for this long before the first swing */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Boss|Combo", meta = (ClampMin = 0.1, Units = "s"))
	float ComboChargeTime = 1.0f;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Boss|Combo")
	FLinearColor ChargeColor = FLinearColor(1.0f, 0.35f, 0.05f);

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Boss|Combo", meta = (ClampMin = 0.1))
	float ComboWindup = 0.6f;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Boss|Combo", meta = (ClampMin = 0, Units = "s"))
	float ComboSwingRecovery = 0.1f;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Boss|Combo", meta = (ClampMin = 0, Units = "s"))
	float ComboFinisherRecovery = 1.0f;

	// ground slam: a rectangle straight ahead of the boss
	/** both swords go up over the warning and are on the floor at its last frame */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Boss|Slam")
	TObjectPtr<UAnimSequence> SlamRaiseClip;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Boss|Slam")
	TObjectPtr<UAnimSequence> SlamRecoverClip;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Boss|Slam", meta = (ClampMin = 0, Units = "cm"))
	float SlamLength = 700.0f;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Boss|Slam", meta = (ClampMin = 0, Units = "cm"))
	float SlamWidth = 320.0f;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Boss|Slam", meta = (ClampMin = 0.1))
	float SlamDamage = 1.75f;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Boss|Slam", meta = (ClampMin = 0.1, Units = "s"))
	float SlamWindup = 1.4f;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Boss|Slam", meta = (ClampMin = 0, Units = "s"))
	float SlamRecovery = 1.2f;

	// spin: warning ring, then the boss whirls after the player and hits everything near it a few times
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Boss|Spin", meta = (ClampMin = 0, Units = "cm"))
	float SpinRadius = 380.0f;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Boss|Spin", meta = (ClampMin = 0.1))
	float SpinDamage = 0.75f;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Boss|Spin", meta = (ClampMin = 0.1, Units = "s"))
	float SpinWindup = 1.1f;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Boss|Spin", meta = (ClampMin = 0.2, Units = "s"))
	float SpinDuration = 3.0f;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Boss|Spin", meta = (ClampMin = 0.1, Units = "s"))
	float SpinHitInterval = 0.65f;

	/** full turns per second */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Boss|Spin", meta = (ClampMin = 0.1))
	float SpinRevsPerSecond = 4.0f;

	/** walk speed is multiplied by this while it tornadoes at the player */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Boss|Spin", meta = (ClampMin = 1))
	float SpinSpeedMultiplier = 1.15f;

	// leap: marks where the player stands, then jumps there and lands with a ring
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Boss|Leap")
	TObjectPtr<UAnimSequence> LeapWindupClip;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Boss|Leap")
	TObjectPtr<UAnimSequence> LeapAirClip;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Boss|Leap")
	TObjectPtr<UAnimSequence> LeapLandClip;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Boss|Leap", meta = (ClampMin = 0, Units = "cm"))
	float LeapRadius = 340.0f;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Boss|Leap", meta = (ClampMin = 0.1))
	float LeapDamage = 2.25f;

	/** time the marker sits on the floor before the jump */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Boss|Leap", meta = (ClampMin = 0.1, Units = "s"))
	float LeapWindup = 1.1f;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Boss|Leap", meta = (ClampMin = 0.2, Units = "s"))
	float LeapAirTime = 0.7f;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Boss|Leap", meta = (ClampMin = 0, Units = "cm"))
	float LeapHeight = 450.0f;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Boss|Leap", meta = (ClampMin = 0, Units = "s"))
	float LeapRecovery = 1.2f;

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

	// weak point: the back is always softer
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Boss|Weak Point", meta = (ClampMin = 1))
	float RearDamageMultiplier = 1.75f;

	/** width in degrees of the soft spot centered straight behind the boss */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Boss|Weak Point", meta = (ClampMin = 10, ClampMax = 360, Units = "deg"))
	float RearArc = 120.0f;

	// walls: slabs around the player that cut up the arena and give cover from the laser
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Boss|Walls", meta = (ClampMin = 1))
	int32 WallCount = 4;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Boss|Walls", meta = (ClampMin = 0, Units = "cm"))
	float WallLength = 380.0f;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Boss|Walls", meta = (ClampMin = 0, Units = "cm"))
	float WallThickness = 70.0f;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Boss|Walls", meta = (ClampMin = 0, Units = "cm"))
	float WallHeight = 260.0f;

	/** the walls go up midway between these distances from the player */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Boss|Walls")
	FVector2D WallDistance = FVector2D(350.0f, 550.0f);

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Boss|Walls", meta = (ClampMin = 0.1, Units = "s"))
	float WallWindup = 1.2f;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Boss|Walls", meta = (ClampMin = 1, Units = "s"))
	float WallLifetime = 14.0f;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Boss|Walls", meta = (ClampMin = 0, Units = "s"))
	float WallRecovery = 0.8f;

	/** flat damage for being caught by a wall as it erupts, or for walking into a standing one */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Boss|Walls", meta = (ClampMin = 0))
	float WallDamage = 60.0f;

	/** walls leave the same target alone for this long, shared between all of them */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Boss|Walls", meta = (ClampMin = 0.1, Units = "s"))
	float WallHitInterval = 1.5f;

	// laser: a beam the length of the arena sweeps a full circle. walls block it, rolling through it works
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Boss|Laser", meta = (ClampMin = 0, Units = "cm"))
	float LaserLength = 1600.0f;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Boss|Laser", meta = (ClampMin = 0, Units = "cm"))
	float LaserWidth = 130.0f;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Boss|Laser", meta = (ClampMin = 0.1))
	float LaserDamage = 1.0f;

	/** the beam sits still and glows for this long before it starts sweeping */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Boss|Laser", meta = (ClampMin = 0.1, Units = "s"))
	float LaserWindup = 1.3f;

	/** time for one full circle */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Boss|Laser", meta = (ClampMin = 0.5, Units = "s"))
	float LaserDuration = 7.6f;

	/** the same target can't be hit again for this long, so one pass isn't a death sentence */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Boss|Laser", meta = (ClampMin = 0.1, Units = "s"))
	float LaserHitInterval = 1.4f;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Boss|Laser", meta = (ClampMin = 0, Units = "s"))
	float LaserRecovery = 1.0f;

private:

	float ModifyBossDamage(float Damage, AActor* Causer);

	/** marks a pattern as running and kicks off its first step. the callers check range and timing */
	void RunPattern(EDevourBossPattern Type);

	void BeginWalls();
	void SpawnWalls();
	void ClearWalls();
	/** hurts the target unless a wall already did within the interval */
	void WallHit(AActor* Target);
	/** runs while any wall is up, looking for someone walking into one */
	void TickWalls();
	/** moves someone out of the footprint of a wall about to erupt. false if there is nowhere to put them */
	bool PushOutOfWall(AActor* Target, const FVector& Center, const FQuat& Rotation);

	void BeginLaser();
	void StartLaserSweep();
	void TickLaser();
	void LaserHit();
	void EndLaser();

	/** swaps the glow overlay to this color. one material is shared by every glow */
	void ShowGlow(const FLinearColor& Color, float Strength);

	struct FWallPlan
	{
		FVector Center;
		float Yaw;
	};
	TArray<FWallPlan> WallPlans;
	TArray<TWeakObjectPtr<ADevourBossWall>> Walls;
	TMap<TWeakObjectPtr<AActor>, double> WallNextHit;
	FTimerHandle WallTimer;

	TWeakObjectPtr<ADevourGroundMarker> LaserMarker;
	TMap<TWeakObjectPtr<AActor>, double> LaserNextHit;
	float LaserElapsed = 0.0f;
	float LaserDir = 1.0f;
	FTimerHandle LaserTimer;

	void BeginLeapSlam();
	void LeapJump();
	void LeapLand();

	void BeginSummon();
	void SummonSpawn();
	int32 CountLivingAdds();

	FVector LeapTarget = FVector::ZeroVector;

	/** nearest point on the navmesh to Desired. true with Desired unchanged when the level has no navmesh at all, false when there is one but nothing close enough */
	bool ProjectToNav(const FVector& Desired, FVector& Out, float Extent = 300.0f) const;
	TArray<TWeakObjectPtr<ADevourEnemy>> Adds;

	UFUNCTION()
	void HandleBossHealth(UDevourHealthComponent* HealthComp, float NewHealth, float Delta);

	UFUNCTION()
	void HandleBossDeath(UDevourHealthComponent* HealthComp, AActor* Killer);

	void EnterPhaseTwo();
	void FinishPattern();
	void FaceTarget();
	float GapScale() const { return Phase >= 2 ? PhaseTwoCooldownScale : 1.0f; }

	void BeginCombo();
	void RunComboSwing();
	void TickCharge();
	void EndCharge();

	void BeginGroundSlam();
	void SlamHit();
	// the lane as it was shown, the hit uses the same one
	FVector SlamCenter = FVector::ZeroVector;
	float SlamYaw = 0.0f;

	/** debug label over the boss. replaces the previous one */
	void ShowLabel(const FString& Text, float Duration);

	/** damages everything in the overlaps that isn't an enemy */
	void DamageOverlaps(const TArray<FOverlapResult>& Overlaps, float Damage);

	void BeginSpin();
	void StartSpinning();
	void TickSpin();
	void SpinHit();
	/** puts speed and facing back to normal. safe to call when not spinning */
	void StopSpinning();
	TWeakObjectPtr<ADevourGroundMarker> SpinMarker;
	bool bSpinning = false;
	bool bSpinSavedOrient = false;
	bool bSpinSavedControllerYaw = false;

	/** warning disc on the floor under the boss, fades toward red over Lifetime */
	ADevourGroundMarker* SpawnRing(float Radius, float Lifetime, const FVector* Center = nullptr);

	int32 Phase = 1;
	bool bPatternActive = false;
	bool bDead = false;
	int32 ComboStep = 0;
	int32 OrderStep = 0;
	EDevourBossPattern LastPattern = EDevourBossPattern::Combo;
	double NextPatternTime = 0.0;

	FTimerHandle PatternTimer;
	FTimerHandle SpinTimer;
	FTimerHandle ChargeTimer;
	float ChargeElapsed = 0.0f;

	UPROPERTY(Transient)
	TObjectPtr<UMaterialInstanceDynamic> ChargeMaterial;
	float SpinElapsed = 0.0f;
	float SpinNextHit = 0.0f;
};
