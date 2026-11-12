#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Character.h"
#include "DevourEnemy.generated.h"

class UDevourHealthComponent;
class UDevourMeleeComponent;
class UDevourHitFeedbackComponent;
class UAnimMontage;

// placeable as is. no ai yet, melee comp is already on for it
UCLASS()
class ADevourEnemy : public ACharacter
{
	GENERATED_BODY()

public:

	ADevourEnemy();

	UFUNCTION(BlueprintPure, Category = "Enemy")
	UDevourHealthComponent* GetHealth() const { return Health; }

	UFUNCTION(BlueprintPure, Category = "Enemy")
	UDevourMeleeComponent* GetMelee() const { return Melee; }

protected:

	virtual void BeginPlay() override;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Enemy|Death", meta = (ClampMin = 0, Units = "s"))
	float CorpseLifetime = 5.0f;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Enemy|Hit React")
	TObjectPtr<UAnimMontage> HitReactLight;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Enemy|Hit React")
	TObjectPtr<UAnimMontage> HitReactHeavy;

	/** fraction of max hp in one hit that counts as heavy */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Enemy|Hit React", meta = (ClampMin = 0, ClampMax = 1))
	float HeavyHitFraction = 0.3f;

	/** bp hook for hit flash / sfx */
	UFUNCTION(BlueprintImplementableEvent, Category = "Enemy")
	void OnDamaged(float NewHealth, float Delta);

	/** runs before ragdoll kicks in */
	UFUNCTION(BlueprintImplementableEvent, Category = "Enemy")
	void OnKilled(AActor* Killer);

private:

	UFUNCTION()
	void HandleHealthChanged(UDevourHealthComponent* HealthComp, float NewHealth, float Delta);

	UFUNCTION()
	void HandleDeath(UDevourHealthComponent* HealthComp, AActor* Killer);

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Components", meta = (AllowPrivateAccess = "true"))
	TObjectPtr<UDevourHealthComponent> Health;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Components", meta = (AllowPrivateAccess = "true"))
	TObjectPtr<UDevourMeleeComponent> Melee;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Components", meta = (AllowPrivateAccess = "true"))
	TObjectPtr<UDevourHitFeedbackComponent> HitFeedback;
};
