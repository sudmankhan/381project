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

	/** chases the player from any distance, no aggro or give up range */
	void SetHunting() { bHunting = true; }
	bool IsHunting() const { return bHunting; }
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

	/** elites only. the aberration swing, committed once it starts charging */
	bool HasSpecial() const;
	FDevourMeleeAttack BuildSpecialAttack() const;
	float GetSpecialCooldown() const;

	/** elite and boss autos come on a fixed interval */
	bool HasPacedAuto() const { return bPacedAuto; }

	/** the auto swing as the ai should start it: aim committed, wind-up never shorter than the telegraph floor */
	FDevourMeleeAttack BuildAutoAttack() const;

	/** how long an elite stands still after finishing its aberration, before any attack can start */
	float GetAberrationRest() const { return EliteAberrationRest; }

	/** seconds between the starts of two auto swings, 0 = no extra gap beyond recovery */
	float GetAutoInterval() const { return HasPacedAuto() ? EliteAutoInterval : 0.0f; }

	/** shortest wind-up any damaging enemy swing may have */
	float GetMinTelegraphTime() const { return MinTelegraphTime; }

	/** reach where the ai may start an auto swing. the range gate: out of this, no swing begins */
	float GetAutoReach() const;
	float GetSpecialReach() const;

	virtual void Tick(float DeltaSeconds) override;

	/** true while a block is ready: alive and the cooldown from the last block is over */
	bool IsGuardUp() const;
	/** seconds until the next block is ready, 0 when it already is */
	float GetBlockCooldownRemaining() const;
	/** makes the next block ready immediately */
	void RestoreGuard() { BlockReadyTime = 0.0; }
	bool IsBulwark() const { return bGuard; }
	/** guard stance wants the shield toward the player, ai asks where to stand to cover allies */
	float GetGuardArcDegrees() const { return GuardArc; }
	float GetGuardCoverDistance() const { return GuardCoverDistance; }
	float GetGuardAllyRange() const { return GuardAllyRange; }

protected:

	/** plays a one off clip on the anim driver, for moves that aren't a plain swing */
	void PlayEnemyClip(class UAnimSequence* Clip, float Duration) { AnimDriver->PlayClip(Clip, Duration); }

	/** what an elite gives up when devoured. stand-ins until classes exist */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Enemy|Devour")
	EDevourForm GrantedForm = EDevourForm::Base;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Enemy|Devour")
	EDevourAberration GrantedAberration = EDevourAberration::None;

	virtual void BeginPlay() override;

	/** for subclasses that skip the class profile (the boss) and still want the paced autos */
	void SetPacedAuto(bool bValue) { bPacedAuto = bValue; }

	/** fast classes get their wind-up raised to this, long enough to see the marker and step out or roll */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Enemy|Telegraph", meta = (ClampMin = 0, Units = "s"))
	float MinTelegraphTime = 0.6f;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Enemy")
	EDevourEnemyTier Tier = EDevourEnemyTier::Regular;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Enemy|AI")
	bool bPassive = false;

	bool bHunting = false;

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

	// hit reactions are cosmetic. they never interrupt a swing, a lunge or movement, and are skipped while the enemy is acting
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

	/** below 1 so the player can out-walk a chasing elite once they disengage */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Enemy|Elite", meta = (ClampMin = 0.1))
	float EliteSpeedMultiplier = 1.0f;

	/** start to start gap between elite auto swings. long enough for the player to attack freely in between */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Enemy|Elite", meta = (ClampMin = 0, Units = "s"))
	float EliteAutoInterval = 2.5f;

	/** rest after an aberration ends, counted from the end of its recovery. the player's window to hit back */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Enemy|Elite", meta = (ClampMin = 0, Units = "s"))
	float EliteAberrationRest = 2.5f;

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

	// bulwark guard. it negates exactly one attack that comes from inside the front arc, then the guard is down
	// for BlockCooldown seconds and everything lands. flanking and rear hits always land. the arc is measured against
	// where the damage came from, so a piercing line from the front still hurts what stands behind the bulwark
	/** seconds after a block before the bulwark can block again */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Enemy|Guard", meta = (ClampMin = 0, Units = "s"))
	float BlockCooldown = 5.0f;

	/** total width of the guarded cone in front */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Enemy|Guard", meta = (ClampMin = 0, ClampMax = 360, Units = "deg"))
	float GuardArc = 160.0f;

	/** how far in front of an ally the bulwark tries to stand, between it and the player */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Enemy|Guard", meta = (ClampMin = 0, Units = "cm"))
	float GuardCoverDistance = 220.0f;

	/** looks for allies to cover inside this */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Enemy|Guard", meta = (ClampMin = 0, Units = "cm"))
	float GuardAllyRange = 1500.0f;

	/** bp hook, a hit was absorbed by the guard */
	UFUNCTION(BlueprintImplementableEvent, Category = "Enemy")
	void OnGuardBlocked(float Damage);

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
	bool bPacedAuto = false;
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

	/** world time when the next block is ready. 0 means ready from the start */
	double BlockReadyTime = 0.0;

	// the see-through, pulsing amber shield in front of a bulwark. it is there while a block is ready, flashes when one lands,
	// stays gone through the cooldown, and flickers back in just before the guard returns
	UPROPERTY(VisibleAnywhere, Category = "Enemy|Guard")
	TObjectPtr<class UStaticMeshComponent> GuardShield;

	UPROPERTY(Transient)
	TObjectPtr<class UMaterialInstanceDynamic> ShieldMaterial;

	float ShieldFade = 0.0f;
	float ShieldFlash = 0.0f;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Components", meta = (AllowPrivateAccess = "true"))
	TObjectPtr<UDevourHealthComponent> Health;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Components", meta = (AllowPrivateAccess = "true"))
	TObjectPtr<UDevourMeleeComponent> Melee;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Components", meta = (AllowPrivateAccess = "true"))
	TObjectPtr<UDevourHitFeedbackComponent> HitFeedback;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Components", meta = (AllowPrivateAccess = "true"))
	TObjectPtr<UDevourEnemyAnimComponent> AnimDriver;
};
