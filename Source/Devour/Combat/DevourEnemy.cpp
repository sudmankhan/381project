#include "DevourEnemy.h"
#include "DevourHealthComponent.h"
#include "DevourMeleeComponent.h"
#include "DevourHitFeedbackComponent.h"
#include "DevourEnemyAIController.h"
#include "DevourGroundMarker.h"
#include "DevourProgressionComponent.h"
#include "Components/CapsuleComponent.h"
#include "Components/SkeletalMeshComponent.h"
#include "Animation/AnimMontage.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "UObject/ConstructorHelpers.h"

ADevourEnemy::ADevourEnemy()
{
	PrimaryActorTick.bCanEverTick = false;

	GetCapsuleComponent()->InitCapsuleSize(42.0f, 96.0f);
	GetCapsuleComponent()->SetCollisionResponseToChannel(ECC_Camera, ECR_Ignore);
	GetMesh()->SetCollisionResponseToChannel(ECC_Camera, ECR_Ignore);

	Health = CreateDefaultSubobject<UDevourHealthComponent>(TEXT("Health"));
	Health->MaxHealth = 50.0f;
	Melee = CreateDefaultSubobject<UDevourMeleeComponent>(TEXT("Melee"));
	HitFeedback = CreateDefaultSubobject<UDevourHitFeedbackComponent>(TEXT("HitFeedback"));

	GetCharacterMovement()->bOrientRotationToMovement = true;
	GetCharacterMovement()->MaxWalkSpeed = 350.0f;

	// placeholder swing numbers, slow windup so it reads as a telegraph
	Melee->Attack.Damage = 10.0f;
	Melee->Attack.WindupTime = 0.5f;
	Melee->Attack.RecoveryTime = 0.6f;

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
}

void ADevourEnemy::BeginPlay()
{
	Super::BeginPlay();

	Health->OnHealthChanged.AddDynamic(this, &ADevourEnemy::HandleHealthChanged);
	Health->OnDeath.AddDynamic(this, &ADevourEnemy::HandleDeath);
	Melee->OnAttackStarted.AddDynamic(this, &ADevourEnemy::HandleAttackStarted);
	Melee->OnSwingResolved.AddDynamic(this, &ADevourEnemy::HandleSwingEnded);
	Melee->OnAttackCancelled.AddDynamic(this, &ADevourEnemy::HandleAttackCancelled);
}

void ADevourEnemy::HandleAttackStarted()
{
	UWorld* World = GetWorld();
	if (bPassive || !World)
	{
		return;
	}

	const float Windup = Melee->Attack.WindupTime;
	if (bShowTelegraph && Windup > 0.0f)
	{
		ClearTelegraph();
		// marker sits where the hit sphere will, flat on the floor. ai already turned us toward the target
		const FVector Center = GetActorLocation() + GetActorForwardVector() * Melee->Attack.Range;
		const float GroundZ = GetActorLocation().Z - GetCapsuleComponent()->GetScaledCapsuleHalfHeight() + 3.0f;
		FActorSpawnParameters Params;
		Params.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
		if (ADevourGroundMarker* Marker = World->SpawnActor<ADevourGroundMarker>(FVector(Center.X, Center.Y, GroundZ), FRotator::ZeroRotator, Params))
		{
			Marker->Setup(EDevourMarkerShape::Disc, FVector2D(Melee->Attack.Radius * 2.0f, 0.0f), TelegraphStartColor, TelegraphEndColor, Windup);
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
		if (NewHealth > 0.0f)
		{
			const bool bHeavy = -Delta >= HealthComp->MaxHealth * HeavyHitFraction;
			if (UAnimMontage* Reaction = bHeavy ? HitReactHeavy : HitReactLight)
			{
				// ask first, the ai cancels a swing before the react anim takes over
				const float ReactTime = Reaction->GetPlayLength() > 0.0f ? Reaction->GetPlayLength() : 0.3f;
				ADevourEnemyAIController* AI = Cast<ADevourEnemyAIController>(GetController());
				if (!AI || AI->NotifyStaggered(ReactTime, bHeavy))
				{
					PlayAnimMontage(Reaction);
				}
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

	if (UDevourFormComponent* Forms = Eater->FindComponentByClass<UDevourFormComponent>())
	{
		// base means "no form", don't wipe what the player has on
		if (GrantedForm != EDevourForm::Base)
		{
			Forms->SetForm(GrantedForm);
		}
	}
	if (UDevourAberrationComponent* Aberrations = Eater->FindComponentByClass<UDevourAberrationComponent>())
	{
		if (GrantedAberration != EDevourAberration::None)
		{
			Aberrations->Equip(GrantedAberration);
		}
	}

	Destroy();
	return true;
}

void ADevourEnemy::HandleDeath(UDevourHealthComponent* HealthComp, AActor* Killer)
{
	OnKilled(Killer);
	ClearTelegraph();

	// class kills grow the killer's matching aberration
	if (Killer)
	{
		if (UDevourProgressionComponent* Progression = Killer->FindComponentByClass<UDevourProgressionComponent>())
		{
			Progression->RegisterKill(GrantedForm, Tier == EDevourEnemyTier::Elite);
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
	GetMesh()->SetCollisionProfileName(TEXT("Ragdoll"));
	// the profile resets responses, and a ragdoll next to the player makes the camera arm slam in
	GetMesh()->SetCollisionResponseToChannel(ECC_Camera, ECR_Ignore);
	GetMesh()->SetSimulatePhysics(true);

	// regular corpses are just cleanup, only elites can be devoured
	const bool bElite = Tier == EDevourEnemyTier::Elite;
	bDevourable = bElite;
	// a gate corpse has to wait however long the player takes
	if (!RequiresDevourToAdvance())
	{
		SetLifeSpan(bElite ? EliteCorpseLifetime : CorpseLifetime);
	}
}
