#include "DevourGroundMarker.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/StaticMesh.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "UObject/ConstructorHelpers.h"

ADevourGroundMarker::ADevourGroundMarker()
{
	PrimaryActorTick.bCanEverTick = true;

	Mesh = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("Mesh"));
	SetRootComponent(Mesh);
	Mesh->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	Mesh->SetGenerateOverlapEvents(false);
	Mesh->SetCastShadow(false);

	// engine shapes, 100cm across. missing just means an invisible marker
	static ConstructorHelpers::FObjectFinder<UStaticMesh> DiscFinder(TEXT("/Engine/BasicShapes/Cylinder"));
	static ConstructorHelpers::FObjectFinder<UStaticMesh> BoxFinder(TEXT("/Engine/BasicShapes/Cube"));
	static ConstructorHelpers::FObjectFinder<UMaterialInterface> MaterialFinder(TEXT("/Engine/EngineDebugMaterials/M_SimpleUnlitTranslucent"));
	DiscMesh = DiscFinder.Succeeded() ? DiscFinder.Object : nullptr;
	BoxMesh = BoxFinder.Succeeded() ? BoxFinder.Object : nullptr;
	BaseMaterial = MaterialFinder.Succeeded() ? MaterialFinder.Object : nullptr;
}

void ADevourGroundMarker::Setup(EDevourMarkerShape Shape, const FVector2D& Size, const FLinearColor& From, const FLinearColor& To, float Lifetime)
{
	ColorFrom = From;
	ColorTo = To;
	Duration = FMath::Max(Lifetime, 0.05f);
	Age = 0.0f;

	// thin slab so it reads as a floor decal
	if (Shape == EDevourMarkerShape::Disc)
	{
		Mesh->SetStaticMesh(DiscMesh);
		Mesh->SetRelativeScale3D(FVector(Size.X / 100.0f, Size.X / 100.0f, 0.01f));
	}
	else
	{
		Mesh->SetStaticMesh(BoxMesh);
		Mesh->SetRelativeScale3D(FVector(Size.X / 100.0f, Size.Y / 100.0f, 0.01f));
	}

	if (BaseMaterial)
	{
		Material = Mesh->CreateDynamicMaterialInstance(0, BaseMaterial);
		if (Material)
		{
			Material->SetVectorParameterValue(TEXT("Color"), ColorFrom);
		}
	}
}

void ADevourGroundMarker::SetPlacement(const FVector& Location, float Yaw)
{
	SetActorLocationAndRotation(Location, FRotator(0.0f, Yaw, 0.0f));
}

void ADevourGroundMarker::Tick(float DeltaSeconds)
{
	Super::Tick(DeltaSeconds);

	Age += DeltaSeconds;
	if (Age >= Duration)
	{
		Destroy();
		return;
	}
	if (Material)
	{
		Material->SetVectorParameterValue(TEXT("Color"), FMath::Lerp(ColorFrom, ColorTo, Age / Duration));
	}
}
