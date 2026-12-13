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
class ADevourCharacter;
class ADevourPosePreview;
class UButton;
class UHorizontalBox;
class UProgressBar;

// the power card: the character posing with the order's weapon on the left, an explanation on the right. two uses.
// "you learned something new" in the tutorial, closed by any key, where a looping clip takes the pose's place if there is one.
// and the skills screen (tab), the same card with a row to pick from and each power's current state. both pause the game
UCLASS()
class UDevourTutorialCard : public UUserWidget
{
	GENERATED_BODY()

public:

	/** the card for the power taken from this order. null when there is no player to show it to, another card is up, or the order has no power (the base form) */
	static UDevourTutorialCard* Show(const UObject* WorldContext, EDevourForm Order);

	/** the skills screen, opened on the equipped power. null when something else owns the screen */
	static UDevourTutorialCard* ShowSkills(const UObject* WorldContext);

	/** turns a new card into the skills screen, before it is built */
	void SetupSkills(ADevourCharacter* InPlayer);

	/** which power the skills screen shows, 0-3 in card order */
	void Select(int32 Index);

	int32 GetSelected() const { return Selected; }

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
	// the skills screen takes keys on the way down, so a clicked button or slate's tab navigation can't eat them
	virtual FReply NativeOnPreviewKeyDown(const FGeometry& InGeometry, const FKeyEvent& InKeyEvent) override;
	virtual FReply NativeOnKeyDown(const FGeometry& InGeometry, const FKeyEvent& InKeyEvent) override;
	virtual FReply NativeOnMouseButtonDown(const FGeometry& InGeometry, const FPointerEvent& InMouseEvent) override;

private:

	static UDevourTutorialCard* Present(APlayerController* PC, UDevourTutorialCard* Card);
	void Setup(EDevourForm InOrder);
	void StartVideo();
	/** the text, pose and state for the current order */
	void Refresh();
	void RefreshSkill();
	void ShowPose();
	UWidget* MakeTabs();

	UFUNCTION()
	void HandleTab0() { Select(0); }
	UFUNCTION()
	void HandleTab1() { Select(1); }
	UFUNCTION()
	void HandleTab2() { Select(2); }
	UFUNCTION()
	void HandleTab3() { Select(3); }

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

	UPROPERTY(Transient)
	TObjectPtr<class USizeBox> PreviewBox;
	UPROPERTY(Transient)
	TObjectPtr<UImage> PoseImage;
	UPROPERTY(Transient)
	TObjectPtr<ADevourPosePreview> Preview;
	UPROPERTY(Transient)
	TObjectPtr<ADevourCharacter> Player;

	UPROPERTY(Transient)
	TObjectPtr<UTextBlock> KickerText;
	UPROPERTY(Transient)
	TObjectPtr<UTextBlock> PowerText;
	UPROPERTY(Transient)
	TObjectPtr<UTextBlock> OrderText;
	UPROPERTY(Transient)
	TObjectPtr<UTextBlock> BodyText;
	UPROPERTY(Transient)
	TObjectPtr<UTextBlock> ControlsText;

	// skills screen only
	UPROPERTY(Transient)
	TObjectPtr<UHorizontalBox> RankRow;
	UPROPERTY(Transient)
	TObjectPtr<UTextBlock> StateText;
	UPROPERTY(Transient)
	TObjectPtr<UProgressBar> CooldownBar;
	UPROPERTY(Transient)
	TArray<TObjectPtr<class UBorder>> TabFrames;

	bool bSkills = false;
	int32 Selected = 0;
	/** shots still to take of the current pose, the first can beat the textures streaming in */
	int32 ShotsLeft = 0;

	EDevourForm Order = EDevourForm::Base;
	float Age = 0.0f;
	bool bDismissed = false;
	bool bHasVideo = false;

	// ignores input for a moment so the key that caused the card can't close it, and the text can actually be read
	static constexpr float InputDelay = 1.0f;
};
