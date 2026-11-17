#if WITH_DEV_AUTOMATION_TESTS
#include "Misc/AutomationTest.h"
#include "Combat/DevourWaveComponent.h"
#include "Combat/DevourHealthComponent.h"
#include "Engine/Engine.h"
#include "Engine/GameInstance.h"
#include "Engine/World.h"
#include "EngineUtils.h"
#include "GameFramework/PlayerController.h"
#include "GameFramework/WorldSettings.h"
#include "Kismet/GameplayStatics.h"
#include "TimerManager.h"

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FDevourWavesTest, "Devour.Waves.ThreeWaveEncounter",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FDevourWavesTest::RunTest(const FString& Parameters)
{
	UWorld* World = UWorld::CreateWorld(EWorldType::Game, false);
	FWorldContext& Context = GEngine->CreateNewWorldContext(EWorldType::Game);
	Context.SetCurrentWorld(World);
	UGameInstance* Instance = NewObject<UGameInstance>(GEngine);
	World->SetGameInstance(Instance);
	Context.OwningGameInstance = Instance;
	FURL URL;
	URL.AddOption(TEXT("game=/Script/Engine.GameModeBase"));
	World->SetGameMode(URL);
	World->InitializeActorsForPlay(URL);
	World->GetWorldSettings()->NotifyBeginPlay();
	APlayerController* PC = World->SpawnActor<APlayerController>();
	APawn* Player = World->SpawnActor<APawn>();
	PC->Possess(Player);
	UDevourHealthComponent* PlayerHealth = NewObject<UDevourHealthComponent>(Player);
	PlayerHealth->RegisterComponent();
	for (int32 Index = 0; Index < 2; ++Index)
	{
		ADevourEnemy* Enemy = World->SpawnActor<ADevourEnemy>(FVector(2000.0f + Index * 1000.0f, 0, 100), FRotator::ZeroRotator);
		Enemy->ConfigureWaveEnemy(EDevourEnemyTier::Elite, EDevourForm::Mauler, EDevourAberration::None);
	}
	AActor* Owner = World->SpawnActor<AActor>();
	UDevourWaveComponent* Waves = NewObject<UDevourWaveComponent>(Owner);
	Waves->WaveEnemyCounts = { 2, 3, 4 };
	Waves->BetweenWaveDelay = 0.1f;
	Waves->SpawnInterval = 0.1f;
	Waves->RegisterComponent();
	auto Advance = [World](int32 Steps)
	{
		for (int32 Index = 0; Index < Steps; ++Index)
		{
			++GFrameCounter;
			World->GetTimerManager().Tick(0.11f);
		}
	};
	auto KillLiving = [World]()
	{
		TArray<ADevourEnemy*> Living;
		for (TActorIterator<ADevourEnemy> It(World); It; ++It)
			if (!It->GetHealth()->IsDead()) Living.Add(*It);
		for (ADevourEnemy* Enemy : Living) UGameplayStatics::ApplyDamage(Enemy, 10000.0f, nullptr, nullptr, nullptr);
	};
	Advance(1);
	TestEqual(TEXT("Placed enemies are wave one"), Waves->GetCurrentWave(), 1);
	TestEqual(TEXT("Two enemies tracked"), Waves->GetEnemiesRemaining(), 2);
	KillLiving();
	TestTrue(TEXT("Death advances without waiting for corpse removal"), Waves->GetWaveState() == EDevourWaveState::BetweenWaves);
	Advance(1);
	TestEqual(TEXT("Second wave starts"), Waves->GetCurrentWave(), 2);
	TestEqual(TEXT("Pending spawns count toward remaining"), Waves->GetEnemiesRemaining(), 3);
	Advance(8);
	int32 LivingCount = 0;
	for (TActorIterator<ADevourEnemy> It(World); It; ++It)
	{
		if (It->GetHealth()->IsDead()) continue;
		++LivingCount;
		TestTrue(TEXT("Elite rewards preserved"), It->GetTier() == EDevourEnemyTier::Elite && It->GetGrantedForm() == EDevourForm::Mauler);
	}
	TestEqual(TEXT("Wave two spawned three living enemies"), LivingCount, 3);
	KillLiving();
	Advance(10);
	TestEqual(TEXT("Third wave starts"), Waves->GetCurrentWave(), 3);
	TestEqual(TEXT("Third wave has four enemies"), Waves->GetEnemiesRemaining(), 4);
	KillLiving();
	TestTrue(TEXT("Final clear completes encounter"), Waves->GetWaveState() == EDevourWaveState::Completed);
	Advance(10);
	TestEqual(TEXT("No fourth wave"), Waves->GetCurrentWave(), 3);

	// A separate encounter checks that dying during the intermission cancels the next wave.
	World->SpawnActor<ADevourEnemy>(FVector(6000, 0, 100), FRotator::ZeroRotator);
	AActor* DefeatOwner = World->SpawnActor<AActor>();
	UDevourWaveComponent* DefeatWaves = NewObject<UDevourWaveComponent>(DefeatOwner);
	DefeatWaves->WaveEnemyCounts = { 1, 2, 3 };
	DefeatWaves->BetweenWaveDelay = 0.1f;
	DefeatWaves->RegisterComponent();
	Advance(1);
	KillLiving();
	UGameplayStatics::ApplyDamage(Player, 10000.0f, nullptr, nullptr, nullptr);
	Advance(10);
	TestTrue(TEXT("Player death ends the encounter"), DefeatWaves->GetWaveState() == EDevourWaveState::Defeated);
	TestEqual(TEXT("Death cancels the next wave"), DefeatWaves->GetCurrentWave(), 1);
	World->BeginTearingDown();
	for (FActorIterator It(World); It; ++It) It->RouteEndPlay(EEndPlayReason::Quit);
	World->DestroyWorld(false);
	GEngine->DestroyWorldContext(World);
	return true;
}
#endif
