#if WITH_DEV_AUTOMATION_TESTS
#include "Misc/AutomationTest.h"
#include "DevourCharacter.h"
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

// phase 0: no stun, no interrupt, elite autos undodgeable, aberrations elite only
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
		TestFalse(TEXT("Regular autos stay dodgeable"), Regular->BuildAutoAttack().bUndodgeable);
		TestTrue(TEXT("Elite autos are undodgeable"), Elite->BuildAutoAttack().bUndodgeable);
		TestTrue(TEXT("Elite autos commit their aim"), Elite->BuildAutoAttack().bCommitAim);
		TestTrue(TEXT("Elite aberration stays dodgeable"), !Elite->BuildSpecialAttack().bUndodgeable);
		TestTrue(TEXT("Elite aberration commits once charging"), Elite->BuildSpecialAttack().bCommitAim);
		TestTrue(TEXT("Elite autos come at a slower interval"), Elite->GetAutoInterval() > 0.0f && Regular->GetAutoInterval() == 0.0f);

		// the stat check: an elite's auto damage alone has to be survivable for a fair stretch of time
		const float AutoDps = Elite->BuildAutoAttack().Damage / FMath::Max(Elite->GetAutoInterval(), 0.1f);
		TestTrue(TEXT("Ten seconds of elite autos is survivable at 100 health"), AutoDps * 10.0f < 100.0f);

		// aberrations are the skill check and have to hurt more than an auto
		TestTrue(TEXT("Aberration hits harder than an auto"), Elite->BuildSpecialAttack().Damage > Elite->BuildAutoAttack().Damage);

		Regular->Destroy();
		Elite->Destroy();
	}

	CloseRulesWorld(Instance, World);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FDevourUndodgeableDamageTest, "Devour.Combat.UndodgeableIgnoresIFrames",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FDevourUndodgeableDamageTest::RunTest(const FString& Parameters)
{
	UDevourGameInstance* Instance = nullptr;
	UWorld* World = MakeRulesWorld(Instance);

	ADevourEnemy* Target = SpawnEnemy(World, EDevourEnemyTier::Regular, EDevourForm::Base, FVector(0, 0, 200));
	if (TestNotNull(TEXT("Target spawns"), Target))
	{
		UDevourHealthComponent* Health = Target->GetHealth();
		Health->SetInvulnerable(true);
		const float Before = Health->GetHealth();
		UGameplayStatics::ApplyDamage(Target, 10.0f, nullptr, nullptr, UDamageType::StaticClass());
		TestEqual(TEXT("Normal damage is dodged by i-frames"), Health->GetHealth(), Before);
		UGameplayStatics::ApplyDamage(Target, 10.0f, nullptr, nullptr, UDevourUndodgeableDamage::StaticClass());
		TestEqual(TEXT("Undodgeable damage lands through i-frames"), Health->GetHealth(), Before - 10.0f);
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
