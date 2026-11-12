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
	//                                             name       cooldown duration
	Aberrations.Add(EDevourForm::Executioner, MakeAberration(TEXT("Cleave"),   20.f, 0.f));
	Aberrations.Add(EDevourForm::Beast,       MakeAberration(TEXT("Feast"),    25.f, 6.f));
	Aberrations.Add(EDevourForm::Mauler,      MakeAberration(TEXT("Quake"),    30.f, 0.f));
	Aberrations.Add(EDevourForm::Bulwark,     MakeAberration(TEXT("Carapace"), 15.f, 3.f));
}

EDevourForm UDevourAberrationComponent::GetCurrentForm() const
{
	const AActor* Owner = GetOwner();
	const UDevourFormComponent* Forms = Owner ? Owner->FindComponentByClass<UDevourFormComponent>() : nullptr;
	return Forms ? Forms->GetForm() : EDevourForm::Base;
}

const FDevourAberrationData* UDevourAberrationComponent::GetCurrentData() const
{
	return Aberrations.Find(GetCurrentForm());
}

float UDevourAberrationComponent::GetCooldownRemaining(EDevourForm Form) const
{
	const UWorld* World = GetWorld();
	const double* Ready = ReadyTime.Find(Form);
	if (!World || !Ready)
	{
		return 0.0f;
	}
	return FMath::Max(0.0f, static_cast<float>(*Ready - World->GetTimeSeconds()));
}

bool UDevourAberrationComponent::TryActivate()
{
	AActor* Owner = GetOwner();
	UWorld* World = GetWorld();
	if (!Owner || !World || bActive)
	{
		return false;
	}

	const EDevourForm Form = GetCurrentForm();
	const FDevourAberrationData* Data = Aberrations.Find(Form);
	if (!Data || !IsUnlocked(Form) || GetCooldownRemaining(Form) > 0.0f)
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
	switch (Form)
	{
	case EDevourForm::Executioner:
		if (!DoCleave())
		{
			return false;
		}
		break;
	default:
		break;
	}

	ReadyTime.Add(Form, World->GetTimeSeconds() + Data->Cooldown);

	if (Data->Duration > 0.0f)
	{
		bActive = true;
		ActiveForm = Form;
		World->GetTimerManager().SetTimer(ActiveTimer, this, &UDevourAberrationComponent::EndActive, Data->Duration, false);
	}

	OnActivated.Broadcast(Form);
	return true;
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
	OnEnded.Broadcast(ActiveForm);
}

void UDevourAberrationComponent::Unlock(EDevourForm Form)
{
	if (Aberrations.Contains(Form))
	{
		Unlocked.Add(Form);
	}
}

void UDevourAberrationComponent::UnlockAll()
{
	for (const TPair<EDevourForm, FDevourAberrationData>& Pair : Aberrations)
	{
		Unlocked.Add(Pair.Key);
	}
}

void UDevourAberrationComponent::EndPlay(const EEndPlayReason::Type EndPlayReason)
{
	if (UWorld* World = GetWorld())
	{
		World->GetTimerManager().ClearTimer(ActiveTimer);
	}
	Super::EndPlay(EndPlayReason);
}
