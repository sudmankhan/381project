#pragma once

#include "CoreMinimal.h"
#include "Components/StaticMeshComponent.h"
#include "DevourEnemyWeaponComponent.generated.h"

/** A cosmetic enemy weapon whose editable offset is relative to a skeletal bone. */
UCLASS(ClassGroup=(Devour), meta=(BlueprintSpawnableComponent))
class UDevourEnemyWeaponComponent : public UStaticMeshComponent
{

	GENERATED_BODY()

public:
	UDevourEnemyWeaponComponent();

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Weapon")
	FName AttachmentBone = TEXT("hand_r");

protected:
	virtual void OnRegister() override;

private:
	void AttachToBone();
};
