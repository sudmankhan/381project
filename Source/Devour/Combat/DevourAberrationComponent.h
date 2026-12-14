#pragma once

#include "CoreMinimal.h"
#include "Components/ActorComponent.h"
#include "TimerManager.h"
#include "DevourAberrationComponent.generated.h"

// aberrations are their own thing, not tied to a form. any of them works with any form
UENUM(BlueprintType)
enum class EDevourAberration : uint8
{
	None,
	Cleave,
	Feast,
	Quake,
	Carapace
};

USTRUCT(BlueprintType)
struct FDevourAberrationData
{
	GENERATED_BODY()

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Aberration")
	FText DisplayName;

	/** starts on activation, so it ticks down during the effect too */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Aberration", meta = (ClampMin = 0, Units = "s"))
	float Cooldown = 20.0f;

	/** 0 = instant, no active window */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Aberration", meta = (ClampMin = 0, Units = "s"))
	float Duration = 0.0f;
};

// multipliers on whatever attack the equipped form has, so form tuning carries over
USTRUCT(BlueprintType)
struct FDevourCleaveSettings
{
	GENERATED_BODY()

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Cleave", meta = (ClampMin = 0))
	float DamageMultiplier = 2.0f;

	/** wide enough to catch whatever is flanking you, not just what's in front */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Cleave", meta = (ClampMin = 0.1))
	float RadiusMultiplier = 2.2f;

	/** below 1 so the big swing reads as a windup you can be punished for */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Cleave", meta = (ClampMin = 0.1))
	float PlayRateMultiplier = 0.8f;

	/** perk: normal swings reach further while the aberration is active (its Duration) */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Cleave", meta = (ClampMin = 1))
	float RangeBuffMultiplier = 1.5f;

	// added per executioner rank
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Cleave|Rank", meta = (ClampMin = 0))
	float DamagePerRank = 0.3f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Cleave|Rank", meta = (ClampMin = 0))
	float RadiusPerRank = 0.05f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Cleave|Rank", meta = (ClampMin = 0, Units = "s"))
	float DurationPerRank = 1.0f;
};

// dash, then a window of faster swings that heal a flat amount per hit
USTRUCT(BlueprintType)
struct FDevourFeastSettings
{
	GENERATED_BODY()

	/** exact distance covered, no matter the friction or braking */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Feast", meta = (ClampMin = 0, Units = "cm"))
	float DashDistance = 600.0f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Feast", meta = (ClampMin = 0.05, Units = "s"))
	float DashDuration = 0.25f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Feast", meta = (ClampMin = 1))
	float AttackSpeedMultiplier = 1.5f;

	/** flat, not a percentage. per target hit */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Feast", meta = (ClampMin = 0))
	float LifestealPerHit = 3.0f;

	// added per beast rank
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Feast|Rank", meta = (ClampMin = 0))
	float LifestealPerRank = 1.0f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Feast|Rank", meta = (ClampMin = 0))
	float AttackSpeedPerRank = 0.1f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Feast|Rank", meta = (ClampMin = 0, Units = "s"))
	float DurationPerRank = 1.0f;
};

// channeled slam down a rectangle in front of the owner. damage scales off the equipped form's attack
USTRUCT(BlueprintType)
struct FDevourQuakeSettings
{
	GENERATED_BODY()

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Quake", meta = (ClampMin = 0))
	float DamageMultiplier = 3.0f;

	/** how far the rectangle reaches from the owner */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Quake", meta = (ClampMin = 1, Units = "cm"))
	float Length = 400.0f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Quake", meta = (ClampMin = 1, Units = "cm"))
	float Width = 250.0f;

	/** total vertical size of the box */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Quake", meta = (ClampMin = 1, Units = "cm"))
	float Height = 100.0f;

	/** walk speed while channeling, 0.5 = 50% slower */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Quake", meta = (ClampMin = 0, ClampMax = 1))
	float ChannelMoveSpeedMultiplier = 0.25f;

	/** the hit lands at the end. the telegraph shows the whole time */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Quake", meta = (ClampMin = 0, Units = "s"))
	float ChannelTime = 3.0f;

	// per mauler rank. channel time shrinks, the rest grows
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Quake|Rank", meta = (ClampMin = 0))
	float DamagePerRank = 0.3f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Quake|Rank", meta = (ClampMin = 0, Units = "cm"))
	float LengthPerRank = 100.0f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Quake|Rank", meta = (ClampMin = 0, Units = "cm"))
	float WidthPerRank = 50.0f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Quake|Rank", meta = (ClampMin = 0, Units = "s"))
	float ChannelReductionPerRank = 0.25f;
};

// instant knockback wave around the owner, damage scales off the equipped form's attack
USTRUCT(BlueprintType)
struct FDevourCarapaceSettings
{
	GENERATED_BODY()

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Carapace", meta = (ClampMin = 0))
	float DamageMultiplier = 1.0f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Carapace", meta = (ClampMin = 1, Units = "cm"))
	float WaveRadius = 350.0f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Carapace", meta = (ClampMin = 0, Units = "cm/s"))
	float Knockback = 600.0f;

	/** upward part of the launch, as a fraction of the knockback */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Carapace", meta = (ClampMin = 0, ClampMax = 2))
	float KnockbackLift = 0.25f;

	// per bulwark rank
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Carapace|Rank", meta = (ClampMin = 0))
	float DamagePerRank = 0.25f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Carapace|Rank", meta = (ClampMin = 0, Units = "cm"))
	float RadiusPerRank = 50.0f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Carapace|Rank", meta = (ClampMin = 0, Units = "cm/s"))
	float KnockbackPerRank = 100.0f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Carapace|Rank", meta = (ClampMin = 0, Units = "s"))
	float CooldownReductionPerRank = 0.4f;
};

DECLARE_DYNAMIC_MULTICAST_DELEGATE_OneParam(FDevourAberrationEvent, EDevourAberration, Aberration);
DECLARE_DYNAMIC_MULTICAST_DELEGATE_OneParam(FDevourQuakeResolved, int32, HitCount);
DECLARE_DYNAMIC_MULTICAST_DELEGATE_OneParam(FDevourCarapaceResolved, int32, HitCount);

class ADevourGroundMarker;

// holds the one equipped aberration (set by devouring an elite, debug keys for now) and the RMB activation.
// cooldowns are tracked per aberration
UCLASS(ClassGroup = (Devour), meta = (BlueprintSpawnableComponent))
class UDevourAberrationComponent : public UActorComponent
{
	GENERATED_BODY()

public:

	UDevourAberrationComponent();

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Aberrations")
	TMap<EDevourAberration, FDevourAberrationData> Aberrations;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Aberrations|Cleave")
	FDevourCleaveSettings Cleave;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Aberrations|Feast")
	FDevourFeastSettings Feast;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Aberrations|Quake")
	FDevourQuakeSettings Quake;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Aberrations|Carapace")
	FDevourCarapaceSettings Carapace;

	UPROPERTY(BlueprintAssignable, Category = "Aberrations")
	FDevourAberrationEvent OnEquipped;

	UPROPERTY(BlueprintAssignable, Category = "Aberrations")
	FDevourAberrationEvent OnActivated;

	/** fires when the duration runs out, not for instant ones */
	UPROPERTY(BlueprintAssignable, Category = "Aberrations")
	FDevourAberrationEvent OnEnded;

	/** the slam landed, hit or not. camera shake hooks here */
	UPROPERTY(BlueprintAssignable, Category = "Aberrations")
	FDevourQuakeResolved OnQuakeResolved;

	/** the carapace wave went off, hit or not */
	UPROPERTY(BlueprintAssignable, Category = "Aberrations")
	FDevourCarapaceResolved OnCarapaceResolved;

	/** uses the equipped aberration. false if none, cooling down, mid swing or dead */
	UFUNCTION(BlueprintCallable, Category = "Aberrations")
	bool TryActivate();

	UFUNCTION(BlueprintCallable, Category = "Aberrations")
	bool UnlockAberration(EDevourAberration Aberration);

	UFUNCTION(BlueprintPure, Category = "Aberrations")
	bool IsAberrationUnlocked(EDevourAberration Aberration) const;

	/** Only learned powers can be equipped. Switching never resets a cooldown or active effect. */
	UFUNCTION(BlueprintCallable, Category = "Aberrations")
	void Equip(EDevourAberration Aberration);

	UFUNCTION(BlueprintPure, Category = "Aberrations")
	EDevourAberration GetEquipped() const { return Equipped; }

	UFUNCTION(BlueprintPure, Category = "Aberrations")
	float GetCooldownRemaining(EDevourAberration Aberration) const;

	UFUNCTION(BlueprintPure, Category = "Aberrations")
	bool IsAberrationActive() const { return bActive; }

	UFUNCTION(BlueprintPure, Category = "Aberrations")
	EDevourAberration GetActiveAberration() const { return bActive ? ActiveAberration : EDevourAberration::None; }

	/** true while quake is winding up, owner can't act */
	UFUNCTION(BlueprintPure, Category = "Aberrations")
	bool IsChanneling() const { return bChanneling; }
	/** Center of the last committed slam, used by presentation effects after resolution. */
	FVector GetQuakeImpactLocation() const;

	/** null when the slot is empty */
	const FDevourAberrationData* GetEquippedData() const { return Aberrations.Find(Equipped); }

protected:

	virtual void BeginPlay() override;
	virtual void TickComponent(float DeltaTime, ELevelTick TickType, FActorComponentTickFunction* ThisTickFunction) override;
	virtual void EndPlay(const EEndPlayReason::Type EndPlayReason) override;

private:

	void EndActive();

	// perks that ride on the running aberration, applies to whatever weapon is equipped
	void ApplyBuffs();

	// false if the swing couldn't start, so the cooldown isn't spent
	bool DoCleave();

	void DoFeast();
	void DoQuake();
	void ResolveQuake();
	void UpdateQuakeBox();
	void PlaceQuakeMarker(ADevourGroundMarker* Marker) const;
	void DoCarapace();

	UFUNCTION()
	void HandleAttackHit(AActor* Target, FVector ImpactPoint);

	// rank is read once on activation so a devour mid effect doesn't change numbers under it
	int32 ActiveRank = 0;
	float QuakeLength = 0.0f;
	float QuakeWidth = 0.0f;
	float QuakeDamageMult = 0.0f;
	float QuakeChannelTime = 0.0f;

	FTimerHandle QuakeTimer;
	TWeakObjectPtr<ADevourGroundMarker> QuakeMarker;
	FVector QuakeOrigin = FVector::ZeroVector;
	FQuat QuakeRotation = FQuat::Identity;
	bool bChanneling = false;
	float QuakeSavedSpeed = 0.0f;

	EDevourAberration Equipped = EDevourAberration::None;

	UPROPERTY(Transient)
	TSet<EDevourAberration> UnlockedAberrations;

	// world time each aberration is ready again
	TMap<EDevourAberration, double> ReadyTime;

	bool bActive = false;
	EDevourAberration ActiveAberration = EDevourAberration::None;
	FTimerHandle ActiveTimer;
};
