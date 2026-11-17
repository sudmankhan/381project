#include "AnimNotify_DevourHit.h"
#include "DevourMeleeComponent.h"
#include "Components/SkeletalMeshComponent.h"

void UAnimNotify_DevourHit::Notify(USkeletalMeshComponent* MeshComp, UAnimSequenceBase* Animation, const FAnimNotifyEventReference& EventReference)
{
	Super::Notify(MeshComp, Animation, EventReference);

	// notifies also fire in editor previews, no owner melee there
	if (const AActor* Owner = MeshComp ? MeshComp->GetOwner() : nullptr)
	{
		if (UDevourMeleeComponent* Melee = Owner->FindComponentByClass<UDevourMeleeComponent>())
		{
			Melee->ResolveAnimationHit(Animation);
		}
	}
}

FString UAnimNotify_DevourHit::GetNotifyName_Implementation() const
{
	return TEXT("Devour Hit");
}
