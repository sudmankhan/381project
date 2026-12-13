#include "DevourMenuWidget.h"
#include "DevourUIStyle.h"
#include "Components/Image.h"
#include "Components/Overlay.h"
#include "Components/OverlaySlot.h"
#include "Components/ScaleBox.h"
#include "Components/SizeBox.h"
#include "Components/WidgetSwitcherSlot.h"
#include "Core/DevourGameInstance.h"
#include "Bot/DevourBotSubsystem.h"
#include "Audio/DevourAudio.h"
#include "Blueprint/WidgetTree.h"
#include "Brushes/SlateColorBrush.h"
#include "Engine/Texture2D.h"
#include "Misc/PackageName.h"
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
	DevourAudio::Play2D(this, DevourAudio::ESound::UiClick);
	OnChosen.Broadcast(LevelIndex);
}

void UDevourMenuWidget::PlayHover()
{
	DevourAudio::Play2D(this, DevourAudio::ESound::UiHover);
}

void UDevourMenuWidget::PlayClick()
{
	DevourAudio::Play2D(this, DevourAudio::ESound::UiClick);
}

UTextBlock* UDevourMenuWidget::MakeText(const FText& Text, int32 Size)
{
	UTextBlock* Block = WidgetTree->ConstructWidget<UTextBlock>(UTextBlock::StaticClass());
	Block->SetText(Text);
	FSlateFontInfo Font = Block->GetFont();
	Font.Size = Size;
	Block->SetFont(Font);
	Block->SetColorAndOpacity(FSlateColor(DevourUI::Bone));
	Block->SetShadowOffset(FVector2D(1.0f, 2.0f));
	Block->SetShadowColorAndOpacity(FLinearColor(0.0f, 0.0f, 0.0f, 0.8f));
	return Block;
}

UButton* UDevourMenuWidget::MakeButton(const FText& Label)
{
	UButton* Button = WidgetTree->ConstructWidget<UButton>(UButton::StaticClass());
	if (UButtonSlot* Content = Cast<UButtonSlot>(Button->AddChild(MakeText(Label, 28))))
	{
		Content->SetPadding(FMargin(64.0f, 20.0f));
	}
	DevourUI::StyleButton(Button);
	Button->OnHovered.AddDynamic(this, &UDevourMenuWidget::PlayHover);
	Button->OnClicked.AddDynamic(this, &UDevourMenuWidget::PlayClick);
	return Button;
}

USizeBox* UDevourMenuWidget::Sized(UWidget* Child, float Width, float Height)
{
	USizeBox* Box = WidgetTree->ConstructWidget<USizeBox>(USizeBox::StaticClass());
	Box->SetMinDesiredWidth(Width);
	Box->SetMinDesiredHeight(Height);
	Box->AddChild(Child);
	return Box;
}

UWidget* UDevourMenuWidget::MakePanel(UWidget* Child)
{
	UBorder* Panel = WidgetTree->ConstructWidget<UBorder>(UBorder::StaticClass());
	Panel->SetBrush(DevourUI::BoxBrush(TEXT("T_Menu_Panel"), FMargin(0.13f, 0.19f)));
	Panel->SetPadding(FMargin(128.0f, 64.0f));
	Panel->SetContent(Child);
	return Panel;
}

void UDevourMenuWidget::AddPage(UWidget* Page, EHorizontalAlignment Align, const FMargin& PagePadding)
{
	if (UWidgetSwitcherSlot* PageSlot = Cast<UWidgetSwitcherSlot>(Pages->AddChild(Page)))
	{
		PageSlot->SetHorizontalAlignment(Align);
		PageSlot->SetVerticalAlignment(VAlign_Center);
		PageSlot->SetPadding(PagePadding);
	}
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
		// dark fill, the splash art over it if there is one, then the pages
		UOverlay* Root = WidgetTree->ConstructWidget<UOverlay>(UOverlay::StaticClass(), TEXT("Root"));
		WidgetTree->RootWidget = Root;

		auto Fill = [Root](UWidget* Child)
		{
			UOverlaySlot* FillSlot = Root->AddChildToOverlay(Child);
			FillSlot->SetHorizontalAlignment(HAlign_Fill);
			FillSlot->SetVerticalAlignment(VAlign_Fill);
		};

		UBorder* Shade = WidgetTree->ConstructWidget<UBorder>(UBorder::StaticClass(), TEXT("Shade"));
		Shade->SetBrush(FSlateColorBrush(FLinearColor(0.02f, 0.02f, 0.03f, 1.0f)));
		Fill(Shade);

		// optional splash art: import a texture at this path and it shows, no code change. without it the dark fill is the background
		if (FPackageName::DoesPackageExist(TEXT("/Game/Devour/UI/Textures/T_Menu_Background")))
		{
			if (const UTexture2D* Splash = DevourUI::Texture(TEXT("T_Menu_Background")))
			{
				// cover the screen at any aspect ratio, cropping the art instead of stretching it
				UScaleBox* Cover = WidgetTree->ConstructWidget<UScaleBox>(UScaleBox::StaticClass(), TEXT("Cover"));
				Cover->SetStretch(EStretch::ScaleToFill);
				Cover->SetClipping(EWidgetClipping::ClipToBounds);
				UImage* Art = WidgetTree->ConstructWidget<UImage>(UImage::StaticClass(), TEXT("Art"));
				Art->SetBrush(DevourUI::ImageBrush(TEXT("T_Menu_Background"), FVector2D(Splash->GetImportedSize())));
				Cover->AddChild(Art);
				Fill(Cover);
			}
		}

		Pages = WidgetTree->ConstructWidget<UWidgetSwitcher>(UWidgetSwitcher::StaticClass(), TEXT("Pages"));
		Fill(Pages);

		// main
		UVerticalBox* Main = WidgetTree->ConstructWidget<UVerticalBox>(UVerticalBox::StaticClass());
		if (const UTexture2D* Title = DevourUI::Texture(TEXT("T_Menu_Logo")))
		{
			UImage* Logo = WidgetTree->ConstructWidget<UImage>(UImage::StaticClass(), TEXT("Logo"));
			// fixed width, height follows the art. imported size, because GetSizeX is a square placeholder while the editor is still building the texture
			const FIntPoint Size = Title->GetImportedSize();
			Logo->SetBrush(DevourUI::ImageBrush(TEXT("T_Menu_Logo"), FVector2D(800.0f, 800.0f * Size.Y / FMath::Max(Size.X, 1))));
			AddCentered(Main, Logo, 80.0f);
		}
		else
		{
			AddCentered(Main, MakeText(FText::FromString(TEXT("DEVOUR")), 96), 48.0f);
		}
		UButton* Play = MakeButton(FText::FromString(TEXT("Play")));
		Play->OnClicked.AddDynamic(this, &UDevourMenuWidget::OnPlayClicked);
		AddCentered(Main, Sized(Play, 420.0f, 88.0f), 16.0f);
		UButton* Help = MakeButton(FText::FromString(TEXT("Help")));
		Help->OnClicked.AddDynamic(this, &UDevourMenuWidget::OnHelpClicked);
		AddCentered(Main, Sized(Help, 420.0f, 88.0f), 16.0f);
		UButton* Bot = MakeButton(FText::FromString(TEXT("Watch Bot")));
		Bot->OnClicked.AddDynamic(this, &UDevourMenuWidget::OnBotClicked);
		AddCentered(Main, Sized(Bot, 420.0f, 88.0f), 0.0f);
		// title centered on screen with the buttons stacked under it
		AddPage(Main, HAlign_Center, FMargin(0.0f));

		// help. keep in sync with the input setup in DevourCharacter
		UVerticalBox* HelpPage = WidgetTree->ConstructWidget<UVerticalBox>(UVerticalBox::StaticClass());
		AddCentered(HelpPage, MakeText(FText::FromString(TEXT("Help")), 56), 24.0f);
		AddCentered(HelpPage, MakeText(FText::FromString(TEXT(
			"Move: W A S D\n"
			"Look: Mouse\n"
			"Attack: LMB\n"
			"Aberration: RMB\n"
			"Dodge Roll: Left Shift (4s)\n"
			"Devour: Hold E\n"
			"Show / hide HUD: Q\n"
			"Skills: Tab\n"
			"Interact (level exit) / skip a corpse: F\n"
			"Switch form: 1-4 (Executioner, Beast, Mauler, Bulwark)\n"
			"\n"
			"Clear a wave to unlock its forms. Devour an elite to take its aberration.\n"
			"You can skip Devouring with F to heal and gain +10% damage.\n"
			"\n"
			"Debug keys\n"
			"K: Unlock all forms and aberrations\n"
			"Z X C V: Equip Cleave, Feast, Quake, Carapace (after all forms are unlocked)\n"
			"B: Empty the aberration slot\n"
			"O: Show attack range\n"
			"P: Show player stats\n"
			"U: Unlock next level (on level select)")), 18), 24.0f);
		UButton* HelpBack = MakeButton(FText::FromString(TEXT("Back")));
		HelpBack->OnClicked.AddDynamic(this, &UDevourMenuWidget::OnBackClicked);
		AddCentered(HelpPage, Sized(HelpBack, 300.0f, 76.0f), 0.0f);
		AddPage(MakePanel(HelpPage), HAlign_Center, FMargin(0.0f));

		// level select, buttons get filled in RefreshLevelList
		UVerticalBox* Levels = WidgetTree->ConstructWidget<UVerticalBox>(UVerticalBox::StaticClass());
		AddCentered(Levels, MakeText(FText::FromString(TEXT("Select Level")), 56), 24.0f);
		LevelList = WidgetTree->ConstructWidget<UVerticalBox>(UVerticalBox::StaticClass());
		AddCentered(Levels, LevelList, 24.0f);
		AddCentered(Levels, MakeText(FText::FromString(TEXT("[U] unlock next level (debug)")), 18), 24.0f);
		UButton* LevelsBack = MakeButton(FText::FromString(TEXT("Back")));
		LevelsBack->OnClicked.AddDynamic(this, &UDevourMenuWidget::OnBackClicked);
		AddCentered(Levels, Sized(LevelsBack, 300.0f, 76.0f), 0.0f);
		AddPage(MakePanel(Levels), HAlign_Center, FMargin(0.0f));

		// bot difficulty, picking one starts a fresh run from the tutorial
		UVerticalBox* BotPage = WidgetTree->ConstructWidget<UVerticalBox>(UVerticalBox::StaticClass());
		AddCentered(BotPage, MakeText(FText::FromString(TEXT("Watch Bot")), 56), 12.0f);
		AddCentered(BotPage, MakeText(FText::FromString(TEXT("Plays the whole game from the start. F9 takes you back here.")), 18), 24.0f);
		UButton* Novice = MakeButton(FText::FromString(TEXT("Novice")));
		Novice->OnClicked.AddDynamic(this, &UDevourMenuWidget::OnBotNovice);
		AddCentered(BotPage, Sized(Novice, 420.0f, 88.0f), 12.0f);
		UButton* Skilled = MakeButton(FText::FromString(TEXT("Skilled")));
		Skilled->OnClicked.AddDynamic(this, &UDevourMenuWidget::OnBotSkilled);
		AddCentered(BotPage, Sized(Skilled, 420.0f, 88.0f), 12.0f);
		UButton* Master = MakeButton(FText::FromString(TEXT("Master")));
		Master->OnClicked.AddDynamic(this, &UDevourMenuWidget::OnBotMaster);
		AddCentered(BotPage, Sized(Master, 420.0f, 88.0f), 24.0f);
		UButton* BotBack = MakeButton(FText::FromString(TEXT("Back")));
		BotBack->OnClicked.AddDynamic(this, &UDevourMenuWidget::OnBackClicked);
		AddCentered(BotPage, Sized(BotBack, 300.0f, 76.0f), 0.0f);
		AddPage(MakePanel(BotPage), HAlign_Center, FMargin(0.0f));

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
			Content->SetPadding(FMargin(96.0f, 24.0f));
		}

		DevourUI::StyleLevelButton(Button);
		Button->Init(i);
		Button->OnChosen.AddDynamic(this, &UDevourMenuWidget::HandleLevelChosen);
		Button->SetIsEnabled(bUnlocked);

		AddCentered(LevelList, Sized(Button, 720.0f, 96.0f), 12.0f);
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

void UDevourMenuWidget::OnBotClicked()
{
	Pages->SetActiveWidgetIndex(PageBot);
}

void UDevourMenuWidget::OnBotNovice()
{
	GetGameInstance()->GetSubsystem<UDevourBotSubsystem>()->StartRun(EDevourBotSkill::Novice);
}

void UDevourMenuWidget::OnBotSkilled()
{
	GetGameInstance()->GetSubsystem<UDevourBotSubsystem>()->StartRun(EDevourBotSkill::Skilled);
}

void UDevourMenuWidget::OnBotMaster()
{
	GetGameInstance()->GetSubsystem<UDevourBotSubsystem>()->StartRun(EDevourBotSkill::Master);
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
