#include "DevourEnemyWeaponComponent.h"
#include "Components/SkeletalMeshComponent.h"

UDevourEnemyWeaponComponent::UDevourEnemyWeaponComponent()
{
	PrimaryComponentTick.bCanEverTick = false;
	SetCollisionProfileName(TEXT("NoCollision"));
	SetGenerateOverlapEvents(false);
	SetCanEverAffectNavigation(false);
}

void UDevourEnemyWeaponComponent::OnRegister()
{
	Super::OnRegister();
	AttachToBone();
}

void UDevourEnemyWeaponComponent::AttachToBone()
{
	// SCS reconstructs components in both the Blueprint viewport and spawned
	// actors. Reapply the bone after reconstruction, keeping the authored offset.
	USkeletalMeshComponent* ParentMesh = Cast<USkeletalMeshComponent>(GetAttachParent());
	if (ParentMesh && ParentMesh->DoesSocketExist(AttachmentBone)
		&& GetAttachSocketName() != AttachmentBone)
	{
		AttachToComponent(ParentMesh, FAttachmentTransformRules::KeepRelativeTransform, AttachmentBone);
	}
}
