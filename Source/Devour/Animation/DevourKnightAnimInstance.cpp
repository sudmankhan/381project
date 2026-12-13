#include "Animation/DevourKnightAnimInstance.h"
#include "Animation/AnimInstanceProxy.h"
#include "AnimNodes/AnimNode_RetargetPoseFromMesh.h"
#include "AnimNodes/AnimNode_Slot.h"

namespace
{
    struct FDevourKnightAnimProxy : FAnimInstanceProxy
    {
        FAnimNode_RetargetPoseFromMesh Locomotion;
        FAnimNode_Slot AttackSlot;
        explicit FDevourKnightAnimProxy(UAnimInstance* Instance) : FAnimInstanceProxy(Instance)
        {
            AttackSlot.SlotName=TEXT("DefaultSlot");
            AttackSlot.bAlwaysUpdateSourcePose=true;
            AttackSlot.Source.SetLinkNode(&Locomotion);
        }
        virtual FAnimNode_Base* GetCustomRootNode() override { return &AttackSlot; }
        virtual void GetCustomNodes(TArray<FAnimNode_Base*>& Nodes) override
        {
            Nodes.Add(&Locomotion);
            Nodes.Add(&AttackSlot);
        }
    };
}

void UDevourKnightAnimInstance::Configure(UIKRetargeter* Asset,USkeletalMeshComponent* Source)
{
    RetargetAsset=Asset;
    auto& Proxy=GetProxyOnGameThread<FDevourKnightAnimProxy>();
    Proxy.Locomotion.IKRetargeterAsset=Asset;
    Proxy.Locomotion.RetargetFrom=ERetargetSourceMode::CustomSkeletalMeshComponent;
    Proxy.Locomotion.SourceMeshComponent=Source;
}

FAnimInstanceProxy* UDevourKnightAnimInstance::CreateAnimInstanceProxy()
{
    return new FDevourKnightAnimProxy(this);
}

void UDevourKnightAnimInstance::DestroyAnimInstanceProxy(FAnimInstanceProxy* Proxy)
{
    delete static_cast<FDevourKnightAnimProxy*>(Proxy);
}
