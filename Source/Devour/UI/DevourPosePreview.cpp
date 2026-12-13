#include "DevourPosePreview.h"
#include "DevourCharacter.h"
#include "Animation/AnimSequence.h"
#include "Components/PointLightComponent.h"
#include "Components/SceneCaptureComponent2D.h"
#include "Components/SkeletalMeshComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/SkeletalMesh.h"
#include "Engine/Texture2D.h"
#include "Engine/TextureRenderTarget2D.h"
#include "Engine/World.h"
#include "RetargetComponent.h"
#include "TextureResource.h"

namespace
{
	// which frame of which swing each order strikes, and how far the character is turned from the camera
	struct FPoseShot
	{
		int32 Swing;
		float Fraction;
		float Turn;
	};

	FPoseShot ShotFor(EDevourForm Form)
	{
		switch (Form)
		{
		case EDevourForm::Executioner: return { 0, 0.12f, -25.0f };
		case EDevourForm::Beast:       return { 0, 0.0f, -90.0f };
		case EDevourForm::Mauler:      return { 0, 0.3f, -35.0f };
		case EDevourForm::Bulwark:     return { 0, 0.6f, -48.0f };
		default:                       return { 0, 0.0f, 0.0f };
		}
	}

	UAnimSequence* SwingFor(const UDevourFormComponent& Forms, EDevourForm Form, int32 Swing)
	{
		const TArray<TObjectPtr<UAnimSequence>>* Sequences = nullptr;
		switch (Form)
		{
		case EDevourForm::Executioner: Sequences = &Forms.ExecutionerAttackSequences; break;
		case EDevourForm::Beast:       Sequences = &Forms.BeastAttackSequences; break;
		case EDevourForm::Mauler:      Sequences = &Forms.MaulerAttackSequences; break;
		case EDevourForm::Bulwark:     Sequences = &Forms.BulwarkAttackSequences; break;
		default:                       return nullptr;
		}
		return Sequences->IsValidIndex(Swing) ? (*Sequences)[Swing].Get() : nullptr;
	}
}

ADevourPosePreview::ADevourPosePreview()
{
	PrimaryActorTick.bCanEverTick = false;
	RootComponent = CreateDefaultSubobject<USceneComponent>(TEXT("Root"));

	Camera = CreateDefaultSubobject<USceneCaptureComponent2D>(TEXT("Camera"));
	Camera->SetupAttachment(RootComponent);
	Camera->bCaptureEveryFrame = false;
	Camera->bCaptureOnMovement = false;
	Camera->bAlwaysPersistRenderingState = true;
	Camera->PrimitiveRenderMode = ESceneCapturePrimitiveRenderMode::PRM_UseShowOnlyList;
	Camera->CaptureSource = ESceneCaptureSource::SCS_FinalColorLDR;
	Camera->FOVAngle = 34.0f;
	Camera->ShowFlags.SetFog(false);
	Camera->ShowFlags.SetVolumetricFog(false);
	Camera->ShowFlags.SetAtmosphere(false);
	Camera->ShowFlags.SetMotionBlur(false);
	Camera->ShowFlags.SetGrain(false);
	// fixed exposure, or the empty black around the character blows it out
	Camera->PostProcessSettings.bOverride_AutoExposureMethod = true;
	Camera->PostProcessSettings.AutoExposureMethod = AEM_Manual;
	Camera->PostProcessSettings.bOverride_AutoExposureApplyPhysicalCameraExposure = true;
	Camera->PostProcessSettings.AutoExposureApplyPhysicalCameraExposure = false;
	Camera->PostProcessSettings.bOverride_AutoExposureBias = true;
	Camera->PostProcessSettings.AutoExposureBias = 0.5f;
	// the level's film grain speckles the black backdrop
	Camera->PostProcessSettings.bOverride_FilmGrainIntensity = true;
	Camera->PostProcessSettings.FilmGrainIntensity = 0.0f;
	Camera->PostProcessBlendWeight = 1.0f;

	const auto AddLight = [this](const TCHAR* Name, const FVector& At, const FLinearColor& Color, float Candelas)
	{
		UPointLightComponent* Light = CreateDefaultSubobject<UPointLightComponent>(Name);
		Light->SetupAttachment(RootComponent);
		Light->SetRelativeLocation(At);
		Light->SetMobility(EComponentMobility::Movable);
		Light->IntensityUnits = ELightUnits::Candelas;
		Light->Intensity = Candelas;
		Light->LightColor = Color.ToFColor(true);
		Light->AttenuationRadius = 900.0f;
		Light->CastShadows = false;
	};
	// the camera sits down +Y
	AddLight(TEXT("KeyLight"), FVector(160, 220, 230), FLinearColor(1.0f, 0.86f, 0.66f), 14.0f);
	AddLight(TEXT("FillLight"), FVector(-220, 160, 90), FLinearColor(0.55f, 0.65f, 0.9f), 5.0f);
	AddLight(TEXT("RimLight"), FVector(-90, -190, 220), FLinearColor(1.0f, 0.45f, 0.15f), 22.0f);
}

ADevourPosePreview* ADevourPosePreview::Spawn(ADevourCharacter* InPlayer)
{
	if (!InPlayer || !InPlayer->GetWorld() || !InPlayer->GetMesh()->GetSkeletalMeshAsset())
	{
		return nullptr;
	}
	FActorSpawnParameters Params;
	Params.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
	ADevourPosePreview* Preview = InPlayer->GetWorld()->SpawnActor<ADevourPosePreview>(InPlayer->GetActorLocation() + FVector(0, 0, 100000), FRotator::ZeroRotator, Params);
	if (Preview)
	{
		Preview->Setup(InPlayer);
	}
	return Preview;
}

void ADevourPosePreview::Setup(ADevourCharacter* InPlayer)
{
	Player = InPlayer;

	Source = NewObject<USkeletalMeshComponent>(this, TEXT("Source"));
	Source->SetupAttachment(RootComponent);
	Source->SetSkeletalMeshAsset(Player->GetMesh()->GetSkeletalMeshAsset());
	Source->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	Source->VisibilityBasedAnimTickOption = EVisibilityBasedAnimTickOption::AlwaysTickPoseAndRefreshBones;
	Source->SetAnimationMode(EAnimationMode::AnimationSingleNode);
	Source->RegisterComponent();
	Body = Source;

	USkeletalMeshComponent* Shown = Player->GetVisualMesh();
	UIKRetargeter* Retargeter = Player->GetKnightRetargetAsset();
	if (Shown != Player->GetMesh() && Retargeter)
	{
		Source->SetVisibility(false);
		Body = NewObject<USkeletalMeshComponent>(this, TEXT("Knight"));
		Body->SetupAttachment(Source);
		Body->SetSkeletalMeshAsset(Shown->GetSkeletalMeshAsset());
		Body->SetRelativeScale3D(Shown->GetRelativeScale3D());
		Body->SetCollisionEnabled(ECollisionEnabled::NoCollision);
		Body->RegisterComponent();

		Retarget = NewObject<URetargetComponent>(this, TEXT("Retarget"));
		Retarget->bForceOtherMeshesToFollowControlledMesh = false;
		Retarget->RegisterComponent();
		Retarget->SetSourcePerformerMesh(Source);
		Retarget->SetControlledMesh(Body);
		Retarget->SetRetargetAsset(Retargeter);
		Retarget->InitiateAnimation();
		// only ever run by hand, a tick would take the body back from a swing it plays itself
		Retarget->SetComponentTickEnabled(false);
	}
	Body->bForceMipStreaming = true;

	Target = NewObject<UTextureRenderTarget2D>(this);
	Target->RenderTargetFormat = RTF_RGBA8_SRGB;
	Target->ClearColor = FLinearColor::Black;
	Target->InitAutoFormat(Width, Height);
	Camera->TextureTarget = Target;
}

void ADevourPosePreview::ClearWeapon()
{
	for (UStaticMeshComponent* Part : Weapon)
	{
		if (Part)
		{
			Part->DestroyComponent();
		}
	}
	Weapon.Reset();
}

void ADevourPosePreview::Pose(EDevourForm Form)
{
	const UDevourFormComponent* Forms = Player ? Player->GetForms() : nullptr;
	if (!Forms || !Source)
	{
		return;
	}

	const FPoseShot Shot = ShotFor(Form);
	// mannequin art faces +Y already, so no turn means looking at the camera
	Source->SetRelativeRotation(FRotator(0.0f, Shot.Turn, 0.0f));
	UAnimSequence* Sequence = SwingFor(*Forms, Form, Shot.Swing);
	// some swings are authored on the knight itself, the rest on the mannequin and retargeted
	const bool bNative = Sequence && Body != Source && Sequence->GetSkeleton() == Body->GetSkeletalMeshAsset()->GetSkeleton();
	USkeletalMeshComponent* Animated = bNative ? Body.Get() : Source.Get();
	if (bNative)
	{
		Body->SetAnimationMode(EAnimationMode::AnimationSingleNode);
	}
	else if (Retarget && Body->GetAnimationMode() == EAnimationMode::AnimationSingleNode)
	{
		Retarget->InitiateAnimation();
	}
	if (Sequence)
	{
		Animated->SetAnimation(Sequence);
		Animated->SetPosition(Sequence->GetPlayLength() * Shot.Fraction, false);
	}

	ClearWeapon();
	if (const FDevourFormData* Data = Forms->Forms.Find(Form))
	{
		UDevourFormComponent::AttachWeaponParts(this, Body, Data->Weapon, Weapon);
	}

	Source->TickAnimation(0.0f, false);
	Source->RefreshBoneTransforms();
	if (Body != Source)
	{
		Body->TickAnimation(0.0f, false);
		Body->RefreshBoneTransforms();
	}
}

UTexture2D* ADevourPosePreview::Capture()
{
	if (!Body || !Target)
	{
		return Picture;
	}

	// a swing can carry the body away from the root, so aim at where the hips ended up
	const FName Hips = Body->GetBoneIndex(TEXT("pelvis")) != INDEX_NONE ? FName(TEXT("pelvis")) : FName(TEXT("Hips"));
	const FVector Here = GetActorLocation();
	const FVector HipsAt = Body->GetSocketLocation(Hips);
	const FVector Aim(HipsAt.X, HipsAt.Y, Here.Z + 100.0f);
	const FVector Eye = Aim + FVector(0.0f, 500.0f, 20.0f);
	Camera->SetWorldLocationAndRotation(Eye, (Aim - Eye).Rotation());

	Camera->ClearShowOnlyComponents();
	Camera->ShowOnlyComponent(Body);
	for (UStaticMeshComponent* Part : Weapon)
	{
		Camera->ShowOnlyComponent(Part);
	}
	Camera->CaptureScene();

	TArray<FColor> Pixels;
	FTextureRenderTargetResource* Resource = Target->GameThread_GetRenderTargetResource();
	if (!Resource || !Resource->ReadPixels(Pixels) || Pixels.Num() != Width * Height)
	{
		return Picture;
	}
	// the capture leaves alpha empty, which would draw as nothing in the ui
	for (FColor& Pixel : Pixels)
	{
		Pixel.A = 255;
	}

	if (!Picture)
	{
		Picture = UTexture2D::CreateTransient(Width, Height, PF_B8G8R8A8);
		if (!Picture)
		{
			return nullptr;
		}
	}
	void* Data = Picture->GetPlatformData()->Mips[0].BulkData.Lock(LOCK_READ_WRITE);
	FMemory::Memcpy(Data, Pixels.GetData(), Pixels.Num() * sizeof(FColor));
	Picture->GetPlatformData()->Mips[0].BulkData.Unlock();
	Picture->UpdateResource();
	return Picture;
}
