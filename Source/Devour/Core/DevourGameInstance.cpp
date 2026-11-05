#include "DevourGameInstance.h"
#include "Engine/World.h"
#include "Kismet/GameplayStatics.h"

UDevourGameInstance::UDevourGameInstance()
{
	auto AddLevel = [this](const TCHAR* Name, const TCHAR* Path, bool bUnlocked)
	{
		FDevourLevelInfo Info;
		Info.DisplayName = FText::FromString(Name);
		Info.Level = TSoftObjectPtr<UWorld>(FSoftObjectPath(Path));
		Info.bUnlockedByDefault = bUnlocked;
		Levels.Add(Info);
	};

	// level 1 is the tutorial, the other two are placeholders until we build them
	AddLevel(TEXT("Tutorial"), TEXT("/Game/Maps/Lvl_Tutorial.Lvl_Tutorial"), true);
	AddLevel(TEXT("Level 2"), TEXT("/Game/Maps/Lvl_Level2.Lvl_Level2"), false);
	AddLevel(TEXT("Level 3"), TEXT("/Game/Maps/Lvl_Level3.Lvl_Level3"), false);
}

bool UDevourGameInstance::IsLevelUnlocked(int32 Index) const
{
	if (!Levels.IsValidIndex(Index))
	{
		return false;
	}
	const FDevourLevelInfo& Info = Levels[Index];
	return Info.bUnlockedByDefault || UnlockedLevels.Contains(FName(*Info.Level.GetLongPackageName()));
}

void UDevourGameInstance::UnlockLevel(int32 Index)
{
	if (!Levels.IsValidIndex(Index) || IsLevelUnlocked(Index))
	{
		return;
	}
	UnlockedLevels.Add(FName(*Levels[Index].Level.GetLongPackageName()));
	OnUnlocksChanged.Broadcast();
}

bool UDevourGameInstance::UnlockNextLevel()
{
	for (int32 i = 0; i < Levels.Num(); ++i)
	{
		if (!IsLevelUnlocked(i))
		{
			UnlockLevel(i);
			return true;
		}
	}
	return false;
}

bool UDevourGameInstance::OpenLevelByIndex(int32 Index)
{
	if (!IsLevelUnlocked(Index))
	{
		return false;
	}
	UGameplayStatics::OpenLevel(this, FName(*Levels[Index].Level.GetLongPackageName()));
	return true;
}
