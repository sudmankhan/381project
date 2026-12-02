#pragma once

#include "CoreMinimal.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "DevourCharacterMovement.generated.h"

// scales the final speed instead of rewriting MaxWalkSpeed, which quake and the debug toggle save and restore
UCLASS()
class UDevourCharacterMovement : public UCharacterMovementComponent
{
	GENERATED_BODY()

public:

	/** set by the current form's passive */
	float FormSpeedMultiplier = 1.0f;

	virtual float GetMaxSpeed() const override { return Super::GetMaxSpeed() * FormSpeedMultiplier; }
};
