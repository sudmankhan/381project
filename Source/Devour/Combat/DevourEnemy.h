#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Character.h"
#include "DevourFormComponent.h"
#include "DevourAberrationComponent.h"
#include "DevourEnemy.generated.h"

class UDevourHealthComponent;
class UDevourMeleeComponent;
class UDevourHitFeedbackComponent;
class UAnimMontage;

UENUM(BlueprintType)
enum class EDevourEnemyTier : uint8
{
	Regular,
	Elite
};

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

	UFUNCTION(BlueprintPure, Category = "Enemy")
	EDevourEnemyTier GetTier() const { return Tier; }

	// Preserve authored elite rewards when respawning enemies in later waves.
	void ConfigureWaveEnemy(EDevourEnemyTier InTier, EDevourForm InForm, EDevourAberration InAberration);
	void SetRequiresDevour(bool bValue) { bRequiresDevour = bValue; }
	EDevourForm GetGrantedForm() const { return GrantedForm; }
	EDevourAberration GetGrantedAberration() const { return GrantedAberration; }

	/** dead elite whose corpse is still around. only these can be devoured */
	UFUNCTION(BlueprintPure, Category = "Enemy")
	bool IsDevourable() const { return bDevourable; }

	/** passive enemies never chase or attack, tick on for tutorial dummies */
	UFUNCTION(BlueprintPure, Category = "Enemy")
	bool IsPassive() const { return bPassive; }

	/** designated elite: the wave system holds the next wave until this corpse is devoured. elites only, a regular can't be devoured */
	bool RequiresDevourToAdvance() const { return bRequiresDevour && Tier == EDevourEnemyTier::Elite; }

	/** hand the elite's traits to the eater and remove the corpse. false if not devourable */
	UFUNCTION(BlueprintCallable, Category = "Enemy")
	bool Devour(AActor* Eater);

protected:

	/** what an elite gives up when devoured. stand-ins until classes exist */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Enemy|Devour")
	EDevourForm GrantedForm = EDevourForm::Base;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Enemy|Devour")
	EDevourAberration GrantedAberration = EDevourAberration::None;

	virtual void BeginPlay() override;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Enemy")
	EDevourEnemyTier Tier = EDevourEnemyTier::Regular;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Enemy|AI")
	bool bPassive = false;

	/** tutorial gate. its corpse never expires and the next wave waits for the devour */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Enemy|Devour")
	bool bRequiresDevour = false;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Enemy|Death", meta = (ClampMin = 0, Units = "s"))
	float CorpseLifetime = 5.0f;

	/** elites hang around longer so there's time to reach them */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Enemy|Death", meta = (ClampMin = 0, Units = "s"))
	float EliteCorpseLifetime = 30.0f;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Enemy|Hit React")
	TObjectPtr<UAnimMontage> HitReactLight;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Enemy|Hit React")
	TObjectPtr<UAnimMontage> HitReactHeavy;

	/** fraction of max hp in one hit that counts as heavy */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Enemy|Hit React", meta = (ClampMin = 0, ClampMax = 1))
	float HeavyHitFraction = 0.3f;

	/** floor marker over the hit area while the swing winds up */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Enemy|Telegraph")
	bool bShowTelegraph = true;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Enemy|Telegraph")
	FLinearColor TelegraphStartColor = FLinearColor(1.0f, 0.8f, 0.1f, 0.15f);

	/** where the marker ends up as the hit lands */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Enemy|Telegraph")
	FLinearColor TelegraphEndColor = FLinearColor(1.0f, 0.1f, 0.05f, 0.6f);

	/** bp hook for windup sfx / anim pose. duration is the time until the hit */
	UFUNCTION(BlueprintImplementableEvent, Category = "Enemy")
	void OnTelegraphStarted(float Duration);

	/** bp hook for hit flash / sfx */
	UFUNCTION(BlueprintImplementableEvent, Category = "Enemy")
	void OnDamaged(float NewHealth, float Delta);

	/** runs before ragdoll kicks in */
	UFUNCTION(BlueprintImplementableEvent, Category = "Enemy")
	void OnKilled(AActor* Killer);

private:

	bool bDevourable = false;

	UFUNCTION()
	void HandleHealthChanged(UDevourHealthComponent* HealthComp, float NewHealth, float Delta);

	UFUNCTION()
	void HandleDeath(UDevourHealthComponent* HealthComp, AActor* Killer);

	UFUNCTION()
	void HandleAttackStarted();

	UFUNCTION()
	void HandleSwingEnded(int32 HitCount, bool bAberration);

	UFUNCTION()
	void HandleAttackCancelled();

	void ClearTelegraph();

	TWeakObjectPtr<class ADevourGroundMarker> Telegraph;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Components", meta = (AllowPrivateAccess = "true"))
	TObjectPtr<UDevourHealthComponent> Health;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Components", meta = (AllowPrivateAccess = "true"))
	TObjectPtr<UDevourMeleeComponent> Melee;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Components", meta = (AllowPrivateAccess = "true"))
	TObjectPtr<UDevourHitFeedbackComponent> HitFeedback;
};
