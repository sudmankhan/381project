#include "DevourFormComponent.h"
#include "GameFramework/Actor.h"

namespace
{
	FDevourFormData MakeForm(const TCHAR* Name, float Damage, float Range, float Radius, float Windup, float Recovery, float Knockback)
	{
		FDevourFormData Data;
		Data.DisplayName = FText::FromString(Name);
		Data.Attack.Damage = Damage;
		Data.Attack.Range = Range;
		Data.Attack.Radius = Radius;
		Data.Attack.WindupTime = Windup;
		Data.Attack.RecoveryTime = Recovery;
		Data.Attack.KnockbackImpulse = Knockback;
		return Data;
	}
}

UDevourFormComponent::UDevourFormComponent()
{
	PrimaryComponentTick.bCanEverTick = false;

	// placeholder numbers, tune in bp
	//                                  name           dmg  range radius windup recov knock
	Forms.Add(EDevourForm::Base,        MakeForm(TEXT("Base"),        10.f, 100.f,  70.f, 0.20f, 0.40f,  300.f));
	// extra reach is cleave's job, keep this normal
	Forms.Add(EDevourForm::Executioner, MakeForm(TEXT("Executioner"), 35.f, 150.f, 100.f, 0.40f, 0.60f,  700.f));
	// no lifesteal here, flat lifesteal lives in feast
	Forms.Add(EDevourForm::Beast,       MakeForm(TEXT("Beast"),       12.f, 100.f,  80.f, 0.10f, 0.15f,  200.f));
	Forms.Add(EDevourForm::Mauler,      MakeForm(TEXT("Mauler"),      55.f, 130.f, 130.f, 0.60f, 0.80f, 1100.f));
	Forms.Add(EDevourForm::Bulwark,     MakeForm(TEXT("Bulwark"),     18.f,  90.f, 110.f, 0.25f, 0.50f, 1400.f));
}

void UDevourFormComponent::BeginPlay()
{
	Super::BeginPlay();
	ApplyCurrentForm();
}

bool UDevourFormComponent::SetForm(EDevourForm NewForm)
{
	if (NewForm == CurrentForm)
	{
		return false;
	}

	if (const AActor* Owner = GetOwner())
	{
		if (const UDevourMeleeComponent* Melee = Owner->FindComponentByClass<UDevourMeleeComponent>(); Melee && Melee->IsAttacking())
		{
			return false;
		}
	}

	CurrentForm = NewForm;
	ApplyCurrentForm();
	OnFormChanged.Broadcast(CurrentForm);
	return true;
}

void UDevourFormComponent::ApplyCurrentForm()
{
	const AActor* Owner = GetOwner();
	UDevourMeleeComponent* Melee = Owner ? Owner->FindComponentByClass<UDevourMeleeComponent>() : nullptr;
	const FDevourFormData* Data = Forms.Find(CurrentForm);
	if (Melee && Data)
	{
		Melee->Attack = Data->Attack;
	}
}
