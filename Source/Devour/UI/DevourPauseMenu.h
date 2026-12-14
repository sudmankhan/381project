#pragma once

#include "CoreMinimal.h"
#include "Blueprint/UserWidget.h"
#include "DevourPauseMenu.generated.h"

class UButton;
class UTextBlock;

// esc menu: resume, the settings sliders, and a way back to the main menu. holds the "PauseMenu" pause source while open
UCLASS()
class UDevourPauseMenu : public UUserWidget
{
	GENERATED_BODY()

public:

	/** opens the menu, or closes it if it is already open. does nothing when something else (a lore card) already holds the pause */
	static UDevourPauseMenu* Toggle(const UObject* WorldContext);

	static bool IsOpen();

	/** closes the menu and hands control back to the game */
	UFUNCTION(BlueprintCallable, Category = "Pause")
	void Close();

	/** releases every pause, then loads the main menu */
	UFUNCTION(BlueprintCallable, Category = "Pause")
	void QuitToMenu();

protected:

	virtual TSharedRef<SWidget> RebuildWidget() override;
	virtual void NativeDestruct() override;
	virtual FReply NativeOnKeyDown(const FGeometry& InGeometry, const FKeyEvent& InKeyEvent) override;

private:

	UFUNCTION()
	void OnResumeClicked() { Close(); }

	UFUNCTION()
	void OnQuitClicked() { QuitToMenu(); }

	UFUNCTION()
	void OnSoundBoardClicked();

	UFUNCTION()
	void PlayHover();

	UFUNCTION()
	void PlayClick();

	bool bClosed = false;
};
