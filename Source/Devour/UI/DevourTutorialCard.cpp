#include "DevourTutorialCard.h"
#include "DevourUIStyle.h"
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

	// the video area is 16:9
	constexpr float VideoWidth = 560.0f;
	constexpr float VideoHeight = 315.0f;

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
		Out.OrderName = LOCTEXT("ExecOrder", "Taken from the Executioner. Press [1] to wear its form.");
		Out.Body = LOCTEXT("CleaveBody", "Wide, heavy slashes. For a few seconds your swings reach much farther and hit much harder, striking every enemy in front of you.");
		Out.Controls = LOCTEXT("CleaveControls", "Right Mouse / Left Trigger: use the power.");
		return true;
	case EDevourForm::Beast:
		Out.Kicker = Kicker;
		Out.Power = LOCTEXT("FeastPower", "Feast");
		Out.OrderName = LOCTEXT("BeastOrder", "Taken from the Beast. Press [2] to wear its form.");
		Out.Body = LOCTEXT("FeastBody", "A burst of speed. You dash forward, attack faster, and heal a little from every hit for a few seconds.");
		Out.Controls = LOCTEXT("FeastControls", "Right Mouse / Left Trigger: use the power.");
		return true;
	case EDevourForm::Mauler:
		Out.Kicker = Kicker;
		Out.Power = LOCTEXT("QuakePower", "Quake");
		Out.OrderName = LOCTEXT("MaulerOrder", "Taken from the Mauler. Press [3] to wear its form.");
		Out.Body = LOCTEXT("QuakeBody", "A heavy ground slam. You slow down while it charges, then everything in the strip in front of you is crushed.");
		Out.Controls = LOCTEXT("QuakeControls", "Right Mouse / Left Trigger: use the power.");
		return true;
	case EDevourForm::Bulwark:
		Out.Kicker = Kicker;
		Out.Power = LOCTEXT("CarapacePower", "Carapace");
		Out.OrderName = LOCTEXT("BulwarkOrder", "Taken from the Bulwark. Press [4] to wear its form.");
		Out.Body = LOCTEXT("CarapaceBody", "A shockwave that hurts and knocks back everything around you. Its cooldown is short, so use it to make room.");
		Out.Controls = LOCTEXT("CarapaceControls", "Right Mouse / Left Trigger: use the power.");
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
	Card->Setup(Order);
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
	SetIsFocusable(true);
	DevourAudio::Play2D(this, DevourAudio::ESound::UiLoreOpen);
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

		UHorizontalBox* Row = WidgetTree->ConstructWidget<UHorizontalBox>();
		Panel->SetContent(Row);

		// left: the video, or a placeholder when the clip file isn't there
		USizeBox* VideoBox = WidgetTree->ConstructWidget<USizeBox>();
		VideoBox->SetWidthOverride(VideoWidth);
		VideoBox->SetHeightOverride(VideoHeight);
		UHorizontalBoxSlot* VideoSlot = Row->AddChildToHorizontalBox(VideoBox);
		VideoSlot->SetVerticalAlignment(VAlign_Center);

		UOverlay* VideoStack = WidgetTree->ConstructWidget<UOverlay>();
		VideoBox->SetContent(VideoStack);

		UBorder* VideoFrame = WidgetTree->ConstructWidget<UBorder>(UBorder::StaticClass(), TEXT("VideoFrame"));
		VideoFrame->SetBrush(FSlateColorBrush(FLinearColor::White));
		VideoFrame->SetBrushColor(FLinearColor(0.0f, 0.0f, 0.0f, 1.0f));
		VideoStack->AddChildToOverlay(VideoFrame);

		VideoImage = WidgetTree->ConstructWidget<UImage>(UImage::StaticClass(), TEXT("Video"));
		VideoImage->SetColorAndOpacity(FLinearColor::White);
		VideoImage->SetVisibility(ESlateVisibility::Collapsed);
		VideoStack->AddChildToOverlay(VideoImage);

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

		UTextBlock* Kicker = MakeTutorialText(WidgetTree, TEXT("Kicker"), 14, TutorialMuted);
		Kicker->SetText(Content.Kicker);
		Column->AddChildToVerticalBox(Kicker);

		UTextBlock* Power = MakeTutorialText(WidgetTree, TEXT("Power"), 52, TutorialBone);
		Power->SetText(Content.Power);
		Column->AddChildToVerticalBox(Power)->SetPadding(FMargin(0.0f, 4.0f, 0.0f, 0.0f));

		UTextBlock* OrderName = MakeTutorialText(WidgetTree, TEXT("OrderName"), 16, TutorialMuted);
		OrderName->SetText(Content.OrderName);
		Column->AddChildToVerticalBox(OrderName)->SetPadding(FMargin(0.0f, 2.0f, 0.0f, 0.0f));

		UTextBlock* Body = MakeTutorialText(WidgetTree, TEXT("Body"), 20, TutorialBone);
		Body->SetText(Content.Body);
		Column->AddChildToVerticalBox(Body)->SetPadding(FMargin(0.0f, 22.0f, 0.0f, 0.0f));

		UTextBlock* Controls = MakeTutorialText(WidgetTree, TEXT("Controls"), 16, FLinearColor(0.85f, 0.36f, 0.18f));
		Controls->SetText(Content.Controls);
		Column->AddChildToVerticalBox(Controls)->SetPadding(FMargin(0.0f, 22.0f, 0.0f, 0.0f));

		HintText = MakeTutorialText(WidgetTree, TEXT("Hint"), 14, TutorialMuted);
		HintText->SetText(NSLOCTEXT("DevourTutorialCard", "Continue", "Press any key to continue"));
		HintText->SetRenderOpacity(0.0f);
		Column->AddChildToVerticalBox(HintText)->SetPadding(FMargin(0.0f, 28.0f, 0.0f, 0.0f));

		SetRenderOpacity(0.0f);
	}

	TSharedRef<SWidget> Result = Super::RebuildWidget();
	StartVideo();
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

	constexpr float FadeTime = 0.5f;
	const float Fade = FMath::Clamp(Age / FadeTime, 0.0f, 1.0f);
	SetRenderOpacity(Fade);
	if (Backdrop)
	{
		Backdrop->SetBrushColor(FLinearColor(0.0f, 0.0f, 0.0f, 0.65f * Fade));
	}
	if (HintText)
	{
		HintText->SetRenderOpacity(Age > InputDelay ? 0.5f + 0.5f * FMath::Sin(Age * 3.0f) : 0.0f);
	}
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
