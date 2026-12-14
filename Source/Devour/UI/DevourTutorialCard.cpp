#include "DevourTutorialCard.h"
#include "DevourUIStyle.h"
#include "DevourPosePreview.h"
#include "DevourSkillInfo.h"
#include "DevourCharacter.h"
#include "Combat/DevourHealthComponent.h"
#include "Combat/DevourProgressionComponent.h"
#include "Components/Button.h"
#include "Components/ButtonSlot.h"
#include "Components/ProgressBar.h"
#include "Engine/Texture2D.h"
#include "Audio/DevourAudio.h"
#include "Blueprint/WidgetTree.h"
#include "Brushes/SlateColorBrush.h"
#include "Components/Border.h"
#include "Components/HorizontalBox.h"
#include "Components/HorizontalBoxSlot.h"
#include "Components/Image.h"
#include "Components/Overlay.h"
#include "Components/OverlaySlot.h"
#include "Components/SizeBox.h"
#include "Components/TextBlock.h"
#include "Components/VerticalBox.h"
#include "Components/VerticalBoxSlot.h"
#include "Core/DevourGameInstance.h"
#include "Engine/World.h"
#include "GameFramework/PlayerController.h"
#include "Kismet/GameplayStatics.h"
#include "MediaPlayer.h"
#include "MediaTexture.h"
#include "Misc/Paths.h"
#include "HAL/PlatformFileManager.h"

namespace
{
	const FName TutorialPauseSource(TEXT("TutorialCard"));
	const FLinearColor TutorialBone(0.91f, 0.87f, 0.76f);
	const FLinearColor TutorialMuted(0.52f, 0.50f, 0.46f);
	const FLinearColor TutorialPanel(0.025f, 0.021f, 0.020f, 0.97f);
	const FLinearColor TutorialEdge(0.30f, 0.26f, 0.21f, 1.0f);

	// the video area is 16:9, the posed character stands in a tall one
	constexpr float VideoWidth = 560.0f;
	constexpr float VideoHeight = 315.0f;
	constexpr float PoseWidth = 480.0f;
	constexpr float PoseHeight = PoseWidth * ADevourPosePreview::Height / ADevourPosePreview::Width;

	TWeakObjectPtr<UDevourTutorialCard> ActiveTutorial;

	UTextBlock* MakeTutorialText(UWidgetTree* Tree, FName Name, int32 Size, const FLinearColor& Color, ETextJustify::Type Justify = ETextJustify::Left)
	{
		UTextBlock* Label = Tree->ConstructWidget<UTextBlock>(UTextBlock::StaticClass(), Name);
		FSlateFontInfo Font = Label->GetFont();
		Font.Size = Size;
		Label->SetFont(Font);
		Label->SetColorAndOpacity(FSlateColor(Color));
		Label->SetJustification(Justify);
		Label->SetAutoWrapText(true);
		return Label;
	}

	FName OrderFileName(EDevourForm Order)
	{
		switch (Order)
		{
		case EDevourForm::Executioner: return TEXT("Executioner");
		case EDevourForm::Beast:       return TEXT("Beast");
		case EDevourForm::Mauler:      return TEXT("Mauler");
		case EDevourForm::Bulwark:     return TEXT("Bulwark");
		default:                       return NAME_None;
		}
	}
}

#define LOCTEXT_NAMESPACE "DevourTutorialCard"

bool UDevourTutorialCard::GetContent(EDevourForm Order, FContent& Out)
{
	const FText Kicker = LOCTEXT("Kicker", "NEW POWER");
	switch (Order)
	{
	case EDevourForm::Executioner:
		Out.Kicker = Kicker;
		Out.Power = LOCTEXT("CleavePower", "Cleave");
		Out.OrderName = LOCTEXT("ExecOrder", "Taken from the Executioner. Press [1] to switch to this form.");
		Out.Body = LOCTEXT("CleaveBody", "Wide, heavy slashes. For a few seconds your swings reach much farther and hit much harder, striking every enemy in front of you.");
		Out.Controls = LOCTEXT("CleaveControls", "RMB: use the power.");
		return true;
	case EDevourForm::Beast:
		Out.Kicker = Kicker;
		Out.Power = LOCTEXT("FeastPower", "Feast");
		Out.OrderName = LOCTEXT("BeastOrder", "Taken from the Beast. Press [2] to switch to this form.");
		Out.Body = LOCTEXT("FeastBody", "Dash forward, attack faster, and lifesteal from every hit for a few seconds.");
		Out.Controls = LOCTEXT("FeastControls", "RMB: use the power.");
		return true;
	case EDevourForm::Mauler:
		Out.Kicker = Kicker;
		Out.Power = LOCTEXT("QuakePower", "Quake");
		Out.OrderName = LOCTEXT("MaulerOrder", "Taken from the Mauler. Press [3] to switch to this form.");
		Out.Body = LOCTEXT("QuakeBody", "A heavy ground slam. After a brief windup, everything in the strip in front of you is crushed.");
		Out.Controls = LOCTEXT("QuakeControls", "RMB: use the power.");
		return true;
	case EDevourForm::Bulwark:
		Out.Kicker = Kicker;
		Out.Power = LOCTEXT("CarapacePower", "Carapace");
		Out.OrderName = LOCTEXT("BulwarkOrder", "Taken from the Bulwark. Press [4] to switch to this form.");
		Out.Body = LOCTEXT("CarapaceBody", "A shockwave that hurts and knocks back everything around you.");
		Out.Controls = LOCTEXT("CarapaceControls", "RMB: use the power.");
		return true;
	default:
		return false;
	}
}

#undef LOCTEXT_NAMESPACE

FString UDevourTutorialCard::GetVideoPath(EDevourForm Order)
{
	const FName Name = OrderFileName(Order);
	if (Name.IsNone())
	{
		return FString();
	}
	return FPaths::ConvertRelativePathToFull(FPaths::ProjectContentDir() / TEXT("Movies/Tutorial") / (Name.ToString() + TEXT(".mp4")));
}

UDevourTutorialCard* UDevourTutorialCard::Show(const UObject* WorldContext, EDevourForm Order)
{
	FContent Unused;
	APlayerController* PC = UGameplayStatics::GetPlayerController(WorldContext, 0);
	if (!PC || !PC->IsLocalController() || !GetContent(Order, Unused) || ActiveTutorial.IsValid())
	{
		return nullptr;
	}

	UDevourTutorialCard* Card = CreateWidget<UDevourTutorialCard>(PC, UDevourTutorialCard::StaticClass());
	Card->Player = Cast<ADevourCharacter>(PC->GetPawn());
	Card->Setup(Order);
	return Present(PC, Card);
}

UDevourTutorialCard* UDevourTutorialCard::ShowSkills(const UObject* WorldContext)
{
	APlayerController* PC = UGameplayStatics::GetPlayerController(WorldContext, 0);
	ADevourCharacter* Pawn = PC ? Cast<ADevourCharacter>(PC->GetPawn()) : nullptr;
	const UDevourGameInstance* GI = PC ? Cast<UDevourGameInstance>(PC->GetGameInstance()) : nullptr;
	// a lore card, the pause menu or the death screen already owns the screen
	if (!Pawn || !PC->IsLocalController() || !GI || GI->IsPauseHeld() || ActiveTutorial.IsValid() || Pawn->GetHealth()->IsDead())
	{
		return nullptr;
	}

	UDevourTutorialCard* Card = CreateWidget<UDevourTutorialCard>(PC, UDevourTutorialCard::StaticClass());
	Card->SetupSkills(Pawn);
	return Present(PC, Card);
}

UDevourTutorialCard* UDevourTutorialCard::Present(APlayerController* PC, UDevourTutorialCard* Card)
{
	Card->AddToViewport(60);
	ActiveTutorial = Card;

	if (UDevourGameInstance* GI = Cast<UDevourGameInstance>(PC->GetGameInstance()))
	{
		GI->PushPause(TutorialPauseSource);
	}
	FInputModeUIOnly Mode;
	Mode.SetWidgetToFocus(Card->TakeWidget());
	PC->SetInputMode(Mode);
	PC->bShowMouseCursor = true;
	return Card;
}

void UDevourTutorialCard::Setup(EDevourForm InOrder)
{
	Order = InOrder;
	Selected = FMath::Max(DevourSkills::IndexOf(Order), 0);
	SetIsFocusable(true);
	DevourAudio::Play2D(this, DevourAudio::ESound::UiLoreOpen);
}

void UDevourTutorialCard::SetupSkills(ADevourCharacter* InPlayer)
{
	bSkills = true;
	Player = InPlayer;
	// start on what is equipped, else the first one learned
	int32 Start = INDEX_NONE;
	for (int32 Index = 0; InPlayer && Index < DevourSkills::Num; ++Index)
	{
		const DevourSkills::FState State = DevourSkills::Read(InPlayer->GetAberrations(), Index);
		if (State.bEquipped)
		{
			Start = Index;
			break;
		}
		if (State.bUnlocked && Start == INDEX_NONE)
		{
			Start = Index;
		}
	}
	Setup(DevourSkills::Form(FMath::Max(Start, 0)));
}

void UDevourTutorialCard::Select(int32 Index)
{
	if (!bSkills || Index < 0 || Index >= DevourSkills::Num)
	{
		return;
	}
	if (Index != Selected)
	{
		DevourAudio::Play2D(this, DevourAudio::ESound::UiClick);
	}
	Selected = Index;
	Order = DevourSkills::Form(Index);
	Refresh();
}

void UDevourTutorialCard::Refresh()
{
	FContent Content;
	if (!PowerText || !GetContent(Order, Content))
	{
		return;
	}

	KickerText->SetText(bSkills ? NSLOCTEXT("DevourTutorialCard", "SkillsKicker", "SKILLS") : Content.Kicker);
	PowerText->SetText(Content.Power);
	OrderText->SetText(Content.OrderName);
	BodyText->SetText(Content.Body);
	ControlsText->SetText(Content.Controls);
	if (bSkills)
	{
		RefreshSkill();
	}
	ShowPose();
}

void UDevourTutorialCard::RefreshSkill()
{
	const UDevourAberrationComponent* Aberrations = Player ? Player->GetAberrations() : nullptr;
	const DevourSkills::FState State = DevourSkills::Read(Aberrations, Selected);
	const FLinearColor Color = DevourSkills::Color(Selected);

	// "taken from" would be a lie for one you don't have yet
	if (!State.bUnlocked)
	{
		const UDevourFormComponent* Forms = Player ? Player->GetForms() : nullptr;
		const FDevourFormData* Data = Forms ? Forms->Forms.Find(Order) : nullptr;
		OrderText->SetText(FText::Format(NSLOCTEXT("DevourTutorialCard", "NotTaken", "Devour an elite {0} to take this power."),
			Data ? Data->DisplayName : FText::GetEmpty()));
	}

	PowerText->SetColorAndOpacity(FSlateColor(State.bUnlocked ? Color : TutorialMuted));
	StateText->SetText(FText::FromString(State.Status));
	StateText->SetColorAndOpacity(FSlateColor(State.bActive || State.bChanneling || State.bEquipped ? Color : TutorialMuted));

	const FDevourAberrationData* Data = Aberrations ? Aberrations->Aberrations.Find(DevourSkills::Power(Selected)) : nullptr;
	const float Cooldown = Data ? FMath::Max(Data->Cooldown, 0.01f) : 1.0f;
	CooldownBar->SetFillColorAndOpacity(Color);
	CooldownBar->SetPercent(State.Remaining > 0 ? FMath::Clamp(1.0f - State.Remaining / Cooldown, 0.0f, 1.0f) : (State.bEquipped ? 1.0f : 0.0f));

	DevourSkills::FillPips(WidgetTree, RankRow, Selected, Player ? Player->FindComponentByClass<UDevourProgressionComponent>() : nullptr);

	for (int32 Index = 0; Index < TabFrames.Num(); ++Index)
	{
		const bool bPicked = Index == Selected;
		const FSlateBrush Art = DevourUI::BoxBrush(bPicked ? TEXT("T_HUD_AbilityCard_Equipped") : TEXT("T_HUD_AbilityCard_Normal"), FMargin(0.075f, 0.17f));
		if (Art.DrawAs == ESlateBrushDrawType::Box)
		{
			TabFrames[Index]->SetBrush(Art);
			TabFrames[Index]->SetBrushColor(bPicked ? FLinearColor::White : FLinearColor(0.6f, 0.6f, 0.6f));
		}
		else
		{
			TabFrames[Index]->SetBrushColor(bPicked ? TutorialEdge : TutorialPanel);
		}
	}
}

void UDevourTutorialCard::ShowPose()
{
	if (!PoseImage || bHasVideo)
	{
		return;
	}
	if (!Preview && Player)
	{
		Preview = ADevourPosePreview::Spawn(Player);
	}
	if (!Preview)
	{
		return;
	}

	Preview->Pose(Order);
	if (UTexture2D* Picture = Preview->Capture())
	{
		PoseImage->SetBrushFromTexture(Picture);
		PoseImage->SetDesiredSizeOverride(FVector2D(PoseWidth, PoseHeight));
		PoseImage->SetVisibility(ESlateVisibility::HitTestInvisible);
		Placeholder->SetVisibility(ESlateVisibility::Collapsed);
		ShotsLeft = 3;
	}
}

UWidget* UDevourTutorialCard::MakeTabs()
{
	UHorizontalBox* Tabs = WidgetTree->ConstructWidget<UHorizontalBox>(UHorizontalBox::StaticClass(), TEXT("SkillTabs"));
	FSlateBrush Nothing;
	Nothing.DrawAs = ESlateBrushDrawType::NoDrawType;
	for (int32 Index = 0; Index < DevourSkills::Num; ++Index)
	{
		UButton* Button = WidgetTree->ConstructWidget<UButton>(UButton::StaticClass(), *FString::Printf(TEXT("SkillTab%d"), Index));
		FButtonStyle Style;
		Style.SetNormal(Nothing).SetHovered(Nothing).SetPressed(Nothing).SetDisabled(Nothing);
		Style.SetNormalPadding(FMargin(0)).SetPressedPadding(FMargin(0));
		Button->SetStyle(Style);

		UBorder* Frame = WidgetTree->ConstructWidget<UBorder>();
		Frame->SetBrush(FSlateColorBrush(FLinearColor::White));
		Frame->SetPadding(FMargin(16.0f, 14.0f));
		TabFrames.Add(Frame);
		if (UButtonSlot* Content = Cast<UButtonSlot>(Button->AddChild(Frame)))
		{
			Content->SetPadding(FMargin(0));
			Content->SetHorizontalAlignment(HAlign_Fill);
			Content->SetVerticalAlignment(VAlign_Fill);
		}

		UHorizontalBox* Line = WidgetTree->ConstructWidget<UHorizontalBox>();
		Frame->SetContent(Line);
		const DevourSkills::FSigil Art = DevourSkills::Sigil(WidgetTree, TEXT("Tab"), Index, 48);
		DevourSkills::ShowSigil(Art, DevourSkills::Read(Player ? Player->GetAberrations() : nullptr, Index),
			0.0f);
		USizeBox* ArtBox = WidgetTree->ConstructWidget<USizeBox>();
		ArtBox->SetWidthOverride(48.0f);
		ArtBox->SetHeightOverride(48.0f);
		ArtBox->AddChild(Art.Stack);
		UHorizontalBoxSlot* ArtSlot = Line->AddChildToHorizontalBox(ArtBox);
		ArtSlot->SetPadding(FMargin(0, 0, 10, 0));
		ArtSlot->SetVerticalAlignment(VAlign_Center);

		UVerticalBox* Titles = WidgetTree->ConstructWidget<UVerticalBox>();
		UHorizontalBoxSlot* TitleSlot = Line->AddChildToHorizontalBox(Titles);
		TitleSlot->SetSize(FSlateChildSize(ESlateSizeRule::Fill));
		TitleSlot->SetVerticalAlignment(VAlign_Center);
		UTextBlock* Name = MakeTutorialText(WidgetTree, NAME_None, 18, TutorialBone);
		Name->SetText(FText::FromString(DevourSkills::Name(Index)));
		Titles->AddChildToVerticalBox(Name);
		UTextBlock* Short = MakeTutorialText(WidgetTree, NAME_None, 11, TutorialMuted);
		Short->SetText(FText::FromString(DevourSkills::ShortDescription(Index)));
		Titles->AddChildToVerticalBox(Short);

		UHorizontalBoxSlot* TabSlot = Tabs->AddChildToHorizontalBox(Button);
		TabSlot->SetSize(FSlateChildSize(ESlateSizeRule::Fill));
		TabSlot->SetPadding(FMargin(4.0f, 0.0f));

		switch (Index)
		{
		case 0: Button->OnClicked.AddDynamic(this, &UDevourTutorialCard::HandleTab0); break;
		case 1: Button->OnClicked.AddDynamic(this, &UDevourTutorialCard::HandleTab1); break;
		case 2: Button->OnClicked.AddDynamic(this, &UDevourTutorialCard::HandleTab2); break;
		default: Button->OnClicked.AddDynamic(this, &UDevourTutorialCard::HandleTab3); break;
		}
	}
	return Tabs;
}

TSharedRef<SWidget> UDevourTutorialCard::RebuildWidget()
{
	FContent Content;
	if (WidgetTree && !WidgetTree->RootWidget && GetContent(Order, Content))
	{
		// dims the screen behind the card
		Backdrop = WidgetTree->ConstructWidget<UBorder>(UBorder::StaticClass(), TEXT("Backdrop"));
		Backdrop->SetBrush(FSlateColorBrush(FLinearColor::White));
		Backdrop->SetBrushColor(FLinearColor(0.0f, 0.0f, 0.0f, 0.0f));
		Backdrop->SetHorizontalAlignment(HAlign_Center);
		Backdrop->SetVerticalAlignment(VAlign_Center);
		WidgetTree->RootWidget = Backdrop;

		// the framed art, or without it a thin lighter border around a dark card
		const FSlateBrush FrameArt = DevourUI::BoxBrush(TEXT("T_Popup_Tutorial_Frame"), FMargin(0.11f, 0.21f));
		const bool bArtFrame = FrameArt.DrawAs == ESlateBrushDrawType::Box;

		UBorder* Edge = WidgetTree->ConstructWidget<UBorder>(UBorder::StaticClass(), TEXT("Edge"));
		Edge->SetBrush(FSlateColorBrush(FLinearColor::White));
		Edge->SetBrushColor(bArtFrame ? FLinearColor::Transparent : TutorialEdge);
		Edge->SetPadding(FMargin(bArtFrame ? 0.0f : 2.0f));
		// a fixed width, or the body text never wraps and the card spans the whole screen
		USizeBox* CardWidth = WidgetTree->ConstructWidget<USizeBox>();
		CardWidth->SetWidthOverride(1200.0f);
		CardWidth->SetContent(Edge);
		Backdrop->SetContent(CardWidth);

		UBorder* Panel = WidgetTree->ConstructWidget<UBorder>(UBorder::StaticClass(), TEXT("Panel"));
		Panel->SetBrush(bArtFrame ? FrameArt : FSlateBrush(FSlateColorBrush(FLinearColor::White)));
		Panel->SetBrushColor(bArtFrame ? FLinearColor::White : TutorialPanel);
		Panel->SetPadding(bArtFrame ? FMargin(72.0f, 64.0f) : FMargin(28.0f));
		Edge->SetContent(Panel);

		UVerticalBox* Page = WidgetTree->ConstructWidget<UVerticalBox>();
		Panel->SetContent(Page);
		if (bSkills)
		{
			Page->AddChildToVerticalBox(MakeTabs())->SetPadding(FMargin(0, 0, 0, 24));
		}
		UHorizontalBox* Row = WidgetTree->ConstructWidget<UHorizontalBox>();
		Page->AddChildToVerticalBox(Row);

		// left: the posed character, or the video when there is a clip
		PreviewBox = WidgetTree->ConstructWidget<USizeBox>();
		PreviewBox->SetWidthOverride(PoseWidth);
		PreviewBox->SetHeightOverride(PoseHeight);
		UHorizontalBoxSlot* VideoSlot = Row->AddChildToHorizontalBox(PreviewBox);
		VideoSlot->SetVerticalAlignment(VAlign_Center);

		UOverlay* VideoStack = WidgetTree->ConstructWidget<UOverlay>();
		PreviewBox->SetContent(VideoStack);

		UBorder* VideoFrame = WidgetTree->ConstructWidget<UBorder>(UBorder::StaticClass(), TEXT("VideoFrame"));
		VideoFrame->SetBrush(FSlateColorBrush(FLinearColor::White));
		VideoFrame->SetBrushColor(FLinearColor(0.0f, 0.0f, 0.0f, 1.0f));
		VideoStack->AddChildToOverlay(VideoFrame);

		VideoImage = WidgetTree->ConstructWidget<UImage>(UImage::StaticClass(), TEXT("Video"));
		VideoImage->SetColorAndOpacity(FLinearColor::White);
		VideoImage->SetVisibility(ESlateVisibility::Collapsed);
		VideoStack->AddChildToOverlay(VideoImage);

		PoseImage = WidgetTree->ConstructWidget<UImage>(UImage::StaticClass(), TEXT("Pose"));
		PoseImage->SetVisibility(ESlateVisibility::Collapsed);
		VideoStack->AddChildToOverlay(PoseImage);

		Placeholder = MakeTutorialText(WidgetTree, TEXT("Placeholder"), 16, TutorialMuted, ETextJustify::Center);
		Placeholder->SetText(NSLOCTEXT("DevourTutorialCard", "NoVideo", "Preview unavailable"));
		UOverlaySlot* PlaceholderSlot = VideoStack->AddChildToOverlay(Placeholder);
		PlaceholderSlot->SetHorizontalAlignment(HAlign_Center);
		PlaceholderSlot->SetVerticalAlignment(VAlign_Center);

		// right: the explanation
		UVerticalBox* Column = WidgetTree->ConstructWidget<UVerticalBox>();
		UHorizontalBoxSlot* ColumnSlot = Row->AddChildToHorizontalBox(Column);
		ColumnSlot->SetPadding(FMargin(32.0f, 0.0f, 0.0f, 0.0f));
		ColumnSlot->SetSize(FSlateChildSize(ESlateSizeRule::Fill));
		ColumnSlot->SetVerticalAlignment(VAlign_Center);

		KickerText = MakeTutorialText(WidgetTree, TEXT("Kicker"), 14, TutorialMuted);
		DevourUI::UseStoryFont(KickerText);
		Column->AddChildToVerticalBox(KickerText);

		PowerText = MakeTutorialText(WidgetTree, TEXT("Power"), 52, TutorialBone);
		DevourUI::UseStoryFont(PowerText);
		Column->AddChildToVerticalBox(PowerText)->SetPadding(FMargin(0.0f, 4.0f, 0.0f, 0.0f));

		if (bSkills)
		{
			RankRow = WidgetTree->ConstructWidget<UHorizontalBox>(UHorizontalBox::StaticClass(), TEXT("SkillRank"));
			Column->AddChildToVerticalBox(RankRow)->SetPadding(FMargin(0.0f, 4.0f, 0.0f, 8.0f));
		}

		OrderText = MakeTutorialText(WidgetTree, TEXT("OrderName"), 16, TutorialMuted);
		DevourUI::UseStoryFont(OrderText);
		Column->AddChildToVerticalBox(OrderText)->SetPadding(FMargin(0.0f, 2.0f, 0.0f, 0.0f));

		BodyText = MakeTutorialText(WidgetTree, TEXT("Body"), 20, TutorialBone);
		DevourUI::UseStoryFont(BodyText);
		Column->AddChildToVerticalBox(BodyText)->SetPadding(FMargin(0.0f, 22.0f, 0.0f, 0.0f));

		ControlsText = MakeTutorialText(WidgetTree, TEXT("Controls"), 16, FLinearColor(0.85f, 0.36f, 0.18f));
		Column->AddChildToVerticalBox(ControlsText)->SetPadding(FMargin(0.0f, 22.0f, 0.0f, 0.0f));

		if (bSkills)
		{
			StateText = MakeTutorialText(WidgetTree, TEXT("SkillState"), 16, TutorialMuted);
			Column->AddChildToVerticalBox(StateText)->SetPadding(FMargin(0.0f, 28.0f, 0.0f, 8.0f));

			CooldownBar = WidgetTree->ConstructWidget<UProgressBar>(UProgressBar::StaticClass(), TEXT("SkillCooldown"));
			CooldownBar->SetWidgetStyle(FProgressBarStyle()
				.SetBackgroundImage(FSlateColorBrush(FLinearColor(0.09f, 0.075f, 0.065f)))
				.SetFillImage(FSlateColorBrush(FLinearColor::White)));
			USizeBox* BarBox = WidgetTree->ConstructWidget<USizeBox>();
			BarBox->SetHeightOverride(6.0f);
			BarBox->AddChild(CooldownBar);
			Column->AddChildToVerticalBox(BarBox);
		}

		HintText = MakeTutorialText(WidgetTree, TEXT("Hint"), 14, TutorialMuted);
		HintText->SetText(bSkills
			? NSLOCTEXT("DevourTutorialCard", "SkillsHint", "1-4 or arrows to choose  |  Tab or Esc to close")
			: NSLOCTEXT("DevourTutorialCard", "Continue", "Press any key to continue"));
		HintText->SetRenderOpacity(0.0f);
		Column->AddChildToVerticalBox(HintText)->SetPadding(FMargin(0.0f, 28.0f, 0.0f, 0.0f));

		SetRenderOpacity(0.0f);
	}

	DevourUI::ApplyGameFont(WidgetTree);
	TSharedRef<SWidget> Result = Super::RebuildWidget();
	// the skills screen is about the weapon, so it always poses
	if (!bSkills)
	{
		StartVideo();
	}
	Refresh();
	return Result;
}

void UDevourTutorialCard::StartVideo()
{
	if (!VideoImage || bHasVideo)
	{
		return;
	}
	const FString Path = GetVideoPath(Order);
	if (Path.IsEmpty() || !FPlatformFileManager::Get().GetPlatformFile().FileExists(*Path))
	{
		UE_LOG(LogTemp, Display, TEXT("Tutorial card: no clip at %s, showing the placeholder"), *Path);
		return;
	}

	VideoPlayer = NewObject<UMediaPlayer>(this);
	VideoPlayer->PlayOnOpen = true;
	VideoPlayer->SetLooping(true);
	VideoTexture = NewObject<UMediaTexture>(this);
	VideoTexture->AutoClear = true;
	VideoTexture->SetMediaPlayer(VideoPlayer);
	VideoTexture->UpdateResource();

	if (!VideoPlayer->OpenFile(Path))
	{
		UE_LOG(LogTemp, Warning, TEXT("Tutorial card: could not open the clip %s"), *Path);
		VideoPlayer = nullptr;
		VideoTexture = nullptr;
		return;
	}

	VideoImage->SetBrushResourceObject(VideoTexture);
	VideoImage->SetDesiredSizeOverride(FVector2D(VideoWidth, VideoHeight));
	VideoImage->SetVisibility(ESlateVisibility::HitTestInvisible);
	PreviewBox->SetWidthOverride(VideoWidth);
	PreviewBox->SetHeightOverride(VideoHeight);
	if (Placeholder)
	{
		Placeholder->SetVisibility(ESlateVisibility::Collapsed);
	}
	bHasVideo = true;
}

void UDevourTutorialCard::NativeTick(const FGeometry& MyGeometry, float InDeltaTime)
{
	Super::NativeTick(MyGeometry, InDeltaTime);
	// real time on purpose: a paused world must not freeze the fade
	Age += InDeltaTime;

	if (ShotsLeft > 0 && Preview)
	{
		--ShotsLeft;
		// pose again, a mesh only evaluates once a frame and two picks can share one
		Preview->Pose(Order);
		Preview->Capture();
	}

	// the skills screen is opened on purpose and often, so it doesn't linger
	const float FadeTime = bSkills ? 0.15f : 0.5f;
	const float Fade = FMath::Clamp(Age / FadeTime, 0.0f, 1.0f);
	SetRenderOpacity(Fade);
	if (Backdrop)
	{
		Backdrop->SetBrushColor(FLinearColor(0.0f, 0.0f, 0.0f, (bSkills ? 0.8f : 0.65f) * Fade));
	}
	if (HintText)
	{
		HintText->SetRenderOpacity(bSkills ? 1.0f : (Age > InputDelay ? 0.5f + 0.5f * FMath::Sin(Age * 3.0f) : 0.0f));
	}
}

FReply UDevourTutorialCard::NativeOnPreviewKeyDown(const FGeometry& InGeometry, const FKeyEvent& InKeyEvent)
{
	if (!bSkills)
	{
		return Super::NativeOnPreviewKeyDown(InGeometry, InKeyEvent);
	}

	const FKey Key = InKeyEvent.GetKey();
	const FKey Numbers[] = { EKeys::One, EKeys::Two, EKeys::Three, EKeys::Four };
	for (int32 Index = 0; Index < DevourSkills::Num; ++Index)
	{
		if (Key == Numbers[Index])
		{
			Select(Index);
		}
	}
	if (Key == EKeys::Left || Key == EKeys::A || Key == EKeys::Gamepad_DPad_Left)
	{
		Select((Selected + DevourSkills::Num - 1) % DevourSkills::Num);
	}
	else if (Key == EKeys::Right || Key == EKeys::D || Key == EKeys::Gamepad_DPad_Right)
	{
		Select((Selected + 1) % DevourSkills::Num);
	}
	// a held tab would otherwise close the screen it just opened
	else if (!InKeyEvent.IsRepeat() && (Key == EKeys::Tab || Key == EKeys::Escape
		|| Key == EKeys::Gamepad_Special_Left || Key == EKeys::Gamepad_FaceButton_Right))
	{
		Dismiss();
	}
	return FReply::Handled();
}

FReply UDevourTutorialCard::NativeOnKeyDown(const FGeometry& InGeometry, const FKeyEvent& InKeyEvent)
{
	if (Age >= InputDelay)
	{
		Dismiss();
		return FReply::Handled();
	}
	return Super::NativeOnKeyDown(InGeometry, InKeyEvent);
}

FReply UDevourTutorialCard::NativeOnMouseButtonDown(const FGeometry& InGeometry, const FPointerEvent& InMouseEvent)
{
	// a stray click keeps the skills screen open
	if (bSkills)
	{
		return FReply::Handled();
	}
	if (Age >= InputDelay)
	{
		Dismiss();
		return FReply::Handled();
	}
	return Super::NativeOnMouseButtonDown(InGeometry, InMouseEvent);
}

void UDevourTutorialCard::Dismiss()
{
	if (bDismissed)
	{
		return;
	}
	bDismissed = true;
	DevourAudio::Play2D(this, DevourAudio::ESound::UiLoreClose);
	if (VideoPlayer)
	{
		VideoPlayer->Close();
	}
	RemoveFromParent();
}

void UDevourTutorialCard::NativeDestruct()
{
	Super::NativeDestruct();

	if (Preview)
	{
		Preview->Destroy();
		Preview = nullptr;
	}
	if (ActiveTutorial.Get() == this)
	{
		ActiveTutorial.Reset();
	}
	if (!GetWorld() || GetWorld()->bIsTearingDown)
	{
		return;
	}
	APlayerController* PC = GetOwningPlayer();
	if (UDevourGameInstance* GI = PC ? Cast<UDevourGameInstance>(PC->GetGameInstance()) : nullptr)
	{
		GI->PopPause(TutorialPauseSource);
	}
	if (PC)
	{
		PC->SetInputMode(FInputModeGameOnly());
		PC->bShowMouseCursor = false;
	}
}
