#if WITH_DEV_AUTOMATION_TESTS
#include "Misc/AutomationTest.h"
#include "Combat/DevourEnemy.h"
#include "Combat/DevourHealthComponent.h"
#include "Components/CapsuleComponent.h"
#include "Components/SkeletalMeshComponent.h"
#include "Core/DevourGameInstance.h"
#include "Engine/Engine.h"
#include "Engine/World.h"
#include "GameFramework/WorldSettings.h"
#include "Kismet/GameplayStatics.h"
#include "PhysicsEngine/BodyInstance.h"
#include "PhysicsEngine/PhysicsAsset.h"

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FDevourEnemyRagdollTest, "Devour.Enemy.RogueAndMonsterRagdolls",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FDevourEnemyRagdollTest::RunTest(const FString& Parameters)
{
	UDevourGameInstance* Instance = NewObject<UDevourGameInstance>(GEngine);
	Instance->InitializeStandalone();
	UWorld* World = Instance->GetWorld();
	FURL URL;
	URL.AddOption(TEXT("game=/Script/Engine.GameModeBase"));
	World->SetGameMode(URL);
	World->InitializeActorsForPlay(URL);
	World->GetWorldSettings()->NotifyBeginPlay();
	int32 Index = 0;
	for (const TCHAR* Name : { TEXT("Beast"), TEXT("Executioner") })
	{
		const FString Path = FString::Printf(TEXT("/Game/Devour/Blueprints/Enemies/BP_Enemy_%s.BP_Enemy_%s_C"), Name, Name);
		UClass* EnemyClass = LoadClass<ADevourEnemy>(nullptr, *Path);
		if (!TestNotNull(FString(Name) + TEXT(" Blueprint loads"), EnemyClass)) continue;
		ADevourEnemy* Enemy = World->SpawnActor<ADevourEnemy>(EnemyClass, FVector(Index++ * 1000., 0, 300), FRotator::ZeroRotator);
		if (!TestNotNull(FString(Name) + TEXT(" spawns"), Enemy)) continue;
		USkeletalMeshComponent* Mesh = Enemy->GetMesh();
		UPhysicsAsset* Physics = Mesh->GetPhysicsAsset();
		if (TestNotNull(FString(Name) + TEXT(" has a physics asset"), Physics))
		{
			TestTrue(FString(Name) + TEXT(" has full-body collision shapes"), Physics->SkeletalBodySetups.Num() >= 10);
			AddInfo(FString::Printf(TEXT("%s: %d physics bodies"), Name, Physics->SkeletalBodySetups.Num()));
		}
		Mesh->TickAnimation(0.f, false);
		Mesh->RefreshBoneTransforms();
		TestFalse(FString(Name) + TEXT(" stays animated while alive"), Mesh->IsSimulatingPhysics());
		UGameplayStatics::ApplyDamage(Enemy, Enemy->GetHealth()->MaxHealth * 2.f, nullptr, nullptr, nullptr);
		TestTrue(FString(Name) + TEXT(" is dead"), Enemy->GetHealth()->IsDead());
		TestTrue(FString(Name) + TEXT(" enters ragdoll simulation"), Mesh->IsSimulatingPhysics());
		// Ignoring the camera changes the named preset to Custom; verify the
		// collision behavior rather than its preset label.
		TestEqual(FString(Name) + TEXT(" enables physics collision"), Mesh->GetCollisionEnabled(), ECollisionEnabled::QueryAndPhysics);
		TestEqual(FString(Name) + TEXT(" collides with the floor"), Mesh->GetCollisionResponseToChannel(ECC_WorldStatic), ECR_Block);
		TestEqual(FString(Name) + TEXT(" capsule no longer blocks player"), Enemy->GetCapsuleComponent()->GetCollisionEnabled(), ECollisionEnabled::NoCollision);
		TestEqual(FString(Name) + TEXT(" corpse does not block camera"), Mesh->GetCollisionResponseToChannel(ECC_Camera), ECR_Ignore);
		FBodyInstance* Pelvis = Mesh->GetBodyInstance(TEXT("pelvis"));
		if (TestNotNull(FString(Name) + TEXT(" pelvis physics body exists"), Pelvis))
		{
			TestTrue(FString(Name) + TEXT(" pelvis is simulated"), Mesh->IsSimulatingPhysics(TEXT("pelvis")));
			const float StartHeight = Pelvis->GetUnrealWorldTransform().GetLocation().Z;
			for (int32 Frame = 0; Frame < 60; ++Frame)
			{
				++GFrameCounter;
				World->Tick(LEVELTICK_All, 1.f / 60.f);
			}
			TestTrue(FString(Name) + TEXT(" corpse falls under gravity"), Pelvis->GetUnrealWorldTransform().GetLocation().Z < StartHeight - 20.f);
		}
	}
	World->EndPlay(EEndPlayReason::Quit);
	Instance->Shutdown();
	World->DestroyWorld(false);
	GEngine->DestroyWorldContext(World);
	return true;
}
#endif
