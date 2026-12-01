#include "DevourMenuWidget.h"
#include "Core/DevourGameInstance.h"
#include "Blueprint/WidgetTree.h"
#include "Brushes/SlateColorBrush.h"
#include "Components/Border.h"
#include "Components/ButtonSlot.h"
#include "Components/TextBlock.h"
#include "Components/VerticalBox.h"
#include "Components/VerticalBoxSlot.h"
#include "Components/WidgetSwitcher.h"

void UDevourLevelButton::Init(int32 InIndex)
{
	LevelIndex = InIndex;
	OnClicked.AddDynamic(this, &UDevourLevelButton::HandleClicked);
}

void UDevourLevelButton::HandleClicked()
{
	OnChosen.Broadcast(LevelIndex);
}

UTextBlock* UDevourMenuWidget::MakeText(const FText& Text, int32 Size)
{
	UTextBlock* Block = WidgetTree->ConstructWidget<UTextBlock>(UTextBlock::StaticClass());
	Block->SetText(Text);
	FSlateFontInfo Font = Block->GetFont();
	Font.Size = Size;
	Block->SetFont(Font);
	return Block;
}

UButton* UDevourMenuWidget::MakeButton(const FText& Label)
{
	UButton* Button = WidgetTree->ConstructWidget<UButton>(UButton::StaticClass());
	if (UButtonSlot* Content = Cast<UButtonSlot>(Button->AddChild(MakeText(Label, 28))))
	{
		Content->SetPadding(FMargin(48.0f, 10.0f));
	}
	return Button;
}

void UDevourMenuWidget::AddCentered(UVerticalBox* Box, UWidget* Child, float BottomPad)
{
	if (UVerticalBoxSlot* Row = Box->AddChildToVerticalBox(Child))
	{
		Row->SetHorizontalAlignment(HAlign_Center);
		Row->SetPadding(FMargin(0.0f, 0.0f, 0.0f, BottomPad));
	}
}

TSharedRef<SWidget> UDevourMenuWidget::RebuildWidget()
{
	if (WidgetTree && !WidgetTree->RootWidget)
	{
		// dark backdrop, content centered
		UBorder* Root = WidgetTree->ConstructWidget<UBorder>(UBorder::StaticClass(), TEXT("Root"));
		Root->SetBrush(FSlateColorBrush(FLinearColor(0.02f, 0.02f, 0.03f, 1.0f)));
		Root->SetHorizontalAlignment(HAlign_Center);
		Root->SetVerticalAlignment(VAlign_Center);
		WidgetTree->RootWidget = Root;

		Pages = WidgetTree->ConstructWidget<UWidgetSwitcher>(UWidgetSwitcher::StaticClass(), TEXT("Pages"));
		Root->AddChild(Pages);

		// main
		UVerticalBox* Main = WidgetTree->ConstructWidget<UVerticalBox>(UVerticalBox::StaticClass());
		AddCentered(Main, MakeText(FText::FromString(TEXT("DEVOUR")), 96), 48.0f);
		UButton* Play = MakeButton(FText::FromString(TEXT("Play")));
		Play->OnClicked.AddDynamic(this, &UDevourMenuWidget::OnPlayClicked);
		AddCentered(Main, Play, 16.0f);
		UButton* Help = MakeButton(FText::FromString(TEXT("Help")));
		Help->OnClicked.AddDynamic(this, &UDevourMenuWidget::OnHelpClicked);
		AddCentered(Main, Help, 0.0f);
		Pages->AddChild(Main);

		// help. keep in sync with the input setup in DevourCharacter
		UVerticalBox* HelpPage = WidgetTree->ConstructWidget<UVerticalBox>(UVerticalBox::StaticClass());
		AddCentered(HelpPage, MakeText(FText::FromString(TEXT("Help")), 56), 24.0f);
		AddCentered(HelpPage, MakeText(FText::FromString(TEXT(
			"Move: W A S D\n"
			"Look: Mouse\n"
			"Jump: Space\n"
			"Attack: Left Mouse / Right Trigger\n"
			"Aberration: Right Mouse / Left Trigger\n"
			"Roll: Left Shift (dodges hits briefly, 5 second cooldown)\n"
			"Devour an elite corpse: Hold E\n"
			"Show / hide the HUD: Q\n"
			"Interact (level exit) / skip a corpse: F\n"
			"Switch form: 0-4 once unlocked (Base, Executioner, Beast, Mauler, Bulwark)\n"
			"\n"
			"Clear a wave to unlock its forms. Devour an elite to take its aberration.\n"
			"Skip a corpse with F instead: heal a little and gain +10% damage (stacks, resets each level).\n"
			"\n"
			"Debug keys\n"
			"K: Unlock all forms and aberrations\n"
			"Z X C V: Equip Cleave, Feast, Quake, Carapace\n"
			"B: Empty the aberration slot\n"
			"O: Show attack range\n"
			"P: Show player stats\n"
			"U: Unlock next level (on level select)")), 24), 32.0f);
		UButton* HelpBack = MakeButton(FText::FromString(TEXT("Back")));
		HelpBack->OnClicked.AddDynamic(this, &UDevourMenuWidget::OnBackClicked);
		AddCentered(HelpPage, HelpBack, 0.0f);
		Pages->AddChild(HelpPage);

		// level select, buttons get filled in RefreshLevelList
		UVerticalBox* Levels = WidgetTree->ConstructWidget<UVerticalBox>(UVerticalBox::StaticClass());
		AddCentered(Levels, MakeText(FText::FromString(TEXT("Select Level")), 56), 24.0f);
		LevelList = WidgetTree->ConstructWidget<UVerticalBox>(UVerticalBox::StaticClass());
		AddCentered(Levels, LevelList, 24.0f);
		AddCentered(Levels, MakeText(FText::FromString(TEXT("[U] unlock next level (debug)")), 18), 24.0f);
		UButton* LevelsBack = MakeButton(FText::FromString(TEXT("Back")));
		LevelsBack->OnClicked.AddDynamic(this, &UDevourMenuWidget::OnBackClicked);
		AddCentered(Levels, LevelsBack, 0.0f);
		Pages->AddChild(Levels);

		Pages->SetActiveWidgetIndex(PageMain);
	}

	return Super::RebuildWidget();
}

void UDevourMenuWidget::NativeConstruct()
{
	Super::NativeConstruct();

	if (UDevourGameInstance* GI = Cast<UDevourGameInstance>(GetGameInstance()))
	{
		// construct can run more than once, unique avoids double binds
		GI->OnUnlocksChanged.AddUniqueDynamic(this, &UDevourMenuWidget::HandleUnlocksChanged);
	}
	RefreshLevelList();
}

void UDevourMenuWidget::NativeDestruct()
{
	if (UDevourGameInstance* GI = Cast<UDevourGameInstance>(GetGameInstance()))
	{
		GI->OnUnlocksChanged.RemoveDynamic(this, &UDevourMenuWidget::HandleUnlocksChanged);
	}
	Super::NativeDestruct();
}

void UDevourMenuWidget::RefreshLevelList()
{
	const UDevourGameInstance* GI = Cast<UDevourGameInstance>(GetGameInstance());
	if (!LevelList || !GI)
	{
		return;
	}

	LevelList->ClearChildren();
	for (int32 i = 0; i < GI->Levels.Num(); ++i)
	{
		const bool bUnlocked = GI->IsLevelUnlocked(i);

		UDevourLevelButton* Button = WidgetTree->ConstructWidget<UDevourLevelButton>(UDevourLevelButton::StaticClass());
		const FText Label = bUnlocked
			? FText::Format(NSLOCTEXT("DevourMenu", "LevelOpen", "{0}. {1}"), FText::AsNumber(i + 1), GI->Levels[i].DisplayName)
			: FText::Format(NSLOCTEXT("DevourMenu", "LevelLocked", "{0}. {1} (locked)"), FText::AsNumber(i + 1), GI->Levels[i].DisplayName);
		if (UButtonSlot* Content = Cast<UButtonSlot>(Button->AddChild(MakeText(Label, 28))))
		{
			Content->SetPadding(FMargin(48.0f, 10.0f));
		}

		Button->Init(i);
		Button->OnChosen.AddDynamic(this, &UDevourMenuWidget::HandleLevelChosen);
		Button->SetIsEnabled(bUnlocked);

		AddCentered(LevelList, Button, 12.0f);
	}
}

void UDevourMenuWidget::OnPlayClicked()
{
	Pages->SetActiveWidgetIndex(PageLevels);
}

void UDevourMenuWidget::OnHelpClicked()
{
	Pages->SetActiveWidgetIndex(PageHelp);
}

void UDevourMenuWidget::OnBackClicked()
{
	Pages->SetActiveWidgetIndex(PageMain);
}

void UDevourMenuWidget::HandleLevelChosen(int32 LevelIndex)
{
	if (UDevourGameInstance* GI = Cast<UDevourGameInstance>(GetGameInstance()))
	{
		GI->OpenLevelByIndex(LevelIndex);
	}
}

void UDevourMenuWidget::HandleUnlocksChanged()
{
	RefreshLevelList();
}
