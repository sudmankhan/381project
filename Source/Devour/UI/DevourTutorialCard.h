#pragma once

#include "CoreMinimal.h"
#include "Blueprint/UserWidget.h"
#include "Combat/DevourFormComponent.h"
#include "DevourTutorialCard.generated.h"

class UBorder;
class UImage;
class UTextBlock;
class UMediaPlayer;
class UMediaTexture;
class APlayerController;

// the "you learned something new" card: a short looping clip of the power on the left, an explanation on the right.
// it pauses the game until the player dismisses it, like a lore card without the lore. shown in the tutorial only
UCLASS()
class UDevourTutorialCard : public UUserWidget
{
	GENERATED_BODY()

public:

	/** the card for the power taken from this order. null when there is no player to show it to, another card is up, or the order has no power (the base form) */
	static UDevourTutorialCard* Show(const UObject* WorldContext, EDevourForm Order);

	/** where the clip for an order is looked for. a missing file just leaves the video panel on its placeholder */
	static FString GetVideoPath(EDevourForm Order);

	/** the text a card shows for an order. false for the base form */
	struct FContent
	{
		FText Kicker;
		FText Power;
		FText OrderName;
		FText Body;
		FText Controls;
	};
	static bool GetContent(EDevourForm Order, FContent& Out);

	/** closes the card and releases its pause. safe to call twice */
	void Dismiss();

	bool IsDismissed() const { return bDismissed; }

protected:

	virtual TSharedRef<SWidget> RebuildWidget() override;
	virtual void NativeTick(const FGeometry& MyGeometry, float InDeltaTime) override;
	virtual void NativeDestruct() override;
	virtual FReply NativeOnKeyDown(const FGeometry& InGeometry, const FKeyEvent& InKeyEvent) override;
	virtual FReply NativeOnMouseButtonDown(const FGeometry& InGeometry, const FPointerEvent& InMouseEvent) override;

private:

	void Setup(EDevourForm InOrder);
	void StartVideo();

	UPROPERTY(Transient)
	TObjectPtr<UBorder> Backdrop;

	UPROPERTY(Transient)
	TObjectPtr<UImage> VideoImage;

	UPROPERTY(Transient)
	TObjectPtr<UTextBlock> Placeholder;

	UPROPERTY(Transient)
	TObjectPtr<UTextBlock> HintText;

	UPROPERTY(Transient)
	TObjectPtr<UMediaPlayer> VideoPlayer;

	UPROPERTY(Transient)
	TObjectPtr<UMediaTexture> VideoTexture;

	EDevourForm Order = EDevourForm::Base;
	float Age = 0.0f;
	bool bDismissed = false;
	bool bHasVideo = false;

	// ignores input for a moment so the key that caused the card can't close it, and the text can actually be read
	static constexpr float InputDelay = 1.0f;
};
