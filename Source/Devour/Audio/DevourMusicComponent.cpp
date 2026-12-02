#include "DevourMusicComponent.h"
#include "Components/AudioComponent.h"
#include "Core/DevourGameInstance.h"
#include "Engine/World.h"
#include "Kismet/GameplayStatics.h"
#include "Misc/PackageName.h"

UDevourMusicComponent::UDevourMusicComponent()
{
	PrimaryComponentTick.bCanEverTick = false;
}

void UDevourMusicComponent::BeginPlay()
{
	Super::BeginPlay();
	if (UDevourGameInstance* GI = Cast<UDevourGameInstance>(GetWorld()->GetGameInstance()))
	{
		VolumeHandle = GI->OnVolumesChanged.AddUObject(this, &UDevourMusicComponent::ApplyVolume);
	}
	StartTrack(PickLevelBed());
}

void UDevourMusicComponent::EndPlay(const EEndPlayReason::Type EndPlayReason)
{
	if (UWorld* World = GetWorld())
	{
		if (UDevourGameInstance* GI = Cast<UDevourGameInstance>(World->GetGameInstance()))
		{
			GI->OnVolumesChanged.Remove(VolumeHandle);
		}
	}
	if (Player)
	{
		Player->Stop();
		Player = nullptr;
	}
	Super::EndPlay(EndPlayReason);
}

void UDevourMusicComponent::StartTrack(USoundBase* Sound)
{
	if (Player)
	{
		Player->FadeOut(FadeTime, 0.0f);
		Player = nullptr;
	}
	if (!Sound)
	{
		return;
	}
	const UDevourGameInstance* GI = Cast<UDevourGameInstance>(GetWorld()->GetGameInstance());
	const float Volume = GI ? GI->MusicVolume : 0.7f;
	Player = UGameplayStatics::SpawnSound2D(this, Sound, Volume, 1.0f, 0.0f, nullptr, false, false);
	if (Player)
	{
		// stays alive through the pause menu so changing the slider is audible
		Player->bIsUISound = true;
		Player->FadeIn(FadeTime, Volume);
	}
}

void UDevourMusicComponent::SetBossMusic(bool bBoss)
{
	if (bBoss == bBossPlaying)
	{
		return;
	}
	bBossPlaying = bBoss;
	BossPhase = 1;
	StartTrack(bBoss ? PickBossBed() : PickLevelBed());
}

void UDevourMusicComponent::SetBossPhase(int32 Phase)
{
	BossPhase = Phase;
	// only the by-name beds change with the phase. an assigned BossMusic is the designer's one track
	if (bBossPlaying)
	{
		StartTrack(PickBossBed());
	}
}

USoundBase* UDevourMusicComponent::FindBed(const TCHAR* Name) const
{
	const FString Package = FString(TEXT("/Game/Devour/Audio/Music/")) + Name;
	if (!FPackageName::DoesPackageExist(Package))
	{
		return nullptr;
	}
	return LoadObject<USoundBase>(nullptr, *(Package + TEXT(".") + Name), nullptr, LOAD_NoWarn | LOAD_Quiet);
}

USoundBase* UDevourMusicComponent::PickLevelBed() const
{
	if (LevelMusic)
	{
		return LevelMusic.Get();
	}
	const FString Level = UGameplayStatics::GetCurrentLevelName(this);
	if (Level == TEXT("Lvl_Tutorial")) return FindBed(TEXT("A_Amb_L1"));
	if (Level == TEXT("Lvl_Level2"))   return FindBed(TEXT("A_Amb_L2"));
	if (Level == TEXT("Lvl_Level3"))   return FindBed(TEXT("A_Amb_L3"));
	return nullptr;
}

USoundBase* UDevourMusicComponent::PickBossBed() const
{
	if (BossMusic)
	{
		return BossMusic.Get();
	}
	if (USoundBase* Bed = FindBed(BossPhase >= 2 ? TEXT("A_Amb_Boss_P2") : TEXT("A_Amb_Boss_P1")))
	{
		return Bed;
	}
	return PickLevelBed();
}

void UDevourMusicComponent::ApplyVolume()
{
	const UDevourGameInstance* GI = Cast<UDevourGameInstance>(GetWorld()->GetGameInstance());
	if (Player && GI)
	{
		Player->SetVolumeMultiplier(GI->MusicVolume);
	}
}
