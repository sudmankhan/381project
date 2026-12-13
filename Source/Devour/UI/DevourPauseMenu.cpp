#include "DevourPauseMenu.h"
#include "DevourUIStyle.h"
#include "DevourSoundBoard.h"
#include "Components/ButtonSlot.h"
#include "Components/SizeBox.h"
#include "Audio/DevourAudio.h"
#include "Blueprint/WidgetTree.h"
#include "Components/Border.h"
#include "Components/Button.h"
#include "Components/HorizontalBox.h"
#include "Components/HorizontalBoxSlot.h"
#include "Components/Slider.h"
#include "Components/TextBlock.h"
#include "Components/VerticalBox.h"
#include "Components/VerticalBoxSlot.h"
#include "Brushes/SlateColorBrush.h"
#include "Core/DevourGameInstance.h"
#include "GameFramework/PlayerController.h"
#include "Kismet/GameplayStatics.h"

namespace
{
	const FName PauseMenuSource(TEXT("PauseMenu"));
	TWeakObjectPtr<UDevourPauseMenu> ActiveMenu;

	UTextBlock* MakeLabel(UWidgetTree* Tree, const TCHAR* Value, int32 Size, const FLinearColor& Color)
	{
		UTextBlock* Label = Tree->ConstructWidget<UTextBlock>();
		Label->SetText(FText::FromString(Value));
		FSlateFontInfo Font = Label->GetFont();
		Font.Size = Size;
		Label->SetFont(Font);
		Label->SetColorAndOpacity(FSlateColor(Color));
		return Label;
	}

	UDevourGameInstance* GetGI(const UUserWidget* Widget)
	{
		return Widget && Widget->GetWorld() ? Cast<UDevourGameInstance>(Widget->GetWorld()->GetGameInstance()) : nullptr;
	}
}

bool UDevourPauseMenu::IsOpen()
{
	return ActiveMenu.IsValid();
}

UDevourPauseMenu* UDevourPauseMenu::Toggle(const UObject* WorldContext)
{
	if (UDevourPauseMenu* Open = ActiveMenu.Get())
	{
		Open->Close();
		return nullptr;
	}

	APlayerController* PC = UGameplayStatics::GetPlayerController(WorldContext, 0);
	UDevourGameInstance* GI = PC ? Cast<UDevourGameInstance>(PC->GetGameInstance()) : nullptr;
	// a lore card or the death screen already owns the screen
	if (!PC || !GI || GI->IsPauseHeld())
	{
		return nullptr;
	}

	UDevourPauseMenu* Menu = CreateWidget<UDevourPauseMenu>(PC, UDevourPauseMenu::StaticClass());
	Menu->SetIsFocusable(true);
	DevourAudio::Play2D(Menu, DevourAudio::ESound::UiPause);
	Menu->AddToViewport(80);
	ActiveMenu = Menu;

	GI->PushPause(PauseMenuSource);
	FInputModeUIOnly Mode;
	Mode.SetWidgetToFocus(Menu->TakeWidget());
	PC->SetInputMode(Mode);
	PC->bShowMouseCursor = true;
	return Menu;
}

USlider* UDevourPauseMenu::AddSliderRow(UVerticalBox* Column, const TCHAR* Label, float Value, float Min, float Max)
{
	UHorizontalBox* Row = WidgetTree->ConstructWidget<UHorizontalBox>();
	UVerticalBoxSlot* RowSlot = Column->AddChildToVerticalBox(Row);
	RowSlot->SetPadding(FMargin(0.0f, 8.0f));

	UTextBlock* Name = MakeLabel(WidgetTree, Label, 20, FLinearColor(0.91f, 0.87f, 0.76f));
	UHorizontalBoxSlot* NameSlot = Row->AddChildToHorizontalBox(Name);
	NameSlot->SetPadding(FMargin(0.0f, 0.0f, 24.0f, 0.0f));
	NameSlot->SetVerticalAlignment(VAlign_Center);

	USlider* Slider = WidgetTree->ConstructWidget<USlider>();
	Slider->SetSliderBarColor(FLinearColor(0.20f, 0.18f, 0.15f));
	Slider->SetSliderHandleColor(DevourUI::Bone);
	Slider->SetMinValue(Min);
	Slider->SetMaxValue(Max);
	Slider->SetValue(Value);
	UHorizontalBoxSlot* SliderSlot = Row->AddChildToHorizontalBox(Slider);
	SliderSlot->SetSize(FSlateChildSize(ESlateSizeRule::Fill));
	SliderSlot->SetVerticalAlignment(VAlign_Center);
	return Slider;
}

TSharedRef<SWidget> UDevourPauseMenu::RebuildWidget()
{
	if (WidgetTree && !WidgetTree->RootWidget)
	{
		UBorder* Backdrop = WidgetTree->ConstructWidget<UBorder>(UBorder::StaticClass(), TEXT("Backdrop"));
		Backdrop->SetBrush(FSlateColorBrush(FLinearColor::White));
		Backdrop->SetBrushColor(FLinearColor(0.0f, 0.0f, 0.0f, 0.7f));
		Backdrop->SetHorizontalAlignment(HAlign_Center);
		Backdrop->SetVerticalAlignment(VAlign_Center);
		WidgetTree->RootWidget = Backdrop;

		USizeBox* Width = WidgetTree->ConstructWidget<USizeBox>();
		Width->SetWidthOverride(820.0f);
		Backdrop->SetContent(Width);

		UBorder* Panel = WidgetTree->ConstructWidget<UBorder>(UBorder::StaticClass(), TEXT("Panel"));
		Panel->SetBrush(DevourUI::BoxBrush(TEXT("T_Menu_Panel"), FMargin(0.13f, 0.19f)));
		Panel->SetPadding(FMargin(110.0f, 64.0f));
		Width->AddChild(Panel);

		UVerticalBox* Column = WidgetTree->ConstructWidget<UVerticalBox>();
		Panel->SetContent(Column);

		UTextBlock* Title = MakeLabel(WidgetTree, TEXT("PAUSED"), 56, FLinearColor(0.91f, 0.87f, 0.76f));
		Column->AddChildToVerticalBox(Title)->SetHorizontalAlignment(HAlign_Center);

		UVerticalBox* Options = WidgetTree->ConstructWidget<UVerticalBox>();
		UVerticalBoxSlot* OptionsSlot = Column->AddChildToVerticalBox(Options);
		OptionsSlot->SetPadding(FMargin(0.0f, 32.0f, 0.0f, 24.0f));

		const UDevourGameInstance* GI = GetGI(this);
		MasterSlider = AddSliderRow(Options, TEXT("Master volume"), GI ? GI->MasterVolume : 1.0f, 0.0f, 1.0f);
		SfxSlider = AddSliderRow(Options, TEXT("Effects"), GI ? GI->SfxVolume : 1.0f, 0.0f, 1.0f);
		MusicSlider = AddSliderRow(Options, TEXT("Music"), GI ? GI->MusicVolume : 0.7f, 0.0f, 1.0f);
		SensitivitySlider = AddSliderRow(Options, TEXT("Mouse sensitivity"), GI ? GI->MouseSensitivity : 1.0f, 0.25f, 3.0f);

		MasterSlider->OnValueChanged.AddDynamic(this, &UDevourPauseMenu::OnMasterChanged);
		SfxSlider->OnValueChanged.AddDynamic(this, &UDevourPauseMenu::OnSfxChanged);
		MusicSlider->OnValueChanged.AddDynamic(this, &UDevourPauseMenu::OnMusicChanged);
		SensitivitySlider->OnValueChanged.AddDynamic(this, &UDevourPauseMenu::OnSensitivityChanged);

		auto AddButton = [this, Column](const TCHAR* Text) -> UButton*
		{
			UButton* Button = WidgetTree->ConstructWidget<UButton>();
			if (UButtonSlot* Content = Cast<UButtonSlot>(Button->AddChild(MakeLabel(WidgetTree, Text, 24, DevourUI::Bone))))
			{
				Content->SetPadding(FMargin(48.0f, 20.0f));
			}
			DevourUI::StyleButton(Button);
			Button->OnHovered.AddDynamic(this, &UDevourPauseMenu::PlayHover);
			Button->OnClicked.AddDynamic(this, &UDevourPauseMenu::PlayClick);
			UVerticalBoxSlot* ButtonSlot = Column->AddChildToVerticalBox(Button);
			ButtonSlot->SetPadding(FMargin(0.0f, 6.0f));
			ButtonSlot->SetHorizontalAlignment(HAlign_Fill);
			return Button;
		};
		AddButton(TEXT("Resume"))->OnClicked.AddDynamic(this, &UDevourPauseMenu::OnResumeClicked);
#if !UE_BUILD_SHIPPING
		AddButton(TEXT("Sound Board"))->OnClicked.AddDynamic(this, &UDevourPauseMenu::OnSoundBoardClicked);
#endif
		AddButton(TEXT("Quit to Main Menu"))->OnClicked.AddDynamic(this, &UDevourPauseMenu::OnQuitClicked);

		UTextBlock* Hint = MakeLabel(WidgetTree, TEXT("Esc to resume"), 14, FLinearColor(0.52f, 0.50f, 0.46f));
		UVerticalBoxSlot* HintSlot = Column->AddChildToVerticalBox(Hint);
		HintSlot->SetHorizontalAlignment(HAlign_Center);
		HintSlot->SetPadding(FMargin(0.0f, 18.0f, 0.0f, 0.0f));
	}
	return Super::RebuildWidget();
}

void UDevourPauseMenu::OnSoundBoardClicked()
{
	DevourSoundBoard::Toggle(GetWorld());
}

void UDevourPauseMenu::PlayHover()
{
	DevourAudio::Play2D(this, DevourAudio::ESound::UiHover);
}

void UDevourPauseMenu::PlayClick()
{
	DevourAudio::Play2D(this, DevourAudio::ESound::UiClick);
}

void UDevourPauseMenu::OnMasterChanged(float Value)
{
	if (UDevourGameInstance* GI = GetGI(this)) { GI->MasterVolume = Value; GI->ApplyAudioSettings(); }
}

void UDevourPauseMenu::OnSfxChanged(float Value)
{
	if (UDevourGameInstance* GI = GetGI(this)) { GI->SfxVolume = Value; GI->ApplyAudioSettings(); }
}

void UDevourPauseMenu::OnMusicChanged(float Value)
{
	if (UDevourGameInstance* GI = GetGI(this)) { GI->MusicVolume = Value; GI->ApplyAudioSettings(); }
}

void UDevourPauseMenu::OnSensitivityChanged(float Value)
{
	if (UDevourGameInstance* GI = GetGI(this)) { GI->MouseSensitivity = Value; }
}

FReply UDevourPauseMenu::NativeOnKeyDown(const FGeometry& InGeometry, const FKeyEvent& InKeyEvent)
{
	const FKey Key = InKeyEvent.GetKey();
	if (Key == EKeys::Escape || Key == EKeys::Gamepad_Special_Right || Key == EKeys::Gamepad_FaceButton_Right)
	{
		Close();
		return FReply::Handled();
	}
	return Super::NativeOnKeyDown(InGeometry, InKeyEvent);
}

void UDevourPauseMenu::Close()
{
	if (bClosed)
	{
		return;
	}
	bClosed = true;
	DevourAudio::Play2D(this, DevourAudio::ESound::UiPause);
	RemoveFromParent();
}

void UDevourPauseMenu::QuitToMenu()
{
	if (bClosed)
	{
		return;
	}
	// the next level must never start paused or with the menu's input mode
	if (UDevourGameInstance* GI = GetGI(this))
	{
		GI->ClearPauses();
	}
	UGameplayStatics::OpenLevel(this, FName(TEXT("Lvl_MainMenu")));
	Close();
}

void UDevourPauseMenu::NativeDestruct()
{
	Super::NativeDestruct();
	bClosed = true;
	if (ActiveMenu.Get() == this)
	{
		ActiveMenu.Reset();
	}
	UWorld* World = GetWorld();
	if (!World || World->bIsTearingDown)
	{
		return;
	}
	if (UDevourGameInstance* GI = GetGI(this))
	{
		GI->PopPause(PauseMenuSource);
	}
	if (APlayerController* PC = GetOwningPlayer())
	{
		PC->SetInputMode(FInputModeGameOnly());
		PC->bShowMouseCursor = false;
	}
}
