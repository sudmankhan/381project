#include "DevourSettingsPanel.h"
#include "DevourUIStyle.h"
#include "Blueprint/WidgetTree.h"
#include "Audio/DevourAudio.h"
#include "Components/Button.h"
#include "Components/HorizontalBox.h"
#include "Components/HorizontalBoxSlot.h"
#include "Components/Slider.h"
#include "Components/TextBlock.h"
#include "Components/VerticalBox.h"
#include "Components/VerticalBoxSlot.h"
#include "Core/DevourGameInstance.h"
#include "DevourCharacter.h"

USlider* UDevourSettingsPanel::AddSliderRow(UVerticalBox* Column, const TCHAR* Label, float Value, float Min, float Max)
{
	UHorizontalBox* Row = WidgetTree->ConstructWidget<UHorizontalBox>();
	UVerticalBoxSlot* RowSlot = Column->AddChildToVerticalBox(Row);
	RowSlot->SetPadding(FMargin(0.0f, 8.0f));

	UTextBlock* Name = WidgetTree->ConstructWidget<UTextBlock>();
	Name->SetText(FText::FromString(Label));
	FSlateFontInfo Font = Name->GetFont();
	Font.Size = 20;
	Name->SetFont(Font);
	Name->SetColorAndOpacity(FSlateColor(FLinearColor(0.91f, 0.87f, 0.76f)));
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

UButton* UDevourSettingsPanel::AddToggleRow(UVerticalBox* Column, const TCHAR* Label, bool bOn, UTextBlock*& OutState)
{
	UHorizontalBox* Row = WidgetTree->ConstructWidget<UHorizontalBox>();
	Column->AddChildToVerticalBox(Row)->SetPadding(FMargin(0.0f, 4.0f));

	auto MakeText = [this](const TCHAR* Text)
	{
		UTextBlock* Block = WidgetTree->ConstructWidget<UTextBlock>();
		Block->SetText(FText::FromString(Text));
		FSlateFontInfo Font = Block->GetFont();
		Font.Size = 20;
		Block->SetFont(Font);
		Block->SetColorAndOpacity(FSlateColor(DevourUI::Bone));
		return Block;
	};

	UHorizontalBoxSlot* NameSlot = Row->AddChildToHorizontalBox(MakeText(Label));
	NameSlot->SetSize(FSlateChildSize(ESlateSizeRule::Fill));
	NameSlot->SetVerticalAlignment(VAlign_Center);

	UButton* Button = WidgetTree->ConstructWidget<UButton>();
	OutState = MakeText(bOn ? TEXT("On") : TEXT("Off"));
	Button->AddChild(OutState);
	DevourUI::StyleTextButton(Button);
	Button->OnHovered.AddDynamic(this, &UDevourSettingsPanel::PlayHover);
	Row->AddChildToHorizontalBox(Button)->SetVerticalAlignment(VAlign_Center);
	return Button;
}

TSharedRef<SWidget> UDevourSettingsPanel::RebuildWidget()
{
	if (WidgetTree && !WidgetTree->RootWidget)
	{
		UVerticalBox* Options = WidgetTree->ConstructWidget<UVerticalBox>();
		WidgetTree->RootWidget = Options;

		const UDevourGameInstance* GI = GetGameInstance<UDevourGameInstance>();
		AddSliderRow(Options, TEXT("Master volume"), GI ? GI->MasterVolume : 1.0f, 0.0f, 1.0f)->OnValueChanged.AddDynamic(this, &UDevourSettingsPanel::OnMasterChanged);
		AddSliderRow(Options, TEXT("Effects"), GI ? GI->SfxVolume : 0.52f, 0.0f, 1.0f)->OnValueChanged.AddDynamic(this, &UDevourSettingsPanel::OnSfxChanged);
		AddSliderRow(Options, TEXT("Music"), GI ? GI->MusicVolume : 0.78f, 0.0f, 1.0f)->OnValueChanged.AddDynamic(this, &UDevourSettingsPanel::OnMusicChanged);
		AddSliderRow(Options, TEXT("Mouse sensitivity"), GI ? GI->MouseSensitivity : 1.0f, 0.25f, 3.0f)->OnValueChanged.AddDynamic(this, &UDevourSettingsPanel::OnSensitivityChanged);
		AddSliderRow(Options, TEXT("FOV"), GI ? GI->CameraDistance : 500.0f, 400.0f, 800.0f)->OnValueChanged.AddDynamic(this, &UDevourSettingsPanel::OnFovChanged);
		AddSliderRow(Options, TEXT("Camera height"), GI ? GI->CameraHeight : 0.45f, 0.0f, 1.0f)->OnValueChanged.AddDynamic(this, &UDevourSettingsPanel::OnHeightChanged);

		UTextBlock* State = nullptr;
		AddToggleRow(Options, TEXT("Self range indicators"), !GI || GI->bShowSelfRange, State)->OnClicked.AddDynamic(this, &UDevourSettingsPanel::OnSelfRangeClicked);
		SelfRangeState = State;
		AddToggleRow(Options, TEXT("Enemy range indicators"), !GI || GI->bShowEnemyRange, State)->OnClicked.AddDynamic(this, &UDevourSettingsPanel::OnEnemyRangeClicked);
		EnemyRangeState = State;
	}
	DevourUI::ApplyGameFont(WidgetTree);
	return Super::RebuildWidget();
}

void UDevourSettingsPanel::OnMasterChanged(float Value)
{
	if (UDevourGameInstance* GI = GetGameInstance<UDevourGameInstance>()) { GI->MasterVolume = Value; GI->ApplyAudioSettings(); }
}

void UDevourSettingsPanel::OnSfxChanged(float Value)
{
	if (UDevourGameInstance* GI = GetGameInstance<UDevourGameInstance>()) { GI->SfxVolume = Value; GI->ApplyAudioSettings(); }
}

void UDevourSettingsPanel::OnMusicChanged(float Value)
{
	if (UDevourGameInstance* GI = GetGameInstance<UDevourGameInstance>()) { GI->MusicVolume = Value; GI->ApplyAudioSettings(); }
}

void UDevourSettingsPanel::OnSensitivityChanged(float Value)
{
	if (UDevourGameInstance* GI = GetGameInstance<UDevourGameInstance>()) { GI->MouseSensitivity = Value; }
}

void UDevourSettingsPanel::OnFovChanged(float Value)
{
	if (UDevourGameInstance* GI = GetGameInstance<UDevourGameInstance>()) { GI->CameraDistance = Value; }
	ApplyCamera();
}

void UDevourSettingsPanel::OnHeightChanged(float Value)
{
	if (UDevourGameInstance* GI = GetGameInstance<UDevourGameInstance>()) { GI->CameraHeight = Value; }
	ApplyCamera();
}

void UDevourSettingsPanel::OnSelfRangeClicked()
{
	DevourAudio::Play2D(this, DevourAudio::ESound::UiClick);
	if (UDevourGameInstance* GI = GetGameInstance<UDevourGameInstance>())
	{
		GI->bShowSelfRange = !GI->bShowSelfRange;
		SelfRangeState->SetText(FText::FromString(GI->bShowSelfRange ? TEXT("On") : TEXT("Off")));
	}
}

void UDevourSettingsPanel::OnEnemyRangeClicked()
{
	DevourAudio::Play2D(this, DevourAudio::ESound::UiClick);
	if (UDevourGameInstance* GI = GetGameInstance<UDevourGameInstance>())
	{
		GI->bShowEnemyRange = !GI->bShowEnemyRange;
		EnemyRangeState->SetText(FText::FromString(GI->bShowEnemyRange ? TEXT("On") : TEXT("Off")));
	}
}

void UDevourSettingsPanel::PlayHover()
{
	DevourAudio::Play2D(this, DevourAudio::ESound::UiHover);
}

void UDevourSettingsPanel::ApplyCamera()
{
	if (ADevourCharacter* Player = Cast<ADevourCharacter>(GetOwningPlayerPawn())) { Player->ApplyCameraSettings(); }
}
