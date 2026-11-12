#include "DevourAberrationComponent.h"
#include "DevourHealthComponent.h"
#include "DevourMeleeComponent.h"
#include "Engine/World.h"
#include "GameFramework/Controller.h"
#include "GameFramework/Pawn.h"

namespace
{
	FDevourAberrationData MakeAberration(const TCHAR* Name, float Cooldown, float Duration)
	{
		FDevourAberrationData Data;
		Data.DisplayName = FText::FromString(Name);
		Data.Cooldown = Cooldown;
		Data.Duration = Duration;
		return Data;
	}
}

UDevourAberrationComponent::UDevourAberrationComponent()
{
	PrimaryComponentTick.bCanEverTick = false;

	// placeholder cooldowns, long on purpose. tune in bp
	//                                                  name       cooldown duration
	Aberrations.Add(EDevourAberration::Cleave,   MakeAberration(TEXT("Cleave"),   20.f, 5.f));
	Aberrations.Add(EDevourAberration::Feast,    MakeAberration(TEXT("Feast"),    25.f, 6.f));
	Aberrations.Add(EDevourAberration::Quake,    MakeAberration(TEXT("Quake"),    30.f, 0.f));
	Aberrations.Add(EDevourAberration::Carapace, MakeAberration(TEXT("Carapace"), 15.f, 3.f));
}

float UDevourAberrationComponent::GetCooldownRemaining(EDevourAberration Aberration) const
{
	const UWorld* World = GetWorld();
	const double* Ready = ReadyTime.Find(Aberration);
	if (!World || !Ready)
	{
		return 0.0f;
	}
	return FMath::Max(0.0f, static_cast<float>(*Ready - World->GetTimeSeconds()));
}

void UDevourAberrationComponent::Equip(EDevourAberration Aberration)
{
	if (Aberration != EDevourAberration::None && !Aberrations.Contains(Aberration))
	{
		return;
	}

	if (Aberration != Equipped)
	{
		Equipped = Aberration;
		OnEquipped.Broadcast(Equipped);
	}
}

bool UDevourAberrationComponent::TryActivate()
{
	AActor* Owner = GetOwner();
	UWorld* World = GetWorld();
	if (!Owner || !World || bActive)
	{
		return false;
	}

	const FDevourAberrationData* Data = GetEquippedData();
	if (!Data || GetCooldownRemaining(Equipped) > 0.0f)
	{
		return false;
	}

	if (const UDevourHealthComponent* Health = Owner->FindComponentByClass<UDevourHealthComponent>(); Health && Health->IsDead())
	{
		return false;
	}

	// swing and aberration would fight over the same animation slot
	if (const UDevourMeleeComponent* Melee = Owner->FindComponentByClass<UDevourMeleeComponent>(); Melee && Melee->IsAttacking())
	{
		return false;
	}

	// the effect goes first so a swing that can't start doesn't burn the cooldown
	switch (Equipped)
	{
	case EDevourAberration::Cleave:
		if (!DoCleave())
		{
			return false;
		}
		break;
	default:
		break;
	}

	ReadyTime.Add(Equipped, World->GetTimeSeconds() + Data->Cooldown);

	if (Data->Duration > 0.0f)
	{
		bActive = true;
		ActiveAberration = Equipped;
		World->GetTimerManager().SetTimer(ActiveTimer, this, &UDevourAberrationComponent::EndActive, Data->Duration, false);
	}

	ApplyRangeBuff();
	OnActivated.Broadcast(Equipped);
	return true;
}

void UDevourAberrationComponent::ApplyRangeBuff()
{
	const AActor* Owner = GetOwner();
	UDevourMeleeComponent* Melee = Owner ? Owner->FindComponentByClass<UDevourMeleeComponent>() : nullptr;
	if (!Melee)
	{
		return;
	}

	// follows the running aberration, not the equipped form. forms are just the weapon it's applied to
	const bool bBuffed = bActive && ActiveAberration == EDevourAberration::Cleave;
	Melee->SetRangeMultiplier(bBuffed ? Cleave.RangeBuffMultiplier : 1.0f);
}

bool UDevourAberrationComponent::DoCleave()
{
	AActor* Owner = GetOwner();
	UDevourMeleeComponent* Melee = Owner ? Owner->FindComponentByClass<UDevourMeleeComponent>() : nullptr;
	if (!Melee)
	{
		return false;
	}

	FDevourMeleeAttack Swing = Melee->Attack;
	Swing.Damage *= Cleave.DamageMultiplier;
	Swing.Radius *= Cleave.RadiusMultiplier;
	Swing.KnockbackImpulse *= Cleave.KnockbackMultiplier;
	Swing.PlayRate *= Cleave.PlayRateMultiplier;

	// same as a normal swing: hit where the camera points
	if (const APawn* Pawn = Cast<APawn>(Owner); Pawn && Pawn->GetController())
	{
		Owner->SetActorRotation(FRotator(0.0f, Pawn->GetController()->GetControlRotation().Yaw, 0.0f));
	}

	return Melee->TryAttackWith(Swing, true);
}

void UDevourAberrationComponent::EndActive()
{
	bActive = false;
	ApplyRangeBuff();
	OnEnded.Broadcast(ActiveAberration);
}

void UDevourAberrationComponent::EndPlay(const EEndPlayReason::Type EndPlayReason)
{
	if (UWorld* World = GetWorld())
	{
		World->GetTimerManager().ClearTimer(ActiveTimer);
	}
	Super::EndPlay(EndPlayReason);
}
