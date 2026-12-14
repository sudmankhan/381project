#pragma once

#include "CoreMinimal.h"
#include "Blueprint/UserWidget.h"
#include "Components/Button.h"
#include "DevourMenuWidget.generated.h"

class UWidgetSwitcher;
class UVerticalBox;
class UTextBlock;
class USizeBox;
class UMediaPlayer;
class UMediaTexture;
class UMediaSoundComponent;
class UImage;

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

// main menu, help, level select and settings as pages of one widget over the title video. all built in code, no bp needed
UCLASS()
class UDevourMenuWidget : public UUserWidget
{
	GENERATED_BODY()

protected:

	virtual TSharedRef<SWidget> RebuildWidget() override;
	virtual void NativeConstruct() override;
	virtual void NativeDestruct() override;

private:

	enum EPage { PageMain = 0, PageHelp = 1, PageLevels = 2, PageSettings = 3, PageBot = 4 };

	UTextBlock* MakeText(const FText& Text, int32 Size);
	UButton* MakeButton(const FText& Label);
	void AddCentered(UVerticalBox* Box, UWidget* Child, float BottomPad);
	USizeBox* Sized(UWidget* Child, float Width, float Height);
	void AddPage(UWidget* Page);

	// the title video from Content/Movies. the intro plays once with sound, then the silent idle loops under it
	void StartVideo();
	void StopVideo();
	UImage* MakeVideoImage(TObjectPtr<UMediaTexture>& Texture);

	UFUNCTION()
	void HandleIntroFinished();

	void HideIntro();

	// the intro sound follows the music slider while it plays
	void ApplyVideoVolume();

	// rebuilds the buttons from the game instance catalog
	void RefreshLevelList();

	UFUNCTION()
	void OnPlayClicked();

	UFUNCTION()
	void OnHelpClicked();

	UFUNCTION()
	void OnBackClicked();

	UFUNCTION()
	void OnSettingsClicked();

	UFUNCTION()
	void OnExitClicked();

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

	UPROPERTY(Transient)
	TObjectPtr<UMediaPlayer> IntroPlayer;

	UPROPERTY(Transient)
	TObjectPtr<UMediaPlayer> IdlePlayer;

	UPROPERTY(Transient)
	TObjectPtr<UMediaTexture> IntroTexture;

	UPROPERTY(Transient)
	TObjectPtr<UMediaTexture> IdleTexture;

	UPROPERTY(Transient)
	TObjectPtr<UImage> IntroImage;

	UPROPERTY(Transient)
	TObjectPtr<UMediaSoundComponent> VideoSound;

	FDelegateHandle VolumeHandle;
};
