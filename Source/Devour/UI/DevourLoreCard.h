#pragma once

#include "CoreMinimal.h"
#include "Blueprint/UserWidget.h"
#include "DevourLoreCard.generated.h"

class UTextBlock;
class UBorder;
class APlayerController;

// one widget for every piece of story text. a toast fades in and out on its own and never stops play.
// a card pauses the game until the player dismisses it, which also pauses the wave
UCLASS()
class UDevourLoreCard : public UUserWidget
{
	GENERATED_BODY()

public:

	/** a title and a line that fade in and out over Duration seconds. play carries on. false if there is nobody to show it to */
	static UDevourLoreCard* ShowToast(const UObject* WorldContext, const FText& Title, const FText& Line, float Duration = 4.0f);

	/** same text, but the game is paused and the card waits for a key or click. several cards queue up behind each other */
	static UDevourLoreCard* ShowCard(const UObject* WorldContext, const FText& Title, const FText& Line);

	/** closes the card and releases its pause. safe to call twice */
	void Dismiss();

	bool IsPausingCard() const { return bPausing; }

protected:

	virtual TSharedRef<SWidget> RebuildWidget() override;
	virtual void NativeTick(const FGeometry& MyGeometry, float InDeltaTime) override;
	virtual void NativeDestruct() override;
	virtual FReply NativeOnKeyDown(const FGeometry& InGeometry, const FKeyEvent& InKeyEvent) override;
	virtual FReply NativeOnMouseButtonDown(const FGeometry& InGeometry, const FPointerEvent& InMouseEvent) override;

private:

	void Setup(const FText& InTitle, const FText& InLine, float InDuration, bool bInPausing);

	UPROPERTY(Transient)
	TObjectPtr<UBorder> Backdrop;

	UPROPERTY(Transient)
	TObjectPtr<UTextBlock> TitleText;

	UPROPERTY(Transient)
	TObjectPtr<UTextBlock> LineText;

	UPROPERTY(Transient)
	TObjectPtr<UTextBlock> HintText;

	float Age = 0.0f;
	float Duration = 4.0f;
	bool bPausing = false;
	bool bDismissed = false;
	bool bArtBackdrop = false;

	FText PendingTitle;
	FText PendingLine;

	// a pausing card ignores input for a moment so the key that caused it can't close it
	static constexpr float InputDelay = 0.5f;
};
