#pragma once

#include "CoreMinimal.h"
#include "Components/ActorComponent.h"
#include "GameFramework/DamageType.h"
#include "DevourHealthComponent.generated.h"

class UDevourHealthComponent;
class AController;

DECLARE_DYNAMIC_MULTICAST_DELEGATE_ThreeParams(FDevourHealthChanged, UDevourHealthComponent*, HealthComp, float, NewHealth, float, Delta);
DECLARE_DYNAMIC_MULTICAST_DELEGATE_TwoParams(FDevourDeath, UDevourHealthComponent*, HealthComp, AActor*, Killer);

// lets something rewrite incoming damage before it lands. return the new amount, 0 cancels
DECLARE_DELEGATE_RetVal_TwoParams(float, FDevourDamageModifier, float /*Damage*/, AActor* /*Causer*/);

/** damage that ignores roll i-frames. elite and boss auto attacks use it, they are the stat check */
UCLASS()
class UDevourUndodgeableDamage : public UDamageType
{
	GENERATED_BODY()
};

// hooks the engine's damage event, so anything calling ApplyDamage just works
UCLASS(ClassGroup = (Devour), meta = (BlueprintSpawnableComponent))
class UDevourHealthComponent : public UActorComponent
{
	GENERATED_BODY()

public:

	UDevourHealthComponent();

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Health", meta = (ClampMin = 1))
	float MaxHealth = 100.0f;

	UPROPERTY(BlueprintAssignable, Category = "Health")
	FDevourHealthChanged OnHealthChanged;

	/** Actual restored health only; maximum-health bonuses do not trigger this. */
	UPROPERTY(BlueprintAssignable, Category = "Health")
	FDevourHealthChanged OnHealed;

	/** fires once */
	UPROPERTY(BlueprintAssignable, Category = "Health")
	FDevourDeath OnDeath;

	/** single slot, carapace owns it while parrying */
	FDevourDamageModifier DamageModifier;

	/** i-frames. every hit is ignored while set, no damage type gets through. separate from the modifier slot so a roll can't fight carapace */
	UFUNCTION(BlueprintCallable, Category = "Health")
	void SetInvulnerable(bool bValue) { bInvulnerable = bValue; }

	UFUNCTION(BlueprintPure, Category = "Health")
	bool IsInvulnerable() const { return bInvulnerable; }

	/** the form passive. applied after the modifier slot, so it stacks with carapace */
	void SetFormDamageTakenMultiplier(float Multiplier) { FormDamageTakenMultiplier = FMath::Max(Multiplier, 0.0f); }

	UFUNCTION(BlueprintPure, Category = "Health")
	float GetHealth() const { return Health; }

	UFUNCTION(BlueprintPure, Category = "Health")
	float GetHealthFraction() const { return MaxHealth > 0.0f ? Health / MaxHealth : 0.0f; }

	UFUNCTION(BlueprintPure, Category = "Health")
	bool IsDead() const { return bIsDead; }

	/** raises the cap and the current health by the same amount, so it isn't a dilution */
	UFUNCTION(BlueprintCallable, Category = "Health")
	void AddMaxHealth(float Amount);

	/** no-op once dead */
	UFUNCTION(BlueprintCallable, Category = "Health")
	void Heal(float Amount);

protected:

	virtual void BeginPlay() override;

private:

	UFUNCTION()
	void HandleTakeAnyDamage(AActor* DamagedActor, float Damage, const UDamageType* DamageType, AController* InstigatedBy, AActor* DamageCauser);

	float Health = 0.0f;
	bool bIsDead = false;
	bool bInvulnerable = false;
	float FormDamageTakenMultiplier = 1.0f;
};
