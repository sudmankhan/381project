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
#include "Components/Button.h"
#include "Components/ButtonSlot.h"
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


namespace
{
	constexpr int32 NumForms = 5;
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

		UBorder* Vitals = Panel(WidgetTree, TEXT("VitalsPanel"), PanelColor, FMargin(18, 12));
		UVerticalBox* HealthColumn = WidgetTree->ConstructWidget<UVerticalBox>();
		Vitals->SetContent(HealthColumn);
		UHorizontalBox* HealthTitle = WidgetTree->ConstructWidget<UHorizontalBox>();
		HealthColumn->AddChildToVerticalBox(HealthTitle);
		HealthTitle->AddChildToHorizontalBox(Text(WidgetTree, TEXT("VesselTitle"), TEXT("VESSEL"), 14))
			->SetSize(FSlateChildSize(ESlateSizeRule::Fill));
		HealthLabel = Text(WidgetTree, TEXT("HealthLabel"), TEXT("-- / --"), 16);
		HealthTitle->AddChildToHorizontalBox(HealthLabel);
		HealthBar = Meter(WidgetTree, TEXT("HealthBar"), FLinearColor(0.65f, 0.075f, 0.055f));
		HealthColumn->AddChildToVerticalBox(Sized(WidgetTree, HealthBar, 324, 22))->SetPadding(FMargin(0, 10, 0, 2));
		At(Root, Vitals, FVector2D(0, 0), FVector2D(0, 0), FVector2D(30, 30));

		WaveLabel = Text(WidgetTree, TEXT("WaveLabel"), TEXT(""), 20);
		At(Root, WaveLabel, FVector2D(0.5f, 0), FVector2D(0.5f, 0), FVector2D(0, 34));

		BossPanel = Panel(WidgetTree, TEXT("BossPanel"), PanelColor, FMargin(18, 10));
		UVerticalBox* BossColumn = WidgetTree->ConstructWidget<UVerticalBox>();
		BossPanel->SetContent(BossColumn);
		BossNameLabel = Text(WidgetTree, TEXT("BossName"), TEXT(""), 18);
		BossColumn->AddChildToVerticalBox(BossNameLabel);
		BossBar = Meter(WidgetTree, TEXT("BossBar"), FLinearColor(0.55f, 0.05f, 0.35f));
		BossColumn->AddChildToVerticalBox(Sized(WidgetTree, BossBar, 560, 18))->SetPadding(FMargin(0, 8, 0, 0));
		BossPanel->SetVisibility(ESlateVisibility::Collapsed);
		At(Root, BossPanel, FVector2D(0.5f, 0), FVector2D(0.5f, 0), FVector2D(0, 80));

		BossBanner = Text(WidgetTree, TEXT("BossBanner"), TEXT(""), 40);
		BossBanner->SetRenderOpacity(0.0f);
		At(Root, BossBanner, FVector2D(0.5f, 0.3f), FVector2D(0.5f, 0.5f), FVector2D::ZeroVector);

		UBorder* Powers = Panel(WidgetTree, TEXT("AberrationsPanel"), PanelColor, FMargin(16, 14));
		UVerticalBox* PowerColumn = WidgetTree->ConstructWidget<UVerticalBox>();
		Powers->SetContent(PowerColumn);
		PowerColumn->AddChildToVerticalBox(Text(WidgetTree, TEXT("AberrationsTitle"), TEXT("ABERRATIONS"), 18));
		AberrationHint = Text(WidgetTree, TEXT("AberrationHint"), TEXT("Devour an elite to equip its power"), 11, MutedColor);
		PowerColumn->AddChildToVerticalBox(AberrationHint)->SetPadding(FMargin(0, 4, 0, 12));
		for (int32 Index = 0; Index < NumPowers; ++Index)
		{
			UBorder* Card = Panel(WidgetTree, *FString::Printf(TEXT("AberrationCard%d"), Index),
				FLinearColor(0.055f, 0.045f, 0.035f, 1), FMargin(10, 9));
			AberrationCards.Add(Card);
			UButton* Button = WidgetTree->ConstructWidget<UButton>(UButton::StaticClass(), *FString::Printf(TEXT("SelectAberration%d"), Index));
			const FSlateColorBrush Transparent(FLinearColor::Transparent);
			Button->SetStyle(FButtonStyle().SetNormal(Transparent).SetHovered(Transparent).SetPressed(Transparent).SetDisabled(Transparent).SetNormalPadding(FMargin(0)).SetPressedPadding(FMargin(0)));
			UButtonSlot* ButtonSlot = CastChecked<UButtonSlot>(Button->SetContent(Card));
			ButtonSlot->SetHorizontalAlignment(HAlign_Fill);
			ButtonSlot->SetVerticalAlignment(VAlign_Fill);
			ButtonSlot->SetPadding(FMargin(0));
			AberrationButtons.Add(Button);
			PowerColumn->AddChildToVerticalBox(Button)->SetPadding(FMargin(0, 0, 0, 8));
			UVerticalBox* Column = WidgetTree->ConstructWidget<UVerticalBox>();
			Card->SetContent(Column);
			UTextBlock* Name = Text(WidgetTree, *FString::Printf(TEXT("AberrationName%d"), Index), PowerNames[Index], 19, PowerColors[Index]);
			AberrationNames.Add(Name);
			Column->AddChildToVerticalBox(Name);
			Column->AddChildToVerticalBox(Text(WidgetTree, NAME_None, PowerDescriptions[Index], 12, MutedColor))->SetPadding(FMargin(0, 2, 0, 6));
			UHorizontalBox* Pips = WidgetTree->ConstructWidget<UHorizontalBox>(UHorizontalBox::StaticClass(), *FString::Printf(TEXT("PowerRank%d"), Index));
			RankRows.Add(Pips);
			Column->AddChildToVerticalBox(Pips)->SetPadding(FMargin(0, 0, 0, 5));
			UProgressBar* Growth = Meter(WidgetTree, *FString::Printf(TEXT("PowerProgress%d"), Index), PowerColors[Index]);
			PowerBars.Add(Growth);
			Column->AddChildToVerticalBox(Sized(WidgetTree, Growth, 0, 6));
			UTextBlock* StateLabel = Text(WidgetTree, *FString::Printf(TEXT("AberrationState%d"), Index), TEXT("Devour matching elite"), 12, MutedColor);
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
			UBorder* Card = Panel(WidgetTree, *FString::Printf(TEXT("FormCard%d"), Index), PanelColor, FMargin(12, 10));
			FormCards.Add(Card);
			UVerticalBox* Column = WidgetTree->ConstructWidget<UVerticalBox>();
			Card->SetContent(Column);
			Column->AddChildToVerticalBox(Text(WidgetTree, NAME_None, FString::Printf(TEXT("[%d]"), Index), 12, MutedColor));
			UTextBlock* Label = Text(WidgetTree, *FString::Printf(TEXT("FormName%d"), Index), TEXT(""), 16);
			Column->AddChildToVerticalBox(Label);
			Labels.Add(Label);
			Row->AddChildToHorizontalBox(Sized(WidgetTree, Card, 132, 66))->SetPadding(FMargin(4, 0));
		}

		DevourPrompt = Text(WidgetTree, TEXT("DevourPrompt"), TEXT(""), 22, FLinearColor(1, .4f, .25f));
		DevourPrompt->SetVisibility(ESlateVisibility::Collapsed);
		At(Root, DevourPrompt, FVector2D(.5f, .62f), FVector2D(.5f, .5f), FVector2D::ZeroVector);
		DevourBar = Meter(WidgetTree, TEXT("DevourBar"), FLinearColor(.9f, .1f, .1f));
		DevourBar->SetVisibility(ESlateVisibility::Collapsed);
		At(Root, Sized(WidgetTree, DevourBar, 280, 14), FVector2D(.5f, .62f), FVector2D(.5f, .5f), FVector2D(0, 36));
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
		DevourBar->SetVisibility(ESlateVisibility::HitTestInvisible);
		DevourBar->SetPercent(Devourer->GetDevourProgress());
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
	// enraged boss gets a hotter bar so the phase change reads
	BossBar->SetFillColorAndOpacity(Boss->GetPhase() >= 2 ? FLinearColor(0.9f, 0.1f, 0.08f) : FLinearColor(0.55f, 0.05f, 0.35f));
	BossNameLabel->SetText(Boss->GetPhase() >= 2
		? FText::Format(NSLOCTEXT("DevourHUD", "BossEnraged", "{0}  -  ENRAGED"), Boss->GetBossName())
		: Boss->GetBossName());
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
	HealthBar->SetFillColorAndOpacity(bCritical ? FLinearColor(1, .16f, .07f) : FLinearColor(.65f, .075f, .055f));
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
				Row->AddChildToHorizontalBox(Sized(WidgetTree, Mark, 24, 9))->SetPadding(FMargin(0, 0, 5, 0));
			}
		}
		for (int32 Pip = 0; Pip < MaxRank; ++Pip)
		{
			USizeBox* Box = CastChecked<USizeBox>(Row->GetChildAt(Pip));
			UBorder* Mark = CastChecked<UBorder>(Box->GetChildAt(0));
			Mark->SetBrushColor(Pip < Rank ? PowerColors[Index] : FLinearColor(.15f, .13f, .11f));
		}
		float Fraction = 0.0f;
		if (Progression)
		{
			const int32 Next = Progression->GetNextRankScore(PowerForms[Index]);
			const int32 Previous = Rank > 0 && Progression->RankScores.IsValidIndex(Rank - 1) ? Progression->RankScores[Rank - 1] : 0;
			Fraction = Next < 0 ? (MaxRank > 0 ? 1.0f : 0.0f) : FMath::Clamp(
				static_cast<float>(Progression->GetScore(PowerForms[Index]) - Previous) / FMath::Max(1, Next - Previous), 0.0f, 1.0f);
		}
		PowerBars[Index]->SetPercent(Fraction);
		PowerBars[Index]->SetToolTipText(FText::FromString(FString::Printf(TEXT("Power rank %d of %d. Defeat this family's enemies to grow its Aberration."), Rank, MaxRank)));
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
		// read only, the cards never take clicks
		AberrationButtons[Index]->SetIsEnabled(false);
		AberrationButtons[Index]->SetVisibility(ESlateVisibility::HitTestInvisible);
		AberrationStates[Index]->SetText(FText::FromString(Status));
		AberrationStates[Index]->SetColorAndOpacity(FSlateColor(bActive || bChanneling || bEquipped ? PowerColors[Index] : MutedColor));
		AberrationCards[Index]->SetBrushColor(bEquipped ? FLinearColor(.13f, .105f, .07f, .98f) : FLinearColor(.055f, .045f, .035f, 1));
		CooldownBars[Index]->SetPercent(Remaining > 0 ? 1.0f - Remaining / FMath::Max(CooldownPeaks[Index], .01f) : (bEquipped ? 1.0f : 0.0f));
	}
	if (AberrationHint)
	{
		AberrationHint->SetText(FText::FromString(TEXT("Your last devour sets the power / [RMB] use / [Q] hide HUD")));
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

		const EDevourForm Form = static_cast<EDevourForm>(i);
		const FDevourFormData* Data = Forms->Forms.Find(Form);
		const FText Name = Data ? Data->DisplayName : FText::FromString(TEXT("?"));
		const bool bActive = (Form == Current);
		FormCards[i]->SetBrushColor(bActive ? FLinearColor(.22f, .14f, .055f, .98f) : PanelColor);

		if (!Forms->IsFormUnlocked(Form))
		{
			Label->SetText(NSLOCTEXT("DevourHUD", "FormLockedLabel", "Locked"));
			Label->SetColorAndOpacity(FSlateColor(FLinearColor(0.3f, 0.3f, 0.3f, 0.5f)));
			continue;
		}

		Label->SetText(Name);
		Label->SetColorAndOpacity(FSlateColor(bActive ? FLinearColor(1.0f, 0.85f, 0.1f) : FLinearColor(0.5f, 0.5f, 0.5f, 0.7f)));
	}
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
