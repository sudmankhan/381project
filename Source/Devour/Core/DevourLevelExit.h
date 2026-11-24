#pragma once
#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "DevourLevelExit.generated.h"

class ADevourCharacter;

/** Interaction marker placed at an existing door, preserving its meshes. */
UCLASS()
class ADevourLevelExit : public AActor
{
	GENERATED_BODY()
public:
	ADevourLevelExit();
	UPROPERTY(EditInstanceOnly, BlueprintReadOnly, Category = "Exit", meta = (ClampMin = "0"))
	int32 TargetLevelIndex = 1;
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Exit", meta = (ClampMin = "50", Units = "cm"))
	float InteractionRange = 300.0f;
	UPROPERTY(EditInstanceOnly, BlueprintReadOnly, Category = "Exit")
	bool bRequireWaveCompletion = true;
	UPROPERTY(EditInstanceOnly, Category = "Exit")
	TArray<TObjectPtr<AActor>> DoorParts;
	UFUNCTION(BlueprintPure, Category = "Exit")
	bool IsInRange(const ADevourCharacter* Player) const;
	UFUNCTION(BlueprintPure, Category = "Exit")
	bool CanInteract(const ADevourCharacter* Player) const;
	UFUNCTION(BlueprintPure, Category = "Exit")
	FText GetInteractionPrompt(const ADevourCharacter* Player) const;
	UFUNCTION(BlueprintCallable, Category = "Exit")
	bool TryInteract(ADevourCharacter* Player);
private:
	bool IsEncounterComplete() const;
	bool IsTargetValid() const;
	bool bTravelRequested = false;
};
