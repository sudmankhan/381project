#include "DevourFormHUD.h"
#include "Audio/DevourAudio.h"
#include "Blueprint/WidgetTree.h"
#include "Components/CanvasPanel.h"
#include "Components/CanvasPanelSlot.h"
#include "Components/HorizontalBox.h"
#include "Components/HorizontalBoxSlot.h"
#include "Components/TextBlock.h"
#include "Components/ProgressBar.h"
#include "Components/Border.h"
#include "Components/Image.h"
#include "Components/Overlay.h"
#include "Components/OverlaySlot.h"
#include "Components/SizeBox.h"
#include "Components/ScaleBox.h"
#include "Components/ScaleBoxSlot.h"
#include "Components/VerticalBox.h"
#include "Components/VerticalBoxSlot.h"
#include "Brushes/SlateColorBrush.h"
#include "DevourCharacter.h"
#include "Core/DevourLevelExit.h"
#include "Combat/DevourHealthComponent.h"
#include "Combat/DevourBoss.h"
#include "EngineUtils.h"
#include "Combat/DevourAberrationComponent.h"
#include "Combat/DevourWaveComponent.h"
#include "Combat/DevourProgressionComponent.h"
#include "GameFramework/GameModeBase.h"
#include "Engine/World.h"
#include "Core/DevourLore.h"
#include "DevourGameMode.h"
#include "Audio/DevourMusicComponent.h"
#include "UI/DevourLoreCard.h"
#include "UI/DevourUIStyle.h"
#include "Engine/Texture2D.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "Materials/MaterialInterface.h"


namespace
{
	// the switcher starts at Executioner, base has no card: with no form taken nothing is selected
	constexpr int32 NumForms = 4;
	EDevourForm CardForm(int32 Index) { return static_cast<EDevourForm>(Index + 1); }
	constexpr int32 NumPowers = 4;
	const FLinearColor PanelColor(0.025f, 0.021f, 0.020f, 0.94f);
	const FLinearColor MutedColor(0.52f, 0.50f, 0.46f);
	const FLinearColor TextColor(0.91f, 0.87f, 0.76f);
	const FLinearColor PowerColors[] = {
		FLinearColor(0.85f, 0.36f, 0.18f), FLinearColor(0.48f, 0.73f, 0.32f),
		FLinearColor(0.72f, 0.49f, 0.22f), FLinearColor(0.36f, 0.61f, 0.77f)
	};
	const TCHAR* PowerNames[] = { TEXT("Cleave"), TEXT("Feast"), TEXT("Quake"), TEXT("Carapace") };
	const TCHAR* PowerDescriptions[] = { TEXT("Wide slashes"), TEXT("Dash / speed / lifesteal"), TEXT("Heavy ground slam"), TEXT("Knockback wave") };
	const EDevourForm PowerForms[] = { EDevourForm::Executioner, EDevourForm::Beast, EDevourForm::Mauler, EDevourForm::Bulwark };
	// the translucent grey that drains off a form card while the switch cooldown runs
	const FLinearColor CooldownGrey(0.22f, 0.22f, 0.22f, 0.5f);
	const FLinearColor CooldownRefused(0.45f, 0.05f, 0.03f, 0.7f);
	const FLinearColor ActiveColor(1.0f, 0.78f, 0.28f);
	// T_Icon_<name> for each card
	const TCHAR* FormIconNames[] = { TEXT("Executioner"), TEXT("Beast"), TEXT("Mauler"), TEXT("Bulwark") };
	const FLinearColor DeniedColor(1.0f, 0.22f, 0.12f);
	const FLinearColor LockedArtColor(0.2f, 0.18f, 0.15f, 0.85f);

	UTextBlock* Text(UWidgetTree* Tree, FName Name, const FString& Value, int32 Size, FLinearColor Color = TextColor)
	{
		UTextBlock* Label = Tree->ConstructWidget<UTextBlock>(UTextBlock::StaticClass(), Name);
		Label->SetText(FText::FromString(Value));
		FSlateFontInfo Font = Label->GetFont();
		Font.Size = Size;
		Label->SetFont(Font);
		Label->SetColorAndOpacity(FSlateColor(Color));
		return Label;
	}

	UBorder* Panel(UWidgetTree* Tree, FName Name, FLinearColor Color, FMargin Padding)
	{
		UBorder* Border = Tree->ConstructWidget<UBorder>(UBorder::StaticClass(), Name);
		Border->SetBrush(FSlateColorBrush(FLinearColor::White));
		Border->SetBrushColor(Color);
		Border->SetPadding(Padding);
		return Border;
	}

	USizeBox* Sized(UWidgetTree* Tree, UWidget* Child, float Width, float Height)
	{
		USizeBox* Box = Tree->ConstructWidget<USizeBox>();
		if (Width > 0) Box->SetWidthOverride(Width);
		if (Height > 0) Box->SetHeightOverride(Height);
		Box->AddChild(Child);
		return Box;
	}

	UProgressBar* Meter(UWidgetTree* Tree, FName Name, FLinearColor Color)
	{
		UProgressBar* Bar = Tree->ConstructWidget<UProgressBar>(UProgressBar::StaticClass(), Name);
		Bar->SetWidgetStyle(FProgressBarStyle()
			.SetBackgroundImage(FSlateColorBrush(FLinearColor(0.09f, 0.075f, 0.065f)))
			.SetFillImage(FSlateColorBrush(FLinearColor::White)));
		Bar->SetFillColorAndOpacity(Color);
		Bar->SetPercent(0.0f);
		return Bar;
	}

	// a lore frame around the content, or the old flat panel when the art is missing
	UBorder* Framed(UWidgetTree* Tree, FName Name, const TCHAR* Art, const FMargin& Slice, FMargin Padding)
	{
		UBorder* Border = Panel(Tree, Name, PanelColor, Padding);
		const FSlateBrush Brush = DevourUI::BoxBrush(Art, Slice);
		if (Brush.DrawAs == ESlateBrushDrawType::Box)
		{
			Border->SetBrush(Brush);
			Border->SetBrushColor(FLinearColor::White);
		}
		return Border;
	}

	// the HUD sized copies made by Tools/Make-HudArt.ps1. the full size sigils have no mips and shimmer this small
	FSlateBrush SigilBrush(int32 Power, bool bWhite, float Size)
	{
		return DevourUI::ImageBrush(*FString::Printf(TEXT("Hud/T_Lore_Sigil_%s%s_Hud"), PowerNames[Power], bWhite ? TEXT("_White") : TEXT("")), FVector2D(Size));
	}

	struct FSigil
	{
		UOverlay* Stack;
		UImage* Art;
		UImage* LockedArt;
		UProgressBar* Shade;
	};

	// the color sigil, the dim silhouette shown while locked, and a cooldown shade cut to the same shape
	FSigil Sigil(UWidgetTree* Tree, const TCHAR* Prefix, int32 Index, float Size)
	{
		FSigil Result;
		Result.Stack = Tree->ConstructWidget<UOverlay>();
		auto Layer = [&Result](UWidget* Widget)
		{
			UOverlaySlot* Slot = Result.Stack->AddChildToOverlay(Widget);
			Slot->SetHorizontalAlignment(HAlign_Fill);
			Slot->SetVerticalAlignment(VAlign_Fill);
		};
		Result.Art = Tree->ConstructWidget<UImage>(UImage::StaticClass(), *FString::Printf(TEXT("%sArt%d"), Prefix, Index));
		Result.Art->SetBrush(SigilBrush(Index, false, Size));
		Layer(Result.Art);
		Result.LockedArt = Tree->ConstructWidget<UImage>(UImage::StaticClass(), *FString::Printf(TEXT("%sLockedArt%d"), Prefix, Index));
		Result.LockedArt->SetBrush(SigilBrush(Index, true, Size));
		Result.LockedArt->SetColorAndOpacity(LockedArtColor);
		Result.LockedArt->SetVisibility(ESlateVisibility::Collapsed);
		Layer(Result.LockedArt);
		Result.Shade = Tree->ConstructWidget<UProgressBar>(UProgressBar::StaticClass(), *FString::Printf(TEXT("%sShade%d"), Prefix, Index));
		FSlateBrush Nothing;
		Nothing.DrawAs = ESlateBrushDrawType::NoDrawType;
		Result.Shade->SetWidgetStyle(FProgressBarStyle().SetBackgroundImage(Nothing).SetFillImage(SigilBrush(Index, false, Size)));
		// masked from the top, so the art comes back from the bottom up as the cooldown drains
		Result.Shade->SetBarFillType(EProgressBarFillType::TopToBottom);
		Result.Shade->SetBarFillStyle(EProgressBarFillStyle::Mask);
		Result.Shade->SetBorderPadding(FVector2D::ZeroVector);
		Result.Shade->SetFillColorAndOpacity(FLinearColor(0.0f, 0.0f, 0.0f, 0.82f));
		Result.Shade->SetPercent(0.0f);
		Layer(Result.Shade);
		return Result;
	}

	// corner brackets of the 9-slice HUD frames, as a share of each texture
	const FMargin PanelSlice(0.07f, 0.13f);
	const FMargin CardSlice(0.075f, 0.17f);
	// the chains reach much further in than a plain corner
	const FMargin ChainSlice(0.19f, 0.47f);
	const FMargin FormSlice(0.07f, 0.15f);

	// where the fill sits inside each bar frame, as a share of the frame's size
	const FMargin HealthInset(0.033f, 0.147f);
	const FMargin BossInset(0.051f, 0.13f);
	const FVector2D HealthBarSize(440.0f, 49.0f);
	const FVector2D BossBarSize(720.0f, 80.0f);

	/** puts the art fill on a bar, cropped by the percent. bSquash scales it into what is left instead, for art
	    whose bright part is in the middle and would be cropped away on a low bar. false leaves the flat bar */
	bool SkinFill(UProgressBar* Bar, const TCHAR* Art, bool bSquash = false)
	{
		const FSlateBrush Fill = DevourUI::ImageBrush(*FString::Printf(TEXT("Hud/%s"), Art), FVector2D(32.0f));
		if (!Bar || Fill.DrawAs == ESlateBrushDrawType::NoDrawType)
		{
			return false;
		}
		FSlateBrush Nothing;
		Nothing.DrawAs = ESlateBrushDrawType::NoDrawType;
		Bar->SetWidgetStyle(FProgressBarStyle().SetBackgroundImage(Nothing).SetFillImage(Fill));
		Bar->SetBarFillStyle(bSquash ? EProgressBarFillStyle::Scale : EProgressBarFillStyle::Mask);
		Bar->SetBorderPadding(FVector2D::ZeroVector);
		Bar->SetFillColorAndOpacity(FLinearColor::White);
		return true;
	}

	// a bar inside its frame art. without the art it is just the flat bar at the same size
	UWidget* FramedBar(UWidgetTree* Tree, UProgressBar* Bar, const TCHAR* FrameArt, const TCHAR* FillArt, FVector2D Size, const FMargin& Inset, TObjectPtr<UImage>& OutFrame)
	{
		UOverlay* Stack = Tree->ConstructWidget<UOverlay>();
		OutFrame = Tree->ConstructWidget<UImage>(UImage::StaticClass(), FName(FrameArt));
		OutFrame->SetBrush(DevourUI::ImageBrush(*FString::Printf(TEXT("Hud/%s"), FrameArt), Size));
		UOverlaySlot* FrameSlot = Stack->AddChildToOverlay(OutFrame);
		FrameSlot->SetHorizontalAlignment(HAlign_Fill);
		FrameSlot->SetVerticalAlignment(VAlign_Fill);
		const bool bSkinned = SkinFill(Bar, FillArt);
		UOverlaySlot* BarSlot = Stack->AddChildToOverlay(Bar);
		BarSlot->SetHorizontalAlignment(HAlign_Fill);
		BarSlot->SetVerticalAlignment(VAlign_Fill);
		BarSlot->SetPadding(bSkinned ? FMargin(Inset.Left * Size.X, Inset.Top * Size.Y) : FMargin(0.0f));
		return Sized(Tree, Stack, Size.X, Size.Y);
	}

	void At(UCanvasPanel* Root, UWidget* Widget, FVector2D Anchor, FVector2D Alignment, FVector2D Position)
	{
		UCanvasPanelSlot* Slot = Root->AddChildToCanvas(Widget);
		Slot->SetAnchors(FAnchors(Anchor.X, Anchor.Y));
		Slot->SetAlignment(Alignment);
		Slot->SetPosition(Position);
		Slot->SetAutoSize(true);
	}
}

TSharedRef<SWidget> UDevourFormHUD::RebuildWidget()
{
	if (WidgetTree && !WidgetTree->RootWidget)
	{
		SetIsFocusable(true);
		UCanvasPanel* Root = WidgetTree->ConstructWidget<UCanvasPanel>(UCanvasPanel::StaticClass(), TEXT("Root"));
		Root->SetVisibility(ESlateVisibility::SelfHitTestInvisible);
		WidgetTree->RootWidget = Root;

		UBorder* Vitals = Framed(WidgetTree, TEXT("VitalsPanel"), TEXT("T_HUD_Panel"), PanelSlice, FMargin(22, 16));
		UVerticalBox* HealthColumn = WidgetTree->ConstructWidget<UVerticalBox>();
		Vitals->SetContent(HealthColumn);
		UHorizontalBox* HealthTitle = WidgetTree->ConstructWidget<UHorizontalBox>();
		HealthColumn->AddChildToVerticalBox(HealthTitle);
		HealthTitle->AddChildToHorizontalBox(Text(WidgetTree, TEXT("VesselTitle"), TEXT("VESSEL"), 14))
			->SetSize(FSlateChildSize(ESlateSizeRule::Fill));
		HealthLabel = Text(WidgetTree, TEXT("HealthLabel"), TEXT("-- / --"), 16);
		HealthTitle->AddChildToHorizontalBox(HealthLabel);
		HealthBar = Meter(WidgetTree, TEXT("HealthBar"), FLinearColor(0.65f, 0.075f, 0.055f));
		TObjectPtr<UImage> HealthFrame;
		HealthColumn->AddChildToVerticalBox(FramedBar(WidgetTree, HealthBar, TEXT("T_HUD_Bar_Frame"), TEXT("T_HUD_Bar_Fill_Health"), HealthBarSize, HealthInset, HealthFrame))
			->SetPadding(FMargin(0, 6, 0, 0));
		bHealthCritical = false;
		At(Root, Vitals, FVector2D(0, 0), FVector2D(0, 0), FVector2D(30, 30));

		WaveLabel = Text(WidgetTree, TEXT("WaveLabel"), TEXT(""), 20);
		At(Root, WaveLabel, FVector2D(0.5f, 0), FVector2D(0.5f, 0), FVector2D(0, 34));

		// the frame art is the panel, so the container itself draws nothing
		BossPanel = Panel(WidgetTree, TEXT("BossPanel"), FLinearColor::Transparent, FMargin(0));
		UVerticalBox* BossColumn = WidgetTree->ConstructWidget<UVerticalBox>();
		BossPanel->SetContent(BossColumn);
		BossNameLabel = Text(WidgetTree, TEXT("BossName"), TEXT(""), 18);
		BossNameLabel->SetShadowOffset(FVector2D(2, 2));
		BossNameLabel->SetShadowColorAndOpacity(FLinearColor::Black);
		BossColumn->AddChildToVerticalBox(BossNameLabel)->SetHorizontalAlignment(HAlign_Center);
		BossBar = Meter(WidgetTree, TEXT("BossBar"), FLinearColor(0.55f, 0.05f, 0.35f));
		BossColumn->AddChildToVerticalBox(FramedBar(WidgetTree, BossBar, TEXT("T_HUD_Boss_Frame"), TEXT("T_HUD_Boss_Bar_Fill"), BossBarSize, BossInset, BossFrame))
			->SetPadding(FMargin(0, 2, 0, 0));
		bBossEnraged = false;
		BossPanel->SetVisibility(ESlateVisibility::Collapsed);
		At(Root, BossPanel, FVector2D(0.5f, 0), FVector2D(0.5f, 0), FVector2D(0, 68));

		BossBanner = Text(WidgetTree, TEXT("BossBanner"), TEXT(""), 40);
		BossBanner->SetRenderOpacity(0.0f);
		At(Root, BossBanner, FVector2D(0.5f, 0.3f), FVector2D(0.5f, 0.5f), FVector2D::ZeroVector);

		UBorder* Powers = Framed(WidgetTree, TEXT("AberrationsPanel"), TEXT("T_HUD_Panel"), PanelSlice, FMargin(16, 20));
		UVerticalBox* PowerColumn = WidgetTree->ConstructWidget<UVerticalBox>();
		Powers->SetContent(PowerColumn);
		for (int32 Index = 0; Index < NumPowers; ++Index)
		{
			UBorder* Card = Panel(WidgetTree, *FString::Printf(TEXT("AberrationCard%d"), Index),
				FLinearColor(0.012f, 0.01f, 0.008f, 0.92f), FMargin(13, 12));
			AberrationCardArt[Index] = INDEX_NONE;
			AberrationCards.Add(Card);
			PowerColumn->AddChildToVerticalBox(Card)->SetPadding(FMargin(0, 0, 0, Index + 1 < NumPowers ? 8 : 0));
			UVerticalBox* Column = WidgetTree->ConstructWidget<UVerticalBox>();
			Card->SetContent(Column);
			UHorizontalBox* Header = WidgetTree->ConstructWidget<UHorizontalBox>();
			Column->AddChildToVerticalBox(Header)->SetPadding(FMargin(0, 0, 0, 6));
			const FSigil Art = Sigil(WidgetTree, TEXT("Aberration"), Index, 48);
			AberrationArt.Add(Art.Art);
			AberrationLockedArt.Add(Art.LockedArt);
			AberrationShades.Add(Art.Shade);
			Header->AddChildToHorizontalBox(Sized(WidgetTree, Art.Stack, 48, 48))->SetPadding(FMargin(0, 0, 10, 0));
			UVerticalBox* Titles = WidgetTree->ConstructWidget<UVerticalBox>();
			UHorizontalBoxSlot* TitlesSlot = Header->AddChildToHorizontalBox(Titles);
			TitlesSlot->SetSize(FSlateChildSize(ESlateSizeRule::Fill));
			TitlesSlot->SetVerticalAlignment(VAlign_Center);
			UTextBlock* Name = Text(WidgetTree, *FString::Printf(TEXT("AberrationName%d"), Index), PowerNames[Index], 19, PowerColors[Index]);
			AberrationNames.Add(Name);
			Titles->AddChildToVerticalBox(Name);
			UTextBlock* Description = Text(WidgetTree, NAME_None, PowerDescriptions[Index], 11, MutedColor);
			Description->SetAutoWrapText(true);
			Titles->AddChildToVerticalBox(Description)->SetPadding(FMargin(0, 2, 0, 0));
			UHorizontalBox* Pips = WidgetTree->ConstructWidget<UHorizontalBox>(UHorizontalBox::StaticClass(), *FString::Printf(TEXT("PowerRank%d"), Index));
			RankRows.Add(Pips);
			Column->AddChildToVerticalBox(Pips)->SetPadding(FMargin(0, 0, 0, 5));
			UTextBlock* StateLabel = Text(WidgetTree, *FString::Printf(TEXT("AberrationState%d"), Index), TEXT("Devour matching elite"), 11, MutedColor);
			AberrationStates.Add(StateLabel);
			Column->AddChildToVerticalBox(StateLabel)->SetPadding(FMargin(0, 7, 0, 4));
			UProgressBar* Cooldown = Meter(WidgetTree, *FString::Printf(TEXT("CooldownProgress%d"), Index), PowerColors[Index]);
			CooldownBars.Add(Cooldown);
			Column->AddChildToVerticalBox(Sized(WidgetTree, Cooldown, 0, 4));
		}
		UScaleBox* PowerScale = WidgetTree->ConstructWidget<UScaleBox>();
		PowerScale->SetStretch(EStretch::ScaleToFit);
		PowerScale->SetStretchDirection(EStretchDirection::DownOnly);
		CastChecked<UScaleBoxSlot>(PowerScale->SetContent(Sized(WidgetTree, Powers, 286, 0)))->SetHorizontalAlignment(HAlign_Right);
		UCanvasPanelSlot* PowerSlot = Root->AddChildToCanvas(PowerScale);
		PowerSlot->SetAnchors(FAnchors(1, 0, 1, 1));
		PowerSlot->SetAlignment(FVector2D(1, 0));
		PowerSlot->SetOffsets(FMargin(-30, 110, 286, 120));

		UHorizontalBox* Row = WidgetTree->ConstructWidget<UHorizontalBox>(UHorizontalBox::StaticClass(), TEXT("FormRow"));
		At(Root, Row, FVector2D(.5f, 1), FVector2D(.5f, 1), FVector2D(0, -28));
		for (int32 Index = 0; Index < NumForms; ++Index)
		{
			// widgets are numbered like their key and EDevourForm value
			const int32 Number = static_cast<int32>(CardForm(Index));
			UBorder* Card = Framed(WidgetTree, *FString::Printf(TEXT("FormCard%d"), Number), TEXT("T_HUD_FormCard_Inactive"), FormSlice, FMargin(8, 9));
			FormCards.Add(Card);
			UVerticalBox* Column = WidgetTree->ConstructWidget<UVerticalBox>();
			Card->SetContent(Column);
			Column->AddChildToVerticalBox(Text(WidgetTree, NAME_None, FString::Printf(TEXT("[%d]"), Number), 11, MutedColor))
				->SetHorizontalAlignment(HAlign_Center);
			UImage* Icon = WidgetTree->ConstructWidget<UImage>(UImage::StaticClass(), *FString::Printf(TEXT("FormIcon%d"), Number));
			Icon->SetBrush(DevourUI::ImageBrush(*FString::Printf(TEXT("Hud/T_Icon_%s"), FormIconNames[Index]), FVector2D(58.0f)));
			FormIcons.Add(Icon);
			UVerticalBoxSlot* IconSlot = Column->AddChildToVerticalBox(Sized(WidgetTree, Icon, 58, 58));
			IconSlot->SetHorizontalAlignment(HAlign_Center);
			IconSlot->SetPadding(FMargin(0, 3, 0, 0));
			UTextBlock* Label = Text(WidgetTree, *FString::Printf(TEXT("FormName%d"), Number), TEXT(""), 14);
			Column->AddChildToVerticalBox(Label)->SetPadding(FMargin(0, 4, 0, 0));
			CastChecked<UVerticalBoxSlot>(Label->Slot)->SetHorizontalAlignment(HAlign_Center);
			Labels.Add(Label);
			UBorder* Mark = Panel(WidgetTree, *FString::Printf(TEXT("FormMark%d"), Number), ActiveColor, FMargin(0));
			FormMarks.Add(Mark);
			Column->AddChildToVerticalBox(Sized(WidgetTree, Mark, 0, 3))->SetPadding(FMargin(14, 6, 14, 0));

			// the overlay sits on the whole card and sinks toward the bottom edge as the cooldown runs out
			UOverlay* Stack = WidgetTree->ConstructWidget<UOverlay>(UOverlay::StaticClass(), *FString::Printf(TEXT("FormStack%d"), Number));
			// the active card grows upward from its base
			Stack->SetRenderTransformPivot(FVector2D(0.5f, 1.0f));
			FormStacks.Add(Stack);
			UOverlaySlot* CardSlot = Stack->AddChildToOverlay(Card);
			CardSlot->SetHorizontalAlignment(HAlign_Fill);
			CardSlot->SetVerticalAlignment(VAlign_Fill);
			UProgressBar* Shade = WidgetTree->ConstructWidget<UProgressBar>(UProgressBar::StaticClass(), *FString::Printf(TEXT("FormShade%d"), Number));
			FSlateBrush Nothing;
			Nothing.DrawAs = ESlateBrushDrawType::NoDrawType;
			Shade->SetWidgetStyle(FProgressBarStyle().SetBackgroundImage(Nothing).SetFillImage(FSlateColorBrush(FLinearColor::White)));
			Shade->SetBarFillType(EProgressBarFillType::BottomToTop);
			Shade->SetBarFillStyle(EProgressBarFillStyle::Mask);
			Shade->SetBorderPadding(FVector2D::ZeroVector);
			Shade->SetFillColorAndOpacity(CooldownGrey);
			Shade->SetPercent(0.0f);
			FormShades.Add(Shade);
			UOverlaySlot* ShadeSlot = Stack->AddChildToOverlay(Shade);
			ShadeSlot->SetHorizontalAlignment(HAlign_Fill);
			ShadeSlot->SetVerticalAlignment(VAlign_Fill);
			ShadeSlot->SetPadding(FMargin(3));
			Row->AddChildToHorizontalBox(Sized(WidgetTree, Stack, 128, 136))->SetPadding(FMargin(3, 0));
		}

		DevourPrompt = Text(WidgetTree, TEXT("DevourPrompt"), TEXT(""), 22, FLinearColor(1, .4f, .25f));
		DevourPrompt->SetVisibility(ESlateVisibility::Collapsed);
		At(Root, DevourPrompt, FVector2D(.5f, .62f), FVector2D(.5f, .5f), FVector2D::ZeroVector);
		DevourBar = Meter(WidgetTree, TEXT("DevourBar"), FLinearColor(.9f, .1f, .1f));
		DevourBar->SetVisibility(ESlateVisibility::Collapsed);
		At(Root, Sized(WidgetTree, DevourBar, 280, 14), FVector2D(.5f, .62f), FVector2D(.5f, .5f), FVector2D(0, 36));

		// the hold shows as a ring that closes. the flat bar above stays as the fallback when the art or material is missing
		DevourRing = nullptr;
		DevourRingFill = nullptr;
		UMaterialInterface* RingMaterial = LoadObject<UMaterialInterface>(nullptr, TEXT("/Game/Devour/UI/M_UI_DevourRing.M_UI_DevourRing"));
		UTexture2D* RingFill = DevourUI::Texture(TEXT("Hud/T_HUD_Devour_Ring_Fill"));
		if (RingMaterial && RingFill)
		{
			constexpr float RingSize = 104.0f;
			UOverlay* Ring = WidgetTree->ConstructWidget<UOverlay>(UOverlay::StaticClass(), TEXT("DevourRing"));
			UImage* Track = WidgetTree->ConstructWidget<UImage>();
			Track->SetBrush(DevourUI::ImageBrush(TEXT("Hud/T_HUD_Devour_Ring_Track"), FVector2D(RingSize)));
			Ring->AddChildToOverlay(Track);
			DevourRingFill = UMaterialInstanceDynamic::Create(RingMaterial, this);
			DevourRingFill->SetTextureParameterValue(TEXT("Ring"), RingFill);
			UImage* Fill = WidgetTree->ConstructWidget<UImage>(UImage::StaticClass(), TEXT("DevourRingFill"));
			Fill->SetBrushFromMaterial(DevourRingFill);
			// a material brush has no size of its own, so it stretches over the track
			UOverlaySlot* FillSlot = Ring->AddChildToOverlay(Fill);
			FillSlot->SetHorizontalAlignment(HAlign_Fill);
			FillSlot->SetVerticalAlignment(VAlign_Fill);
			DevourRing = Ring;
			Ring->SetVisibility(ESlateVisibility::Collapsed);
			At(Root, Ring, FVector2D(.5f, .62f), FVector2D(.5f, 0), FVector2D(0, 26));
		}
		RankBanner = Text(WidgetTree, TEXT("RankBanner"), TEXT(""), 36, FLinearColor(.6f, 1, .6f));
		RankBanner->SetVisibility(ESlateVisibility::Collapsed);
		At(Root, RankBanner, FVector2D(.5f, .25f), FVector2D(.5f, .5f), FVector2D::ZeroVector);
	}
	Refresh();
	RefreshHealth();
	RefreshProgression();
	RefreshAberration();
	return Super::RebuildWidget();
}

void UDevourFormHUD::InitForForms(UDevourFormComponent* InForms)
{
	Forms = InForms;
	if (Forms)
	{
		Forms->OnFormChanged.AddUniqueDynamic(this, &UDevourFormHUD::HandleFormChanged);
		Forms->OnFormUnlocked.AddUniqueDynamic(this, &UDevourFormHUD::HandleFormChanged);
	}
	Refresh();
}

void UDevourFormHUD::InitForAberrations(UDevourAberrationComponent* InAberrations)
{
	Aberrations = InAberrations;
	RefreshAberration();
}

void UDevourFormHUD::InitForProgression(UDevourProgressionComponent* InProgression)
{
	Progression = InProgression;
	if (Progression)
	{
		Progression->OnRankUp.AddUniqueDynamic(this, &UDevourFormHUD::HandleRankUp);
	}
	RefreshProgression();
}

void UDevourFormHUD::InitForDevour(ADevourCharacter* InCharacter)
{
	Devourer = InCharacter;
	RefreshHealth();
}

void UDevourFormHUD::NativeTick(const FGeometry& MyGeometry, float InDeltaTime)
{
	Super::NativeTick(MyGeometry, InDeltaTime);
	RefreshHealth();
	RefreshAberration();
	RefreshWave();
	RefreshBoss(InDeltaTime);
	RefreshProgression();
	RefreshDevour(InDeltaTime);
	RefreshRankBanner(InDeltaTime);
	RefreshFormCooldown(InDeltaTime);
}

void UDevourFormHUD::FlashFormCooldown()
{
	ShiftFlashLeft = ShiftFlashDuration;
	RefreshFormCooldown(0.0f);
}

void UDevourFormHUD::RefreshFormCooldown(float DeltaTime)
{
	if (!Forms)
	{
		return;
	}

	ShiftFlashLeft = FMath::Max(ShiftFlashLeft - DeltaTime, 0.0f);
	const float Remaining = Forms->GetSwitchCooldownRemaining();
	const float Fraction = FMath::Clamp(Remaining / FMath::Max(Forms->SwitchCooldown, 0.01f), 0.0f, 1.0f);

	for (int32 Index = 0; Index < FormShades.Num(); ++Index)
	{
		const EDevourForm Form = CardForm(Index);
		// only the forms you could otherwise take are held back
		const bool bHeld = Remaining > 0.0f && Forms->IsFormUnlocked(Form) && Form != Forms->GetForm();
		FormShades[Index]->SetPercent(bHeld ? Fraction : 0.0f);
		// a refused press turns the overlay red for a moment
		FormShades[Index]->SetFillColorAndOpacity(ShiftFlashLeft > 0.0f ? CooldownRefused : CooldownGrey);
	}
}

void UDevourFormHUD::RefreshDevour(float DeltaTime)
{
	if (!Devourer || !DevourPrompt || !DevourBar)
	{
		return;
	}

	if (Devourer->IsDevouring())
	{
		DevourPrompt->SetColorAndOpacity(FSlateColor(FLinearColor(1, .4f, .25f)));
		DevourPrompt->SetText(NSLOCTEXT("DevourHUD", "Devouring", "Devouring..."));
		DevourPrompt->SetVisibility(ESlateVisibility::HitTestInvisible);
		DevourBar->SetPercent(Devourer->GetDevourProgress());
		if (DevourRing && DevourRingFill)
		{
			DevourRingFill->SetScalarParameterValue(TEXT("Percent"), Devourer->GetDevourProgress());
			DevourRing->SetVisibility(ESlateVisibility::HitTestInvisible);
		}
		else
		{
			DevourBar->SetVisibility(ESlateVisibility::HitTestInvisible);
		}
		// rescan right away if the hold ends
		PromptScanTimer = 0.0f;
		return;
	}

	PromptScanTimer -= DeltaTime;
	if (PromptScanTimer <= 0.0f)
	{
		PromptScanTimer = 0.15f;
		bCorpseNearby = Devourer->HasDevourTarget();
	}

	DevourBar->SetVisibility(ESlateVisibility::Collapsed);
	if (DevourRing) DevourRing->SetVisibility(ESlateVisibility::Collapsed);
	if (bCorpseNearby)
	{
		DevourPrompt->SetColorAndOpacity(FSlateColor(FLinearColor(1, .4f, .25f)));
		DevourPrompt->SetText(NSLOCTEXT("DevourHUD", "DevourPrompt", "Hold [E] to devour   |   [F] skip (+10% damage, heal)"));
		DevourPrompt->SetVisibility(ESlateVisibility::HitTestInvisible);
	}
	else if (ADevourLevelExit* Exit = Devourer->FindLevelExit())
	{
		DevourPrompt->SetText(Exit->GetInteractionPrompt(Devourer));
		DevourPrompt->SetColorAndOpacity(FSlateColor(Exit->CanInteract(Devourer) ? TextColor : MutedColor));
		DevourPrompt->SetVisibility(ESlateVisibility::HitTestInvisible);
	}
	else DevourPrompt->SetVisibility(ESlateVisibility::Collapsed);
}

void UDevourFormHUD::HandleRankUp(EDevourForm EnemyClass, int32 NewRank)
{
	if (!RankBanner)
	{
		return;
	}

	// named after the aberration it grows, same as the progression readout
	const EDevourAberration Aberration = UDevourProgressionComponent::AberrationForClass(EnemyClass);
	FText Name = FText::GetEmpty();
	if (Aberrations)
	{
		if (const FDevourAberrationData* Data = Aberrations->Aberrations.Find(Aberration))
		{
			Name = Data->DisplayName;
		}
	}
	if (Name.IsEmpty())
	{
		const UEnum* Enum = StaticEnum<EDevourAberration>();
		Name = FText::FromString(Enum ? Enum->GetNameStringByValue(static_cast<int64>(Aberration)) : TEXT("?"));
	}

	RankBanner->SetText(FText::Format(NSLOCTEXT("DevourHUD", "RankUp", "{0} RANK {1}"), Name.ToUpper(), FText::AsNumber(NewRank)));
	RankBanner->SetVisibility(ESlateVisibility::HitTestInvisible);
	RankBannerAge = 0.0f;
	DevourAudio::Play2D(this, DevourAudio::ESound::UiBanner);
	bRankBannerActive = true;
}

void UDevourFormHUD::RefreshRankBanner(float DeltaTime)
{
	if (!bRankBannerActive || !RankBanner)
	{
		return;
	}

	RankBannerAge += DeltaTime;
	if (RankBannerAge >= RankBannerDuration)
	{
		bRankBannerActive = false;
		RankBanner->SetVisibility(ESlateVisibility::Collapsed);
		return;
	}

	// pops in big and settles, then fades over the last second
	constexpr float PopTime = 0.25f;
	constexpr float FadeTime = 1.0f;
	const float Pop = RankBannerAge < PopTime ? 1.0f - RankBannerAge / PopTime : 0.0f;
	RankBanner->SetRenderScale(FVector2D(1.0f + 0.5f * Pop));
	RankBanner->SetRenderOpacity(FMath::Clamp((RankBannerDuration - RankBannerAge) / FadeTime, 0.0f, 1.0f));
}


void UDevourFormHUD::RefreshBoss(float DeltaTime)
{
	if (!BossPanel || !BossBar || !BossNameLabel) return;

	BossScanTimer -= DeltaTime;
	if (!TrackedBoss.IsValid() && BossScanTimer <= 0.0f)
	{
		BossScanTimer = 0.5f;
		for (TActorIterator<ADevourBoss> It(GetWorld()); It; ++It)
		{
			if (!It->GetHealth()->IsDead())
			{
				TrackedBoss = *It;
				UDevourLoreCard::ShowToast(this, DevourLore::GetBossTitle(), DevourLore::GetBossIntroLine(), 5.0f);
				DevourAudio::Play2D(this, DevourAudio::ESound::BossIntro);
				SetBossMusic(true);
				break;
			}
		}
	}

	// banner fades out on its own whether or not a boss is still around
	if (BossBanner && BossBannerAge < 3.0f)
	{
		BossBannerAge += DeltaTime;
		BossBanner->SetRenderOpacity(FMath::Clamp(3.0f - BossBannerAge, 0.0f, 1.0f));
	}

	const ADevourBoss* Boss = TrackedBoss.Get();
	if (!Boss || Boss->GetHealth()->IsDead())
	{
		if (Boss)
		{
			// tracked while alive and now dead: that was the kill
			ShowBossBanner(NSLOCTEXT("DevourHUD", "BossFalls", "THE DEVOURER FALLS"), FLinearColor(1.0f, 0.85f, 0.3f));
			UDevourLoreCard::ShowToast(this, FText::GetEmpty(), DevourLore::GetBossFallsLine(), 6.0f);
			SetBossMusic(false);
		}
		TrackedBoss.Reset();
		LastBossPhase = 1;
		BossPanel->SetVisibility(ESlateVisibility::Collapsed);
		return;
	}

	if (Boss->GetPhase() > LastBossPhase)
	{
		ShowBossBanner(NSLOCTEXT("DevourHUD", "BossPhase2", "ENRAGED"), FLinearColor(0.95f, 0.15f, 0.1f));
		UDevourLoreCard::ShowToast(this, FText::GetEmpty(), DevourLore::GetBossPhaseTwoLine(), 4.0f);
	}
	LastBossPhase = Boss->GetPhase();

	BossPanel->SetVisibility(ESlateVisibility::HitTestInvisible);
	BossBar->SetPercent(FMath::Clamp(Boss->GetHealth()->GetHealthFraction(), 0.0f, 1.0f));
	// enraged boss swaps to the red frame and a hotter fill so the phase change reads
	SetBossEnraged(Boss->GetPhase() >= 2);
	BossNameLabel->SetText(Boss->GetPhase() >= 2
		? FText::Format(NSLOCTEXT("DevourHUD", "BossEnraged", "{0}  -  ENRAGED"), Boss->GetBossName())
		: Boss->GetBossName());
}

void UDevourFormHUD::SetBossEnraged(bool bEnraged)
{
	if (bEnraged == bBossEnraged || !BossBar || !BossFrame)
	{
		return;
	}
	bBossEnraged = bEnraged;
	const FSlateBrush Frame = DevourUI::ImageBrush(bEnraged ? TEXT("Hud/T_HUD_Boss_Frame_Enraged") : TEXT("Hud/T_HUD_Boss_Frame"), BossBarSize);
	if (Frame.DrawAs != ESlateBrushDrawType::NoDrawType)
	{
		BossFrame->SetBrush(Frame);
	}
	if (!SkinFill(BossBar, bEnraged ? TEXT("T_HUD_Bar_Fill_Health_Critical") : TEXT("T_HUD_Boss_Bar_Fill"), bEnraged))
	{
		BossBar->SetFillColorAndOpacity(bEnraged ? FLinearColor(0.9f, 0.1f, 0.08f) : FLinearColor(0.55f, 0.05f, 0.35f));
	}
}

void UDevourFormHUD::ShowBossBanner(const FText& Message, const FLinearColor& Color)
{
	if (!BossBanner) return;
	BossBanner->SetText(Message);
	DevourAudio::Play2D(this, DevourAudio::ESound::UiBanner);
	BossBanner->SetColorAndOpacity(FSlateColor(Color));
	BossBannerAge = 0.0f;
	BossBanner->SetRenderOpacity(1.0f);
}

void UDevourFormHUD::RefreshHealth()
{
	if (!HealthBar || !HealthLabel) return;
	const UDevourHealthComponent* Health = Devourer ? Devourer->GetHealth() : nullptr;
	HealthBar->SetPercent(Health ? FMath::Clamp(Health->GetHealthFraction(), 0.0f, 1.0f) : 0.0f);
	HealthLabel->SetText(Health ? FText::FromString(FString::Printf(TEXT("%.0f / %.0f"), Health->GetHealth(), Health->MaxHealth)) : FText::FromString(TEXT("-- / --")));
	const bool bCritical = Health && !Health->IsDead() && Health->GetHealthFraction() <= 0.25f;
	if (bCritical != bHealthCritical)
	{
		bHealthCritical = bCritical;
		if (!SkinFill(HealthBar, bCritical ? TEXT("T_HUD_Bar_Fill_Health_Critical") : TEXT("T_HUD_Bar_Fill_Health"), bCritical))
		{
			HealthBar->SetFillColorAndOpacity(bCritical ? FLinearColor(1, .16f, .07f) : FLinearColor(.65f, .075f, .055f));
		}
	}
}

void UDevourFormHUD::RefreshProgression()
{
	for (int32 Index = 0; Index < RankRows.Num(); ++Index)
	{
		const int32 MaxRank = Progression ? FMath::Max(0, Progression->GetMaxRank()) : 3;
		const int32 Rank = Progression ? Progression->GetRank(PowerForms[Index]) : 0;
		UHorizontalBox* Row = RankRows[Index];
		if (Row->GetChildrenCount() != MaxRank)
		{
			Row->ClearChildren();
			for (int32 Pip = 0; Pip < MaxRank; ++Pip)
			{
				UBorder* Mark = Panel(WidgetTree, NAME_None, MutedColor, FMargin(0));
				const bool bArt = DevourUI::Texture(TEXT("Hud/T_HUD_Pip_Empty")) != nullptr;
				Row->AddChildToHorizontalBox(Sized(WidgetTree, Mark, bArt ? 22 : 24, bArt ? 22 : 9))->SetPadding(FMargin(0, 0, 5, 0));
			}
		}
		for (int32 Pip = 0; Pip < MaxRank; ++Pip)
		{
			USizeBox* Box = CastChecked<USizeBox>(Row->GetChildAt(Pip));
			UBorder* Mark = CastChecked<UBorder>(Box->GetChildAt(0));
			const bool bFull = Pip < Rank;
			if (UTexture2D* Art = DevourUI::Texture(bFull ? TEXT("Hud/T_HUD_Pip_Full") : TEXT("Hud/T_HUD_Pip_Empty")))
			{
				if (Mark->Background.GetResourceObject() != Art)
				{
					Mark->SetBrushFromTexture(Art);
				}
				Mark->SetBrushColor(bFull ? FLinearColor::White : FLinearColor(0.8f, 0.8f, 0.8f));
			}
			else
			{
				Mark->SetBrushColor(bFull ? PowerColors[Index] : FLinearColor(.15f, .13f, .11f));
			}
		}
		Row->SetToolTipText(FText::FromString(FString::Printf(TEXT("Power rank %d of %d. Devour this family's elites to grow its Aberration."), Rank, MaxRank)));
	}
}

void UDevourFormHUD::RefreshWave()
{
	if (!WaveLabel) return;
	const AGameModeBase* Mode = GetWorld()->GetAuthGameMode();
	const UDevourWaveComponent* Waves = Mode ? Mode->FindComponentByClass<UDevourWaveComponent>() : nullptr;
	if (!Waves || Waves->GetWaveState() == EDevourWaveState::Waiting)
	{
		WaveLabel->SetText(FText::GetEmpty());
		return;
	}
	FString Text;
	switch (Waves->GetWaveState())
	{
	case EDevourWaveState::Completed: Text = TEXT("All waves cleared!"); break;
	case EDevourWaveState::Defeated: Text = TEXT("Defeated"); break;
	case EDevourWaveState::AwaitingDevour: Text = TEXT("Devour the elite (hold E) or skip it (F) to continue"); break;
	case EDevourWaveState::SpawnBlocked: Text = TEXT("Wave paused: enemy spawn locations blocked"); break;
	case EDevourWaveState::BetweenWaves:
		Text = FString::Printf(TEXT("Wave %d cleared! Next wave in %.0fs"), Waves->GetCurrentWave(), FMath::CeilToFloat(Waves->GetNextWaveTimeRemaining()));
		break;
	default:
		Text = FString::Printf(TEXT("Wave %d / %d   |   %d enemies remaining"), Waves->GetCurrentWave(), Waves->GetTotalWaves(), Waves->GetEnemiesRemaining());
		break;
	}
	// skip buff rides on the wave line so there's no extra widget to place
	if (Devourer && Devourer->GetSkipStacks() > 0)
	{
		Text += FString::Printf(TEXT("   |   Skip buff +%.0f%% damage"), Devourer->GetSkipDamageBonus() * 100.0f);
	}
	WaveLabel->SetText(FText::FromString(Text));
}


void UDevourFormHUD::RefreshAberration()
{
	for (int32 Index = 0; Index < AberrationNames.Num(); ++Index)
	{
		const EDevourAberration Power = UDevourProgressionComponent::AberrationForClass(PowerForms[Index]);
		const FDevourAberrationData* Data = Aberrations ? Aberrations->Aberrations.Find(Power) : nullptr;
		const bool bEquipped = Aberrations && Aberrations->GetEquipped() == Power;
		const bool bUnlocked = Aberrations && Aberrations->IsAberrationUnlocked(Power);
		const bool bActive = Aberrations && Aberrations->GetActiveAberration() == Power;
		const bool bChanneling = Aberrations && Power == EDevourAberration::Quake && Aberrations->IsChanneling();
		const float Remaining = Aberrations ? Aberrations->GetCooldownRemaining(Power) : 0.0f;
		CooldownPeaks[Index] = Remaining > 0 ? FMath::Max(CooldownPeaks[Index], Remaining) : 0.0f;
		FString Status = bUnlocked ? FString(TEXT("Learned")) : TEXT("LOCKED - Devour matching elite");
		if (bChanneling) Status = TEXT("CHANNELING");
		else if (bActive) Status = TEXT("ACTIVE");
		else if (Remaining > 0) Status = FString::Printf(TEXT("%sRecovering  %.1fs"), bEquipped ? TEXT("[RMB] ") : TEXT(""), Remaining);
		else if (bEquipped && Aberrations->IsAberrationActive()) Status = TEXT("Another power is active");
		else if (bEquipped) Status = TEXT("[RMB] READY");
		AberrationNames[Index]->SetText(FText::Format(NSLOCTEXT("DevourHUD", "PowerSelectName", "{0}{1}"), FText::GetEmpty(), Data ? Data->DisplayName : FText::FromString(PowerNames[Index])));
		AberrationNames[Index]->SetColorAndOpacity(FSlateColor(bUnlocked ? PowerColors[Index] : MutedColor));
		AberrationStates[Index]->SetText(FText::FromString(Status));
		AberrationStates[Index]->SetColorAndOpacity(FSlateColor(bActive || bChanneling || bEquipped ? PowerColors[Index] : MutedColor));
		AberrationArt[Index]->SetVisibility(bUnlocked ? ESlateVisibility::HitTestInvisible : ESlateVisibility::Collapsed);
		AberrationLockedArt[Index]->SetVisibility(bUnlocked ? ESlateVisibility::Collapsed : ESlateVisibility::HitTestInvisible);
		AberrationShades[Index]->SetPercent(bUnlocked && Remaining > 0 ? Remaining / FMath::Max(CooldownPeaks[Index], .01f) : 0.0f);
		// 0 locked and chained, 1 learned, 2 equipped or running
		const int32 CardArt = !bUnlocked ? 0 : (bEquipped || bActive || bChanneling ? 2 : 1);
		if (CardArt != AberrationCardArt[Index])
		{
			AberrationCardArt[Index] = CardArt;
			// the chained frame sits further inside its texture, so its contents move in with it
			AberrationCards[Index]->SetPadding(CardArt == 0 ? FMargin(16, 18, 16, 16) : FMargin(13, 12));
			const TCHAR* Names[] = { TEXT("T_HUD_AbilityCard_Locked"), TEXT("T_HUD_AbilityCard_Normal"), TEXT("T_HUD_AbilityCard_Equipped") };
			const FSlateBrush Brush = DevourUI::BoxBrush(Names[CardArt], CardArt == 0 ? ChainSlice : CardSlice);
			if (Brush.DrawAs == ESlateBrushDrawType::Box)
			{
				AberrationCards[Index]->SetBrush(Brush);
				AberrationCards[Index]->SetBrushColor(FLinearColor::White);
			}
			else
			{
				AberrationCards[Index]->SetBrushColor(CardArt == 2 ? FLinearColor(.06f, .045f, .025f, .98f) : FLinearColor(.012f, .01f, .008f, .92f));
			}
		}
		CooldownBars[Index]->SetPercent(Remaining > 0 ? 1.0f - Remaining / FMath::Max(CooldownPeaks[Index], .01f) : (bEquipped ? 1.0f : 0.0f));
	}
}

void UDevourFormHUD::HandleFormChanged(EDevourForm NewForm)
{
	Refresh();
}

void UDevourFormHUD::Refresh()
{
	if (!Forms)
	{
		return;
	}

	const EDevourForm Current = Forms->GetForm();
	for (int32 i = 0; i < Labels.Num(); ++i)
	{
		UTextBlock* Label = Labels[i];
		if (!Label)
		{
			continue;
		}

		const EDevourForm Form = CardForm(i);
		const FDevourFormData* Data = Forms->Forms.Find(Form);
		const FText Name = Data ? Data->DisplayName : FText::FromString(TEXT("?"));
		const bool bActive = (Form == Current);
		const bool bUnlocked = Forms->IsFormUnlocked(Form);
		// the active card is full strength, bigger and underlined, so it reads without relying on color
		const FSlateBrush CardArt = DevourUI::BoxBrush(bActive ? TEXT("T_HUD_FormCard_Active") : TEXT("T_HUD_FormCard_Inactive"), FormSlice);
		if (CardArt.DrawAs == ESlateBrushDrawType::Box)
		{
			FormCards[i]->SetBrush(CardArt);
			FormCards[i]->SetBrushColor(bActive ? FLinearColor::White : (bUnlocked ? FLinearColor(0.85f, 0.85f, 0.85f) : FLinearColor(0.45f, 0.45f, 0.45f, 0.9f)));
		}
		else
		{
			FormCards[i]->SetBrushColor(bActive ? FLinearColor(0.22f, 0.14f, 0.055f, 0.98f) : PanelColor);
		}
		FormStacks[i]->SetRenderScale(FVector2D(bActive ? 1.08f : 1.0f));
		FormMarks[i]->SetVisibility(bActive ? ESlateVisibility::HitTestInvisible : ESlateVisibility::Hidden);
		FormIcons[i]->SetColorAndOpacity(bActive ? ActiveColor : (bUnlocked ? DevourUI::Bone : LockedArtColor));

		if (!bUnlocked)
		{
			Label->SetText(NSLOCTEXT("DevourHUD", "FormLockedLabel", "Locked"));
			Label->SetColorAndOpacity(FSlateColor(FLinearColor(0.3f, 0.3f, 0.3f, 0.5f)));
			continue;
		}

		Label->SetText(Name);
		Label->SetColorAndOpacity(FSlateColor(bActive ? ActiveColor : MutedColor));
	}
	RefreshFormCooldown(0.0f);
}

void UDevourFormHUD::SetBossMusic(bool bBoss) const
{
	if (const UWorld* World = GetWorld())
	{
		if (const ADevourGameMode* GM = Cast<ADevourGameMode>(World->GetAuthGameMode()))
		{
			if (GM->Music)
			{
				GM->Music->SetBossMusic(bBoss);
			}
		}
	}
}
