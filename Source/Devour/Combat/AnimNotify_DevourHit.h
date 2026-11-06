#pragma once

#include "CoreMinimal.h"
#include "Animation/AnimNotifies/AnimNotify.h"
#include "AnimNotify_DevourHit.generated.h"

// drop this on the strike frame of an attack montage, it lands the hit
UCLASS(meta = (DisplayName = "Devour Hit"))
class UAnimNotify_DevourHit : public UAnimNotify
{
	GENERATED_BODY()

public:

	virtual void Notify(USkeletalMeshComponent* MeshComp, UAnimSequenceBase* Animation, const FAnimNotifyEventReference& EventReference) override;

	virtual FString GetNotifyName_Implementation() const override;
};
