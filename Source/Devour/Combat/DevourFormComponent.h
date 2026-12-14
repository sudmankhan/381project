#pragma once

#include "CoreMinimal.h"
#include "Components/ActorComponent.h"
#include "DevourMeleeComponent.h"
#include "DevourFormComponent.generated.h"

class UStaticMesh;
class UStaticMeshComponent;
class UAnimSequence;

UENUM(BlueprintType)
enum class EDevourForm : uint8
{
	Base,
	Executioner,
	Beast,
	Mauler,
	Bulwark
};

// one chunk of a graft, stuck to a bone. swap Mesh for real art later, nothing else changes
USTRUCT(BlueprintType)
struct FDevourWeaponPart
{
	GENERATED_BODY()

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Weapon")
	TSoftObjectPtr<UStaticMesh> Mesh;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Weapon")
	FName Bone = TEXT("hand_r");

	/** relative to the bone */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Weapon")
	FTransform Offset;

	/** only affects the engine basic shapes material */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Weapon")
	FLinearColor Color = FLinearColor(0.6f, 0.6f, 0.6f);
};

// per form stuff goes here as forms grow
USTRUCT(BlueprintType)
struct FDevourFormData
{
	GENERATED_BODY()

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Form")
	FText DisplayName;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Form")
	FDevourMeleeAttack Attack;

	/** empty = bare hands */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Form")
	TArray<FDevourWeaponPart> Weapon;
};

DECLARE_DYNAMIC_MULTICAST_DELEGATE_OneParam(FDevourFormChanged, EDevourForm, NewForm);

/** One return animation per combo step; these never add hits or delay a queued next swing. */
USTRUCT(BlueprintType)
struct FDevourComboRecovery
{
	GENERATED_BODY()

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Recovery")
	TArray<TObjectPtr<UAnimSequence>> Sequences;

	/** Final crossfade into the locomotion graph, in seconds. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Recovery", meta = (ClampMin = 0.02, ClampMax = 0.5))
	float BlendOutTime = 0.18f;
};

/** Optional motion between a queued swing and its successor; empty entries chain directly. */
USTRUCT(BlueprintType)
struct FDevourComboLinks
{
	GENERATED_BODY()

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Combo Links")
	TArray<TObjectPtr<UAnimSequence>> Sequences;
};

USTRUCT(BlueprintType)
struct FDevourFormTiming
{
	GENERATED_BODY()

	/** Earliest point in a swing where a queued next attack may blend in. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, meta = (ClampMin = 0.1, ClampMax = 0.95))
	float TransitionFraction = 0.55f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, meta = (ClampMin = 0, Units = "s"))
	float ComboResetTime = 0.8f;

	/** Extra recovery if no next attack was queued. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, meta = (ClampMin = 0, Units = "s"))
	float RecoveryTime = 0.1f;

	/** Multiplies the form's attack interval for each combo step. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite)
	TArray<float> StepIntervalScales;
};

// pushes the current form's attack into the melee comp and dresses the mesh. ctor numbers are placeholders
UCLASS(ClassGroup = (Devour), meta = (BlueprintSpawnableComponent))
class UDevourFormComponent : public UActorComponent
{
	GENERATED_BODY()

public:

	UDevourFormComponent();

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Forms")
	TMap<EDevourForm, FDevourFormData> Forms;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Forms|Timing")
	TMap<EDevourForm, FDevourFormTiming> FormTimings;

	/** Edit these to substitute authored recovery clips for individual swings. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Forms|Recovery")
	TMap<EDevourForm, FDevourComboRecovery> ComboRecoveries;

	/** Indexed by the outgoing attack. A link consumes the already-queued click, not another attack. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Forms|Combo Links")
	TMap<EDevourForm, FDevourComboLinks> ComboLinks;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Forms|Timing", meta = (ClampMin = 0.2, Units = "s"))
	float BaseAttackInterval = 0.55f;

	/** Executioner click order. Sequences are wrapped in montages at runtime. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Forms|Executioner Combo")
	TArray<TObjectPtr<UAnimSequence>> ExecutionerAttackSequences;

	/** Used when a sequence has no Devour Hit notify; fraction of its length. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Forms|Executioner Combo")
	TArray<float> ExecutionerHitFractions;

	/** Desired spacing between queued swings, before attack-speed buffs. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Forms|Executioner Combo", meta = (ClampMin = 0.15, ClampMax = 1, Units = "s"))
	float ExecutionerAttackInterval = 0.75f;

	/** Short crossfade keeps rapid chains responsive without snapping poses. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Forms|Executioner Combo", meta = (ClampMin = 0.02, ClampMax = 0.25, Units = "s"))
	float ExecutionerBlendTime = 0.08f;

	/** Opening Beast swings; mirrored follow-ups are appended to this list. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Forms|Beast Combo")
	TArray<TObjectPtr<UAnimSequence>> BeastAttackSequences;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Forms|Beast Combo")
	TArray<TObjectPtr<UAnimSequence>> BeastMirroredAttackSequences;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Forms|Beast Combo")
	TArray<float> BeastHitFractions;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Forms|Beast Combo", meta = (ClampMin = 0.15, ClampMax = 1, Units = "s"))
	float BeastAttackInterval = 0.40f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Forms|Beast Combo", meta = (ClampMin = 0.02, ClampMax = 0.25, Units = "s"))
	float BeastBlendTime = 0.06f;

	/** Time spent changing claw sides after strikes two and four, before attack-speed buffs. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Forms|Beast Combo", meta = (ClampMin = 0.05, ClampMax = 0.5, Units = "s"))
	float BeastDirectionChangeDuration = 0.10f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Forms|Mauler Combo")
	TArray<TObjectPtr<UAnimSequence>> MaulerAttackSequences;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Forms|Mauler Combo")
	TArray<float> MaulerHitFractions;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Forms|Mauler Combo", meta = (ClampMin = 0.15, ClampMax = 2, Units = "s"))
	float MaulerAttackInterval = 1.10f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Forms|Mauler Combo", meta = (ClampMin = 0.02, ClampMax = 0.25, Units = "s"))
	float MaulerBlendTime = 0.12f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Forms|Bulwark Combo")
	TArray<TObjectPtr<UAnimSequence>> BulwarkAttackSequences;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Forms|Bulwark Combo")
	TArray<float> BulwarkHitFractions;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Forms|Bulwark Combo", meta = (ClampMin = 0.15, ClampMax = 2, Units = "s"))
	float BulwarkAttackInterval = 0.65f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Forms|Bulwark Combo", meta = (ClampMin = 0.02, ClampMax = 0.25, Units = "s"))
	float BulwarkBlendTime = 0.08f;

	UPROPERTY(BlueprintAssignable, Category = "Forms")
	FDevourFormChanged OnFormChanged;

	/** seconds after a switch before the next one is allowed. 0 turns it off */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Forms", meta = (ClampMin = 0, Units = "s"))
	float SwitchCooldown = 2.5f;

	/** passive while in executioner. 0.1 = +10% damage */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Forms|Passives", meta = (ClampMin = 0))
	float ExecutionerDamageBonus = 0.1f;

	/** passive while in beast. 0.1 = +10% movement speed */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Forms|Passives", meta = (ClampMin = 0))
	float BeastMoveSpeedBonus = 0.1f;

	/** passive while in mauler. 0.1 = 10% less damage taken */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Forms|Passives", meta = (ClampMin = 0, ClampMax = 1))
	float MaulerDamageReduction = 0.1f;

	/** 0 when the next switch is allowed */
	UFUNCTION(BlueprintPure, Category = "Forms")
	float GetSwitchCooldownRemaining() const;

	/** refused for base, during an aberration's swing or while the switch cooldown runs. a basic attack is dropped instead. true if it actually changed */
	UFUNCTION(BlueprintCallable, Category = "Forms")
	bool SetForm(EDevourForm NewForm);

	UFUNCTION(BlueprintPure, Category = "Forms")
	EDevourForm GetForm() const { return CurrentForm; }

	/** base is where you start and cannot be switched to. the rest come from clearing waves that grant them */
	/** debug: every form is selectable from the start. off by default, the K key unlocks everything on demand */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Forms")
	bool bDebugUnlockAllForms = false;

	UFUNCTION(BlueprintPure, Category = "Forms")
	bool IsFormUnlocked(EDevourForm Form) const { return bDebugUnlockAllForms || Form == EDevourForm::Base || UnlockedForms.Contains(Form); }

	/** true if it was newly unlocked. saved to the game instance so it carries across levels */
	UFUNCTION(BlueprintCallable, Category = "Forms")
	bool UnlockForm(EDevourForm Form);

	UPROPERTY(BlueprintAssignable, Category = "Forms")
	FDevourFormChanged OnFormUnlocked;

	/** sticks a weapon's parts onto a body's bones. the skills preview dresses its stand-in with this too */
	static void AttachWeaponParts(AActor* Owner, USkeletalMeshComponent* Body, const TArray<FDevourWeaponPart>& Parts, TArray<TObjectPtr<UStaticMeshComponent>>& OutComponents);

protected:

	virtual void BeginPlay() override;
	virtual void EndPlay(const EEndPlayReason::Type EndPlayReason) override;

private:

	void ApplyCurrentForm();
	/** the stat passives last as long as the form does. bulwark's is a one off, handled in SetForm */
	void ApplyPassives();
	void ClearWeapon();
	void SpawnWeapon(const TArray<FDevourWeaponPart>& Parts);

	UPROPERTY(Transient)
	TArray<TObjectPtr<UStaticMeshComponent>> WeaponComponents;

	EDevourForm CurrentForm = EDevourForm::Base;

	/** world time, so pausing the game pauses the cooldown. lives on the pawn, so a respawn starts ready */
	double SwitchReadyTime = 0.0;

	TSet<EDevourForm> UnlockedForms;
};
