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

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Cleave", meta = (ClampMin = 0))
	float KnockbackMultiplier = 1.5f;

	/** below 1 so the big swing reads as a windup you can be punished for */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Cleave", meta = (ClampMin = 0.1))
	float PlayRateMultiplier = 0.8f;

	/** perk: normal swings reach further while the aberration is active (its Duration) */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Cleave", meta = (ClampMin = 1))
	float RangeBuffMultiplier = 1.5f;
};

DECLARE_DYNAMIC_MULTICAST_DELEGATE_OneParam(FDevourAberrationEvent, EDevourAberration, Aberration);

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

	UPROPERTY(BlueprintAssignable, Category = "Aberrations")
	FDevourAberrationEvent OnEquipped;

	UPROPERTY(BlueprintAssignable, Category = "Aberrations")
	FDevourAberrationEvent OnActivated;

	/** fires when the duration runs out, not for instant ones */
	UPROPERTY(BlueprintAssignable, Category = "Aberrations")
	FDevourAberrationEvent OnEnded;

	/** uses the equipped aberration. false if none, cooling down, mid swing or dead */
	UFUNCTION(BlueprintCallable, Category = "Aberrations")
	bool TryActivate();

	/** None empties the slot. an effect already running finishes on its own */
	UFUNCTION(BlueprintCallable, Category = "Aberrations")
	void Equip(EDevourAberration Aberration);

	UFUNCTION(BlueprintPure, Category = "Aberrations")
	EDevourAberration GetEquipped() const { return Equipped; }

	UFUNCTION(BlueprintPure, Category = "Aberrations")
	float GetCooldownRemaining(EDevourAberration Aberration) const;

	UFUNCTION(BlueprintPure, Category = "Aberrations")
	bool IsAberrationActive() const { return bActive; }

	/** null when the slot is empty */
	const FDevourAberrationData* GetEquippedData() const { return Aberrations.Find(Equipped); }

protected:

	virtual void EndPlay(const EEndPlayReason::Type EndPlayReason) override;

private:

	void EndActive();

	// cleave's perk, applies to whatever weapon is equipped
	void ApplyRangeBuff();

	// false if the swing couldn't start, so the cooldown isn't spent
	bool DoCleave();

	EDevourAberration Equipped = EDevourAberration::None;

	// world time each aberration is ready again
	TMap<EDevourAberration, double> ReadyTime;

	bool bActive = false;
	EDevourAberration ActiveAberration = EDevourAberration::None;
	FTimerHandle ActiveTimer;
};
