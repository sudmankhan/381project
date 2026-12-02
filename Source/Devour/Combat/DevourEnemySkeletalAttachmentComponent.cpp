#include "DevourEnemySkeletalAttachmentComponent.h"

UDevourEnemySkeletalAttachmentComponent::UDevourEnemySkeletalAttachmentComponent()
{
	SetCollisionProfileName(TEXT("NoCollision"));
	SetGenerateOverlapEvents(false);
	SetCanEverAffectNavigation(false);
}

void UDevourEnemySkeletalAttachmentComponent::OnRegister()
{
	Super::OnRegister();
	USkeletalMeshComponent* ParentMesh = Cast<USkeletalMeshComponent>(GetAttachParent());
	if (!ParentMesh) return;
	if (bFollowParentPose)
	{
		SetLeaderPoseComponent(ParentMesh, true, false);
	}
	else if (!AttachmentSocket.IsNone() && ParentMesh->DoesSocketExist(AttachmentSocket))
	{
		AttachToComponent(ParentMesh, FAttachmentTransformRules::KeepRelativeTransform, AttachmentSocket);
	}
}
