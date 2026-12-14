#include "DevourEnemy.h"
#include "DevourHealthComponent.h"
#include "DevourMeleeComponent.h"
#include "DevourHitFeedbackComponent.h"
#include "DevourEnemyAIController.h"
#include "DevourGroundMarker.h"
#include "DevourProgressionComponent.h"
#include "Components/CapsuleComponent.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/StaticMesh.h"
#include "Components/SkeletalMeshComponent.h"
#include "Animation/AnimMontage.h"
#include "Animation/AnimSequence.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "GameFramework/RootMotionSource.h"
#include "UObject/ConstructorHelpers.h"

namespace
{
	// matches the navmesh in the levels. wider bodies snag on door frames and beds
	constexpr float NavAgentRadius = 35.0f;
	// a regular mob's height. the taller elite bodies wedged under the arches of the doors
	constexpr float MaxBodyHalfHeight = 96.0f;
}

ADevourEnemy::ADevourEnemy()
{
	// only a bulwark ticks, for its shield. everything else keeps ticking off
	PrimaryActorTick.bCanEverTick = true;
	PrimaryActorTick.bStartWithTickEnabled = false;

	GetCapsuleComponent()->InitCapsuleSize(42.0f, 96.0f);
	GetCapsuleComponent()->SetCollisionResponseToChannel(ECC_Camera, ECR_Ignore);
	// mobs walking up onto each other in a doorway end up perched on furniture, off the navmesh
	GetCapsuleComponent()->CanCharacterStepUpOn = ECB_No;
	GetMesh()->SetCollisionResponseToChannel(ECC_Camera, ECR_Ignore);

	Health = CreateDefaultSubobject<UDevourHealthComponent>(TEXT("Health"));
	Health->MaxHealth = 50.0f;
	Melee = CreateDefaultSubobject<UDevourMeleeComponent>(TEXT("Melee"));
	HitFeedback = CreateDefaultSubobject<UDevourHitFeedbackComponent>(TEXT("HitFeedback"));
	AnimDriver = CreateDefaultSubobject<UDevourEnemyAnimComponent>(TEXT("AnimDriver"));

	// a flattened sphere in front of the enemy, hidden until the class profile makes it a bulwark
	GuardShield = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("GuardShield"));
	GuardShield->SetupAttachment(GetCapsuleComponent());
	GuardShield->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	GuardShield->SetGenerateOverlapEvents(false);
	GuardShield->SetCanEverAffectNavigation(false);
	GuardShield->SetCastShadow(false);
	GuardShield->SetRelativeLocation(FVector(85.0f, 0.0f, 0.0f));
	GuardShield->SetRelativeScale3D(FVector(0.12f, 1.9f, 1.9f));
	GuardShield->SetHiddenInGame(true);
	static ConstructorHelpers::FObjectFinder<UStaticMesh> SphereFinder(TEXT("/Engine/BasicShapes/Sphere.Sphere"));
	if (SphereFinder.Succeeded())
	{
		GuardShield->SetStaticMesh(SphereFinder.Object);
	}

	GetCharacterMovement()->bOrientRotationToMovement = true;
	GetCharacterMovement()->MaxWalkSpeed = 350.0f;

	// placeholder swing numbers, slow windup so it reads as a telegraph
	Melee->Attack.Damage = 10.0f;
	Melee->Attack.WindupTime = 0.7f;
	Melee->Attack.RecoveryTime = 0.8f;

	AIControllerClass = ADevourEnemyAIController::StaticClass();
	AutoPossessAI = EAutoPossessAI::PlacedInWorldOrSpawned;

	// placeholder look so a fresh enemy isn't invisible, bp children override
	static ConstructorHelpers::FObjectFinder<USkeletalMesh> MeshFinder(TEXT("/Game/Characters/Mannequins/Meshes/SKM_Quinn_Simple"));
	static ConstructorHelpers::FClassFinder<UAnimInstance> AnimFinder(TEXT("/Game/Characters/Mannequins/Anims/Unarmed/ABP_Unarmed"));
	static ConstructorHelpers::FObjectFinder<UAnimMontage> LightFinder(TEXT("/Game/Devour/Animations/AM_HitReact_Light"));
	static ConstructorHelpers::FObjectFinder<UAnimMontage> HeavyFinder(TEXT("/Game/Devour/Animations/AM_HitReact_Heavy"));
	HitReactLight = LightFinder.Succeeded() ? LightFinder.Object : nullptr;
	HitReactHeavy = HeavyFinder.Succeeded() ? HeavyFinder.Object : nullptr;

	USkeletalMeshComponent* MeshComp = GetMesh();
	MeshComp->SetRelativeLocation(FVector(0.0f, 0.0f, -96.0f));
	MeshComp->SetRelativeRotation(FRotator(0.0f, -90.0f, 0.0f));
	if (MeshFinder.Succeeded())
	{
		MeshComp->SetSkeletalMesh(MeshFinder.Object);
	}
	if (AnimFinder.Succeeded())
	{
		MeshComp->SetAnimationMode(EAnimationMode::AnimationBlueprint);
		MeshComp->SetAnimInstanceClass(AnimFinder.Class);
	}
}

void ADevourEnemy::ConfigureWaveEnemy(EDevourEnemyTier InTier, EDevourForm InForm, EDevourAberration InAberration)
{
	Tier = InTier;
	GrantedForm = InForm;
	GrantedAberration = InAberration;
	// before finish spawning, so a wave row's own max health can still override the class number
	ApplyClassProfile();
}

void ADevourEnemy::ApplyClassProfile()
{
	if (bProfileApplied)
	{
		return;
	}
	bProfileApplied = true;
	// dummies keep their hand tuned numbers
	if (!bApplyClassProfile || bPassive)
	{
		return;
	}

	const FDevourEnemyClassProfile& Profile = FDevourEnemyClassProfile::ForClass(GrantedForm);
	const bool bElite = Tier == EDevourEnemyTier::Elite;
	const float Size = bElite ? EliteScale : 1.0f;

	Health->MaxHealth *= Profile.Health * (bElite ? EliteHealthMultiplier : 1.0f);
	GetCharacterMovement()->MaxWalkSpeed *= Profile.Speed * (bElite ? EliteSpeedMultiplier : 1.0f);

	FDevourMeleeAttack& Attack = Melee->Attack;
	Attack.Damage *= Profile.Damage * (bElite ? EliteDamageMultiplier : 1.0f);
	Attack.Range *= Profile.Range * Size;
	Attack.Radius *= Profile.Radius * Size;
	Attack.WindupTime *= Profile.Windup;
	Attack.RecoveryTime *= Profile.Recovery;
	// absolute, and 0 for every class but bulwark. the placeholder 600 that used to sit on enemies is gone
	Attack.KnockbackImpulse = Profile.Knockback;

	if (Size != 1.0f)
	{
		SetActorScale3D(GetActorScale3D() * Size);
	}

	// regulars attack as often as their recovery allows, elites on a fixed interval
	bPacedAuto = bElite;
	if (bElite)
	{
		EliteAutoInterval /= Profile.EliteAttackSpeed;
		Attack.RecoveryTime /= Profile.EliteAttackSpeed;
	}
	bGuard = Profile.bGuard;
	// the lunge is the beast's gap-closing aberration, so like the special swing it is elite only
	bLunge = bElite && Profile.bLunge;
	// aberrations are an elite thing, the regular profile never carries one
	bHasSpecial = bElite && Profile.Special.bEnabled;
	SpecialSwing = bHasSpecial ? Profile.Special : FDevourSpecialSwing();
}

void ADevourEnemy::BeginPlay()
{
	// placed enemies never went through the wave spawn. health reads its max in its own begin play, so this goes first
	ApplyClassProfile();

	Super::BeginPlay();

	// only the capsule shrinks, the mesh keeps its size. it takes hits too if it has a physics asset.
	// done here because a wave spawn's final scale isn't known until it has finished spawning
	if (bApplyClassProfile && !bPassive)
	{
		UCapsuleComponent* Body = GetCapsuleComponent();
		const float Scale = Body->GetComponentScale().GetAbsMax();
		const float OldHalfHeight = Body->GetUnscaledCapsuleHalfHeight();
		const float HalfHeight = FMath::Min(OldHalfHeight, MaxBodyHalfHeight / Scale);
		Body->SetCapsuleSize(NavAgentRadius / Scale, HalfHeight);
		// the mesh hangs from the capsule's middle, keep its feet on the floor
		GetMesh()->AddRelativeLocation(FVector(0.0f, 0.0f, OldHalfHeight - HalfHeight));
		CacheInitialMeshOffset(GetMesh()->GetRelativeLocation(), GetMesh()->GetRelativeRotation());
	}

	if (bGuard)
	{
		Health->DamageModifier.BindUObject(this, &ADevourEnemy::ModifyIncomingDamage);

		// the shield. an instance of the amber material so Fade and Flash can be driven from the tick, the pulse is in the material
		UMaterialInterface* ShieldBase = LoadObject<UMaterialInterface>(nullptr, TEXT("/Game/Devour/Materials/M_DevourGuardShield"));
		if (ShieldBase && GuardShield)
		{
			ShieldMaterial = UMaterialInstanceDynamic::Create(ShieldBase, this);
			ShieldMaterial->SetScalarParameterValue(TEXT("Fade"), 0.0f);
			GuardShield->SetMaterial(0, ShieldMaterial);
			SetActorTickEnabled(true);
		}
	}

	Health->OnHealthChanged.AddDynamic(this, &ADevourEnemy::HandleHealthChanged);
	Health->OnDeath.AddDynamic(this, &ADevourEnemy::HandleDeath);
	Melee->OnAttackStarted.AddDynamic(this, &ADevourEnemy::HandleAttackStarted);
	Melee->OnSwingResolved.AddDynamic(this, &ADevourEnemy::HandleSwingEnded);
	Melee->OnAttackCancelled.AddDynamic(this, &ADevourEnemy::HandleAttackCancelled);

	AnimDriver->Init(AnimSet);
}

void ADevourEnemy::HandleAttackStarted()
{
	UWorld* World = GetWorld();
	if (bPassive || !World)
	{
		return;
	}

	// the active swing, so special swings telegraph their own size
	const FDevourMeleeAttack& Swing = Melee->GetActiveAttack();
	const float Windup = Swing.WindupTime;
	AnimDriver->PlayAttack(Windup + Swing.RecoveryTime);
	if (bShowTelegraph && Windup > 0.0f)
	{
		ClearTelegraph();
		// marker sits where the hit sphere will, flat on the floor. ai already turned us toward the target
		const FVector Center = GetActorLocation() + GetActorForwardVector() * Swing.Range;
		const float GroundZ = GetActorLocation().Z - GetCapsuleComponent()->GetScaledCapsuleHalfHeight() + 3.0f;
		FActorSpawnParameters Params;
		Params.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
		if (ADevourGroundMarker* Marker = World->SpawnActor<ADevourGroundMarker>(FVector(Center.X, Center.Y, GroundZ), FRotator::ZeroRotator, Params))
		{
			Marker->Setup(EDevourMarkerShape::Disc, FVector2D(Swing.Radius * 2.0f, 0.0f), TelegraphStartColor, TelegraphEndColor, Windup);
			Telegraph = Marker;
		}
	}
	OnTelegraphStarted(Windup);
}

void ADevourEnemy::HandleSwingEnded(int32 HitCount, bool bAberration)
{
	ClearTelegraph();
}

void ADevourEnemy::HandleAttackCancelled()
{
	ClearTelegraph();
}

bool ADevourEnemy::IsLunging() const
{
	const UWorld* World = GetWorld();
	return World && World->GetTimeSeconds() < LungeEndTime;
}

float ADevourEnemy::GetLungeCooldown() const
{
	return LungeCooldownTime * (Tier == EDevourEnemyTier::Elite ? EliteLungeCooldownMultiplier : 1.0f);
}

void ADevourEnemy::StartLunge(AActor* Target)
{
	UWorld* World = GetWorld();
	if (!Target || !World || Health->IsDead())
	{
		return;
	}

	LungeTarget = Target;
	LungeEndTime = World->GetTimeSeconds() + LungeWindup + LungeDuration;
	GetCharacterMovement()->StopMovementImmediately();

	FVector To = Target->GetActorLocation() - GetActorLocation();
	To.Z = 0.0f;
	const float Dist = To.Size();
	const float Yaw = To.Rotation().Yaw;
	SetActorRotation(FRotator(0.0f, Yaw, 0.0f));

	// lane on the floor so the dash can be read and sidestepped
	if (bShowTelegraph)
	{
		ClearTelegraph();
		const float Length = FMath::Min(Dist, LungeMaxRange);
		const FVector Center = GetActorLocation() + To.GetSafeNormal() * Length * 0.5f;
		const float GroundZ = GetActorLocation().Z - GetCapsuleComponent()->GetScaledCapsuleHalfHeight() + 3.0f;
		FActorSpawnParameters Params;
		Params.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
		if (ADevourGroundMarker* Marker = World->SpawnActor<ADevourGroundMarker>(FVector(Center.X, Center.Y, GroundZ), FRotator(0.0f, Yaw, 0.0f), Params))
		{
			Marker->Setup(EDevourMarkerShape::Box, FVector2D(Length, 90.0f), TelegraphStartColor, TelegraphEndColor, LungeWindup);
			Telegraph = Marker;
		}
	}
	OnTelegraphStarted(LungeWindup);
	World->GetTimerManager().SetTimer(LungeTimer, this, &ADevourEnemy::DoLungeDash, LungeWindup, false);
}

void ADevourEnemy::DoLungeDash()
{
	ClearTelegraph();
	const AActor* Target = LungeTarget.Get();
	if (!Target || Health->IsDead())
	{
		return;
	}

	// aim at where they are now, the lane was only a warning
	FVector To = Target->GetActorLocation() - GetActorLocation();
	To.Z = 0.0f;
	const float Dist = To.Size();
	const FVector Dir = To.GetSafeNormal();
	// stop inside swing reach so the bite follows straight away
	const float Travel = FMath::Clamp(Dist - Melee->Attack.Range, 0.0f, LungeMaxRange);
	if (Travel < 10.0f)
	{
		return;
	}
	SetActorRotation(FRotator(0.0f, Dir.Rotation().Yaw, 0.0f));

	// root motion so the distance is exact, same trick as the feast dash
	const FVector Start = GetActorLocation();
	TSharedPtr<FRootMotionSource_MoveToForce> Dash = MakeShared<FRootMotionSource_MoveToForce>();
	Dash->InstanceName = TEXT("DevourEnemyLunge");
	Dash->AccumulateMode = ERootMotionAccumulateMode::Override;
	Dash->Priority = 5;
	Dash->StartLocation = Start;
	Dash->TargetLocation = Start + Dir * Travel;
	Dash->Duration = FMath::Max(LungeDuration, 0.05f);
	Dash->bRestrictSpeedToExpected = false;
	Dash->FinishVelocityParams.Mode = ERootMotionFinishVelocityMode::ClampVelocity;
	Dash->FinishVelocityParams.ClampVelocity = 0.0f;
	GetCharacterMovement()->ApplyRootMotionSource(Dash);
}

void ADevourEnemy::CancelLunge()
{
	if (UWorld* World = GetWorld())
	{
		World->GetTimerManager().ClearTimer(LungeTimer);
	}
	LungeEndTime = 0.0;
	ClearTelegraph();
	GetCharacterMovement()->RemoveRootMotionSource(TEXT("DevourEnemyLunge"));
}

bool ADevourEnemy::HasSpecial() const
{
	return Tier == EDevourEnemyTier::Elite && bHasSpecial;
}

float ADevourEnemy::GetSpecialCooldown() const
{
	return SpecialSwing.Cooldown;
}

FDevourMeleeAttack ADevourEnemy::BuildSpecialAttack() const
{
	// built off the final numbers, so bp tuning and the elite boost carry into it
	FDevourMeleeAttack Swing = Melee->Attack;
	Swing.Damage *= SpecialSwing.Damage;
	Swing.Radius *= SpecialSwing.Radius;
	if (SpecialSwing.Range >= 0.0f)
	{
		Swing.Range = SpecialSwing.Range * GetActorScale3D().X;
	}
	Swing.WindupTime = FMath::Max(Swing.WindupTime * SpecialSwing.Windup, MinTelegraphTime);
	Swing.KnockbackImpulse *= SpecialSwing.Knockback;
	// once it starts charging the volume is fixed where the telegraph showed it
	Swing.bCommitAim = true;
	return Swing;
}

FDevourMeleeAttack ADevourEnemy::BuildAutoAttack() const
{
	FDevourMeleeAttack Swing = Melee->Attack;
	Swing.WindupTime = FMath::Max(Swing.WindupTime, MinTelegraphTime);
	Swing.bCommitAim = true;
	return Swing;
}

float ADevourEnemy::GetAutoReach() const
{
	// sphere sits Range out front with Radius, half the radius leaves margin so swings connect
	return Melee->Attack.Range + Melee->Attack.Radius * 0.5f;
}

float ADevourEnemy::GetSpecialReach() const
{
	if (!HasSpecial())
	{
		return 0.0f;
	}
	const FDevourMeleeAttack Swing = BuildSpecialAttack();
	return Swing.Range + Swing.Radius * 0.5f;
}

bool ADevourEnemy::IsGuardUp() const
{
	// ready only when alive and the last block's cooldown is over. it still only matters from the front
	return bGuard && !Health->IsDead() && GetBlockCooldownRemaining() <= 0.0f;
}

void ADevourEnemy::Tick(float DeltaSeconds)
{
	Super::Tick(DeltaSeconds);
	if (!bGuard || !ShieldMaterial || !GuardShield)
	{
		return;
	}

	// shown while a block is ready. through the cooldown it is gone, then it flickers back to half strength over the last
	// half second so the player can see the window closing
	constexpr float WarnTime = 0.5f;
	const float Cooldown = GetBlockCooldownRemaining();
	float Target = 1.0f;
	if (Health->IsDead())
	{
		Target = 0.0f;
	}
	else if (Cooldown > 0.0f)
	{
		Target = Cooldown < WarnTime ? 0.5f * (1.0f - Cooldown / WarnTime) : 0.0f;
	}
	ShieldFade = FMath::FInterpTo(ShieldFade, Target, DeltaSeconds, Target > ShieldFade ? 7.0f : 16.0f);
	ShieldFlash = FMath::Max(0.0f, ShieldFlash - DeltaSeconds * 4.0f);

	ShieldMaterial->SetScalarParameterValue(TEXT("Fade"), ShieldFade);
	ShieldMaterial->SetScalarParameterValue(TEXT("Flash"), ShieldFlash);
	GuardShield->SetHiddenInGame(ShieldFade < 0.01f && ShieldFlash <= 0.0f);
}

float ADevourEnemy::GetBlockCooldownRemaining() const
{
	const UWorld* World = GetWorld();
	return World ? FMath::Max(0.0f, static_cast<float>(BlockReadyTime - World->GetTimeSeconds())) : 0.0f;
}

float ADevourEnemy::ModifyIncomingDamage(float Damage, AActor* Causer)
{
	if (!Causer || !IsGuardUp())
	{
		return Damage;
	}

	// only the front is covered, a flank or rear hit goes straight through
	const FVector ToCauser = (Causer->GetActorLocation() - GetActorLocation()).GetSafeNormal2D();
	const float Facing = FVector::DotProduct(GetActorForwardVector().GetSafeNormal2D(), ToCauser);
	if (Facing < FMath::Cos(FMath::DegreesToRadians(GuardArc * 0.5f)))
	{
		return Damage;
	}

	// this block is spent. the guard is down until the cooldown ends, so the next hit goes straight through
	ShieldFlash = 1.0f;
	if (const UWorld* World = GetWorld())
	{
		BlockReadyTime = World->GetTimeSeconds() + BlockCooldown;
	}
	if (!Melee->IsAttacking())
	{
		AnimDriver->PlayBlock();
	}
	OnGuardBlocked(Damage);
	return 0.0f;
}

void ADevourEnemy::ClearTelegraph()
{
	if (Telegraph.IsValid())
	{
		Telegraph->Destroy();
	}
	Telegraph.Reset();
}

void ADevourEnemy::HandleHealthChanged(UDevourHealthComponent* HealthComp, float NewHealth, float Delta)
{
	if (Delta < 0.0f)
	{
		// death handler takes over for the killing blow
		// the flinch is cosmetic: it never stops movement or a swing, and it is skipped while the enemy is mid action
		// so it can't overwrite a wind-up pose either
		if (NewHealth > 0.0f && !Melee->IsAttacking() && !IsLunging())
		{
			const bool bHeavy = -Delta >= HealthComp->MaxHealth * HeavyHitFraction;
			if (AnimDriver->IsActive())
			{
				AnimDriver->PlayHit(bHeavy);
			}
			else if (UAnimMontage* Reaction = bHeavy ? HitReactHeavy : HitReactLight)
			{
				PlayAnimMontage(Reaction);
			}
		}
		OnDamaged(NewHealth, Delta);
	}
}

bool ADevourEnemy::Devour(AActor* Eater)
{
	if (!bDevourable || !Eater)
	{
		return false;
	}
	bDevourable = false;

	// forms unlock from clearing waves, devouring grants the aberration, switches to it and ranks it up
	if (UDevourAberrationComponent* Aberrations = Eater->FindComponentByClass<UDevourAberrationComponent>())
	{
		if (GrantedAberration != EDevourAberration::None)
		{
			Aberrations->UnlockAberration(GrantedAberration);
			Aberrations->Equip(GrantedAberration);
		}
	}
	if (UDevourProgressionComponent* Progression = Eater->FindComponentByClass<UDevourProgressionComponent>())
	{
		Progression->RankUp(GrantedAberration);
	}

	Destroy();
	return true;
}

bool ADevourEnemy::Skip()
{
	if (!bDevourable)
	{
		return false;
	}
	// no aberration touched here, the locked power stays whatever the last devour gave
	bDevourable = false;
	Destroy();
	return true;
}

void ADevourEnemy::HandleDeath(UDevourHealthComponent* HealthComp, AActor* Killer)
{
	OnKilled(Killer);
	ClearTelegraph();
	CancelLunge();

	// every kill adds to the killer's flat health and damage. ranks only come from devouring
	if (Killer)
	{
		if (UDevourProgressionComponent* Progression = Killer->FindComponentByClass<UDevourProgressionComponent>())
		{
			Progression->RegisterKill();
		}
	}

	if (ADevourEnemyAIController* AI = Cast<ADevourEnemyAIController>(GetController()))
	{
		AI->NotifyDied();
	}
	DetachFromControllerPendingDestroy();

	// corpse shouldn't block the player
	GetCharacterMovement()->DisableMovement();
	GetCapsuleComponent()->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	// a death clip means the body stays on the capsule and plays it, otherwise it goes ragdoll
	if (!AnimDriver->PlayDeath())
	{
		GetMesh()->SetCollisionProfileName(TEXT("Ragdoll"));
		// the profile resets responses, and a ragdoll next to the player makes the camera arm slam in
		GetMesh()->SetCollisionResponseToChannel(ECC_Camera, ECR_Ignore);
		GetMesh()->SetSimulatePhysics(true);
	}
	else
	{
		GetMesh()->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	}

	// regular corpses are just cleanup, only elites can be devoured
	const bool bElite = Tier == EDevourEnemyTier::Elite;
	bDevourable = bElite;
	// a gate corpse has to wait however long the player takes
	if (!RequiresDevourToAdvance())
	{
		SetLifeSpan(bElite ? EliteCorpseLifetime : CorpseLifetime);
	}
}
