#if WITH_DEV_AUTOMATION_TESTS
#include "Misc/AutomationTest.h"
#include "UI/DevourFormHUD.h"
#include "DevourCharacter.h"
#include "Combat/DevourProgressionComponent.h"
#include "Combat/DevourHealthComponent.h"
#include "Combat/DevourAberrationComponent.h"
#include "Combat/DevourEnemy.h"
#include "Core/DevourGameInstance.h"
#include "Blueprint/WidgetTree.h"
#include "Components/ProgressBar.h"
#include "Components/TextBlock.h"
#include "Components/HorizontalBox.h"
#include "Components/SizeBox.h"
#include "Components/Border.h"
#include "Components/Button.h"
#include "Engine/Engine.h"
#include "Engine/GameInstance.h"
#include "Engine/World.h"
#include "EngineUtils.h"
#include "GameFramework/WorldSettings.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "Kismet/GameplayStatics.h"
#include "Slate/WidgetRenderer.h"
#include "Serialization/BufferArchive.h"
#include "ImageUtils.h"
#include "Misc/FileHelper.h"
#include "HAL/FileManager.h"

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FDevourHUDTest, "Devour.HUD.HealthPowerAndAberrations",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FDevourHUDTest::RunTest(const FString& Parameters)
{
	UDevourGameInstance* Instance = NewObject<UDevourGameInstance>(GEngine);
	Instance->InitializeStandalone();
	UWorld* World = Instance->GetWorld();
	FURL URL;
	URL.AddOption(TEXT("game=/Script/Engine.GameModeBase"));
	World->SetGameMode(URL);
	World->InitializeActorsForPlay(URL);
	World->GetWorldSettings()->NotifyBeginPlay();
	UClass* PlayerClass = LoadClass<ADevourCharacter>(nullptr, TEXT("/Game/Devour/Blueprints/BP_DevourCharacter.BP_DevourCharacter_C"));
	ADevourCharacter* Player = PlayerClass ? World->SpawnActor<ADevourCharacter>(PlayerClass) : nullptr;
	if (!TestNotNull(TEXT("Player Blueprint can spawn"), Player))
	{
		World->EndPlay(EEndPlayReason::Quit);
		Instance->Shutdown();
		World->DestroyWorld(false);
		GEngine->DestroyWorldContext(World);
		return false;
	}
	UDevourHealthComponent* Health = Player->GetHealth();
	Player->GetCharacterMovement()->SetComponentTickEnabled(false);
	UDevourProgressionComponent* Progression = Player->FindComponentByClass<UDevourProgressionComponent>();
	UDevourAberrationComponent* Powers = Player->GetAberrations();
	UDevourFormHUD* HUD = CreateWidget<UDevourFormHUD>(Instance, UDevourFormHUD::StaticClass());
	HUD->TakeWidget();
	HUD->InitForForms(Player->GetForms());
	HUD->InitForDevour(Player);
	HUD->InitForProgression(Progression);
	HUD->InitForAberrations(Powers);
	auto Bar = [HUD](const TCHAR* Name) { return CastChecked<UProgressBar>(HUD->WidgetTree->FindWidget(Name)); };
	auto Label = [HUD](const TCHAR* Name) { return CastChecked<UTextBlock>(HUD->WidgetTree->FindWidget(Name)); };
	TestTrue(TEXT("Full health is full bar"), FMath::IsNearlyEqual(Bar(TEXT("HealthBar"))->GetPercent(), 1.0f));
	UGameplayStatics::ApplyDamage(Player, Health->MaxHealth * 0.5f, nullptr, nullptr, nullptr);
	HUD->InitForDevour(Player);
	TestTrue(TEXT("Damage updates health fill"), FMath::IsNearlyEqual(Bar(TEXT("HealthBar"))->GetPercent(), 0.5f));
	Health->Heal(Health->MaxHealth);
	HUD->InitForDevour(Player);
	TestTrue(TEXT("Healing restores health fill"), FMath::IsNearlyEqual(Bar(TEXT("HealthBar"))->GetPercent(), 1.0f));
	Progression->RankScores = { 2, 4, 6 };
	Progression->RegisterKill(EDevourForm::Executioner, false);
	HUD->InitForProgression(Progression);
	TestTrue(TEXT("Progress toward first rank"), FMath::IsNearlyEqual(Bar(TEXT("PowerProgress0"))->GetPercent(), .5f));
	Progression->RegisterKill(EDevourForm::Executioner, false);
	HUD->InitForProgression(Progression);
	TestTrue(TEXT("New rank resets next-rank fill"), FMath::IsNearlyZero(Bar(TEXT("PowerProgress0"))->GetPercent()));
	UHorizontalBox* Pips = CastChecked<UHorizontalBox>(HUD->WidgetTree->FindWidget(TEXT("PowerRank0")));
	TestEqual(TEXT("Three rank pips"), Pips->GetChildrenCount(), 3);
	UBorder* First = CastChecked<UBorder>(CastChecked<USizeBox>(Pips->GetChildAt(0))->GetChildAt(0));
	UBorder* Last = CastChecked<UBorder>(CastChecked<USizeBox>(Pips->GetChildAt(2))->GetChildAt(0));
	TestTrue(TEXT("Earned rank pip differs from unearned pip"), First->GetBrushColor() != Last->GetBrushColor());
	for (int32 Index = 0; Index < 4; ++Index) Progression->RegisterKill(EDevourForm::Executioner, false);
	HUD->InitForProgression(Progression);
	TestTrue(TEXT("Maximum rank stays full"), FMath::IsNearlyEqual(Bar(TEXT("PowerProgress0"))->GetPercent(), 1.0f));
	TestTrue(TEXT("Maximum rank fills every pip"), First->GetBrushColor() == Last->GetBrushColor());
	TestTrue(TEXT("Unequipped abilities do not claim ready"), Label(TEXT("AberrationState0"))->GetText().ToString().Contains(TEXT("Devour")));
	Powers->Equip(EDevourAberration::Carapace);
	TestTrue(TEXT("Locked powers cannot be equipped"), Powers->GetEquipped() == EDevourAberration::None);
	TestFalse(TEXT("None is not an unlock reward"), Powers->UnlockAberration(EDevourAberration::None));
	TestTrue(TEXT("Elite reward learns a power"), Powers->UnlockAberration(EDevourAberration::Carapace));
	TestFalse(TEXT("Repeated unlock is idempotent"), Powers->UnlockAberration(EDevourAberration::Carapace));
	Powers->UnlockAberration(EDevourAberration::Feast);
	Powers->UnlockAberration(EDevourAberration::Quake);
	Powers->Equip(EDevourAberration::Carapace);
	HUD->InitForAberrations(Powers);
	TestTrue(TEXT("Equipped power is ready"), Label(TEXT("AberrationState3"))->GetText().ToString().Contains(TEXT("READY")));
	// carapace is an instant wave now, so give it a short window here to exercise the HUD's active label
	Powers->Aberrations.FindChecked(EDevourAberration::Carapace).Duration = 1.0f;
	TestTrue(TEXT("Carapace activation succeeds"), Powers->TryActivate());
	HUD->InitForAberrations(Powers);
	TestEqual(TEXT("Active effect is shown"), Label(TEXT("AberrationState3"))->GetText().ToString(), FString(TEXT("ACTIVE")));
	// Equipping another power must not label it as the effect still running.
	Powers->Equip(EDevourAberration::Feast);
	HUD->InitForAberrations(Powers);
	TestEqual(TEXT("Original effect remains active"), Label(TEXT("AberrationState3"))->GetText().ToString(), FString(TEXT("ACTIVE")));
	TestFalse(TEXT("Newly equipped effect is not falsely active"), Label(TEXT("AberrationState1"))->GetText().ToString() == TEXT("ACTIVE"));
	TestFalse(TEXT("An ongoing effect blocks ready status on another power"), Label(TEXT("AberrationState1"))->GetText().ToString().Contains(TEXT("READY")));
	const float RemainingBeforeSwitch = Powers->GetCooldownRemaining(EDevourAberration::Carapace);
	Powers->Equip(EDevourAberration::Carapace);
	TestTrue(TEXT("Switching back preserves the power cooldown"), FMath::IsNearlyEqual(RemainingBeforeSwitch, Powers->GetCooldownRemaining(EDevourAberration::Carapace)));
	TestFalse(TEXT("Switching cannot bypass the cooldown"), Powers->TryActivate());
	for (int32 Index = 0; Index < 15; ++Index) { ++GFrameCounter; World->Tick(LEVELTICK_All, .1f); }
	HUD->InitForAberrations(Powers);
	TestTrue(TEXT("Ended effect shows recovery"), Label(TEXT("AberrationState3"))->GetText().ToString().Contains(TEXT("Recovering")));
	TestTrue(TEXT("Cooldown has a visual fill"), Bar(TEXT("CooldownProgress3"))->GetPercent() > 0 && Bar(TEXT("CooldownProgress3"))->GetPercent() < 1);
	for (int32 Index = 0; Index < 80; ++Index) { ++GFrameCounter; World->Tick(LEVELTICK_All, .1f); }
	Powers->Equip(EDevourAberration::Carapace);
	HUD->InitForAberrations(Powers);
	TestTrue(TEXT("Expired cooldown becomes ready"), Label(TEXT("AberrationState3"))->GetText().ToString().Contains(TEXT("READY")));
	UButton* CleaveButton = CastChecked<UButton>(HUD->WidgetTree->FindWidget(TEXT("SelectAberration0")));
	UButton* FeastButton = CastChecked<UButton>(HUD->WidgetTree->FindWidget(TEXT("SelectAberration1")));
	TestFalse(TEXT("Power cards are read only"), CleaveButton->GetIsEnabled() || FeastButton->GetIsEnabled());
	CleaveButton->OnClicked.Broadcast();
	FeastButton->OnClicked.Broadcast();
	TestTrue(TEXT("Clicking a card never changes the power"), Powers->GetEquipped() == EDevourAberration::Carapace);
	TestTrue(TEXT("Learned power is labeled"), Label(TEXT("AberrationState1"))->GetText().ToString() == TEXT("Learned"));
	// Actual elite devouring adds the reward without removing previous powers.
	ADevourEnemy* Elite = World->SpawnActor<ADevourEnemy>(FVector(3000, 0, 100), FRotator::ZeroRotator);
	Elite->ConfigureWaveEnemy(EDevourEnemyTier::Elite, EDevourForm::Executioner, EDevourAberration::Cleave);
	UGameplayStatics::ApplyDamage(Elite, 100000.0f, nullptr, Player, nullptr);
	TestTrue(TEXT("Elite corpse can be devoured"), Elite->Devour(Player));
	TestTrue(TEXT("Devouring learns and equips its reward"), Powers->IsAberrationUnlocked(EDevourAberration::Cleave) && Powers->GetEquipped() == EDevourAberration::Cleave);
	TestTrue(TEXT("Earlier power remains selectable"), Powers->IsAberrationUnlocked(EDevourAberration::Feast));
	// skipping a corpse buffs damage and leaves the locked power alone
	ADevourEnemy* Skipped = World->SpawnActor<ADevourEnemy>(Player->GetActorLocation() + FVector(100, 0, 0), FRotator::ZeroRotator);
	Skipped->ConfigureWaveEnemy(EDevourEnemyTier::Elite, EDevourForm::Beast, EDevourAberration::Feast);
	UGameplayStatics::ApplyDamage(Skipped, 100000.0f, nullptr, Player, nullptr);
	TestTrue(TEXT("Skip takes the corpse"), Player->SkipDevour());
	TestEqual(TEXT("Skip adds one stack"), Player->GetSkipStacks(), 1);
	TestTrue(TEXT("Skip adds 10 percent damage"), FMath::IsNearlyEqual(Player->GetMelee()->GetDamageMultiplier(), 1.1f));
	TestTrue(TEXT("Skip keeps the locked power"), Powers->GetEquipped() == EDevourAberration::Cleave);
	Powers->Equip(EDevourAberration::Feast);
	ADevourCharacter* RecreatedPlayer = World->SpawnActor<ADevourCharacter>(PlayerClass, FVector(10000, 10000, 1000), FRotator::ZeroRotator);
	TestTrue(TEXT("New player retains learned powers across level/pawn recreation"), RecreatedPlayer->GetAberrations()->IsAberrationUnlocked(EDevourAberration::Cleave) && RecreatedPlayer->GetAberrations()->IsAberrationUnlocked(EDevourAberration::Carapace));
	TestTrue(TEXT("New player restores selected power"), RecreatedPlayer->GetAberrations()->GetEquipped() == EDevourAberration::Feast);
	RecreatedPlayer->Destroy();
	HUD->InitForAberrations(Powers);
	Powers->Equip(EDevourAberration::Quake);
	TestTrue(TEXT("Quake activation succeeds"), Powers->TryActivate());
	HUD->InitForAberrations(Powers);
	TestEqual(TEXT("Quake displays its windup"), Label(TEXT("AberrationState2"))->GetText().ToString(), FString(TEXT("CHANNELING")));
	Powers->Equip(EDevourAberration::Feast);
	TestFalse(TEXT("Switching during Quake cannot overlap another activation"), Powers->TryActivate());
	for (int32 Index = 0; Index < 25; ++Index) { ++GFrameCounter; World->Tick(LEVELTICK_All, .1f); }
	Powers->Equip(EDevourAberration::Carapace);
	HUD->InitForAberrations(Powers);
	// Optional screenshots use the real widget tree, never a mock HUD.
	if (FParse::Param(FCommandLine::Get(), TEXT("HUDCapture")))
	{
		for (int32 Index = 0; Index < 3; ++Index) Progression->RegisterKill(EDevourForm::Beast, false);
		Progression->RegisterKill(EDevourForm::Mauler, false);
		HUD->InitForProgression(Progression);
		HUD->InitForDevour(Player);
		const FString Folder = FPaths::ProjectSavedDir() / TEXT("HUDPreview");
		IFileManager::Get().MakeDirectory(*Folder, true);
		FWidgetRenderer Renderer(false);
		for (const FVector2D Size : { FVector2D(1920, 1080), FVector2D(1280, 720) })
		{
			UTextureRenderTarget2D* Target = Renderer.DrawWidget(HUD->TakeWidget(), Size);
			FBufferArchive PNG;
			if (FImageUtils::ExportRenderTarget2DAsPNG(Target, PNG))
				FFileHelper::SaveArrayToFile(PNG, *(Folder / FString::Printf(TEXT("CombatHUD_%dx%d.png"), (int32)Size.X, (int32)Size.Y)));
		}
	}
	UGameplayStatics::ApplyDamage(Player, 100000.0f, nullptr, nullptr, nullptr);
	HUD->InitForDevour(Player);
	TestTrue(TEXT("Death empties health bar"), FMath::IsNearlyZero(Bar(TEXT("HealthBar"))->GetPercent()));
	World->EndPlay(EEndPlayReason::Quit);
	Instance->Shutdown();
	World->DestroyWorld(false);
	GEngine->DestroyWorldContext(World);
	return true;
}
#endif
