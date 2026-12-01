#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Character.h"
#include "DevourFormComponent.h"
#include "DevourAberrationComponent.h"
#include "DevourEnemyProfile.h"
#include "DevourMeleeComponent.h"
#include "DevourEnemyAnimComponent.h"
#include "TimerManager.h"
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

	/** player turned the corpse down. removes it with no reward so the wave gate still releases. false if not devourable */
	bool Skip();

	/** multiplies the enemy's own numbers by its class and tier. runs once, from the wave spawn or begin play */
	void ApplyClassProfile();

	// class behavior the ai asks about
	bool CanLunge() const { return bLunge; }
	bool IsLunging() const;
	float GetLungeRangeMin() const { return LungeMinRange; }
	float GetLungeRangeMax() const { return LungeMaxRange; }
	float GetLungeCooldown() const;
	float GetLungeTotalTime() const { return LungeWindup + LungeDuration; }
	void StartLunge(AActor* Target);
	void CancelLunge();

	/** elites only */
	bool HasSpecial() const;
	FDevourMeleeAttack BuildSpecialAttack() const;
	float GetSpecialCooldown() const;

	bool HasSuperArmor() const { return bSuperArmor; }
	bool IsGuardUp() const;

protected:

	/** what an elite gives up when devoured. stand-ins until classes exist */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Enemy|Devour")
	EDevourForm GrantedForm = EDevourForm::Base;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Enemy|Devour")
	EDevourAberration GrantedAberration = EDevourAberration::None;

	virtual void BeginPlay() override;

	/** for subclasses that skip the class profile and still want no flinch */
	void SetSuperArmor(bool bValue) { bSuperArmor = bValue; }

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

	/** this enemy's clips and sounds. an empty set keeps the anim blueprint and ragdoll death */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Enemy|Anim")
	FDevourEnemyAnimSet AnimSet;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Enemy|Hit React")
	TObjectPtr<UAnimMontage> HitReactLight;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Enemy|Hit React")
	TObjectPtr<UAnimMontage> HitReactHeavy;

	/** fraction of max hp in one hit that counts as heavy */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Enemy|Hit React", meta = (ClampMin = 0, ClampMax = 1))
	float HeavyHitFraction = 0.3f;

	/** off keeps the enemy's own numbers, no class or tier scaling. passive dummies never get it */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Enemy|Class")
	bool bApplyClassProfile = true;

	// elites stack these on top of the class numbers
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Enemy|Elite", meta = (ClampMin = 0.1))
	float EliteHealthMultiplier = 3.0f;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Enemy|Elite", meta = (ClampMin = 0.1))
	float EliteDamageMultiplier = 1.3f;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Enemy|Elite", meta = (ClampMin = 0.1))
	float EliteSpeedMultiplier = 1.1f;

	/** also scales reach and hit size */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Enemy|Elite", meta = (ClampMin = 0.5))
	float EliteScale = 1.3f;

	/** elite lunges come this much faster */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Enemy|Elite", meta = (ClampMin = 0.1))
	float EliteLungeCooldownMultiplier = 0.5f;

	// beast lunge
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Enemy|Lunge", meta = (ClampMin = 0, Units = "cm"))
	float LungeMinRange = 350.0f;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Enemy|Lunge", meta = (ClampMin = 0, Units = "cm"))
	float LungeMaxRange = 750.0f;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Enemy|Lunge", meta = (ClampMin = 0, Units = "s"))
	float LungeCooldownTime = 4.0f;

	/** crouch before the dash, the lane marker shows it */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Enemy|Lunge", meta = (ClampMin = 0.05, Units = "s"))
	float LungeWindup = 0.45f;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Enemy|Lunge", meta = (ClampMin = 0.05, Units = "s"))
	float LungeDuration = 0.2f;

	// bulwark guard
	/** total width of the guarded cone in front */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Enemy|Guard", meta = (ClampMin = 0, ClampMax = 360, Units = "deg"))
	float GuardArc = 140.0f;

	/** fraction of a guarded hit that still lands */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Enemy|Guard", meta = (ClampMin = 0, ClampMax = 1))
	float GuardDamageTaken = 0.2f;

	/** raw damage blocked before the guard breaks */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Enemy|Guard", meta = (ClampMin = 1))
	float GuardBreakDamage = 60.0f;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Enemy|Guard", meta = (ClampMin = 0, Units = "s"))
	float GuardBrokenTime = 2.0f;

	/** chip damage is forgotten after this long without a blocked hit */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Enemy|Guard", meta = (ClampMin = 0, Units = "s"))
	float GuardResetTime = 3.0f;

	/** bp hook, a hit was absorbed by the guard */
	UFUNCTION(BlueprintImplementableEvent, Category = "Enemy")
	void OnGuardBlocked(float Damage);

	/** bp hook, the guard just broke and the enemy is open */
	UFUNCTION(BlueprintImplementableEvent, Category = "Enemy")
	void OnGuardBroken();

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

	// set by the class profile
	bool bProfileApplied = false;
	bool bSuperArmor = false;
	bool bGuard = false;
	bool bLunge = false;
	bool bHasSpecial = false;
	FDevourSpecialSwing SpecialSwing;

	// lunge state
	void DoLungeDash();
	TWeakObjectPtr<AActor> LungeTarget;
	FTimerHandle LungeTimer;
	double LungeEndTime = 0.0;

	// guard state
	float ModifyIncomingDamage(float Damage, AActor* Causer);
	void BreakGuard();
	float GuardAbsorbed = 0.0f;
	double LastGuardHitTime = 0.0;
	double GuardBrokenUntil = 0.0;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Components", meta = (AllowPrivateAccess = "true"))
	TObjectPtr<UDevourHealthComponent> Health;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Components", meta = (AllowPrivateAccess = "true"))
	TObjectPtr<UDevourMeleeComponent> Melee;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Components", meta = (AllowPrivateAccess = "true"))
	TObjectPtr<UDevourHitFeedbackComponent> HitFeedback;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Components", meta = (AllowPrivateAccess = "true"))
	TObjectPtr<UDevourEnemyAnimComponent> AnimDriver;
};
