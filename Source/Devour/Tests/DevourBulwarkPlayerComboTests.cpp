#if WITH_DEV_AUTOMATION_TESTS
#include "Misc/AutomationTest.h"
#include "DevourCharacter.h"
#include "Combat/DevourFormComponent.h"
#include "Combat/DevourMeleeComponent.h"
#include "Core/DevourGameInstance.h"
#include "Animation/AnimMontage.h"
#include "Animation/AnimSequence.h"
#include "Animation/AnimInstance.h"
#include "Components/SceneCaptureComponent2D.h"
#include "Components/PointLightComponent.h"
#include "Engine/Engine.h"
#include "Engine/World.h"
#include "Engine/PointLight.h"
#include "Engine/SceneCapture2D.h"
#include "Engine/TextureRenderTarget2D.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "GameFramework/WorldSettings.h"
#include "Kismet/KismetRenderingLibrary.h"
#include "HAL/FileManager.h"
#include "Misc/CommandLine.h"
#include "Misc/Parse.h"
#include "Misc/Paths.h"

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FDevourBulwarkPlayerComboTest, "Devour.Forms.BulwarkSpearCombo",
    EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FDevourBulwarkPlayerComboTest::RunTest(const FString& Parameters)
{
    UClass* Class = LoadClass<ADevourCharacter>(nullptr,TEXT("/Game/Devour/Blueprints/BP_DevourCharacter.BP_DevourCharacter_C"));
    if (!TestNotNull(TEXT("Player Blueprint loads"),Class)) return false;
    auto* Instance=NewObject<UDevourGameInstance>(GEngine);
    Instance->InitializeStandalone();
    UWorld* World=Instance->GetWorld();
    FURL URL;
    URL.AddOption(TEXT("game=/Script/Engine.GameModeBase"));
    World->SetGameMode(URL);
    World->InitializeActorsForPlay(URL);
    World->GetWorldSettings()->NotifyBeginPlay();
    auto Advance=[World](float Seconds)
    {
        for(float Passed=0.f; Passed < Seconds-KINDA_SMALL_NUMBER; Passed+=.01f)
        {
            ++GFrameCounter;
            World->Tick(LEVELTICK_All,.01f);
        }
    };
    auto* Player=World->SpawnActor<ADevourCharacter>(Class,FVector(0,0,200),FRotator::ZeroRotator);
    if (TestNotNull(TEXT("Player spawns"),Player))
    {
        Player->GetCharacterMovement()->DisableMovement();
        auto* Forms=Player->GetForms();
        Forms->UnlockForm(EDevourForm::Bulwark);
        TestTrue(TEXT("Switches to Bulwark"),Forms->SetForm(EDevourForm::Bulwark));
        TestEqual(TEXT("Exactly four Bulwark attacks"),Forms->BulwarkAttackSequences.Num(),4);
        TestEqual(TEXT("Mannequin recovery clips are not attached to knight attacks"),Forms->ComboRecoveries[EDevourForm::Bulwark].Sequences.Num(),0);
        if (Forms->BulwarkAttackSequences.Num()==4)
        {
            const TCHAR* ExpectedPaths[]={
                TEXT("/Game/Devour/Animations/BulwarkOneHandString/Bulwark_A_1H_03_Jab_Mid.Bulwark_A_1H_03_Jab_Mid"),
                TEXT("/Game/Animations/Bulwark_Thrust_Low.Bulwark_Thrust_Low"),
                TEXT("/Game/Devour/Animations/BulwarkOneHandString/Bulwark_A_1H_03_Swing_Mid.Bulwark_A_1H_03_Swing_Mid"),
                TEXT("/Game/Animations/Bulwark_Thrust_Mid.Bulwark_Thrust_Mid")};
            for(int32 Index=0;Index<4;++Index)
                TestEqual(TEXT("Authored one-hand attack order"),Forms->BulwarkAttackSequences[Index]->GetPathName(),FString(ExpectedPaths[Index]));
            auto* Melee=Player->FindComponentByClass<UDevourMeleeComponent>();
            auto ActiveClip=[Melee]() -> UAnimSequenceBase*
            {
                auto* Montage=Melee->GetActiveAttack().Montage.Get();
                return Montage && !Montage->SlotAnimTracks.IsEmpty() && !Montage->SlotAnimTracks[0].AnimTrack.AnimSegments.IsEmpty()
                    ? Montage->SlotAnimTracks[0].AnimTrack.AnimSegments[0].GetAnimReference() : nullptr;
            };
            auto ExpectClip=[this,&ActiveClip,Player,Melee](const TCHAR* Label,UAnimSequence* Expected)
            {
                TestTrue(Label,ActiveClip()==Expected);
                auto* Anim=Player->GetVisualMesh()->GetAnimInstance();
                TestTrue(TEXT("Knight plays its native montage directly"),Anim && Anim->Montage_IsPlaying(Melee->GetActiveAttack().Montage));
            };
            USceneCaptureComponent2D* Capture=nullptr;
            UTextureRenderTarget2D* Target=nullptr;
            const FString Directory=FPaths::Combine(FPaths::ProjectSavedDir(),TEXT("Screenshots/BulwarkPlayerCombo"));
            if(FParse::Param(FCommandLine::Get(),TEXT("BulwarkPlayerPreview")))
            {
                const FVector Base=Player->GetActorLocation()-FVector(0,0,96);
                for(const FVector Offset : {FVector(200,-200,220),FVector(-120,180,150)})
                {
                    auto* Light=World->SpawnActor<APointLight>(Base+Offset,FRotator::ZeroRotator);
                    Light->PointLightComponent->SetIntensity(180000.f);
                    Light->PointLightComponent->SetAttenuationRadius(1500.f);
                }
                const FVector Eye=Base+FVector(300,-280,125);
                auto* Camera=World->SpawnActor<ASceneCapture2D>(Eye,(Base+FVector(25,0,90)-Eye).Rotation());
                Capture=Camera->GetCaptureComponent2D();
                Capture->bCaptureEveryFrame=false;
                Capture->bCaptureOnMovement=false;
                Capture->ProjectionType=ECameraProjectionMode::Orthographic;
                Capture->OrthoWidth=340.f;
                Capture->CaptureSource=ESceneCaptureSource::SCS_FinalColorLDR;
                Capture->PostProcessSettings.bOverride_AutoExposureMinBrightness=true;
                Capture->PostProcessSettings.bOverride_AutoExposureMaxBrightness=true;
                Capture->PostProcessSettings.AutoExposureMinBrightness=1.f;
                Capture->PostProcessSettings.AutoExposureMaxBrightness=1.f;
                Capture->ShowFlags.SetMotionBlur(false);
                Target=UKismetRenderingLibrary::CreateRenderTarget2D(World,900,900,RTF_RGBA8);
                Capture->TextureTarget=Target;
                IFileManager::Get().MakeDirectory(*Directory,true);
            }
            auto Snapshot=[World,Capture,Target,&Directory](const TCHAR* Name)
            {
                if(!Capture) return;
                World->SendAllEndOfFrameUpdates();
                Capture->CaptureScene();
                UKismetRenderingLibrary::ExportRenderTarget(World,Target,Directory,FString(Name)+TEXT(".png"));
            };
            Advance(.05f);
            TestTrue(TEXT("First click starts attack"),Melee->TryAttack());
            auto* Visual=Player->GetVisualMesh();
            const FName VisualFoot=Visual->GetBoneIndex(TEXT("RightFoot"))!=INDEX_NONE ? FName(TEXT("RightFoot")) : FName(TEXT("foot_r"));
            const TCHAR* SnapshotNames[]={TEXT("01_Jab_Mid"),TEXT("02_Thrust_Low"),TEXT("03_Sweep_Mid"),TEXT("04_Thrust_Mid")};
            const auto& Timing=Forms->FormTimings[EDevourForm::Bulwark];
            for(int32 Index=0;Index<4;++Index)
            {
                ExpectClip(TEXT("Each buffered click advances through the selected attack string"),Forms->BulwarkAttackSequences[Index]);
                const float StepStarted=World->GetTimeSeconds();
                TestTrue(TEXT("Early click buffers the next hit"),Melee->TryAttack());
                Advance(.04f);
                const FVector FootStart=Visual->GetBoneLocation(VisualFoot);
                Advance(.18f);
                if(Index==1)
                {
                    const float Travel=(Visual->GetBoneLocation(VisualFoot)-FootStart).Size();
                    AddInfo(FString::Printf(TEXT("Visible knight foot moves %.1f cm during the low thrust"),Travel));
                    TestTrue(TEXT("The low-thrust step is not pinned by foot IK"),Visual->GetBoneIndex(VisualFoot)!=INDEX_NONE && Travel>30.f);
                }
                Snapshot(SnapshotNames[Index]);
                while(ActiveClip()==Forms->BulwarkAttackSequences[Index] && World->GetTimeSeconds()-StepStarted<2.f)
                    Advance(.01f);
                const float ExpectedSpacing=Forms->BulwarkAttackInterval*Timing.StepIntervalScales[Index];
                TestTrue(TEXT("Each hit uses its intended combo timing"),FMath::Abs(World->GetTimeSeconds()-StepStarted-ExpectedSpacing)<.04f);
                ExpectClip(TEXT("The next click plays the successor, including the finisher-to-opener loop"),Forms->BulwarkAttackSequences[(Index+1)%4]);
            }
            Advance(1.25f);
            TestFalse(TEXT("Stopping clicks finishes recovery"),Melee->IsAttacking());
            Snapshot(TEXT("Recovered"));
            TestTrue(TEXT("Click before timeout can continue"),Melee->TryAttack());
            ExpectClip(TEXT("Unexpired string continues to low thrust"),Forms->BulwarkAttackSequences[1]);
            Advance(3.f);
            TestTrue(TEXT("Click after timeout starts another attack"),Melee->TryAttack());
            ExpectClip(TEXT("Timeout resets string to the opening jab"),Forms->BulwarkAttackSequences[0]);
            Melee->CancelAttack();
            Advance(.3f);
            TestFalse(TEXT("Cancelling stops the native knight montage"),Visual->GetAnimInstance()->IsAnyMontagePlaying());
            Forms->UnlockForm(EDevourForm::Executioner);
            TestTrue(TEXT("Can switch back to mannequin-driven Executioner"),Forms->SetForm(EDevourForm::Executioner));
            TestTrue(TEXT("Other forms still attack"),Melee->TryAttack());
            TestTrue(TEXT("Executioner still plays on the original mannequin driver"),Player->GetMesh()->GetAnimInstance()->Montage_IsPlaying(Melee->GetActiveAttack().Montage));
            Melee->CancelAttack();
        }
    }
    World->EndPlay(EEndPlayReason::Quit);
    Instance->Shutdown();
    World->DestroyWorld(false);
    GEngine->DestroyWorldContext(World);
    return true;
}
#endif
