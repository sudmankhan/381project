#if WITH_DEV_AUTOMATION_TESTS
#include "Misc/AutomationTest.h"
#include "DevourCharacter.h"
#include "Combat/DevourBoss.h"
#include "Combat/DevourEnemy.h"
#include "Combat/DevourEnemyProfile.h"
#include "Combat/DevourFormComponent.h"
#include "Combat/DevourHealthComponent.h"
#include "Combat/DevourMeleeComponent.h"
#include "Core/DevourGameInstance.h"
#include "Engine/Engine.h"
#include "Engine/World.h"
#include "GameFramework/WorldSettings.h"
#include "Kismet/GameplayStatics.h"

namespace
{
	UWorld* MakeRulesWorld(UDevourGameInstance*& OutInstance)
	{
		OutInstance = NewObject<UDevourGameInstance>(GEngine);
		OutInstance->InitializeStandalone();
		UWorld* World = OutInstance->GetWorld();
		FURL URL;
		URL.AddOption(TEXT("game=/Script/Engine.GameModeBase"));
		World->SetGameMode(URL);
		World->InitializeActorsForPlay(URL);
		World->GetWorldSettings()->NotifyBeginPlay();
		return World;
	}

	void CloseRulesWorld(UDevourGameInstance* Instance, UWorld* World)
	{
		World->EndPlay(EEndPlayReason::Quit);
		Instance->Shutdown();
		World->DestroyWorld(false);
		GEngine->DestroyWorldContext(World);
	}

	ADevourEnemy* SpawnEnemy(UWorld* World, EDevourEnemyTier Tier, EDevourForm Class, const FVector& Where)
	{
		ADevourEnemy* Enemy = World->SpawnActorDeferred<ADevourEnemy>(ADevourEnemy::StaticClass(), FTransform(Where), nullptr, nullptr, ESpawnActorCollisionHandlingMethod::AlwaysSpawn);
		if (Enemy)
		{
			Enemy->ConfigureWaveEnemy(Tier, Class, EDevourAberration::None);
			Enemy->FinishSpawning(FTransform(Where));
		}
		return Enemy;
	}
}

// phase 0: no stun, no interrupt, every attack dodgeable, aberrations elite only
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FDevourNoInterruptTest, "Devour.Combat.NoInterruptOnHit",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FDevourNoInterruptTest::RunTest(const FString& Parameters)
{
	UDevourGameInstance* Instance = nullptr;
	UWorld* World = MakeRulesWorld(Instance);

	ADevourEnemy* Enemy = SpawnEnemy(World, EDevourEnemyTier::Regular, EDevourForm::Mauler, FVector(0, 0, 200));
	if (TestNotNull(TEXT("Enemy spawns"), Enemy))
	{
		// long windup so the swing is still pending when the hit arrives
		Enemy->GetMelee()->Attack.WindupTime = 5.0f;
		TestTrue(TEXT("Swing starts"), Enemy->GetMelee()->TryAttack());
		const bool bWasAttacking = Enemy->GetMelee()->IsAttacking();

		// a heavy hit, well over the old heavy threshold
		UGameplayStatics::ApplyDamage(Enemy, Enemy->GetHealth()->MaxHealth * 0.5f, nullptr, nullptr, nullptr);
		TestTrue(TEXT("Swing was running"), bWasAttacking);
		TestTrue(TEXT("A heavy hit does not cancel the swing"), Enemy->GetMelee()->IsAttacking());
	}

	CloseRulesWorld(Instance, World);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FDevourTierRulesTest, "Devour.Combat.TierAttackRules",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FDevourTierRulesTest::RunTest(const FString& Parameters)
{
	UDevourGameInstance* Instance = nullptr;
	UWorld* World = MakeRulesWorld(Instance);

	for (const EDevourForm Class : { EDevourForm::Executioner, EDevourForm::Beast, EDevourForm::Mauler, EDevourForm::Bulwark })
	{
		ADevourEnemy* Regular = SpawnEnemy(World, EDevourEnemyTier::Regular, Class, FVector(0, 0, 200));
		ADevourEnemy* Elite = SpawnEnemy(World, EDevourEnemyTier::Elite, Class, FVector(2000, 0, 200));
		if (!TestNotNull(TEXT("Enemies spawn"), Regular) || !TestNotNull(TEXT("Elite spawns"), Elite))
		{
			continue;
		}

		TestFalse(TEXT("Regular enemies never use an aberration"), Regular->HasSpecial());
		TestTrue(TEXT("Elites have their aberration"), Elite->HasSpecial());
		TestTrue(TEXT("Regular autos commit their aim"), Regular->BuildAutoAttack().bCommitAim);
		TestTrue(TEXT("Elite autos commit their aim"), Elite->BuildAutoAttack().bCommitAim);
		TestTrue(TEXT("Elite aberration commits once charging"), Elite->BuildSpecialAttack().bCommitAim);
		for (const float Windup : { Regular->BuildAutoAttack().WindupTime, Elite->BuildAutoAttack().WindupTime, Elite->BuildSpecialAttack().WindupTime })
		{
			TestTrue(TEXT("No swing winds up faster than the telegraph floor"), Windup >= Elite->GetMinTelegraphTime() - KINDA_SMALL_NUMBER);
		}
		TestTrue(TEXT("Elite autos come at a slower interval"), Elite->GetAutoInterval() > 0.0f && Regular->GetAutoInterval() == 0.0f);

		// an elite's auto damage alone has to be survivable for a fair stretch of time even with no dodging
		const float AutoDps = Elite->BuildAutoAttack().Damage / FMath::Max(Elite->GetAutoInterval(), 0.1f);
		TestTrue(TEXT("Ten seconds of elite autos is survivable at 100 health"), AutoDps * 10.0f < 100.0f);

		// aberrations have to hurt more than an auto
		TestTrue(TEXT("Aberration hits harder than an auto"), Elite->BuildSpecialAttack().Damage > Elite->BuildAutoAttack().Damage);

		Regular->Destroy();
		Elite->Destroy();
	}

	CloseRulesWorld(Instance, World);
	return true;
}

// every enemy swing of every class and tier: it hits someone who stands in it, and misses a roll or a step out
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FDevourDodgeableTest, "Devour.Combat.EveryAttackDodgeable",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FDevourDodgeableTest::RunTest(const FString& Parameters)
{
	UDevourGameInstance* Instance = nullptr;
	UWorld* World = MakeRulesWorld(Instance);

	FActorSpawnParameters Params;
	Params.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
	// the c++ character is abstract, the real pawn is the blueprint
	UClass* PlayerClass = LoadClass<ADevourCharacter>(nullptr, TEXT("/Game/Devour/Blueprints/BP_DevourCharacter.BP_DevourCharacter_C"));
	ADevourCharacter* Player = PlayerClass ? World->SpawnActor<ADevourCharacter>(PlayerClass, FVector(0, 3000, 200), FRotator::ZeroRotator, Params) : nullptr;
	UDevourHealthComponent* Health = Player ? Player->FindComponentByClass<UDevourHealthComponent>() : nullptr;

	auto Check = [&](ADevourEnemy* Enemy, const FDevourMeleeAttack& Swing, const FString& Name)
	{
		UDevourMeleeComponent* Melee = Enemy->GetMelee();
		const FVector Inside = Enemy->GetActorLocation() + FVector(FMath::Max(Swing.Range, 100.0f), 0, 0);
		const FVector Outside = Inside + FVector(0, Swing.Radius + 200.0f, 0);

		// every case is a fresh swing begun with the player inside the marker
		auto Run = [&](bool bRoll, bool bStepOut)
		{
			Melee->CancelAttack();
			Health->Heal(Health->MaxHealth);
			Player->SetActorLocation(Inside);
			const float Before = Health->GetHealth();
			TestTrue(Name + TEXT(" starts"), Melee->TryAttackWith(Swing));
			Health->SetInvulnerable(bRoll);
			if (bStepOut)
			{
				Player->SetActorLocation(Outside);
			}
			Melee->ResolveHit();
			Health->SetInvulnerable(false);
			return Before - Health->GetHealth();
		};

		TestTrue(Name + TEXT(" hits a player who stays"), Run(false, false) > 0.0f);
		TestEqual(Name + TEXT(" is dodged by a roll"), Run(true, false), 0.0f);
		TestEqual(Name + TEXT(" is dodged by stepping out"), Run(false, true), 0.0f);
		Melee->CancelAttack();
	};

	if (TestNotNull(TEXT("Player spawns"), Player) && TestNotNull(TEXT("Player has health"), Health))
	{
		for (const EDevourForm Class : { EDevourForm::Executioner, EDevourForm::Beast, EDevourForm::Mauler, EDevourForm::Bulwark })
		{
			for (const EDevourEnemyTier Tier : { EDevourEnemyTier::Regular, EDevourEnemyTier::Elite })
			{
				ADevourEnemy* Enemy = SpawnEnemy(World, Tier, Class, FVector(0, 0, 200));
				if (!TestNotNull(TEXT("Enemy spawns"), Enemy))
				{
					continue;
				}
				const FString Name = FString::Printf(TEXT("Class %d tier %d"), static_cast<int32>(Class), static_cast<int32>(Tier));
				Check(Enemy, Enemy->BuildAutoAttack(), Name + TEXT(" auto"));
				if (Enemy->HasSpecial())
				{
					Check(Enemy, Enemy->BuildSpecialAttack(), Name + TEXT(" aberration"));
				}
				Enemy->Destroy();
			}
		}
		ADevourBoss* Boss = World->SpawnActor<ADevourBoss>(ADevourBoss::StaticClass(), FVector(0, 0, 200), FRotator::ZeroRotator, Params);
		if (TestNotNull(TEXT("Boss spawns"), Boss))
		{
			Check(Boss, Boss->BuildAutoAttack(), TEXT("Boss auto"));
		}
	}

	CloseRulesWorld(Instance, World);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FDevourBulwarkGuardTest, "Devour.Combat.BulwarkGuardArc",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FDevourBulwarkGuardTest::RunTest(const FString& Parameters)
{
	UDevourGameInstance* Instance = nullptr;
	UWorld* World = MakeRulesWorld(Instance);

	ADevourEnemy* Bulwark = SpawnEnemy(World, EDevourEnemyTier::Regular, EDevourForm::Bulwark, FVector(0, 0, 200));
	// attackers placed in front (+X, the spawn facing) and behind
	ADevourEnemy* Front = SpawnEnemy(World, EDevourEnemyTier::Regular, EDevourForm::Base, FVector(300, 0, 200));
	ADevourEnemy* Back = SpawnEnemy(World, EDevourEnemyTier::Regular, EDevourForm::Base, FVector(-300, 0, 200));
	if (TestNotNull(TEXT("Bulwark spawns"), Bulwark) && Front && Back)
	{
		UDevourHealthComponent* Health = Bulwark->GetHealth();
		const float Before = Health->GetHealth();
		TestTrue(TEXT("The guard starts ready"), Bulwark->IsGuardUp());

		// a hit from behind goes through and does not spend the block
		UGameplayStatics::ApplyDamage(Bulwark, 20.0f, nullptr, Back, nullptr);
		TestEqual(TEXT("Rear damage goes through"), Health->GetHealth(), Before - 20.0f);
		TestTrue(TEXT("A rear hit does not spend the block"), Bulwark->IsGuardUp());

		// the first frontal hit is negated completely
		UGameplayStatics::ApplyDamage(Bulwark, 20.0f, nullptr, Front, nullptr);
		TestEqual(TEXT("The first frontal hit is blocked"), Health->GetHealth(), Before - 20.0f);
		TestFalse(TEXT("The guard is down after blocking"), Bulwark->IsGuardUp());
		TestEqual(TEXT("The cooldown is five seconds"), Bulwark->GetBlockCooldownRemaining(), 5.0f, 0.01f);

		// exactly one attack is blocked, the next frontal hits land until the cooldown ends
		UGameplayStatics::ApplyDamage(Bulwark, 20.0f, nullptr, Front, nullptr);
		TestEqual(TEXT("The second frontal hit lands"), Health->GetHealth(), Before - 40.0f);
		UGameplayStatics::ApplyDamage(Bulwark, 20.0f, nullptr, Front, nullptr);
		TestEqual(TEXT("It stays open during the cooldown"), Health->GetHealth(), Before - 60.0f);

		// once the cooldown is over it blocks one more
		Bulwark->RestoreGuard();
		TestTrue(TEXT("The guard comes back"), Bulwark->IsGuardUp());
		UGameplayStatics::ApplyDamage(Bulwark, 20.0f, nullptr, Front, nullptr);
		TestEqual(TEXT("It blocks one more attack"), Health->GetHealth(), Before - 60.0f);
	}

	CloseRulesWorld(Instance, World);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FDevourKnockbackSourceTest, "Devour.Combat.OnlyBulwarkKnocksBack",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FDevourKnockbackSourceTest::RunTest(const FString& Parameters)
{
	// enemy classes
	for (const EDevourForm Class : { EDevourForm::Base, EDevourForm::Executioner, EDevourForm::Beast, EDevourForm::Mauler })
	{
		TestEqual(TEXT("Non bulwark enemy classes never knock back"), FDevourEnemyClassProfile::ForClass(Class).Knockback, 0.0f);
	}
	TestTrue(TEXT("Enemy bulwark knocks back"), FDevourEnemyClassProfile::ForClass(EDevourForm::Bulwark).Knockback > 0.0f);

	// player forms
	const UDevourFormComponent* Defaults = GetDefault<UDevourFormComponent>();
	for (const TPair<EDevourForm, FDevourFormData>& Pair : Defaults->Forms)
	{
		const bool bBulwark = Pair.Key == EDevourForm::Bulwark;
		TestEqual(*FString::Printf(TEXT("Form %d knockback follows the bulwark rule"), static_cast<int32>(Pair.Key)),
			Pair.Value.Attack.KnockbackImpulse > 0.0f, bBulwark);
	}
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FDevourFormShapeTest, "Devour.Combat.FormShapesOrdered",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FDevourFormShapeTest::RunTest(const FString& Parameters)
{
	const UDevourFormComponent* Defaults = GetDefault<UDevourFormComponent>();
	auto Area = [&Defaults](EDevourForm Form)
	{
		const FDevourMeleeAttack& A = Defaults->Forms.FindChecked(Form).Attack;
		return A.Shape == EDevourHitShape::Box ? A.BoxLength * A.BoxWidth : PI * A.Radius * A.Radius;
	};

	TestTrue(TEXT("Beast is the smallest"), Area(EDevourForm::Beast) < Area(EDevourForm::Bulwark));
	TestTrue(TEXT("Bulwark is smaller than executioner"), Area(EDevourForm::Bulwark) < Area(EDevourForm::Executioner));
	TestTrue(TEXT("Executioner is smaller than mauler"), Area(EDevourForm::Executioner) < Area(EDevourForm::Mauler));
	TestEqual(TEXT("Beast hits at most two"), Defaults->Forms.FindChecked(EDevourForm::Beast).Attack.MaxTargets, 2);
	TestTrue(TEXT("Bulwark is a thin line"), Defaults->Forms.FindChecked(EDevourForm::Bulwark).Attack.Shape == EDevourHitShape::Box);
	TestTrue(TEXT("Mauler is a long strip"), Defaults->Forms.FindChecked(EDevourForm::Mauler).Attack.BoxLength
		> Defaults->Forms.FindChecked(EDevourForm::Bulwark).Attack.BoxLength);
	return true;
}
#endif
