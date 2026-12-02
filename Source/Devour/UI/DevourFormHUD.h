#pragma once

#include "CoreMinimal.h"
#include "Blueprint/UserWidget.h"
#include "Combat/DevourFormComponent.h"
#include "DevourFormHUD.generated.h"

class UTextBlock;
class UProgressBar;
class UBorder;
class UHorizontalBox;
class UImage;
class UMaterialInstanceDynamic;
class UOverlay;
class UWidget;
class ADevourCharacter;
class ADevourBoss;
class UDevourAberrationComponent;
class UDevourProgressionComponent;

// Native combat HUD: health, forms, and visual aberration progression.
UCLASS()
class UDevourFormHUD : public UUserWidget
{
	GENERATED_BODY()

public:

	// call after AddToViewport, labels don't exist before that
	void InitForForms(UDevourFormComponent* InForms);

	void InitForAberrations(UDevourAberrationComponent* InAberrations);

	void InitForProgression(UDevourProgressionComponent* InProgression);

	void InitForDevour(ADevourCharacter* InCharacter);

	/** a switch was pressed during the cooldown, flash the form row so the refusal is seen */
	void FlashFormCooldown();

protected:

	virtual TSharedRef<SWidget> RebuildWidget() override;

	// cooldown text counts down every frame
	virtual void NativeTick(const FGeometry& MyGeometry, float InDeltaTime) override;

private:

	UFUNCTION()
	void HandleFormChanged(EDevourForm NewForm);

	void Refresh();

	UPROPERTY(Transient)
	TArray<TObjectPtr<UTextBlock>> Labels;

	UPROPERTY(Transient)
	TArray<TObjectPtr<UBorder>> FormCards;

	void RefreshAberration();

	// switch cooldown: a grey overlay draining off every form you could otherwise take
	void RefreshFormCooldown(float DeltaTime);

	/** a card with its overlay, so the active one can grow as a whole */
	UPROPERTY(Transient)
	TArray<TObjectPtr<UOverlay>> FormStacks;
	UPROPERTY(Transient)
	TArray<TObjectPtr<UProgressBar>> FormShades;
	UPROPERTY(Transient)
	TArray<TObjectPtr<UImage>> FormIcons;
	UPROPERTY(Transient)
	TArray<TObjectPtr<UBorder>> FormMarks;
	float ShiftFlashLeft = 0.0f;
	static constexpr float ShiftFlashDuration = 0.5f;

	UPROPERTY(Transient)
	TArray<TObjectPtr<UImage>> AberrationArt;
	UPROPERTY(Transient)
	TArray<TObjectPtr<UImage>> AberrationLockedArt;
	UPROPERTY(Transient)
	TArray<TObjectPtr<UProgressBar>> AberrationShades;

	UPROPERTY(Transient)
	TObjectPtr<UDevourFormComponent> Forms;

	UPROPERTY(Transient)
	TObjectPtr<UDevourAberrationComponent> Aberrations;

	UPROPERTY(Transient)
	TArray<TObjectPtr<UTextBlock>> AberrationNames;
	UPROPERTY(Transient)
	TArray<TObjectPtr<UTextBlock>> AberrationStates;
	UPROPERTY(Transient)
	TArray<TObjectPtr<UBorder>> AberrationCards;
	UPROPERTY(Transient)
	TArray<TObjectPtr<UProgressBar>> CooldownBars;
	UPROPERTY(Transient)
	TArray<TObjectPtr<UHorizontalBox>> RankRows;

	float CooldownPeaks[4] = {};
	/** which card frame each power shows, so the brush is only swapped on a change */
	int32 AberrationCardArt[4] = {};

	void RefreshProgression();

	UPROPERTY(Transient)
	TObjectPtr<UDevourProgressionComponent> Progression;

	void RefreshHealth();
	UPROPERTY(Transient)
	TObjectPtr<UProgressBar> HealthBar;
	UPROPERTY(Transient)
	TObjectPtr<UTextBlock> HealthLabel;
	bool bHealthCritical = false;

	void RefreshWave();
	UPROPERTY(Transient)
	TObjectPtr<UTextBlock> WaveLabel;

	// boss bar, only shows while a living boss exists
	void RefreshBoss(float DeltaTime);
	UPROPERTY(Transient)
	TObjectPtr<UBorder> BossPanel;
	UPROPERTY(Transient)
	TObjectPtr<UTextBlock> BossNameLabel;
	UPROPERTY(Transient)
	TObjectPtr<UProgressBar> BossBar;
	UPROPERTY(Transient)
	TObjectPtr<UImage> BossFrame;
	void SetBossEnraged(bool bEnraged);
	bool bBossEnraged = false;
	TWeakObjectPtr<ADevourBoss> TrackedBoss;
	// big center text for the phase change and the kill, fades on its own
	void ShowBossBanner(const FText& Message, const FLinearColor& Color);
	void SetBossMusic(bool bBoss) const;
	UPROPERTY(Transient)
	TObjectPtr<UTextBlock> BossBanner;
	float BossBannerAge = 999.0f;
	int32 LastBossPhase = 1;
	// the boss scan walks every actor of the class, so it runs a couple of times a second
	float BossScanTimer = 0.0f;

	// devour prompt and hold bar
	void RefreshDevour(float DeltaTime);

	UPROPERTY(Transient)
	TObjectPtr<ADevourCharacter> Devourer;

	UPROPERTY(Transient)
	TObjectPtr<UTextBlock> DevourPrompt;

	UPROPERTY(Transient)
	TObjectPtr<UProgressBar> DevourBar;
	UPROPERTY(Transient)
	TObjectPtr<UWidget> DevourRing;
	UPROPERTY(Transient)
	TObjectPtr<UMaterialInstanceDynamic> DevourRingFill;

	// the corpse scan walks every enemy, so it runs a few times a second not every frame
	float PromptScanTimer = 0.0f;
	bool bCorpseNearby = false;

	// big centered banner when a class rank goes up
	UFUNCTION()
	void HandleRankUp(EDevourForm EnemyClass, int32 NewRank);

	void RefreshRankBanner(float DeltaTime);

	UPROPERTY(Transient)
	TObjectPtr<UTextBlock> RankBanner;

	float RankBannerAge = 0.0f;
	bool bRankBannerActive = false;

	static constexpr float RankBannerDuration = 2.5f;
};
