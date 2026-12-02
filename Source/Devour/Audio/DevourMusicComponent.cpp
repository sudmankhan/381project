#include "DevourMusicComponent.h"
#include "Components/AudioComponent.h"
#include "Core/DevourGameInstance.h"
#include "Engine/World.h"
#include "Kismet/GameplayStatics.h"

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
	StartTrack(LevelMusic);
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
	StartTrack(bBoss && BossMusic ? BossMusic.Get() : LevelMusic.Get());
}

void UDevourMusicComponent::ApplyVolume()
{
	const UDevourGameInstance* GI = Cast<UDevourGameInstance>(GetWorld()->GetGameInstance());
	if (Player && GI)
	{
		Player->SetVolumeMultiplier(GI->MusicVolume);
	}
}
