#pragma once

#include "CoreMinimal.h"
#include "Blueprint/UserWidget.h"
#include "DevourPauseMenu.generated.h"

class USlider;
class UButton;
class UTextBlock;

// esc menu: resume, volume and mouse sliders, and a way back to the main menu. holds the "PauseMenu" pause source while open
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

	UFUNCTION()
	void OnMasterChanged(float Value);

	UFUNCTION()
	void OnSfxChanged(float Value);

	UFUNCTION()
	void OnMusicChanged(float Value);

	UFUNCTION()
	void OnSensitivityChanged(float Value);

	USlider* AddSliderRow(class UVerticalBox* Column, const TCHAR* Label, float Value, float Min, float Max);

	UPROPERTY(Transient)
	TObjectPtr<USlider> MasterSlider;

	UPROPERTY(Transient)
	TObjectPtr<USlider> SfxSlider;

	UPROPERTY(Transient)
	TObjectPtr<USlider> MusicSlider;

	UPROPERTY(Transient)
	TObjectPtr<USlider> SensitivitySlider;

	bool bClosed = false;
};
