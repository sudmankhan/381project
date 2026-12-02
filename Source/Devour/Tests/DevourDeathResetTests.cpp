#if WITH_DEV_AUTOMATION_TESTS
#include "Misc/AutomationTest.h"
#include "DevourCharacter.h"
#include "Combat/DevourAberrationComponent.h"
#include "Combat/DevourFormComponent.h"
#include "Combat/DevourProgressionComponent.h"
#include "Combat/DevourWaveComponent.h"
#include "Core/DevourGameInstance.h"
#include "Engine/Engine.h"
#include "Engine/World.h"
#include "GameFramework/WorldSettings.h"

namespace
{
	// everything a death reload has to roll back, read straight off the game instance
	struct FProgressView
	{
		TMap<EDevourForm, int32> Ranks;
		TSet<EDevourForm> Forms;
		TSet<EDevourAberration> Aberrations;
		EDevourAberration Equipped;
		int32 Waves;
		int32 Kills;

		explicit FProgressView(const UDevourGameInstance* GI)
			: Ranks(GI->ClassRanks), Forms(GI->UnlockedForms), Aberrations(GI->UnlockedAberrations),
			Equipped(GI->EquippedAberration), Waves(GI->WavesCleared), Kills(GI->TotalKills) {}

		bool operator==(const FProgressView& O) const
		{
			return Ranks.OrderIndependentCompareEqual(O.Ranks) && Forms.Num() == O.Forms.Num() && Forms.Includes(O.Forms)
				&& Aberrations.Num() == O.Aberrations.Num() && Aberrations.Includes(O.Aberrations)
				&& Equipped == O.Equipped && Waves == O.Waves && Kills == O.Kills;
		}
	};

	// what an attempt at a level can earn: a wave, a form, an elite devour and some ranks
	void EarnProgress(ADevourCharacter* Player, UDevourGameInstance* GI, EDevourForm Form, EDevourAberration Power)
	{
		Player->GetForms()->UnlockForm(Form);
		Player->GetAberrations()->UnlockAberration(Power);
		Player->GetAberrations()->Equip(Power);
		UDevourProgressionComponent* Progression = Player->FindComponentByClass<UDevourProgressionComponent>();
		for (int32 i = 0; i < 6; ++i)
		{
			Progression->RegisterKill();
		}
		Progression->RankUp(Power);
		++GI->WavesCleared;
	}
}

// a death reload returns the progression to what the level began with, on every level, and again on a second death.
// the level entry here is simulated (snapshot taken by hand) because the maps themselves aren't loaded in automation
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FDevourDeathResetTest, "Devour.Progress.DeathReloadRestoresLevelStart",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FDevourDeathResetTest::RunTest(const FString& Parameters)
{
	UClass* PlayerClass = LoadClass<ADevourCharacter>(nullptr, TEXT("/Game/Devour/Blueprints/BP_DevourCharacter.BP_DevourCharacter_C"));
	if (!TestNotNull(TEXT("Player blueprint loads"), PlayerClass))
	{
		return false;
	}

	UDevourGameInstance* GI = NewObject<UDevourGameInstance>(GEngine);
	GI->InitializeStandalone();
	UWorld* World = GI->GetWorld();
	FURL URL;
	URL.AddOption(TEXT("game=/Script/Engine.GameModeBase"));
	World->SetGameMode(URL);
	World->InitializeActorsForPlay(URL);
	World->GetWorldSettings()->NotifyBeginPlay();

	TestFalse(TEXT("No snapshot before a level begins"), GI->HasLevelSnapshot());
	TestFalse(TEXT("Nothing to restore without a snapshot"), GI->RestoreLevelSnapshot());

	struct FLevelPlan { const TCHAR* Name; EDevourForm Form; EDevourAberration Power; };
	const FLevelPlan Levels[] = {
		{ TEXT("Tutorial"), EDevourForm::Executioner, EDevourAberration::Cleave },
		{ TEXT("Level 2"), EDevourForm::Beast, EDevourAberration::Feast },
		{ TEXT("Level 3"), EDevourForm::Mauler, EDevourAberration::Quake },
	};

	for (const FLevelPlan& Level : Levels)
	{
		// level begins: whatever the earlier levels left is the starting point, a fresh pawn reads it
		ADevourCharacter* Player = World->SpawnActor<ADevourCharacter>(PlayerClass, FVector(0, 0, 200), FRotator::ZeroRotator);
		if (!TestNotNull(*FString::Printf(TEXT("%s: player spawns"), Level.Name), Player))
		{
			continue;
		}
		GI->TakeLevelSnapshot();
		const FProgressView AtEntry(GI);

		// two failed attempts in a row, each one earns things and each death wipes them
		for (int32 Attempt = 1; Attempt <= 2; ++Attempt)
		{
			EarnProgress(Player, GI, Level.Form, Level.Power);
			TestFalse(*FString::Printf(TEXT("%s attempt %d: progress was actually earned"), Level.Name, Attempt), FProgressView(GI) == AtEntry);
			TestTrue(*FString::Printf(TEXT("%s attempt %d: threat went up"), Level.Name, Attempt), GI->WavesCleared > AtEntry.Waves);

			// the You Died screen: restore, then the level reloads and a fresh player is built from the game instance
			TestTrue(*FString::Printf(TEXT("%s attempt %d: restore ran"), Level.Name, Attempt), GI->RestoreLevelSnapshot());
			TestTrue(*FString::Printf(TEXT("%s attempt %d: progression matches level entry"), Level.Name, Attempt), FProgressView(GI) == AtEntry);

			Player->Destroy();
			Player = World->SpawnActor<ADevourCharacter>(PlayerClass, FVector(0, 0, 200), FRotator::ZeroRotator);
			if (!TestNotNull(TEXT("Respawned player"), Player))
			{
				break;
			}
			TestEqual(*FString::Printf(TEXT("%s attempt %d: reloaded player has no earned form"), Level.Name, Attempt),
				Player->GetForms()->IsFormUnlocked(Level.Form), AtEntry.Forms.Contains(Level.Form));
			TestEqual(*FString::Printf(TEXT("%s attempt %d: reloaded player has no earned power"), Level.Name, Attempt),
				Player->GetAberrations()->IsAberrationUnlocked(Level.Power), AtEntry.Aberrations.Contains(Level.Power));
			const UDevourProgressionComponent* Reloaded = Player->FindComponentByClass<UDevourProgressionComponent>();
			TestEqual(*FString::Printf(TEXT("%s attempt %d: reloaded player has entry rank"), Level.Name, Attempt),
				Reloaded->GetRank(Level.Form), AtEntry.Ranks.FindRef(Level.Form));
			TestEqual(*FString::Printf(TEXT("%s attempt %d: reloaded player has entry kill total"), Level.Name, Attempt),
				Reloaded->GetTotalKills(), AtEntry.Kills);
		}

		// the attempt that works: progress stays, and it becomes the next level's starting point
		if (Player)
		{
			EarnProgress(Player, GI, Level.Form, Level.Power);
			const FProgressView Cleared(GI);
			TestFalse(*FString::Printf(TEXT("%s: finishing the level keeps what was earned"), Level.Name), Cleared == AtEntry);
			Player->Destroy();
		}
	}

	// the last level's snapshot is not the first level's, nothing leaks backwards
	TestTrue(TEXT("Threat carried through all three levels"), GI->WavesCleared >= 3);

	World->EndPlay(EEndPlayReason::Quit);
	GI->Shutdown();
	World->DestroyWorld(false);
	GEngine->DestroyWorldContext(World);
	return true;
}

// threat comes from waves cleared and has to rise with it, stay bounded, and drop back after a death reload
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FDevourThreatCurveTest, "Devour.Progress.ThreatCurveAndRestore",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FDevourThreatCurveTest::RunTest(const FString& Parameters)
{
	UDevourGameInstance* GI = NewObject<UDevourGameInstance>(GEngine);
	GI->InitializeStandalone();
	UWorld* World = GI->GetWorld();
	FURL URL;
	URL.AddOption(TEXT("game=/Script/Engine.GameModeBase"));
	World->SetGameMode(URL);
	World->InitializeActorsForPlay(URL);
	World->GetWorldSettings()->NotifyBeginPlay();

	UDevourWaveComponent* Waves = NewObject<UDevourWaveComponent>(World->GetWorldSettings());
	Waves->RegisterComponent();

	TestTrue(TEXT("No threat before any wave is cleared"), FMath::IsNearlyZero(Waves->GetThreat()));
	float Last = 0.0f;
	for (int32 Cleared = 1; Cleared <= 12; ++Cleared)
	{
		GI->WavesCleared = Cleared;
		const float Threat = Waves->GetThreat();
		TestTrue(*FString::Printf(TEXT("Threat rises at %d waves"), Cleared), Threat > Last);
		TestTrue(*FString::Printf(TEXT("Threat stays below 1 at %d waves"), Cleared), Threat < 1.0f);
		Last = Threat;
	}

	// a death reload puts the threat back to the level entry value
	GI->WavesCleared = 4;
	GI->TakeLevelSnapshot();
	const float AtEntry = Waves->GetThreat();
	GI->WavesCleared = 7;
	TestTrue(TEXT("Threat is higher mid attempt"), Waves->GetThreat() > AtEntry);
	GI->RestoreLevelSnapshot();
	TestTrue(TEXT("Threat is back to the level entry value after a death"), FMath::IsNearlyEqual(Waves->GetThreat(), AtEntry));

	World->EndPlay(EEndPlayReason::Quit);
	GI->Shutdown();
	World->DestroyWorld(false);
	GEngine->DestroyWorldContext(World);
	return true;
}
#endif
