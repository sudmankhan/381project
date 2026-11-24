#include "DevourFormHUD.h"
#include "Blueprint/WidgetTree.h"
#include "Components/CanvasPanel.h"
#include "Components/CanvasPanelSlot.h"
#include "Components/HorizontalBox.h"
#include "Components/HorizontalBoxSlot.h"
#include "Components/TextBlock.h"
#include "Components/ProgressBar.h"
#include "DevourCharacter.h"
#include "Combat/DevourHealthComponent.h"
#include "Combat/DevourAberrationComponent.h"
#include "Combat/DevourWaveComponent.h"
#include "Combat/DevourProgressionComponent.h"
#include "GameFramework/GameModeBase.h"
#include "Engine/World.h"

namespace
{
	// has to match EDevourForm
	constexpr int32 NumForms = 5;
}

TSharedRef<SWidget> UDevourFormHUD::RebuildWidget()
{
	if (WidgetTree && !WidgetTree->RootWidget)
	{
		UCanvasPanel* Root = WidgetTree->ConstructWidget<UCanvasPanel>(UCanvasPanel::StaticClass(), TEXT("Root"));
		WidgetTree->RootWidget = Root;

		WaveLabel = WidgetTree->ConstructWidget<UTextBlock>(UTextBlock::StaticClass(), TEXT("WaveLabel"));
		FSlateFontInfo WaveFont = WaveLabel->GetFont();
		WaveFont.Size = 26;
		WaveLabel->SetFont(WaveFont);
		WaveLabel->SetColorAndOpacity(FSlateColor(FLinearColor(1.0f, 0.85f, 0.4f)));
		if (UCanvasPanelSlot* WaveSlot = Root->AddChildToCanvas(WaveLabel))
		{
			WaveSlot->SetAnchors(FAnchors(0.5f, 0.0f));
			WaveSlot->SetAlignment(FVector2D(0.5f, 0.0f));
			WaveSlot->SetPosition(FVector2D(0.0f, 35.0f));
			WaveSlot->SetAutoSize(true);
		}

		ProgressionLabel = WidgetTree->ConstructWidget<UTextBlock>(UTextBlock::StaticClass(), TEXT("ProgressionLabel"));
		FSlateFontInfo ProgressionFont = ProgressionLabel->GetFont();
		ProgressionFont.Size = 18;
		ProgressionLabel->SetFont(ProgressionFont);
		ProgressionLabel->SetColorAndOpacity(FSlateColor(FLinearColor(0.9f, 0.9f, 0.9f)));
		if (UCanvasPanelSlot* ProgressionSlot = Root->AddChildToCanvas(ProgressionLabel))
		{
			ProgressionSlot->SetAnchors(FAnchors(0.0f, 0.0f));
			ProgressionSlot->SetAlignment(FVector2D(0.0f, 0.0f));
			ProgressionSlot->SetPosition(FVector2D(30.0f, 30.0f));
			ProgressionSlot->SetAutoSize(true);
		}

		DevourPrompt = WidgetTree->ConstructWidget<UTextBlock>(UTextBlock::StaticClass(), TEXT("DevourPrompt"));
		FSlateFontInfo PromptFont = DevourPrompt->GetFont();
		PromptFont.Size = 22;
		DevourPrompt->SetFont(PromptFont);
		DevourPrompt->SetColorAndOpacity(FSlateColor(FLinearColor(1.0f, 0.35f, 0.3f)));
		DevourPrompt->SetVisibility(ESlateVisibility::Collapsed);
		if (UCanvasPanelSlot* PromptSlot = Root->AddChildToCanvas(DevourPrompt))
		{
			PromptSlot->SetAnchors(FAnchors(0.5f, 0.62f));
			PromptSlot->SetAlignment(FVector2D(0.5f, 0.5f));
			PromptSlot->SetAutoSize(true);
		}

		DevourBar = WidgetTree->ConstructWidget<UProgressBar>(UProgressBar::StaticClass(), TEXT("DevourBar"));
		DevourBar->SetFillColorAndOpacity(FLinearColor(0.9f, 0.1f, 0.1f));
		DevourBar->SetPercent(0.0f);
		DevourBar->SetVisibility(ESlateVisibility::Collapsed);
		if (UCanvasPanelSlot* BarSlot = Root->AddChildToCanvas(DevourBar))
		{
			BarSlot->SetAnchors(FAnchors(0.5f, 0.62f));
			BarSlot->SetAlignment(FVector2D(0.5f, 0.5f));
			BarSlot->SetPosition(FVector2D(0.0f, 36.0f));
			BarSlot->SetSize(FVector2D(280.0f, 14.0f));
		}

		RankBanner = WidgetTree->ConstructWidget<UTextBlock>(UTextBlock::StaticClass(), TEXT("RankBanner"));
		FSlateFontInfo BannerFont = RankBanner->GetFont();
		BannerFont.Size = 40;
		RankBanner->SetFont(BannerFont);
		RankBanner->SetColorAndOpacity(FSlateColor(FLinearColor(0.5f, 1.0f, 0.55f)));
		RankBanner->SetVisibility(ESlateVisibility::Collapsed);
		if (UCanvasPanelSlot* BannerSlot = Root->AddChildToCanvas(RankBanner))
		{
			BannerSlot->SetAnchors(FAnchors(0.5f, 0.25f));
			BannerSlot->SetAlignment(FVector2D(0.5f, 0.5f));
			BannerSlot->SetAutoSize(true);
		}

		UHorizontalBox* Row =WidgetTree->ConstructWidget<UHorizontalBox>(UHorizontalBox::StaticClass(), TEXT("FormRow"));
		if (UCanvasPanelSlot* RowSlot = Root->AddChildToCanvas(Row))
		{
			RowSlot->SetAnchors(FAnchors(0.5f, 1.0f));
			RowSlot->SetAlignment(FVector2D(0.5f, 1.0f));
			RowSlot->SetPosition(FVector2D(0.0f, -40.0f));
			RowSlot->SetAutoSize(true);
		}

		AberrationLabel = WidgetTree->ConstructWidget<UTextBlock>(UTextBlock::StaticClass(), TEXT("AberrationLabel"));
		FSlateFontInfo AberrationFont = AberrationLabel->GetFont();
		AberrationFont.Size = 22;
		AberrationLabel->SetFont(AberrationFont);
		if (UCanvasPanelSlot* LabelSlot = Root->AddChildToCanvas(AberrationLabel))
		{
			LabelSlot->SetAnchors(FAnchors(0.5f, 1.0f));
			LabelSlot->SetAlignment(FVector2D(0.5f, 1.0f));
			LabelSlot->SetPosition(FVector2D(0.0f, -95.0f));
			LabelSlot->SetAutoSize(true);
		}

		Labels.Reset();
		for (int32 i = 0; i < NumForms; ++i)
		{
			UTextBlock* Label = WidgetTree->ConstructWidget<UTextBlock>(UTextBlock::StaticClass());
			FSlateFontInfo Font = Label->GetFont();
			Font.Size = 26;
			Label->SetFont(Font);
			if (UHorizontalBoxSlot* LabelSlot = Row->AddChildToHorizontalBox(Label))
			{
				LabelSlot->SetPadding(FMargin(16.0f, 0.0f));
			}
			Labels.Add(Label);
		}
	}

	return Super::RebuildWidget();
}

void UDevourFormHUD::InitForForms(UDevourFormComponent* InForms)
{
	Forms = InForms;
	if (Forms)
	{
		Forms->OnFormChanged.AddDynamic(this, &UDevourFormHUD::HandleFormChanged);
		Forms->OnFormUnlocked.AddDynamic(this, &UDevourFormHUD::HandleFormChanged);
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
}

void UDevourFormHUD::NativeTick(const FGeometry& MyGeometry, float InDeltaTime)
{
	Super::NativeTick(MyGeometry, InDeltaTime);
	RefreshAberration();
	RefreshWave();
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
		DevourPrompt->SetText(NSLOCTEXT("DevourHUD", "DevourPrompt", "Hold [E] to devour"));
		DevourPrompt->SetVisibility(ESlateVisibility::HitTestInvisible);
	}
	else
	{
		DevourPrompt->SetVisibility(ESlateVisibility::Collapsed);
	}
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

void UDevourFormHUD::RefreshProgression()
{
	if (!Progression || !ProgressionLabel)
	{
		return;
	}

	// temp health readout, sits with the ranks until there's a real bar
	FString Text;
	if (Devourer && Devourer->GetHealth())
	{
		Text = FString::Printf(TEXT("HP: %.0f / %.0f\n"), Devourer->GetHealth()->GetHealth(), Devourer->GetHealth()->MaxHealth);
	}
	Text += FString::Printf(TEXT("Kills: %d   (+%.0f HP, +%.1f dmg)"), Progression->GetTotalKills(), Progression->GetBonusMaxHealth(), Progression->GetBonusDamage());

	// one line per class, named after the aberration it grows
	const EDevourForm Classes[] = { EDevourForm::Executioner, EDevourForm::Beast, EDevourForm::Mauler, EDevourForm::Bulwark };
	const UEnum* AberrationEnum = StaticEnum<EDevourAberration>();
	for (const EDevourForm Class : Classes)
	{
		const EDevourAberration Aberration = UDevourProgressionComponent::AberrationForClass(Class);
		const FString Name = AberrationEnum ? AberrationEnum->GetNameStringByValue(static_cast<int64>(Aberration)) : TEXT("?");
		const int32 Next = Progression->GetNextRankScore(Class);
		const FString Progress = Next >= 0 ? FString::Printf(TEXT("%d/%d"), Progression->GetScore(Class), Next) : FString::Printf(TEXT("%d MAX"), Progression->GetScore(Class));
		Text += FString::Printf(TEXT("\n%s: rank %d/%d   %s"), *Name, Progression->GetRank(Class), Progression->GetMaxRank(), *Progress);
	}
	ProgressionLabel->SetText(FText::FromString(Text));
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
	case EDevourWaveState::AwaitingDevour: Text = TEXT("Devour the elite to continue (hold E)"); break;
	case EDevourWaveState::SpawnBlocked: Text = TEXT("Wave paused: enemy spawn locations blocked"); break;
	case EDevourWaveState::BetweenWaves:
		Text = FString::Printf(TEXT("Wave %d cleared! Next wave in %.0fs"), Waves->GetCurrentWave(), FMath::CeilToFloat(Waves->GetNextWaveTimeRemaining()));
		break;
	default:
		Text = FString::Printf(TEXT("Wave %d / %d   |   %d enemies remaining"), Waves->GetCurrentWave(), Waves->GetTotalWaves(), Waves->GetEnemiesRemaining());
		break;
	}
	WaveLabel->SetText(FText::FromString(Text));
}

void UDevourFormHUD::RefreshAberration()
{
	if (!Aberrations || !AberrationLabel)
	{
		return;
	}

	const FDevourAberrationData* Data = Aberrations->GetEquippedData();
	if (!Data)
	{
		AberrationLabel->SetText(NSLOCTEXT("DevourHUD", "AberrationNone", "[RMB] no aberration"));
		AberrationLabel->SetColorAndOpacity(FSlateColor(FLinearColor(0.5f, 0.5f, 0.5f, 0.7f)));
		return;
	}

	const EDevourAberration Equipped = Aberrations->GetEquipped();
	FText Status;
	FLinearColor Color = FLinearColor(0.5f, 0.5f, 0.5f, 0.7f);
	if (Aberrations->IsAberrationActive())
	{
		Status = NSLOCTEXT("DevourHUD", "AberrationActive", "active");
		Color = FLinearColor(1.0f, 0.4f, 0.1f);
	}
	else if (const float Remaining = Aberrations->GetCooldownRemaining(Equipped); Remaining > 0.0f)
	{
		Status = FText::FromString(FString::Printf(TEXT("%.1fs"), Remaining));
	}
	else
	{
		Status = NSLOCTEXT("DevourHUD", "AberrationReady", "ready");
		Color = FLinearColor(0.4f, 1.0f, 0.5f);
	}

	AberrationLabel->SetText(FText::Format(NSLOCTEXT("DevourHUD", "AberrationLabel", "[RMB] {0}: {1}"), Data->DisplayName, Status));
	AberrationLabel->SetColorAndOpacity(FSlateColor(Color));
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

		if (!Forms->IsFormUnlocked(Form))
		{
			Label->SetText(FText::Format(NSLOCTEXT("DevourHUD", "FormLocked", "[{0}] ???"), FText::AsNumber(i)));
			Label->SetColorAndOpacity(FSlateColor(FLinearColor(0.3f, 0.3f, 0.3f, 0.5f)));
			continue;
		}

		Label->SetText(FText::Format(NSLOCTEXT("DevourHUD", "FormLabel", "[{0}] {1}"), FText::AsNumber(i), Name));
		Label->SetColorAndOpacity(FSlateColor(bActive ? FLinearColor(1.0f, 0.85f, 0.1f) : FLinearColor(0.5f, 0.5f, 0.5f, 0.7f)));
	}
}
