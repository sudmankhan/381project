#include "DevourBossWall.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/StaticMesh.h"
#include "UObject/ConstructorHelpers.h"

ADevourBossWall::ADevourBossWall()
{
	PrimaryActorTick.bCanEverTick = true;

	Slab = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("Slab"));
	SetRootComponent(Slab);
	Slab->SetCollisionProfileName(TEXT("BlockAll"));
	// a wall popping up must not carve the navmesh mid fight
	Slab->SetCanEverAffectNavigation(false);

	static ConstructorHelpers::FObjectFinder<UStaticMesh> CubeFinder(TEXT("/Engine/BasicShapes/Cube"));
	if (CubeFinder.Succeeded())
	{
		Slab->SetStaticMesh(CubeFinder.Object);
	}
}

void ADevourBossWall::Setup(float InLength, float InThickness, float InHeight, float InLifetime, float GroundZ)
{
	Height = InHeight;
	Lifetime = InLifetime;
	FloorZ = GroundZ;
	// the engine cube is 100 cm a side
	Slab->SetWorldScale3D(FVector(InLength / 100.0f, InThickness / 100.0f, InHeight / 100.0f));
	// starts buried, tick pulls it up
	SetActorLocation(FVector(GetActorLocation().X, GetActorLocation().Y, FloorZ - Height * 0.5f));
}

void ADevourBossWall::Tick(float DeltaSeconds)
{
	Super::Tick(DeltaSeconds);
	Age += DeltaSeconds;

	// 0 buried, 1 fully up
	float Up = 1.0f;
	if (Age < RiseTime)
	{
		Up = Age / RiseTime;
	}
	else if (Age > Lifetime - SinkTime)
	{
		Up = FMath::Clamp((Lifetime - Age) / SinkTime, 0.0f, 1.0f);
	}
	const float Z = FloorZ + Height * 0.5f - Height * (1.0f - Up);
	SetActorLocation(FVector(GetActorLocation().X, GetActorLocation().Y, Z));

	if (Age >= Lifetime)
	{
		Destroy();
	}
}
