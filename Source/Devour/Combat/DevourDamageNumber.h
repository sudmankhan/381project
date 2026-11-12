#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "DevourDamageNumber.generated.h"

class UTextRenderComponent;

// floating number that drifts up and faces the camera. spawned by the hit feedback comp
UCLASS()
class ADevourDamageNumber : public AActor
{
	GENERATED_BODY()

public:

	ADevourDamageNumber();

	void Init(float Amount, const FColor& Color);

	virtual void Tick(float DeltaSeconds) override;

protected:

	UPROPERTY(EditAnywhere, Category = "Damage Number", meta = (Units = "s"))
	float Lifetime = 0.8f;

	UPROPERTY(EditAnywhere, Category = "Damage Number", meta = (Units = "cm/s"))
	float RiseSpeed = 120.0f;

private:

	UPROPERTY(VisibleAnywhere)
	TObjectPtr<UTextRenderComponent> Text;

	float Age = 0.0f;
};
