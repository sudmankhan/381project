#include "DevourAudio.h"
#include "DevourSoundSubsystem.h"
#include "DevourSoundMix.h"
#include "Components/AudioComponent.h"
#include "Core/DevourGameInstance.h"
#include "Engine/World.h"
#include "GameFramework/Actor.h"
#include "Kismet/GameplayStatics.h"
#include "Misc/PackageName.h"
#include "Sound/SoundBase.h"
#include "Sound/SoundAttenuation.h"
#include "DevourCharacter.h"
#include "Combat/DevourBoss.h"
#include "Combat/DevourEnemy.h"

namespace
{
	using DevourAudio::ESound;

	// one row per event, in the same order as ESound
	struct FSoundRow
	{
		ESound Id;
		const TCHAR* Name;     // asset name in /Game/Devour/Audio/SFX, with optional _01 _02 variations
		float Volume;          // base loudness before the player's effects slider
		float PitchMin;
		float PitchMax;        // pitch is randomized in this range, which is what lets one file stand in for several
		float MinInterval;     // seconds, stops a rapid event from machine-gunning the same sound
		bool b2D;              // flat (UI, the player's own body, whole-screen events) or placed in the world
		bool bMusic = false;   // follows the music slider instead of the effects slider (the ambient layers)
		float StartTime = 0.0f; // seconds skipped, for a file whose hit comes later than the game's
	};

	constexpr FSoundRow Rows[] = {
		{ ESound::PlayerFoot,       TEXT("A_Player_Foot"),        0.55f, 0.92f, 1.08f, 0.10f, false },
		{ ESound::PlayerLand,       TEXT("A_Player_Land"),        0.80f, 0.92f, 1.05f, 0.20f, false },
		{ ESound::PlayerRoll,       TEXT("A_Player_Roll"),        0.80f, 0.95f, 1.05f, 0.20f, false },
		{ ESound::PlayerSwing,      TEXT("A_Player_Swing"),       0.75f, 0.90f, 1.10f, 0.05f, false },
		{ ESound::PlayerSwingHeavy, TEXT("A_Player_Swing_Heavy"), 0.85f, 0.92f, 1.05f, 0.05f, false },
		{ ESound::HitFlesh,         TEXT("A_Hit_Flesh"),          0.90f, 0.92f, 1.08f, 0.04f, false },
		{ ESound::HitHeavy,         TEXT("A_Hit_Heavy"),          1.00f, 0.92f, 1.05f, 0.04f, false },
		{ ESound::PlayerHurt,       TEXT("A_Player_Hurt"),        0.90f, 0.94f, 1.06f, 0.15f, true  },
		{ ESound::PlayerDeath,      TEXT("A_Player_Death"),       1.00f, 1.00f, 1.00f, 1.00f, true  },

		{ ESound::AberCleave,       TEXT("A_Aber_Cleave"),        0.95f, 0.96f, 1.04f, 0.10f, false },
		{ ESound::AberFeast,        TEXT("A_Aber_Feast"),         0.95f, 0.96f, 1.04f, 0.10f, false },
		// the file builds for almost 2s, quake lands after 0.3
		{ ESound::AberQuake,        TEXT("A_Aber_Quake"),         1.00f, 0.96f, 1.04f, 0.10f, false, false, 1.5f },
		{ ESound::AberCarapace,     TEXT("A_Aber_Carapace"),      0.95f, 0.96f, 1.04f, 0.10f, false },
		{ ESound::AberEquip,        TEXT("A_Aber_Equip"),         0.80f, 0.97f, 1.03f, 0.10f, true  },
		{ ESound::FormSwitch,       TEXT("A_Form_Switch"),        0.80f, 0.97f, 1.03f, 0.10f, true  },

		{ ESound::DevourLoop,       TEXT("A_Devour_Loop"),        0.85f, 1.00f, 1.00f, 0.00f, false },
		{ ESound::DevourComplete,   TEXT("A_Devour_Complete"),    1.00f, 1.00f, 1.00f, 0.20f, true  },

		{ ESound::EnemySpawn,       TEXT("A_Enemy_Spawn"),        0.85f, 0.88f, 1.08f, 0.10f, false },
		{ ESound::EnemySwing,       TEXT("A_Enemy_Swing"),        0.80f, 0.90f, 1.10f, 0.08f, false },
		{ ESound::EnemyHurt,        TEXT("A_Enemy_Hurt"),         0.80f, 0.88f, 1.12f, 0.08f, false },
		{ ESound::EnemyDeath,       TEXT("A_Enemy_Death"),        0.90f, 0.88f, 1.08f, 0.08f, false },

		{ ESound::BossIntro,        TEXT("A_Boss_Intro"),         1.00f, 1.00f, 1.00f, 1.00f, true  },
		{ ESound::BossWindup,       TEXT("A_Boss_Windup"),        1.00f, 0.95f, 1.05f, 0.30f, false },
		{ ESound::BossImpact,       TEXT("A_Boss_Impact"),        1.00f, 0.95f, 1.05f, 0.20f, false },
		{ ESound::BossSpin,         TEXT("A_Boss_Spin"),          0.95f, 1.00f, 1.00f, 0.00f, false },
		{ ESound::BossLaser,        TEXT("A_Boss_Laser"),         0.95f, 1.00f, 1.00f, 0.00f, false },
		{ ESound::BossWalls,        TEXT("A_Boss_Walls"),         1.00f, 0.95f, 1.05f, 0.50f, false },
		{ ESound::BossSummon,       TEXT("A_Boss_Summon"),        1.00f, 0.95f, 1.05f, 0.50f, false },
		{ ESound::BossHurt,         TEXT("A_Boss_Hurt"),          0.90f, 0.94f, 1.06f, 1.50f, false },
		{ ESound::BossMaskShatter,  TEXT("A_Boss_MaskShatter"),   1.00f, 1.00f, 1.00f, 1.00f, true  },
		{ ESound::BossEnrage,       TEXT("A_Boss_Enrage"),        1.00f, 1.00f, 1.00f, 1.00f, true  },
		{ ESound::BossDeath,        TEXT("A_Boss_Death"),         1.00f, 1.00f, 1.00f, 1.00f, true  },

		{ ESound::WaveStart,        TEXT("A_World_Wave_Start"),   0.90f, 1.00f, 1.00f, 1.00f, true  },
		{ ESound::WaveClear,        TEXT("A_World_Wave_Clear"),   0.80f, 1.00f, 1.00f, 1.00f, true  },
		{ ESound::ExitOpen,         TEXT("A_World_Exit_Open"),    0.95f, 1.00f, 1.00f, 1.00f, true  },

		{ ESound::UiHover,          TEXT("A_UI_Hover"),           0.50f, 0.96f, 1.04f, 0.03f, true  },
		{ ESound::UiClick,          TEXT("A_UI_Click"),           0.70f, 0.96f, 1.04f, 0.03f, true  },
		{ ESound::UiPause,          TEXT("A_UI_Pause"),           0.80f, 1.00f, 1.00f, 0.10f, true  },
		{ ESound::UiLoreOpen,       TEXT("A_UI_Lore_Open"),       0.80f, 1.00f, 1.00f, 0.10f, true  },
		{ ESound::UiLoreClose,      TEXT("A_UI_Lore_Close"),      0.70f, 1.00f, 1.00f, 0.10f, true  },
		{ ESound::UiBanner,         TEXT("A_UI_Banner"),          0.85f, 1.00f, 1.00f, 0.50f, true  },
		{ ESound::UiDeath,          TEXT("A_UI_Death"),           0.90f, 1.00f, 1.00f, 1.00f, true  },

		{ ESound::ScreamL1,         TEXT("A_Scream_L1"),          0.70f, 1.00f, 1.00f, 2.00f, true  },
		{ ESound::ScreamL2,         TEXT("A_Scream_L2"),          0.70f, 1.00f, 1.00f, 2.00f, true  },
		{ ESound::ScreamL3,         TEXT("A_Scream_L3"),          0.75f, 1.00f, 1.00f, 2.00f, true  },
		{ ESound::ScreamDeath,      TEXT("A_Scream_Death"),       0.80f, 1.00f, 1.00f, 2.00f, true  },
		{ ESound::ScreamDeathDeep,  TEXT("A_Scream_Death_Deep"),  0.80f, 1.00f, 1.00f, 2.00f, true  },
		{ ESound::ScreamThreat,     TEXT("A_Scream_Threat"),      0.55f, 1.00f, 1.00f, 2.00f, true  },
		{ ESound::ScreamElite,      TEXT("A_Scream_Elite"),       0.70f, 0.95f, 1.05f, 1.00f, false },
		{ ESound::ScreamRespawn,    TEXT("A_Scream_Respawn"),     0.60f, 1.00f, 1.00f, 2.00f, true  },

		{ ESound::StingPool,        TEXT("A_Sting_Pool"),         0.60f, 0.95f, 1.05f, 5.00f, false },
		{ ESound::AmbTension,       TEXT("A_Amb_Tension"),        0.80f, 1.00f, 1.00f, 0.00f, true,  true  },
		{ ESound::AmbLowHealth,     TEXT("A_Amb_Lowhealth"),      0.70f, 1.00f, 1.00f, 0.00f, true  },
	};
	static_assert(UE_ARRAY_COUNT(Rows) == static_cast<int32>(ESound::Count), "every ESound needs one row, in order");

	// the boss, the ambient stingers and the elite wail are meant to be heard from across the level
	bool IsFar(ESound Sound)
	{
		return (Sound >= ESound::BossWindup && Sound <= ESound::BossHurt) || Sound == ESound::StingPool || Sound == ESound::ScreamElite;
	}

	const FSoundRow& RowFor(ESound Sound) { return Rows[static_cast<int32>(Sound)]; }

	UDevourSoundSubsystem* GetTable(const UObject* WorldContext)
	{
		const UWorld* World = WorldContext ? WorldContext->GetWorld() : nullptr;
		UGameInstance* GI = World ? World->GetGameInstance() : nullptr;
		return GI ? GI->GetSubsystem<UDevourSoundSubsystem>() : nullptr;
	}

	float RowVolume(const UObject* WorldContext, const FSoundRow& Row, float Multiplier)
	{
		// a little random loudness as well as pitch, so repeated hits don't sound stamped
		return Row.Volume * Multiplier * FMath::FRandRange(0.9f, 1.0f) * DevourAudio::GetSfxVolume(WorldContext) * UDevourSoundMix::GetTrim(Row.Name);
	}

	// the player's slider a row follows
	float RowBus(const UObject* WorldContext, const FSoundRow& Row)
	{
		if (!Row.bMusic) return DevourAudio::GetSfxVolume(WorldContext);
		const UWorld* World = WorldContext ? WorldContext->GetWorld() : nullptr;
		const UDevourGameInstance* GI = World ? Cast<UDevourGameInstance>(World->GetGameInstance()) : nullptr;
		return GI ? GI->MusicVolume : 0.7f;
	}

	// a loop is never started or set to exactly zero, so turning it back up on the board brings it back
	float LoopVolume(float Base, const FSoundRow& Row)
	{
		return FMath::Max(Base * UDevourSoundMix::GetTrim(Row.Name), 0.001f);
	}

	// the heading an event sits under on the sound board
	const TCHAR* GroupFor(ESound Sound)
	{
		if (Sound <= ESound::PlayerDeath) return TEXT("Player");
		if (Sound <= ESound::FormSwitch) return TEXT("Aberrations and forms");
		if (Sound <= ESound::DevourComplete) return TEXT("Devour");
		if (Sound <= ESound::EnemyDeath) return TEXT("Enemies");
		if (Sound <= ESound::BossDeath) return TEXT("Boss");
		if (Sound <= ESound::ExitOpen) return TEXT("World");
		if (Sound <= ESound::UiDeath) return TEXT("UI");
		if (Sound <= ESound::ScreamRespawn) return TEXT("Screams");
		return TEXT("Stingers and ambient layers");
	}

	// the volume for a sound that was assigned on a blueprint, trimmed under its own asset name
	float DirectVolume(const UObject* WorldContext, const USoundBase* Sound, float Multiplier)
	{
		if (!Sound) return 0.0f;
		if (UDevourSoundSubsystem* Table = GetTable(WorldContext))
		{
			Table->DirectSounds.Add(FSoftObjectPath(Sound));
		}
		return Multiplier * DevourAudio::GetSfxVolume(WorldContext) * UDevourSoundMix::GetTrim(Sound->GetFName());
	}
}

namespace DevourAudio
{
	float GetSfxVolume(const UObject* WorldContext)
	{
		const UWorld* World = WorldContext ? WorldContext->GetWorld() : nullptr;
		const UDevourGameInstance* GI = World ? Cast<UDevourGameInstance>(World->GetGameInstance()) : nullptr;
		return GI ? GI->SfxVolume : 1.0f;
	}

	void PlaySfxAtLocation(const UObject* WorldContext, USoundBase* Sound, const FVector& Location, float VolumeMultiplier)
	{
		const float Volume = DirectVolume(WorldContext, Sound, VolumeMultiplier);
		if (Sound && Volume > KINDA_SMALL_NUMBER)
		{
			UGameplayStatics::PlaySoundAtLocation(WorldContext, Sound, Location, Volume);
		}
	}

	void PlaySfx2D(const UObject* WorldContext, USoundBase* Sound, float VolumeMultiplier)
	{
		const float Volume = DirectVolume(WorldContext, Sound, VolumeMultiplier);
		if (Sound && Volume > KINDA_SMALL_NUMBER)
		{
			UGameplayStatics::PlaySound2D(WorldContext, Sound, Volume);
		}
	}

	EKind Classify(const AActor* Actor)
	{
		if (!Actor) return EKind::Other;
		if (Actor->IsA<ADevourBoss>()) return EKind::Boss;
		if (Actor->IsA<ADevourEnemy>()) return EKind::Enemy;
		if (Actor->IsA<ADevourCharacter>()) return EKind::Player;
		return EKind::Other;
	}

	void Play(const UObject* WorldContext, ESound Sound, const FVector& Location, float VolumeMultiplier)
	{
		if (Sound >= ESound::Count) return;
		UDevourSoundSubsystem* Table = GetTable(WorldContext);
		if (!Table) return;
		const FSoundRow& Row = RowFor(Sound);
		USoundBase* Asset = Table->Pick(Sound);
		if (!Asset || !Table->PassesThrottle(Sound, Row.MinInterval)) return;

		const float Volume = RowVolume(WorldContext, Row, VolumeMultiplier);
		if (Volume <= KINDA_SMALL_NUMBER) return;
		const float Pitch = FMath::FRandRange(Row.PitchMin, Row.PitchMax);
		if (Row.b2D)
		{
			UGameplayStatics::PlaySound2D(WorldContext, Asset, Volume, Pitch, Row.StartTime);
		}
		else
		{
			UGameplayStatics::PlaySoundAtLocation(WorldContext, Asset, Location, FRotator::ZeroRotator, Volume, Pitch, Row.StartTime, Table->GetAttenuation(IsFar(Sound)));
		}
	}

	void PlayFrom(const AActor* Source, ESound Sound, float VolumeMultiplier)
	{
		if (Source)
		{
			Play(Source, Sound, Source->GetActorLocation(), VolumeMultiplier);
		}
	}

	void Play2D(const UObject* WorldContext, ESound Sound, float VolumeMultiplier)
	{
		Play(WorldContext, Sound, FVector::ZeroVector, VolumeMultiplier);
	}

	bool Has(const UObject* WorldContext, ESound Sound)
	{
		UDevourSoundSubsystem* Table = GetTable(WorldContext);
		return Table && Sound < ESound::Count && Table->Pick(Sound) != nullptr;
	}

	void StartLoop(AActor* Owner, ESound Sound, float FadeInTime)
	{
		if (!Owner || Sound >= ESound::Count) return;
		UDevourSoundSubsystem* Table = GetTable(Owner);
		if (!Table) return;
		// one loop per actor and event, a second start while it is playing is ignored
		for (const UDevourSoundSubsystem::FLoop& Loop : Table->Loops)
		{
			if (Loop.Owner.Get() == Owner && Loop.Sound == Sound && Loop.Component.IsValid()) return;
		}
		USoundBase* Asset = Table->Pick(Sound);
		const FSoundRow& Row = RowFor(Sound);
		if (!Asset) return;

		const float Base = Row.Volume * RowBus(Owner, Row);
		const float Volume = LoopVolume(Base, Row);
		UAudioComponent* Component = Row.b2D
			? UGameplayStatics::SpawnSound2D(Owner, Asset, Volume)
			: UGameplayStatics::SpawnSoundAttached(Asset, Owner->GetRootComponent(), NAME_None, FVector::ZeroVector, EAttachLocation::KeepRelativeOffset, true, Volume, 1.0f, 0.0f, Table->GetAttenuation(IsFar(Sound)));
		if (!Component) return;
		if (FadeInTime > 0.0f)
		{
			Component->FadeIn(FadeInTime, Base); // untrimmed target, the trim is already in the component volume
		}

		Table->Loops.RemoveAll([](const UDevourSoundSubsystem::FLoop& L) { return !L.Owner.IsValid() || !L.Component.IsValid(); });
		UDevourSoundSubsystem::FLoop& Entry = Table->Loops.AddDefaulted_GetRef();
		Entry.Owner = Owner;
		Entry.Sound = Sound;
		Entry.Component = Component;
		Entry.BaseVolume = Base;
	}

	void StopLoop(const AActor* Owner, ESound Sound, float FadeOutTime)
	{
		UDevourSoundSubsystem* Table = GetTable(Owner);
		if (!Table) return;
		for (int32 i = Table->Loops.Num() - 1; i >= 0; --i)
		{
			UDevourSoundSubsystem::FLoop& Loop = Table->Loops[i];
			if (Loop.Owner.Get() != Owner || Loop.Sound != Sound) continue;
			if (UAudioComponent* Component = Loop.Component.Get())
			{
				if (FadeOutTime > 0.0f) Component->FadeOut(FadeOutTime, 0.0f); else Component->Stop();
			}
			Table->Loops.RemoveAtSwap(i);
		}
	}

	void StopAllLoops(const AActor* Owner, float FadeOutTime)
	{
		UDevourSoundSubsystem* Table = GetTable(Owner);
		if (!Table) return;
		for (int32 i = Table->Loops.Num() - 1; i >= 0; --i)
		{
			UDevourSoundSubsystem::FLoop& Loop = Table->Loops[i];
			if (Loop.Owner.Get() != Owner) continue;
			if (UAudioComponent* Component = Loop.Component.Get())
			{
				if (FadeOutTime > 0.0f) Component->FadeOut(FadeOutTime, 0.0f); else Component->Stop();
			}
			Table->Loops.RemoveAtSwap(i);
		}
	}

	bool GetLevelScream(const FString& LevelKey, ESound& Out)
	{
		if (LevelKey == TEXT("Lvl_Tutorial")) { Out = ESound::ScreamL1; return true; }
		if (LevelKey == TEXT("Lvl_Level2"))   { Out = ESound::ScreamL2; return true; }
		if (LevelKey == TEXT("Lvl_Level3"))   { Out = ESound::ScreamL3; return true; }
		return false;
	}

	TArray<FMixEntry> GetMixEntries(const UObject* WorldContext)
	{
		TArray<FMixEntry> Entries;
		UDevourSoundSubsystem* Table = GetTable(WorldContext);
		for (const FSoundRow& Row : Rows)
		{
			FMixEntry& Entry = Entries.AddDefaulted_GetRef();
			Entry.Key = Row.Name;
			Entry.Group = GroupFor(Row.Id);
			Entry.Label = FString(Row.Name).RightChop(2).Replace(TEXT("_"), TEXT(" "));
			Entry.Sound = Row.Id;
			Entry.Variants = Table ? Table->GetVariants(Row.Id).Num() : 0;
		}

		// the mauler's voice is set on its blueprint. listed up front so it can be mixed before one has made a noise
		TSet<FSoftObjectPath> Direct;
		for (const TCHAR* Name : { TEXT("Grux_Effort_Attack"), TEXT("Grux_Effort_Block"), TEXT("Grux_Effort_Death"), TEXT("Grux_Status_Idle") })
		{
			const FString Package = FString(TEXT("/Game/ParagonGrux/Characters/Heroes/Grux/Sounds/SoundCues/")) + Name;
			if (FPackageName::DoesPackageExist(Package))
			{
				Direct.Add(FSoftObjectPath(Package + TEXT(".") + Name));
			}
		}
		if (Table)
		{
			Direct.Append(Table->DirectSounds);
		}
		for (const FSoftObjectPath& Path : Direct)
		{
			FMixEntry& Entry = Entries.AddDefaulted_GetRef();
			Entry.Key = FName(*Path.GetAssetName());
			Entry.Group = TEXT("Set on blueprints");
			Entry.Label = Path.GetAssetName().Replace(TEXT("_"), TEXT(" "));
			Entry.Asset = Path;
			Entry.Variants = 1;
		}
		return Entries;
	}

	float GetPreviewVolume(const UObject* WorldContext, const FMixEntry& Entry)
	{
		const float Trim = UDevourSoundMix::GetTrim(Entry.Key);
		if (Entry.Sound >= ESound::Count) return GetSfxVolume(WorldContext) * Trim;
		const FSoundRow& Row = RowFor(Entry.Sound);
		return Row.Volume * RowBus(WorldContext, Row) * Trim;
	}

	UAudioComponent* PlayPreview(const UObject* WorldContext, const FMixEntry& Entry, int32 Variant)
	{
		USoundBase* Asset = nullptr;
		if (Entry.Sound >= ESound::Count)
		{
			Asset = Cast<USoundBase>(Entry.Asset.TryLoad());
		}
		else if (UDevourSoundSubsystem* Table = GetTable(WorldContext))
		{
			const TArray<USoundBase*> Variants = Table->GetVariants(Entry.Sound);
			if (!Variants.IsEmpty()) Asset = Variants[Variant % Variants.Num()];
		}
		if (!Asset) return nullptr;
		UAudioComponent* Component = UGameplayStatics::CreateSound2D(WorldContext, Asset, FMath::Max(GetPreviewVolume(WorldContext, Entry), 0.001f));
		if (Component)
		{
			Component->bIsUISound = true;
			Component->Play();
		}
		return Component;
	}

	void RefreshLoopVolumes(const UObject* WorldContext)
	{
		UDevourSoundSubsystem* Table = GetTable(WorldContext);
		if (!Table) return;
		for (const UDevourSoundSubsystem::FLoop& Loop : Table->Loops)
		{
			if (UAudioComponent* Component = Loop.Component.Get())
			{
				Component->SetVolumeMultiplier(LoopVolume(Loop.BaseVolume, RowFor(Loop.Sound)));
			}
		}
	}
}

// ---- the subsystem ----

void UDevourSoundSubsystem::Initialize(FSubsystemCollectionBase& Collection)
{
	Super::Initialize(Collection);

	// made in code so there is no asset to set up. inner radius is full volume, then it fades out over the falloff distance
	auto Make = [this](float Inner, float Falloff)
	{
		USoundAttenuation* Settings = NewObject<USoundAttenuation>(this);
		Settings->Attenuation.bAttenuate = true;
		Settings->Attenuation.bSpatialize = true;
		Settings->Attenuation.AttenuationShape = EAttenuationShape::Sphere;
		Settings->Attenuation.AttenuationShapeExtents = FVector(Inner, 0.0f, 0.0f);
		Settings->Attenuation.FalloffDistance = Falloff;
		return Settings;
	};
	NearAttenuation = Make(500.0f, 3000.0f);
	FarAttenuation = Make(1500.0f, 7000.0f);
}


USoundBase* UDevourSoundSubsystem::Pick(DevourAudio::ESound Sound)
{
	const int32 Index = static_cast<int32>(Sound);
	if (!bLoaded[Index])
	{
		Load(Sound);
	}
	const FDevourSoundVariants* Set = Loaded.Find(Index);
	if (!Set || Set->Sounds.IsEmpty())
	{
		return nullptr;
	}
	return Set->Sounds[FMath::RandRange(0, Set->Sounds.Num() - 1)];
}

TArray<USoundBase*> UDevourSoundSubsystem::GetVariants(DevourAudio::ESound Sound)
{
	const int32 Index = static_cast<int32>(Sound);
	if (!bLoaded[Index])
	{
		Load(Sound);
	}
	TArray<USoundBase*> Result;
	if (const FDevourSoundVariants* Set = Loaded.Find(Index))
	{
		Result.Append(Set->Sounds);
	}
	return Result;
}

bool UDevourSoundSubsystem::PassesThrottle(DevourAudio::ESound Sound, float MinInterval)
{
	const int32 Index = static_cast<int32>(Sound);
	const double Now = FPlatformTime::Seconds();
	if (MinInterval > 0.0f && Now - LastPlayed[Index] < MinInterval)
	{
		return false;
	}
	LastPlayed[Index] = Now;
	return true;
}

void UDevourSoundSubsystem::Load(DevourAudio::ESound Sound)
{
	const int32 Index = static_cast<int32>(Sound);
	bLoaded[Index] = true;

	// the plain name, then _01 to _12, so one file or several both work
	const FString Folder = TEXT("/Game/Devour/Audio/SFX/");
	const FString Base = Rows[Index].Name;
	TArray<FString> Names;
	Names.Add(Base);
	for (int32 i = 1; i <= 12; ++i)
	{
		Names.Add(FString::Printf(TEXT("%s_%02d"), *Base, i));
	}

	FDevourSoundVariants& Set = Loaded.FindOrAdd(Index);
	for (const FString& Name : Names)
	{
		const FString Package = Folder + Name;
		if (!FPackageName::DoesPackageExist(Package)) continue;
		if (USoundBase* Asset = LoadObject<USoundBase>(nullptr, *(Package + TEXT(".") + Name), nullptr, LOAD_NoWarn | LOAD_Quiet))
		{
			Set.Sounds.Add(Asset);
		}
	}
}
