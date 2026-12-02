#if WITH_DEV_AUTOMATION_TESTS
#include "Misc/AutomationTest.h"
#include "Combat/DevourBoss.h"
#include "Combat/DevourBossWall.h"
#include "Engine/StaticMeshActor.h"
#include "Combat/DevourHealthComponent.h"
#include "Combat/DevourMeleeComponent.h"
#include "Core/DevourGameInstance.h"
#include "Engine/Engine.h"
#include "Engine/GameInstance.h"
#include "Engine/World.h"
#include "EngineUtils.h"
#include "GameFramework/Character.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "GameFramework/PlayerController.h"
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

		// the player is too far for the first move, and it starts once they are close
		TestFalse(TEXT("No pattern out of range"), Boss->TryStartPattern(7000.0f));
		TestTrue(TEXT("A pattern starts in range"), Boss->TryStartPattern(300.0f));
		TestTrue(TEXT("The order opens with the combo"), Boss->GetLastPattern() == EDevourBossPattern::Combo);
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
		TestTrue(TEXT("Summon starts"), Boss->ForcePattern(EDevourBossPattern::SummonAdds));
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

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FDevourBossOrderTest, "Devour.Boss.SetMoveOrder",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FDevourBossOrderTest::RunTest(const FString& Parameters)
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
		// runs the clock until the boss is free to start its next move
		auto StartNext = [&]()
		{
			for (int32 i = 0; i < 600; ++i)
			{
				if (Boss->TryStartPattern(100.0f))
				{
					return true;
				}
				++GFrameCounter;
				World->TimeSeconds += 0.1;
				World->GetTimerManager().Tick(0.1f);
			}
			return false;
		};
		int32 Step = 0;
		auto Expect = [&](std::initializer_list<EDevourBossPattern> Order)
		{
			for (const EDevourBossPattern Wanted : Order)
			{
				const bool bStarted = StartNext();
				TestTrue(FString::Printf(TEXT("Move %d is in order"), ++Step), bStarted && Boss->GetLastPattern() == Wanted);
			}
		};

		using EMove = EDevourBossPattern;
		// no player in this world, so the leap gives up at once, it still takes its turn
		Expect({ EMove::Combo, EMove::GroundSlam, EMove::LeapSlam, EMove::Spin, EMove::SummonAdds, EMove::Combo });
		UGameplayStatics::ApplyDamage(Boss, Boss->GetHealth()->MaxHealth * 0.55f, nullptr, nullptr, nullptr);
		Expect({ EMove::RaiseWalls, EMove::Laser360, EMove::LeapSlam, EMove::Combo });
	}

	World->EndPlay(EEndPlayReason::Quit);
	Instance->Shutdown();
	World->DestroyWorld(false);
	GEngine->DestroyWorldContext(World);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FDevourBossPhaseTwoMovesTest, "Devour.Boss.RearWeakPointWallsLaser",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FDevourBossPhaseTwoMovesTest::RunTest(const FString& Parameters)
{
	UDevourGameInstance* Instance = NewObject<UDevourGameInstance>(GEngine);
	Instance->InitializeStandalone();
	UWorld* World = Instance->GetWorld();
	FURL URL;
	URL.AddOption(TEXT("game=/Script/Engine.GameModeBase"));
	World->SetGameMode(URL);
	World->InitializeActorsForPlay(URL);
	World->GetWorldSettings()->NotifyBeginPlay();

	auto TickSeconds = [&](float Seconds)
	{
		for (float T = 0.0f; T < Seconds; T += 0.05f)
		{
			// the manager ignores a second tick in the same frame
			++GFrameCounter;
			World->GetTimerManager().Tick(0.05f);
		}
	};

	ADevourBoss* Boss = World->SpawnActor<ADevourBoss>(ADevourBoss::StaticClass(), FVector(0, 0, 200), FRotator::ZeroRotator);
	AStaticMeshActor* Front = World->SpawnActor<AStaticMeshActor>(FVector(500, 0, 200), FRotator::ZeroRotator);
	AStaticMeshActor* Behind = World->SpawnActor<AStaticMeshActor>(FVector(-500, 0, 200), FRotator::ZeroRotator);
	if (TestNotNull(TEXT("Boss spawns"), Boss) && TestNotNull(TEXT("Causers spawn"), Front) && TestNotNull(TEXT("Causers spawn"), Behind))
	{
		UDevourHealthComponent* Health = Boss->GetHealth();

		// facing +X: a hit from in front is normal, from behind is the soft spot
		float Before = Health->GetHealth();
		UGameplayStatics::ApplyDamage(Boss, 20.0f, nullptr, Front, nullptr);
		const float FrontLoss = Before - Health->GetHealth();
		Before = Health->GetHealth();
		UGameplayStatics::ApplyDamage(Boss, 20.0f, nullptr, Behind, nullptr);
		const float RearLoss = Before - Health->GetHealth();
		TestTrue(TEXT("Front hit is normal"), FMath::IsNearlyEqual(FrontLoss, 20.0f, 0.01f));
		TestTrue(TEXT("Rear hit does more"), RearLoss > FrontLoss * 1.5f);

		// walls go up after their telegraph and are cleaned up with the boss
		auto CountWalls = [&]()
		{
			int32 Count = 0;
			for (TActorIterator<ADevourBossWall> It(World); It; ++It)
			{
				++Count;
			}
			return Count;
		};
		TestTrue(TEXT("Walls start"), Boss->ForcePattern(EDevourBossPattern::RaiseWalls));
		TickSeconds(3.0f);
		TestFalse(TEXT("Walls move is over"), Boss->IsPatternActive());

		// laser runs its whole slow sweep and ends
		TestTrue(TEXT("Laser starts"), Boss->ForcePattern(EDevourBossPattern::Laser360));
		TestFalse(TEXT("One pattern at a time"), Boss->ForcePattern(EDevourBossPattern::Laser360));
		TickSeconds(8.0f);
		TestTrue(TEXT("Laser is still sweeping late on"), Boss->IsPatternActive());
		TickSeconds(3.0f);
		TestFalse(TEXT("Laser is over"), Boss->IsPatternActive());

		// the spin travels faster than a walk, turns the boss, and gives the speed back after
		UCharacterMovementComponent* Movement = Boss->GetCharacterMovement();
		const float WalkSpeed = Movement->MaxWalkSpeed;
		TestTrue(TEXT("Spin starts"), Boss->ForcePattern(EDevourBossPattern::Spin));
		TestFalse(TEXT("Not moving during the warning"), Boss->IsSpinning());
		TickSeconds(1.5f);
		TestTrue(TEXT("Spinning after the warning"), Boss->IsSpinning());
		TestTrue(TEXT("Spin is only slightly faster than walking"), Movement->MaxWalkSpeed > WalkSpeed && Movement->MaxWalkSpeed < WalkSpeed * 1.25f);
		const float YawBefore = Boss->GetActorRotation().Yaw;
		TickSeconds(0.05f);
		TestTrue(TEXT("Spin turns the boss"), FMath::Abs(FMath::FindDeltaAngleDegrees(YawBefore, Boss->GetActorRotation().Yaw)) > 30.0f);
		TickSeconds(5.0f);
		TestFalse(TEXT("Spin is over"), Boss->IsPatternActive());
		TestTrue(TEXT("Walk speed is back"), FMath::IsNearlyEqual(Movement->MaxWalkSpeed, WalkSpeed, 0.1f));

		UGameplayStatics::ApplyDamage(Boss, Health->MaxHealth * 2.0f, nullptr, Front, nullptr);
		TestEqual(TEXT("No walls left after the boss dies"), CountWalls(), 0);
	}

	World->EndPlay(EEndPlayReason::Quit);
	Instance->Shutdown();
	World->DestroyWorld(false);
	GEngine->DestroyWorldContext(World);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FDevourBossWallDamageTest, "Devour.Boss.WallDamage",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FDevourBossWallDamageTest::RunTest(const FString& Parameters)
{
	UDevourGameInstance* Instance = NewObject<UDevourGameInstance>(GEngine);
	Instance->InitializeStandalone();
	UWorld* World = Instance->GetWorld();
	FURL URL;
	URL.AddOption(TEXT("game=/Script/Engine.GameModeBase"));
	World->SetGameMode(URL);
	World->InitializeActorsForPlay(URL);
	World->GetWorldSettings()->NotifyBeginPlay();

	auto TickSeconds = [&](float Seconds)
	{
		for (float T = 0.0f; T < Seconds - 0.001f; T += 0.05f)
		{
			++GFrameCounter;
			World->TimeSeconds += 0.05;
			World->GetTimerManager().Tick(0.05f);
		}
	};

	ADevourBoss* Boss = World->SpawnActor<ADevourBoss>(ADevourBoss::StaticClass(), FVector(0, 0, 200), FRotator::ZeroRotator);
	APlayerController* Controller = World->SpawnActor<APlayerController>();
	ACharacter* Player = World->SpawnActor<ACharacter>(ACharacter::StaticClass(), FVector(1000, 0, 200), FRotator::ZeroRotator);
	if (TestNotNull(TEXT("Boss spawns"), Boss) && TestNotNull(TEXT("Controller spawns"), Controller) && TestNotNull(TEXT("Player spawns"), Player))
	{
		Controller->Possess(Player);
		UDevourHealthComponent* Health = NewObject<UDevourHealthComponent>(Player);
		Health->RegisterComponent();

		// the first slab is planned 450 short of the player, towards the boss. step into it during the warning
		TestTrue(TEXT("Walls start"), Boss->ForcePattern(EDevourBossPattern::RaiseWalls));
		Player->SetActorLocation(FVector(550, 5, 200));
		const float Full = Health->GetHealth();
		TickSeconds(1.3f);
		TestTrue(TEXT("Erupting wall does 60"), FMath::IsNearlyEqual(Full - Health->GetHealth(), 60.0f, 0.01f));
		TestTrue(TEXT("Thrown clear of the slab"), FMath::Abs(Player->GetActorLocation().X - 550.0) > 69.0);

		ADevourBossWall* Slab = nullptr;
		for (TActorIterator<ADevourBossWall> It(World); It; ++It)
		{
			if (FMath::IsNearlyEqual(It->GetActorLocation().X, 550.0, 1.0))
			{
				Slab = *It;
			}
		}
		if (TestNotNull(TEXT("The slab still goes up"), Slab))
		{
			// walls don't tick here, so stand it up by hand
			Slab->SetActorLocation(FVector(Slab->GetActorLocation().X, Slab->GetActorLocation().Y, 200.0f));
			Player->SetActorLocation(FVector(1000, 0, 200));
			Health->Heal(1000.0f);
			TickSeconds(2.0f);
			const float Before = Health->GetHealth();
			TickSeconds(0.5f);
			TestTrue(TEXT("Standing clear is safe"), FMath::IsNearlyEqual(Health->GetHealth(), Before, 0.01f));

			// right against its face
			Player->SetActorLocation(Slab->GetActorLocation() + FVector(35.0f + Player->GetSimpleCollisionRadius() + 2.0f, 0.0f, 0.0f));
			TickSeconds(0.5f);
			TestTrue(TEXT("Touching a wall does 60, once"), FMath::IsNearlyEqual(Before - Health->GetHealth(), 60.0f, 0.01f));
		}
	}

	World->EndPlay(EEndPlayReason::Quit);
	Instance->Shutdown();
	World->DestroyWorld(false);
	GEngine->DestroyWorldContext(World);
	return true;
}
#endif
