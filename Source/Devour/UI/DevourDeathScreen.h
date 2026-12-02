#pragma once

#include "CoreMinimal.h"
#include "Blueprint/UserWidget.h"
#include "DevourDeathScreen.generated.h"

class UBorder;
class UTextBlock;

// transparent "you died" overlay. the world stays visible underneath. respawning reloads the current level,
// which resets the arena, the boss and every wave
UCLASS()
class UDevourDeathScreen : public UUserWidget
{
	GENERATED_BODY()

public:

	/** reloads the current level. safe to call more than once, only the first counts */
	UFUNCTION(BlueprintCallable, Category = "Death")
	void Respawn();

	bool IsRespawnPromptShown() const { return PromptShown; }

protected:

	virtual TSharedRef<SWidget> RebuildWidget() override;
	virtual void NativeTick(const FGeometry& MyGeometry, float InDeltaTime) override;
	virtual FReply NativeOnKeyDown(const FGeometry& InGeometry, const FKeyEvent& InKeyEvent) override;
	virtual FReply NativeOnMouseButtonDown(const FGeometry& InGeometry, const FPointerEvent& InMouseEvent) override;

	/** seconds before the respawn prompt appears, so a button mash at the moment of death doesn't skip the screen */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Death", meta = (ClampMin = 0, Units = "s"))
	float PromptDelay = 1.5f;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Death", meta = (ClampMin = 0.1, Units = "s"))
	float FadeInTime = 1.2f;

private:

	UPROPERTY(Transient)
	TObjectPtr<UBorder> Tint;

	UPROPERTY(Transient)
	TObjectPtr<UTextBlock> Title;

	UPROPERTY(Transient)
	TObjectPtr<UTextBlock> Prompt;

	float Age = 0.0f;
	bool PromptShown = false;
	bool bRespawning = false;
	bool bArtTint = false;
};
