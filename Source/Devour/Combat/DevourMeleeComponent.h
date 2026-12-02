#pragma once

#include "CoreMinimal.h"
#include "Components/ActorComponent.h"
#include "TimerManager.h"
#include "DevourMeleeComponent.generated.h"

class UAnimMontage;
class UDevourHealthComponent;
class UAnimSequenceBase;

UENUM(BlueprintType)
enum class EDevourHitShape : uint8
{
	Sphere,
	Box
};

// all tuning for one attack lives here so forms can swap it wholesale
USTRUCT(BlueprintType)
struct FDevourMeleeAttack
{
	GENERATED_BODY()

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Attack", meta = (ClampMin = 0))
	float Damage = 25.0f;

	/** distance from owner to sphere center */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Attack", meta = (ClampMin = 0, Units = "cm"))
	float Range = 120.0f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Attack", meta = (ClampMin = 1, Units = "cm"))
	float Radius = 90.0f;

	/** press to hit delay */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Attack", meta = (ClampMin = 0, Units = "s"))
	float WindupTime = 0.2f;

	/** lockout after the hit */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Attack", meta = (ClampMin = 0, Units = "s"))
	float RecoveryTime = 0.35f;

	/** only bulwark sources set this, every other form, class and boss move leaves it at 0 */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Attack", meta = (ClampMin = 0, Units = "cm/s"))
	float KnockbackImpulse = 0.0f;

	/** sphere sits Range out front with Radius. box runs from the owner out to BoxLength, BoxWidth wide */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Attack|Shape")
	EDevourHitShape Shape = EDevourHitShape::Sphere;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Attack|Shape", meta = (ClampMin = 1, Units = "cm", EditCondition = "Shape == EDevourHitShape::Box"))
	float BoxLength = 300.0f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Attack|Shape", meta = (ClampMin = 1, Units = "cm", EditCondition = "Shape == EDevourHitShape::Box"))
	float BoxWidth = 80.0f;

	/** nearest targets first, 0 = everything in the shape. a long box with a cap is the piercing line */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Attack|Shape", meta = (ClampMin = 0))
	int32 MaxTargets = 0;

	/** lands on the target the swing began on, ignoring i-frames, position and range at impact. enemy elite and boss autos */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Attack|Commit")
	bool bUndodgeable = false;

	/** the hit volume is fixed when the swing starts, so it lands where the telegraph showed even if the owner turns */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Attack|Commit")
	bool bCommitAim = false;

	/** optional. with a hit notify in it the notify lands the hit, otherwise the windup timer does */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Attack")
	TObjectPtr<UAnimMontage> Montage = nullptr;

	/** Attack section length in montage seconds, excluding an optional visual return to idle. Zero uses the full montage. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Attack", meta = (ClampMin = 0, Units = "s"))
	float AttackAnimationLength = 0.0f;

	/** Non-damaging connector, played only when this combo step has a queued successor. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Attack|Combo")
	TObjectPtr<UAnimMontage> ComboLinkMontage = nullptr;

	/** lets one clip serve several forms (fast beast, slow mauler) */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Attack", meta = (ClampMin = 0.1, ClampMax = 4))
	float PlayRate = 1.0f;
};

DECLARE_DYNAMIC_MULTICAST_DELEGATE(FDevourAttackStarted);
DECLARE_DYNAMIC_MULTICAST_DELEGATE(FDevourAttackCancelled);
DECLARE_DYNAMIC_MULTICAST_DELEGATE_TwoParams(FDevourAttackHit, AActor*, Target, FVector, ImpactPoint);
DECLARE_DYNAMIC_MULTICAST_DELEGATE_TwoParams(FDevourSwingResolved, int32, HitCount, bool, bAberration);

// timed sphere overlap, used by player and enemies
UCLASS(ClassGroup = (Devour), meta = (BlueprintSpawnableComponent))
class UDevourMeleeComponent : public UActorComponent
{
	GENERATED_BODY()

public:

	UDevourMeleeComponent();

	/** forms overwrite this at runtime */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Melee")
	FDevourMeleeAttack Attack;

	/** Idle time after recovery before the next click starts the combo over. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Melee|Combo", meta = (ClampMin = 0, Units = "s"))
	float ComboResetTime = 0.8f;

	/** Queued attacks blend into the next swing at this fraction of the clip, after its hit. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Melee|Combo", meta = (ClampMin = 0.1, ClampMax = 1))
	float ComboTransitionFraction = 0.55f;

	void ConfigureCombo(const TArray<FDevourMeleeAttack>& Attacks);
	void ResetCombo();

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Melee|Debug")
	bool bDebugDraw = false;

	UPROPERTY(BlueprintAssignable, Category = "Melee")
	FDevourAttackStarted OnAttackStarted;

	/** swing dropped before it landed or mid recovery, telegraphs clean up here */
	UPROPERTY(BlueprintAssignable, Category = "Melee")
	FDevourAttackCancelled OnAttackCancelled;

	/** upward part of a hit's launch, as a fraction of the knockback impulse */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Melee", meta = (ClampMin = 0, ClampMax = 2))
	float KnockbackLift = 0.25f;

	/** per target, hook vfx/sfx here */
	UPROPERTY(BlueprintAssignable, Category = "Melee")
	FDevourAttackHit OnAttackHit;

	/** once per swing at the hit frame, even on a whiff. camera shake and the like hook here */
	UPROPERTY(BlueprintAssignable, Category = "Melee")
	FDevourSwingResolved OnSwingResolved;

	/** Starts a swing or queues one next attack at any point during a combo swing. */
	UFUNCTION(BlueprintCallable, Category = "Melee")
	bool TryAttack();

	/** same swing with one-off numbers, used by aberrations */
	UFUNCTION(BlueprintCallable, Category = "Melee")
	bool TryAttackWith(const FDevourMeleeAttack& InAttack, bool bAberration = false);

	/** enemy swing aimed at a target. an undodgeable attack stays locked on it, the target is only read at impact */
	bool TryAttackWithTarget(const FDevourMeleeAttack& InAttack, AActor* Target, bool bAberration = false);

	/** debug lines of the volume a swing would hit from the owner's current pose */
	void DrawHitShape(const FDevourMeleeAttack& InAttack, const FColor& Color, float Duration = 0.75f) const;

	UFUNCTION(BlueprintPure, Category = "Melee")
	bool IsAttacking() const { return bIsAttacking; }

	UFUNCTION(BlueprintPure, Category = "Melee|Combo")
	bool IsComboLinking() const { return bIsLinkingCombo; }

	/** the current swing's hit has landed, so only recovery is left */
	bool IsInRecovery() const { return bIsAttacking && bHitResolved; }

	/** numbers of the swing in progress, differs from Attack for one-off swings */
	const FDevourMeleeAttack& GetActiveAttack() const { return ActiveAttack; }

	/** Queued combo spacing, or full swing and recovery for a standalone attack. */
	UFUNCTION(BlueprintPure, Category = "Melee")
	float GetSwingTime() const;

	/** drops the current swing (montage, timers, queued combo). player side only, enemies are never interrupted. false if nothing was swinging */
	UFUNCTION(BlueprintCallable, Category = "Melee")
	bool CancelAttack();

	/** called by the hit notify. ignored if not mid swing or already hit */
	void ResolveHit();
	void ResolveAnimationHit(const UAnimSequenceBase* Animation);

	/** stacks on the form's play rate, so buffs don't fight form swaps. 1 = normal */
	UFUNCTION(BlueprintCallable, Category = "Melee")
	void SetAttackSpeedMultiplier(float Multiplier);

	UFUNCTION(BlueprintPure, Category = "Melee")
	float GetAttackSpeedMultiplier() const { return AttackSpeedMultiplier; }

	/** scales reach (sphere distance) for normal swings. aberration swings bring their own numbers */
	UFUNCTION(BlueprintCallable, Category = "Melee")
	void SetRangeMultiplier(float Multiplier);

	UFUNCTION(BlueprintPure, Category = "Melee")
	float GetRangeMultiplier() const { return RangeMultiplier; }

	/** flat damage added to every hit on top of the attack's own number. progression sets it */
	UFUNCTION(BlueprintCallable, Category = "Melee")
	void SetFlatDamageBonus(float Bonus) { FlatDamageBonus = FMath::Max(Bonus, 0.0f); }

	UFUNCTION(BlueprintPure, Category = "Melee")
	float GetFlatDamageBonus() const { return FlatDamageBonus; }

	/** scales every hit after the flat bonus, quake included. the skip devour buff uses it */
	UFUNCTION(BlueprintCallable, Category = "Melee")
	void SetDamageMultiplier(float Multiplier) { DamageMultiplier = FMath::Max(Multiplier, 0.0f); }

	UFUNCTION(BlueprintPure, Category = "Melee")
	float GetDamageMultiplier() const { return DamageMultiplier; }

protected:

	virtual void BeginPlay() override;

	virtual void EndPlay(const EEndPlayReason::Type EndPlayReason) override;

private:

	void EndAttack();
	void OpenComboTransition();
	void TryAdvanceCombo();
	void FinishComboLink();

	UFUNCTION()
	void HandleOwnerDeath(UDevourHealthComponent* HealthComp, AActor* Killer);

	static bool HasHitNotify(const UAnimMontage* Montage);

	// what the current swing actually uses
	FDevourMeleeAttack ActiveAttack;

	// fixed at swing start for committed attacks
	TWeakObjectPtr<AActor> CommittedTarget;
	FVector CommittedOrigin = FVector::ZeroVector;
	FVector CommittedForward = FVector::ForwardVector;

	UPROPERTY(Transient)
	TArray<FDevourMeleeAttack> ComboAttacks;

	int32 NextComboAttack = 0;
	double ComboExpiresAt = 0.0;
	bool bComboInputQueued = false;
	bool bComboTransitionOpen = false;
	bool bIsLinkingCombo = false;
	double SwingStartedAt = 0.0;

	UPROPERTY(Transient)
	TObjectPtr<UAnimMontage> ActiveComboLink;

	bool bActiveAberration = false;
	bool bIsAttacking = false;
	bool bHitResolved = false;

	// true when the montage's notify lands the hit instead of the timer
	bool bNotifyDriven = false;
	float AttackSpeedMultiplier = 1.0f;
	float RangeMultiplier = 1.0f;
	float FlatDamageBonus = 0.0f;
	float DamageMultiplier = 1.0f;
	FTimerHandle HitTimer;
	FTimerHandle RecoveryTimer;
	FTimerHandle ComboTransitionTimer;
	FTimerHandle ComboLinkTimer;
};
