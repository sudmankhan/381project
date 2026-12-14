#include "DevourEndingScreen.h"
#include "DevourUIStyle.h"
#include "Core/DevourGameInstance.h"
#include "Core/DevourLore.h"
#include "Blueprint/WidgetTree.h"
#include "Brushes/SlateColorBrush.h"
#include "Components/Border.h"
#include "Components/Image.h"
#include "Components/Overlay.h"
#include "Components/OverlaySlot.h"
#include "Components/TextBlock.h"
#include "Engine/Texture2D.h"
#include "GameFramework/PlayerController.h"
#include "Kismet/GameplayStatics.h"

namespace
{
	const FName EndingPauseSource(TEXT("Ending"));

	constexpr float BlackTime = 1.5f;
	constexpr float LineTime = 4.0f;
	constexpr float LogoTime = 4.0f;
	constexpr float CreditsTime = 14.0f;
	constexpr float EndingFadeTime = 0.8f;

	// 0 outside the window, eased up and down at its edges
	float Window(float Age, float Start, float Length)
	{
		return FMath::Clamp(FMath::Min(Age - Start, Start + Length - Age) / EndingFadeTime, 0.0f, 1.0f);
	}

	UTextBlock* MakeEndingText(UWidgetTree* Tree, UOverlay* Parent, int32 Size, const FLinearColor& Color, EVerticalAlignment Vertical)
	{
		UTextBlock* Label = Tree->ConstructWidget<UTextBlock>();
		FSlateFontInfo Font = Label->GetFont();
		Font.Size = Size;
		Label->SetFont(Font);
		Label->SetColorAndOpacity(FSlateColor(Color));
		Label->SetJustification(ETextJustify::Center);
		Label->SetRenderOpacity(0.0f);
		UOverlaySlot* Slot = Parent->AddChildToOverlay(Label);
		Slot->SetHorizontalAlignment(HAlign_Center);
		Slot->SetVerticalAlignment(Vertical);
		Slot->SetPadding(FMargin(40.0f));
		return Label;
	}
}

bool UDevourEndingScreen::Show(const UObject* WorldContext)
{
	APlayerController* PC = UGameplayStatics::GetPlayerController(WorldContext, 0);
	if (!PC || !PC->IsLocalController())
	{
		return false;
	}
	UDevourEndingScreen* Screen = CreateWidget<UDevourEndingScreen>(PC, UDevourEndingScreen::StaticClass());
	Screen->Lines = DevourLore::GetEndingLines();
	Screen->SetIsFocusable(true);
	// over everything, the death screen and pause menu included
	Screen->AddToViewport(200);

	// ui only, so nothing can swing, roll or open a menu underneath
	PC->FlushPressedKeys();
	FInputModeUIOnly Mode;
	Mode.SetWidgetToFocus(Screen->TakeWidget());
	PC->SetInputMode(Mode);
	PC->bShowMouseCursor = false;
	return true;
}

TSharedRef<SWidget> UDevourEndingScreen::RebuildWidget()
{
	if (WidgetTree && !WidgetTree->RootWidget)
	{
		Backdrop = WidgetTree->ConstructWidget<UBorder>(UBorder::StaticClass(), TEXT("Backdrop"));
		Backdrop->SetBrush(FSlateColorBrush(FLinearColor::White));
		Backdrop->SetBrushColor(FLinearColor(0.0f, 0.0f, 0.0f, 0.0f));
		Backdrop->SetHorizontalAlignment(HAlign_Fill);
		Backdrop->SetVerticalAlignment(VAlign_Fill);
		WidgetTree->RootWidget = Backdrop;

		UOverlay* Stack = WidgetTree->ConstructWidget<UOverlay>();
		Backdrop->SetContent(Stack);

		LineText = MakeEndingText(WidgetTree, Stack, 30, DevourUI::Bone, VAlign_Center);
		DevourUI::UseStoryFont(LineText);

		if (const UTexture2D* Title = DevourUI::Texture(TEXT("T_Menu_Logo")))
		{
			UImage* Image = WidgetTree->ConstructWidget<UImage>();
			// imported size, GetSizeX is a square placeholder while the editor is still building the texture
			const FIntPoint Size = Title->GetImportedSize();
			const float Aspect = Size.Y / float(FMath::Max(Size.X, 1));
			Image->SetBrush(DevourUI::ImageBrush(TEXT("T_Menu_Logo"), FVector2D(760.0f, 760.0f * Aspect)));
			Image->SetRenderOpacity(0.0f);
			// not called Slot, the widget already has a member by that name
			UOverlaySlot* ImageSlot = Stack->AddChildToOverlay(Image);
			ImageSlot->SetHorizontalAlignment(HAlign_Center);
			ImageSlot->SetVerticalAlignment(VAlign_Center);
			Logo = Image;
		}
		else
		{
			UTextBlock* Fallback = MakeEndingText(WidgetTree, Stack, 84, DevourUI::Bone, VAlign_Center);
			DevourUI::UseStoryFont(Fallback);
			Fallback->SetText(NSLOCTEXT("DevourLore", "EndingLogo", "DEVOUR"));
			Logo = Fallback;
		}

		CreditsText = MakeEndingText(WidgetTree, Stack, 20, DevourUI::Bone, VAlign_Center);
		DevourUI::UseStoryFont(CreditsText);
		CreditsText->SetText(DevourLore::GetCredits());

		HintText = MakeEndingText(WidgetTree, Stack, 14, DevourUI::Muted, VAlign_Bottom);
		HintText->SetText(NSLOCTEXT("DevourLore", "EndingSkip", "Press any key to skip"));
	}
	DevourUI::ApplyGameFont(WidgetTree);
	return Super::RebuildWidget();
}

float UDevourEndingScreen::GetLogoStart() const
{
	return BlackTime + LineTime * Lines.Num();
}

float UDevourEndingScreen::GetCreditsStart() const
{
	return GetLogoStart() + LogoTime;
}

void UDevourEndingScreen::NativeTick(const FGeometry& MyGeometry, float InDeltaTime)
{
	Super::NativeTick(MyGeometry, InDeltaTime);
	// real time, the world gets paused under this. capped so a hitch can't eat a line
	Age += FMath::Min(InDeltaTime, 0.1f);

	if (Backdrop) Backdrop->SetBrushColor(FLinearColor(0.0f, 0.0f, 0.0f, FMath::Clamp(Age / BlackTime, 0.0f, 1.0f)));

	// frozen only once it's hidden, so the player doesn't see the world stop mid fade
	if (!bPaused && Age >= BlackTime)
	{
		bPaused = true;
		if (UDevourGameInstance* GI = Cast<UDevourGameInstance>(GetGameInstance()))
		{
			GI->PushPause(EndingPauseSource);
		}
	}

	if (LineText && Lines.Num() > 0)
	{
		const int32 Index = FMath::Clamp(FMath::FloorToInt32((Age - BlackTime) / LineTime), 0, Lines.Num() - 1);
		LineText->SetText(Lines[Index]);
		LineText->SetRenderOpacity(Window(Age, BlackTime + LineTime * Index, LineTime));
	}
	if (Logo) Logo->SetRenderOpacity(Window(Age, GetLogoStart(), LogoTime));
	if (CreditsText) CreditsText->SetRenderOpacity(Window(Age, GetCreditsStart(), CreditsTime));
	if (HintText) HintText->SetRenderOpacity(Age >= SkipAllowedAt ? 0.6f : 0.0f);

	if (Age >= GetCreditsStart() + CreditsTime)
	{
		Finish();
	}
}

void UDevourEndingScreen::Skip()
{
	if (Age < SkipAllowedAt)
	{
		return;
	}
	if (Age < GetCreditsStart())
	{
		Age = GetCreditsStart();
		SkipAllowedAt = Age + 1.0f;
		return;
	}
	Finish();
}

void UDevourEndingScreen::Finish()
{
	if (bFinished)
	{
		return;
	}
	bFinished = true;
	if (UDevourGameInstance* GI = Cast<UDevourGameInstance>(GetGameInstance()))
	{
		// the story loops back to the bed, so the next run starts with nothing
		GI->ResetRun();
		GI->ClearPauses();
	}
	UGameplayStatics::OpenLevel(this, FName(TEXT("Lvl_MainMenu")));
}

FReply UDevourEndingScreen::NativeOnKeyDown(const FGeometry& InGeometry, const FKeyEvent& InKeyEvent)
{
	// a key held from the fight must not count
	if (!InKeyEvent.IsRepeat())
	{
		Skip();
	}
	return FReply::Handled();
}

FReply UDevourEndingScreen::NativeOnMouseButtonDown(const FGeometry& InGeometry, const FPointerEvent& InMouseEvent)
{
	Skip();
	return FReply::Handled();
}
