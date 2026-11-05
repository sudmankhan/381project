#include "DevourEnemy.h"
#include "DevourHealthComponent.h"
#include "DevourMeleeComponent.h"
#include "Components/CapsuleComponent.h"
#include "Components/SkeletalMeshComponent.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "UObject/ConstructorHelpers.h"

ADevourEnemy::ADevourEnemy()
{
	PrimaryActorTick.bCanEverTick = false;

	GetCapsuleComponent()->InitCapsuleSize(42.0f, 96.0f);

	Health = CreateDefaultSubobject<UDevourHealthComponent>(TEXT("Health"));
	Health->MaxHealth = 50.0f;
	Melee = CreateDefaultSubobject<UDevourMeleeComponent>(TEXT("Melee"));

	GetCharacterMovement()->bOrientRotationToMovement = true;
	GetCharacterMovement()->MaxWalkSpeed = 350.0f;

	// placeholder look so a fresh enemy isn't invisible, bp children override
	static ConstructorHelpers::FObjectFinder<USkeletalMesh> MeshFinder(TEXT("/Game/Characters/Mannequins/Meshes/SKM_Quinn_Simple"));
	static ConstructorHelpers::FClassFinder<UAnimInstance> AnimFinder(TEXT("/Game/Characters/Mannequins/Anims/Unarmed/ABP_Unarmed"));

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

void ADevourEnemy::BeginPlay()
{
	Super::BeginPlay();

	Health->OnHealthChanged.AddDynamic(this, &ADevourEnemy::HandleHealthChanged);
	Health->OnDeath.AddDynamic(this, &ADevourEnemy::HandleDeath);
}

void ADevourEnemy::HandleHealthChanged(UDevourHealthComponent* HealthComp, float NewHealth, float Delta)
{
	if (Delta < 0.0f)
	{
		OnDamaged(NewHealth, Delta);
	}
}

void ADevourEnemy::HandleDeath(UDevourHealthComponent* HealthComp, AActor* Killer)
{
	OnKilled(Killer);

	// corpse shouldn't block the player
	GetCharacterMovement()->DisableMovement();
	GetCapsuleComponent()->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	GetMesh()->SetCollisionProfileName(TEXT("Ragdoll"));
	GetMesh()->SetSimulatePhysics(true);

	SetLifeSpan(CorpseLifetime);
}
