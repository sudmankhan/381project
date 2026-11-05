#pragma once

#include "CoreMinimal.h"
#include "Blueprint/UserWidget.h"
#include "Combat/DevourFormComponent.h"
#include "DevourFormHUD.generated.h"

class UTextBlock;

// bottom strip of all forms, active one lit. built in code, no widget bp needed
UCLASS()
class UDevourFormHUD : public UUserWidget
{
	GENERATED_BODY()

public:

	// call after AddToViewport, labels don't exist before that
	void InitForForms(UDevourFormComponent* InForms);

protected:

	virtual TSharedRef<SWidget> RebuildWidget() override;

private:

	UFUNCTION()
	void HandleFormChanged(EDevourForm NewForm);

	void Refresh();

	UPROPERTY(Transient)
	TArray<TObjectPtr<UTextBlock>> Labels;

	UPROPERTY(Transient)
	TObjectPtr<UDevourFormComponent> Forms;
};
