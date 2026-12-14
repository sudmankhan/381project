#include "DevourExitMarker.h"
#include "DevourUIStyle.h"
#include "Blueprint/WidgetLayoutLibrary.h"
#include "Blueprint/WidgetTree.h"
#include "Components/Border.h"
#include "Components/CanvasPanel.h"
#include "Components/CanvasPanelSlot.h"
#include "Components/TextBlock.h"
#include "GameFramework/Pawn.h"
#include "GameFramework/PlayerController.h"

namespace
{
	UTextBlock* MakeExitText(UWidgetTree* Tree, FName Name, int32 Size)
	{
		UTextBlock* Label = Tree->ConstructWidget<UTextBlock>(UTextBlock::StaticClass(), Name);
		FSlateFontInfo Font = Label->GetFont();
		Font.Size = Size;
		Label->SetFont(Font);
		Label->SetColorAndOpacity(FSlateColor(DevourUI::Bone));
		Label->SetJustification(ETextJustify::Center);
		Label->SetShadowOffset(FVector2D(1.0f, 2.0f));
		Label->SetShadowColorAndOpacity(FLinearColor(0.0f, 0.0f, 0.0f, 0.9f));
		return Label;
	}
}

TSharedRef<SWidget> UDevourExitMarker::RebuildWidget()
{
	if (WidgetTree && !WidgetTree->RootWidget)
	{
		UCanvasPanel* Root = WidgetTree->ConstructWidget<UCanvasPanel>(UCanvasPanel::StaticClass(), TEXT("Root"));
		WidgetTree->RootWidget = Root;

		// low on screen so it never sits on top of the toasts near the top
		Banner = WidgetTree->ConstructWidget<UBorder>(UBorder::StaticClass(), TEXT("Banner"));
		Banner->SetBrush(DevourUI::ImageBrush(TEXT("T_Banner_Victory"), FVector2D(760.0f, 104.0f)));
		Banner->SetHorizontalAlignment(HAlign_Center);
		Banner->SetVerticalAlignment(VAlign_Center);
		// the art's dark panel sits below the middle of the image, not on it
		Banner->SetPadding(FMargin(0.0f, 8.0f, 0.0f, 0.0f));
		UTextBlock* Words = MakeExitText(WidgetTree, TEXT("Words"), 28);
		Words->SetText(NSLOCTEXT("DevourHUD", "ExitOpenBanner", "The way is open"));
		DevourUI::UseStoryFont(Words);
		Banner->SetContent(Words);
		Banner->SetRenderOpacity(0.0f);
		UCanvasPanelSlot* BannerSlot = Root->AddChildToCanvas(Banner);
		BannerSlot->SetAnchors(FAnchors(0.5f, 0.79f));
		BannerSlot->SetAlignment(FVector2D(0.5f, 0.5f));
		BannerSlot->SetSize(FVector2D(760.0f, 104.0f));

		Marker = MakeExitText(WidgetTree, TEXT("Marker"), 18);
		Marker->SetVisibility(ESlateVisibility::Hidden);
		UCanvasPanelSlot* MarkerSlot = Root->AddChildToCanvas(Marker);
		MarkerSlot->SetAlignment(FVector2D(0.5f, 0.5f));
		MarkerSlot->SetAutoSize(true);
	}
	DevourUI::ApplyGameFont(WidgetTree);
	return Super::RebuildWidget();
}

void UDevourExitMarker::NativeTick(const FGeometry& MyGeometry, float InDeltaTime)
{
	Super::NativeTick(MyGeometry, InDeltaTime);
	Age += InDeltaTime;

	if (Banner)
	{
		Banner->SetRenderOpacity(FMath::Clamp(FMath::Min(Age / 0.4f, (4.0f - Age) / 0.8f), 0.0f, 1.0f));
	}

	APlayerController* PC = GetOwningPlayer();
	if (!Marker || !PC || !PC->PlayerCameraManager || !PC->GetPawn()) return;

	const float Scale = FMath::Max(UWidgetLayoutLibrary::GetViewportScale(this), 0.01f);
	const FVector2D Screen = UWidgetLayoutLibrary::GetViewportSize(this) / Scale;
	const float Distance = FVector::Dist(PC->GetPawn()->GetActorLocation(), Target);
	// close enough for the door's own prompt, or the camera is off looking at the door
	if (Distance < 400.0f || PC->GetViewTarget() != PC->GetPawn())
	{
		Marker->SetVisibility(ESlateVisibility::Hidden);
		return;
	}

	const FVector2D Margin(90.0f, 90.0f);
	FVector2D Position;
	const bool bInFront = UWidgetLayoutLibrary::ProjectWorldLocationToWidgetPosition(PC, Target, Position, false);
	if (!bInFront || Position.X < Margin.X || Position.Y < Margin.Y || Position.X > Screen.X - Margin.X || Position.Y > Screen.Y - Margin.Y)
	{
		// off screen or behind: slide along the edge on the side you'd turn toward
		const FVector Local = PC->PlayerCameraManager->GetCameraRotation().UnrotateVector(Target - PC->PlayerCameraManager->GetCameraLocation());
		FVector2D Direction(Local.Y, -Local.Z);
		if (Local.X < 0.0f && Direction.IsNearlyZero(1.0f)) Direction = FVector2D(0.0f, 1.0f);
		Direction = Direction.GetSafeNormal();
		const FVector2D Half = Screen * 0.5f - Margin;
		const float Reach = FMath::Min(Half.X / FMath::Max(FMath::Abs(Direction.X), 0.001f), Half.Y / FMath::Max(FMath::Abs(Direction.Y), 0.001f));
		Position = Screen * 0.5f + Direction * Reach;
	}

	Marker->SetText(FText::Format(NSLOCTEXT("DevourHUD", "ExitMarker", "DOOR  {0}m"), FText::AsNumber(FMath::RoundToInt(Distance / 100.0f))));
	Marker->SetVisibility(ESlateVisibility::HitTestInvisible);
	if (UCanvasPanelSlot* MarkerSlot = Cast<UCanvasPanelSlot>(Marker->Slot))
	{
		MarkerSlot->SetPosition(Position);
	}
}
