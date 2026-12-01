#if WITH_DEV_AUTOMATION_TESTS
#include "Misc/AutomationTest.h"
#include "Combat/DevourEnemy.h"
#include "Combat/DevourEnemyAnimComponent.h"
#include "Combat/DevourHealthComponent.h"
#include "Animation/AnimSingleNodeInstance.h"
#include "Components/SkeletalMeshComponent.h"
#include "Core/DevourGameInstance.h"
#include "Engine/Engine.h"
#include "Engine/World.h"
#include "GameFramework/WorldSettings.h"
#include "Kismet/GameplayStatics.h"

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FDevourEnemyAnimTest, "Devour.Enemy.ClipDriver",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FDevourEnemyAnimTest::RunTest(const FString& Parameters)
{
	UClass* MaulerClass = LoadClass<ADevourEnemy>(nullptr, TEXT("/Game/Devour/Blueprints/Enemies/BP_Enemy_Mauler.BP_Enemy_Mauler_C"));
	if (!TestNotNull(TEXT("Mauler blueprint loads"), MaulerClass))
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

	ADevourEnemy* Mauler = World->SpawnActor<ADevourEnemy>(MaulerClass, FVector(0, 0, 300), FRotator::ZeroRotator);
	if (TestNotNull(TEXT("Mauler spawns"), Mauler))
	{
		USkeletalMeshComponent* Mesh = Mauler->GetMesh();
		TestNotNull(TEXT("Has a mesh"), Mesh->GetSkeletalMeshAsset());
		TestTrue(TEXT("Clip driver is active"), Mauler->FindComponentByClass<UDevourEnemyAnimComponent>()->IsActive());
		TestEqual(TEXT("Single node mode"), Mesh->GetAnimationMode(), EAnimationMode::AnimationSingleNode);
		TestNotNull(TEXT("Idle clip is playing"), Mesh->GetSingleNodeInstance() ? Mesh->GetSingleNodeInstance()->GetCurrentAsset() : nullptr);

		// dying plays the death clip and keeps the body on the capsule instead of ragdolling
		UGameplayStatics::ApplyDamage(Mauler, Mauler->GetHealth()->MaxHealth * 2.0f, nullptr, nullptr, nullptr);
		TestTrue(TEXT("Dead"), Mauler->GetHealth()->IsDead());
		TestFalse(TEXT("No ragdoll when a death clip exists"), Mesh->IsSimulatingPhysics());
	}

	World->EndPlay(EEndPlayReason::Quit);
	Instance->Shutdown();
	World->DestroyWorld(false);
	GEngine->DestroyWorldContext(World);
	return true;
}
#endif
