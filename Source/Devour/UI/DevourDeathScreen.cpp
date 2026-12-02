#include "DevourDeathScreen.h"
#include "Blueprint/WidgetTree.h"
#include "Components/Border.h"
#include "Components/BorderSlot.h"
#include "Components/TextBlock.h"
#include "Components/VerticalBox.h"
#include "Components/VerticalBoxSlot.h"
#include "Brushes/SlateColorBrush.h"
#include "Kismet/GameplayStatics.h"
#include "Core/DevourGameInstance.h"
#include "Core/DevourLore.h"
#include "GameFramework/PlayerController.h"

namespace
{
	UTextBlock* MakeText(UWidgetTree* Tree, FName Name, const TCHAR* Value, int32 Size, const FLinearColor& Color)
	{
		UTextBlock* Label = Tree->ConstructWidget<UTextBlock>(UTextBlock::StaticClass(), Name);
		Label->SetText(FText::FromString(Value));
		FSlateFontInfo Font = Label->GetFont();
		Font.Size = Size;
		Label->SetFont(Font);
		Label->SetColorAndOpacity(FSlateColor(Color));
		Label->SetJustification(ETextJustify::Center);
		return Label;
	}
}

TSharedRef<SWidget> UDevourDeathScreen::RebuildWidget()
{
	if (WidgetTree && !WidgetTree->RootWidget)
	{
		SetIsFocusable(true);

		// the whole screen gets a red wash, the game stays readable underneath
		Tint = WidgetTree->ConstructWidget<UBorder>(UBorder::StaticClass(), TEXT("Tint"));
		Tint->SetBrush(FSlateColorBrush(FLinearColor::White));
		Tint->SetBrushColor(FLinearColor(0.25f, 0.0f, 0.0f, 0.0f));
		Tint->SetHorizontalAlignment(HAlign_Center);
		Tint->SetVerticalAlignment(VAlign_Center);
		WidgetTree->RootWidget = Tint;

		UVerticalBox* Column = WidgetTree->ConstructWidget<UVerticalBox>();
		Tint->SetContent(Column);

		Title = MakeText(WidgetTree, TEXT("Title"), TEXT("YOU DIED"), 84, FLinearColor(0.75f, 0.06f, 0.05f));
		Title->SetRenderOpacity(0.0f);
		Column->AddChildToVerticalBox(Title)->SetHorizontalAlignment(HAlign_Center);

		// a line from the Hunger, deeper in the dungeon it gets more personal
		const FString LevelKey = UGameplayStatics::GetCurrentLevelName(this);
		UTextBlock* Line = MakeText(WidgetTree, TEXT("Line"), *DevourLore::GetDeathLine(LevelKey, FMath::Rand()).ToString(), 24, FLinearColor(0.72f, 0.60f, 0.58f));
		UVerticalBoxSlot* LineSlot = Column->AddChildToVerticalBox(Line);
		LineSlot->SetHorizontalAlignment(HAlign_Center);
		LineSlot->SetPadding(FMargin(0.0f, 18.0f, 0.0f, 0.0f));

		Prompt = MakeText(WidgetTree, TEXT("Prompt"), TEXT("Press Enter or click to respawn"), 22, FLinearColor(0.91f, 0.87f, 0.76f));
		Prompt->SetRenderOpacity(0.0f);
		UVerticalBoxSlot* PromptSlot = Column->AddChildToVerticalBox(Prompt);
		PromptSlot->SetHorizontalAlignment(HAlign_Center);
		PromptSlot->SetPadding(FMargin(0.0f, 36.0f, 0.0f, 0.0f));
	}
	return Super::RebuildWidget();
}

void UDevourDeathScreen::NativeTick(const FGeometry& MyGeometry, float InDeltaTime)
{
	Super::NativeTick(MyGeometry, InDeltaTime);
	// real time, a hit stop dilating the world must not stretch the fade
	Age += InDeltaTime;

	const float Fade = FMath::Clamp(Age / FadeInTime, 0.0f, 1.0f);
	if (Tint) Tint->SetBrushColor(FLinearColor(0.25f, 0.0f, 0.0f, 0.55f * Fade));
	if (Title) Title->SetRenderOpacity(Fade);

	if (Age >= PromptDelay)
	{
		PromptShown = true;
		if (Prompt)
		{
			// slow pulse so it reads as waiting on the player
			Prompt->SetRenderOpacity(0.65f + 0.35f * FMath::Sin(Age * 3.0f));
		}
	}
}

FReply UDevourDeathScreen::NativeOnKeyDown(const FGeometry& InGeometry, const FKeyEvent& InKeyEvent)
{
	const FKey Key = InKeyEvent.GetKey();
	if (PromptShown && (Key == EKeys::Enter || Key == EKeys::SpaceBar || Key == EKeys::R || Key == EKeys::Gamepad_FaceButton_Bottom))
	{
		Respawn();
		return FReply::Handled();
	}
	return Super::NativeOnKeyDown(InGeometry, InKeyEvent);
}

FReply UDevourDeathScreen::NativeOnMouseButtonDown(const FGeometry& InGeometry, const FPointerEvent& InMouseEvent)
{
	if (PromptShown)
	{
		Respawn();
		return FReply::Handled();
	}
	return Super::NativeOnMouseButtonDown(InGeometry, InMouseEvent);
}

void UDevourDeathScreen::Respawn()
{
	if (bRespawning)
	{
		return;
	}
	bRespawning = true;
	// dying wipes whatever this attempt earned: threat, forms, aberrations, ranks go back to what the level began with.
	// the level reload then rebuilds the arena, the boss and the wave state from that
	if (UDevourGameInstance* GI = Cast<UDevourGameInstance>(GetWorld()->GetGameInstance()))
	{
		GI->RestoreLevelSnapshot();
	}
	UGameplayStatics::OpenLevel(this, FName(*UGameplayStatics::GetCurrentLevelName(this, true)));
}
