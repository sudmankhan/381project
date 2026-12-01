#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "DevourBossWall.generated.h"

class UStaticMeshComponent;

// a slab the boss raises to cut up the arena. blocks pawns while it stands, the boss itself is told to ignore it.
// it also blocks the laser, so it doubles as cover
UCLASS()
class ADevourBossWall : public AActor
{
	GENERATED_BODY()

public:

	ADevourBossWall();

	/** size in cm, how long it stays up and the floor height it rises from. call right after spawning */
	void Setup(float InLength, float InThickness, float InHeight, float InLifetime, float GroundZ);

	virtual void Tick(float DeltaSeconds) override;

protected:

	UPROPERTY(VisibleAnywhere, Category = "Wall")
	TObjectPtr<UStaticMeshComponent> Slab;

	UPROPERTY(EditAnywhere, Category = "Wall", meta = (ClampMin = 0.05, Units = "s"))
	float RiseTime = 0.35f;

	UPROPERTY(EditAnywhere, Category = "Wall", meta = (ClampMin = 0.05, Units = "s"))
	float SinkTime = 0.6f;

private:

	float Height = 260.0f;
	float Lifetime = 12.0f;
	float Age = 0.0f;
	float FloorZ = 0.0f;
};
