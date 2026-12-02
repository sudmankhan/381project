#if WITH_DEV_AUTOMATION_TESTS
#include "Misc/AutomationTest.h"
#include "Combat/DevourEnemy.h"
#include "Combat/DevourEnemyAnimComponent.h"
#include "Combat/DevourEnemyWeaponComponent.h"
#include "Combat/DevourMeleeComponent.h"
#include "Animation/AnimSingleNodeInstance.h"
#include "Animation/AnimSequence.h"
#include "Components/SkeletalMeshComponent.h"
#include "Core/DevourGameInstance.h"
#include "Engine/Engine.h"
#include "Engine/World.h"
#include "GameFramework/WorldSettings.h"

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FDevourRogueEnemyTest, "Devour.Enemy.RogueKnife",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FDevourRogueEnemyTest::RunTest(const FString& Parameters)
{
	UClass* EnemyClass = LoadClass<ADevourEnemy>(nullptr,
		TEXT("/Game/Devour/Blueprints/Enemies/BP_Enemy_Beast.BP_Enemy_Beast_C"));
	if (!TestNotNull(TEXT("Beast blueprint loads"), EnemyClass))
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
	ADevourEnemy* Enemy = World->SpawnActor<ADevourEnemy>(EnemyClass, FVector(0, 0, 300), FRotator::ZeroRotator);
	if (TestNotNull(TEXT("Rogue enemy spawns"), Enemy))
	{
		USkeletalMeshComponent* Mesh = Enemy->GetMesh();
		TestEqual(TEXT("Beast behavior assigned"), Enemy->GetGrantedForm(), EDevourForm::Beast);
		TestEqual(TEXT("Rogue mesh assigned"), Mesh->GetSkeletalMeshAsset()->GetPathName(),
			FString(TEXT("/Game/Fab/Rogue_Character_Model/rogue_all.rogue_all")));
		UDevourEnemyWeaponComponent* Knife = Enemy->FindComponentByClass<UDevourEnemyWeaponComponent>();
		if (TestNotNull(TEXT("Knife component exists"), Knife))
		{
			TestEqual(TEXT("Knife follows the animated mesh"), Knife->GetAttachParent(), static_cast<USceneComponent*>(Mesh));
			TestEqual(TEXT("Knife attached to right hand"), Knife->GetAttachSocketName(), FName(TEXT("hand_r")));
			TestTrue(TEXT("Knife mesh assigned"), Knife->GetStaticMesh() != nullptr);
			TestEqual(TEXT("Cosmetic knife has no collision"), Knife->GetCollisionEnabled(), ECollisionEnabled::NoCollision);
		}
		UDevourEnemyAnimComponent* Driver = Enemy->FindComponentByClass<UDevourEnemyAnimComponent>();
		if (TestNotNull(TEXT("Animation driver exists"), Driver))
		{
			TestTrue(TEXT("Animation driver is active"), Driver->IsActive());
			UAnimSingleNodeInstance* Anim = Mesh->GetSingleNodeInstance();
			if (TestNotNull(TEXT("Animation instance exists"), Anim))
			{
				TestEqual(TEXT("Guard idle plays"), Anim->GetCurrentAsset()->GetName(), FString(TEXT("Rogue_Knife_Idle")));
				TestTrue(TEXT("Enemy starts its normal attack"), Enemy->GetMelee()->TryAttackWith(Enemy->BuildAutoAttack()));
				UAnimSequence* Slash = Cast<UAnimSequence>(Anim->GetCurrentAsset());
				if (TestNotNull(TEXT("Attack plays a sequence"), Slash))
				{
					TestEqual(TEXT("Knife slash selected"), Slash->GetName(), FString(TEXT("Rogue_Knife_Slash")));
					TestEqual(TEXT("Attack uses Rogue skeleton"), Slash->GetSkeleton(), Mesh->GetSkeletalMeshAsset()->GetSkeleton());
				}
				for (int32 Frame = 0; Frame < 120; ++Frame)
				{
					++GFrameCounter;
					World->Tick(LEVELTICK_All, .01f);
				}
				TestEqual(TEXT("Attack returns to guard idle"), Anim->GetCurrentAsset()->GetName(), FString(TEXT("Rogue_Knife_Idle")));
			}
		}
	}
	World->EndPlay(EEndPlayReason::Quit);
	Instance->Shutdown();
	World->DestroyWorld(false);
	GEngine->DestroyWorldContext(World);
	return true;
}
#endif
