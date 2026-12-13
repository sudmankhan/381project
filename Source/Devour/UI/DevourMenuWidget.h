#pragma once

#include "CoreMinimal.h"
#include "Blueprint/UserWidget.h"
#include "Components/Button.h"
#include "DevourMenuWidget.generated.h"

class UWidgetSwitcher;
class UVerticalBox;
class UTextBlock;
class USizeBox;

DECLARE_DYNAMIC_MULTICAST_DELEGATE_OneParam(FDevourLevelChosen, int32, LevelIndex);

// button that remembers which level it opens. onclick can't carry args, so this does it
UCLASS()
class UDevourLevelButton : public UButton
{
	GENERATED_BODY()

public:

	void Init(int32 InIndex);

	FDevourLevelChosen OnChosen;

private:

	UFUNCTION()
	void HandleClicked();

	int32 LevelIndex = INDEX_NONE;
};

// main menu, help, and level select as pages of one widget. all built in code, no bp needed
UCLASS()
class UDevourMenuWidget : public UUserWidget
{
	GENERATED_BODY()

protected:

	virtual TSharedRef<SWidget> RebuildWidget() override;
	virtual void NativeConstruct() override;
	virtual void NativeDestruct() override;

private:

	enum EPage { PageMain = 0, PageHelp = 1, PageLevels = 2, PageBot = 3 };

	UTextBlock* MakeText(const FText& Text, int32 Size);
	UButton* MakeButton(const FText& Label);
	void AddCentered(UVerticalBox* Box, UWidget* Child, float BottomPad);
	USizeBox* Sized(UWidget* Child, float Width, float Height);
	// wraps a page in the framed menu panel
	UWidget* MakePanel(UWidget* Child);
	void AddPage(UWidget* Page, EHorizontalAlignment Align, const FMargin& PagePadding);

	// rebuilds the buttons from the game instance catalog
	void RefreshLevelList();

	UFUNCTION()
	void OnPlayClicked();

	UFUNCTION()
	void OnHelpClicked();

	UFUNCTION()
	void OnBackClicked();

	UFUNCTION()
	void OnBotClicked();

	UFUNCTION()
	void OnBotNovice();

	UFUNCTION()
	void OnBotSkilled();

	UFUNCTION()
	void OnBotMaster();

	UFUNCTION()
	void PlayHover();

	UFUNCTION()
	void PlayClick();

	UFUNCTION()
	void HandleLevelChosen(int32 LevelIndex);

	UFUNCTION()
	void HandleUnlocksChanged();

	UPROPERTY(Transient)
	TObjectPtr<UWidgetSwitcher> Pages;

	UPROPERTY(Transient)
	TObjectPtr<UVerticalBox> LevelList;
};
