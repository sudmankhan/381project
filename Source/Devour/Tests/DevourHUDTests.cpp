#if WITH_DEV_AUTOMATION_TESTS
#include "Misc/AutomationTest.h"
#include "UI/DevourFormHUD.h"
#include "UI/DevourTutorialCard.h"
#include "UI/DevourPosePreview.h"
#include "Components/Image.h"
#include "Engine/Texture2D.h"
#include "AssetCompilingManager.h"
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
	// the details live on the skills screen
	UDevourTutorialCard* Skills = CreateWidget<UDevourTutorialCard>(Instance, UDevourTutorialCard::StaticClass());
	Skills->SetupSkills(Player);
	Skills->TakeWidget();
	auto State = [Skills](int32 Index)
	{
		Skills->Select(Index);
		return CastChecked<UTextBlock>(Skills->WidgetTree->FindWidget(TEXT("SkillState")))->GetText().ToString();
	};
	auto Icon = [HUD](const TCHAR* Kind, int32 Index) { return CastChecked<UImage>(HUD->WidgetTree->FindWidget(*FString::Printf(TEXT("Aberration%s%d"), Kind, Index))); };
	auto Greyed = [&Icon](int32 Index) { return Icon(TEXT("LockedArt"), Index)->GetVisibility() != ESlateVisibility::Collapsed && Icon(TEXT("Art"), Index)->GetVisibility() == ESlateVisibility::Collapsed; };
	TestTrue(TEXT("Unlearned powers have grey icons"), Greyed(0) && Greyed(1) && Greyed(2) && Greyed(3));
	TestTrue(TEXT("Full health is full bar"), FMath::IsNearlyEqual(Bar(TEXT("HealthBar"))->GetPercent(), 1.0f));
	UGameplayStatics::ApplyDamage(Player, Health->MaxHealth * 0.5f, nullptr, nullptr, nullptr);
	HUD->InitForDevour(Player);
	TestTrue(TEXT("Damage updates health fill"), FMath::IsNearlyEqual(Bar(TEXT("HealthBar"))->GetPercent(), 0.5f));
	Health->Heal(Health->MaxHealth);
	HUD->InitForDevour(Player);
	TestTrue(TEXT("Healing restores health fill"), FMath::IsNearlyEqual(Bar(TEXT("HealthBar"))->GetPercent(), 1.0f));
	Progression->RegisterKill();
	TestEqual(TEXT("A kill alone gives no rank"), Progression->GetRank(EDevourForm::Executioner), 0);
	TestTrue(TEXT("A devoured elite gives a rank"), Progression->RankUp(EDevourAberration::Cleave));
	Skills->Select(0);
	UHorizontalBox* Pips = CastChecked<UHorizontalBox>(Skills->WidgetTree->FindWidget(TEXT("SkillRank")));
	TestEqual(TEXT("Three rank pips"), Pips->GetChildrenCount(), 3);
	UBorder* First = CastChecked<UBorder>(CastChecked<USizeBox>(Pips->GetChildAt(0))->GetChildAt(0));
	UBorder* Last = CastChecked<UBorder>(CastChecked<USizeBox>(Pips->GetChildAt(2))->GetChildAt(0));
	TestTrue(TEXT("Earned rank pip differs from unearned pip"), First->GetBrushColor() != Last->GetBrushColor());
	for (int32 Index = 0; Index < 2; ++Index) Progression->RankUp(EDevourAberration::Cleave);
	Skills->Select(0);
	TestEqual(TEXT("Three devours max the rank"), Progression->GetRank(EDevourForm::Executioner), 3);
	TestFalse(TEXT("No rank past the maximum"), Progression->RankUp(EDevourAberration::Cleave));
	TestTrue(TEXT("Maximum rank fills every pip"), First->GetBrushColor() == Last->GetBrushColor());
	TestTrue(TEXT("Unequipped abilities do not claim ready"), State(0).Contains(TEXT("Devour")));
	Powers->Equip(EDevourAberration::Carapace);
	TestTrue(TEXT("Locked powers cannot be equipped"), Powers->GetEquipped() == EDevourAberration::None);
	TestFalse(TEXT("None is not an unlock reward"), Powers->UnlockAberration(EDevourAberration::None));
	TestTrue(TEXT("Elite reward learns a power"), Powers->UnlockAberration(EDevourAberration::Carapace));
	TestFalse(TEXT("Repeated unlock is idempotent"), Powers->UnlockAberration(EDevourAberration::Carapace));
	Powers->UnlockAberration(EDevourAberration::Feast);
	Powers->UnlockAberration(EDevourAberration::Quake);
	Powers->Equip(EDevourAberration::Carapace);
	HUD->InitForAberrations(Powers);
	TestTrue(TEXT("Equipped power is ready"), State(3).Contains(TEXT("READY")));
	TestTrue(TEXT("A learned, ready power has a colour icon"), !Greyed(3) && !Greyed(1));
	TestTrue(TEXT("Only the equipped power is marked"), HUD->WidgetTree->FindWidget(TEXT("AberrationMark3"))->GetVisibility() != ESlateVisibility::Hidden && HUD->WidgetTree->FindWidget(TEXT("AberrationMark1"))->GetVisibility() == ESlateVisibility::Hidden);
	// carapace is an instant wave now, so give it a short window here to exercise the HUD's active label
	Powers->Aberrations.FindChecked(EDevourAberration::Carapace).Duration = 1.0f;
	TestTrue(TEXT("Carapace activation succeeds"), Powers->TryActivate());
	HUD->InitForAberrations(Powers);
	TestEqual(TEXT("Active effect is shown"), State(3), FString(TEXT("ACTIVE")));
	TestTrue(TEXT("A cooling power greys out"), Greyed(3) && Bar(TEXT("AberrationShade3"))->GetPercent() > 0.9f);
	// Equipping another power must not label it as the effect still running.
	Powers->Equip(EDevourAberration::Feast);
	HUD->InitForAberrations(Powers);
	TestEqual(TEXT("Original effect remains active"), State(3), FString(TEXT("ACTIVE")));
	TestFalse(TEXT("Newly equipped effect is not falsely active"), State(1) == TEXT("ACTIVE"));
	TestFalse(TEXT("An ongoing effect blocks ready status on another power"), State(1).Contains(TEXT("[RMB] READY")));
	const float RemainingBeforeSwitch = Powers->GetCooldownRemaining(EDevourAberration::Carapace);
	Powers->Equip(EDevourAberration::Carapace);
	TestTrue(TEXT("Switching back preserves the power cooldown"), FMath::IsNearlyEqual(RemainingBeforeSwitch, Powers->GetCooldownRemaining(EDevourAberration::Carapace)));
	TestFalse(TEXT("Switching cannot bypass the cooldown"), Powers->TryActivate());
	for (int32 Index = 0; Index < 15; ++Index) { ++GFrameCounter; World->Tick(LEVELTICK_All, .1f); }
	HUD->InitForAberrations(Powers);
	TestTrue(TEXT("Ended effect shows recovery"), State(3).Contains(TEXT("Recovering")));
	const float Recovered = CastChecked<UProgressBar>(Skills->WidgetTree->FindWidget(TEXT("SkillCooldown")))->GetPercent();
	TestTrue(TEXT("Cooldown has a visual fill"), Recovered > 0 && Recovered < 1);
	TestTrue(TEXT("Icon stays grey while recovering"), Greyed(3));
	for (int32 Index = 0; Index < 80; ++Index) { ++GFrameCounter; World->Tick(LEVELTICK_All, .1f); }
	Powers->Equip(EDevourAberration::Carapace);
	HUD->InitForAberrations(Powers);
	TestTrue(TEXT("Expired cooldown becomes ready"), State(3).Contains(TEXT("READY")));
	TestTrue(TEXT("Ready power gets its colour back"), !Greyed(3) && Bar(TEXT("AberrationShade3"))->GetPercent() == 0.0f);
	// the hud has nothing to click, the skills screen is where you browse
	TArray<UWidget*> Widgets;
	HUD->WidgetTree->GetAllWidgets(Widgets);
	TestFalse(TEXT("HUD icons are read only"), Widgets.ContainsByPredicate([](const UWidget* Widget) { return Widget->IsA<UButton>(); }));
	TestTrue(TEXT("Learned power is labeled"), State(1) == TEXT("Learned"));
	TestEqual(TEXT("Selecting a power moves the screen to it"), Skills->GetSelected(), 1);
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
	TestEqual(TEXT("Skip gives no rank"), Progression->GetRank(EDevourForm::Beast), 0);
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
	TestEqual(TEXT("Quake displays its windup"), State(2), FString(TEXT("CHANNELING")));
	Powers->Equip(EDevourAberration::Feast);
	TestFalse(TEXT("Switching during Quake cannot overlap another activation"), Powers->TryActivate());
	for (int32 Index = 0; Index < 25; ++Index) { ++GFrameCounter; World->Tick(LEVELTICK_All, .1f); }
	Powers->Equip(EDevourAberration::Carapace);
	HUD->InitForAberrations(Powers);
	// Optional screenshots use the real widget tree, never a mock HUD.
	if (FParse::Param(FCommandLine::Get(), TEXT("HUDCapture")))
	{
		for (int32 Index = 0; Index < 3; ++Index) Progression->RankUp(EDevourAberration::Feast);
		Progression->RankUp(EDevourAberration::Quake);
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
		// the skills screen per power for layout, and the raw pose picture, since the widget renderer draws it far too dark
		ADevourPosePreview* Poser = ADevourPosePreview::Spawn(Player);
		for (int32 Index = 0; Index < 4; ++Index)
		{
			Skills->Select(Index);
			Skills->SetRenderOpacity(1.0f);
			const TSharedRef<SWidget> Screen = Skills->TakeWidget();
			// wrapped text only settles on the second pass
			Renderer.DrawWidget(Screen, FVector2D(1920, 1080));
			UTextureRenderTarget2D* Target = Renderer.DrawWidget(Screen, FVector2D(1920, 1080));
			FBufferArchive PNG;
			if (FImageUtils::ExportRenderTarget2DAsPNG(Target, PNG))
				FFileHelper::SaveArrayToFile(PNG, *(Folder / FString::Printf(TEXT("Skills_%d.png"), Index)));

			// a mesh only evaluates once a frame, in game every pick lands on its own
			++GFrameCounter;
			Poser->Pose(static_cast<EDevourForm>(Index + 1));
			Poser->Capture();
			// offscreen the materials may still be compiling, which shows as checkerboard
			FAssetCompilingManager::Get().FinishAllCompilation();
			if (UTexture2D* Picture = Poser->Capture())
			{
				FByteBulkData& Bulk = Picture->GetPlatformData()->Mips[0].BulkData;
				const FColor* Pixels = static_cast<const FColor*>(Bulk.LockReadOnly());
				TArray64<uint8> Out;
				FImageUtils::PNGCompressImageArray(ADevourPosePreview::Width, ADevourPosePreview::Height,
					TArrayView64<const FColor>(Pixels, ADevourPosePreview::Width * ADevourPosePreview::Height), Out);
				Bulk.Unlock();
				FFileHelper::SaveArrayToFile(Out, *(Folder / FString::Printf(TEXT("Pose_%d.png"), Index)));
			}
		}
		Poser->Destroy();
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
