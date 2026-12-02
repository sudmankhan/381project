#if WITH_DEV_AUTOMATION_TESTS
#include "Misc/AutomationTest.h"
#include "Combat/DevourEnemy.h"
#include "Combat/DevourEnemyWeaponComponent.h"
#include "Animation/AnimSequence.h"
#include "Animation/AnimSingleNodeInstance.h"
#include "Components/SkeletalMeshComponent.h"
#include "Core/DevourGameInstance.h"
#include "Engine/Engine.h"
#include "Engine/SkeletalMesh.h"
#include "Engine/World.h"
#include "GameFramework/WorldSettings.h"

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FDevourMonsterEnemyTest, "Devour.Enemy.MonsterExecutioner",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FDevourMonsterEnemyTest::RunTest(const FString& Parameters)
{
	UClass* EnemyClass = LoadClass<ADevourEnemy>(nullptr,
		TEXT("/Game/Devour/Blueprints/Enemies/BP_Enemy_Executioner.BP_Enemy_Executioner_C"));
	if (!TestNotNull(TEXT("Executioner Blueprint loads"), EnemyClass)) return false;
	UDevourGameInstance* Instance = NewObject<UDevourGameInstance>(GEngine);
	Instance->InitializeStandalone();
	UWorld* World = Instance->GetWorld();
	FURL URL;
	URL.AddOption(TEXT("game=/Script/Engine.GameModeBase"));
	World->SetGameMode(URL);
	World->InitializeActorsForPlay(URL);
	World->GetWorldSettings()->NotifyBeginPlay();
	ADevourEnemy* Enemy = World->SpawnActor<ADevourEnemy>(EnemyClass, FVector(0, 0, 300), FRotator::ZeroRotator);
	if (TestNotNull(TEXT("Monster spawns"), Enemy))
	{
		USkeletalMeshComponent* Mesh = Enemy->GetMesh();
		TestEqual(TEXT("Executioner class behavior"), Enemy->GetGrantedForm(), EDevourForm::Executioner);
		TestEqual(TEXT("Monster mesh assigned"), Mesh->GetSkeletalMeshAsset()->GetName(), FString(TEXT("SKM_Monster")));
		const FRotator Rotation = Mesh->GetRelativeRotation();
		TestTrue(TEXT("Rotation is upright"), FMath::IsNearlyZero(Rotation.Pitch) && FMath::IsNearlyZero(Rotation.Roll));
		TestTrue(TEXT("Mesh faces the actor forward direction"), FMath::IsNearlyZero(FMath::FindDeltaAngleDegrees(Rotation.Yaw, -90.f)));
		Mesh->TickAnimation(0.f, false);
		Mesh->RefreshBoneTransforms();
		TestTrue(TEXT("Animated head is above feet in world space"), Mesh->GetBoneLocation(TEXT("head")).Z - Mesh->GetBoneLocation(TEXT("root")).Z > 100.f);
		UDevourEnemyWeaponComponent* Sword = Enemy->FindComponentByClass<UDevourEnemyWeaponComponent>();
		if (TestNotNull(TEXT("Sword component exists"), Sword))
		{
			TestEqual(TEXT("Sword attached to character mesh"), Sword->GetAttachParent(), static_cast<USceneComponent*>(Mesh));
			TestEqual(TEXT("User socket is used"), Sword->GetAttachSocketName(), FName(TEXT("SwordSocket")));
			TestTrue(TEXT("User socket transform is preserved"), Sword->GetRelativeTransform().Equals(FTransform::Identity, .001f));
			TestTrue(TEXT("Sword mesh exists"), Sword->GetStaticMesh() != nullptr);
		}
		UAnimSingleNodeInstance* Anim = Mesh->GetSingleNodeInstance();
		if (TestNotNull(TEXT("Animation instance exists"), Anim))
		{
			TestEqual(TEXT("Monster idle plays"), Anim->GetCurrentAsset()->GetName(), FString(TEXT("AS_Idle_Monster")));
			TestTrue(TEXT("Executioner starts its sword attack"), Enemy->GetMelee()->TryAttackWith(Enemy->BuildAutoAttack()));
			UAnimSequence* Attack = Cast<UAnimSequence>(Anim->GetCurrentAsset());
			if (TestNotNull(TEXT("Sword attack sequence plays"), Attack))
			{
				TestEqual(TEXT("Retargeted sword attack selected"), Attack->GetName(), FString(TEXT("Monster_Executioner_Slash")));
				TestEqual(TEXT("Attack skeleton matches Monster"), Attack->GetSkeleton(), Mesh->GetSkeletalMeshAsset()->GetSkeleton());
			}
			for (int32 Frame = 0; Frame < 240; ++Frame)
			{
				++GFrameCounter;
				World->Tick(LEVELTICK_All, .01f);
			}
			TestEqual(TEXT("Sword attack returns to idle"), Anim->GetCurrentAsset()->GetName(), FString(TEXT("AS_Idle_Monster")));
		}
	}
	World->EndPlay(EEndPlayReason::Quit);
	Instance->Shutdown();
	World->DestroyWorld(false);
	GEngine->DestroyWorldContext(World);
	return true;
}
#endif
