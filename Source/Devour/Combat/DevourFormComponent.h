#pragma once

#include "CoreMinimal.h"
#include "Components/ActorComponent.h"
#include "DevourMeleeComponent.h"
#include "DevourFormComponent.generated.h"

UENUM(BlueprintType)
enum class EDevourForm : uint8
{
	Base,
	Executioner,
	Beast,
	Mauler,
	Bulwark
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
};

DECLARE_DYNAMIC_MULTICAST_DELEGATE_OneParam(FDevourFormChanged, EDevourForm, NewForm);

// pushes the current form's attack into the melee comp. ctor numbers are placeholders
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

private:

	void ApplyCurrentForm();

	EDevourForm CurrentForm = EDevourForm::Base;
};
