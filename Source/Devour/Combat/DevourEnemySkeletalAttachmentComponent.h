#pragma once

#include "CoreMinimal.h"
#include "Components/SkeletalMeshComponent.h"
#include "DevourEnemySkeletalAttachmentComponent.generated.h"

/** Cosmetic skeletal equipment, attached to a socket or following the body pose. */
UCLASS(ClassGroup=(Devour), meta=(BlueprintSpawnableComponent))
class UDevourEnemySkeletalAttachmentComponent : public USkeletalMeshComponent
{
	GENERATED_BODY()

public:
	UDevourEnemySkeletalAttachmentComponent();

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Attachment")
	FName AttachmentSocket;

	/** For modular armor on the same skeleton; weapons keep their own reference pose. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Attachment")
	bool bFollowParentPose = false;

protected:
	virtual void OnRegister() override;
};
