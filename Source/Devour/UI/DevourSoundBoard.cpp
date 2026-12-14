#include "DevourSoundBoard.h"
#include "DevourUIStyle.h"

#if !UE_BUILD_SHIPPING

#include "Audio/DevourAudio.h"
#include "Audio/DevourSoundMix.h"
#include "Components/AudioComponent.h"
#include "Core/DevourGameInstance.h"
#include "DevourPauseMenu.h"
#include "Engine/Engine.h"
#include "Engine/GameViewportClient.h"
#include "Engine/World.h"
#include "Framework/Application/SlateApplication.h"
#include "GameFramework/PlayerController.h"
#include "HAL/IConsoleManager.h"
#include "Styling/CoreStyle.h"
#include "Widgets/Input/SButton.h"
#include "Widgets/Input/SSearchBox.h"
#include "Widgets/Input/SSpinBox.h"
#include "Widgets/Layout/SBorder.h"
#include "Widgets/Layout/SBox.h"
#include "Widgets/Layout/SScrollBox.h"
#include "Widgets/SBoxPanel.h"
#include "Widgets/SCompoundWidget.h"
#include "Widgets/Text/STextBlock.h"

namespace
{
	const FName SoundBoardSource(TEXT("SoundBoard"));

	void CloseBoard(bool bRestoreInput);

	class SDevourSoundBoard : public SCompoundWidget
	{
	public:

		SLATE_BEGIN_ARGS(SDevourSoundBoard) {}
		SLATE_END_ARGS()

		void Construct(const FArguments&, UWorld* InWorld)
		{
			World = InWorld;
			Entries = DevourAudio::GetMixEntries(InWorld);
			SearchStyle = FCoreStyle::Get().GetWidgetStyle<FSearchBoxStyle>("SearchBox");
			SearchStyle.TextBoxStyle.SetFont(DevourUI::GameFont(11.f));
			SearchStyle.SetActiveFont(DevourUI::GameFont(11.f));

			TSharedRef<SScrollBox> List = SNew(SScrollBox);
			FString Group;
			for (int32 i = 0; i < Entries.Num(); ++i)
			{
				if (Entries[i].Group != Group)
				{
					Group = Entries[i].Group;
					List->AddSlot().Padding(0.0f, 14.0f, 0.0f, 4.0f)
					[
						SNew(STextBlock)
						.Text(FText::FromString(Group.ToUpper()))
						.Font(Font("Bold", 13))
						.ColorAndOpacity(FLinearColor(0.75f, 0.28f, 0.22f))
						.Visibility_Lambda([this, Group]() { return IsGroupShown(Group) ? EVisibility::Visible : EVisibility::Collapsed; })
					];
				}
				List->AddSlot().Padding(0.0f, 2.0f, 12.0f, 2.0f)
				[
					MakeRow(i)
				];
			}

			ChildSlot
			[
				SNew(SBorder)
				.BorderImage(FCoreStyle::Get().GetBrush("WhiteBrush"))
				.BorderBackgroundColor(FLinearColor(0.0f, 0.0f, 0.0f, 0.75f))
				.HAlign(HAlign_Center)
				.Padding(FMargin(0.0f, 40.0f))
				[
					SNew(SBox)
					.WidthOverride(920.0f)
					[
						SNew(SBorder)
						.BorderImage(FCoreStyle::Get().GetBrush("WhiteBrush"))
						.BorderBackgroundColor(FLinearColor(0.012f, 0.011f, 0.010f, 0.98f))
						.Padding(24.0f)
						[
							SNew(SVerticalBox)
							+ SVerticalBox::Slot().AutoHeight()
							[
								SNew(STextBlock).Text(FText::FromString(TEXT("SOUND BOARD"))).Font(Font("Bold", 24))
							]
							+ SVerticalBox::Slot().AutoHeight().Padding(0.0f, 4.0f, 0.0f, 10.0f)
							[
								SNew(STextBlock)
								.Text(this, &SDevourSoundBoard::GetStatusText)
								.Font(Font("Regular", 10))
								.AutoWrapText(true)
							]
							+ SVerticalBox::Slot().AutoHeight()
							[
								SNew(SSearchBox)
								.Style(&SearchStyle)
								.OnTextChanged_Lambda([this](const FText& Text) { Filter = Text.ToString(); })
							]
							+ SVerticalBox::Slot().FillHeight(1.0f).Padding(0.0f, 6.0f)
							[
								List
							]
							+ SVerticalBox::Slot().AutoHeight().Padding(0.0f, 8.0f, 0.0f, 0.0f)
							[
								SNew(SHorizontalBox)
								+ SHorizontalBox::Slot().AutoWidth()
								[
									MakeButton(TEXT("Stop sound"), [this]() { StopPreview(); })
								]
								+ SHorizontalBox::Slot().AutoWidth().Padding(8.0f, 0.0f)
								[
									MakeButton(TEXT("Reset all to 100%"), [this]()
									{
										for (const DevourAudio::FMixEntry& Entry : Entries) SetTrim(Entry.Key, 1.0f);
									})
								]
								+ SHorizontalBox::Slot().FillWidth(1.0f).HAlign(HAlign_Right)
								[
									MakeButton(TEXT("Save and close"), []() { CloseBoard(true); })
								]
							]
						]
					]
				]
			];
		}

		virtual bool SupportsKeyboardFocus() const override { return true; }

		virtual FReply OnKeyDown(const FGeometry&, const FKeyEvent& Event) override
		{
			if (Event.GetKey() == EKeys::Escape || Event.GetKey() == EKeys::F7 || Event.GetKey() == EKeys::Gamepad_FaceButton_Right)
			{
				CloseBoard(true);
			}
			// nothing underneath should react to keys while the board is up
			return FReply::Handled();
		}

		virtual FReply OnMouseButtonDown(const FGeometry&, const FPointerEvent&) override { return FReply::Handled(); }

		void StopPreview()
		{
			if (UAudioComponent* Component = Preview.Get())
			{
				Component->Stop();
			}
			Preview.Reset();
			PreviewIndex = INDEX_NONE;
		}

		void SaveIfChanged()
		{
			if (bDirty && !UDevourSoundMix::Save())
			{
				UE_LOG(LogTemp, Error, TEXT("Sound board: could not write DefaultDevourSoundMix.ini, is it read only?"));
				return;
			}
			bDirty = false;
		}

	private:

		FSearchBoxStyle SearchStyle;
		static FSlateFontInfo Font(const ANSICHAR*, int32 Size) { return DevourUI::GameFont(Size); }

		static TSharedRef<SWidget> MakeButton(const TCHAR* Text, TFunction<void()> OnClick)
		{
			return SNew(SButton)
				.ContentPadding(FMargin(14.0f, 5.0f))
				.HAlign(HAlign_Center)
				.OnClicked_Lambda([OnClick]() { OnClick(); return FReply::Handled(); })
				[
					SNew(STextBlock).Text(FText::FromString(Text)).Font(Font("Regular", 11))
				];
		}

		TSharedRef<SWidget> MakeRow(int32 Index)
		{
			const DevourAudio::FMixEntry& Entry = Entries[Index];
			const FName Key = Entry.Key;
			const int32 Variants = Entry.Variants;
			const FString Label = Variants == 0 ? Entry.Label + TEXT("  (not imported)")
				: Variants > 1 ? FString::Printf(TEXT("%s  (x%d)"), *Entry.Label, Variants) : Entry.Label;

			return SNew(SHorizontalBox)
				.Visibility_Lambda([this, Index]() { return IsShown(Index) ? EVisibility::Visible : EVisibility::Collapsed; })
				+ SHorizontalBox::Slot().AutoWidth().VAlign(VAlign_Center)
				[
					SNew(SBox).WidthOverride(300.0f)
					[
						SNew(STextBlock).Text(FText::FromString(Label)).Font(Font("Regular", 11))
					]
				]
				+ SHorizontalBox::Slot().AutoWidth().Padding(0.0f, 0.0f, 10.0f, 0.0f)
				[
					SNew(SBox).WidthOverride(90.0f).IsEnabled(Variants > 0)
					[
						MakeButton(TEXT("Play"), [this, Index]() { Play(Index); })
					]
				]
				+ SHorizontalBox::Slot().FillWidth(1.0f).VAlign(VAlign_Center)
				[
					// drag to slide, double click to type a number
					SNew(SSpinBox<float>)
					.MinValue(0.0f)
					.MaxValue(UDevourSoundMix::MaxTrim * 100.0f)
					.Delta(1.0f)
					.MinFractionalDigits(0)
					.MaxFractionalDigits(0)
					.Font(Font("Regular", 11))
					.Value_Lambda([Key]() { return UDevourSoundMix::GetTrim(Key) * 100.0f; })
					.OnValueChanged_Lambda([this, Key](float Percent) { SetTrim(Key, Percent / 100.0f); })
					.OnValueCommitted_Lambda([this, Key](float Percent, ETextCommit::Type) { SetTrim(Key, Percent / 100.0f); })
				]
				+ SHorizontalBox::Slot().AutoWidth().Padding(10.0f, 0.0f, 0.0f, 0.0f)
				[
					MakeButton(TEXT("Reset"), [this, Key]() { SetTrim(Key, 1.0f); })
				];
		}

		void SetTrim(FName Key, float Trim)
		{
			const float Before = UDevourSoundMix::GetTrim(Key);
			UDevourSoundMix::SetTrim(Key, Trim);
			if (FMath::IsNearlyEqual(Before, UDevourSoundMix::GetTrim(Key)))
			{
				return;
			}
			bDirty = true;
			DevourAudio::RefreshLoopVolumes(World.Get());
			if (Entries.IsValidIndex(PreviewIndex) && Entries[PreviewIndex].Key == Key && Preview.IsValid())
			{
				Preview->SetVolumeMultiplier(DevourAudio::GetPreviewVolume(World.Get(), Entries[PreviewIndex]));
			}
		}

		void Play(int32 Index)
		{
			StopPreview();
			// pressing play again steps through the variations
			int32& Next = NextVariant.FindOrAdd(Index);
			Preview = DevourAudio::PlayPreview(World.Get(), Entries[Index], Next++);
			PreviewIndex = Index;
		}

		bool IsShown(int32 Index) const
		{
			return Filter.IsEmpty() || Entries[Index].Label.Contains(Filter) || Entries[Index].Group.Contains(Filter);
		}

		bool IsGroupShown(const FString& Group) const
		{
			for (int32 i = 0; i < Entries.Num(); ++i)
			{
				if (Entries[i].Group == Group && IsShown(i)) return true;
			}
			return false;
		}

		FText GetStatusText() const
		{
			const UDevourGameInstance* GI = World.IsValid() ? Cast<UDevourGameInstance>(World->GetGameInstance()) : nullptr;
			return FText::FromString(FString::Printf(
				TEXT("100%% is the designed loudness, up to 200%%. Drag a bar or double click it to type. Changes save to Config/DefaultDevourSoundMix.ini when the board closes (Esc or F7).\n")
				TEXT("Play also follows the player's sliders: master %d%%, effects %d%%, music %d%%."),
				GI ? FMath::RoundToInt(GI->MasterVolume * 100.0f) : 100,
				GI ? FMath::RoundToInt(GI->SfxVolume * 100.0f) : 100,
				GI ? FMath::RoundToInt(GI->MusicVolume * 100.0f) : 70));
		}

		TWeakObjectPtr<UWorld> World;
		TArray<DevourAudio::FMixEntry> Entries;
		TMap<int32, int32> NextVariant;
		TWeakObjectPtr<UAudioComponent> Preview;
		int32 PreviewIndex = INDEX_NONE;
		FString Filter;
		bool bDirty = false;
	};

	struct FOpenBoard
	{
		TSharedPtr<SDevourSoundBoard> Widget;
		TWeakObjectPtr<UWorld> World;
		TWeakObjectPtr<UGameViewportClient> Viewport;
		TWeakPtr<SWidget> PreviousFocus;
		bool bTookInput = false;
		FDelegateHandle CleanupHandle;
	};
	FOpenBoard Board;

	void CloseBoard(bool bRestoreInput)
	{
		if (!Board.Widget)
		{
			return;
		}
		// emptied first, removing the widget can call back in here
		const FOpenBoard Closing = MoveTemp(Board);
		Board = FOpenBoard();

		FWorldDelegates::OnWorldCleanup.Remove(Closing.CleanupHandle);
		Closing.Widget->StopPreview();
		Closing.Widget->SaveIfChanged();
		if (Closing.Viewport.IsValid())
		{
			Closing.Viewport->RemoveViewportWidgetContent(Closing.Widget.ToSharedRef());
		}
		UWorld* World = Closing.World.Get();
		if (!World)
		{
			return;
		}
		if (UDevourGameInstance* GI = Cast<UDevourGameInstance>(World->GetGameInstance()))
		{
			GI->PopPause(SoundBoardSource);
		}
		if (!bRestoreInput)
		{
			return;
		}
		APlayerController* PC = World->GetFirstPlayerController();
		if (Closing.bTookInput && PC)
		{
			PC->SetInputMode(FInputModeGameOnly());
			PC->bShowMouseCursor = false;
		}
		else if (TSharedPtr<SWidget> Focus = Closing.PreviousFocus.Pin())
		{
			FSlateApplication::Get().SetKeyboardFocus(Focus);
		}
	}
}

void DevourSoundBoard::Toggle(UWorld* World)
{
	if (Board.Widget)
	{
		CloseBoard(true);
		return;
	}
	UGameViewportClient* Viewport = World ? World->GetGameViewport() : nullptr;
	UDevourGameInstance* GI = World ? Cast<UDevourGameInstance>(World->GetGameInstance()) : nullptr;
	APlayerController* PC = World ? World->GetFirstPlayerController() : nullptr;
	if (!Viewport || !GI || !PC || (GI->IsPauseHeld() && !UDevourPauseMenu::IsOpen()))
	{
		return;
	}

	Board.World = World;
	Board.Viewport = Viewport;
	Board.PreviousFocus = FSlateApplication::Get().GetKeyboardFocusedWidget();
	// a visible cursor means a menu already owns the input, so it is left as it is
	Board.bTookInput = !PC->bShowMouseCursor;
	Board.Widget = SNew(SDevourSoundBoard, World);
	Viewport->AddViewportWidgetContent(Board.Widget.ToSharedRef(), 100);
	Board.CleanupHandle = FWorldDelegates::OnWorldCleanup.AddLambda([](UWorld* Cleaned, bool, bool)
	{
		if (Cleaned == Board.World.Get()) CloseBoard(false);
	});

	GI->PushPause(SoundBoardSource);
	if (Board.bTookInput)
	{
		FInputModeUIOnly Mode;
		Mode.SetWidgetToFocus(Board.Widget);
		PC->SetInputMode(Mode);
		PC->bShowMouseCursor = true;
	}
	FSlateApplication::Get().SetKeyboardFocus(Board.Widget);
}

namespace
{
	FAutoConsoleCommandWithWorld SoundBoardCommand(
		TEXT("Devour.SoundBoard"),
		TEXT("Opens or closes the sound effect volume board"),
		FConsoleCommandWithWorldDelegate::CreateStatic(&DevourSoundBoard::Toggle));
}

#else

void DevourSoundBoard::Toggle(UWorld*) {}

#endif
