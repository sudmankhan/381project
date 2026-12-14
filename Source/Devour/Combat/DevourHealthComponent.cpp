#include "DevourHealthComponent.h"
#include "GameFramework/Actor.h"

UDevourHealthComponent::UDevourHealthComponent()
{
	PrimaryComponentTick.bCanEverTick = false;
}

void UDevourHealthComponent::BeginPlay()
{
	Super::BeginPlay();

	Health = MaxHealth;
	bIsDead = false;

	if (AActor* Owner = GetOwner())
	{
		Owner->OnTakeAnyDamage.AddDynamic(this, &UDevourHealthComponent::HandleTakeAnyDamage);
	}
}

void UDevourHealthComponent::HandleTakeAnyDamage(AActor* DamagedActor, float Damage, const UDamageType* DamageType, AController* InstigatedBy, AActor* DamageCauser)
{
	const bool bUndodgeable = DamageType && DamageType->IsA<UDevourUndodgeableDamage>();
	if (bIsDead || (bInvulnerable && !bUndodgeable) || Damage <= 0.0f)
	{
		return;
	}

	if (DamageModifier.IsBound())
	{
		Damage = DamageModifier.Execute(Damage, DamageCauser);
		if (Damage <= 0.0f)
		{
			return;
		}
	}

	Damage *= FormDamageTakenMultiplier;

	const float OldHealth = Health;
	Health = FMath::Clamp(Health - Damage, 0.0f, MaxHealth);
	OnHealthChanged.Broadcast(this, Health, Health - OldHealth);

	if (Health <= 0.0f)
	{
		bIsDead = true;
		OnDeath.Broadcast(this, DamageCauser);
	}
}

void UDevourHealthComponent::AddMaxHealth(float Amount)
{
	if (Amount <= 0.0f)
	{
		return;
	}

	MaxHealth += Amount;
	if (!bIsDead)
	{
		const float OldHealth = Health;
		Health = FMath::Min(Health + Amount, MaxHealth);
		OnHealthChanged.Broadcast(this, Health, Health - OldHealth);
	}
}

void UDevourHealthComponent::Heal(float Amount)
{
	if (bIsDead || Amount <= 0.0f)
	{
		return;
	}

	const float OldHealth = Health;
	Health = FMath::Clamp(Health + Amount, 0.0f, MaxHealth);
	if (Health != OldHealth)
	{
		OnHealthChanged.Broadcast(this, Health, Health - OldHealth);
		OnHealed.Broadcast(this, Health, Health - OldHealth);
	}
}
