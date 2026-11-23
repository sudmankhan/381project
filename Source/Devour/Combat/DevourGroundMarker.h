#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "DevourGroundMarker.generated.h"

class UStaticMeshComponent;
class UMaterialInstanceDynamic;

UENUM()
enum class EDevourMarkerShape : uint8
{
	Disc,
	Box
};

// flat colored shape on the floor for telegraphs. fades from one color to another over its lifetime, then removes itself
UCLASS(NotBlueprintable)
class ADevourGroundMarker : public AActor
{
	GENERATED_BODY()

public:

	ADevourGroundMarker();

	/** size.x is the diameter for a disc, length for a box. size.y is the box width */
	void Setup(EDevourMarkerShape Shape, const FVector2D& Size, const FLinearColor& From, const FLinearColor& To, float Lifetime);

	/** location is the shape's center on the ground, yaw only matters for boxes */
	void SetPlacement(const FVector& Location, float Yaw);

	virtual void Tick(float DeltaSeconds) override;

private:

	UPROPERTY(VisibleAnywhere)
	TObjectPtr<UStaticMeshComponent> Mesh;

	UPROPERTY(Transient)
	TObjectPtr<UStaticMesh> DiscMesh;

	UPROPERTY(Transient)
	TObjectPtr<UStaticMesh> BoxMesh;

	UPROPERTY(Transient)
	TObjectPtr<UMaterialInterface> BaseMaterial;

	UPROPERTY(Transient)
	TObjectPtr<UMaterialInstanceDynamic> Material;

	FLinearColor ColorFrom = FLinearColor::White;
	FLinearColor ColorTo = FLinearColor::White;
	float Duration = 1.0f;
	float Age = 0.0f;
};
