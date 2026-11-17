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
		Scores = GI->ClassScores;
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
		GI->ClassScores = Scores;
		GI->TotalKills = TotalKills;
	}
}

int32 UDevourProgressionComponent::GetNextRankScore(EDevourForm EnemyClass) const
{
	const int32 Rank = GetRank(EnemyClass);
	return RankScores.IsValidIndex(Rank) ? RankScores[Rank] : -1;
}

int32 UDevourProgressionComponent::GetScore(EDevourForm EnemyClass) const
{
	const int32* Score = Scores.Find(EnemyClass);
	return Score ? *Score : 0;
}

int32 UDevourProgressionComponent::GetRank(EDevourForm EnemyClass) const
{
	const int32 Score = GetScore(EnemyClass);
	int32 Rank = 0;
	for (const int32 Needed : RankScores)
	{
		if (Score >= Needed)
		{
			++Rank;
		}
	}
	return Rank;
}

int32 UDevourProgressionComponent::GetRankForAberration(EDevourAberration Aberration) const
{
	return GetRank(ClassForAberration(Aberration));
}

void UDevourProgressionComponent::RegisterKill(EDevourForm EnemyClass, bool bElite)
{
	// flat growth first, it doesn't care about class
	++TotalKills;
	if (const AActor* Owner = GetOwner())
	{
		if (UDevourHealthComponent* Health = Owner->FindComponentByClass<UDevourHealthComponent>())
		{
			Health->AddMaxHealth(MaxHealthPerKill);
		}
		if (UDevourMeleeComponent* Melee = Owner->FindComponentByClass<UDevourMeleeComponent>())
		{
			Melee->SetFlatDamageBonus(GetBonusDamage());
		}
	}

	if (AberrationForClass(EnemyClass) == EDevourAberration::None)
	{
		Save();
		return;
	}

	const int32 OldRank = GetRank(EnemyClass);
	Scores.FindOrAdd(EnemyClass) += bElite ? EliteKillPoints : RegularKillPoints;
	Save();

	const int32 NewRank = GetRank(EnemyClass);
	if (NewRank > OldRank)
	{
		OnRankUp.Broadcast(EnemyClass, NewRank);
		if (GEngine)
		{
			const UEnum* Enum = StaticEnum<EDevourAberration>();
			const FString Name = Enum ? Enum->GetNameStringByValue(static_cast<int64>(AberrationForClass(EnemyClass))) : TEXT("?");
			GEngine->AddOnScreenDebugMessage(-1, 4.0f, FColor::Green, FString::Printf(TEXT("%s rank %d"), *Name, NewRank));
		}
	}
}
