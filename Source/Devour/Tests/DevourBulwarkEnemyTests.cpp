#if WITH_DEV_AUTOMATION_TESTS
#include "Misc/AutomationTest.h"
#include "Combat/DevourEnemy.h"
#include "Combat/DevourEnemySkeletalAttachmentComponent.h"
#include "Combat/DevourHealthComponent.h"
#include "Animation/AnimSingleNodeInstance.h"
#include "Core/DevourGameInstance.h"
#include "Engine/Engine.h"
#include "Engine/SkeletalMesh.h"
#include "Engine/World.h"
#include "GameFramework/WorldSettings.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "Kismet/GameplayStatics.h"
#include "Components/SceneCaptureComponent2D.h"
#include "Components/PointLightComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/PointLight.h"
#include "Engine/SceneCapture2D.h"
#include "Engine/StaticMeshActor.h"
#include "Engine/TextureRenderTarget2D.h"
#include "Kismet/KismetRenderingLibrary.h"
#include "HAL/FileManager.h"
#include "Misc/CommandLine.h"
#include "Misc/Parse.h"
#include "Misc/Paths.h"

namespace
{
	void RenderBulwarkPosture(UWorld* World,ADevourEnemy* Enemy)
	{
		USkeletalMeshComponent* Mesh=Enemy->GetMesh();
		TArray<UStaticMeshComponent*> StaticParts;
		Enemy->GetComponents(StaticParts);
		for (auto* Part:StaticParts) Part->SetVisibility(false);
		const FVector Base=Mesh->GetComponentLocation();
		AStaticMeshActor* Floor=World->SpawnActor<AStaticMeshActor>(Base-FVector(0,0,1),FRotator::ZeroRotator);
		Floor->GetStaticMeshComponent()->SetStaticMesh(LoadObject<UStaticMesh>(nullptr,TEXT("/Engine/BasicShapes/Plane.Plane")));
		Floor->SetActorScale3D(FVector(8));
		for (const FVector Offset : {FVector(180,-180,230),FVector(-120,150,180)})
		{
			APointLight* Light=World->SpawnActor<APointLight>(Base+Offset,FRotator::ZeroRotator);
			Light->PointLightComponent->SetIntensity(180000.f);
			Light->PointLightComponent->SetAttenuationRadius(1500.f);
			Light->PointLightComponent->SetSourceRadius(80.f);
		}
		const FVector Eye=Base+FVector(180,-320,130);
		ASceneCapture2D* Camera=World->SpawnActor<ASceneCapture2D>(Eye,(Base+FVector(0,0,95)-Eye).Rotation());
		auto* Capture=Camera->GetCaptureComponent2D();
		Capture->bCaptureEveryFrame=false;
		Capture->bCaptureOnMovement=false;
		Capture->ProjectionType=ECameraProjectionMode::Orthographic;
		Capture->OrthoWidth=250.f;
		Capture->CaptureSource=ESceneCaptureSource::SCS_FinalColorLDR;
		Capture->PostProcessSettings.bOverride_AutoExposureMinBrightness=true;
		Capture->PostProcessSettings.bOverride_AutoExposureMaxBrightness=true;
		Capture->PostProcessSettings.AutoExposureMinBrightness=1.f;
		Capture->PostProcessSettings.AutoExposureMaxBrightness=1.f;
		Capture->ShowFlags.SetMotionBlur(false);
		UTextureRenderTarget2D* Target=UKismetRenderingLibrary::CreateRenderTarget2D(World,768,1024,RTF_RGBA8,FLinearColor(.03f,.03f,.03f,1.f));
		Capture->TextureTarget=Target;
		const FString Directory=FPaths::Combine(FPaths::ProjectSavedDir(),TEXT("Screenshots/BulwarkPosture"));
		IFileManager::Get().MakeDirectory(*Directory,true);
		auto Snapshot=[&](const TCHAR* Name,const TCHAR* ClipPath,float Time)
		{
			++GFrameCounter;
			UAnimationAsset* Clip=LoadObject<UAnimationAsset>(nullptr,ClipPath);
			if (!Clip) return;
			Mesh->PlayAnimation(Clip,false);
			Mesh->SetPosition(Time,false);
			Mesh->TickAnimation(0.f,false);
			Mesh->RefreshBoneTransforms();
			Mesh->UpdateComponentToWorld();
			World->SendAllEndOfFrameUpdates();
			Capture->CaptureScene();
			UKismetRenderingLibrary::ExportRenderTarget(World,Target,Directory,FString(Name)+TEXT(".png"));
		};
		if (FParse::Param(FCommandLine::Get(),TEXT("EnemyJabsPreview")))
		{
			Snapshot(TEXT("Jab_Guard"),TEXT("/Game/Devour/Enemies/Bulwark/Animations/Bulwark_Jab_Mid.Bulwark_Jab_Mid"),0.f);
			Snapshot(TEXT("Jab_Mid_Strike"),TEXT("/Game/Devour/Enemies/Bulwark/Animations/Bulwark_Jab_Mid.Bulwark_Jab_Mid"),.7f);
			Snapshot(TEXT("Jab_Low_Strike"),TEXT("/Game/Devour/Enemies/Bulwark/Animations/Bulwark_Jab_Low.Bulwark_Jab_Low"),.7f);
			Snapshot(TEXT("Jab_Recovered"),TEXT("/Game/Devour/Enemies/Bulwark/Animations/Bulwark_Jab_Mid.Bulwark_Jab_Mid"),1.5f);
			return;
		}
		if (FParse::Param(FCommandLine::Get(),TEXT("HumanMPolearmPreview")))
		{
			Snapshot(TEXT("HumanM_Polearm_Start"),TEXT("/Game/Devour/Enemies/Bulwark/Animations/Bulwark_HumanM_AttackPolearm01.Bulwark_HumanM_AttackPolearm01"),0.f);
			Snapshot(TEXT("HumanM_Polearm_Strike"),TEXT("/Game/Devour/Enemies/Bulwark/Animations/Bulwark_HumanM_AttackPolearm01.Bulwark_HumanM_AttackPolearm01"),.4f);
			Snapshot(TEXT("HumanM_Polearm_Recover"),TEXT("/Game/Devour/Enemies/Bulwark/Animations/Bulwark_HumanM_AttackPolearm01.Bulwark_HumanM_AttackPolearm01"),1.f);
			return;
		}
		Snapshot(TEXT("Before"),TEXT("/Game/Devour/Enemies/Bulwark/Animations/Bulwark_MM_Idle.Bulwark_MM_Idle"),0.f);
		Snapshot(TEXT("NativeIdle"),TEXT("/Game/Devour/Enemies/Bulwark/PoseFixPreview/Animations/Bulwark_Guard_Idle.Bulwark_Guard_Idle"),0.f);
		Snapshot(TEXT("FixedRetargetIdle"),TEXT("/Game/Devour/Enemies/Bulwark/PoseFixPreview/Animations/Bulwark_MM_Idle.Bulwark_MM_Idle"),0.f);
		Snapshot(TEXT("FixedWalk"),TEXT("/Game/Devour/Enemies/Bulwark/PoseFixPreview/Animations/Bulwark_Walk_InPlace.Bulwark_Walk_InPlace"),.75f);
		Snapshot(TEXT("FixedAttack"),TEXT("/Game/Devour/Enemies/Bulwark/PoseFixPreview/Animations/Bulwark_Spear_Thrust.Bulwark_Spear_Thrust"),.7f);
	}
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FDevourBulwarkEnemyTest, "Devour.Enemy.BulwarkSpear",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FDevourBulwarkEnemyTest::RunTest(const FString& Parameters)
{
	UClass* EnemyClass = LoadClass<ADevourEnemy>(nullptr,TEXT("/Game/Devour/Blueprints/Enemies/BP_Enemy_Bulwark.BP_Enemy_Bulwark_C"));
	if (!TestNotNull(TEXT("Bulwark Blueprint loads"),EnemyClass)) return false;
	UDevourGameInstance* Instance = NewObject<UDevourGameInstance>(GEngine);
	Instance->InitializeStandalone();
	UWorld* World = Instance->GetWorld();
	FURL URL;
	URL.AddOption(TEXT("game=/Script/Engine.GameModeBase"));
	World->SetGameMode(URL);
	World->InitializeActorsForPlay(URL);
	World->GetWorldSettings()->NotifyBeginPlay();
	ADevourEnemy* Enemy = World->SpawnActor<ADevourEnemy>(EnemyClass,FVector(0,0,300),FRotator::ZeroRotator);
	if (TestNotNull(TEXT("Bulwark spawns"),Enemy))
	{
		Enemy->GetCharacterMovement()->DisableMovement();
		USkeletalMeshComponent* Mesh = Enemy->GetMesh();
		Mesh->VisibilityBasedAnimTickOption=EVisibilityBasedAnimTickOption::AlwaysTickPoseAndRefreshBones;
		if (FParse::Param(FCommandLine::Get(),TEXT("BulwarkPosePreview")))
		{
			RenderBulwarkPosture(World,Enemy);
			World->EndPlay(EEndPlayReason::Quit);
			Instance->Shutdown();
			World->DestroyWorld(false);
			GEngine->DestroyWorldContext(World);
			return true;
		}
		TestEqual(TEXT("Correct enemy form"),Enemy->GetGrantedForm(),EDevourForm::Bulwark);
		TestTrue(TEXT("Bulwark guard behavior is active"),Enemy->IsBulwark());
		TestEqual(TEXT("Imported knight mesh assigned"),Mesh->GetSkeletalMeshAsset()->GetName(),FString(TEXT("BulwarkEnemy")));
		Mesh->TickAnimation(0.f,false);
		Mesh->RefreshBoneTransforms();
		const float HeadHeight = Mesh->GetBoneLocation(TEXT("Head_0")).Z-Mesh->GetComponentLocation().Z;
		TestTrue(TEXT("Knight is upright and human scale"),HeadHeight > 120.f && HeadHeight < 230.f);
		TArray<UDevourEnemySkeletalAttachmentComponent*> Equipment;
		Enemy->GetComponents(Equipment);
		UDevourEnemySkeletalAttachmentComponent* Spear = nullptr;
		bool bArmorFollowsBody = false;
		for (auto* Item : Equipment)
		{
			if (Item->AttachmentSocket == TEXT("SpearSocket")) Spear = Item;
			if (Item->bFollowParentPose) bArmorFollowsBody = Item->LeaderPoseComponent.Get() == Mesh;
		}
		TestTrue(TEXT("Modular armor follows the animated body"),bArmorFollowsBody);
		if (TestNotNull(TEXT("Spear attachment exists"),Spear))
		{
			TestEqual(TEXT("Uses the user's spear asset"),Spear->GetSkeletalMeshAsset()->GetName(),FString(TEXT("Spear")));
			TestEqual(TEXT("Uses the authored socket"),Spear->GetAttachSocketName(),FName(TEXT("SpearSocket")));
			TestTrue(TEXT("Authored socket offset is preserved"),Spear->GetRelativeTransform().Equals(FTransform::Identity,.001f));
			TestEqual(TEXT("Spear inherits body scale"),Spear->GetComponentScale().Z,Mesh->GetComponentScale().Z);
			const float GripDistance = FVector::Dist(Spear->Bounds.Origin,Mesh->GetBoneLocation(TEXT("Hand_R_47")));
			AddInfo(FString::Printf(TEXT("Spear geometry center is %.1f cm from the hand"),GripDistance));
			TestTrue(TEXT("Spear geometry stays near the hand"),GripDistance < 130.f);
		}
		UAnimSingleNodeInstance* Anim = Mesh->GetSingleNodeInstance();
		if (TestNotNull(TEXT("Enemy animation driver is playing"),Anim))
		{
			UAnimationAsset* Idle=Anim->GetCurrentAsset();
			TestNotNull(TEXT("Configured idle plays"),Idle);
			TestTrue(TEXT("Enemy starts its spear attack"),Enemy->GetMelee()->TryAttackWith(Enemy->BuildAutoAttack()));
			const FString Picked=Anim->GetCurrentAsset()->GetName();
			TestTrue(TEXT("A simple mid or low jab replaces the polearm attack"),Picked==TEXT("Bulwark_Jab_Mid") || Picked==TEXT("Bulwark_Jab_Low"));
			for (int32 Frame=0;Frame<190;++Frame)
			{
				++GFrameCounter;
				World->Tick(LEVELTICK_All,.01f);
			}
			TestEqual(TEXT("Attack recovers to idle"),Anim->GetCurrentAsset(),Idle);
			auto* Driver=Enemy->FindComponentByClass<UDevourEnemyAnimComponent>();
			for(const TCHAR* Path : {
				TEXT("/Game/Devour/Enemies/Bulwark/Animations/Bulwark_Jab_Mid.Bulwark_Jab_Mid"),
				TEXT("/Game/Devour/Enemies/Bulwark/Animations/Bulwark_Jab_Low.Bulwark_Jab_Low")})
			{
				auto* Jab=LoadObject<UAnimSequence>(nullptr,Path);
				if(!TestNotNull(TEXT("Enemy jab loads"),Jab) || !TestNotNull(TEXT("Enemy animation driver exists"),Driver))continue;
				const FVector GuardHand=Mesh->GetBoneLocation(TEXT("Hand_R_47"));
				Driver->PlayClip(Jab,1.5f);
				TestTrue(TEXT("Each replacement jab plays on the enemy"),Anim->GetCurrentAsset()==Jab);
				for(int32 Frame=0;Frame<70;++Frame){++GFrameCounter;World->Tick(LEVELTICK_All,.01f);}
				const float Travel=(Mesh->GetBoneLocation(TEXT("Hand_R_47"))-GuardHand).Size();
				AddInfo(FString::Printf(TEXT("%s moves spear hand %.1f cm at impact"),*Jab->GetName(),Travel));
				TestTrue(TEXT("Jab extends the spear at damage time"),Travel>15.f);
				for(int32 Frame=0;Frame<90;++Frame){++GFrameCounter;World->Tick(LEVELTICK_All,.01f);}
				TestTrue(TEXT("Each jab returns to existing idle"),Anim->GetCurrentAsset()==Idle);
			}
		}
		UGameplayStatics::ApplyDamage(Enemy,Enemy->GetHealth()->MaxHealth*2.f,nullptr,nullptr,nullptr);
		TestTrue(TEXT("Bulwark can ragdoll on death"),Mesh->IsSimulatingPhysics());
	}
	World->EndPlay(EEndPlayReason::Quit);
	Instance->Shutdown();
	World->DestroyWorld(false);
	GEngine->DestroyWorldContext(World);
	return true;
}
#endif
