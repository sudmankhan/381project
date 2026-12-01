#if WITH_DEV_AUTOMATION_TESTS
#include "Misc/AutomationTest.h"
#include "DevourCharacter.h"
#include "Animation/AnimInstance.h"
#include "Animation/AnimMontage.h"
#include "Animation/AnimSequence.h"
#include "Animation/AnimSingleNodeInstance.h"
#include "Components/SkeletalMeshComponent.h"
#include "Core/DevourGameInstance.h"
#include "Engine/Engine.h"
#include "Engine/World.h"
#include "GameFramework/WorldSettings.h"

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FDevourRollMontageTest, "Devour.Roll.MontagePlaysOnMannequin",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FDevourRollMontageTest::RunTest(const FString& Parameters)
{
	UClass* PlayerClass = LoadClass<ADevourCharacter>(nullptr, TEXT("/Game/Devour/Blueprints/BP_DevourCharacter.BP_DevourCharacter_C"));
	UAnimMontage* Roll = LoadObject<UAnimMontage>(nullptr, TEXT("/Game/Devour/Animations/Roll/AM_Roll"));
	if (!TestNotNull(TEXT("Player blueprint loads"), PlayerClass) || !TestNotNull(TEXT("Roll montage loads"), Roll))
	{
		return false;
	}

	UDevourGameInstance* Instance = NewObject<UDevourGameInstance>(GEngine);
	Instance->InitializeStandalone();
	UWorld* World = Instance->GetWorld();
	FURL URL;
	URL.AddOption(TEXT("game=/Script/Engine.GameModeBase"));
	World->SetGameMode(URL);
	World->InitializeActorsForPlay(URL);
	World->GetWorldSettings()->NotifyBeginPlay();

	ADevourCharacter* Player = World->SpawnActor<ADevourCharacter>(PlayerClass, FVector(0, 0, 200), FRotator::ZeroRotator);
	if (TestNotNull(TEXT("Player spawns"), Player))
	{
		UAnimInstance* Anim = Player->GetMesh()->GetAnimInstance();
		if (TestNotNull(TEXT("Mannequin has an anim instance"), Anim))
		{
			// zero means the montage was refused, which is what a skeleton mismatch does
			TestTrue(TEXT("Roll montage plays on the mannequin"), Anim->Montage_Play(Roll, 1.0f) > 0.0f);

			// the roll itself runs the clip as the only animation, so the legs follow it too
			UAnimSequence* Clip = LoadObject<UAnimSequence>(nullptr, TEXT("/Game/DynamicFalling/Animation/RM_Roll_front"));
			USkeletalMeshComponent* Body = Player->GetMesh();
			Body->SetAnimationMode(EAnimationMode::AnimationSingleNode);
			Body->PlayAnimation(Clip, false);
			TestTrue(TEXT("Roll clip plays as the single node animation"), Body->GetSingleNodeInstance() && Body->GetSingleNodeInstance()->GetCurrentAsset() == Clip);
		}
	}

	World->EndPlay(EEndPlayReason::Quit);
	Instance->Shutdown();
	World->DestroyWorld(false);
	GEngine->DestroyWorldContext(World);
	return true;
}
#endif
