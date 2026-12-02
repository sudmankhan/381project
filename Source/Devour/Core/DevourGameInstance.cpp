#include "DevourGameInstance.h"
#include "Engine/World.h"
#include "Engine/Engine.h"
#include "AudioDevice.h"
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

void UDevourGameInstance::TakeLevelSnapshot()
{
	Snapshot.ClassScores = ClassScores;
	Snapshot.UnlockedForms = UnlockedForms;
	Snapshot.UnlockedAberrations = UnlockedAberrations;
	Snapshot.EquippedAberration = EquippedAberration;
	Snapshot.WavesCleared = WavesCleared;
	Snapshot.TotalKills = TotalKills;
	Snapshot.bValid = true;
}

void UDevourGameInstance::ApplyAudioSettings()
{
	MasterVolume = FMath::Clamp(MasterVolume, 0.0f, 1.0f);
	SfxVolume = FMath::Clamp(SfxVolume, 0.0f, 1.0f);
	MusicVolume = FMath::Clamp(MusicVolume, 0.0f, 1.0f);
	if (GEngine)
	{
		if (FAudioDeviceHandle Device = GEngine->GetMainAudioDevice())
		{
			Device->SetTransientPrimaryVolume(MasterVolume);
		}
	}
	OnVolumesChanged.Broadcast();
}

void UDevourGameInstance::PushPause(FName Source)
{
	++PauseSources.FindOrAdd(Source);
	RefreshPause();
}

void UDevourGameInstance::PopPause(FName Source)
{
	if (int32* Count = PauseSources.Find(Source))
	{
		if (--(*Count) <= 0)
		{
			PauseSources.Remove(Source);
		}
	}
	RefreshPause();
}

void UDevourGameInstance::ClearPauses()
{
	PauseSources.Reset();
	RefreshPause();
}

void UDevourGameInstance::RefreshPause()
{
	if (UWorld* World = GetWorld())
	{
		UGameplayStatics::SetGamePaused(World, PauseSources.Num() > 0);
	}
}

void UDevourGameInstance::EnsureLevelSnapshot(const UWorld* World)
{
	if (World && SnapshotWorld.Get() != World)
	{
		// a new level never starts paused, whatever was held when the last one ended
		ClearPauses();
		TakeLevelSnapshot();
		SnapshotWorld = World;
	}
}

bool UDevourGameInstance::RestoreLevelSnapshot()
{
	if (!Snapshot.bValid)
	{
		return false;
	}
	ClassScores = Snapshot.ClassScores;
	UnlockedForms = Snapshot.UnlockedForms;
	UnlockedAberrations = Snapshot.UnlockedAberrations;
	EquippedAberration = Snapshot.EquippedAberration;
	// threat is computed from this, so it drops back with everything else
	WavesCleared = Snapshot.WavesCleared;
	TotalKills = Snapshot.TotalKills;
	return true;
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
