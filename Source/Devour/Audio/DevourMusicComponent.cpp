#include "DevourMusicComponent.h"
#include "Combat/DevourBoss.h"
#include "Combat/DevourHealthComponent.h"
#include "Components/AudioComponent.h"
#include "Core/DevourGameInstance.h"
#include "Engine/World.h"
#include "EngineUtils.h"
#include "Kismet/GameplayStatics.h"
#include "Misc/PackageName.h"
#include "TimerManager.h"

namespace
{
	// sits the tracks under the sound effects
	constexpr float MixGain = 0.6f;
	// the first play comes in somewhere in here, so levels don't all open the same way
	constexpr float FirstDelayMin = 3.0f;
	constexpr float FirstDelayMax = 8.0f;
	constexpr float RepeatDelayMin = 5.0f;
	constexpr float RepeatDelayMax = 10.0f;
	constexpr float FadeOutTime = 1.5f;
}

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

	const FString Level = UGameplayStatics::GetCurrentLevelName(this);
	bMenu = Level == TEXT("Lvl_MainMenu");
	if (bMenu)
	{
		LevelTrack = FindTrack(TEXT("A_Music_Menu"));
		PlayAfter(0.0f);
		return;
	}

	if (Level == TEXT("Lvl_Tutorial")) LevelTrack = FindTrack(TEXT("A_Music_L1"));
	if (Level == TEXT("Lvl_Level2"))   LevelTrack = FindTrack(TEXT("A_Music_L2"));
	if (Level == TEXT("Lvl_Level3"))   LevelTrack = FindTrack(TEXT("A_Music_L3"));
	for (const TCHAR* Name : { TEXT("A_Music_Boss1"), TEXT("A_Music_Boss2") })
	{
		if (USoundBase* Track = FindTrack(Name))
		{
			BossTracks.Add(Track);
		}
	}

	PlayAfter(FMath::FRandRange(FirstDelayMin, FirstDelayMax));
	// watched from here and not the hud, which stops ticking when it is hidden
	GetWorld()->GetTimerManager().SetTimer(BossTimer, this, &UDevourMusicComponent::WatchForBoss, 0.25f, true);
}

void UDevourMusicComponent::EndPlay(const EEndPlayReason::Type EndPlayReason)
{
	if (UWorld* World = GetWorld())
	{
		if (UDevourGameInstance* GI = Cast<UDevourGameInstance>(World->GetGameInstance()))
		{
			GI->OnVolumesChanged.Remove(VolumeHandle);
		}
		World->GetTimerManager().ClearTimer(NextTimer);
		World->GetTimerManager().ClearTimer(BossTimer);
	}
	if (Player)
	{
		Player->OnAudioFinishedNative.RemoveAll(this);
		Player->Stop();
		Player = nullptr;
	}
	Super::EndPlay(EndPlayReason);
}

void UDevourMusicComponent::WatchForBoss()
{
	bool bAlive = false;
	for (TActorIterator<ADevourBoss> It(GetWorld()); It; ++It)
	{
		bAlive |= !It->GetHealth()->IsDead();
	}
	SetBossMusic(bAlive);
}

void UDevourMusicComponent::SetBossMusic(bool bBoss)
{
	if (bBoss == bBossPlaying)
	{
		return;
	}
	bBossPlaying = bBoss;
	BossIndex = 0;

	// until the boss tracks are imported the level track just carries on
	if (BossTracks.IsEmpty())
	{
		return;
	}
	StopTrack();
	PlayAfter(bBoss ? 0.0f : FMath::FRandRange(RepeatDelayMin, RepeatDelayMax));
}

void UDevourMusicComponent::PlayAfter(float Delay)
{
	FTimerManager& Timers = GetWorld()->GetTimerManager();
	Timers.ClearTimer(NextTimer);
	if (Delay > 0.0f)
	{
		Timers.SetTimer(NextTimer, this, &UDevourMusicComponent::PlayNext, Delay, false);
	}
	else
	{
		PlayNext();
	}
}

void UDevourMusicComponent::StopForEnding()
{
	bEnded = true;
	if (UWorld* World = GetWorld())
	{
		World->GetTimerManager().ClearTimer(NextTimer);
		World->GetTimerManager().ClearTimer(BossTimer);
	}
	StopTrack();
}

void UDevourMusicComponent::PlayNext()
{
	StopTrack();
	if (bEnded)
	{
		return;
	}

	USoundBase* Sound = LevelTrack;
	if (bBossPlaying && !BossTracks.IsEmpty())
	{
		Sound = BossTracks[BossIndex % BossTracks.Num()];
		++BossIndex;
	}
	if (!Sound)
	{
		return;
	}

	Player = UGameplayStatics::SpawnSound2D(this, Sound, GetVolume(), 1.0f, 0.0f, nullptr, false, false);
	if (Player)
	{
		// stays alive through the pause menu so changing the slider is audible
		Player->bIsUISound = true;
		Player->OnAudioFinishedNative.AddUObject(this, &UDevourMusicComponent::HandleFinished);
		Player->Play();
	}
}

void UDevourMusicComponent::StopTrack()
{
	if (Player)
	{
		// unhooked first, a track cut short must not queue another one
		Player->OnAudioFinishedNative.RemoveAll(this);
		Player->FadeOut(FadeOutTime, 0.0f);
		Player = nullptr;
	}
}

void UDevourMusicComponent::HandleFinished(UAudioComponent* Finished)
{
	if (Finished != Player)
	{
		return;
	}
	Player->OnAudioFinishedNative.RemoveAll(this);
	Player = nullptr;

	// level change tears the audio down too, don't start anything on the way out
	if (GetWorld()->bIsTearingDown)
	{
		return;
	}

	// boss and menu run back to back. next tick so the finished track is fully gone first
	if (bMenu || (bBossPlaying && !BossTracks.IsEmpty()))
	{
		GetWorld()->GetTimerManager().SetTimerForNextTick(this, &UDevourMusicComponent::PlayNext);
		return;
	}
	PlayAfter(FMath::FRandRange(RepeatDelayMin, RepeatDelayMax));
}

USoundBase* UDevourMusicComponent::FindTrack(const TCHAR* Name) const
{
	const FString Package = FString(TEXT("/Game/Devour/Audio/Music/")) + Name;
	if (!FPackageName::DoesPackageExist(Package))
	{
		return nullptr;
	}
	return LoadObject<USoundBase>(nullptr, *(Package + TEXT(".") + Name), nullptr, LOAD_NoWarn | LOAD_Quiet);
}

float UDevourMusicComponent::GetVolume() const
{
	const UDevourGameInstance* GI = Cast<UDevourGameInstance>(GetWorld()->GetGameInstance());
	return MixGain * (GI ? GI->MusicVolume : 0.7f);
}

void UDevourMusicComponent::ApplyVolume()
{
	if (Player)
	{
		Player->SetVolumeMultiplier(GetVolume());
	}
}
