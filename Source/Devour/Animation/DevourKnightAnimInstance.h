#pragma once

#include "CoreMinimal.h"
#include "Animation/AnimInstance.h"
#include "DevourKnightAnimInstance.generated.h"

class UIKRetargeter;

/** Existing mannequin locomotion, with a slot for attacks authored on the knight. */
UCLASS(Transient)
class DEVOUR_API UDevourKnightAnimInstance : public UAnimInstance
{
    GENERATED_BODY()
public:
    void Configure(UIKRetargeter* Asset, USkeletalMeshComponent* Source);
protected:
    virtual FAnimInstanceProxy* CreateAnimInstanceProxy() override;
    virtual void DestroyAnimInstanceProxy(FAnimInstanceProxy* Proxy) override;
    UPROPERTY(Transient)
    TObjectPtr<UIKRetargeter> RetargetAsset;
};
