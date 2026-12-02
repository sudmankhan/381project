#if WITH_DEV_AUTOMATION_TESTS
#include "Misc/AutomationTest.h"
#include "DevourCharacter.h"
#include "UI/DevourFormHUD.h"
#include "Combat/DevourFormComponent.h"
#include "Combat/DevourMeleeComponent.h"
#include "Combat/DevourHealthComponent.h"
#include "Kismet/GameplayStatics.h"
#include "Core/DevourGameInstance.h"
#include "Blueprint/WidgetTree.h"
#include "Components/Image.h"
#include "Components/ProgressBar.h"
#include "Engine/Engine.h"
#include "Engine/World.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "GameFramework/WorldSettings.h"

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FDevourFormCooldownTest, "Devour.Forms.SwitchCooldown",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FDevourFormCooldownTest::RunTest(const FString& Parameters)
{
	UClass* PlayerClass = LoadClass<ADevourCharacter>(nullptr, TEXT("/Game/Devour/Blueprints/BP_DevourCharacter.BP_DevourCharacter_C"));
	if (!TestNotNull(TEXT("Player blueprint loads"), PlayerClass)) return false;
	UDevourGameInstance* Instance = NewObject<UDevourGameInstance>(GEngine);
	Instance->InitializeStandalone();
	UWorld* World = Instance->GetWorld();
	FURL URL;
	URL.AddOption(TEXT("game=/Script/Engine.GameModeBase"));
	World->SetGameMode(URL);
	World->InitializeActorsForPlay(URL);
	World->GetWorldSettings()->NotifyBeginPlay();
	auto Advance = [World](float Seconds)
	{
		for (float Passed = 0.0f; Passed < Seconds - KINDA_SMALL_NUMBER; Passed += 0.1f)
		{
			++GFrameCounter;
			World->Tick(LEVELTICK_All, 0.1f);
		}
	};
	ADevourCharacter* Player = World->SpawnActor<ADevourCharacter>(PlayerClass, FVector(0, 0, 200), FRotator::ZeroRotator);
	if (TestNotNull(TEXT("Player spawns"), Player))
	{
		Player->GetCharacterMovement()->DisableMovement();
		UDevourFormComponent* Forms = Player->GetForms();
		UDevourFormHUD* HUD = CreateWidget<UDevourFormHUD>(Instance, UDevourFormHUD::StaticClass());
		HUD->TakeWidget();
		HUD->InitForForms(Forms);
		auto Shade = [HUD](int32 Index) { return CastChecked<UProgressBar>(HUD->WidgetTree->FindWidget(*FString::Printf(TEXT("FormShade%d"), Index)))->GetPercent(); };
		auto Art = [HUD](const TCHAR* Name) { return CastChecked<UImage>(HUD->WidgetTree->FindWidget(Name)); };

		for (const TCHAR* Name : { TEXT("AberrationArt0"), TEXT("AberrationLockedArt3") })
		{
			TestNotNull(FString::Printf(TEXT("%s has lore art"), Name), Art(Name)->GetBrush().GetResourceObject());
		}
		TestEqual(TEXT("A fresh pawn can switch"), Forms->GetSwitchCooldownRemaining(), 0.0f);
		for (const TCHAR* Name : { TEXT("FormIcon1"), TEXT("FormIcon2"), TEXT("FormIcon3"), TEXT("FormIcon4") })
		{
			TestNotNull(FString::Printf(TEXT("%s has a form icon"), Name), Art(Name)->GetBrush().GetResourceObject());
		}
		TestNull(TEXT("Base has no card"), HUD->WidgetTree->FindWidget(TEXT("FormCard0")));
		auto Selected = [HUD](int32 Number) { return HUD->WidgetTree->FindWidget(*FString::Printf(TEXT("FormMark%d"), Number))->GetVisibility() == ESlateVisibility::HitTestInvisible; };
		TestTrue(TEXT("In base no form is selected"), !Selected(1) && !Selected(2) && !Selected(3) && !Selected(4));
		TestEqual(TEXT("No overlay while ready"), Shade(1), 0.0f);

		Forms->UnlockForm(EDevourForm::Executioner);
		Forms->UnlockForm(EDevourForm::Beast);
		TestTrue(TEXT("First switch is allowed"), Forms->SetForm(EDevourForm::Executioner));
		TestTrue(TEXT("Switch starts a 2.5 second cooldown"), FMath::IsNearlyEqual(Forms->GetSwitchCooldownRemaining(), 2.5f, 0.001f));
		TestFalse(TEXT("Second switch is blocked"), Forms->SetForm(EDevourForm::Beast));
		Player->DoSelectForm(EDevourForm::Beast);
		TestTrue(TEXT("A key press during the cooldown changes nothing"), Forms->GetForm() == EDevourForm::Executioner);
		TestFalse(TEXT("A long cooldown is not buffered"), Player->HasBufferedInput());
		HUD->InitForForms(Forms);
		TestTrue(TEXT("The taken form is selected"), Selected(1) && !Selected(2));
		TestTrue(TEXT("Other unlocked forms are shaded"), Shade(2) > 0.9f);
		TestEqual(TEXT("Current form is not shaded"), Shade(1), 0.0f);
		TestEqual(TEXT("Locked form is not shaded"), Shade(3), 0.0f);

		Advance(2.1f);
		TestFalse(TEXT("Still blocked just before 2.5 seconds"), Forms->SetForm(EDevourForm::Beast));
		HUD->InitForForms(Forms);
		TestTrue(TEXT("Overlay has drained most of the way"), Shade(2) > 0.0f && Shade(2) < 0.2f);
		Advance(0.6f);
		TestEqual(TEXT("Cooldown ends"), Forms->GetSwitchCooldownRemaining(), 0.0f);
		HUD->InitForForms(Forms);
		TestEqual(TEXT("Shade is gone"), Shade(2), 0.0f);
		TestTrue(TEXT("Switch works again"), Forms->SetForm(EDevourForm::Beast));
		TestTrue(TEXT("And starts over"), Forms->GetSwitchCooldownRemaining() > 2.4f);

		// switching drops a basic attack, but a refused press and an aberration's swing are left alone
		UDevourMeleeComponent* Melee = Player->GetMelee();
		FDevourMeleeAttack Slow;
		Slow.WindupTime = 30.0f;
		Slow.RecoveryTime = 1.0f;
		TestTrue(TEXT("Swing starts"), Melee->TryAttackWith(Slow));
		TestFalse(TEXT("A switch on cooldown is refused"), Forms->SetForm(EDevourForm::Executioner));
		TestTrue(TEXT("The refused switch keeps the swing"), Melee->IsAttacking());
		Advance(2.6f);
		TestTrue(TEXT("Switching mid attack works"), Forms->SetForm(EDevourForm::Executioner));
		TestFalse(TEXT("The switch cancelled the attack"), Melee->IsAttacking());
		Advance(2.6f);
		TestTrue(TEXT("Aberration swing starts"), Melee->TryAttackWith(Slow, true));
		TestFalse(TEXT("An aberration's swing is waited out"), Forms->SetForm(EDevourForm::Beast));
		TestTrue(TEXT("And keeps running"), Melee->IsAttacking());
		Melee->CancelAttack();
		TestTrue(TEXT("Free to switch afterwards"), Forms->SetForm(EDevourForm::Beast));

		Advance(2.6f);
		TestFalse(TEXT("There is no switching back to base"), Forms->SetForm(EDevourForm::Base));
		Player->DoSelectForm(EDevourForm::Base);
		TestTrue(TEXT("The form is kept"), Forms->GetForm() == EDevourForm::Beast);
	}
	World->EndPlay(EEndPlayReason::Quit);
	Instance->Shutdown();
	World->DestroyWorld(false);
	GEngine->DestroyWorldContext(World);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FDevourFormPassiveTest, "Devour.Forms.Passives",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FDevourFormPassiveTest::RunTest(const FString& Parameters)
{
	UClass* PlayerClass = LoadClass<ADevourCharacter>(nullptr, TEXT("/Game/Devour/Blueprints/BP_DevourCharacter.BP_DevourCharacter_C"));
	if (!TestNotNull(TEXT("Player blueprint loads"), PlayerClass)) return false;
	UDevourGameInstance* Instance = NewObject<UDevourGameInstance>(GEngine);
	Instance->InitializeStandalone();
	UWorld* World = Instance->GetWorld();
	FURL URL;
	URL.AddOption(TEXT("game=/Script/Engine.GameModeBase"));
	World->SetGameMode(URL);
	World->InitializeActorsForPlay(URL);
	World->GetWorldSettings()->NotifyBeginPlay();
	auto Advance = [World](float Seconds)
	{
		for (float Passed = 0.0f; Passed < Seconds - KINDA_SMALL_NUMBER; Passed += 0.1f)
		{
			++GFrameCounter;
			World->Tick(LEVELTICK_All, 0.1f);
		}
	};
	ADevourCharacter* Player = World->SpawnActor<ADevourCharacter>(PlayerClass, FVector(0, 0, 200), FRotator::ZeroRotator);
	if (TestNotNull(TEXT("Player spawns"), Player))
	{
		UCharacterMovementComponent* Move = Player->GetCharacterMovement();
		UDevourFormComponent* Forms = Player->GetForms();
		UDevourMeleeComponent* Melee = Player->GetMelee();
		UDevourHealthComponent* Health = Player->GetHealth();
		// there is no floor, so walking is only switched on for the checks that need it
		auto Speed = [Move]() { Move->SetMovementMode(MOVE_Walking); const float Result = Move->GetMaxSpeed(); Move->DisableMovement(); return Result; };
		auto Roll = [Move, Player]() { Move->SetMovementMode(MOVE_Walking); Player->StartRoll(); };
		for (const EDevourForm Form : { EDevourForm::Executioner, EDevourForm::Beast, EDevourForm::Mauler, EDevourForm::Bulwark })
		{
			Forms->UnlockForm(Form);
		}
		Move->DisableMovement();
		const float BaseSpeed = Speed();
		const float BaseMultiplier = Melee->GetDamageMultiplier();
		TestTrue(TEXT("There is a speed to scale"), BaseSpeed > 0.0f);

		TestTrue(TEXT("Executioner"), Forms->SetForm(EDevourForm::Executioner));
		TestTrue(TEXT("Executioner hits 10 percent harder"), FMath::IsNearlyEqual(Melee->GetDamageMultiplier(), BaseMultiplier * 1.1f));
		Melee->SetDamageMultiplier(1.2f);
		TestTrue(TEXT("It stacks with the skip buff"), FMath::IsNearlyEqual(Melee->GetDamageMultiplier(), 1.32f));
		Melee->SetDamageMultiplier(1.0f);
		TestTrue(TEXT("Executioner moves at normal speed"), FMath::IsNearlyEqual(Speed(), BaseSpeed));

		Advance(2.6f);
		TestTrue(TEXT("Beast"), Forms->SetForm(EDevourForm::Beast));
		TestTrue(TEXT("Beast moves 10 percent faster"), FMath::IsNearlyEqual(Speed(), BaseSpeed * 1.1f, 0.1f));
		TestTrue(TEXT("The damage bonus left with executioner"), FMath::IsNearlyEqual(Melee->GetDamageMultiplier(), 1.0f));

		Advance(2.6f);
		Roll();
		Advance(1.0f);
		TestTrue(TEXT("A roll leaves a cooldown"), !Player->IsRolling() && Player->GetRollCooldownRemaining() > 0.0f);
		Advance(1.6f);
		TestTrue(TEXT("Bulwark"), Forms->SetForm(EDevourForm::Bulwark));
		TestEqual(TEXT("Switching to bulwark refreshes the roll"), Player->GetRollCooldownRemaining(), 0.0f);
		TestTrue(TEXT("The speed bonus left with beast"), FMath::IsNearlyEqual(Speed(), BaseSpeed));

		Advance(2.6f);
		TestTrue(TEXT("Back to executioner"), Forms->SetForm(EDevourForm::Executioner));
		Advance(2.6f);
		Roll();
		TestTrue(TEXT("Rolling"), Player->IsRolling());
		TestTrue(TEXT("Bulwark mid roll"), Forms->SetForm(EDevourForm::Bulwark));
		Advance(1.0f);
		TestTrue(TEXT("A roll refreshed mid way ends ready"), !Player->IsRolling() && Player->GetRollCooldownRemaining() <= 0.0f);
		Roll();
		Advance(1.0f);
		TestTrue(TEXT("The refresh is only good once"), Player->GetRollCooldownRemaining() > 0.0f);

		Advance(1.6f);
		TestTrue(TEXT("Mauler"), Forms->SetForm(EDevourForm::Mauler));
		Move->DisableMovement();
		const float Before = Health->GetHealth();
		UGameplayStatics::ApplyDamage(Player, 20.0f, nullptr, nullptr, nullptr);
		TestTrue(TEXT("Mauler takes 10 percent less"), FMath::IsNearlyEqual(Before - Health->GetHealth(), 18.0f, 0.01f));
	}
	World->EndPlay(EEndPlayReason::Quit);
	Instance->Shutdown();
	World->DestroyWorld(false);
	GEngine->DestroyWorldContext(World);
	return true;
}
#endif
