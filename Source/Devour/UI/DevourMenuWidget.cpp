#include "DevourMenuWidget.h"
#include "DevourUIStyle.h"
#include "DevourSettingsPanel.h"
#include "Kismet/KismetSystemLibrary.h"
#include "Components/HorizontalBox.h"
#include "Components/HorizontalBoxSlot.h"
#include "Components/Image.h"
#include "Components/Overlay.h"
#include "Components/OverlaySlot.h"
#include "Components/ScaleBox.h"
#include "Components/ScaleBoxSlot.h"
#include "Components/SizeBox.h"
#include "Components/WidgetSwitcherSlot.h"
#include "Core/DevourGameInstance.h"
#include "Bot/DevourBotSubsystem.h"
#include "Audio/DevourAudio.h"
#include "Blueprint/WidgetTree.h"
#include "Brushes/SlateColorBrush.h"
#include "Engine/Texture2D.h"
#include "FileMediaSource.h"
#include "MediaPlayer.h"
#include "MediaSoundComponent.h"
#include "MediaTexture.h"
#include "Misc/Paths.h"
#include "TimerManager.h"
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
	Font.LetterSpacing = 80;
	Block->SetFont(Font);
	DevourUI::UseStoryFont(Block);
	Block->SetColorAndOpacity(FSlateColor(DevourUI::Bone));
	Block->SetShadowOffset(FVector2D(1.0f, 2.0f));
	Block->SetShadowColorAndOpacity(FLinearColor(0.0f, 0.0f, 0.0f, 0.8f));
	return Block;
}

UButton* UDevourMenuWidget::MakeButton(const FText& Label)
{
	UButton* Button = WidgetTree->ConstructWidget<UButton>(UButton::StaticClass());
	UTextBlock* Text = MakeText(Label.ToUpper(), 26);
	// the button style drives the color, so hover can light the words up
	Text->SetColorAndOpacity(FSlateColor::UseForeground());
	FSlateFontInfo Font = Text->GetFont();
	Font.LetterSpacing = 320;
	Text->SetFont(Font);
	if (UButtonSlot* Content = Cast<UButtonSlot>(Button->AddChild(Text)))
	{
		Content->SetPadding(FMargin(64.0f, 12.0f));
	}
	DevourUI::StyleTextButton(Button);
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

void UDevourMenuWidget::AddPage(UWidget* Page)
{
	if (UWidgetSwitcherSlot* PageSlot = Cast<UWidgetSwitcherSlot>(Pages->AddChild(Page)))
	{
		PageSlot->SetHorizontalAlignment(HAlign_Center);
		PageSlot->SetVerticalAlignment(VAlign_Center);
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
		// black, the title video pinned left over it, then the pages in the dark right side
		UOverlay* Root = WidgetTree->ConstructWidget<UOverlay>(UOverlay::StaticClass(), TEXT("Root"));
		WidgetTree->RootWidget = Root;

		auto Fill = [Root](UWidget* Child)
		{
			UOverlaySlot* FillSlot = Root->AddChildToOverlay(Child);
			FillSlot->SetHorizontalAlignment(HAlign_Fill);
			FillSlot->SetVerticalAlignment(VAlign_Fill);
		};

		UBorder* Shade = WidgetTree->ConstructWidget<UBorder>(UBorder::StaticClass(), TEXT("Shade"));
		Shade->SetBrush(FSlateColorBrush(FLinearColor::Black));
		Fill(Shade);

		// fit and not fill, so the head is never cropped. wider screens just get more black on the right
		UScaleBox* Screen = WidgetTree->ConstructWidget<UScaleBox>(UScaleBox::StaticClass(), TEXT("Screen"));
		Screen->SetStretch(EStretch::ScaleToFit);
		// intro sits on top of the idle loop and gets out of the way when it ends
		UOverlay* Clips = WidgetTree->ConstructWidget<UOverlay>(UOverlay::StaticClass(), TEXT("Clips"));
		Clips->AddChildToOverlay(MakeVideoImage(IdleTexture));
		IntroImage = MakeVideoImage(IntroTexture);
		Clips->AddChildToOverlay(IntroImage);
		if (UScaleBoxSlot* VideoSlot = Cast<UScaleBoxSlot>(Screen->AddChild(Clips)))
		{
			VideoSlot->SetHorizontalAlignment(HAlign_Left);
			VideoSlot->SetVerticalAlignment(VAlign_Center);
		}
		Fill(Screen);

		Pages = WidgetTree->ConstructWidget<UWidgetSwitcher>(UWidgetSwitcher::StaticClass(), TEXT("Pages"));

		UHorizontalBox* Columns = WidgetTree->ConstructWidget<UHorizontalBox>(UHorizontalBox::StaticClass(), TEXT("Columns"));
		auto AddColumn = [Columns](UWidget* Child, float Share)
		{
			UHorizontalBoxSlot* Column = Columns->AddChildToHorizontalBox(Child);
			FSlateChildSize Size(ESlateSizeRule::Fill);
			Size.Value = Share;
			Column->SetSize(Size);
			Column->SetVerticalAlignment(VAlign_Fill);
		};
		AddColumn(WidgetTree->ConstructWidget<UOverlay>(UOverlay::StaticClass()), 0.42f);
		AddColumn(Pages, 0.58f);
		Fill(Columns);

		// main
		UVerticalBox* Main = WidgetTree->ConstructWidget<UVerticalBox>(UVerticalBox::StaticClass());
		if (const UTexture2D* Title = DevourUI::Texture(TEXT("T_Menu_Logo")))
		{
			UImage* Logo = WidgetTree->ConstructWidget<UImage>(UImage::StaticClass(), TEXT("Logo"));
			// fixed width, height follows the art. imported size, because GetSizeX is a square placeholder while the editor is still building the texture
			const FIntPoint Size = Title->GetImportedSize();
			Logo->SetBrush(DevourUI::ImageBrush(TEXT("T_Menu_Logo"), FVector2D(640.0f, 640.0f * Size.Y / FMath::Max(Size.X, 1))));
			AddCentered(Main, Logo, 96.0f);
		}
		else
		{
			AddCentered(Main, MakeText(FText::FromString(TEXT("DEVOUR")), 96), 48.0f);
		}
		UButton* Play = MakeButton(FText::FromString(TEXT("Play")));
		Play->OnClicked.AddDynamic(this, &UDevourMenuWidget::OnPlayClicked);
		AddCentered(Main, Sized(Play, 420.0f, 68.0f), 12.0f);
		UButton* Help = MakeButton(FText::FromString(TEXT("Help")));
		Help->OnClicked.AddDynamic(this, &UDevourMenuWidget::OnHelpClicked);
		AddCentered(Main, Sized(Help, 420.0f, 68.0f), 12.0f);
		UButton* Settings = MakeButton(FText::FromString(TEXT("Settings")));
		Settings->OnClicked.AddDynamic(this, &UDevourMenuWidget::OnSettingsClicked);
		AddCentered(Main, Sized(Settings, 420.0f, 68.0f), 12.0f);
		UButton* Exit = MakeButton(FText::FromString(TEXT("Exit")));
		Exit->OnClicked.AddDynamic(this, &UDevourMenuWidget::OnExitClicked);
		AddCentered(Main, Sized(Exit, 420.0f, 68.0f), 0.0f);
		AddPage(Main);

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
		AddPage(HelpPage);

		// level select, buttons get filled in RefreshLevelList
		UVerticalBox* Levels = WidgetTree->ConstructWidget<UVerticalBox>(UVerticalBox::StaticClass());
		AddCentered(Levels, MakeText(FText::FromString(TEXT("Select Level")), 56), 24.0f);
		LevelList = WidgetTree->ConstructWidget<UVerticalBox>(UVerticalBox::StaticClass());
		AddCentered(Levels, LevelList, 24.0f);
		AddCentered(Levels, MakeText(FText::FromString(TEXT("[U] unlock next level (debug)")), 18), 24.0f);
		UButton* LevelsBack = MakeButton(FText::FromString(TEXT("Back")));
		LevelsBack->OnClicked.AddDynamic(this, &UDevourMenuWidget::OnBackClicked);
		AddCentered(Levels, Sized(LevelsBack, 300.0f, 76.0f), 0.0f);
		AddPage(Levels);

		// settings. watch bot is tucked in here, off the front page
		UVerticalBox* SettingsPage = WidgetTree->ConstructWidget<UVerticalBox>(UVerticalBox::StaticClass());
		AddCentered(SettingsPage, MakeText(FText::FromString(TEXT("Settings")), 56), 24.0f);
		AddCentered(SettingsPage, Sized(WidgetTree->ConstructWidget<UDevourSettingsPanel>(), 720.0f, 0.0f), 32.0f);
		UButton* Bot = MakeButton(FText::FromString(TEXT("Watch Bot")));
		Bot->OnClicked.AddDynamic(this, &UDevourMenuWidget::OnBotClicked);
		AddCentered(SettingsPage, Sized(Bot, 420.0f, 68.0f), 12.0f);
		UButton* SettingsBack = MakeButton(FText::FromString(TEXT("Back")));
		SettingsBack->OnClicked.AddDynamic(this, &UDevourMenuWidget::OnBackClicked);
		AddCentered(SettingsPage, Sized(SettingsBack, 300.0f, 76.0f), 0.0f);
		AddPage(SettingsPage);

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
		// one step back up, to settings
		BotBack->OnClicked.AddDynamic(this, &UDevourMenuWidget::OnSettingsClicked);
		AddCentered(BotPage, Sized(BotBack, 300.0f, 76.0f), 0.0f);
		AddPage(BotPage);

		Pages->SetActiveWidgetIndex(PageMain);
	}

	DevourUI::ApplyGameFont(WidgetTree);
	return Super::RebuildWidget();
}

void UDevourMenuWidget::NativeConstruct()
{
	Super::NativeConstruct();

	if (UDevourGameInstance* GI = Cast<UDevourGameInstance>(GetGameInstance()))
	{
		// construct can run more than once, unique avoids double binds
		GI->OnUnlocksChanged.AddUniqueDynamic(this, &UDevourMenuWidget::HandleUnlocksChanged);
		GI->OnVolumesChanged.Remove(VolumeHandle);
		VolumeHandle = GI->OnVolumesChanged.AddUObject(this, &UDevourMenuWidget::ApplyVideoVolume);
	}
	RefreshLevelList();
	StartVideo();
}

void UDevourMenuWidget::NativeDestruct()
{
	StopVideo();
	if (UDevourGameInstance* GI = Cast<UDevourGameInstance>(GetGameInstance()))
	{
		GI->OnUnlocksChanged.RemoveDynamic(this, &UDevourMenuWidget::HandleUnlocksChanged);
		GI->OnVolumesChanged.Remove(VolumeHandle);
	}
	Super::NativeDestruct();
}

UImage* UDevourMenuWidget::MakeVideoImage(TObjectPtr<UMediaTexture>& Texture)
{
	// no auto clear, the last frame has to stay up through the handover
	Texture = NewObject<UMediaTexture>(this);
	Texture->NewStyleOutput = true;
	Texture->ClearColor = FLinearColor::Black;
	Texture->AutoClear = false;
	Texture->UpdateResource();

	FSlateBrush Brush;
	Brush.SetResourceObject(Texture);
	Brush.ImageSize = FVector2D(1280.0f, 720.0f);
	UImage* Image = WidgetTree->ConstructWidget<UImage>(UImage::StaticClass());
	Image->SetBrush(Brush);
	return Image;
}

void UDevourMenuWidget::StartVideo()
{
	if (IntroPlayer || !IntroTexture || !IdleTexture)
	{
		return;
	}

	auto MakePlayer = [this](UMediaTexture* Texture, bool bLoop)
	{
		UMediaPlayer* Player = NewObject<UMediaPlayer>(this);
		// the idle is opened now so it is ready, but waits for the intro
		Player->PlayOnOpen = !bLoop;
		Player->SetLooping(bLoop);
		Texture->SetMediaPlayer(Player);
		Texture->UpdateResource();
		return Player;
	};
	auto Open = [this](UMediaPlayer* Player, const TCHAR* File)
	{
		UFileMediaSource* Source = NewObject<UFileMediaSource>(this);
		Source->SetFilePath(FPaths::ProjectContentDir() / TEXT("Movies") / File);
		Player->OpenSource(Source);
	};

	IntroPlayer = MakePlayer(IntroTexture, false);
	IdlePlayer = MakePlayer(IdleTexture, true);
	IntroPlayer->OnEndReached.AddDynamic(this, &UDevourMenuWidget::HandleIntroFinished);
	IntroImage->SetVisibility(ESlateVisibility::HitTestInvisible);

	// only the intro has sound
	VideoSound = NewObject<UMediaSoundComponent>(GetOwningPlayer());
	VideoSound->bIsUISound = true;
	VideoSound->SetMediaPlayer(IntroPlayer);
	VideoSound->RegisterComponent();
	ApplyVideoVolume();

	Open(IdlePlayer, TEXT("MainMenuIdle.mp4"));
	Open(IntroPlayer, TEXT("MainMenuIntro.mp4"));
}

void UDevourMenuWidget::ApplyVideoVolume()
{
	// 0.7 is the slider default
	const UDevourGameInstance* GI = Cast<UDevourGameInstance>(GetGameInstance());
	if (VideoSound)
	{
		VideoSound->SetVolumeMultiplier(GI ? GI->MusicVolume / 0.7f : 1.0f);
	}
}

void UDevourMenuWidget::HandleIntroFinished()
{
	if (!IdlePlayer)
	{
		return;
	}
	IdlePlayer->Play();
	// give the idle a moment to put a frame up before uncovering it
	FTimerHandle Handle;
	GetWorld()->GetTimerManager().SetTimer(Handle, this, &UDevourMenuWidget::HideIntro, 0.2f);
}

void UDevourMenuWidget::HideIntro()
{
	IntroImage->SetVisibility(ESlateVisibility::Hidden);
}

void UDevourMenuWidget::StopVideo()
{
	for (TObjectPtr<UMediaPlayer>* Player : { &IntroPlayer, &IdlePlayer })
	{
		if (*Player)
		{
			(*Player)->Close();
			*Player = nullptr;
		}
	}
	if (VideoSound)
	{
		VideoSound->DestroyComponent();
		VideoSound = nullptr;
	}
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

void UDevourMenuWidget::OnSettingsClicked()
{
	Pages->SetActiveWidgetIndex(PageSettings);
}

void UDevourMenuWidget::OnExitClicked()
{
	UKismetSystemLibrary::QuitGame(this, GetOwningPlayer(), EQuitPreference::Quit, false);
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
