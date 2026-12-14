#include "DevourSkillPreview.h"
#include "DevourPreviewImage.h"
#include "DevourSkillInfo.h"
#include "DevourCharacter.h"
#include "Combat/DevourEnemy.h"
#include "Combat/DevourHealthComponent.h"
#include "Combat/DevourMeleeComponent.h"
#include "Components/PointLightComponent.h"
#include "Components/SceneCaptureComponent2D.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/Engine.h"
#include "Engine/GameInstance.h"
#include "Engine/StaticMesh.h"
#include "Engine/TextureRenderTarget2D.h"
#include "Engine/TextureCube.h"
#include "Engine/Texture2D.h"
#include "TextureResource.h"
#include "Engine/World.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "GameFramework/WorldSettings.h"
#include "Kismet/GameplayStatics.h"
#include "Materials/MaterialInstanceDynamic.h"

bool UDevourSkillPreview::Start(int32 Skill)
{
	Stop();
	if (Skill < 0 || Skill >= DevourSkills::Num) return false;
	Index = Skill;
	// A plain instance deliberately bypasses Devour's progression, audio and saved-game instance.
	Instance = NewObject<UGameInstance>(GEngine);
	Instance->InitializeStandalone();
	UWorld* World = Instance->GetWorld();
	if (!World) { Stop(); return false; }
	// The menu advances this world explicitly, including while gameplay is paused.
	// GamePreview keeps the packaged game engine from also ticking it as a second game session.
	GEngine->GetWorldContextFromWorldChecked(World).WorldType = EWorldType::GamePreview;
	World->WorldType = EWorldType::GamePreview;
	World->bAllowAudioPlayback = false;
	FURL URL;
	URL.AddOption(TEXT("game=/Script/Engine.GameModeBase"));
	World->SetGameMode(URL);
	World->InitializeActorsForPlay(URL);
	World->GetWorldSettings()->NotifyBeginPlay();
	World->GetWorldSettings()->bEnableWorldBoundsChecks = false;

	AActor* Stage = World->SpawnActor<AActor>();
	UStaticMeshComponent* Floor = NewObject<UStaticMeshComponent>(Stage);
	Stage->SetRootComponent(Floor);
	Floor->SetStaticMesh(LoadObject<UStaticMesh>(nullptr, TEXT("/Engine/BasicShapes/Cube.Cube")));
	Floor->SetWorldScale3D(FVector(35, 35, .1));
	Floor->SetWorldLocation(FVector(0, 0, -5));
	Floor->SetCollisionEnabled(ECollisionEnabled::QueryAndPhysics);
	Floor->SetCollisionResponseToAllChannels(ECR_Block);
	Floor->RegisterComponent();
	if (UMaterialInterface* Base = LoadObject<UMaterialInterface>(nullptr, TEXT("/Engine/BasicShapes/BasicShapeMaterial.BasicShapeMaterial")))
	{
		UMaterialInstanceDynamic* Mat = UMaterialInstanceDynamic::Create(Base, Stage);
		Mat->SetVectorParameterValue(TEXT("Color"), FLinearColor(.035f, .03f, .025f));
		Floor->SetMaterial(0, Mat);
	}
	const auto Light = [Stage](FVector Position, FLinearColor Color, float Intensity)
	{
		UPointLightComponent* L = NewObject<UPointLightComponent>(Stage);
		L->SetupAttachment(Stage->GetRootComponent());
		L->SetAbsolute(true, true, true);
		L->SetWorldLocation(Position);
		L->SetIntensityUnits(ELightUnits::Candelas);
		L->SetIntensity(Intensity);
		L->SetLightColor(Color);
		L->SetAttenuationRadius(2400);
		L->SetCastShadows(false);
		L->RegisterComponent();
	};
	Light(FVector(0, 200, 500), FLinearColor(1.f, .78f, .5f), 160);
	Light(FVector(600, -400, 350), FLinearColor(.4f, .55f, 1.f), 110);

	Capture = NewObject<USceneCaptureComponent2D>(Stage);
	Capture->SetupAttachment(Floor);
	Capture->SetAbsolute(true, true, true);
	Capture->RegisterComponent();
	Capture->bCaptureEveryFrame = false;
	Capture->bCaptureOnMovement = false;
	Capture->bAlwaysPersistRenderingState = true;
	Capture->ProjectionType = ECameraProjectionMode::Orthographic;
	Capture->OrthoWidth = 1250;
	Capture->CaptureSource = SCS_FinalColorLDR;
	Capture->ShowFlags.SetFog(false);
	Capture->ShowFlags.SetAtmosphere(false);
	Capture->ShowFlags.SetMotionBlur(false);
	Capture->ShowFlags.SetGrain(false);
	Capture->PostProcessSettings.bOverride_AutoExposureMethod = true;
	Capture->PostProcessSettings.AutoExposureMethod = AEM_Manual;
	Capture->PostProcessSettings.bOverride_AutoExposureApplyPhysicalCameraExposure = true;
	Capture->PostProcessSettings.AutoExposureApplyPhysicalCameraExposure = false;
	Capture->PostProcessSettings.bOverride_AutoExposureBias = true;
	Capture->PostProcessSettings.AutoExposureBias = .2f;
	Capture->PostProcessSettings.bOverride_FilmGrainIntensity = true;
	Capture->PostProcessSettings.FilmGrainIntensity = 0;
	Capture->PostProcessSettings.bOverride_DynamicGlobalIlluminationMethod = true;
	Capture->PostProcessSettings.DynamicGlobalIlluminationMethod = EDynamicGlobalIlluminationMethod::None;
	Capture->PostProcessSettings.bOverride_ReflectionMethod = true;
	Capture->PostProcessSettings.ReflectionMethod = EReflectionMethod::None;
	Capture->PostProcessSettings.AmbientCubemap = LoadObject<UTextureCube>(nullptr, TEXT("/Engine/MapTemplates/Sky/DaylightAmbientCubemap.DaylightAmbientCubemap"));
	Capture->PostProcessSettings.bOverride_AmbientCubemapIntensity = true;
	Capture->PostProcessSettings.AmbientCubemapIntensity = .65f;
	Target = NewObject<UTextureRenderTarget2D>(this);
	Target->RenderTargetFormat = RTF_RGBA8_SRGB;
	Target->InitAutoFormat(640, 360);
	Capture->TextureTarget = Target;
	const FVector Aim(240, 0, 60);
	const FVector Eye = Aim + FVector(-600, 1050, 800);
	Capture->SetWorldLocationAndRotation(Eye, (Aim - Eye).Rotation());
	ResetActors();
	Capture->CaptureScene();
	ReadPicture();
	return Player != nullptr;
}

void UDevourSkillPreview::ResetActors()
{
	UWorld* World = Instance ? Instance->GetWorld() : nullptr;
	if (!World) return;
	for (AActor* Actor : Actors) if (IsValid(Actor)) Actor->Destroy();
	Actors.Reset();
	Player = nullptr;
	UClass* Class = LoadClass<ADevourCharacter>(nullptr, TEXT("/Game/Devour/Blueprints/BP_DevourCharacter.BP_DevourCharacter_C"));
	if (!Class) return;
	FActorSpawnParameters Params;
	Params.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
	Player = World->SpawnActor<ADevourCharacter>(Class, FVector(0, 0, 96), FRotator::ZeroRotator, Params);
	if (!Player) return;
	Actors.Add(Player);
	Player->GetCharacterMovement()->bRunPhysicsWithNoController = true;
	Player->GetHealth()->SetInvulnerable(true);
	Player->GetForms()->SwitchCooldown = 0;
	Player->GetForms()->UnlockForm(DevourSkills::Form(Index));
	Player->GetForms()->SetForm(DevourSkills::Form(Index));
	Player->GetAberrations()->UnlockAberration(DevourSkills::Power(Index));
	Player->GetAberrations()->Equip(DevourSkills::Power(Index));
	const float DashDistance = FMath::Max(Player->GetAberrations()->Feast.DashDistance, 0.f);
	if (Index == 1)
	{
		// Frame both ends of the real configured dash, without tracking the character and hiding its travel.
		const FVector Aim(DashDistance * .5f + 60.f, 0, 60);
		const FVector Eye = Aim + FVector(-600, 1050, 800);
		Capture->OrthoWidth = FMath::Max(1250.f, DashDistance + 850.f);
		Capture->SetWorldLocationAndRotation(Eye, (Aim - Eye).Rotation());
	}
	// Three passive, durable targets make reach, dash and radial knockback visible.
	UClass* EnemyClass = LoadClass<ADevourEnemy>(nullptr, TEXT("/Game/Devour/Blueprints/Enemies/BP_Enemy_Executioner.BP_Enemy_Executioner_C"));
	if (!EnemyClass) EnemyClass = ADevourEnemy::StaticClass();
	for (int32 N = 0; N < 3; ++N)
	{
		const FVector Position = Index == 3 ? FVector(N == 0 ? -180 : 210, (N - 1) * 165, 96)
			: FVector(Index == 1 ? DashDistance + 130.f : 245.f, (N - 1) * 140, 96);
		const FTransform Transform(FRotator(0, 180, 0), Position);
		ADevourEnemy* Enemy = World->SpawnActorDeferred<ADevourEnemy>(EnemyClass, Transform, nullptr, nullptr, ESpawnActorCollisionHandlingMethod::AlwaysSpawn);
		if (!Enemy) continue;
		Enemy->SetActorTickEnabled(false);
		Enemy->AutoPossessAI = EAutoPossessAI::Disabled;
		Enemy->GetHealth()->MaxHealth = 10000;
		UGameplayStatics::FinishSpawningActor(Enemy, Transform);
		Enemy->GetCharacterMovement()->bRunPhysicsWithNoController = true;
		Actors.Add(Enemy);
	}
	Age = 0;
	NextAttack = 1.05f;
	bActivated = false;
}

void UDevourSkillPreview::Advance(float DeltaSeconds)
{
	UWorld* World = Instance ? Instance->GetWorld() : nullptr;
	if (!World || !Player) return;
	Accumulator += FMath::Clamp(DeltaSeconds, 0.0f, .1f);
	if (Accumulator < 1.0f / 30.0f) return;
	const float Step = FMath::Min(Accumulator, .0667f);
	Accumulator = 0;
	Age += Step;
	// quake loops long enough to show the whole cast and the swings after it
	const float QuakeCast = Player->GetAberrations()->Quake.ChannelTime;
	if (Age > (Index == 2 ? FMath::Max(4.5f, QuakeCast + 3.0f) : 4.5f)) ResetActors();
	if (!bActivated && Age >= .65f)
	{
		if (Index == 1)
		{
			// Feast uses the last steering input, and otherwise dashes backward out of shot.
			// Consume one forward input before activation so the real dash approaches the targets.
			Player->AddMovementInput(Player->GetActorForwardVector(), 1.f, true);
			Player->ConsumeMovementInputVector();
		}
		bActivated = Player->GetAberrations()->TryActivate();
		if (bActivated && Index == 1) NextAttack = Age + FMath::Max(Player->GetAberrations()->Feast.DashDuration, .05f) + .15f;
		// let the slam land and read before swinging again
		if (bActivated && Index == 2) NextAttack = Age + QuakeCast + .35f;
	}
	if (Age >= NextAttack)
	{
		Player->GetMelee()->TryAttack();
		NextAttack = Age + .22f;
	}
	World->Tick(LEVELTICK_All, Step);
	Capture->CaptureScene();
	ReadPicture();
}

void UDevourSkillPreview::ReadPicture()
{
	if (!Target) return;
	TArray<FColor> Pixels;
	FTextureRenderTargetResource* Resource = Target->GameThread_GetRenderTargetResource();
	if (!Resource || !Resource->ReadPixels(Pixels) || Pixels.Num() != Target->SizeX * Target->SizeY) return;
	for (FColor& Pixel : Pixels) Pixel.A = 255;
	DevourPreviewImage::Update(Picture, Pixels, Target->SizeX, Target->SizeY);
}

void UDevourSkillPreview::Stop()
{
	Player = nullptr;
	Actors.Reset();
	Capture = nullptr;
	Target = nullptr;
	Picture = nullptr;
	Accumulator = 0;
	if (Instance)
	{
		UWorld* World = Instance->GetWorld();
		if (World) World->EndPlay(EEndPlayReason::Quit);
		Instance->Shutdown();
		if (World)
		{
			World->DestroyWorld(false);
			GEngine->DestroyWorldContext(World);
		}
		Instance = nullptr;
	}
}
