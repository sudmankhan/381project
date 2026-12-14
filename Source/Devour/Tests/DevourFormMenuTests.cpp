#if WITH_DEV_AUTOMATION_TESTS
#include "Misc/AutomationTest.h"
#include "UI/DevourFormMenu.h"
#include "UI/DevourPosePreview.h"
#include "UI/DevourSkillPreview.h"
#include "UI/DevourSkillInfo.h"
#include "DevourCharacter.h"
#include "Blueprint/WidgetTree.h"
#include "Components/Button.h"
#include "Components/TextBlock.h"
#include "Engine/Engine.h"
#include "Engine/GameInstance.h"
#include "Engine/TextureRenderTarget2D.h"
#include "Engine/World.h"
#include "GameFramework/WorldSettings.h"
#include "AssetCompilingManager.h"
#include "Slate/WidgetRenderer.h"
#include "Serialization/BufferArchive.h"
#include "ImageUtils.h"
#include "Misc/FileHelper.h"
#include "HAL/FileManager.h"
#include "Misc/Paths.h"
#include "Widgets/SNullWidget.h"
#include "TextureResource.h"
#include "Components/Image.h"
#include "ShaderCompiler.h"
#include "Misc/DataValidation.h"
#include "Core/DevourGameInstance.h"
#include "Engine/LocalPlayer.h"
#include "GameFramework/PlayerController.h"
#include "Kismet/GameplayStatics.h"
#include "Components/CanvasPanelSlot.h"
#include "Components/SkeletalMeshComponent.h"
#include "Animation/AnimSingleNodeInstance.h"
#include "Animation/AnimSequence.h"
#if WITH_EDITOR
#include "WidgetBlueprint.h"
#endif

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FDevourFormMenuTest, "Devour.UI.FormMenu",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FDevourFormMenuTest::RunTest(const FString& Parameters)
{
	UGameInstance* Instance = NewObject<UGameInstance>(GEngine);
	Instance->InitializeStandalone();
	UWorld* World = Instance->GetWorld();
	FURL URL;
	URL.AddOption(TEXT("game=/Script/Engine.GameModeBase"));
	World->SetGameMode(URL);
	World->InitializeActorsForPlay(URL);
	World->GetWorldSettings()->NotifyBeginPlay();
	UClass* Class = LoadClass<UDevourFormMenu>(nullptr, TEXT("/Game/Devour/UI/Menu/WBP_FormMenu.WBP_FormMenu_C"));
	if (!TestNotNull(TEXT("Existing menu Blueprint uses completed native page"), Class)) return false;
	UDevourFormMenu* Menu = CreateWidget<UDevourFormMenu>(Instance, Class);
	// Reproduce a Designer layout without the optional preview-mode caption.
	// The actual live previews below must still start for all four powers.
	if (UWidget* Caption = Menu->WidgetTree->FindWidget(TEXT("SkillPreviewMode"))) Caption->RemoveFromParent();
	TestNull(TEXT("Preview caption can be removed from the instance layout"), Menu->WidgetTree->FindWidget(TEXT("SkillPreviewMode")));
	TSharedRef<SWidget> Slate = Menu->TakeWidget();
	ADevourPosePreview* Pose = Menu->GetPreview();
	TestNotNull(TEXT("Preview spawns even in a menu-only map with no player"), Pose);
	UDevourFormTurntable* Turntable = Cast<UDevourFormTurntable>(Menu->WidgetTree->FindWidget(TEXT("ArsenalTurntable")));
	TestNotNull(TEXT("Turntable is in the completed page"), Turntable);
	FAssetCompilingManager::Get().FinishAllCompilation();
	if (GShaderCompilingManager) GShaderCompilingManager->FinishAllCompilation();
	if (Turntable)
	{
		UImage* Image = CastChecked<UImage>(Turntable->WidgetTree->FindWidget(TEXT("TurntableImage")));
		TestNotNull(TEXT("Turntable has a rendered character image"), Image->GetBrush().GetResourceObject());
	}
	if (Pose && Turntable)
	{
		const float Before = Pose->GetPreviewYaw();
		TSharedRef<SWidget> Turn = Turntable->TakeWidget();
		const FGeometry Geometry = FGeometry::MakeRoot(FVector2D(720, 600), FSlateLayoutTransform());
		const TSet<FKey> Pressed { EKeys::LeftMouseButton };
		FPointerEvent Down(0, FVector2D(100, 100), FVector2D(100, 100), Pressed, EKeys::LeftMouseButton, 0, FModifierKeysState());
		FPointerEvent Move(0, FVector2D(220, 100), FVector2D(100, 100), Pressed, EKeys::Invalid, 0, FModifierKeysState());
		FPointerEvent Up(0, FVector2D(220, 100), FVector2D(220, 100), {}, EKeys::LeftMouseButton, 0, FModifierKeysState());
		TestTrue(TEXT("Left press is handled and begins a drag"), Turn->OnMouseButtonDown(Geometry, Down).IsEventHandled() && Turntable->IsDragging());
		Turn->OnMouseMove(Geometry, Move);
		TestFalse(TEXT("A real mouse-move event rotates the character"), FMath::IsNearlyEqual(Before, Pose->GetPreviewYaw()));
		TestTrue(TEXT("Release ends the drag"), Turn->OnMouseButtonUp(Geometry, Up).IsEventHandled() && !Turntable->IsDragging());
		const float ReleasedYaw = Pose->GetPreviewYaw();
		Turn->OnMouseMove(Geometry, Move);
		TestTrue(TEXT("Moving without dragging cannot rotate"), FMath::IsNearlyEqual(ReleasedYaw, Pose->GetPreviewYaw()));
		Turn->OnMouseButtonDown(Geometry, Down);
		Turn->OnMouseCaptureLost(FCaptureLostEvent());
		TestFalse(TEXT("Losing capture cannot leave a stuck drag"), Turntable->IsDragging());
	}
	const FString Folder = FPaths::ProjectSavedDir() / TEXT("Automation/FormMenu");
	IFileManager::Get().MakeDirectory(*Folder, true);
	FWidgetRenderer Renderer(false);
	auto RawImage = [&](const FString& Name, UTextureRenderTarget2D* Target)
	{
		TArray<FColor> Pixels;
		if (!Target || !Target->GameThread_GetRenderTargetResource()->ReadPixels(Pixels)) return;
		int32 Visible = 0;
		for (FColor& Pixel : Pixels) { Pixel.A = 255; if (FMath::Max3(Pixel.R, Pixel.G, Pixel.B) > 25) ++Visible; }
		TestTrue(*FString::Printf(TEXT("%s contains rendered geometry"), *Name), Visible > 100);
		TArray64<uint8> Bytes;
		FImageUtils::PNGCompressImageArray(Target->SizeX, Target->SizeY, TArrayView64<const FColor>(Pixels.GetData(), Pixels.Num()), Bytes);
		FFileHelper::SaveArrayToFile(Bytes, *(Folder / (Name + TEXT(".png"))));
	};
	auto Photograph = [&](const FString& Name, FVector2D Size)
	{
		Renderer.DrawWidget(Slate, Size);
		UTextureRenderTarget2D* Target = Renderer.DrawWidget(Slate, Size);
		if (Size.X == 1920)
		{
			TArray<FColor> Pixels;
			Target->GameThread_GetRenderTargetResource()->ReadPixels(Pixels);
			int32 Detail = 0;
			for (int32 Y = 330; Y < 780; ++Y) for (int32 X = 640; X < 1160; ++X)
			{
				const FColor& Color = Pixels[Y * 1920 + X];
				if (FMath::Max3(Color.R, Color.G, Color.B) > 30) ++Detail;
			}
			TestTrue(TEXT("Character is visible inside the actual UI preview panel"), Detail > 500);
		}
		FBufferArchive Bytes;
		if (FImageUtils::ExportRenderTarget2DAsPNG(Target, Bytes)) FFileHelper::SaveArrayToFile(Bytes, *(Folder / (Name + TEXT(".png"))));
	};
	const int32 ContextsBefore = GEngine->GetWorldContexts().Num();
	for (int32 Index = 0; Index < 4; ++Index)
	{
		CastChecked<UButton>(Menu->WidgetTree->FindWidget(*FString::Printf(TEXT("ArsenalForm%d"), Index)))->OnClicked.Broadcast();
		TestEqual(TEXT("Form choice updates the preview"), Menu->GetSelectedForm(), Index);
		TestEqual(TEXT("Form title matches the choice"), CastChecked<UTextBlock>(Menu->WidgetTree->FindWidget(TEXT("ArsenalFormTitle")))->GetText().ToString(), FString(Index == 0 ? TEXT("Executioner") : Index == 1 ? TEXT("Beast") : Index == 2 ? TEXT("Mauler") : TEXT("Bulwark")));
		CastChecked<UButton>(Menu->WidgetTree->FindWidget(*FString::Printf(TEXT("ArsenalSkill%d"), Index)))->OnClicked.Broadcast();
		TestEqual(TEXT("Skill click pins its popup"), Menu->GetPreviewedSkill(), Index);
		UDevourSkillPreview* Demo = Menu->GetSkillDemo();
		if (TestNotNull(TEXT("A live preview is supplied when no MP4 is installed"), Demo) && TestNotNull(TEXT("Demo has its own player"), Demo->GetDemoPlayer()))
		{
			TestNotEqual(TEXT("Demo never runs in the gameplay world"), Demo->GetDemoPlayer()->GetWorld(), World);
			const FVector DemoStart = Demo->GetDemoPlayer()->GetActorLocation();
			for (int32 Frame = 0; Frame < 125; ++Frame)
			{
				++GFrameCounter;
				Demo->Advance(1.0f / 30.0f);
				if (Index == 1 && Frame == 29)
				{
					const float DashDistance = Demo->GetDemoPlayer()->GetAberrations()->Feast.DashDistance;
					TestTrue(TEXT("Feast visibly dashes forward toward its targets before attacking"),
						Demo->GetDemoPlayer()->GetActorLocation().X - DemoStart.X > DashDistance * .8f);
				}
			}
			TestTrue(TEXT("Actual power activation entered cooldown in the demo only"), Demo->GetDemoPlayer()->GetAberrations()->GetCooldownRemaining(DevourSkills::Power(Index)) > 0);
		}
		Photograph(FString::Printf(TEXT("Form_%d"), Index), FVector2D(1920, 1080));
		RawImage(FString::Printf(TEXT("PoseRaw_%d"), Index), Pose->GetTarget());
		if (Demo) RawImage(FString::Printf(TEXT("SkillRaw_%d"), Index), Demo->GetTarget());
		TestEqual(TEXT("Exactly one disposable preview world exists"), GEngine->GetWorldContexts().Num(), ContextsBefore + 1);
	}
	Photograph(TEXT("Compact_1280"), FVector2D(1280, 720));
	Menu->PreviewSkill(INDEX_NONE);
	TestEqual(TEXT("Leaving preview releases its world"), GEngine->GetWorldContexts().Num(), ContextsBefore);
	Menu->CloseMenu();
	TestNull(TEXT("Closing releases the character preview"), Menu->GetPreview());
	Slate = SNullWidget::NullWidget;
	World->EndPlay(EEndPlayReason::Quit);
	Instance->Shutdown();
	World->DestroyWorld(false);
	GEngine->DestroyWorldContext(World);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FDevourFormMenuOwnershipTest, "Devour.UI.FormMenuOwnership",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FDevourFormMenuOwnershipTest::RunTest(const FString& Parameters)
{
	UDevourGameInstance* Instance = NewObject<UDevourGameInstance>(GEngine);
	Instance->InitializeStandalone();
	UWorld* World = Instance->GetWorld();
	FURL URL;
	URL.AddOption(TEXT("game=/Script/Engine.GameModeBase"));
	World->SetGameMode(URL);
	World->InitializeActorsForPlay(URL);
	World->GetWorldSettings()->NotifyBeginPlay();
	APlayerController* Controller = World->SpawnActor<APlayerController>();
	Controller->SetPlayer(NewObject<ULocalPlayer>(GEngine));
	UClass* PlayerClass = LoadClass<ADevourCharacter>(nullptr, TEXT("/Game/Devour/Blueprints/BP_DevourCharacter.BP_DevourCharacter_C"));
	ADevourCharacter* Player = World->SpawnActor<ADevourCharacter>(PlayerClass);
	Controller->Possess(Player);
	Controller->bShowMouseCursor = false;
	const EDevourForm FormBefore = Player->GetForms()->GetForm();
	const EDevourAberration PowerBefore = Player->GetAberrations()->GetEquipped();
	const int32 UnlocksBefore = Instance->UnlockedAberrations.Num();
	UClass* MenuClass = LoadClass<UDevourFormMenu>(nullptr, TEXT("/Game/Devour/UI/Menu/WBP_FormMenu.WBP_FormMenu_C"));
	UDevourFormMenu* Menu = CreateWidget<UDevourFormMenu>(Controller, MenuClass);
	TSharedRef<SWidget> Slate = Menu->TakeWidget();
	TestTrue(TEXT("Opening the menu owns a pause"), Instance->IsPauseHeld());
	TestTrue(TEXT("Opening the menu shows the cursor"), Controller->bShowMouseCursor);
	for (int32 Index = 0; Index < 4; ++Index)
	{
		Menu->SelectForm(Index);
		Menu->PreviewSkill(Index);
	}
	TestEqual(TEXT("Inspection never equips a different gameplay form"), Player->GetForms()->GetForm(), FormBefore);
	TestEqual(TEXT("Inspection never equips a different gameplay power"), Player->GetAberrations()->GetEquipped(), PowerBefore);
	TestEqual(TEXT("Demonstrations never unlock saved powers"), Instance->UnlockedAberrations.Num(), UnlocksBefore);
	Menu->CloseMenu();
	TestFalse(TEXT("Closing releases the pause immediately"), Instance->IsPauseHeld());
	TestFalse(TEXT("Closing restores the original cursor state"), Controller->bShowMouseCursor);
	Menu->CloseMenu();
	TestFalse(TEXT("Closing twice is safe"), Instance->IsPauseHeld());
	Slate = SNullWidget::NullWidget;
	World->EndPlay(EEndPlayReason::Quit);
	Instance->Shutdown();
	World->DestroyWorld(false);
	GEngine->DestroyWorldContext(World);
	return true;
}

#if WITH_EDITOR
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FDevourFormMenuSaveValidationTest, "Devour.UI.FormMenuSaveValidation",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FDevourFormMenuSaveValidationTest::RunTest(const FString& Parameters)
{
	UWidgetBlueprint* Asset = LoadObject<UWidgetBlueprint>(nullptr, TEXT("/Game/Devour/UI/Menu/WBP_FormMenu.WBP_FormMenu"));
	if (!TestNotNull(TEXT("Saved menu can load"), Asset)) return false;
	// UE's widget validator uses NewObject<UWorld>(), without initializing a level or scene.
	UWorld* ValidationWorld = NewObject<UWorld>();
	TestFalse(TEXT("Validation world is uninitialized"), ValidationWorld->IsInitialized());
	TestNull(TEXT("Preview spawning safely rejects validation worlds"), ADevourPosePreview::SpawnForMenu(ValidationWorld));
	ValidationWorld->MarkObjectsPendingKill();
	FDataValidationContext Context(false, EDataValidationUsecase::Save, {});
	const EDataValidationResult Result = Asset->IsDataValid(Context);
	TArray<FText> Warnings, Errors;
	Context.SplitIssues(Warnings, Errors);
	for (const FText& Error : Errors) AddError(Error.ToString());
	TestTrue(TEXT("The real widget save validator completes successfully"), Result != EDataValidationResult::Invalid && Context.GetNumErrors() == 0);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FDevourFormMenuDesignerTest, "Devour.UI.FormMenuDesigner",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FDevourFormMenuDesignerTest::RunTest(const FString& Parameters)
{
	UWidgetBlueprint* Asset = LoadObject<UWidgetBlueprint>(nullptr, TEXT("/Game/Devour/UI/Menu/WBP_FormMenu.WBP_FormMenu"));
	if (!TestNotNull(TEXT("Menu Blueprint can load"), Asset)) return false;
	TestNotNull(TEXT("The editable layout exists in the asset's Designer tree"), Asset->WidgetTree->FindWidget(TEXT("ArsenalCanvas")));
	TestNotNull(TEXT("The pose control is an editable Designer widget"), Asset->WidgetTree->FindWidget(TEXT("ArsenalTurntable")));
	Asset->WidgetTree->ForEachWidget([this](UWidget* Widget)
	{
		if (UTextBlock* Label = Cast<UTextBlock>(Widget)) TestNotNull(TEXT("Designer text uses a persistent font asset"), Label->GetFont().FontObject.Get());
	});
	UGameInstance* Instance = NewObject<UGameInstance>(GEngine);
	Instance->InitializeStandalone();
	UWorld* World = Instance->GetWorld();
	FURL URL; URL.AddOption(TEXT("game=/Script/Engine.GameModeBase"));
	World->SetGameMode(URL); World->InitializeActorsForPlay(URL); World->GetWorldSettings()->NotifyBeginPlay();
	UDevourFormMenu* Menu = CreateWidget<UDevourFormMenu>(Instance, Asset->GeneratedClass.Get());
	UWidget* OriginalRoot = Menu->WidgetTree->RootWidget;
	UTextBlock* Heading = CastChecked<UTextBlock>(Menu->WidgetTree->FindWidget(TEXT("ArsenalHeading")));
	Heading->SetText(FText::FromString(TEXT("MY ARSENAL")));
	UCanvasPanelSlot* HeadingSlot = CastChecked<UCanvasPanelSlot>(Heading->Slot);
	HeadingSlot->SetPosition(FVector2D(91, 53));
	UDevourFormTurntable* Table = CastChecked<UDevourFormTurntable>(Menu->WidgetTree->FindWidget(TEXT("ArsenalTurntable")));
	FDevourMenuPose& Pose = Table->FormPoses.FindChecked(EDevourForm::Executioner);
	Pose.StartingYaw = 33;
	Pose.PosePosition = .63f;
	Pose.DisplayName = FText::FromString(TEXT("CUSTOM FORM"));
	UClass* PlayerClass = LoadClass<ADevourCharacter>(nullptr, TEXT("/Game/Devour/Blueprints/BP_DevourCharacter.BP_DevourCharacter_C"));
	Pose.Animation = PlayerClass->GetDefaultObject<ADevourCharacter>()->GetForms()->ExecutionerAttackSequences[1];
	TSharedRef<SWidget> Slate = Menu->TakeWidget();
	TestEqual(TEXT("Runtime preserves the Designer root"), Menu->WidgetTree->RootWidget.Get(), OriginalRoot);
	TestEqual(TEXT("Runtime preserves edited static text"), Heading->GetText().ToString(), FString(TEXT("MY ARSENAL")));
	TestEqual(TEXT("Runtime preserves Designer positioning"), HeadingSlot->GetPosition(), FVector2D(91, 53));
	TestTrue(TEXT("Runtime uses the pose rotation from Details"), FMath::IsNearlyEqual(Menu->GetPreview()->GetPreviewYaw(), 33.0f));
	TestEqual(TEXT("Runtime uses the editable form presentation"), CastChecked<UTextBlock>(Menu->WidgetTree->FindWidget(TEXT("ArsenalFormTitle")))->GetText().ToString(), FString(TEXT("CUSTOM FORM")));
	bool bCustomAnimation = false;
	TInlineComponentArray<USkeletalMeshComponent*> Meshes(Menu->GetPreview());
	for (USkeletalMeshComponent* Mesh : Meshes)
		if (UAnimSingleNodeInstance* Node = Mesh->GetSingleNodeInstance()) bCustomAnimation |= Node->GetCurrentAsset() == Pose.Animation;
	TestTrue(TEXT("The dedicated pose animation overrides the combat clip"), bCustomAnimation);
	Menu->CloseMenu();
	Slate = SNullWidget::NullWidget;
	UDevourFormMenu* Designer = CreateWidget<UDevourFormMenu>(Instance, Asset->GeneratedClass.Get());
	Designer->SetDesignerFlags(EWidgetDesignFlags::Designing | EWidgetDesignFlags::ExecutePreConstruct);
	TSharedRef<SWidget> DesignSlate = Designer->TakeWidget();
	UDevourFormTurntable* DesignTable = CastChecked<UDevourFormTurntable>(Designer->WidgetTree->FindWidget(TEXT("ArsenalTurntable")));
	DesignTable->SetDesignerFlags(EWidgetDesignFlags::Designing | EWidgetDesignFlags::ExecutePreConstruct);
	DesignTable->PreviewForm = EDevourForm::Mauler;
	DesignTable->RefreshDesignerPose();
	UImage* DesignImage = CastChecked<UImage>(DesignTable->WidgetTree->FindWidget(TEXT("TurntableImage")));
	TestNotNull(TEXT("Designer displays an actual captured pose"), DesignImage->GetBrush().GetResourceObject());
	UObject* BeforeEdit = DesignImage->GetBrush().GetResourceObject();
	DesignTable->FormPoses.FindChecked(EDevourForm::Mauler).PosePosition = .8f;
	FPropertyChangedEvent PoseEdit(FindFProperty<FProperty>(DesignTable->GetClass(), TEXT("FormPoses")), EPropertyChangeType::ValueSet);
	DesignTable->PostEditChangeProperty(PoseEdit);
	TestNotEqual(TEXT("Editing pose settings in Details refreshes the Designer image"), DesignImage->GetBrush().GetResourceObject(), BeforeEdit);
	TestNull(TEXT("Designer does not start the runtime preview actor"), Designer->GetPreview());
	TestNull(TEXT("Designer does not simulate skills"), Designer->GetSkillDemo());
	FWidgetRenderer Renderer(false);
	Renderer.DrawWidget(DesignSlate, FVector2D(1920, 1080));
	UTextureRenderTarget2D* Image = Renderer.DrawWidget(DesignSlate, FVector2D(1920, 1080));
	FBufferArchive PNG;
	if (FImageUtils::ExportRenderTarget2DAsPNG(Image, PNG)) FFileHelper::SaveArrayToFile(PNG, *(FPaths::ProjectSavedDir() / TEXT("Automation/FormMenu/Designer.png")));
	DesignSlate = SNullWidget::NullWidget;
	World->EndPlay(EEndPlayReason::Quit); Instance->Shutdown(); World->DestroyWorld(false); GEngine->DestroyWorldContext(World);
	return true;
}
#endif
#endif
