#pragma once

#include "CoreMinimal.h"
#include "Components/ActorComponent.h"
#include "DevourFormComponent.h"
#include "TimerManager.h"
#include "DevourAberrationComponent.generated.h"

// per form special. what it does lives in the activate switch, this is just the numbers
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

// multipliers on the executioner's own attack, so form tuning carries over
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
};

DECLARE_DYNAMIC_MULTICAST_DELEGATE_OneParam(FDevourAberrationEvent, EDevourForm, Form);

// owns unlocks, cooldowns and the activate button. one aberration per form, cooldowns are tracked per form
UCLASS(ClassGroup = (Devour), meta = (BlueprintSpawnableComponent))
class UDevourAberrationComponent : public UActorComponent
{
	GENERATED_BODY()

public:

	UDevourAberrationComponent();

	/** base has none on purpose */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Aberrations")
	TMap<EDevourForm, FDevourAberrationData> Aberrations;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Aberrations|Cleave")
	FDevourCleaveSettings Cleave;

	UPROPERTY(BlueprintAssignable, Category = "Aberrations")
	FDevourAberrationEvent OnActivated;

	/** fires when the duration runs out, not for instant ones */
	UPROPERTY(BlueprintAssignable, Category = "Aberrations")
	FDevourAberrationEvent OnEnded;

	/** uses whatever form is equipped. false if locked, cooling down, mid swing or dead */
	UFUNCTION(BlueprintCallable, Category = "Aberrations")
	bool TryActivate();

	/** temp until elites grant these */
	UFUNCTION(BlueprintCallable, Category = "Aberrations")
	void Unlock(EDevourForm Form);

	UFUNCTION(BlueprintCallable, Category = "Aberrations")
	void UnlockAll();

	UFUNCTION(BlueprintPure, Category = "Aberrations")
	bool IsUnlocked(EDevourForm Form) const { return Unlocked.Contains(Form); }

	UFUNCTION(BlueprintPure, Category = "Aberrations")
	bool HasAberration(EDevourForm Form) const { return Aberrations.Contains(Form); }

	UFUNCTION(BlueprintPure, Category = "Aberrations")
	float GetCooldownRemaining(EDevourForm Form) const;

	UFUNCTION(BlueprintPure, Category = "Aberrations")
	bool IsAberrationActive() const { return bActive; }

	/** the equipped form's, null for base */
	const FDevourAberrationData* GetCurrentData() const;

	EDevourForm GetCurrentForm() const;

protected:

	virtual void EndPlay(const EEndPlayReason::Type EndPlayReason) override;

private:

	void EndActive();

	// false if the swing couldn't start, so the cooldown isn't spent
	bool DoCleave();

	UPROPERTY(Transient)
	TSet<EDevourForm> Unlocked;

	// world time each form's aberration is ready again
	TMap<EDevourForm, double> ReadyTime;

	bool bActive = false;
	EDevourForm ActiveForm = EDevourForm::Base;
	FTimerHandle ActiveTimer;
};
