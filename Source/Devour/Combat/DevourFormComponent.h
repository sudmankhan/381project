#pragma once

#include "CoreMinimal.h"
#include "Components/ActorComponent.h"
#include "DevourMeleeComponent.h"
#include "DevourFormComponent.generated.h"

class UStaticMesh;
class UStaticMeshComponent;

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

// pushes the current form's attack into the melee comp and dresses the mesh. ctor numbers are placeholders
UCLASS(ClassGroup = (Devour), meta = (BlueprintSpawnableComponent))
class UDevourFormComponent : public UActorComponent
{
	GENERATED_BODY()

public:

	UDevourFormComponent();

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Forms")
	TMap<EDevourForm, FDevourFormData> Forms;

	UPROPERTY(BlueprintAssignable, Category = "Forms")
	FDevourFormChanged OnFormChanged;

	/** refused mid swing. true if it actually changed */
	UFUNCTION(BlueprintCallable, Category = "Forms")
	bool SetForm(EDevourForm NewForm);

	UFUNCTION(BlueprintPure, Category = "Forms")
	EDevourForm GetForm() const { return CurrentForm; }

protected:

	virtual void BeginPlay() override;
	virtual void EndPlay(const EEndPlayReason::Type EndPlayReason) override;

private:

	void ApplyCurrentForm();
	void ClearWeapon();
	void SpawnWeapon(const TArray<FDevourWeaponPart>& Parts);

	UPROPERTY(Transient)
	TArray<TObjectPtr<UStaticMeshComponent>> WeaponComponents;

	EDevourForm CurrentForm = EDevourForm::Base;
};
