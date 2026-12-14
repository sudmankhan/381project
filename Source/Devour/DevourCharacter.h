// Copyright Epic Games, Inc. All Rights Reserved.

#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Character.h"
#include "Logging/LogMacros.h"
#include "Combat/DevourFormComponent.h"
#include "Combat/DevourAberrationComponent.h"
#include "DevourCharacter.generated.h"

class USpringArmComponent;
class UCameraComponent;
class UInputAction;
class UAnimMontage;
class UAnimSequence;
class UAnimInstance;
class UInputMappingContext;
class UDevourHealthComponent;
class UDevourMeleeComponent;
class UDevourFormComponent;
class UDevourAberrationComponent;
class UDevourHitFeedbackComponent;
class UDevourVFXComponent;
class UDevourFormHUD;
class UDevourDeathScreen;
class URetargetComponent;
class UIKRetargeter;
struct FInputActionValue;

DECLARE_LOG_CATEGORY_EXTERN(LogTemplateCharacter, Log, All);

/**
 *  A simple player-controllable third person character
 *  Implements a controllable orbiting camera
 */
UCLASS(abstract)
class ADevourCharacter : public ACharacter
{
	GENERATED_BODY()

	/** Camera boom positioning the camera behind the character */
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category="Components", meta = (AllowPrivateAccess = "true"))
	USpringArmComponent* CameraBoom;

	/** Follow camera */
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category="Components", meta = (AllowPrivateAccess = "true"))
	UCameraComponent* FollowCamera;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category="Components", meta = (AllowPrivateAccess = "true"))
	UDevourHealthComponent* Health;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category="Components", meta = (AllowPrivateAccess = "true"))
	UDevourMeleeComponent* Melee;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category="Components", meta = (AllowPrivateAccess = "true"))
	UDevourFormComponent* Forms;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category="Components", meta = (AllowPrivateAccess = "true"))
	UDevourAberrationComponent* Aberrations;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category="Components", meta = (AllowPrivateAccess = "true"))
	UDevourHitFeedbackComponent* HitFeedback;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category="Components", meta=(AllowPrivateAccess="true"))
	TObjectPtr<UDevourVFXComponent> VisualEffects;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category="Components", meta = (AllowPrivateAccess = "true"))
	class UDevourProgressionComponent* Progression;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category="Components", meta=(AllowPrivateAccess="true"))
	TObjectPtr<USkeletalMeshComponent> KnightVisual;

	UPROPERTY(VisibleAnywhere, Category="Components")
	TObjectPtr<URetargetComponent> KnightRetarget;

	UPROPERTY()
	TObjectPtr<UIKRetargeter> KnightRetargetAsset;

	void ConfigureKnightVisual();

protected:

	/** The mannequin remains the animation driver; the knight displays the retargeted pose. */
	UPROPERTY(EditAnywhere, Category="Appearance")
	bool bUseMedievalKnight = true;

	/** Jump Input Action */
	UPROPERTY(EditAnywhere, Category="Input")
	UInputAction* JumpAction;

	/** Move Input Action */
	UPROPERTY(EditAnywhere, Category="Input")
	UInputAction* MoveAction;

	/** Look Input Action */
	UPROPERTY(EditAnywhere, Category="Input")
	UInputAction* LookAction;

	/** Mouse Look Input Action */
	UPROPERTY(EditAnywhere, Category="Input")
	UInputAction* MouseLookAction;

	/** swing where the camera points, not where we're walking */
	UPROPERTY(EditAnywhere, Category="Melee")
	bool bFaceCameraOnAttack = true;

	/** Hold position during melee swings so full-body attacks do not slide over locomotion. */
	UPROPERTY(EditAnywhere, Category="Melee")
	bool bLockMovementWhileAttacking = true;

	/** camera lift is distance * ratio - trim. raise the ratio to put the player lower on screen */
	UPROPERTY(EditAnywhere, Category="Camera")
	float CameraLiftRatio = 0.34f;

	UPROPERTY(EditAnywhere, Category="Camera")
	float CameraLiftTrim = 60.0f;

	UFUNCTION()
	void HandleAttackStarted();

	// input below is built in code so we don't need extra input assets
	UPROPERTY(Transient)
	TObjectPtr<UInputAction> AttackAction;

	UPROPERTY(Transient)
	TObjectPtr<UInputMappingContext> AttackMappingContext;

	/** keys 0-4, index matches EDevourForm. only unlocked forms respond */
	UPROPERTY(Transient)
	TArray<TObjectPtr<UInputAction>> FormActions;

	/** debug: O = hit sphere, P = stats readout */
	UPROPERTY(Transient)
	TObjectPtr<UInputAction> DebugRangeAction;

	UPROPERTY(Transient)
	TObjectPtr<UInputAction> DebugStatsAction;

	UPROPERTY(Transient)
	TObjectPtr<UInputAction> AberrationAction;

	/** debug: K opens every form and aberration */
	UPROPERTY(Transient)
	TObjectPtr<UInputAction> DebugUnlockAllAction;

	void DebugUnlockAll();

	/** debug: T toggles 10x run speed (and acceleration so it gets there) */
	UPROPERTY(Transient)
	TObjectPtr<UInputAction> DebugSpeedAction;

	void DebugToggleSpeed();

	UPROPERTY(EditAnywhere, Category = "Debug", meta = (ClampMin = 1))
	float DebugSpeedMultiplier = 10.0f;

	bool bDebugSpeed = false;
	float SavedWalkSpeed = 0.0f;
	float SavedAcceleration = 0.0f;

	/** B empties the slot; Z/X/C/V select learned powers. */
	UPROPERTY(Transient)
	TArray<TObjectPtr<UInputAction>> AberrationEquipActions;

	void DoEquipAberration(EDevourAberration Aberration);

	UPROPERTY(Transient)
	TObjectPtr<UInputAction> ToggleHUDAction;
	/** Q shows or hides the whole hud */
	void ToggleHUD();

	/** esc or the gamepad menu button. opens or closes the pause menu */
	void TogglePauseMenu();

	/** tab or the gamepad view button. closing is handled by the screen, which has the input by then */
	void OpenSkills();

	/** F7, not in shipping builds */
	void ToggleSoundBoard();

public:
	class ADevourLevelExit* FindLevelExit() const;

protected:

	/** hold to eat a nearby elite corpse */
	UPROPERTY(Transient)
	TObjectPtr<UInputAction> DevourAction;
	UPROPERTY(Transient)
	TObjectPtr<UInputAction> InteractAction;
	void DoInteract();

	UPROPERTY(EditAnywhere, Category="Devour", meta = (ClampMin = 0, Units = "cm"))
	float DevourRange = 200.0f;

	UPROPERTY(EditAnywhere, Category="Devour", meta = (ClampMin = 0, Units = "s"))
	float DevourHoldTime = 1.5f;

	FTimerHandle DevourTimer;
	TWeakObjectPtr<class ADevourEnemy> DevourTarget;

	ADevourEnemy* FindDevourTarget() const;
	void FinishDevour();
	int32 SkipStacks = 0;

	/** shift roll. a root motion source so the distance is exact, anim root motion is ignored on the player */
	UPROPERTY(Transient)
	TObjectPtr<UInputAction> RollAction;
	void DoRoll();
	void EndRoll();
	void EndRollIFrames();

	/** a roll drops your own swing. this is the only cancel in the game, enemies are never interrupted */
	UPROPERTY(EditAnywhere, Category="Roll")
	bool bRollCancelsWindup = true;

	/** off: the roll only cancels once the hit has landed (recovery frames). on: the whole swing, the hit is dropped if it hasn't landed */
	UPROPERTY(EditAnywhere, Category="Roll")
	bool bRollCancelsRecoveryOnly = false;

	// input buffering: an action pressed while busy is kept for a short window and fires the moment it can
	enum class EBufferedInput : uint8 { None, Attack, Roll, Aberration, Form };

	UPROPERTY(EditAnywhere, Category="Input Buffer", meta = (ClampMin = 0, Units = "s"))
	float InputBufferTime = 0.25f;

	bool TryAttackNow();
	bool TryRollNow();
	bool TryAberrationNow();
	bool TryFormNow(EDevourForm NewForm);
	void BufferInput(EBufferedInput Input, EDevourForm Form = EDevourForm::Base);
	void PumpInputBuffer();
	void ClearInputBuffer();

	FTimerHandle InputBufferTimer;
	EBufferedInput BufferedInput = EBufferedInput::None;
	EDevourForm BufferedForm = EDevourForm::Base;
	double BufferExpiresAt = 0.0;

	UPROPERTY(EditAnywhere, Category="Roll", meta = (ClampMin = 0, Units = "cm"))
	float RollDistance = 280.0f;

	UPROPERTY(EditAnywhere, Category="Roll", meta = (ClampMin = 0.1, Units = "s"))
	float RollDuration = 0.45f;

	/** how long into the roll hits are ignored */
	UPROPERTY(EditAnywhere, Category="Roll", meta = (ClampMin = 0, Units = "s"))
	float RollIFrameTime = 0.32f;

	/** measured from the end of the roll */
	UPROPERTY(EditAnywhere, Category="Roll", meta = (ClampMin = 0, Units = "s"))
	float RollCooldown = 4.0f;

	/** optional, stretched to fit RollDuration. nothing plays without one */
	UPROPERTY(EditAnywhere, Category="Roll")
	TObjectPtr<UAnimMontage> RollMontage;

	/** played instead when there's no input and the roll goes backward without turning around */
	UPROPERTY(EditAnywhere, Category="Roll")
	TObjectPtr<UAnimMontage> RollBackMontage;

	/** full body roll clip. the anim blueprint only blends montages over the upper body, so a clip here takes over the whole mannequin for the roll instead */
	UPROPERTY(EditAnywhere, Category="Roll")
	TObjectPtr<UAnimSequence> RollClip;

	UPROPERTY(EditAnywhere, Category="Roll")
	TObjectPtr<UAnimSequence> RollBackClip;

	/** seconds skipped at the front of the clip, the opening crouch */
	UPROPERTY(EditAnywhere, Category="Roll", meta = (ClampMin = 0, Units = "s"))
	float RollClipStart = 0.12f;

	/** on once ABP_Unarmed has a slot named FullBody after its layered blend. the roll then blends out into locomotion instead of snapping */
	UPROPERTY(EditAnywhere, Category="Roll")
	bool bRollUseFullBodySlot = false;

	UPROPERTY(EditAnywhere, Category="Roll")
	TObjectPtr<UAnimMontage> RollFullBodyMontage;

	UPROPERTY(EditAnywhere, Category="Roll")
	TObjectPtr<UAnimMontage> RollFullBodyBackMontage;

	UPROPERTY(Transient)
	TSubclassOf<UAnimInstance> SavedAnimClass;

	bool bRollClipActive = false;

	FTimerHandle RollTimer;
	FTimerHandle RollIFrameTimer;
	bool bRolling = false;
	double RollReadyTime = 0.0;
	/** set by a refresh mid roll, so that roll ends without a cooldown */
	bool bRollRefreshPending = false;

	/** share of missing health restored when a wave is cleared */
	UPROPERTY(EditAnywhere, Category="Heal", meta = (ClampMin = 0, ClampMax = 1))
	float WaveHealFraction = 0.25f;

	/** share of missing health restored after devouring an elite */
	UPROPERTY(EditAnywhere, Category="Heal", meta = (ClampMin = 0, ClampMax = 1))
	float DevourHealFraction = 0.30f;

	/** share of missing health restored when an elite corpse is skipped instead of devoured */
	UPROPERTY(EditAnywhere, Category="Heal", meta = (ClampMin = 0, ClampMax = 1))
	float SkipHealFraction = 0.15f;

	/** damage bonus per skipped elite. stacks, and resets on level load because it lives on the pawn */
	UPROPERTY(EditAnywhere, Category="Devour", meta = (ClampMin = 0))
	float SkipDamageBonus = 0.10f;

	UPROPERTY(EditAnywhere, Category="Heal", meta = (ClampMin = 0.1, Units = "s"))
	float HealPulseDuration = 1.6f;

	/** throbs within one heal pulse */
	UPROPERTY(EditAnywhere, Category="Heal", meta = (ClampMin = 1))
	int32 HealPulseBeats = 3;

	/** deep crimson */
	UPROPERTY(EditAnywhere, Category="Heal")
	FLinearColor HealPulseColor = FLinearColor(0.55f, 0.0f, 0.025f, 1.0f);

	/** additive, so 1 shows the color as is at the top of a beat and higher makes it hotter */
	UPROPERTY(EditAnywhere, Category="Heal", meta = (ClampMin = 0))
	float HealPulseBrightness = 1.2f;

	// overlay that fades the tint in and out. same engine material the ground markers use
	UPROPERTY(Transient)
	TObjectPtr<class UMaterialInstanceDynamic> HealOverlay;

	float HealPulseTimeLeft = 0.0f;

	void TickHealPulse(float DeltaSeconds);

	/** only aberration swings that connect shake the camera */
	UPROPERTY(EditAnywhere, Category="Aberration|Shake")
	float AberrationShakeStrength = 8.0f;

	UPROPERTY(EditAnywhere, Category="Aberration|Shake", meta = (Units = "s"))
	float AberrationShakeDuration = 0.3f;

	/** the quake slam shakes harder than a cleave hit, and always lands even on a whiff */
	UPROPERTY(EditAnywhere, Category="Aberration|Shake")
	float QuakeShakeStrength = 18.0f;

	UPROPERTY(EditAnywhere, Category="Aberration|Shake", meta = (Units = "s"))
	float QuakeShakeDuration = 0.45f;

	UFUNCTION()
	void HandleSwingResolved(int32 HitCount, bool bAberration);

	UFUNCTION()
	void HandleQuakeResolved(int32 HitCount);

	void StartShake(float Strength, float Duration);

	/** real seconds the game freezes (almost) when a normal swing connects */
	UPROPERTY(EditAnywhere, Category="Hit Stop", meta = (ClampMin = 0, Units = "s"))
	float HitStopDuration = 0.03f;

	UPROPERTY(EditAnywhere, Category="Hit Stop", meta = (ClampMin = 0, Units = "s"))
	float AberrationHitStopDuration = 0.06f;

	/** getting hit. 0 by default: stagger is gone, the flash and numbers carry it and a freeze here would stall the telegraphs around you */
	UPROPERTY(EditAnywhere, Category="Hit Stop", meta = (ClampMin = 0, Units = "s"))
	float HurtHitStopDuration = 0.0f;

	/** world speed during the freeze, 0.15 = 15%. a dip rather than a stop, so the slow pace isn't broken up */
	UPROPERTY(EditAnywhere, Category="Hit Stop", meta = (ClampMin = 0.0001, ClampMax = 1))
	float HitStopTimeDilation = 0.15f;

	UFUNCTION()
	void HandleHealthChanged(UDevourHealthComponent* HealthComp, float NewHealth, float Delta);

	void StartHitStop(float RealSeconds);
	void EndHitStop();

	FTimerHandle HitStopTimer;
	bool bHitStopActive = false;

	float ShakeTimeLeft = 0.0f;
	float ShakeStrength = 0.0f;
	float ShakeDuration = 0.0f;
	FVector BaseCameraOffset = FVector::ZeroVector;

	bool bShowAttackRange = false;
	bool bShowStats = false;

	void ToggleAttackRange();
	void ToggleStats();

	// tick stays off unless a debug view is on
	void UpdateDebugTick();

	UPROPERTY(Transient)
	TObjectPtr<UDevourFormHUD> FormHUD;

	UPROPERTY(Transient)
	TObjectPtr<UDevourDeathScreen> DeathScreen;

public:

	UFUNCTION(BlueprintPure, Category="Appearance")
	USkeletalMeshComponent* GetVisualMesh() const;

	UIKRetargeter* GetKnightRetargetAsset() const { return KnightRetargetAsset; }
	virtual float PlayAnimMontage(UAnimMontage* AnimMontage, float InPlayRate = 1.f, FName StartSectionName = NAME_None) override;
	virtual void StopAnimMontage(UAnimMontage* AnimMontage = nullptr) override;

	/** Constructor */
	ADevourCharacter(const FObjectInitializer& ObjectInitializer);
	virtual void OnConstruction(const FTransform& Transform) override;

protected:

	/** Initialize input action bindings */
	virtual void SetupPlayerInputComponent(class UInputComponent* PlayerInputComponent) override;

	virtual void NotifyControllerChanged() override;

	// safe to call twice, needed from both input setup and controller change
	void EnsureAttackInput();

	UFUNCTION()
	void HandleDeath(UDevourHealthComponent* HealthComp, AActor* Killer);

	/** bp hook for death anim / ui / respawn */
	UFUNCTION(BlueprintImplementableEvent, Category="Combat")
	void OnPlayerDied(AActor* Killer);

	virtual void BeginPlay() override;

	virtual void Tick(float DeltaSeconds) override;

	virtual void Landed(const FHitResult& Hit) override;

	/** distance walked since the last footstep sound */
	float FootstepDistance = 0.0f;

	/** the low health sound plays below this fraction of max health */
	static constexpr float LowHealthSoundFraction = 0.25f;
	bool bLowHealthSoundOn = false;

	/** how far the player travels between footstep sounds, in cm */
	static constexpr float FootstepStride = 190.0f;

	virtual void EndPlay(const EEndPlayReason::Type EndPlayReason) override;

protected:

	/** Called for movement input */
	void Move(const FInputActionValue& Value);

	/** Called for looking input */
	void Look(const FInputActionValue& Value);

public:

	/** Handles move inputs from either controls or UI interfaces */
	UFUNCTION(BlueprintCallable, Category="Input")
	virtual void DoMove(float Right, float Forward);

	/** Handles look inputs from either controls or UI interfaces */
	UFUNCTION(BlueprintCallable, Category="Input")
	virtual void DoLook(float Yaw, float Pitch);

	/** Handles jump pressed inputs from either controls or UI interfaces */
	UFUNCTION(BlueprintCallable, Category="Input")
	virtual void DoJumpStart();

	/** Handles jump pressed inputs from either controls or UI interfaces */
	UFUNCTION(BlueprintCallable, Category="Input")
	virtual void DoJumpEnd();

	UFUNCTION(BlueprintCallable, Category="Input")
	virtual void DoAttack();

	UFUNCTION(BlueprintCallable, Category="Input")
	virtual void DoSelectForm(EDevourForm NewForm);

	UFUNCTION(BlueprintCallable, Category="Input")
	virtual void DoAberration();

	UFUNCTION(BlueprintCallable, Category="Input")
	virtual void DoDevourStart();

	/** letting go early cancels */
	UFUNCTION(BlueprintCallable, Category="Input")
	virtual void DoDevourStop();

	/** heals a fraction of the missing health and plays the green pulse */
	UFUNCTION(BlueprintCallable, Category="Heal")
	void HealMissingFraction(float Fraction);

	/** after every cleared wave */
	UFUNCTION(BlueprintCallable, Category="Heal")
	void ApplyWaveHeal() { HealMissingFraction(WaveHealFraction); }

	/** true while the hold is running */
	UFUNCTION(BlueprintPure, Category="Devour")
	bool IsDevouring() const;

	/** 0 to 1 through the hold, 0 when not eating */
	UFUNCTION(BlueprintPure, Category="Devour")
	float GetDevourProgress() const;

	/** an elite corpse is in reach, for the prompt */
	UFUNCTION(BlueprintPure, Category="Devour")
	bool HasDevourTarget() const { return FindDevourTarget() != nullptr; }

	/** how many elites were skipped this level */
	UFUNCTION(BlueprintPure, Category="Devour")
	int32 GetSkipStacks() const { return SkipStacks; }

	/** total damage bonus from skips, 0.2 = +20% */
	UFUNCTION(BlueprintPure, Category="Devour")
	float GetSkipDamageBonus() const { return SkipStacks * SkipDamageBonus; }

	/** F near an elite corpse: turn it down for a small heal and a stacking damage buff */
	UFUNCTION(BlueprintCallable, Category="Devour")
	bool SkipDevour();

	UFUNCTION(BlueprintPure, Category="Roll")
	bool IsRolling() const { return bRolling; }

	/** same as pressing the roll key, here so tests can drive it */
	void StartRoll() { DoRoll(); }

	/** buffer state for tests and hud */
	bool HasBufferedInput() const { return BufferedInput != EBufferedInput::None; }

	/** 0 when ready */
	UFUNCTION(BlueprintPure, Category="Roll")
	float GetRollCooldownRemaining() const;

	/** makes the roll ready now, or as soon as the current one ends. bulwark's switch passive */
	void RefreshRollCooldown();

	/** reads the camera settings into the boom. safe to call while paused */
	void ApplyCameraSettings();

public:

	/** Returns CameraBoom subobject **/
	FORCEINLINE class USpringArmComponent* GetCameraBoom() const { return CameraBoom; }

	/** Returns FollowCamera subobject **/
	FORCEINLINE class UCameraComponent* GetFollowCamera() const { return FollowCamera; }

	FORCEINLINE UDevourHealthComponent* GetHealth() const { return Health; }

	FORCEINLINE UDevourMeleeComponent* GetMelee() const { return Melee; }

	FORCEINLINE UDevourFormComponent* GetForms() const { return Forms; }

	FORCEINLINE UDevourAberrationComponent* GetAberrations() const { return Aberrations; }
};

