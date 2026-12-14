#pragma once

#include "CoreMinimal.h"
#include "Blueprint/UserWidget.h"
#include "DevourSettingsPanel.generated.h"

class UButton;
class USlider;
class UTextBlock;
class UVerticalBox;

// the settings sliders, shared by the main menu and the esc menu. values live on the game instance so they carry across levels
UCLASS()
class UDevourSettingsPanel : public UUserWidget
{
	GENERATED_BODY()

protected:

	virtual TSharedRef<SWidget> RebuildWidget() override;

private:

	UFUNCTION()
	void OnMasterChanged(float Value);

	UFUNCTION()
	void OnSfxChanged(float Value);

	UFUNCTION()
	void OnMusicChanged(float Value);

	UFUNCTION()
	void OnSensitivityChanged(float Value);

	UFUNCTION()
	void OnFovChanged(float Value);

	UFUNCTION()
	void OnHeightChanged(float Value);

	UFUNCTION()
	void OnSelfRangeClicked();

	UFUNCTION()
	void OnEnemyRangeClicked();

	UFUNCTION()
	void PlayHover();

	// an on/off button in a labelled row, returns the button and hands back its caption
	UButton* AddToggleRow(UVerticalBox* Column, const TCHAR* Label, bool bOn, UTextBlock*& OutState);

	UPROPERTY(Transient)
	TObjectPtr<UTextBlock> SelfRangeState;

	UPROPERTY(Transient)
	TObjectPtr<UTextBlock> EnemyRangeState;

	// does nothing on the main menu, there is no player there to move the camera on
	void ApplyCamera();

	USlider* AddSliderRow(UVerticalBox* Column, const TCHAR* Label, float Value, float Min, float Max);
};
