#if WITH_DEV_AUTOMATION_TESTS
#include "Misc/AutomationTest.h"
#include "DevourCharacter.h"
#include "Animation/AnimInstance.h"
#include "Animation/AnimMontage.h"
#include "Animation/AnimSequence.h"
#include "Animation/AnimSingleNodeInstance.h"
#include "Components/SkeletalMeshComponent.h"
#include "Combat/DevourMeleeComponent.h"
#include "Combat/DevourAberrationComponent.h"
#include "Core/DevourGameInstance.h"
#include "GameFramework/CharacterMovementComponent.h"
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

// phase 1: roll drops your own swing, and a press made while busy fires when it can
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FDevourRollCancelTest, "Devour.Roll.CancelsAttackAndBuffersInput",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FDevourRollCancelTest::RunTest(const FString& Parameters)
{
	UClass* PlayerClass = LoadClass<ADevourCharacter>(nullptr, TEXT("/Game/Devour/Blueprints/BP_DevourCharacter.BP_DevourCharacter_C"));
	if (!TestNotNull(TEXT("Player blueprint loads"), PlayerClass))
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
		// no floor in the test world, so pin the movement mode the roll checks
		Player->GetCharacterMovement()->SetMovementMode(MOVE_Walking);

		UDevourMeleeComponent* Melee = Player->GetMelee();
		FDevourMeleeAttack Slow;
		Slow.WindupTime = 5.0f;
		Slow.RecoveryTime = 1.0f;
		TestTrue(TEXT("Swing starts"), Melee->TryAttackWith(Slow));
		TestTrue(TEXT("Swing is running"), Melee->IsAttacking());

		Player->StartRoll();
		TestTrue(TEXT("Rolling mid swing works"), Player->IsRolling());
		TestFalse(TEXT("The roll cancelled the swing"), Melee->IsAttacking());

		// the cancelled swing must not land when its old timer would have fired
		for (int32 Index = 0; Index < 4; ++Index) { ++GFrameCounter; World->Tick(LEVELTICK_All, 0.05f); }
		TestFalse(TEXT("Cancelled swing stays cancelled"), Melee->IsAttacking());

		// a click during the roll is kept and fires once the roll is over
		Player->DoAttack();
		TestTrue(TEXT("Attack pressed mid roll is buffered"), Player->HasBufferedInput());
		for (int32 Index = 0; Index < 12; ++Index) { ++GFrameCounter; World->Tick(LEVELTICK_All, 0.05f); }
		TestFalse(TEXT("Roll has ended"), Player->IsRolling());
		// the roll rebuilds the anim instance, swings must still be unable to move the capsule
		const UAnimInstance* Anim = Player->GetMesh()->GetAnimInstance();
		TestTrue(TEXT("Swing root motion stays ignored after a roll"), Anim && Anim->RootMotionMode == ERootMotionMode::IgnoreRootMotion);
		TestTrue(TEXT("Buffered attack fired after the roll"), Melee->IsAttacking());
		TestFalse(TEXT("Buffer is spent"), Player->HasBufferedInput());
	}

	World->EndPlay(EEndPlayReason::Quit);
	Instance->Shutdown();
	World->DestroyWorld(false);
	GEngine->DestroyWorldContext(World);
	return true;
}

// carapace cuts through your own swing, the other powers still wait for it
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FDevourCarapacePriorityTest, "Devour.Combat.CarapaceInterruptsSwing",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FDevourCarapacePriorityTest::RunTest(const FString& Parameters)
{
	UClass* PlayerClass = LoadClass<ADevourCharacter>(nullptr, TEXT("/Game/Devour/Blueprints/BP_DevourCharacter.BP_DevourCharacter_C"));
	if (!TestNotNull(TEXT("Player blueprint loads"), PlayerClass))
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
		UDevourMeleeComponent* Melee = Player->GetMelee();
		UDevourAberrationComponent* Powers = Player->GetAberrations();
		FDevourMeleeAttack Slow;
		Slow.WindupTime = 5.0f;
		Slow.RecoveryTime = 1.0f;

		Powers->UnlockAberration(EDevourAberration::Feast);
		Powers->Equip(EDevourAberration::Feast);
		TestTrue(TEXT("Swing starts"), Melee->TryAttackWith(Slow));
		TestFalse(TEXT("Feast waits for the swing"), Powers->TryActivate());
		TestTrue(TEXT("The swing is untouched"), Melee->IsAttacking());

		Powers->UnlockAberration(EDevourAberration::Carapace);
		Powers->Equip(EDevourAberration::Carapace);
		TestTrue(TEXT("Carapace fires mid swing"), Powers->TryActivate());
		TestFalse(TEXT("Carapace cancelled the swing"), Melee->IsAttacking());

		// on cooldown now, so a second press must leave the new swing alone
		TestTrue(TEXT("A new swing starts"), Melee->TryAttackWith(Slow));
		TestFalse(TEXT("Carapace on cooldown is refused"), Powers->TryActivate());
		TestTrue(TEXT("A refused press keeps the swing"), Melee->IsAttacking());
	}

	World->EndPlay(EEndPlayReason::Quit);
	Instance->Shutdown();
	World->DestroyWorld(false);
	GEngine->DestroyWorldContext(World);
	return true;
}
#endif
