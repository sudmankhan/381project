#pragma once

#include "CoreMinimal.h"
#include "Blueprint/UserWidget.h"
#include "Combat/DevourFormComponent.h"
#include "DevourFormHUD.generated.h"

class UTextBlock;
class UProgressBar;
class ADevourCharacter;
class UDevourAberrationComponent;
class UDevourProgressionComponent;

// bottom strip of all forms, active one lit. built in code, no widget bp needed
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

	void RefreshAberration();

	UPROPERTY(Transient)
	TObjectPtr<UDevourFormComponent> Forms;

	UPROPERTY(Transient)
	TObjectPtr<UDevourAberrationComponent> Aberrations;

	UPROPERTY(Transient)
	TObjectPtr<UTextBlock> AberrationLabel;

	void RefreshProgression();

	UPROPERTY(Transient)
	TObjectPtr<UDevourProgressionComponent> Progression;

	UPROPERTY(Transient)
	TObjectPtr<UTextBlock> ProgressionLabel;

	void RefreshWave();
	UPROPERTY(Transient)
	TObjectPtr<UTextBlock> WaveLabel;

	// devour prompt and hold bar
	void RefreshDevour(float DeltaTime);

	UPROPERTY(Transient)
	TObjectPtr<ADevourCharacter> Devourer;

	UPROPERTY(Transient)
	TObjectPtr<UTextBlock> DevourPrompt;

	UPROPERTY(Transient)
	TObjectPtr<UProgressBar> DevourBar;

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
