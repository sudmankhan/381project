#pragma once

#include "CoreMinimal.h"
#include "Blueprint/UserWidget.h"
#include "Combat/DevourFormComponent.h"
#include "DevourFormHUD.generated.h"

class UTextBlock;
class UDevourAberrationComponent;

// bottom strip of all forms, active one lit. built in code, no widget bp needed
UCLASS()
class UDevourFormHUD : public UUserWidget
{
	GENERATED_BODY()

public:

	// call after AddToViewport, labels don't exist before that
	void InitForForms(UDevourFormComponent* InForms);

	void InitForAberrations(UDevourAberrationComponent* InAberrations);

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

	void RefreshWave();
	UPROPERTY(Transient)
	TObjectPtr<UTextBlock> WaveLabel;
};
