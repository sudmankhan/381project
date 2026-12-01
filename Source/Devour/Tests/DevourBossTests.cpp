#if WITH_DEV_AUTOMATION_TESTS
#include "Misc/AutomationTest.h"
#include "Combat/DevourBoss.h"
#include "Combat/DevourHealthComponent.h"
#include "Combat/DevourMeleeComponent.h"
#include "Core/DevourGameInstance.h"
#include "Engine/Engine.h"
#include "Engine/GameInstance.h"
#include "Engine/World.h"
#include "EngineUtils.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "GameFramework/WorldSettings.h"
#include "Kismet/GameplayStatics.h"

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FDevourBossTest, "Devour.Boss.PhasesAndPatterns",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FDevourBossTest::RunTest(const FString& Parameters)
{
	UDevourGameInstance* Instance = NewObject<UDevourGameInstance>(GEngine);
	Instance->InitializeStandalone();
	UWorld* World = Instance->GetWorld();
	FURL URL;
	URL.AddOption(TEXT("game=/Script/Engine.GameModeBase"));
	World->SetGameMode(URL);
	World->InitializeActorsForPlay(URL);
	World->GetWorldSettings()->NotifyBeginPlay();

	ADevourBoss* Boss = World->SpawnActor<ADevourBoss>(ADevourBoss::StaticClass(), FVector(0, 0, 200), FRotator::ZeroRotator);
	if (TestNotNull(TEXT("Boss spawns"), Boss))
	{
		UDevourHealthComponent* Health = Boss->GetHealth();
		TestEqual(TEXT("Starts in phase one"), Boss->GetPhase(), 1);

		// nothing fits out of range, and one move starts when the player is close
		TestFalse(TEXT("No pattern out of range"), Boss->TryStartPattern(7000.0f));
		TestTrue(TEXT("A pattern starts in range"), Boss->TryStartPattern(300.0f));
		TestTrue(TEXT("Pattern is active"), Boss->IsPatternActive());
		TestFalse(TEXT("Only one pattern at a time"), Boss->TryStartPattern(300.0f));

		// phase two comes once at half health and speeds the boss up a single time
		const float PhaseOneSpeed = Boss->GetCharacterMovement()->MaxWalkSpeed;
		UGameplayStatics::ApplyDamage(Boss, Health->MaxHealth * 0.55f, nullptr, nullptr, nullptr);
		TestEqual(TEXT("Enrages at half health"), Boss->GetPhase(), 2);
		const float PhaseTwoSpeed = Boss->GetCharacterMovement()->MaxWalkSpeed;
		TestTrue(TEXT("Phase two is faster"), PhaseTwoSpeed > PhaseOneSpeed);
		UGameplayStatics::ApplyDamage(Boss, Health->MaxHealth * 0.1f, nullptr, nullptr, nullptr);
		TestTrue(TEXT("Phase two speed only applies once"), FMath::IsNearlyEqual(Boss->GetCharacterMovement()->MaxWalkSpeed, PhaseTwoSpeed));

		// a boss is never a devourable corpse, so killing it completes the wave on its own
		UGameplayStatics::ApplyDamage(Boss, Health->MaxHealth, nullptr, nullptr, nullptr);
		TestTrue(TEXT("Boss dies"), Health->IsDead());
		TestFalse(TEXT("Death ends the pattern"), Boss->IsPatternActive());
		TestFalse(TEXT("Boss corpse can't be devoured"), Boss->IsDevourable());
		TestFalse(TEXT("Dead boss starts nothing"), Boss->TryStartPattern(300.0f));
	}

	World->EndPlay(EEndPlayReason::Quit);
	Instance->Shutdown();
	World->DestroyWorld(false);
	GEngine->DestroyWorldContext(World);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FDevourBossSummonTest, "Devour.Boss.LeapAndSummon",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FDevourBossSummonTest::RunTest(const FString& Parameters)
{
	UDevourGameInstance* Instance = NewObject<UDevourGameInstance>(GEngine);
	Instance->InitializeStandalone();
	UWorld* World = Instance->GetWorld();
	FURL URL;
	URL.AddOption(TEXT("game=/Script/Engine.GameModeBase"));
	World->SetGameMode(URL);
	World->InitializeActorsForPlay(URL);
	World->GetWorldSettings()->NotifyBeginPlay();

	ADevourBoss* Boss = World->SpawnActor<ADevourBoss>(ADevourBoss::StaticClass(), FVector(0, 0, 200), FRotator::ZeroRotator);
	if (TestNotNull(TEXT("Boss spawns"), Boss))
	{
		// far away only the summon fits, the leap tops out below this
		TestTrue(TEXT("Summon starts from far away"), Boss->TryStartPattern(3000.0f));
		for (int32 i = 0; i < 25; ++i)
		{
			// the manager ignores a second tick in the same frame
			++GFrameCounter;
			World->GetTimerManager().Tick(0.1f);
		}
		auto CountAdds = [&]()
		{
			int32 Count = 0;
			for (TActorIterator<ADevourEnemy> It(World); It; ++It)
			{
				Count += (*It != Boss);
			}
			return Count;
		};
		TestEqual(TEXT("Summon spawns the adds"), CountAdds(), 2);
		TestFalse(TEXT("Summon is over"), Boss->IsPatternActive());

		// adds are the boss's, they go when it dies
		UGameplayStatics::ApplyDamage(Boss, Boss->GetHealth()->MaxHealth * 2.0f, nullptr, nullptr, nullptr);
		TestEqual(TEXT("Adds die with the boss"), CountAdds(), 0);
	}

	World->EndPlay(EEndPlayReason::Quit);
	Instance->Shutdown();
	World->DestroyWorld(false);
	GEngine->DestroyWorldContext(World);
	return true;
}
#endif
