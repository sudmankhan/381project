// Copyright Epic Games, Inc. All Rights Reserved.

#include "DevourCharacter.h"
#include "Combat/DevourVFXComponent.h"
#include "UI/DevourSoundBoard.h"
#include "Core/DevourLore.h"
#include "Audio/DevourAudio.h"
#include "UI/DevourLoreCard.h"
#include "UI/DevourTutorialCard.h"
#include "UI/DevourFormMenu.h"
#include "UI/DevourPauseMenu.h"
#include "Engine/LocalPlayer.h"
#include "Camera/CameraComponent.h"
#include "Camera/PlayerCameraManager.h"
#include "Components/CapsuleComponent.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "GameFramework/SpringArmComponent.h"
#include "GameFramework/Controller.h"
#include "GameFramework/RootMotionSource.h"
#include "Animation/AnimMontage.h"
#include "Animation/AnimSequence.h"
#include "Animation/AnimInstance.h"
#include "Animation/DevourKnightAnimInstance.h"
#include "EnhancedInputComponent.h"
#include "EnhancedInputSubsystems.h"
#include "InputActionValue.h"
#include "InputAction.h"
#include "InputMappingContext.h"
#include "Combat/DevourHealthComponent.h"
#include "Combat/DevourCharacterMovement.h"
#include "Combat/DevourMeleeComponent.h"
#include "Combat/DevourAberrationComponent.h"
#include "Combat/DevourHitFeedbackComponent.h"
#include "Combat/DevourEnemy.h"
#include "Combat/DevourProgressionComponent.h"
#include "EngineUtils.h"
#include "TimerManager.h"
#include "UI/DevourFormHUD.h"
#include "Core/DevourGameInstance.h"
#include "UI/DevourDeathScreen.h"
#include "Core/DevourLevelExit.h"
#include "Blueprint/UserWidget.h"
#include "DrawDebugHelpers.h"
#include "Engine/Engine.h"
#include "Kismet/GameplayStatics.h"
#include "Devour.h"
#include "Components/SkeletalMeshComponent.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "Engine/SkeletalMesh.h"
#include "RetargetComponent.h"
#include "Retargeter/IKRetargeter.h"
#include "UObject/ConstructorHelpers.h"

namespace
{
	// fixed key so the stats message updates in place instead of stacking
	constexpr uint64 DebugStatsMessageKey = 0xDE70C001;
}

ADevourCharacter::ADevourCharacter(const FObjectInitializer& ObjectInitializer)
	: Super(ObjectInitializer.SetDefaultSubobjectClass<UDevourCharacterMovement>(ACharacter::CharacterMovementComponentName))
{
	// Set size for collision capsule
	GetCapsuleComponent()->InitCapsuleSize(42.f, 96.0f);
		
	// Don't rotate when the controller rotates. Let that just affect the camera.
	bUseControllerRotationPitch = false;
	bUseControllerRotationYaw = false;
	bUseControllerRotationRoll = false;

	// Configure character movement
	GetCharacterMovement()->bOrientRotationToMovement = true;
	GetCharacterMovement()->RotationRate = FRotator(0.0f, 500.0f, 0.0f);

	// Note: For faster iteration times these variables, and many more, can be tweaked in the Character Blueprint
	// instead of recompiling to adjust them
	GetCharacterMovement()->JumpZVelocity = 0.f; // no jump in this game
	GetCharacterMovement()->AirControl = 0.35f;
	GetCharacterMovement()->MaxWalkSpeed = 450.f;
	GetCharacterMovement()->MinAnalogWalkSpeed = 20.f;
	GetCharacterMovement()->BrakingDecelerationWalking = 2000.f;
	GetCharacterMovement()->BrakingDecelerationFalling = 1500.0f;

	// Create a camera boom (pulls in towards the player if there is a collision)
	CameraBoom = CreateDefaultSubobject<USpringArmComponent>(TEXT("CameraBoom"));
	CameraBoom->SetupAttachment(RootComponent);
	// long arm so the player reads small. the fov slider overrides it, see ApplyCameraSettings
	CameraBoom->TargetArmLength = 600.0f;
	CameraBoom->bUsePawnControlRotation = true;

	// Create a follow camera
	FollowCamera = CreateDefaultSubobject<UCameraComponent>(TEXT("FollowCamera"));
	FollowCamera->SetupAttachment(CameraBoom, USpringArmComponent::SocketName);
	FollowCamera->bUsePawnControlRotation = false;

	Health = CreateDefaultSubobject<UDevourHealthComponent>(TEXT("Health"));
	Melee = CreateDefaultSubobject<UDevourMeleeComponent>(TEXT("Melee"));
	Forms = CreateDefaultSubobject<UDevourFormComponent>(TEXT("Forms"));
	Aberrations = CreateDefaultSubobject<UDevourAberrationComponent>(TEXT("Aberrations"));
	HitFeedback = CreateDefaultSubobject<UDevourHitFeedbackComponent>(TEXT("HitFeedback"));
	Progression = CreateDefaultSubobject<UDevourProgressionComponent>(TEXT("Progression"));
	VisualEffects = CreateDefaultSubobject<UDevourVFXComponent>(TEXT("VisualEffects"));

	KnightVisual = CreateDefaultSubobject<USkeletalMeshComponent>(TEXT("KnightVisual"));
	KnightVisual->SetupAttachment(GetMesh());
	KnightVisual->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	KnightVisual->SetGenerateOverlapEvents(false);
	KnightRetarget = CreateDefaultSubobject<URetargetComponent>(TEXT("KnightRetarget"));
	KnightRetarget->bForceOtherMeshesToFollowControlledMesh = false;
	static ConstructorHelpers::FObjectFinder<USkeletalMesh> KnightMeshFinder(TEXT("/Game/Devour/Characters/MedievalKnight/SK_MedievalKnight"));
	static ConstructorHelpers::FObjectFinder<UIKRetargeter> RetargetFinder(TEXT("/Game/Devour/Characters/MedievalKnight/Retargeting/RTG_MannequinToMedievalKnight"));
	if (KnightMeshFinder.Succeeded())
	{
		KnightVisual->SetSkeletalMeshAsset(KnightMeshFinder.Object);
	}
	KnightRetargetAsset = RetargetFinder.Object;

	// the roll clips, so no blueprint edit is needed to see them
	static ConstructorHelpers::FObjectFinder<UAnimMontage> RollFinder(TEXT("/Game/Devour/Animations/Roll/AM_Roll"));
	static ConstructorHelpers::FObjectFinder<UAnimMontage> RollBackFinder(TEXT("/Game/Devour/Animations/Roll/AM_Roll_Back"));
	RollMontage = RollFinder.Succeeded() ? RollFinder.Object : nullptr;
	RollBackMontage = RollBackFinder.Succeeded() ? RollBackFinder.Object : nullptr;
	static ConstructorHelpers::FObjectFinder<UAnimMontage> RollFBFinder(TEXT("/Game/Devour/Animations/Roll/AM_Roll_FullBody"));
	static ConstructorHelpers::FObjectFinder<UAnimMontage> RollFBBackFinder(TEXT("/Game/Devour/Animations/Roll/AM_Roll_FullBody_Back"));
	RollFullBodyMontage = RollFBFinder.Succeeded() ? RollFBFinder.Object : nullptr;
	RollFullBodyBackMontage = RollFBBackFinder.Succeeded() ? RollFBBackFinder.Object : nullptr;
	static ConstructorHelpers::FObjectFinder<UAnimSequence> RollClipFinder(TEXT("/Game/DynamicFalling/Animation/RM_Roll_front"));
	static ConstructorHelpers::FObjectFinder<UAnimSequence> RollBackClipFinder(TEXT("/Game/DynamicFalling/Animation/RM_Roll_back"));
	RollClip = RollClipFinder.Succeeded() ? RollClipFinder.Object : nullptr;
	RollBackClip = RollBackClipFinder.Succeeded() ? RollBackClipFinder.Object : nullptr;

	// debug views only
	PrimaryActorTick.bCanEverTick = true;
	PrimaryActorTick.bStartWithTickEnabled = false;

	// Note: The skeletal mesh and anim blueprint references on the Mesh component (inherited from Character) 
	// are set in the derived blueprint asset named BP_DevourCharacter (to avoid direct content references in C++)
}

USkeletalMeshComponent* ADevourCharacter::GetVisualMesh() const
{
	return bUseMedievalKnight && KnightRetargetAsset && KnightVisual && KnightVisual->GetSkeletalMeshAsset()
		? KnightVisual.Get() : GetMesh();
}

float ADevourCharacter::PlayAnimMontage(UAnimMontage* Montage,float PlayRate,FName StartSection)
{
	USkeletalMeshComponent* Visual=GetVisualMesh();
	if (Montage && Visual!=GetMesh() && Visual->GetSkeletalMeshAsset()
		&& Montage->GetSkeleton()==Visual->GetSkeletalMeshAsset()->GetSkeleton())
	{
		if (UAnimInstance* Anim=Visual->GetAnimInstance())
		{
			const float Length=Anim->Montage_Play(Montage,PlayRate);
			if (Length>0.f && !StartSection.IsNone()) Anim->Montage_JumpToSection(StartSection,Montage);
			return Length;
		}
		return 0.f;
	}
	return Super::PlayAnimMontage(Montage,PlayRate,StartSection);
}

void ADevourCharacter::StopAnimMontage(UAnimMontage* Montage)
{
	USkeletalMeshComponent* Visual=GetVisualMesh();
	if (Visual!=GetMesh())
	{
		if (UAnimInstance* Anim=Visual->GetAnimInstance())
		{
			if (UAnimMontage* Playing=Montage ? Montage : Anim->GetCurrentActiveMontage())
			{
				Anim->Montage_Stop(Playing->BlendOut.GetBlendTime(),Playing);
			}
		}
	}
	Super::StopAnimMontage(Montage);
}

void ADevourCharacter::OnConstruction(const FTransform& Transform)
{
	Super::OnConstruction(Transform);
	ConfigureKnightVisual();
}

void ADevourCharacter::ConfigureKnightVisual()
{
	USkeletalMeshComponent* Source = GetMesh();
	const bool bShowKnight = GetVisualMesh() == KnightVisual;
	Source->SetVisibility(!bShowKnight, false);
	Source->SetCastShadow(!bShowKnight);
	KnightVisual->SetVisibility(bShowKnight, false);
	// The knight's native slot plays its authored attacks over the same retargeted
	// locomotion, so the performance-capture component must not replace its instance.
	KnightRetarget->SetComponentTickEnabled(false);
	if (!bShowKnight)
	{
		return;
	}
	// The imported knight is almost 3m tall. Fit its reference height to the mannequin.
	if (const USkeletalMesh* SourceAsset = Source->GetSkeletalMeshAsset())
	{
		const float Height = KnightVisual->GetSkeletalMeshAsset()->GetBounds().BoxExtent.Z;
		const float Scale = SourceAsset->GetBounds().BoxExtent.Z / FMath::Max(Height, 1.0f);
		KnightVisual->SetRelativeScale3D(FVector(Scale));
	}
	// Invisible source still needs full pose evaluation for movement, montages and hit notifies.
	Source->VisibilityBasedAnimTickOption = EVisibilityBasedAnimTickOption::AlwaysTickPoseAndRefreshBones;
	KnightVisual->AddTickPrerequisiteComponent(Source);
	KnightVisual->VisibilityBasedAnimTickOption=EVisibilityBasedAnimTickOption::AlwaysTickPoseAndRefreshBones;
	KnightVisual->SetAnimInstanceClass(UDevourKnightAnimInstance::StaticClass());
	if (auto* Anim=Cast<UDevourKnightAnimInstance>(KnightVisual->GetAnimInstance()))
	{
		Anim->Configure(KnightRetargetAsset,Source);
	}
}

void ADevourCharacter::BeginPlay()
{
	// belt and braces with the game mode: the level's starting progression is what a death reload returns to
	if (UDevourGameInstance* GI = Cast<UDevourGameInstance>(GetWorld()->GetGameInstance()))
	{
		GI->EnsureLevelSnapshot(GetWorld());
	}
	Super::BeginPlay();
	ConfigureKnightVisual();

	// swing animations must never move the capsule, the punch montage's root motion launched us forward in the air
	if (UAnimInstance* Anim = GetMesh()->GetAnimInstance())
	{
		Anim->SetRootMotionMode(ERootMotionMode::IgnoreRootMotion);
	}

	if (Health)
	{
		Health->OnDeath.AddDynamic(this, &ADevourCharacter::HandleDeath);
		Health->OnHealthChanged.AddDynamic(this, &ADevourCharacter::HandleHealthChanged);
	}

	if (Aberrations)
	{
		Aberrations->OnQuakeResolved.AddDynamic(this, &ADevourCharacter::HandleQuakeResolved);
	}

	if (Melee)
	{
		Melee->OnSwingResolved.AddDynamic(this, &ADevourCharacter::HandleSwingResolved);
		Melee->OnAttackStarted.AddDynamic(this, &ADevourCharacter::HandleAttackStarted);
	}

	BaseCameraOffset = CameraBoom->SocketOffset;
}

void ADevourCharacter::HandleSwingResolved(int32 HitCount, bool bAberration)
{
	if (HitCount <= 0)
	{
		return;
	}
	// normal swings stay calm, shake is the aberration's payoff. both get a freeze frame
	if (bAberration)
	{
		StartShake(AberrationShakeStrength, AberrationShakeDuration);
	}
	StartHitStop(bAberration ? AberrationHitStopDuration : HitStopDuration);
}

void ADevourCharacter::HandleQuakeResolved(int32 HitCount)
{
	StartShake(QuakeShakeStrength, QuakeShakeDuration);
	if (HitCount > 0)
	{
		StartHitStop(AberrationHitStopDuration);
	}
}

void ADevourCharacter::StartShake(float Strength, float Duration)
{
	ShakeStrength = Strength;
	ShakeDuration = Duration;
	ShakeTimeLeft = Duration;
	SetActorTickEnabled(true);
}

void ADevourCharacter::HandleHealthChanged(UDevourHealthComponent* HealthComp, float NewHealth, float Delta)
{
	// death has its own moment, no freeze on the killing blow
	if (Delta < 0.0f && NewHealth > 0.0f)
	{
		StartHitStop(HurtHitStopDuration);
	}
}

void ADevourCharacter::StartHitStop(float RealSeconds)
{
	if (RealSeconds <= 0.0f || !GetWorld())
	{
		return;
	}
	bHitStopActive = true;
	UGameplayStatics::SetGlobalTimeDilation(this, HitStopTimeDilation);
	// timers run on dilated time, so scale to get real seconds
	GetWorldTimerManager().SetTimer(HitStopTimer, this, &ADevourCharacter::EndHitStop, RealSeconds * HitStopTimeDilation, false);
}

void ADevourCharacter::EndHitStop()
{
	GetWorldTimerManager().ClearTimer(HitStopTimer);
	if (bHitStopActive)
	{
		bHitStopActive = false;
		UGameplayStatics::SetGlobalTimeDilation(this, 1.0f);
	}
}

void ADevourCharacter::EnsureAttackInput()
{
	if (AttackAction)
	{
		return;
	}

	AttackAction = NewObject<UInputAction>(this, TEXT("DevourAttackAction"));
	AttackAction->ValueType = EInputActionValueType::Boolean;

	AttackMappingContext = NewObject<UInputMappingContext>(this, TEXT("DevourAttackMappingContext"));
	AttackMappingContext->MapKey(AttackAction, EKeys::LeftMouseButton);
	AttackMappingContext->MapKey(AttackAction, EKeys::Gamepad_RightTrigger);

	DebugRangeAction = NewObject<UInputAction>(this);
	DebugRangeAction->ValueType = EInputActionValueType::Boolean;
	// o/p because f2/f3 are taken by pie (lighting toggles)
	AttackMappingContext->MapKey(DebugRangeAction, EKeys::O);

	DebugStatsAction = NewObject<UInputAction>(this);
	DebugStatsAction->ValueType = EInputActionValueType::Boolean;
	AttackMappingContext->MapKey(DebugStatsAction, EKeys::P);

	AberrationAction = NewObject<UInputAction>(this, TEXT("DevourAberrationAction"));
	AberrationAction->ValueType = EInputActionValueType::Boolean;
	AttackMappingContext->MapKey(AberrationAction, EKeys::RightMouseButton);
	AttackMappingContext->MapKey(AberrationAction, EKeys::Gamepad_LeftTrigger);

	DebugUnlockAllAction = NewObject<UInputAction>(this, TEXT("DevourDebugUnlockAllAction"));
	DebugUnlockAllAction->ValueType = EInputActionValueType::Boolean;
	AttackMappingContext->MapKey(DebugUnlockAllAction, EKeys::K);

	DebugSpeedAction = NewObject<UInputAction>(this, TEXT("DevourDebugSpeedAction"));
	DebugSpeedAction->ValueType = EInputActionValueType::Boolean;
	AttackMappingContext->MapKey(DebugSpeedAction, EKeys::T);

	DevourAction = NewObject<UInputAction>(this, TEXT("DevourDevourAction"));
	DevourAction->ValueType = EInputActionValueType::Boolean;
	AttackMappingContext->MapKey(DevourAction, EKeys::E);
	AttackMappingContext->MapKey(DevourAction, EKeys::Gamepad_FaceButton_Left);

	InteractAction = NewObject<UInputAction>(this, TEXT("DevourInteractAction"));
	InteractAction->ValueType = EInputActionValueType::Boolean;
	AttackMappingContext->MapKey(InteractAction, EKeys::F);
	AttackMappingContext->MapKey(InteractAction, EKeys::Gamepad_FaceButton_Right);

	RollAction = NewObject<UInputAction>(this, TEXT("DevourRollAction"));
	RollAction->ValueType = EInputActionValueType::Boolean;
	AttackMappingContext->MapKey(RollAction, EKeys::LeftShift);
	AttackMappingContext->MapKey(RollAction, EKeys::Gamepad_RightShoulder);

	ToggleHUDAction = NewObject<UInputAction>(this);
	ToggleHUDAction->ValueType = EInputActionValueType::Boolean;
	AttackMappingContext->MapKey(ToggleHUDAction, EKeys::Q);

	// Selection keys use the same unlock checks as the HUD.
	const FKey AberrationKeys[] = { EKeys::B, EKeys::Z, EKeys::X, EKeys::C, EKeys::V };
	for (const FKey& Key : AberrationKeys)
	{
		UInputAction* EquipAction = NewObject<UInputAction>(this);
		EquipAction->ValueType = EInputActionValueType::Boolean;
		AttackMappingContext->MapKey(EquipAction, Key);
		AberrationEquipActions.Add(EquipAction);
	}

	// order has to match EDevourForm, starting after Base which has no key
	const FKey FormKeys[] = { EKeys::One, EKeys::Two, EKeys::Three, EKeys::Four };
	for (int32 i = 0; i < UE_ARRAY_COUNT(FormKeys); ++i)
	{
		UInputAction* FormAction = NewObject<UInputAction>(this);
		FormAction->ValueType = EInputActionValueType::Boolean;
		AttackMappingContext->MapKey(FormAction, FormKeys[i]);
		FormActions.Add(FormAction);
	}
}

void ADevourCharacter::NotifyControllerChanged()
{
	Super::NotifyControllerChanged();

	EnsureAttackInput();

	if (APlayerController* PC = Cast<APlayerController>(GetController()))
	{
		if (UEnhancedInputLocalPlayerSubsystem* Subsystem = ULocalPlayer::GetSubsystem<UEnhancedInputLocalPlayerSubsystem>(PC->GetLocalPlayer()))
		{
			Subsystem->AddMappingContext(AttackMappingContext, 1);
		}

		// keep the view looking down, mouse look can't flatten it back out
		if (PC->PlayerCameraManager)
		{
			PC->PlayerCameraManager->ViewPitchMin = -55.0f;
			PC->PlayerCameraManager->ViewPitchMax = -20.0f;
			PC->SetControlRotation(FRotator(-35.0f, PC->GetControlRotation().Yaw, 0.0f));
		}
		ApplyCameraSettings();

		if (!FormHUD && PC->IsLocalController())
		{
			FormHUD = CreateWidget<UDevourFormHUD>(PC, UDevourFormHUD::StaticClass());
			FormHUD->AddToViewport();
			FormHUD->InitForForms(Forms);
			FormHUD->InitForAberrations(Aberrations);
			FormHUD->InitForProgression(Progression);
			FormHUD->InitForDevour(this);
		}
	}
}

void ADevourCharacter::ApplyCameraSettings()
{
	const UDevourGameInstance* GI = Cast<UDevourGameInstance>(GetWorld()->GetGameInstance());
	if (!GI)
	{
		return;
	}
	CameraBoom->TargetArmLength = GI->CameraDistance;
	// lift the camera so the player sits low in frame, less dead floor under them.
	// grows faster than the distance so the feet stay put on screen at any fov. shake adds on top
	BaseCameraOffset = FVector(0.0f, 0.0f, GI->CameraHeight * (GI->CameraDistance * CameraLiftRatio - CameraLiftTrim));
	CameraBoom->SocketOffset = BaseCameraOffset;

	// nothing ticks under the pause menu, so push the camera by hand or the slider looks dead
	const APlayerController* PC = Cast<APlayerController>(GetController());
	if (GetWorld()->IsPaused() && PC && PC->PlayerCameraManager)
	{
		CameraBoom->TickComponent(0.0f, LEVELTICK_All, nullptr);
		PC->PlayerCameraManager->UpdateCamera(0.0f);
	}
}

void ADevourCharacter::ToggleAttackRange()
{
	bShowAttackRange = !bShowAttackRange;
	UpdateDebugTick();
}

void ADevourCharacter::ToggleStats()
{
	bShowStats = !bShowStats;
	if (!bShowStats && GEngine)
	{
		GEngine->RemoveOnScreenDebugMessage(DebugStatsMessageKey);
	}
	UpdateDebugTick();
}

void ADevourCharacter::UpdateDebugTick()
{
	SetActorTickEnabled(bShowAttackRange || bShowStats || ShakeTimeLeft > 0.0f || HealPulseTimeLeft > 0.0f);
}

void ADevourCharacter::HealMissingFraction(float Fraction)
{
	if (!Health || Health->IsDead())
	{
		return;
	}
	const float Missing = Health->MaxHealth - Health->GetHealth();
	if (Missing > 0.0f)
	{
		Health->Heal(Missing * Fraction);
	}

	// pulse plays even at full health so the reward still reads
	// own additive material, engine ones aren't flagged for skeletal meshes so they never draw as an overlay
	UMaterialInterface* PulseBase = LoadObject<UMaterialInterface>(nullptr, TEXT("/Game/Devour/Materials/M_DevourHealPulse"));
	if (PulseBase && HealPulseDuration > 0.0f)
	{
		if (!HealOverlay)
		{
			HealOverlay = UMaterialInstanceDynamic::Create(PulseBase, this);
			HealOverlay->SetVectorParameterValue(TEXT("Color"), HealPulseColor);
		}
		HealPulseTimeLeft = HealPulseDuration;
		UpdateDebugTick();
	}
}

void ADevourCharacter::Landed(const FHitResult& Hit)
{
	Super::Landed(Hit);
	DevourAudio::PlayFrom(this, DevourAudio::ESound::PlayerLand);
}

void ADevourCharacter::TickHealPulse(float DeltaSeconds)
{
	USkeletalMeshComponent* Body = GetVisualMesh();
	if (!Body || !HealOverlay)
	{
		HealPulseTimeLeft = 0.0f;
		return;
	}

	HealPulseTimeLeft = FMath::Max(0.0f, HealPulseTimeLeft - DeltaSeconds);
	if (HealPulseTimeLeft <= 0.0f)
	{
		Body->SetOverlayMaterial(nullptr);
		UpdateDebugTick();
		return;
	}

	// squared sine gives separate throbs that go dark in between, each weaker than the last
	const float Phase = 1.0f - HealPulseTimeLeft / HealPulseDuration;
	const float Beat = FMath::Square(FMath::Sin(Phase * HealPulseBeats * UE_PI));
	const float Strength = Beat * (1.0f - 0.6f * Phase);
	HealOverlay->SetScalarParameterValue(TEXT("Strength"), Strength * HealPulseBrightness);
	Body->SetOverlayMaterial(HealOverlay);
}

void ADevourCharacter::Tick(float DeltaSeconds)
{
	Super::Tick(DeltaSeconds);

	// the heartbeat and ragged breathing come in below a quarter health and fade out when healed or dead
	const bool bLowHealth = Health && !Health->IsDead() && Health->GetHealthFraction() < LowHealthSoundFraction;
	if (bLowHealth != bLowHealthSoundOn)
	{
		bLowHealthSoundOn = bLowHealth;
		if (bLowHealth)
		{
			DevourAudio::StartLoop(this, DevourAudio::ESound::AmbLowHealth, 1.0f);
		}
		else
		{
			DevourAudio::StopLoop(this, DevourAudio::ESound::AmbLowHealth, 1.5f);
		}
	}

	// footsteps by distance walked, so they follow the actual speed (a sprint is quicker than a walk). rolls, falls and death are silent
	if (GetCharacterMovement()->IsMovingOnGround() && !bRolling && !(Health && Health->IsDead()))
	{
		FootstepDistance += GetVelocity().Size2D() * DeltaSeconds;
		if (FootstepDistance >= FootstepStride)
		{
			FootstepDistance = 0.0f;
			DevourAudio::PlayFrom(this, DevourAudio::ESound::PlayerFoot);
		}
	}
	else
	{
		FootstepDistance = 0.0f;
	}

	if (HealPulseTimeLeft > 0.0f)
	{
		TickHealPulse(DeltaSeconds);
	}

	if (ShakeTimeLeft > 0.0f)
	{
		ShakeTimeLeft = FMath::Max(0.0f, ShakeTimeLeft - DeltaSeconds);
		// fades out linearly. offset on the boom socket so it doesn't fight mouse look
		const float Falloff = ShakeDuration > 0.0f ? ShakeTimeLeft / ShakeDuration : 0.0f;
		const FVector Jolt(0.0f, FMath::FRandRange(-1.0f, 1.0f), FMath::FRandRange(-1.0f, 1.0f));
		CameraBoom->SocketOffset = BaseCameraOffset + Jolt * ShakeStrength * Falloff;
		if (ShakeTimeLeft <= 0.0f)
		{
			CameraBoom->SocketOffset = BaseCameraOffset;
			UpdateDebugTick();
		}
	}

#if ENABLE_DRAW_DEBUG
	if (!Melee)
	{
		return;
	}
	const FDevourMeleeAttack& A = Melee->Attack;

	if (bShowAttackRange)
	{
		// the form's real hit volume, sphere or box
		Melee->DrawHitShape(A, Melee->IsAttacking() ? FColor::Red : FColor::Green, 0.0f);
	}

	if (bShowStats && GEngine)
	{
		const UEnum* FormEnum = StaticEnum<EDevourForm>();
		const FString FormName = FormEnum ? FormEnum->GetNameStringByValue(static_cast<int64>(Forms->GetForm())) : TEXT("?");
		// swing time covers the montage when there is one, so stats match what you see
		const float SwingTime = Melee->GetSwingTime();
		const float SwingsPerSecond = SwingTime > KINDA_SMALL_NUMBER ? 1.0f / SwingTime : 0.0f;

		const FString Text = FString::Printf(
			TEXT("Form: %s\nHP: %.0f / %.0f\nDamage: %.1f\nDPS: %.1f\nAttack speed: %.2f swings/s (%.2fs per swing, play rate %.2f)\nKnockback: %.0f\nRange: %.0f  Radius: %.0f"),
			*FormName,
			Health->GetHealth(), Health->MaxHealth,
			A.Damage, A.Damage * SwingsPerSecond,
			SwingsPerSecond, SwingTime, A.PlayRate,
			A.KnockbackImpulse,
			A.Range * Melee->GetRangeMultiplier(), A.Radius);

		GEngine->AddOnScreenDebugMessage(DebugStatsMessageKey, 0.0f, FColor::Cyan, Text);
	}
#endif
}

void ADevourCharacter::EndPlay(const EEndPlayReason::Type EndPlayReason)
{
	// level reload mid freeze would leave the world slowed
	EndHitStop();

	if (GEngine)
	{
		GEngine->RemoveOnScreenDebugMessage(DebugStatsMessageKey);
	}

	if (FormHUD)
	{
		FormHUD->RemoveFromParent();
		FormHUD = nullptr;
	}
	Super::EndPlay(EndPlayReason);
}

void ADevourCharacter::SetupPlayerInputComponent(UInputComponent* PlayerInputComponent)
{
	EnsureAttackInput();

	// Set up action bindings
	if (UEnhancedInputComponent* EnhancedInputComponent = Cast<UEnhancedInputComponent>(PlayerInputComponent)) {

		EnhancedInputComponent->BindAction(AttackAction, ETriggerEvent::Started, this, &ADevourCharacter::DoAttack);

		// raw keys so the menu works without another input asset being set up
		PlayerInputComponent->BindKey(EKeys::Escape, IE_Pressed, this, &ADevourCharacter::TogglePauseMenu);
		PlayerInputComponent->BindKey(EKeys::Gamepad_Special_Right, IE_Pressed, this, &ADevourCharacter::TogglePauseMenu);
		PlayerInputComponent->BindKey(EKeys::Tab, IE_Pressed, this, &ADevourCharacter::OpenSkills);
		PlayerInputComponent->BindKey(EKeys::Gamepad_Special_Left, IE_Pressed, this, &ADevourCharacter::OpenSkills);
#if !UE_BUILD_SHIPPING
		PlayerInputComponent->BindKey(EKeys::F7, IE_Pressed, this, &ADevourCharacter::ToggleSoundBoard);
#endif

		EnhancedInputComponent->BindAction(DebugRangeAction, ETriggerEvent::Started, this, &ADevourCharacter::ToggleAttackRange);
		EnhancedInputComponent->BindAction(DebugStatsAction, ETriggerEvent::Started, this, &ADevourCharacter::ToggleStats);
		EnhancedInputComponent->BindAction(AberrationAction, ETriggerEvent::Started, this, &ADevourCharacter::DoAberration);
		EnhancedInputComponent->BindAction(RollAction, ETriggerEvent::Started, this, &ADevourCharacter::DoRoll);
		EnhancedInputComponent->BindAction(ToggleHUDAction, ETriggerEvent::Started, this, &ADevourCharacter::ToggleHUD);
		EnhancedInputComponent->BindAction(DebugUnlockAllAction, ETriggerEvent::Started, this, &ADevourCharacter::DebugUnlockAll);
		EnhancedInputComponent->BindAction(DebugSpeedAction, ETriggerEvent::Started, this, &ADevourCharacter::DebugToggleSpeed);
		EnhancedInputComponent->BindAction(DevourAction, ETriggerEvent::Started, this, &ADevourCharacter::DoDevourStart);
		EnhancedInputComponent->BindAction(DevourAction, ETriggerEvent::Completed, this, &ADevourCharacter::DoDevourStop);
		EnhancedInputComponent->BindAction(InteractAction, ETriggerEvent::Started, this, &ADevourCharacter::DoInteract);

		for (int32 i = 0; i < AberrationEquipActions.Num(); ++i)
		{
			EnhancedInputComponent->BindAction(AberrationEquipActions[i], ETriggerEvent::Started, this, &ADevourCharacter::DoEquipAberration, static_cast<EDevourAberration>(i));
		}

		// temp debug switching
		for (int32 i = 0; i < FormActions.Num(); ++i)
		{
			EnhancedInputComponent->BindAction(FormActions[i], ETriggerEvent::Started, this, &ADevourCharacter::DoSelectForm, static_cast<EDevourForm>(i + 1));
		}


		// Moving
		EnhancedInputComponent->BindAction(MoveAction, ETriggerEvent::Triggered, this, &ADevourCharacter::Move);
		EnhancedInputComponent->BindAction(MouseLookAction, ETriggerEvent::Triggered, this, &ADevourCharacter::Look);

		// Looking
		EnhancedInputComponent->BindAction(LookAction, ETriggerEvent::Triggered, this, &ADevourCharacter::Look);
	}
	else
	{
		UE_LOG(LogDevour, Error, TEXT("'%s' Failed to find an Enhanced Input component! This template is built to use the Enhanced Input system. If you intend to use the legacy system, then you will need to update this C++ file."), *GetNameSafe(this));
	}
}

void ADevourCharacter::Move(const FInputActionValue& Value)
{
	// input is a Vector2D
	FVector2D MovementVector = Value.Get<FVector2D>();

	// route the input
	DoMove(MovementVector.X, MovementVector.Y);
}

void ADevourCharacter::Look(const FInputActionValue& Value)
{
	// input is a Vector2D
	FVector2D LookAxisVector = Value.Get<FVector2D>();

	// route the input
	DoLook(LookAxisVector.X, LookAxisVector.Y);
}

void ADevourCharacter::DoMove(float Right, float Forward)
{
	if (bLockMovementWhileAttacking && Melee && Melee->IsAttacking())
	{
		return;
	}
	if (GetController() != nullptr)
	{
		// find out which way is forward
		const FRotator Rotation = GetController()->GetControlRotation();
		const FRotator YawRotation(0, Rotation.Yaw, 0);

		// get forward vector
		const FVector ForwardDirection = FRotationMatrix(YawRotation).GetUnitAxis(EAxis::X);

		// get right vector 
		const FVector RightDirection = FRotationMatrix(YawRotation).GetUnitAxis(EAxis::Y);

		// add movement 
		AddMovementInput(ForwardDirection, Forward);
		AddMovementInput(RightDirection, Right);
	}
}

void ADevourCharacter::DoLook(float Yaw, float Pitch)
{
	if (GetController() != nullptr)
	{
		// add yaw and pitch input to controller
		const UDevourGameInstance* GI = Cast<UDevourGameInstance>(GetWorld()->GetGameInstance());
		const float Sens = GI ? GI->MouseSensitivity : 1.0f;
		AddControllerYawInput(Yaw * Sens);
		AddControllerPitchInput(Pitch * Sens);
	}
}

void ADevourCharacter::DoJumpStart()
{
	// jumping is removed: not bound to any input and JumpZVelocity is 0. kept so blueprint callers still compile
}

void ADevourCharacter::DoJumpEnd()
{
	// signal the character to stop jumping
	StopJumping();
}

void ADevourCharacter::HandleAttackStarted()
{
	if (!bLockMovementWhileAttacking)
	{
		return;
	}
	// Clear input already submitted this frame and stop horizontal drift from running.
	ConsumeMovementInputVector();
	StopJumping();
	UCharacterMovementComponent* Movement = GetCharacterMovement();
	if (Movement->IsMovingOnGround())
	{
		Movement->StopMovementImmediately();
	}
	else
	{
		// Preserve falling and gravity when a swing starts in the air.
		Movement->Velocity.X = 0.0f;
		Movement->Velocity.Y = 0.0f;
	}
}

float ADevourCharacter::GetRollCooldownRemaining() const
{
	return FMath::Max(0.0f, static_cast<float>(RollReadyTime - GetWorld()->GetTimeSeconds()));
}

void ADevourCharacter::DoRoll()
{
	if (!TryRollNow())
	{
		BufferInput(EBufferedInput::Roll);
	}
}

bool ADevourCharacter::TryRollNow()
{
	UCharacterMovementComponent* Move = GetCharacterMovement();
	// ground only, a roll in the air would just be a teleport
	if (bRolling || (Health && Health->IsDead()) || GetRollCooldownRemaining() > 0.0f || IsDevouring()
		|| (Aberrations && Aberrations->IsChanneling()) || !Move->IsMovingOnGround())
	{
		return false;
	}

	// the roll cancels your own swing. checked after everything else so a refused roll never costs you the attack
	if (Melee && Melee->IsAttacking())
	{
		if (!bRollCancelsWindup || (bRollCancelsRecoveryOnly && !Melee->IsInRecovery()))
		{
			return false;
		}
		// drops the hit timer, recovery timer, queued combo and the montage. a late hit notify is ignored once not attacking
		Melee->CancelAttack();
	}

	DevourAudio::PlayFrom(this, DevourAudio::ESound::PlayerRoll);

	// roll the way you're steering, straight back when standing still
	FVector Dir = Move->GetLastInputVector().GetSafeNormal2D();
	bool bBackward = false;
	if (Dir.IsNearlyZero())
	{
		Dir = -GetActorForwardVector().GetSafeNormal2D();
		bBackward = true;
	}
	else
	{
		SetActorRotation(Dir.Rotation());
	}

	const FVector Start = GetActorLocation();
	TSharedPtr<FRootMotionSource_MoveToForce> Dash = MakeShared<FRootMotionSource_MoveToForce>();
	Dash->InstanceName = TEXT("DevourRoll");
	Dash->AccumulateMode = ERootMotionAccumulateMode::Override;
	Dash->Priority = 6;
	Dash->StartLocation = Start;
	Dash->TargetLocation = Start + Dir * RollDistance;
	Dash->Duration = RollDuration;
	Dash->bRestrictSpeedToExpected = false;
	Dash->FinishVelocityParams.Mode = ERootMotionFinishVelocityMode::ClampVelocity;
	Dash->FinishVelocityParams.ClampVelocity = 0.0f;
	Move->ApplyRootMotionSource(Dash);

	bRolling = true;
	if (Health && RollIFrameTime > 0.0f)
	{
		Health->SetInvulnerable(true);
		GetWorldTimerManager().SetTimer(RollIFrameTimer, this, &ADevourCharacter::EndRollIFrames, RollIFrameTime, false);
	}
	GetWorldTimerManager().SetTimer(RollTimer, this, &ADevourCharacter::EndRoll, RollDuration, false);

	// montage length is unscaled, so fit it to the roll by hand
	UAnimSequence* Sequence = bBackward && RollBackClip ? RollBackClip.Get() : RollClip.Get();
	UAnimMontage* Clip = bBackward && RollBackMontage ? RollBackMontage.Get() : RollMontage.Get();
	UAnimMontage* FullBody = bBackward && RollFullBodyBackMontage ? RollFullBodyBackMontage.Get() : RollFullBodyMontage.Get();
	UAnimInstance* Anim = GetMesh()->GetAnimInstance();
	if (bRollUseFullBodySlot && FullBody && Anim && FullBody->GetPlayLength() > RollClipStart)
	{
		// needs a FullBody slot in the anim blueprint. the montage blends out into locomotion on its own, so no snap
		const float Rate = (FullBody->GetPlayLength() - RollClipStart) / RollDuration;
		Anim->Montage_Play(FullBody, Rate, EMontagePlayReturnType::MontageLength, RollClipStart);
	}
	else if (Sequence && Sequence->GetPlayLength() > RollClipStart && !bRollClipActive)
	{
		// the locomotion graph would keep the legs walking, so the clip runs as the only animation until the roll ends
		USkeletalMeshComponent* Body = GetMesh();
		SavedAnimClass = Body->GetAnimClass();
		Body->SetAnimationMode(EAnimationMode::AnimationSingleNode);
		Body->PlayAnimation(Sequence, false);
		// the first beat is just crouching, skipping it makes the roll start the instant you press the key
		Body->SetPosition(RollClipStart);
		Body->SetPlayRate((Sequence->GetPlayLength() - RollClipStart) / RollDuration);
		bRollClipActive = true;
	}
	else if (Clip && Clip->GetPlayLength() > 0.0f)
	{
		PlayAnimMontage(Clip, Clip->GetPlayLength() / RollDuration);
	}
	return true;
}

void ADevourCharacter::EndRollIFrames()
{
	if (Health) Health->SetInvulnerable(false);
}

void ADevourCharacter::EndRoll()
{
	bRolling = false;
	if (bRollClipActive)
	{
		bRollClipActive = false;
		if (SavedAnimClass)
		{
			// back to the locomotion graph
			GetMesh()->SetAnimationMode(EAnimationMode::AnimationBlueprint);
			GetMesh()->SetAnimInstanceClass(SavedAnimClass);
			// that made a new anim instance, which lost the BeginPlay setting. without this every swing after a roll carries us forward
			if (UAnimInstance* Anim = GetMesh()->GetAnimInstance())
			{
				Anim->SetRootMotionMode(ERootMotionMode::IgnoreRootMotion);
			}
			// the knight copies the mannequin's pose through the retarget, which was set up against the old anim instance. point it at the new one
			ConfigureKnightVisual();
		}
	}
	RollReadyTime = GetWorld()->GetTimeSeconds() + (bRollRefreshPending ? 0.0f : RollCooldown);
	bRollRefreshPending = false;
}

void ADevourCharacter::RefreshRollCooldown()
{
	RollReadyTime = 0.0;
	// a roll in progress would start the cooldown again when it ends
	bRollRefreshPending = bRolling;
}

void ADevourCharacter::DoAttack()
{
	if (!TryAttackNow())
	{
		BufferInput(EBufferedInput::Attack);
	}
}

bool ADevourCharacter::TryAttackNow()
{
	if (bRolling || !Melee || (Health && Health->IsDead()) || GetWorldTimerManager().IsTimerActive(DevourTimer) || (Aberrations && Aberrations->IsChanneling()))
	{
		return false;
	}

	if (!Melee->IsAttacking() && bFaceCameraOnAttack && GetController())
	{
		SetActorRotation(FRotator(0.0f, GetController()->GetControlRotation().Yaw, 0.0f));
	}

	return Melee->TryAttack();
}

void ADevourCharacter::DoSelectForm(EDevourForm NewForm)
{
	// base, locked or already equipped is a no-op, only something about to clear is worth buffering
	if (!Forms || NewForm == EDevourForm::Base || !Forms->IsFormUnlocked(NewForm) || Forms->GetForm() == NewForm)
	{
		return;
	}
	// a cooldown that outlasts the buffer is only flashed on the hud, and leaves a buffered attack or roll alone
	if (Forms->GetSwitchCooldownRemaining() > InputBufferTime)
	{
		if (FormHUD)
		{
			FormHUD->FlashFormCooldown();
		}
		return;
	}
	if (!TryFormNow(NewForm))
	{
		BufferInput(EBufferedInput::Form, NewForm);
	}
}

bool ADevourCharacter::TryFormNow(EDevourForm NewForm)
{
	return Forms && Forms->IsFormUnlocked(NewForm) && Forms->SetForm(NewForm);
}

void ADevourCharacter::DoAberration()
{
	if (!TryAberrationNow())
	{
		BufferInput(EBufferedInput::Aberration);
	}
}

bool ADevourCharacter::TryAberrationNow()
{
	return Aberrations && !bRolling && Aberrations->TryActivate();
}

void ADevourCharacter::BufferInput(EBufferedInput Input, EDevourForm Form)
{
	if (InputBufferTime <= 0.0f || (Health && Health->IsDead()))
	{
		return;
	}
	// one slot, the newest press wins
	BufferedInput = Input;
	BufferedForm = Form;
	// real time, so a hit stop freeze can't eat the window
	BufferExpiresAt = FPlatformTime::Seconds() + InputBufferTime;
	if (!GetWorldTimerManager().IsTimerActive(InputBufferTimer))
	{
		GetWorldTimerManager().SetTimer(InputBufferTimer, this, &ADevourCharacter::PumpInputBuffer, 0.02f, true);
	}
}

void ADevourCharacter::PumpInputBuffer()
{
	bool bDone = false;
	switch (BufferedInput)
	{
	case EBufferedInput::Attack:     bDone = TryAttackNow(); break;
	case EBufferedInput::Roll:       bDone = TryRollNow(); break;
	case EBufferedInput::Aberration: bDone = TryAberrationNow(); break;
	case EBufferedInput::Form:       bDone = TryFormNow(BufferedForm); break;
	default:                         bDone = true; break;
	}
	if (bDone || FPlatformTime::Seconds() >= BufferExpiresAt)
	{
		ClearInputBuffer();
	}
}

void ADevourCharacter::ClearInputBuffer()
{
	BufferedInput = EBufferedInput::None;
	GetWorldTimerManager().ClearTimer(InputBufferTimer);
}

ADevourEnemy* ADevourCharacter::FindDevourTarget() const
{
	ADevourEnemy* Best = nullptr;
	float BestDistSq = FMath::Square(DevourRange);
	for (TActorIterator<ADevourEnemy> It(GetWorld()); It; ++It)
	{
		const float DistSq = FVector::DistSquared(It->GetActorLocation(), GetActorLocation());
		if (It->IsDevourable() && DistSq <= BestDistSq)
		{
			BestDistSq = DistSq;
			Best = *It;
		}
	}
	return Best;
}

void ADevourCharacter::DoDevourStart()
{
	if (bRolling || (Health && Health->IsDead()) || (Melee && Melee->IsAttacking()) || (Aberrations && Aberrations->IsChanneling()))
	{
		return;
	}

	ADevourEnemy* Target = FindDevourTarget();
	if (!Target)
	{
		return;
	}

	DevourAudio::StartLoop(this, DevourAudio::ESound::DevourLoop);
	DevourTarget = Target;
	// rooted while eating so you can't drag the hold across the map
	GetCharacterMovement()->DisableMovement();
	GetWorldTimerManager().SetTimer(DevourTimer, this, &ADevourCharacter::FinishDevour, DevourHoldTime, false);
}

bool ADevourCharacter::IsDevouring() const
{
	return GetWorldTimerManager().IsTimerActive(DevourTimer);
}

float ADevourCharacter::GetDevourProgress() const
{
	if (!IsDevouring() || DevourHoldTime <= 0.0f)
	{
		return 0.0f;
	}
	return FMath::Clamp(GetWorldTimerManager().GetTimerElapsed(DevourTimer) / DevourHoldTime, 0.0f, 1.0f);
}

void ADevourCharacter::DoDevourStop()
{
	if (!GetWorldTimerManager().IsTimerActive(DevourTimer))
	{
		return;
	}
	GetWorldTimerManager().ClearTimer(DevourTimer);
	DevourAudio::StopLoop(this, DevourAudio::ESound::DevourLoop, 0.15f);
	DevourTarget.Reset();
	GetCharacterMovement()->SetMovementMode(MOVE_Walking);
}

void ADevourCharacter::FinishDevour()
{
	DevourAudio::StopLoop(this, DevourAudio::ESound::DevourLoop, 0.1f);

	// corpse can expire or get stepped away from mid hold, so recheck
	ADevourEnemy* Target = DevourTarget.Get();
	if (Target && FVector::DistSquared(Target->GetActorLocation(), GetActorLocation()) <= FMath::Square(DevourRange))
	{
		const EDevourForm DevouredOrder = Target->GetGrantedForm();
		DevourAudio::Play2D(this, DevourAudio::ESound::DevourComplete);
		if (!Target->Devour(this))
		{
			DevourTarget.Reset();
			GetCharacterMovement()->SetMovementMode(MOVE_Walking);
			return;
		}
		if (VisualEffects) VisualEffects->PlayDevour();
		// the tutorial teaches each power with a card the first time. everywhere else, and later, it is a line of text
		UDevourGameInstance* GI = Cast<UDevourGameInstance>(GetGameInstance());
		const bool bTutorial = UGameplayStatics::GetCurrentLevelName(this) == TEXT("Lvl_Tutorial");
		if (bTutorial && GI && !GI->TutorialCardsSeen.Contains(DevouredOrder) && UDevourTutorialCard::Show(this, DevouredOrder))
		{
			GI->TutorialCardsSeen.Add(DevouredOrder);
		}
		else
		{
			UDevourLoreCard::ShowToast(this, FText::GetEmpty(), DevourLore::GetDevourLine(DevouredOrder), 4.0f);
		}
		HealMissingFraction(DevourHealFraction);
	}
	DevourTarget.Reset();
	GetCharacterMovement()->SetMovementMode(MOVE_Walking);
}

ADevourLevelExit* ADevourCharacter::FindLevelExit() const
{
	ADevourLevelExit* Nearest = nullptr;
	float Distance = TNumericLimits<float>::Max();
	for (TActorIterator<ADevourLevelExit> It(GetWorld()); It; ++It)
	{
		const float Candidate = FVector::DistSquared(GetActorLocation(), It->GetActorLocation());
		if (Candidate < Distance && It->IsInRange(this)) { Nearest = *It; Distance = Candidate; }
	}
	return Nearest;
}

bool ADevourCharacter::SkipDevour()
{
	if (Health && Health->IsDead()) return false;
	ADevourEnemy* Target = FindDevourTarget();
	if (!Target || !Target->Skip()) return false;

	++SkipStacks;
	UDevourLoreCard::ShowToast(this, FText::GetEmpty(), DevourLore::GetSkipLine(), 4.0f);
	if (Melee) Melee->SetDamageMultiplier(1.0f + GetSkipDamageBonus());
	HealMissingFraction(SkipHealFraction);
	return true;
}

void ADevourCharacter::DoInteract()
{
	if (IsDevouring()) return;
	// corpse wins over the exit, the exit is usually locked until the corpse is gone anyway
	if (SkipDevour()) return;
	if (ADevourLevelExit* Exit = FindLevelExit()) Exit->TryInteract(this);
}

void ADevourCharacter::DoEquipAberration(EDevourAberration Aberration)
{
	if (Aberrations)
	{
		Aberrations->Equip(Aberration);
	}
}

void ADevourCharacter::ToggleHUD()
{
	if (!FormHUD) return;
	// hit test invisible so the hud never eats clicks, same as when it's shown normally
	FormHUD->SetVisibility(FormHUD->IsVisible() ? ESlateVisibility::Collapsed : ESlateVisibility::SelfHitTestInvisible);
}

void ADevourCharacter::DebugToggleSpeed()
{
	UCharacterMovementComponent* Move = GetCharacterMovement();
	if (!bDebugSpeed)
	{
		// remember the real numbers so turning it off puts them back exactly
		SavedWalkSpeed = Move->MaxWalkSpeed;
		SavedAcceleration = Move->MaxAcceleration;
		Move->MaxWalkSpeed = SavedWalkSpeed * DebugSpeedMultiplier;
		Move->MaxAcceleration = SavedAcceleration * DebugSpeedMultiplier;
	}
	else
	{
		Move->MaxWalkSpeed = SavedWalkSpeed;
		Move->MaxAcceleration = SavedAcceleration;
	}
	bDebugSpeed = !bDebugSpeed;
	if (GEngine)
	{
		GEngine->AddOnScreenDebugMessage(-1, 2.0f, FColor::Cyan, bDebugSpeed ? TEXT("debug speed ON") : TEXT("debug speed off"));
	}
}

void ADevourCharacter::DebugUnlockAll()
{
	if (Forms)
	{
		for (const EDevourForm Form : { EDevourForm::Executioner, EDevourForm::Beast, EDevourForm::Mauler, EDevourForm::Bulwark })
		{
			Forms->UnlockForm(Form);
		}
	}
	if (Aberrations)
	{
		for (const EDevourAberration Power : { EDevourAberration::Cleave, EDevourAberration::Feast, EDevourAberration::Quake, EDevourAberration::Carapace })
		{
			Aberrations->UnlockAberration(Power);
		}
	}
}

void ADevourCharacter::HandleDeath(UDevourHealthComponent* HealthComp, AActor* Killer)
{
	// dying mid devour shouldn't pop movement back on
	GetWorldTimerManager().ClearTimer(DevourTimer);
	GetWorldTimerManager().ClearTimer(RollTimer);
	GetWorldTimerManager().ClearTimer(RollIFrameTimer);
	ClearInputBuffer();
	EndRoll();
	DevourAudio::StopAllLoops(this, 0.1f);
	// dead is dead, the flag only matters if something revives the pawn
	if (Health) Health->SetInvulnerable(false);
	DevourTarget.Reset();

	if (APlayerController* PC = Cast<APlayerController>(GetController()))
	{
		DisableInput(PC);
	}
	GetCharacterMovement()->DisableMovement();

	// transparent you died overlay. respawning from it reloads the level
	if (APlayerController* PC = Cast<APlayerController>(GetController()); PC && PC->IsLocalController() && !DeathScreen)
	{
		DeathScreen = CreateWidget<UDevourDeathScreen>(PC, UDevourDeathScreen::StaticClass());
		DeathScreen->AddToViewport(100);
		// the screen's own sound, then the scream. the final level gets the deeper one
		DevourAudio::Play2D(this, DevourAudio::ESound::UiDeath);
		DevourAudio::Play2D(this, UGameplayStatics::GetCurrentLevelName(this) == TEXT("Lvl_Level3") ? DevourAudio::ESound::ScreamDeathDeep : DevourAudio::ESound::ScreamDeath);
		FInputModeUIOnly Mode;
		Mode.SetWidgetToFocus(DeathScreen->TakeWidget());
		PC->SetInputMode(Mode);
		PC->bShowMouseCursor = true;
	}

	OnPlayerDied(Killer);
}

void ADevourCharacter::OpenSkills()
{
	UDevourFormMenu::Show(this);
}

void ADevourCharacter::ToggleSoundBoard()
{
	DevourSoundBoard::Toggle(GetWorld());
}

void ADevourCharacter::TogglePauseMenu()
{
	// a dead player has the death screen, which owns the input
	if (Health && Health->IsDead()) return;
	UDevourPauseMenu::Toggle(this);
}
