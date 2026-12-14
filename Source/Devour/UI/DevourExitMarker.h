#pragma once

#include "CoreMinimal.h"
#include "Blueprint/UserWidget.h"
#include "DevourExitMarker.generated.h"

class UBorder;
class UTextBlock;

// the "way is open" banner, then a small marker that keeps pointing at the door until the level ends
UCLASS()
class UDevourExitMarker : public UUserWidget
{
	GENERATED_BODY()

public:

	void SetTarget(const FVector& InTarget) { Target = InTarget; }

protected:

	virtual TSharedRef<SWidget> RebuildWidget() override;
	virtual void NativeTick(const FGeometry& MyGeometry, float InDeltaTime) override;

private:

	UPROPERTY(Transient)
	TObjectPtr<UBorder> Banner;

	UPROPERTY(Transient)
	TObjectPtr<UTextBlock> Marker;

	FVector Target = FVector::ZeroVector;
	float Age = 0.0f;
};
