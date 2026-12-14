#include "DevourLevelExit.h"
#include "DevourCharacter.h"
#include "DevourGameInstance.h"
#include "Combat/DevourHealthComponent.h"
#include "Combat/DevourMeleeComponent.h"
#include "Combat/DevourWaveComponent.h"
#include "Audio/DevourAudio.h"
#include "Bot/DevourBotSubsystem.h"
#include "UI/DevourExitMarker.h"
#include "Camera/CameraActor.h"
#include "Camera/CameraComponent.h"
#include "UObject/ConstructorHelpers.h"
#include "Engine/StaticMesh.h"
#include "Materials/MaterialInterface.h"
#include "Components/BoxComponent.h"
#include "Components/PointLightComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/World.h"
#include "GameFramework/GameModeBase.h"
#include "GameFramework/PlayerController.h"
#include "Kismet/GameplayStatics.h"
#include "Misc/PackageName.h"

namespace
{
	// a beat after the last kill, then in, hold, out
	constexpr float RevealDelay = 1.0f;
	constexpr float RevealBlendIn = 0.8f;
	constexpr float RevealHold = 1.5f;
	constexpr float RevealBlendOut = 0.6f;
	constexpr float RevealSwingTime = 1.3f;
	constexpr float RevealSwingAngle = 75.0f;
	constexpr float RevealCameraBack = 700.0f;
	constexpr float RevealGlideTime = 1.8f;
	// where the glide ends, and where it starts from relative to that
	constexpr float RevealGlideEndBack = 550.0f;
	constexpr float RevealGlideEndHeight = 300.0f;
	constexpr float RevealGlideLength = 700.0f;
	constexpr float RevealGlideRise = 550.0f;
}

ADevourLevelExit::ADevourLevelExit()
{
	// only ticks while the reveal plays
	PrimaryActorTick.bCanEverTick = true;
	PrimaryActorTick.bStartWithTickEnabled = false;
	UBoxComponent* Box = CreateDefaultSubobject<UBoxComponent>(TEXT("ExitInteraction"));
	SetRootComponent(Box);
	Box->SetBoxExtent(FVector(180, 180, 140));
	Box->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	Box->SetGenerateOverlapEvents(false);
	// held here so the cooker packs them
	static ConstructorHelpers::FObjectFinder<UStaticMesh> Cube(TEXT("/Engine/BasicShapes/Cube.Cube"));
	static ConstructorHelpers::FObjectFinder<UMaterialInterface> Black(TEXT("/Engine/EngineDebugMaterials/BlackUnlitMaterial.BlackUnlitMaterial"));
	BackdropMesh = Cube.Object;
	BackdropMaterial = Black.Object;
}

bool ADevourLevelExit::IsInRange(const ADevourCharacter* Player) const
{
	if (!IsValid(Player) || Player->GetWorld() != GetWorld() ||
		FVector::DistSquared(Player->GetActorLocation(), GetActorLocation()) > FMath::Square(InteractionRange)) return false;
	FCollisionQueryParams Params(SCENE_QUERY_STAT(DevourExitVisibility), true, Player);
	Params.AddIgnoredActor(this);
	for (const AActor* Part : DoorParts) if (Part) Params.AddIgnoredActor(Part);
	FHitResult Hit;
	return !GetWorld()->LineTraceSingleByChannel(Hit, Player->GetActorLocation(), GetActorLocation(), ECC_Visibility, Params);
}

bool ADevourLevelExit::IsEncounterComplete() const
{
	if (!bRequireWaveCompletion) return true;
	const AGameModeBase* Mode = GetWorld()->GetAuthGameMode();
	const UDevourWaveComponent* Waves = Mode ? Mode->FindComponentByClass<UDevourWaveComponent>() : nullptr;
	return Waves && Waves->GetWaveState() == EDevourWaveState::Completed;
}

bool ADevourLevelExit::IsTargetValid() const
{
	const UDevourGameInstance* GI = Cast<UDevourGameInstance>(GetGameInstance());
	return GI && GI->Levels.IsValidIndex(TargetLevelIndex) && !GI->Levels[TargetLevelIndex].Level.IsNull() &&
		FPackageName::DoesPackageExist(GI->Levels[TargetLevelIndex].Level.GetLongPackageName());
}

bool ADevourLevelExit::CanInteract(const ADevourCharacter* Player) const
{
	return HasAuthority() && !bTravelRequested && IsTargetValid() && IsInRange(Player) && IsEncounterComplete() &&
		!Player->GetHealth()->IsDead() && !Player->IsDevouring() &&
		!Player->GetMelee()->IsAttacking() && !Player->GetAberrations()->IsChanneling();
}

FText ADevourLevelExit::GetInteractionPrompt(const ADevourCharacter* Player) const
{
	if (!IsTargetValid()) return NSLOCTEXT("DevourHUD", "ExitUnavailable", "Exit unavailable");
	if (!IsEncounterComplete())
	{
		// only the first level is a tutorial
		return UGameplayStatics::GetCurrentLevelName(this) == TEXT("Lvl_Level2")
			? NSLOCTEXT("DevourHUD", "ExitLockedLater", "Clear the waves and devour elites to unlock this door")
			: NSLOCTEXT("DevourHUD", "ExitLocked", "Clear tutorial waves and devour elites to unlock this door");
	}
	const UDevourGameInstance* GI = CastChecked<UDevourGameInstance>(GetGameInstance());
	return FText::Format(NSLOCTEXT("DevourHUD", "EnterNextLevel", "[F] Enter {0}"), GI->Levels[TargetLevelIndex].DisplayName);
}

bool ADevourLevelExit::TryInteract(ADevourCharacter* Player)
{
	if (!CanInteract(Player)) return false;
	UDevourGameInstance* GI = CastChecked<UDevourGameInstance>(GetGameInstance());
	GI->UnlockLevel(TargetLevelIndex);
	bTravelRequested = GI->OpenLevelByIndex(TargetLevelIndex);
	return bTravelRequested;
}

void ADevourLevelExit::BeginPlay()
{
	Super::BeginPlay();
	if (!bRequireWaveCompletion) return;
	const AGameModeBase* Mode = GetWorld()->GetAuthGameMode();
	if (UDevourWaveComponent* Waves = Mode ? Mode->FindComponentByClass<UDevourWaveComponent>() : nullptr)
	{
		Waves->OnEncounterCompleted.AddUObject(this, &ADevourLevelExit::HandleEncounterCompleted);
	}
}

void ADevourLevelExit::HandleEncounterCompleted()
{
	if (Reveal != EReveal::Idle) return;
	// this can fire halfway through a devour, so only arm here and let tick pick the moment
	Reveal = EReveal::Waiting;
	RevealClock = 0.0f;
	SetActorTickEnabled(true);
}

void ADevourLevelExit::Tick(float DeltaSeconds)
{
	Super::Tick(DeltaSeconds);
	ADevourCharacter* Player = Cast<ADevourCharacter>(UGameplayStatics::GetPlayerCharacter(this, 0));
	APlayerController* PC = Player ? Cast<APlayerController>(Player->GetController()) : nullptr;
	// a hitch shouldn't eat the whole camera move
	const float Step = FMath::Min(DeltaSeconds, 0.1f);

	if (Reveal == EReveal::Waiting)
	{
		// ticking stops while a card has the game paused, so this only counts time the player can see
		const UDevourGameInstance* GI = Cast<UDevourGameInstance>(GetGameInstance());
		if (!Player || Player->GetHealth()->IsDead() || Player->IsDevouring() || (GI && GI->IsPauseHeld()))
		{
			RevealClock = 0.0f;
			return;
		}
		RevealClock += Step;
		if (RevealClock >= RevealDelay) StartReveal(Player);
		return;
	}
	if (Reveal != EReveal::Playing) return;

	RevealClock += Step;
	if (bCameraCut && Camera)
	{
		const float Glide = FMath::Clamp(RevealClock / RevealGlideTime, 0.0f, 1.0f);
		const FVector At = FMath::Lerp(GlideFrom, GlideTo, FMath::InterpEaseInOut(0.0f, 1.0f, Glide, 2.0f));
		Camera->SetActorLocationAndRotation(At, (GlideLook - At).Rotation());
	}
	if (bCameraHeld)
	{
		const bool bSkipped = PC && RevealClock > 0.4f && PC->WasInputKeyJustPressed(EKeys::AnyKey);
		if (bSkipped || RevealClock >= RevealBlendIn + RevealHold) ReleaseCamera(RevealBlendOut);
	}

	// starts just before the camera arrives so it's already moving when you look
	const float Open = FMath::Clamp((RevealClock - RevealBlendIn + 0.1f) / RevealSwingTime, 0.0f, 1.0f);
	const float Eased = FMath::InterpEaseInOut(0.0f, 1.0f, Open, 2.0f);
	for (int32 Index = 0; Index < Leaves.Num(); ++Index)
	{
		if (!Leaves[Index]) continue;
		FRotator Rotation = ClosedRotations[Index];
		Rotation.Yaw += SwingYaws[Index] * Eased;
		Leaves[Index]->SetWorldRotation(Rotation);
	}
	for (int32 Index = 0; Index < Lights.Num(); ++Index)
	{
		if (Lights[Index]) Lights[Index]->SetIntensity(LightLevels[Index] * Eased);
	}
	if (Open >= 1.0f && !bCameraHeld) SetActorTickEnabled(false);
}

void ADevourLevelExit::StartReveal(ADevourCharacter* Player)
{
	Reveal = EReveal::Playing;
	RevealClock = 0.0f;

	// the leaves are whatever door meshes the parts carry. the frames are left alone
	FBox Doorway(ForceInit);
	for (const AActor* Part : DoorParts)
	{
		if (!Part) continue;
		TInlineComponentArray<UStaticMeshComponent*> Meshes(Part);
		for (UStaticMeshComponent* Mesh : Meshes)
		{
			const FString Name = GetNameSafe(Mesh->GetStaticMesh());
			if (!Name.Contains(TEXT("Door_Left")) && !Name.Contains(TEXT("Door_Right"))) continue;
			Leaves.Add(Mesh);
			Doorway += Mesh->Bounds.GetBox();
		}
	}

	const FVector Center = Doorway.IsValid ? Doorway.GetCenter() : GetActorLocation();
	const FVector Extent = Doorway.IsValid ? Doorway.GetExtent() : FVector(100.0f, 20.0f, 140.0f);
	// out of the door on the side the player is on
	FVector Front = Extent.X < Extent.Y ? FVector::ForwardVector : FVector::RightVector;
	if (FVector::DotProduct(Player->GetActorLocation() - Center, Front) < 0.0f) Front = -Front;
	const float Floor = Center.Z - Extent.Z;

	for (UStaticMeshComponent* Leaf : Leaves)
	{
		// hinges are the mesh origins. swing the free edge away from the player
		const FVector Along = Leaf->Bounds.Origin - Leaf->GetComponentLocation();
		const float Side = Along.X * -Front.Y - Along.Y * -Front.X;
		ClosedRotations.Add(Leaf->GetComponentRotation());
		SwingYaws.Add(Side >= 0.0f ? RevealSwingAngle : -RevealSwingAngle);
		Leaf->SetMobility(EComponentMobility::Movable);
		// a swinging leaf must not shove anyone, the blocker below takes over
		Leaf->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	}
	if (Leaves.Num() > 0)
	{
		// there's nothing behind these doors, so keep the player out of the doorway
		UBoxComponent* Blocker = NewObject<UBoxComponent>(this);
		Blocker->SetupAttachment(GetRootComponent());
		Blocker->SetBoxExtent(Extent.ComponentMax(FVector(20.0f)));
		Blocker->SetCollisionEnabled(ECollisionEnabled::QueryAndPhysics);
		Blocker->SetCollisionResponseToAllChannels(ECR_Ignore);
		Blocker->SetCollisionResponseToChannel(ECC_Pawn, ECR_Block);
		Blocker->SetCanEverAffectNavigation(false);
		Blocker->RegisterComponent();
		Blocker->SetWorldLocationAndRotation(Center, FRotator::ZeroRotator);
	}

	if (Leaves.Num() > 0 && BackdropMesh && BackdropMaterial)
	{
		// the maps have nothing past these doors, so hang black behind them. far enough back that the leaves miss it
		const bool bAlongX = Front.X == 0.0f;
		const float HalfWidth = bAlongX ? Extent.X : Extent.Y;
		UStaticMeshComponent* Backdrop = NewObject<UStaticMeshComponent>(this);
		Backdrop->SetupAttachment(GetRootComponent());
		Backdrop->SetMobility(EComponentMobility::Movable);
		Backdrop->SetStaticMesh(BackdropMesh);
		Backdrop->SetMaterial(0, BackdropMaterial);
		Backdrop->SetCollisionEnabled(ECollisionEnabled::NoCollision);
		Backdrop->SetCastShadow(false);
		Backdrop->RegisterComponent();
		Backdrop->SetWorldLocationAndRotation(Center - Front * (HalfWidth + 30.0f), FRotator(0.0f, bAlongX ? 0.0f : 90.0f, 0.0f));
		// the basic cube is 100 units a side
		Backdrop->SetWorldScale3D(FVector(HalfWidth * 2.0f + 100.0f, 2.0f, Extent.Z * 2.0f + 240.0f) / 100.0f);
	}

	// one warm light on the room side, a stronger one behind to spill through the gap
	auto AddLight = [this](const FVector& At, float Candelas)
	{
		UPointLightComponent* Light = NewObject<UPointLightComponent>(this);
		Light->SetupAttachment(GetRootComponent());
		Light->SetMobility(EComponentMobility::Movable);
		Light->SetIntensityUnits(ELightUnits::Candelas);
		Light->SetIntensity(0.0f);
		Light->SetAttenuationRadius(1100.0f);
		Light->SetLightColor(FLinearColor(1.0f, 0.68f, 0.36f));
		Light->SetCastShadows(false);
		Light->RegisterComponent();
		Light->SetWorldLocation(At);
		Lights.Add(Light);
		LightLevels.Add(Candelas);
	};
	AddLight(FVector(Center.X, Center.Y, Floor + 300.0f) + Front * 140.0f, 8.0f);
	AddLight(Center - Front * 120.0f, 14.0f);

	DevourAudio::Play2D(this, DevourAudio::ESound::ExitOpen);

	APlayerController* PC = Cast<APlayerController>(Player->GetController());
	if (!PC || !PC->IsLocalController()) return;

	Marker = CreateWidget<UDevourExitMarker>(PC, UDevourExitMarker::StaticClass());
	Marker->SetTarget(Center);
	Marker->AddToViewport(40);
	DevourAudio::Play2D(this, DevourAudio::ESound::UiBanner);

	// the bot steers from its own view, don't pull the camera out from under it
	const UDevourBotSubsystem* Bot = GetGameInstance() ? GetGameInstance()->GetSubsystem<UDevourBotSubsystem>() : nullptr;
	if (Bot && Bot->IsRunning()) return;

	const FVector Look(Center.X, Center.Y, Floor + 180.0f);
	const FVector From = FVector(Center.X, Center.Y, Floor + 250.0f) + Front * 60.0f;
	FVector Spot = From + Front * RevealCameraBack;
	// pull in if a wall or pillar is in the way
	FCollisionQueryParams Params(SCENE_QUERY_STAT(DevourExitCamera), false, this);
	Params.AddIgnoredActor(Player);
	for (const AActor* Part : DoorParts) if (Part) Params.AddIgnoredActor(Part);
	FHitResult Hit;
	if (GetWorld()->LineTraceSingleByChannel(Hit, From, Spot, ECC_Camera, Params)) Spot = Hit.Location - Front * 30.0f;

	// a blend moves in a straight line, so with a floor or wall between it flies through the map
	const FVector Eye = PC->PlayerCameraManager->GetCameraLocation();
	const FCollisionShape Lens = FCollisionShape::MakeSphere(15.0f);
	bCameraCut = GetWorld()->SweepSingleByChannel(Hit, Eye, Spot, FQuat::Identity, ECC_Camera, Lens, Params);
	if (bCameraCut)
	{
		// cut to up and back from the door and glide straight in
		GlideLook = Look;
		GlideTo = FVector(Center.X, Center.Y, Floor + RevealGlideEndHeight) + Front * RevealGlideEndBack;
		GlideFrom = GlideTo + Front * RevealGlideLength + FVector::UpVector * RevealGlideRise;
		if (GetWorld()->SweepSingleByChannel(Hit, GlideTo, GlideFrom, FQuat::Identity, ECC_Camera, Lens, Params)) GlideFrom = Hit.Location;
		Spot = GlideFrom;
	}

	Camera = GetWorld()->SpawnActor<ACameraActor>(Spot, (Look - Spot).Rotation());
	if (!Camera) return;
	Camera->GetCameraComponent()->bConstrainAspectRatio = false;
	Camera->GetCameraComponent()->SetFieldOfView(80.0f);
	PC->SetViewTargetWithBlend(Camera, bCameraCut ? 0.0f : RevealBlendIn, VTBlend_Cubic);
	PC->SetIgnoreMoveInput(true);
	PC->SetIgnoreLookInput(true);
	bCameraHeld = true;
}

void ADevourLevelExit::ReleaseCamera(float BlendTime)
{
	if (!bCameraHeld) return;
	bCameraHeld = false;
	// the way back is just as blocked
	if (bCameraCut) BlendTime = 0.0f;
	if (APlayerController* PC = UGameplayStatics::GetPlayerController(this, 0))
	{
		if (PC->GetPawn()) PC->SetViewTargetWithBlend(PC->GetPawn(), BlendTime, VTBlend_Cubic);
		PC->SetIgnoreMoveInput(false);
		PC->SetIgnoreLookInput(false);
	}
	if (Camera) Camera->SetLifeSpan(BlendTime + 0.5f);
}

void ADevourLevelExit::EndPlay(const EEndPlayReason::Type Reason)
{
	ReleaseCamera(0.0f);
	if (Marker) Marker->RemoveFromParent();
	Super::EndPlay(Reason);
}
