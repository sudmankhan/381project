#include "DevourLoreCard.h"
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
	const FName PauseSourceName(TEXT("LoreCard"));

	UTextBlock* MakeText(UWidgetTree* Tree, FName Name, int32 Size, const FLinearColor& Color)
	{
		UTextBlock* Label = Tree->ConstructWidget<UTextBlock>(UTextBlock::StaticClass(), Name);
		FSlateFontInfo Font = Label->GetFont();
		Font.Size = Size;
		Label->SetFont(Font);
		Label->SetColorAndOpacity(FSlateColor(Color));
		Label->SetJustification(ETextJustify::Center);
		Label->SetAutoWrapText(true);
		return Label;
	}

	// cards waiting behind the one on screen
	struct FQueuedCard
	{
		FText Title;
		FText Line;
	};
	TArray<FQueuedCard> CardQueue;
	TWeakObjectPtr<UDevourLoreCard> ActiveCard;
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
	if (ActiveCard.IsValid())
	{
		CardQueue.Add({ Title, Line });
		return nullptr;
	}

	UDevourLoreCard* Card = CreateWidget<UDevourLoreCard>(PC, UDevourLoreCard::StaticClass());
	Card->Setup(Title, Line, 0.0f, true);
	Card->AddToViewport(60);
	ActiveCard = Card;

	if (UDevourGameInstance* GI = Cast<UDevourGameInstance>(PC->GetGameInstance()))
	{
		GI->PushPause(PauseSourceName);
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
		Backdrop->SetBrush(FSlateColorBrush(FLinearColor::White));
		Backdrop->SetBrushColor(FLinearColor(0.0f, 0.0f, 0.0f, 0.0f));
		Backdrop->SetHorizontalAlignment(HAlign_Center);
		Backdrop->SetVerticalAlignment(bPausing ? VAlign_Center : VAlign_Top);
		Backdrop->SetPadding(bPausing ? FMargin(0.0f) : FMargin(0.0f, 140.0f, 0.0f, 0.0f));
		WidgetTree->RootWidget = Backdrop;

		UVerticalBox* Column = WidgetTree->ConstructWidget<UVerticalBox>();
		Backdrop->SetContent(Column);

		TitleText = MakeText(WidgetTree, TEXT("Title"), bPausing ? 56 : 40, FLinearColor(0.91f, 0.87f, 0.76f));
		TitleText->SetText(PendingTitle);
		Column->AddChildToVerticalBox(TitleText)->SetHorizontalAlignment(HAlign_Center);

		LineText = MakeText(WidgetTree, TEXT("Line"), bPausing ? 24 : 20, FLinearColor(0.72f, 0.68f, 0.60f));
		LineText->SetText(PendingLine);
		UVerticalBoxSlot* LineSlot = Column->AddChildToVerticalBox(LineText);
		LineSlot->SetHorizontalAlignment(HAlign_Center);
		LineSlot->SetPadding(FMargin(40.0f, 14.0f, 40.0f, 0.0f));

		if (bPausing)
		{
			HintText = MakeText(WidgetTree, TEXT("Hint"), 14, FLinearColor(0.52f, 0.50f, 0.46f));
			HintText->SetText(NSLOCTEXT("DevourLore", "Continue", "Press any key to continue"));
			HintText->SetRenderOpacity(0.0f);
			UVerticalBoxSlot* HintSlot = Column->AddChildToVerticalBox(HintText);
			HintSlot->SetHorizontalAlignment(HAlign_Center);
			HintSlot->SetPadding(FMargin(0.0f, 40.0f, 0.0f, 0.0f));
		}
		SetRenderOpacity(0.0f);
	}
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
		if (Backdrop) Backdrop->SetBrushColor(FLinearColor(0.0f, 0.0f, 0.0f, 0.6f * FMath::Clamp(Age / FadeTime, 0.0f, 1.0f)));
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
	if (ActiveCard.Get() == this)
	{
		ActiveCard.Reset();
	}
	if (PC && CardQueue.Num() > 0)
	{
		const FQueuedCard Next = CardQueue[0];
		CardQueue.RemoveAt(0);
		ShowCard(PC, Next.Title, Next.Line);
	}
	if (GI)
	{
		GI->PopPause(PauseSourceName);
	}
	if (PC && !ActiveCard.IsValid())
	{
		PC->SetInputMode(FInputModeGameOnly());
		PC->bShowMouseCursor = false;
	}
}
