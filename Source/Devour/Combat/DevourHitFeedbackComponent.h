#pragma once

#include "CoreMinimal.h"
#include "Components/ActorComponent.h"
#include "TimerManager.h"
#include "DevourHitFeedbackComponent.generated.h"

class UDevourHealthComponent;
class UMaterialInterface;

// red flash and a damage number whenever the owner loses health. needs a health comp on the same actor
UCLASS(ClassGroup = (Devour), meta = (BlueprintSpawnableComponent))
class UDevourHitFeedbackComponent : public UActorComponent
{
	GENERATED_BODY()

public:

	UDevourHitFeedbackComponent();

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Hit Feedback", meta = (ClampMin = 0, Units = "s"))
	float FlashTime = 0.12f;

	/** overlay on the body, no-op if empty */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Hit Feedback")
	TObjectPtr<UMaterialInterface> FlashMaterial;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Hit Feedback")
	bool bShowNumbers = true;

	/** what the body shows between flashes, so a hit flash doesn't strip a permanent overlay like the elite glow. null = nothing */
	void SetRestingOverlay(UMaterialInterface* Overlay);

protected:

	virtual void BeginPlay() override;
	virtual void EndPlay(const EEndPlayReason::Type EndPlayReason) override;

private:

	UFUNCTION()
	void HandleHealthChanged(UDevourHealthComponent* HealthComp, float NewHealth, float Delta);

	void ClearFlash();

	FTimerHandle FlashTimer;

	// boss only, counts down to its next grunt
	int32 HitsUntilGrunt = 1;

	UPROPERTY(Transient)
	TObjectPtr<UMaterialInterface> RestingOverlay;
};
