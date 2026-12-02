#include "DevourProgressionComponent.h"
#include "DevourHealthComponent.h"
#include "DevourMeleeComponent.h"
#include "Core/DevourGameInstance.h"
#include "Engine/World.h"
#include "Engine/Engine.h"

UDevourProgressionComponent::UDevourProgressionComponent()
{
	PrimaryComponentTick.bCanEverTick = false;
}

EDevourForm UDevourProgressionComponent::ClassForAberration(EDevourAberration Aberration)
{
	switch (Aberration)
	{
	case EDevourAberration::Cleave:   return EDevourForm::Executioner;
	case EDevourAberration::Feast:    return EDevourForm::Beast;
	case EDevourAberration::Quake:    return EDevourForm::Mauler;
	case EDevourAberration::Carapace: return EDevourForm::Bulwark;
	default:                          return EDevourForm::Base;
	}
}

EDevourAberration UDevourProgressionComponent::AberrationForClass(EDevourForm EnemyClass)
{
	switch (EnemyClass)
	{
	case EDevourForm::Executioner: return EDevourAberration::Cleave;
	case EDevourForm::Beast:       return EDevourAberration::Feast;
	case EDevourForm::Mauler:      return EDevourAberration::Quake;
	case EDevourForm::Bulwark:     return EDevourAberration::Carapace;
	default:                       return EDevourAberration::None;
	}
}

void UDevourProgressionComponent::BeginPlay()
{
	Super::BeginPlay();

	if (const UDevourGameInstance* GI = Cast<UDevourGameInstance>(GetWorld()->GetGameInstance()))
	{
		Ranks = GI->ClassRanks;
		TotalKills = GI->TotalKills;
	}

	// pawn is rebuilt every level, so reapply what earlier levels earned. health works with either begin play order
	if (const AActor* Owner = GetOwner())
	{
		if (UDevourHealthComponent* Health = Owner->FindComponentByClass<UDevourHealthComponent>())
		{
			Health->AddMaxHealth(GetBonusMaxHealth());
		}
		if (UDevourMeleeComponent* Melee = Owner->FindComponentByClass<UDevourMeleeComponent>())
		{
			Melee->SetFlatDamageBonus(GetBonusDamage());
		}
	}
}

void UDevourProgressionComponent::Save() const
{
	if (UDevourGameInstance* GI = Cast<UDevourGameInstance>(GetWorld()->GetGameInstance()))
	{
		GI->ClassRanks = Ranks;
		GI->TotalKills = TotalKills;
	}
}

int32 UDevourProgressionComponent::GetRank(EDevourForm EnemyClass) const
{
	return FMath::Min(Ranks.FindRef(EnemyClass), MaxRank);
}

int32 UDevourProgressionComponent::GetRankForAberration(EDevourAberration Aberration) const
{
	return GetRank(ClassForAberration(Aberration));
}

void UDevourProgressionComponent::RegisterKill()
{
	++TotalKills;
	if (const AActor* Owner = GetOwner())
	{
		if (UDevourHealthComponent* Health = Owner->FindComponentByClass<UDevourHealthComponent>())
		{
			// past the cap the bonus stops growing
			if (BonusKillCap <= 0 || TotalKills <= BonusKillCap)
			{
				Health->AddMaxHealth(MaxHealthPerKill);
			}
		}
		if (UDevourMeleeComponent* Melee = Owner->FindComponentByClass<UDevourMeleeComponent>())
		{
			Melee->SetFlatDamageBonus(GetBonusDamage());
		}
	}
	Save();
}

bool UDevourProgressionComponent::RankUp(EDevourAberration Aberration)
{
	const EDevourForm EnemyClass = ClassForAberration(Aberration);
	if (EnemyClass == EDevourForm::Base || GetRank(EnemyClass) >= MaxRank)
	{
		return false;
	}
	const int32 NewRank = GetRank(EnemyClass) + 1;
	Ranks.Add(EnemyClass, NewRank);
	Save();
	// hud banner listens to this
	OnRankUp.Broadcast(EnemyClass, NewRank);
	return true;
}
