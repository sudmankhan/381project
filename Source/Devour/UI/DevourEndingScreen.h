#pragma once

#include "CoreMinimal.h"
#include "Blueprint/UserWidget.h"
#include "DevourEndingScreen.generated.h"

class UBorder;
class UTextBlock;

// the run's last screen: fade to black, a few lines, the logo, credits, then the main menu.
// driven by time alone so it can never leave the player stuck on it
UCLASS()
class UDevourEndingScreen : public UUserWidget
{
	GENERATED_BODY()

public:

	/** takes over the screen and input. false if there is nobody to show it to */
	static bool Show(const UObject* WorldContext);

protected:

	virtual TSharedRef<SWidget> RebuildWidget() override;
	virtual void NativeTick(const FGeometry& MyGeometry, float InDeltaTime) override;
	virtual FReply NativeOnKeyDown(const FGeometry& InGeometry, const FKeyEvent& InKeyEvent) override;
	virtual FReply NativeOnMouseButtonDown(const FGeometry& InGeometry, const FPointerEvent& InMouseEvent) override;

private:

	/** jumps to the credits, or from the credits to the menu */
	void Skip();
	void Finish();

	float GetLogoStart() const;
	float GetCreditsStart() const;

	UPROPERTY(Transient)
	TObjectPtr<UBorder> Backdrop;

	UPROPERTY(Transient)
	TObjectPtr<UTextBlock> LineText;

	UPROPERTY(Transient)
	TObjectPtr<UWidget> Logo;

	UPROPERTY(Transient)
	TObjectPtr<UTextBlock> CreditsText;

	UPROPERTY(Transient)
	TObjectPtr<UTextBlock> HintText;

	TArray<FText> Lines;
	float Age = 0.0f;
	// the player is probably still mashing attack when this comes up
	float SkipAllowedAt = 2.5f;
	bool bPaused = false;
	bool bFinished = false;
};
