#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "Components/StaticMeshComponent.h"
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

	/** for a shape that is the attack itself, the range settings can't hide it */
	void SetAlwaysVisible();

	// what the floor is showing, the bot reads these like a player would
	/** false for flashes that fade out after a hit */
	bool IsWarning() const { return ColorTo.A > 0.01f; }
	bool IsDisc() const { return Mesh->GetStaticMesh() == DiscMesh; }
	FVector2D GetSize() const { const FVector Scale = Mesh->GetRelativeScale3D(); return FVector2D(Scale.X, Scale.Y) * 100.0; }
	float GetTimeLeft() const { return FMath::Max(0.0f, Duration - Age); }

private:

	// follows the self and enemy range settings, hiding is visual only
	void ApplyVisibility();

	bool bAlwaysVisible = false;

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
