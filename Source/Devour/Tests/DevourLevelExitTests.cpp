#if WITH_DEV_AUTOMATION_TESTS
#include "Misc/AutomationTest.h"
#include "Core/DevourLevelExit.h"
#include "Core/DevourGameInstance.h"
#include "DevourCharacter.h"
#include "Combat/DevourWaveComponent.h"
#include "Combat/DevourEnemy.h"
#include "Combat/DevourHealthComponent.h"
#include "Engine/Engine.h"
#include "Engine/World.h"
#include "GameFramework/GameModeBase.h"
#include "GameFramework/WorldSettings.h"
#include "Kismet/GameplayStatics.h"
#include "TimerManager.h"

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FDevourLevelExitTest, "Devour.LevelExit.TutorialGateAndTravel",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FDevourLevelExitTest::RunTest(const FString& Parameters)
{
	UDevourGameInstance* GI = NewObject<UDevourGameInstance>(GEngine);
	GI->InitializeStandalone();
	UWorld* World = GI->GetWorld();
	FURL URL;
	URL.AddOption(TEXT("game=/Game/Devour/Blueprints/BP_DevourGameMode.BP_DevourGameMode_C"));
	World->SetGameMode(URL);
	World->InitializeActorsForPlay(URL);
	UDevourWaveComponent* Waves = World->GetAuthGameMode()->FindComponentByClass<UDevourWaveComponent>();
	if (!TestNotNull(TEXT("Gameplay mode has a wave component"), Waves)) return false;
	Waves->WaveEnemyCounts = { 1 };
	World->GetWorldSettings()->NotifyBeginPlay();
	UClass* PlayerClass = LoadClass<ADevourCharacter>(nullptr, TEXT("/Game/Devour/Blueprints/BP_DevourCharacter.BP_DevourCharacter_C"));
	ADevourCharacter* Player = World->SpawnActor<ADevourCharacter>(PlayerClass);
	ADevourEnemy* Enemy = World->SpawnActor<ADevourEnemy>(FVector(3000, 0, 100), FRotator::ZeroRotator);
	ADevourLevelExit* Exit = World->SpawnActor<ADevourLevelExit>(FVector(100, 0, 0), FRotator::ZeroRotator);
	TestTrue(TEXT("Nearby exit is discoverable"), Player->FindLevelExit() == Exit);
	TestFalse(TEXT("Unfinished tutorial blocks interaction"), Exit->TryInteract(Player));
	TestFalse(TEXT("Blocked interaction does not unlock Level 2"), GI->IsLevelUnlocked(1));
	TestTrue(TEXT("Locked prompt explains the tutorial requirement"), Exit->GetInteractionPrompt(Player).ToString().Contains(TEXT("Clear tutorial")));
	++GFrameCounter;
	World->GetTimerManager().Tick(.1f);
	TestTrue(TEXT("Tutorial encounter starts"), Waves->GetWaveState() == EDevourWaveState::Fighting);
	UGameplayStatics::ApplyDamage(Enemy, 100000, nullptr, Player, nullptr);
	TestTrue(TEXT("Clearing final encounter completes tutorial"), Waves->GetWaveState() == EDevourWaveState::Completed);
	TestTrue(TEXT("Door is ready after completion"), Exit->CanInteract(Player));
	TestTrue(TEXT("Ready prompt names Level 2 and its key"), Exit->GetInteractionPrompt(Player).ToString() == TEXT("[F] Enter Level 2"));
	Player->SetActorLocation(FVector(2000, 0, 0));
	TestFalse(TEXT("Exit cannot be used remotely"), Exit->TryInteract(Player));
	Player->SetActorLocation(FVector::ZeroVector);
	Exit->TargetLevelIndex = 99;
	TestFalse(TEXT("Invalid destination blocks travel"), Exit->TryInteract(Player));
	Exit->TargetLevelIndex = 1;
	GI->UnlockedAberrations.Add(EDevourAberration::Feast);
	GI->EquippedAberration = EDevourAberration::Feast;
	TestTrue(TEXT("Interaction queues level travel"), Exit->TryInteract(Player));
	TestTrue(TEXT("Level 2 is unlocked"), GI->IsLevelUnlocked(1));
	FWorldContext& Context = GEngine->GetWorldContextFromWorldChecked(World);
	TestTrue(TEXT("Destination is the existing Level 2 map"), Context.TravelURL.Contains(TEXT("/Game/Maps/Lvl_Level2")));
	TestTrue(TEXT("Run progression is retained"), GI->UnlockedAberrations.Contains(EDevourAberration::Feast) && GI->EquippedAberration == EDevourAberration::Feast);
	TestFalse(TEXT("Repeated input does not queue duplicate travel"), Exit->TryInteract(Player));
	Context.TravelURL.Reset();
	World->EndPlay(EEndPlayReason::Quit);
	GI->Shutdown();
	World->DestroyWorld(false);
	GEngine->DestroyWorldContext(World);
	return true;
}
#endif
