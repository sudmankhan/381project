#include "DevourLoreCard.h"
#include "DevourUIStyle.h"
#include "Components/SizeBox.h"
#include "Audio/DevourAudio.h"
#include "Blueprint/WidgetTree.h"
#include "Components/Border.h"
#include "Components/TextBlock.h"
#include "Components/VerticalBox.h"
#include "Components/VerticalBoxSlot.h"
#include "Brushes/SlateColorBrush.h"
#include "Core/DevourGameInstance.h"
#include "GameFramework/PlayerController.h"
#include "Kismet/GameplayStatics.h"
#include "Engine/World.h"

namespace
{
	const FName LorePauseSource(TEXT("LoreCard"));

	UTextBlock* MakeLoreText(UWidgetTree* Tree, FName Name, int32 Size, const FLinearColor& Color)
	{
		UTextBlock* Label = Tree->ConstructWidget<UTextBlock>(UTextBlock::StaticClass(), Name);
		FSlateFontInfo Font = Label->GetFont();
		Font.Size = Size;
		Label->SetFont(Font);
		Label->SetColorAndOpacity(FSlateColor(Color));
		Label->SetJustification(ETextJustify::Center);
		Label->SetAutoWrapText(true);
		Label->SetShadowOffset(FVector2D(1.0f, 2.0f));
		Label->SetShadowColorAndOpacity(FLinearColor(0.0f, 0.0f, 0.0f, 0.8f));
		return Label;
	}

	// cards waiting behind the one on screen
	struct FQueuedCard
	{
		FText Title;
		FText Line;
	};
	TArray<FQueuedCard> CardQueue;
	TWeakObjectPtr<UDevourLoreCard> ActiveLoreCard;
}

UDevourLoreCard* UDevourLoreCard::ShowToast(const UObject* WorldContext, const FText& Title, const FText& Line, float Duration)
{
	APlayerController* PC = UGameplayStatics::GetPlayerController(WorldContext, 0);
	if (!PC || !PC->IsLocalController())
	{
		return nullptr;
	}
	UDevourLoreCard* Card = CreateWidget<UDevourLoreCard>(PC, UDevourLoreCard::StaticClass());
	Card->Setup(Title, Line, Duration, false);
	DevourAudio::Play2D(WorldContext, DevourAudio::ESound::UiLoreOpen, 0.4f);
	// below the death screen and the pause menu, above the hud
	Card->AddToViewport(50);
	return Card;
}

UDevourLoreCard* UDevourLoreCard::ShowCard(const UObject* WorldContext, const FText& Title, const FText& Line)
{
	APlayerController* PC = UGameplayStatics::GetPlayerController(WorldContext, 0);
	if (!PC || !PC->IsLocalController())
	{
		return nullptr;
	}
	if (ActiveLoreCard.IsValid())
	{
		CardQueue.Add({ Title, Line });
		return nullptr;
	}

	UDevourLoreCard* Card = CreateWidget<UDevourLoreCard>(PC, UDevourLoreCard::StaticClass());
	Card->Setup(Title, Line, 0.0f, true);
	Card->AddToViewport(60);
	ActiveLoreCard = Card;

	if (UDevourGameInstance* GI = Cast<UDevourGameInstance>(PC->GetGameInstance()))
	{
		GI->PushPause(LorePauseSource);
	}
	FInputModeUIOnly Mode;
	Mode.SetWidgetToFocus(Card->TakeWidget());
	PC->SetInputMode(Mode);
	PC->bShowMouseCursor = true;
	return Card;
}

void UDevourLoreCard::Setup(const FText& InTitle, const FText& InLine, float InDuration, bool bInPausing)
{
	Duration = FMath::Max(InDuration, 0.5f);
	bPausing = bInPausing;
	if (bInPausing)
	{
		DevourAudio::Play2D(this, DevourAudio::ESound::UiLoreOpen);
	}
	SetIsFocusable(bInPausing);
	// the widget tree is built in RebuildWidget, so keep the text until then
	if (TitleText) TitleText->SetText(InTitle);
	if (LineText) LineText->SetText(InLine);
	PendingTitle = InTitle;
	PendingLine = InLine;
}

TSharedRef<SWidget> UDevourLoreCard::RebuildWidget()
{
	if (WidgetTree && !WidgetTree->RootWidget)
	{
		// a pausing card dims the whole screen, a toast is just text near the top
		Backdrop = WidgetTree->ConstructWidget<UBorder>(UBorder::StaticClass(), TEXT("Backdrop"));
		bArtBackdrop = bPausing && DevourUI::Texture(TEXT("T_Lore_Backdrop"));
		Backdrop->SetBrush(bArtBackdrop
			? DevourUI::ImageBrush(TEXT("T_Lore_Backdrop"), FVector2D(1920.0f, 1072.0f))
			: FSlateBrush(FSlateColorBrush(FLinearColor::White)));
		Backdrop->SetBrushColor(FLinearColor(0.0f, 0.0f, 0.0f, 0.0f));
		Backdrop->SetHorizontalAlignment(HAlign_Center);
		Backdrop->SetVerticalAlignment(bPausing ? VAlign_Center : VAlign_Top);
		Backdrop->SetPadding(bPausing ? FMargin(0.0f) : FMargin(0.0f, 196.0f, 0.0f, 0.0f));
		WidgetTree->RootWidget = Backdrop;

		// a card or a slim strip around the text, at a fixed width so long lines wrap inside the frame
		USizeBox* Width = WidgetTree->ConstructWidget<USizeBox>();
		Width->SetWidthOverride(bPausing ? 1100.0f : 960.0f);
		if (bPausing)
		{
			Width->SetMinDesiredHeight(520.0f);
		}
		Backdrop->SetContent(Width);

		UBorder* Frame = WidgetTree->ConstructWidget<UBorder>(UBorder::StaticClass(), TEXT("Frame"));
		Frame->SetBrush(bPausing
			? DevourUI::BoxBrush(TEXT("T_Lore_Card_Frame"), FMargin(0.09f, 0.2f))
			: DevourUI::BoxBrush(TEXT("T_Lore_Toast_Frame"), FMargin(0.07f, 0.16f)));
		Frame->SetPadding(bPausing ? FMargin(80.0f, 56.0f) : FMargin(104.0f, 22.0f, 104.0f, 34.0f));
		Frame->SetVerticalAlignment(VAlign_Center);
		Width->AddChild(Frame);

		UVerticalBox* Column = WidgetTree->ConstructWidget<UVerticalBox>();
		Frame->SetContent(Column);

		TitleText = MakeLoreText(WidgetTree, TEXT("Title"), bPausing ? 56 : 40, FLinearColor(0.91f, 0.87f, 0.76f));
		DevourUI::UseStoryFont(TitleText);
		TitleText->SetText(PendingTitle);
		// threat and devour lines have no title, so don't leave a blank row above them
		TitleText->SetVisibility(PendingTitle.IsEmpty() ? ESlateVisibility::Collapsed : ESlateVisibility::HitTestInvisible);
		Column->AddChildToVerticalBox(TitleText)->SetHorizontalAlignment(HAlign_Fill);

		LineText = MakeLoreText(WidgetTree, TEXT("Line"), bPausing ? 24 : 20, FLinearColor(0.72f, 0.68f, 0.60f));
		DevourUI::UseStoryFont(LineText);
		LineText->SetText(PendingLine);
		UVerticalBoxSlot* LineSlot = Column->AddChildToVerticalBox(LineText);
		LineSlot->SetHorizontalAlignment(HAlign_Fill);
		LineSlot->SetPadding(FMargin(0.0f, PendingTitle.IsEmpty() ? 0.0f : 14.0f, 0.0f, 0.0f));

		if (bPausing)
		{
			HintText = MakeLoreText(WidgetTree, TEXT("Hint"), 14, FLinearColor(0.52f, 0.50f, 0.46f));
			HintText->SetText(NSLOCTEXT("DevourLore", "Continue", "Press any key to continue"));
			HintText->SetRenderOpacity(0.0f);
			UVerticalBoxSlot* HintSlot = Column->AddChildToVerticalBox(HintText);
			HintSlot->SetHorizontalAlignment(HAlign_Center);
			HintSlot->SetPadding(FMargin(0.0f, 40.0f, 0.0f, 0.0f));
		}
		SetRenderOpacity(0.0f);
	}
	DevourUI::ApplyGameFont(WidgetTree);
	return Super::RebuildWidget();
}

void UDevourLoreCard::NativeTick(const FGeometry& MyGeometry, float InDeltaTime)
{
	Super::NativeTick(MyGeometry, InDeltaTime);
	// real time on purpose: a paused world must not freeze its own fade
	Age += InDeltaTime;

	constexpr float FadeTime = 0.6f;
	if (bPausing)
	{
		SetRenderOpacity(FMath::Clamp(Age / FadeTime, 0.0f, 1.0f));
		const float Dim = FMath::Clamp(Age / FadeTime, 0.0f, 1.0f);
		if (Backdrop) Backdrop->SetBrushColor(bArtBackdrop ? FLinearColor(1.0f, 1.0f, 1.0f, 0.88f * Dim) : FLinearColor(0.0f, 0.0f, 0.0f, 0.6f * Dim));
		if (HintText) HintText->SetRenderOpacity(Age > InputDelay + 0.6f ? 0.5f + 0.5f * FMath::Sin(Age * 3.0f) : 0.0f);
		return;
	}

	// fade in, hold, fade out
	const float In = FMath::Clamp(Age / FadeTime, 0.0f, 1.0f);
	const float Out = FMath::Clamp((Duration - Age) / FadeTime, 0.0f, 1.0f);
	SetRenderOpacity(FMath::Min(In, Out));
	if (Age >= Duration)
	{
		Dismiss();
	}
}

FReply UDevourLoreCard::NativeOnKeyDown(const FGeometry& InGeometry, const FKeyEvent& InKeyEvent)
{
	if (bPausing && Age >= InputDelay)
	{
		Dismiss();
		return FReply::Handled();
	}
	return Super::NativeOnKeyDown(InGeometry, InKeyEvent);
}

FReply UDevourLoreCard::NativeOnMouseButtonDown(const FGeometry& InGeometry, const FPointerEvent& InMouseEvent)
{
	if (bPausing && Age >= InputDelay)
	{
		Dismiss();
		return FReply::Handled();
	}
	return Super::NativeOnMouseButtonDown(InGeometry, InMouseEvent);
}

void UDevourLoreCard::Dismiss()
{
	if (bDismissed)
	{
		return;
	}
	bDismissed = true;
	if (bPausing)
	{
		DevourAudio::Play2D(this, DevourAudio::ESound::UiLoreClose);
	}
	RemoveFromParent();
}

void UDevourLoreCard::NativeDestruct()
{
	Super::NativeDestruct();
	if (!bPausing)
	{
		return;
	}

	// release this card's pause, then show the next queued card if there is one. a queued card keeps the pause held
	// across the hand over, so the world can't tick for a frame in between
	if (!GetWorld() || GetWorld()->bIsTearingDown)
	{
		CardQueue.Reset();
		return;
	}
	APlayerController* PC = GetOwningPlayer();
	UDevourGameInstance* GI = PC ? Cast<UDevourGameInstance>(PC->GetGameInstance()) : nullptr;
	if (ActiveLoreCard.Get() == this)
	{
		ActiveLoreCard.Reset();
	}
	if (PC && CardQueue.Num() > 0)
	{
		const FQueuedCard Next = CardQueue[0];
		CardQueue.RemoveAt(0);
		ShowCard(PC, Next.Title, Next.Line);
	}
	if (GI)
	{
		GI->PopPause(LorePauseSource);
	}
	if (PC && !ActiveLoreCard.IsValid())
	{
		PC->SetInputMode(FInputModeGameOnly());
		PC->bShowMouseCursor = false;
	}
}
