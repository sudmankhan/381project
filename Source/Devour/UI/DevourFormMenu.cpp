#include "DevourFormMenu.h"
#include "DevourPosePreview.h"
#include "DevourSkillPreview.h"
#include "DevourSkillInfo.h"
#include "DevourUIStyle.h"
#include "DevourTutorialCard.h"
#include "DevourCharacter.h"
#include "Combat/DevourHealthComponent.h"
#include "Combat/DevourProgressionComponent.h"
#include "Core/DevourGameInstance.h"
#include "Blueprint/WidgetTree.h"
#include "Brushes/SlateColorBrush.h"
#include "Components/Border.h"
#include "Components/Button.h"
#include "Components/ButtonSlot.h"
#include "Components/CanvasPanel.h"
#include "Components/CanvasPanelSlot.h"
#include "Components/HorizontalBox.h"
#include "Components/HorizontalBoxSlot.h"
#include "Components/Image.h"
#include "Components/Overlay.h"
#include "Components/OverlaySlot.h"
#include "Components/ScaleBox.h"
#include "Components/SizeBox.h"
#include "Components/TextBlock.h"
#include "Components/VerticalBox.h"
#include "Components/VerticalBoxSlot.h"
#include "Components/SceneCaptureComponent2D.h"
#include "Engine/TextureRenderTarget2D.h"
#include "Engine/Texture2D.h"
#include "GameFramework/PlayerController.h"
#include "Kismet/GameplayStatics.h"
#include "MediaPlayer.h"
#include "MediaTexture.h"
#include "Misc/Paths.h"
#include "HAL/FileManager.h"
#include "Misc/App.h"
#include "Styling/CoreStyle.h"
#include "UObject/UnrealType.h"
#include "UObject/UObjectHash.h"
#include "Framework/Application/SlateApplication.h"
#if WITH_EDITOR
#include "Editor.h"
#include "WidgetBlueprint.h"
#include "Kismet2/BlueprintEditorUtils.h"
#include "EdGraph/EdGraph.h"
#include "EdGraph/EdGraphNode.h"
#endif

namespace
{
	const TCHAR* FormNames[] = { TEXT("Executioner"), TEXT("Beast"), TEXT("Mauler"), TEXT("Bulwark") };
	const TCHAR* FormBodies[] = {
		TEXT("A grafted blade. Wide arcs punish enemies caught together."),
		TEXT("Twin claw grafts. Fast, alternating strikes keep the pressure on."),
		TEXT("A hammer graft. Heavy swings finish in a downward slam."),
		TEXT("A spear graft. Controlled thrusts keep enemies at a distance.") };
	const FLinearColor MenuEdge(.21f, .17f, .12f);
	const FLinearColor MenuPanel(.016f, .014f, .013f);
	const FName PauseSource(TEXT("FormMenu"));
	TWeakObjectPtr<UDevourFormMenu> ActiveFormMenu;

	UTextBlock* MenuText(UWidgetTree* Tree, const FString& Name, const FString& Value, int32 Size, FLinearColor Color = DevourUI::Bone)
	{
		UTextBlock* Result = Tree->ConstructWidget<UTextBlock>(UTextBlock::StaticClass(), *Name);
		Result->SetFont(FSlateFontInfo(LoadObject<UObject>(nullptr, TEXT("/Engine/EngineFonts/Roboto.Roboto")), Size, TEXT("Regular")));
		Result->SetText(FText::FromString(Value));
		Result->SetColorAndOpacity(Color);
		Result->SetAutoWrapText(true);
		Result->SetVisibility(ESlateVisibility::HitTestInvisible);
		return Result;
	}
	void Place(UCanvasPanel* Canvas, UWidget* Widget, float X, float Y, float W, float H)
	{
		UCanvasPanelSlot* Slot = Canvas->AddChildToCanvas(Widget);
		Slot->SetPosition(FVector2D(X, Y));
		Slot->SetSize(FVector2D(W, H));
	}
	UBorder* Border(UWidgetTree* Tree, const FString& Name, FLinearColor Color, FMargin Padding = FMargin(0))
	{
		UBorder* Result = Tree->ConstructWidget<UBorder>(UBorder::StaticClass(), *Name);
		Result->SetBrush(FSlateColorBrush(FLinearColor::White));
		Result->SetBrushColor(Color);
		Result->SetPadding(Padding);
		return Result;
	}
	UButton* Button(UWidgetTree* Tree, const FString& Name, const FString& Label)
	{
		UButton* Result = Tree->ConstructWidget<UButton>(UButton::StaticClass(), *Name);
		DevourUI::StyleTextButton(Result);
		UTextBlock* Caption = MenuText(Tree, Name + TEXT("Label"), Label, 14);
		Caption->SetAutoWrapText(false);
		Result->AddChild(Caption);
		return Result;
	}
}

UDevourFormTurntable::UDevourFormTurntable(const FObjectInitializer& ObjectInitializer) : Super(ObjectInitializer)
{
	const float Positions[] = { .12f, 0.0f, .3f, .6f };
	const float Turns[] = { -25.0f, -90.0f, -35.0f, -48.0f };
	for (int32 I = 0; I < 4; ++I)
	{
		FDevourMenuPose Settings;
		Settings.PosePosition = Positions[I];
		Settings.StartingYaw = Turns[I];
		Settings.CameraDistance = I == 2 ? 720.0f : 500.0f;
		Settings.CameraHeight = I == 2 ? 150.0f : 100.0f;
		Settings.DisplayName = FText::FromString(FormNames[I]);
		Settings.Description = FText::FromString(FormBodies[I]);
		Settings.AccentColor = DevourSkills::Color(I);
		FormPoses.Add(DevourSkills::Form(I), Settings);
	}
}

TSharedRef<SWidget> UDevourFormTurntable::RebuildWidget()
{
	if (WidgetTree && !Image)
	{
		UScaleBox* Fit = WidgetTree->ConstructWidget<UScaleBox>();
		Fit->SetStretch(EStretch::ScaleToFit);
		Image = WidgetTree->ConstructWidget<UImage>(UImage::StaticClass(), TEXT("TurntableImage"));
		FSlateBrush Brush;
		Brush.ImageSize = FVector2D(ADevourPosePreview::Width, ADevourPosePreview::Height);
		Image->SetBrush(Brush);
		Image->SetVisibility(ESlateVisibility::HitTestInvisible);
		Fit->AddChild(Image);
		Fit->SetVisibility(ESlateVisibility::HitTestInvisible);
		UBorder* HitSurface = Border(WidgetTree, TEXT("TurntableHitSurface"), FLinearColor::Black);
		HitSurface->AddChild(Fit);
		WidgetTree->RootWidget = HitSurface;
	}
	SetVisibility(ESlateVisibility::Visible);
	SetCursor(EMouseCursor::GrabHand);
	return Super::RebuildWidget();
}

void UDevourFormTurntable::SetPreview(ADevourPosePreview* InPreview, EDevourForm Form)
{
	Preview = InPreview;
	if (!Image) TakeWidget();
	ShowForm(Form);
}

void UDevourFormTurntable::ShowForm(EDevourForm Form)
{
	if (!Preview) return;
	if (const FDevourMenuPose* Settings = GetPose(Form)) Preview->PoseCustom(Form, *Settings);
	else Preview->Pose(Form);
	RefreshImage();
}

void UDevourFormTurntable::SynchronizeProperties()
{
	Super::SynchronizeProperties();
	if (IsDesignTime()) UpdateDesignerPreview();
}

void UDevourFormTurntable::RefreshDesignerPose()
{
	bHasDesignerImage = false;
	if (IsDesignTime()) UpdateDesignerPreview();
}

void UDevourFormTurntable::UpdateDesignerPreview()
{
#if WITH_EDITOR
	if (!Image) return;
	const FDevourMenuPose* Settings = GetPose(PreviewForm);
	if (!Settings) return;
	uint32 Hash = GetTypeHash(static_cast<uint8>(PreviewForm));
	Hash = HashCombine(Hash, GetTypeHash(Settings->Animation.Get()));
	Hash = HashCombine(Hash, GetTypeHash(Settings->AttackIndex));
	Hash = HashCombine(Hash, GetTypeHash(Settings->PosePosition));
	Hash = HashCombine(Hash, GetTypeHash(Settings->StartingYaw));
	Hash = HashCombine(Hash, GetTypeHash(Settings->CameraDistance));
	Hash = HashCombine(Hash, GetTypeHash(Settings->CameraHeight));
	if (bHasDesignerImage && Hash == DesignerPoseHash) return;
	UWorld* World = GetWorld();
	if (!World && GEditor) World = GEditor->GetEditorWorldContext().World();
	// Save validation builds widgets in a bare UWorld, not a usable preview scene.
	// Never spawn actors or capture images while that world is uninitialized or shutting down.
	if (!FApp::CanEverRender() || !IsValid(World) || !World->IsInitialized() ||
		!World->GetCurrentLevel() || !World->Scene || World->bIsTearingDown) return;
	if (ADevourPosePreview* StandIn = ADevourPosePreview::SpawnForMenu(World))
	{
		StandIn->PoseCustom(PreviewForm, *Settings);
		if (UTexture2D* Picture = StandIn->Capture())
		{
			Image->SetBrushFromTexture(Picture, true);
			bHasDesignerImage = true;
			DesignerPoseHash = Hash;
		}
		World->DestroyActor(StandIn, false, false);
	}
#endif
}

void UDevourFormTurntable::RefreshImage()
{
	if (Preview && Image)
	{
		if (UTexture2D* Picture = Preview->Capture()) Image->SetBrushFromTexture(Picture, true);
	}
	bImageDirty = false;
}

void UDevourFormTurntable::NativeTick(const FGeometry& Geometry, float DeltaSeconds)
{
	Super::NativeTick(Geometry, DeltaSeconds);
	if (IsDesignTime()) return;
	ImageAge += DeltaSeconds;
	if ((bImageDirty && ImageAge >= 1.0f / 30.0f) || ImageAge > 1.0f)
	{
		RefreshImage();
		ImageAge = 0;
	}
}

FReply UDevourFormTurntable::NativeOnMouseButtonDown(const FGeometry&, const FPointerEvent& Event)
{
	if (Preview && Event.GetEffectingButton() == EKeys::LeftMouseButton)
	{
		bDragging = true;
		return FReply::Handled().CaptureMouse(TakeWidget());
	}
	return FReply::Unhandled();
}

FReply UDevourFormTurntable::NativeOnMouseMove(const FGeometry&, const FPointerEvent& Event)
{
	if (!bDragging || !Preview) return FReply::Unhandled();
	Preview->Rotate(-Event.GetCursorDelta().X * RotationSpeed);
	bImageDirty = true;
	return FReply::Handled();
}

FReply UDevourFormTurntable::NativeOnMouseButtonUp(const FGeometry&, const FPointerEvent& Event)
{
	if (Event.GetEffectingButton() != EKeys::LeftMouseButton || !bDragging) return FReply::Unhandled();
	bDragging = false;
	return FReply::Handled().ReleaseMouseCapture();
}

void UDevourFormTurntable::NativeOnMouseCaptureLost(const FCaptureLostEvent& Event)
{
	bDragging = false;
	Super::NativeOnMouseCaptureLost(Event);
}

UDevourFormMenu* UDevourFormMenu::Show(const UObject* WorldContext)
{
	APlayerController* PC = UGameplayStatics::GetPlayerController(WorldContext, 0);
	ADevourCharacter* Pawn = PC ? Cast<ADevourCharacter>(PC->GetPawn()) : nullptr;
	UDevourGameInstance* GI = PC ? Cast<UDevourGameInstance>(PC->GetGameInstance()) : nullptr;
	if (!Pawn || !PC->IsLocalController() || !GI || GI->IsPauseHeld() || Pawn->GetHealth()->IsDead() || ActiveFormMenu.IsValid()) return nullptr;
	UClass* Class = LoadClass<UDevourFormMenu>(nullptr, TEXT("/Game/Devour/UI/Menu/WBP_FormMenu.WBP_FormMenu_C"));
	if (!Class) Class = StaticClass();
	UDevourFormMenu* Menu = CreateWidget<UDevourFormMenu>(PC, Class);
	Menu->Player = Pawn;
	Menu->Selected = FMath::Max(DevourSkills::IndexOf(Pawn->GetForms()->GetForm()), 0);
	Menu->AddToViewport(60);
	return Menu;
}

TSharedRef<SWidget> UDevourFormMenu::RebuildWidget()
{
	SetIsFocusable(true);
	if (WidgetTree && !WidgetTree->RootWidget) BuildPage();
	BindPage();
	DevourUI::ApplyGameFont(WidgetTree);
	return Super::RebuildWidget();
}

void UDevourFormMenu::BindPage()
{
	if (!WidgetTree) return;
	FormChoices.Reset(); SkillChoices.Reset(); FormMarks.Reset();
	for (int32 I = 0; I < 4; ++I)
	{
		FormChoices.Add(Cast<UButton>(WidgetTree->FindWidget(*FString::Printf(TEXT("ArsenalForm%d"), I))));
		SkillChoices.Add(Cast<UButton>(WidgetTree->FindWidget(*FString::Printf(TEXT("ArsenalSkill%d"), I))));
		FormMarks.Add(Cast<UBorder>(WidgetTree->FindWidget(*FString::Printf(TEXT("ArsenalForm%dFrame"), I))));
	}
	if (FrameColors.Num() != 4)
	{
		FrameColors.Reset();
		for (UBorder* Mark : FormMarks) FrameColors.Add(Mark ? Mark->GetBrushColor() : MenuEdge);
	}
	Turntable = Cast<UDevourFormTurntable>(WidgetTree->FindWidget(TEXT("ArsenalTurntable")));
	FormTitle = Cast<UTextBlock>(WidgetTree->FindWidget(TEXT("ArsenalFormTitle")));
	FormDescription = Cast<UTextBlock>(WidgetTree->FindWidget(TEXT("ArsenalFormDescription")));
	FormStatus = Cast<UTextBlock>(WidgetTree->FindWidget(TEXT("ArsenalFormStatus")));
	FormEquipButton = Cast<UButton>(WidgetTree->FindWidget(TEXT("ArsenalEquipForm")));
	Popup = Cast<UBorder>(WidgetTree->FindWidget(TEXT("ArsenalSkillPopup")));
	VideoImage = Cast<UImage>(WidgetTree->FindWidget(TEXT("ArsenalSkillVideo")));
	SkillTitle = Cast<UTextBlock>(WidgetTree->FindWidget(TEXT("SkillPreviewTitle")));
	SkillDescription = Cast<UTextBlock>(WidgetTree->FindWidget(TEXT("SkillPreviewDescription")));
	PreviewCaption = Cast<UTextBlock>(WidgetTree->FindWidget(TEXT("SkillPreviewMode")));
	SkillEquipButton = Cast<UButton>(WidgetTree->FindWidget(TEXT("ArsenalEquipPower")));
	SkillEquipLabel = Cast<UTextBlock>(WidgetTree->FindWidget(TEXT("ArsenalEquipPowerLabel")));
	if (UButton* Close = Cast<UButton>(WidgetTree->FindWidget(TEXT("ArsenalClose")))) Close->OnClicked.AddUniqueDynamic(this, &UDevourFormMenu::CloseMenu);
	if (UButton* Reset = Cast<UButton>(WidgetTree->FindWidget(TEXT("ArsenalReset")))) Reset->OnClicked.AddUniqueDynamic(this, &UDevourFormMenu::ResetView);
	if (FormEquipButton) FormEquipButton->OnClicked.AddUniqueDynamic(this, &UDevourFormMenu::EquipForm);
	if (SkillEquipButton) SkillEquipButton->OnClicked.AddUniqueDynamic(this, &UDevourFormMenu::EquipSkill);
	if (FormChoices[0]) FormChoices[0]->OnClicked.AddUniqueDynamic(this, &UDevourFormMenu::Form0);
	if (FormChoices[1]) FormChoices[1]->OnClicked.AddUniqueDynamic(this, &UDevourFormMenu::Form1);
	if (FormChoices[2]) FormChoices[2]->OnClicked.AddUniqueDynamic(this, &UDevourFormMenu::Form2);
	if (FormChoices[3]) FormChoices[3]->OnClicked.AddUniqueDynamic(this, &UDevourFormMenu::Form3);
	if (SkillChoices[0]) SkillChoices[0]->OnClicked.AddUniqueDynamic(this, &UDevourFormMenu::Skill0);
	if (SkillChoices[1]) SkillChoices[1]->OnClicked.AddUniqueDynamic(this, &UDevourFormMenu::Skill1);
	if (SkillChoices[2]) SkillChoices[2]->OnClicked.AddUniqueDynamic(this, &UDevourFormMenu::Skill2);
	if (SkillChoices[3]) SkillChoices[3]->OnClicked.AddUniqueDynamic(this, &UDevourFormMenu::Skill3);
	ApplyGameArtwork();
}

void UDevourFormMenu::ApplyGameArtwork()
{
	if (!WidgetTree || !bUseGameArtwork) return;
	UCanvasPanel* Canvas = Cast<UCanvasPanel>(WidgetTree->FindWidget(TEXT("ArsenalCanvas")));
	if (Canvas && !WidgetTree->FindWidget(TEXT("ArsenalLogo")))
	{
		if (UTexture2D* LogoTexture = DevourUI::Texture(TEXT("T_Menu_Logo")))
		{
			const FIntPoint Size = LogoTexture->GetImportedSize();
			const float Width = FMath::Max(LogoWidth, 1.f);
			const float Height = Width * Size.Y / FMath::Max(Size.X, 1);
			UImage* Logo = WidgetTree->ConstructWidget<UImage>(UImage::StaticClass(), TEXT("ArsenalLogo"));
			Logo->SetBrush(DevourUI::ImageBrush(TEXT("T_Menu_Logo"), FVector2D(Width, Height)));
			Logo->SetVisibility(ESlateVisibility::HitTestInvisible);
			Place(Canvas, Logo, LogoPosition.X, LogoPosition.Y, Width, Height);
			CastChecked<UCanvasPanelSlot>(Logo->Slot)->SetZOrder(10);
		}
	}
	// The logo occupies the original header; no tagline is added beneath it.
	if (UWidget* Kicker = WidgetTree->FindWidget(TEXT("ArsenalKicker"))) Kicker->SetVisibility(ESlateVisibility::Collapsed);
	if (UTextBlock* Heading = Cast<UTextBlock>(WidgetTree->FindWidget(TEXT("ArsenalHeading"))))
		if (Heading->GetText().ToString() == TEXT("ARSENAL")) Heading->SetVisibility(ESlateVisibility::Collapsed);
	for (int32 I = 0; I < FormMarks.Num(); ++I)
	{
		if (FormMarks[I]) FormMarks[I]->SetPadding(FMargin(8, 6));
		if (UBorder* Inner = Cast<UBorder>(WidgetTree->FindWidget(*FString::Printf(TEXT("ArsenalForm%dInner"), I))))
			Inner->SetBrushColor(FLinearColor::Transparent);
	}
	for (UButton* Action : { FormEquipButton.Get(), SkillEquipButton.Get() })
		if (Action) DevourUI::StyleButton(Action);
	if (UBorder* Divider = Cast<UBorder>(WidgetTree->FindWidget(TEXT("ArsenalDivider"))))
	{
		const FSlateBrush Art = DevourUI::ImageBrush(TEXT("T_Divider"), FVector2D(1480, 8));
		if (Art.GetResourceObject())
		{
			Divider->SetBrush(Art);
			Divider->SetBrushColor(FLinearColor::White);
			if (UCanvasPanelSlot* DividerSlot = Cast<UCanvasPanelSlot>(Divider->Slot))
				DividerSlot->SetSize(FVector2D(DividerSlot->GetSize().X, 8));
		}
	}
}

void UDevourFormMenu::NativePreConstruct()
{
	Super::NativePreConstruct();
	if (IsDesignTime() && Turntable)
	{
		Selected = FMath::Max(DevourSkills::IndexOf(Turntable->PreviewForm), 0);
		RefreshSelection();
		if (Popup) Popup->SetVisibility(ESlateVisibility::Visible);
		if (SkillTitle) SkillTitle->SetText(FText::FromString(TEXT("Skill preview")));
		if (SkillDescription) SkillDescription->SetText(FText::FromString(TEXT("Hover a skill during Play to see its demonstration.")));
	}
}

bool UDevourFormMenu::InstallDesignerLayout(UObject* BlueprintAsset)
{
#if WITH_EDITOR
	UWidgetBlueprint* Blueprint = Cast<UWidgetBlueprint>(BlueprintAsset);
	if (!Blueprint || !Blueprint->ParentClass->IsChildOf(StaticClass())) return false;
	// Never rebuild an already editable asset: subsequent Designer changes belong to the user.
	if (Blueprint->WidgetTree && Blueprint->WidgetTree->FindWidget(TEXT("ArsenalCanvas")))
	{
		// Repair the original migration's transient Slate font references without changing any layout or custom fonts.
		Blueprint->WidgetTree->ForEachWidget([](UWidget* Widget)
		{
			if (UTextBlock* Label = Cast<UTextBlock>(Widget))
			{
				const FSlateFontInfo Old = Label->GetFont();
				if (!Old.FontObject) Label->SetFont(FSlateFontInfo(LoadObject<UObject>(nullptr, TEXT("/Engine/EngineFonts/Roboto.Roboto")), Old.Size, TEXT("Regular")));
			}
		});
		if (UImage* Image = Cast<UImage>(Blueprint->WidgetTree->FindWidget(TEXT("ArsenalSkillVideo"))))
			if (!Image->GetBrush().GetResourceObject()) Image->SetBrush(DevourUI::ImageBrush(TEXT("T_Lore_Backdrop"), FVector2D(398, 224)));
		FBlueprintEditorUtils::MarkBlueprintAsModified(Blueprint);
		return true;
	}
	UDevourFormMenu* Prototype = NewObject<UDevourFormMenu>(GetTransientPackage());
	Prototype->Initialize();
	Prototype->BuildPage();
	Blueprint->Modify();
	if (Blueprint->WidgetTree) Blueprint->WidgetTree->Rename(nullptr, GetTransientPackage(), REN_DontCreateRedirectors | REN_NonTransactional);
	Blueprint->WidgetTree = DuplicateObject<UWidgetTree>(Prototype->WidgetTree, Blueprint, TEXT("WidgetTree"));
	Blueprint->WidgetTree->ClearFlags(RF_Transient);
	Blueprint->WidgetTree->SetFlags(RF_Transactional);
	ForEachObjectWithOuter(Blueprint->WidgetTree, [](UObject* Object)
	{
		Object->ClearFlags(RF_Transient);
		Object->SetFlags(RF_Transactional);
		if (UButton* Button = Cast<UButton>(Object)) { Button->OnClicked.Clear(); Button->OnHovered.Clear(); Button->OnUnhovered.Clear(); }
	}, EGetObjectsFlags::IncludeNestedObjects);
	Blueprint->WidgetVariableNameToGuidMap.Reset();
	Blueprint->WidgetTree->ForEachWidget([Blueprint](UWidget* Widget)
	{
		Blueprint->WidgetVariableNameToGuidMap.Add(Widget->GetFName(), FGuid::NewGuid());
	});
	// The old Construct graph only forwarded the now-unused placed preview actor to its old child widget.
	for (UEdGraph* Graph : Blueprint->UbergraphPages)
	{
		const TArray<TObjectPtr<UEdGraphNode>> Nodes = Graph->Nodes;
		for (UEdGraphNode* Node : Nodes) FBlueprintEditorUtils::RemoveNode(Blueprint, Node, true);
	}
	if (UBorder* Frame = Cast<UBorder>(Blueprint->WidgetTree->FindWidget(TEXT("ArsenalSkillPopup")))) Frame->SetVisibility(ESlateVisibility::Visible);
	for (int32 I = 0; I < 4; ++I)
		if (UBorder* Mark = Cast<UBorder>(Blueprint->WidgetTree->FindWidget(*FString::Printf(TEXT("ArsenalForm%dFrame"), I)))) Mark->SetBrushColor(MenuEdge);
	FBlueprintEditorUtils::MarkBlueprintAsStructurallyModified(Blueprint);
	return true;
#else
	return false;
#endif
}

void UDevourFormMenu::BuildPage()
{
	// Bootstrap for the one-time Designer migration and the native widget fallback.
	UBorder* Background = Border(WidgetTree, TEXT("ArsenalBackdrop"), FLinearColor(.007f, .006f, .005f));
	Background->SetHorizontalAlignment(HAlign_Center);
	Background->SetVerticalAlignment(VAlign_Center);
	WidgetTree->RootWidget = Background;
	UScaleBox* Fit = WidgetTree->ConstructWidget<UScaleBox>();
	Fit->SetStretch(EStretch::ScaleToFit);
	Background->AddChild(Fit);
	USizeBox* Size = WidgetTree->ConstructWidget<USizeBox>();
	Size->SetWidthOverride(1600);
	Size->SetHeightOverride(900);
	Fit->AddChild(Size);
	UCanvasPanel* Canvas = WidgetTree->ConstructWidget<UCanvasPanel>(UCanvasPanel::StaticClass(), TEXT("ArsenalCanvas"));
	Size->AddChild(Canvas);
	UImage* BackArt = WidgetTree->ConstructWidget<UImage>();
	BackArt->SetBrush(DevourUI::ImageBrush(TEXT("T_Lore_Backdrop"), FVector2D(1600, 900)));
	BackArt->SetColorAndOpacity(FLinearColor(.28f, .25f, .23f, .55f));
	BackArt->SetVisibility(ESlateVisibility::HitTestInvisible);
	Place(Canvas, BackArt, 0, 0, 1600, 900);
	Place(Canvas, MenuText(WidgetTree, TEXT("ArsenalHeading"), TEXT("ARSENAL"), 40), 56, 67, 800, 64);
	UButton* Close = Button(WidgetTree, TEXT("ArsenalClose"), TEXT("ESC  /  RETURN"));
	Close->OnClicked.AddDynamic(this, &UDevourFormMenu::CloseMenu);
	Place(Canvas, Close, 1340, 65, 200, 42);
	Place(Canvas, Border(WidgetTree, TEXT("ArsenalDivider"), MenuEdge), 60, 144, 1480, 1);
	Place(Canvas, MenuText(WidgetTree, TEXT("FormsHeading"), TEXT("WEAPON FORMS"), 14, DevourUI::Muted), 60, 182, 290, 30);

	for (int32 I = 0; I < 4; ++I)
	{
		const FString Prefix = FString::Printf(TEXT("ArsenalForm%d"), I);
		UBorder* Mark = Border(WidgetTree, Prefix + TEXT("Frame"), MenuEdge, FMargin(1));
		FormMarks.Add(Mark);
		UButton* Choice = Button(WidgetTree, Prefix, TEXT(""));
		Choice->ClearChildren();
		UBorder* Inner = Border(WidgetTree, Prefix + TEXT("Inner"), MenuPanel, FMargin(18, 14));
		Inner->SetVisibility(ESlateVisibility::HitTestInvisible);
		UHorizontalBox* Row = WidgetTree->ConstructWidget<UHorizontalBox>();
		UImage* Icon = WidgetTree->ConstructWidget<UImage>();
		Icon->SetBrush(DevourUI::ImageBrush(*FString::Printf(TEXT("Hud/T_Icon_%s"), FormNames[I]), FVector2D(56, 56)));
		Row->AddChildToHorizontalBox(Icon)->SetVerticalAlignment(VAlign_Center);
		UVerticalBox* Labels = WidgetTree->ConstructWidget<UVerticalBox>();
		Row->AddChildToHorizontalBox(Labels)->SetPadding(FMargin(15, 0, 0, 0));
		Labels->AddChildToVerticalBox(MenuText(WidgetTree, Prefix + TEXT("Number"), FString::Printf(TEXT("0%d  /  FORM"), I + 1), 11, DevourUI::Muted));
		Labels->AddChildToVerticalBox(MenuText(WidgetTree, Prefix + TEXT("Name"), FormNames[I], 23));
		Inner->AddChild(Row);
		UButtonSlot* ChoiceSlot = CastChecked<UButtonSlot>(Choice->AddChild(Inner));
		ChoiceSlot->SetHorizontalAlignment(HAlign_Fill);
		ChoiceSlot->SetVerticalAlignment(VAlign_Fill);
		ChoiceSlot->SetPadding(FMargin(0));
		Mark->AddChild(Choice);
		FormChoices.Add(Choice);
		Place(Canvas, Mark, 60, 228 + I * 120, 290, 104);
		switch (I)
		{
		case 0: Choice->OnClicked.AddDynamic(this, &UDevourFormMenu::Form0); break;
		case 1: Choice->OnClicked.AddDynamic(this, &UDevourFormMenu::Form1); break;
		case 2: Choice->OnClicked.AddDynamic(this, &UDevourFormMenu::Form2); break;
		case 3: Choice->OnClicked.AddDynamic(this, &UDevourFormMenu::Form3); break;
		}
	}
	Place(Canvas, MenuText(WidgetTree, TEXT("FormInspectHint"), TEXT("Inspect every form.\nUnlocks are earned by devouring elites."), 13, DevourUI::Muted), 66, 738, 275, 65);

	UBorder* PreviewFrame = Border(WidgetTree, TEXT("ArsenalPreviewFrame"), MenuEdge, FMargin(1));
	UBorder* PreviewBlack = Border(WidgetTree, TEXT("ArsenalPreviewBlack"), FLinearColor::Black);
	PreviewFrame->AddChild(PreviewBlack);
	Turntable = WidgetTree->ConstructWidget<UDevourFormTurntable>(UDevourFormTurntable::StaticClass(), TEXT("ArsenalTurntable"));
	PreviewBlack->AddChild(Turntable);
	Place(Canvas, PreviewFrame, 382, 174, 720, 600);
	Place(Canvas, MenuText(WidgetTree, TEXT("DragHint"), TEXT("DRAG TO ROTATE"), 11, DevourUI::Muted), 404, 192, 220, 22);
	UButton* Reset = Button(WidgetTree, TEXT("ArsenalReset"), TEXT("RESET VIEW"));
	Reset->OnClicked.AddDynamic(this, &UDevourFormMenu::ResetView);
	Place(Canvas, Reset, 946, 720, 138, 36);
	FormTitle = MenuText(WidgetTree, TEXT("ArsenalFormTitle"), TEXT("Executioner"), 30);
	Place(Canvas, FormTitle, 390, 792, 400, 43);
	FormDescription = MenuText(WidgetTree, TEXT("ArsenalFormDescription"), TEXT(""), 13, DevourUI::Muted);
	Place(Canvas, FormDescription, 392, 840, 550, 40);
	FormStatus = MenuText(WidgetTree, TEXT("ArsenalFormStatus"), TEXT(""), 12, DevourUI::Muted);
	Place(Canvas, FormStatus, 390, 754, 480, 24);
	FormEquipButton = Button(WidgetTree, TEXT("ArsenalEquipForm"), TEXT("EQUIP FORM"));
	FormEquipButton->OnClicked.AddDynamic(this, &UDevourFormMenu::EquipForm);
	Place(Canvas, FormEquipButton, 926, 795, 176, 40);

	Place(Canvas, MenuText(WidgetTree, TEXT("SkillsHeading"), TEXT("ABERRATIONS"), 14, DevourUI::Muted), 1140, 182, 360, 30);
	for (int32 I = 0; I < 4; ++I)
	{
		const FString Prefix = FString::Printf(TEXT("ArsenalSkill%d"), I);
		UButton* Choice = Button(WidgetTree, Prefix, TEXT(""));
		Choice->ClearChildren();
		UHorizontalBox* Row = WidgetTree->ConstructWidget<UHorizontalBox>();
		UImage* Icon = WidgetTree->ConstructWidget<UImage>();
		Icon->SetBrush(DevourUI::ImageBrush(*FString::Printf(TEXT("Hud/T_Lore_Sigil_%s_Hud"), DevourSkills::Name(I)), FVector2D(54, 54)));
		Row->AddChildToHorizontalBox(Icon)->SetVerticalAlignment(VAlign_Center);
		UVerticalBox* Labels = WidgetTree->ConstructWidget<UVerticalBox>();
		UHorizontalBoxSlot* LabelsSlot = Row->AddChildToHorizontalBox(Labels);
		LabelsSlot->SetPadding(FMargin(15, 9, 0, 0));
		LabelsSlot->SetSize(FSlateChildSize(ESlateSizeRule::Fill));
		Labels->AddChildToVerticalBox(MenuText(WidgetTree, Prefix + TEXT("Title"), DevourSkills::Name(I), 21));
		const TCHAR* Descriptions[] = { TEXT("Reach & damage"), TEXT("Dash, speed & lifesteal"), TEXT("Heavy ground slam"), TEXT("Radial knockback") };
		Labels->AddChildToVerticalBox(MenuText(WidgetTree, Prefix + TEXT("Subtitle"), Descriptions[I], 12, DevourUI::Muted));
		Row->SetVisibility(ESlateVisibility::HitTestInvisible);
		UButtonSlot* SkillSlot = CastChecked<UButtonSlot>(Choice->AddChild(Row));
		SkillSlot->SetHorizontalAlignment(HAlign_Fill);
		SkillSlot->SetVerticalAlignment(VAlign_Fill);
		SkillSlot->SetPadding(FMargin(10, 0));
		SkillChoices.Add(Choice);
		Place(Canvas, Choice, 1140, 224 + I * 77, 400, 70);
		switch (I)
		{
		case 0: Choice->OnClicked.AddDynamic(this, &UDevourFormMenu::Skill0); break;
		case 1: Choice->OnClicked.AddDynamic(this, &UDevourFormMenu::Skill1); break;
		case 2: Choice->OnClicked.AddDynamic(this, &UDevourFormMenu::Skill2); break;
		case 3: Choice->OnClicked.AddDynamic(this, &UDevourFormMenu::Skill3); break;
		}
	}
	Place(Canvas, MenuText(WidgetTree, TEXT("HoverHint"), TEXT("Hover a power to preview it.\nClick to keep the preview open."), 13, DevourUI::Muted), 1146, 550, 380, 64);
	Place(Canvas, MenuText(WidgetTree, TEXT("IndependentPowerHint"), TEXT("Learned powers work with any weapon form."), 12, DevourUI::Muted), 1146, 852, 390, 35);
	Popup = Border(WidgetTree, TEXT("ArsenalSkillPopup"), MenuEdge, FMargin(1));
	UCanvasPanel* PopupCanvas = WidgetTree->ConstructWidget<UCanvasPanel>();
	Popup->AddChild(PopupCanvas);
	Place(PopupCanvas, Border(WidgetTree, TEXT("SkillPopupBackground"), MenuPanel), 0, 0, 398, 306);
	VideoImage = WidgetTree->ConstructWidget<UImage>(UImage::StaticClass(), TEXT("ArsenalSkillVideo"));
	VideoImage->SetBrush(DevourUI::ImageBrush(TEXT("T_Lore_Backdrop"), FVector2D(398, 224)));
	VideoImage->SetVisibility(ESlateVisibility::HitTestInvisible);
	Place(PopupCanvas, VideoImage, 0, 0, 398, 224);
	PreviewCaption = MenuText(WidgetTree, TEXT("SkillPreviewMode"), TEXT("LIVE PREVIEW  /  LOOP"), 10, DevourUI::Muted);
	Place(PopupCanvas, PreviewCaption, 12, 8, 375, 20);
	SkillTitle = MenuText(WidgetTree, TEXT("SkillPreviewTitle"), TEXT(""), 17);
	Place(PopupCanvas, SkillTitle, 12, 228, 210, 29);
	SkillDescription = MenuText(WidgetTree, TEXT("SkillPreviewDescription"), TEXT(""), 11, DevourUI::Muted);
	Place(PopupCanvas, SkillDescription, 12, 263, 374, 41);
	SkillEquipButton = Button(WidgetTree, TEXT("ArsenalEquipPower"), TEXT("EQUIP"));
	SkillEquipLabel = CastChecked<UTextBlock>(SkillEquipButton->GetChildAt(0));
	SkillEquipButton->OnClicked.AddDynamic(this, &UDevourFormMenu::EquipSkill);
	Place(PopupCanvas, SkillEquipButton, 240, 227, 150, 30);
	Place(Canvas, Popup, 1140, 540, 400, 308);
	Popup->SetVisibility(ESlateVisibility::Collapsed);
	Place(Canvas, MenuText(WidgetTree, TEXT("ArsenalFooter"), TEXT("1 - 4  SELECT FORM\nR  RESET VIEW    /    TAB  CLOSE"), 11, DevourUI::Muted), 60, 842, 285, 48);
	RefreshSelection();
}

void UDevourFormMenu::NativeConstruct()
{
	Super::NativeConstruct();
	bClosed = false;
	if (Popup) Popup->SetVisibility(ESlateVisibility::Collapsed);
	if (!Turntable) { UE_LOG(LogTemp, Error, TEXT("Form menu is missing the ArsenalTurntable widget.")); return; }
	if (!Player) Player = Cast<ADevourCharacter>(GetOwningPlayerPawn());
	Preview = ADevourPosePreview::SpawnForMenu(GetWorld(), Player);
	if (Preview)
	{
		Turntable->SetPreview(Preview, DevourSkills::Form(Selected));
		Preview->Render();
	}
	// The tutorial's placed actor can remain in the map; its old capture is no longer needed.
	if (FObjectPropertyBase* Property = FindFProperty<FObjectPropertyBase>(GetClass(), TEXT("PreviewActor")))
	{
		if (AActor* Old = Cast<AActor>(Property->GetObjectPropertyValue_InContainer(this)))
		{
			TInlineComponentArray<USceneCaptureComponent2D*> Captures(Old);
			for (auto* Capture : Captures) { Capture->bCaptureEveryFrame = false; Capture->bCaptureOnMovement = false; }
		}
	}
	ActiveFormMenu = this;
	if (APlayerController* PC = GetOwningPlayer())
	{
		bPreviousCursor = PC->bShowMouseCursor;
		bOwnsInput = true;
		if (UDevourGameInstance* GI = Cast<UDevourGameInstance>(PC->GetGameInstance()))
		{
			GI->PushPause(PauseSource);
			bOwnsPause = true;
		}
		FInputModeUIOnly Mode;
		Mode.SetWidgetToFocus(TakeWidget());
		Mode.SetLockMouseToViewportBehavior(EMouseLockMode::DoNotLock);
		PC->SetInputMode(Mode);
		PC->bShowMouseCursor = true;
	}
	RefreshSelection();
}

void UDevourFormMenu::SelectForm(int32 Index)
{
	if (Index < 0 || Index >= 4) return;
	Selected = Index;
	if (Preview && Turntable) Turntable->ShowForm(DevourSkills::Form(Selected));
	RefreshSelection();
}

void UDevourFormMenu::RefreshSelection()
{
	RefreshSkillRanks();
	if (!FormTitle) return;
	const FDevourMenuPose* Settings = Turntable ? Turntable->GetPose(DevourSkills::Form(Selected)) : nullptr;
	const FLinearColor Accent = Settings ? Settings->AccentColor : DevourSkills::Color(Selected);
	FormTitle->SetText(Settings ? Settings->DisplayName : FText::FromString(FormNames[Selected]));
	if (FormDescription) FormDescription->SetText(Settings ? Settings->Description : FText::FromString(FormBodies[Selected]));
	FormTitle->SetColorAndOpacity(Accent);
	for (int32 I = 0; I < FormMarks.Num(); ++I)
	{
		if (!FormMarks[I]) continue;
		const FSlateBrush Art = bUseGameArtwork ? DevourUI::BoxBrush(I == Selected ? TEXT("T_HUD_FormCard_Active") : TEXT("T_HUD_FormCard_Inactive"), FMargin(.07f, .15f)) : FSlateBrush();
		if (Art.GetResourceObject())
		{
			FormMarks[I]->SetBrush(Art);
			FormMarks[I]->SetBrushColor(FLinearColor::White);
		}
		else FormMarks[I]->SetBrushColor(I == Selected ? Accent : FrameColors.IsValidIndex(I) ? FrameColors[I] : MenuEdge);
	}
	const bool bUnlocked = Player && Player->GetForms()->IsFormUnlocked(DevourSkills::Form(Selected));
	const bool bEquipped = Player && Player->GetForms()->GetForm() == DevourSkills::Form(Selected);
	if (FormEquipButton) FormEquipButton->SetIsEnabled(bUnlocked && !bEquipped);
	if (FormStatus) FormStatus->SetText(FText::FromString(!Player ? TEXT("INSPECTION PREVIEW") : bEquipped ? TEXT("EQUIPPED") : bUnlocked ? TEXT("UNLOCKED") : TEXT("LOCKED  /  DEVOUR A MATCHING ELITE")));
}

FString UDevourFormMenu::SkillRankText(int32 Index, bool bIncludeStatus) const
{
	const UDevourProgressionComponent* Progression = Player ? Player->FindComponentByClass<UDevourProgressionComponent>() : nullptr;
	const int32 MaxRank = Progression ? Progression->GetMaxRank() : GetDefault<UDevourProgressionComponent>()->GetMaxRank();
	if (!Player) return FString::Printf(TEXT("RANK -- / %d"), MaxRank);
	const int32 Rank = Progression ? Progression->GetRankForAberration(DevourSkills::Power(Index)) : 0;
	if (!bIncludeStatus) return FString::Printf(TEXT("RANK %d/%d"), Rank, MaxRank);
	const bool bUnlocked = Player->GetAberrations()->IsAberrationUnlocked(DevourSkills::Power(Index));
	return FString::Printf(TEXT("%sRANK %d / %d%s"), bUnlocked ? TEXT("") : TEXT("LOCKED  |  "), Rank, MaxRank,
		bUnlocked && MaxRank > 0 && Rank >= MaxRank ? TEXT("  |  MAX") : TEXT(""));
}

void UDevourFormMenu::RefreshSkillRanks()
{
	if (!WidgetTree) return;
	for (int32 I = 0; I < SkillChoices.Num(); ++I)
	{
		const FString Rank = SkillRankText(I);
		// Reuse the saved Designer labels so custom row positions and sizes survive.
		if (UTextBlock* Label = Cast<UTextBlock>(WidgetTree->FindWidget(*FString::Printf(TEXT("ArsenalSkill%dSubtitle"), I))))
		{
			Label->SetText(FText::FromString(Rank));
			FSlateFontInfo Font = Label->GetFont();
			Font.Size = FMath::Max(Font.Size, 14.f);
			Label->SetFont(Font);
			DevourUI::UseStoryFont(Label);
			Label->SetAutoWrapText(false);
			const bool bUnlocked = Player && Player->GetAberrations()->IsAberrationUnlocked(DevourSkills::Power(I));
			Label->SetColorAndOpacity(bUnlocked ? FLinearColor(1.f, .76f, .36f) : DevourUI::Muted);
		}
		if (SkillChoices[I]) DevourUI::SetTooltipText(SkillChoices[I], FText::FromString(FString::Printf(
			TEXT("%s\n%s\nDevour matching %s elites to increase this skill's rank."), DevourSkills::Name(I), *Rank, FormNames[I])));
		if (bUseGameArtwork && SkillChoices[I])
		{
			const bool bUnlocked = Player && Player->GetAberrations()->IsAberrationUnlocked(DevourSkills::Power(I));
			const bool bEquipped = Player && Player->GetAberrations()->GetEquipped() == DevourSkills::Power(I);
			const TCHAR* NormalArt = TEXT("T_HUD_AbilityCard_Normal");
			if (Player && !bUnlocked) NormalArt = TEXT("T_HUD_AbilityCard_Locked");
			else if (bEquipped) NormalArt = TEXT("T_HUD_AbilityCard_Equipped");
			const FSlateBrush Normal = DevourUI::BoxBrush(NormalArt, FMargin(.07f, .15f));
			const FSlateBrush Hover = DevourUI::BoxBrush(TEXT("T_HUD_AbilityCard_Equipped"), FMargin(.07f, .15f));
			if (Normal.GetResourceObject() && Hover.GetResourceObject())
			{
				FButtonStyle Style = SkillChoices[I]->GetStyle();
				Style.SetNormal(Normal).SetHovered(Hover).SetPressed(Hover).SetDisabled(Normal);
				SkillChoices[I]->SetStyle(Style);
			}
		}
	}
}

void UDevourFormMenu::ResetView() { SelectForm(Selected); }

void UDevourFormMenu::EquipForm()
{
	if (Player) Player->GetForms()->SetForm(DevourSkills::Form(Selected));
	RefreshSelection();
}

void UDevourFormMenu::EquipSkill()
{
	if (Player && Hovered != INDEX_NONE)
	{
		Player->GetAberrations()->Equip(DevourSkills::Power(Hovered));
		if (SkillEquipLabel) SkillEquipLabel->SetText(FText::FromString(Player->GetAberrations()->GetEquipped() == DevourSkills::Power(Hovered) ? TEXT("EQUIPPED") : TEXT("LOCKED")));
		RefreshSkillRanks();
	}
}

void UDevourFormMenu::PreviewSkill(int32 Index)
{
	if (bClosed || !Popup || Index == Hovered || Index < INDEX_NONE || Index >= 4) return;
	if (Demo) { Demo->Stop(); Demo = nullptr; }
	if (Video) { Video->OnMediaOpened.RemoveAll(this); Video->OnMediaOpenFailed.RemoveAll(this); Video->Close(); Video = nullptr; }
	VideoTexture = nullptr;
	Hovered = Index;
	Popup->SetVisibility(Index == INDEX_NONE ? ESlateVisibility::Collapsed : ESlateVisibility::Visible);
	if (Index == INDEX_NONE) return;
	if (SkillTitle)
	{
		SkillTitle->SetText(FText::FromString(FString::Printf(TEXT("%s  %s"), DevourSkills::Name(Index), *SkillRankText(Index, false))));
		SkillTitle->SetColorAndOpacity(DevourSkills::Color(Index));
	}
	const TCHAR* Details[] = { TEXT("Empowers swings with greater reach and damage."), TEXT("Dash forward, then gain attack speed and lifesteal."), TEXT("Slam the ground and crush everything in front of you."), TEXT("Push nearby enemies away with a radial shockwave.") };
	if (SkillDescription) SkillDescription->SetText(FText::FromString(Details[Index]));
	const bool bUnlocked = Player && Player->GetAberrations()->IsAberrationUnlocked(DevourSkills::Power(Index));
	if (SkillEquipButton) SkillEquipButton->SetIsEnabled(bUnlocked);
	if (SkillEquipLabel) SkillEquipLabel->SetText(FText::FromString(!Player ? TEXT("PREVIEW") : !bUnlocked ? TEXT("LOCKED") : Player->GetAberrations()->GetEquipped() == DevourSkills::Power(Index) ? TEXT("EQUIPPED") : TEXT("EQUIP")));
	// Designer labels are optional. A removed image also means there is nothing to render into.
	if (!VideoImage)
	{
		if (PreviewCaption) PreviewCaption->SetText(FText::FromString(TEXT("PREVIEW UNAVAILABLE")));
		return;
	}
	const FString Path = FPaths::ConvertRelativePathToFull(FPaths::ProjectContentDir() / TEXT("Movies/SkillPreviews") / (FString(DevourSkills::Name(Index)) + TEXT(".mp4")));
	if (IFileManager::Get().FileExists(*Path))
	{
		Video = NewObject<UMediaPlayer>(this);
		Video->PlayOnOpen = false;
		Video->SetLooping(true);
		Video->OnMediaOpened.AddDynamic(this, &UDevourFormMenu::VideoOpened);
		Video->OnMediaOpenFailed.AddDynamic(this, &UDevourFormMenu::VideoFailed);
		VideoTexture = NewObject<UMediaTexture>(this);
		VideoTexture->AutoClear = true;
		VideoTexture->SetMediaPlayer(Video);
		VideoTexture->UpdateResource();
		if (PreviewCaption) PreviewCaption->SetText(FText::FromString(TEXT("VIDEO PREVIEW  /  LOADING")));
		if (Video->OpenFile(Path)) return;
	}
	StartLivePreview();
}

void UDevourFormMenu::VideoOpened(FString Url)
{
	if (bClosed || Hovered == INDEX_NONE || !Video || !VideoImage || Url != Video->GetUrl()) return;
	VideoImage->SetBrushResourceObject(VideoTexture);
	Video->Play();
	if (PreviewCaption) PreviewCaption->SetText(FText::FromString(TEXT("VIDEO PREVIEW  /  LOOP")));
}

void UDevourFormMenu::VideoFailed(FString Url)
{
	if (!bClosed && Hovered != INDEX_NONE && Video) StartLivePreview();
}

void UDevourFormMenu::StartLivePreview()
{
	if (bClosed || Hovered == INDEX_NONE || !VideoImage) return;
	if (Demo) { Demo->Stop(); Demo = nullptr; }
	if (Video) { Video->OnMediaOpened.RemoveAll(this); Video->OnMediaOpenFailed.RemoveAll(this); Video->Close(); Video = nullptr; }
	Demo = NewObject<UDevourSkillPreview>(this);
	if (Demo->Start(Hovered))
	{
		VideoImage->SetBrushFromTexture(Demo->GetPicture());
		if (PreviewCaption) PreviewCaption->SetText(FText::FromString(TEXT("LIVE PREVIEW  /  LOOP")));
	}
	else
	{
		Demo->Stop();
		Demo = nullptr;
		if (PreviewCaption) PreviewCaption->SetText(FText::FromString(TEXT("PREVIEW UNAVAILABLE")));
	}
}

void UDevourFormMenu::NativeTick(const FGeometry& Geometry, float DeltaSeconds)
{
	Super::NativeTick(Geometry, DeltaSeconds);
	if (bClosed) return;
	int32 Candidate = INDEX_NONE;
	for (int32 I = 0; I < SkillChoices.Num(); ++I)
	{
		if (SkillChoices[I] && SkillChoices[I]->IsHovered()) { Candidate = I; break; }
	}
	if (Candidate == INDEX_NONE)
		for (int32 I = 0; I < SkillChoices.Num(); ++I) if (SkillChoices[I] && SkillChoices[I]->HasKeyboardFocus()) { Candidate = I; break; }
	if (Candidate == INDEX_NONE && Popup && Popup->IsHovered()) Candidate = Hovered;
	if (Candidate != PendingHover) { PendingHover = Candidate; HoverAge = 0; }
	HoverAge += DeltaSeconds;
	if (HoverAge > .18f) PreviewSkill(Candidate != INDEX_NONE ? Candidate : Pinned);
	if (Demo) Demo->Advance(DeltaSeconds);
}

FReply UDevourFormMenu::NativeOnPreviewKeyDown(const FGeometry& Geometry, const FKeyEvent& Event)
{
	const FKey Key = Event.GetKey();
	if (Key == EKeys::Escape || Key == EKeys::Tab) { CloseMenu(); return FReply::Handled(); }
	if (Key == EKeys::R) { ResetView(); return FReply::Handled(); }
	const FKey Keys[] = { EKeys::One, EKeys::Two, EKeys::Three, EKeys::Four };
	for (int32 I = 0; I < 4; ++I) if (Key == Keys[I]) { SelectForm(I); return FReply::Handled(); }
	if (Key == EKeys::Left || Key == EKeys::Right)
	{
		SelectForm((Selected + (Key == EKeys::Left ? 3 : 1)) % 4);
		return FReply::Handled();
	}
	return Super::NativeOnPreviewKeyDown(Geometry, Event);
}

void UDevourFormMenu::CloseMenu()
{
	if (bClosed) return;
	bClosed = true;
	ReleasePreview();
	RestoreInput();
	if (ActiveFormMenu.Get() == this) ActiveFormMenu.Reset();
	RemoveFromParent();
}

void UDevourFormMenu::ReleasePreview()
{
	if (Demo) { Demo->Stop(); Demo = nullptr; }
	if (Video) { Video->OnMediaOpened.RemoveAll(this); Video->OnMediaOpenFailed.RemoveAll(this); Video->Close(); Video = nullptr; }
	if (Preview) { Preview->Destroy(); Preview = nullptr; }
}

void UDevourFormMenu::RestoreInput()
{
	if (!bOwnsInput) return;
	bOwnsInput = false;
	if (Turntable && Turntable->IsDragging() && FSlateApplication::IsInitialized()) FSlateApplication::Get().ReleaseAllPointerCapture();
	if (GetWorld() && !GetWorld()->bIsTearingDown)
	{
		if (APlayerController* PC = GetOwningPlayer())
		{
			if (bOwnsPause)
			{
				if (UDevourGameInstance* GI = Cast<UDevourGameInstance>(PC->GetGameInstance())) GI->PopPause(PauseSource);
				bOwnsPause = false;
			}
			PC->SetInputMode(FInputModeGameOnly());
			PC->bShowMouseCursor = bPreviousCursor;
		}
	}
}

void UDevourFormMenu::NativeDestruct()
{
	ReleasePreview();
	if (ActiveFormMenu.Get() == this) ActiveFormMenu.Reset();
	RestoreInput();
	Super::NativeDestruct();
}
