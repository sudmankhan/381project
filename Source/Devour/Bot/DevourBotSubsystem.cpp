#include "DevourBotSubsystem.h"
#include "DevourCharacter.h"
#include "DevourGameMode.h"
#include "Combat/DevourBoss.h"
#include "Combat/DevourEnemy.h"
#include "Combat/DevourHealthComponent.h"
#include "Combat/DevourWaveComponent.h"
#include "Core/DevourLevelExit.h"
#include "UI/DevourDeathScreen.h"
#include "UI/DevourTutorialCard.h"
#include "Engine/Engine.h"
#include "GameFramework/WorldSettings.h"
#include "EngineUtils.h"
#include "Kismet/GameplayStatics.h"
#include "Misc/CommandLine.h"
#include "Misc/FileHelper.h"
#include "Misc/Parse.h"
#include "Misc/Paths.h"
#include "UObject/UObjectIterator.h"

DEFINE_LOG_CATEGORY_STATIC(LogDevourBot, Log, All);

namespace
{
	const TCHAR* MenuLevel = TEXT("Lvl_MainMenu");
	constexpr uint64 StatusKey = 0xDE70B070;
	// no damage dealt for this long means it is lost or something is unreachable
	constexpr float StallLimit = 180.0f;

	FString ClassName(EDevourForm Form)
	{
		return StaticEnum<EDevourForm>()->GetNameStringByValue(static_cast<int64>(Form));
	}
}

void UDevourBotSubsystem::Initialize(FSubsystemCollectionBase& Collection)
{
	Super::Initialize(Collection);
	FString Wanted;
	if (FParse::Value(FCommandLine::Get(), TEXT("DevourBot="), Wanted))
	{
		Skill = Wanted == TEXT("Novice") ? EDevourBotSkill::Novice
			: Wanted == TEXT("Master") ? EDevourBotSkill::Master : EDevourBotSkill::Skilled;
		bAutoStart = true;
		bExitWhenDone = FParse::Param(FCommandLine::Get(), TEXT("DevourBotExit"));
	}
}

UWorld* UDevourBotSubsystem::GetTickableGameObjectWorld() const
{
	return GetGameInstance() ? GetGameInstance()->GetWorld() : nullptr;
}

void UDevourBotSubsystem::StartRun(EDevourBotSkill InSkill)
{
	UDevourGameInstance* GI = Cast<UDevourGameInstance>(GetGameInstance());
	if (!GI || bRunning)
	{
		return;
	}
	Skill = InSkill;
	bAutoStart = false;

	Saved = { GI->ClassRanks, GI->UnlockedForms, GI->UnlockedAberrations, GI->TutorialCardsSeen,
		GI->EquippedAberration, GI->WavesCleared, GI->TotalKills };
	// a fresh game, same as a first time player
	GI->ClassRanks.Reset();
	GI->UnlockedForms.Reset();
	GI->UnlockedAberrations.Reset();
	GI->TutorialCardsSeen.Reset();
	GI->EquippedAberration = EDevourAberration::None;
	GI->WavesCleared = 0;
	GI->TotalKills = 0;

	Seed = static_cast<int32>(FPlatformTime::Cycles());
	FParse::Value(FCommandLine::Get(), TEXT("DevourBotSeed="), Seed);
	MaxDeathsPerLevel = 20;
	FParse::Value(FCommandLine::Get(), TEXT("DevourBotMaxDeaths="), MaxDeathsPerLevel);
	Brain.Init(Skill, Seed);

	bRunning = true;
	bFinished = false;
	bEnteredLevels = false;
	PlayTime = LevelTime = StallTime = 0.0f;
	Level.Reset();
	Deaths.Reset();
	Events.Reset();
	DamageBySource.Reset();
	Watched.Reset();
	PendingLevel = INDEX_NONE;
	Log(FString::Printf(TEXT("start skill=%s seed=%d"), FDevourBotProfile::Name(Skill), Seed));
	GI->OpenLevelByIndex(0);
}

void UDevourBotSubsystem::StopRun()
{
	if (!bRunning)
	{
		return;
	}
	bRunning = false;
	if (UWorld* World = GetTickableGameObjectWorld())
	{
		World->GetWorldSettings()->DemoPlayTimeDilation = 1.0f;
	}
	if (UDevourGameInstance* GI = Cast<UDevourGameInstance>(GetGameInstance()))
	{
		GI->ClassRanks = Saved.ClassRanks;
		GI->UnlockedForms = Saved.UnlockedForms;
		GI->UnlockedAberrations = Saved.UnlockedAberrations;
		GI->TutorialCardsSeen = Saved.TutorialCardsSeen;
		GI->EquippedAberration = Saved.EquippedAberration;
		GI->WavesCleared = Saved.WavesCleared;
		GI->TotalKills = Saved.TotalKills;
	}
	if (GEngine)
	{
		GEngine->RemoveOnScreenDebugMessage(StatusKey);
	}
}

void UDevourBotSubsystem::Tick(float DeltaTime)
{
	UWorld* World = GetTickableGameObjectWorld();
	if (!World || !World->HasBegunPlay())
	{
		return;
	}
	const FString Current = UGameplayStatics::GetCurrentLevelName(World);
	if (bAutoStart)
	{
		StartRun(Skill);
		return;
	}
	if (Current == MenuLevel)
	{
		// back at the menu after playing means the person quit out
		if (bEnteredLevels) StopRun();
		return;
	}
	bEnteredLevels = true;

	APlayerController* PC = World->GetFirstPlayerController();
	if (!PC)
	{
		return;
	}
	if (PC->WasInputKeyJustPressed(EKeys::F9))
	{
		StopRun();
		UGameplayStatics::OpenLevel(World, MenuLevel);
		return;
	}
	if (PC->WasInputKeyJustPressed(EKeys::G))
	{
		bFast = !bFast;
	}
	// not the global dilation, hit stop puts that back to 1. set every tick since each level has its own
	World->GetWorldSettings()->DemoPlayTimeDilation = bFast ? 2.0f : 1.0f;

	ADevourCharacter* Player = Cast<ADevourCharacter>(PC->GetPawn());
	if (!Player)
	{
		return;
	}

	if (GEngine)
	{
		GEngine->AddOnScreenDebugMessage(StatusKey, 1.0f, FColor::Cyan, FString::Printf(
			TEXT("BOT %s%s | deaths %d | G for %s speed | F9 to stop"), FDevourBotProfile::Name(Skill),
			bFinished ? TEXT(" finished") : TEXT(""), Deaths.FindRef(Current), bFast ? TEXT("normal") : TEXT("2x")));
	}
	if (bFinished)
	{
		return;
	}

	if (Current != Level)
	{
		if (!Level.IsEmpty())
		{
			Log(FString::Printf(TEXT("level_complete level=%s time=%.0f deaths=%d"), *Level, LevelTime, Deaths.FindRef(Level)));
		}
		Level = Current;
		LevelTime = 0.0f;
	}
	if (Watched.Get() != Player)
	{
		WatchPlayer(Player);
	}

	if (!HandleScreens(DeltaTime))
	{
		return;
	}
	if (World->IsPaused())
	{
		return;
	}

	PlayTime += DeltaTime;
	LevelTime += DeltaTime;
	if (PendingLevel != INDEX_NONE)
	{
		PendingDelay -= DeltaTime;
		if (PendingDelay <= 0.0f)
		{
			UDevourGameInstance* GI = CastChecked<UDevourGameInstance>(GetGameInstance());
			GI->UnlockLevel(PendingLevel);
			GI->OpenLevelByIndex(PendingLevel);
			PendingLevel = INDEX_NONE;
		}
		return;
	}
	TrackWave();
	if (!Player->GetHealth()->IsDead())
	{
		Brain.Tick(Player, PC, DeltaTime);
	}

	// stall watchdog
	float EnemyHealth = 0.0f;
	FString Alive;
	for (TActorIterator<ADevourEnemy> It(World); It; ++It)
	{
		if (!It->IsPassive() && !It->GetHealth()->IsDead())
		{
			EnemyHealth += It->GetHealth()->GetHealth();
			Alive += FString::Printf(TEXT(" %s@%s"), *Describe(*It), *It->GetActorLocation().ToCompactString());
		}
	}
	StallTime = EnemyHealth < LastEnemyHealth - 0.5f ? 0.0f : StallTime + DeltaTime;
	LastEnemyHealth = EnemyHealth;
	if (StallTime > StallLimit)
	{
		Log(FString::Printf(TEXT("stall level=%s wave=%d player=%s alive=%s"), *Level, Wave, *Player->GetActorLocation().ToCompactString(), *Alive));
		Log(Brain.Describe());
		Finish(TEXT("stuck"));
	}
}

void UDevourBotSubsystem::WatchPlayer(ADevourCharacter* Player)
{
	Watched = Player;
	Player->OnTakeAnyDamage.AddUniqueDynamic(this, &UDevourBotSubsystem::HandlePlayerDamage);
	LastHealth = Player->GetHealth()->GetHealth();
	bCountedDeath = false;
	bWaveOpen = false;
	Wave = 0;
	StallTime = 0.0f;
	ScreenTime = 0.0f;
	Brain.Reset();
}

bool UDevourBotSubsystem::HandleScreens(float DeltaTime)
{
	UWorld* World = GetTickableGameObjectWorld();
	// real time here, these run while the world is paused
	for (TObjectIterator<UDevourTutorialCard> It; It; ++It)
	{
		if (It->GetWorld() == World && !It->IsDismissed() && It->IsInViewport())
		{
			ScreenTime += DeltaTime;
			if (ScreenTime > 2.0f)
			{
				It->Dismiss();
				ScreenTime = 0.0f;
			}
			return false;
		}
	}

	ADevourCharacter* Player = Watched.Get();
	if (Player && Player->GetHealth()->IsDead())
	{
		if (!bCountedDeath)
		{
			bCountedDeath = true;
			ScreenTime = 0.0f;
			int32& Count = Deaths.FindOrAdd(Level);
			++Count;
			const ADevourGameMode* Mode = World->GetAuthGameMode<ADevourGameMode>();
			Log(FString::Printf(TEXT("death level=%s wave=%d threat=%.2f by=%s form=%s at=%.0f"), *Level, Wave,
				Mode && Mode->Waves ? Mode->Waves->GetThreat() : 0.0f, *LastHitBy, *ClassName(Player->GetForms()->GetForm()), LevelTime));
			for (TActorIterator<ADevourBoss> It(World); It; ++It)
			{
				Log(FString::Printf(TEXT("boss_at_death hp=%.2f phase=%d"), It->GetHealth()->GetHealthFraction(), It->GetPhase()));
			}
			if (Count >= MaxDeathsPerLevel)
			{
				Finish(TEXT("gave_up"));
				return false;
			}
		}
		ScreenTime += DeltaTime;
		if (ScreenTime > 2.5f)
		{
			ScreenTime = 0.0f;
			for (TObjectIterator<UDevourDeathScreen> It; It; ++It)
			{
				if (It->GetWorld() == World && It->IsInViewport())
				{
					It->Respawn();
					break;
				}
			}
		}
		return false;
	}
	return true;
}

void UDevourBotSubsystem::TrackWave()
{
	const ADevourGameMode* Mode = GetTickableGameObjectWorld()->GetAuthGameMode<ADevourGameMode>();
	ADevourCharacter* Player = Watched.Get();
	if (!Mode || !Mode->Waves || !Player)
	{
		return;
	}
	const EDevourWaveState State = Mode->Waves->GetWaveState();
	if (State == EDevourWaveState::Fighting && Mode->Waves->GetCurrentWave() != Wave)
	{
		Wave = Mode->Waves->GetCurrentWave();
		bWaveOpen = true;
		WaveStartedAt = LevelTime;
		WaveDamageTaken = 0.0f;
	}
	if (bWaveOpen && (State == EDevourWaveState::BetweenWaves || State == EDevourWaveState::Completed))
	{
		bWaveOpen = false;
		Log(FString::Printf(TEXT("wave_clear level=%s wave=%d/%d time=%.1f taken=%.0f hp=%.0f/%.0f threat=%.2f"),
			*Level, Wave, Mode->Waves->GetTotalWaves(), LevelTime - WaveStartedAt, WaveDamageTaken,
			Player->GetHealth()->GetHealth(), Player->GetHealth()->MaxHealth, Mode->Waves->GetThreat()));
		if (State == EDevourWaveState::Completed)
		{
			bool bHasExit = false;
			for (TActorIterator<ADevourLevelExit> It(GetTickableGameObjectWorld()); It; ++It)
			{
				bHasExit = true;
			}
			const UDevourGameInstance* GI = CastChecked<UDevourGameInstance>(GetGameInstance());
			const int32 Index = GI->Levels.IndexOfByPredicate([this](const FDevourLevelInfo& Info) { return Info.Level.GetAssetName() == Level; });
			if (Index == GI->Levels.Num() - 1)
			{
				Log(FString::Printf(TEXT("level_complete level=%s time=%.0f deaths=%d"), *Level, LevelTime, Deaths.FindRef(Level)));
				Finish(TEXT("victory"));
			}
			else if (!bHasExit && Index != INDEX_NONE)
			{
				// no door out of this level, so load the next one directly and say so in the report
				Log(FString::Printf(TEXT("no_exit level=%s, loading the next level directly"), *Level));
				PendingLevel = Index + 1;
				PendingDelay = 3.0f;
			}
		}
	}
}

FString UDevourBotSubsystem::Describe(const AActor* Causer) const
{
	if (const ADevourBoss* Boss = Cast<ADevourBoss>(Causer))
	{
		return Boss->IsPatternActive()
			? FString::Printf(TEXT("Boss_%s"), *StaticEnum<EDevourBossPattern>()->GetNameStringByValue(static_cast<int64>(Boss->GetLastPattern())))
			: FString(TEXT("Boss_Swing"));
	}
	if (const ADevourEnemy* Enemy = Cast<ADevourEnemy>(Causer))
	{
		return FString::Printf(TEXT("%s_%s"), Enemy->GetTier() == EDevourEnemyTier::Elite ? TEXT("Elite") : TEXT("Regular"), *ClassName(Enemy->GetGrantedForm()));
	}
	return GetNameSafe(Causer);
}

void UDevourBotSubsystem::HandlePlayerDamage(AActor* DamagedActor, float Damage, const UDamageType* DamageType, AController* InstigatedBy, AActor* DamageCauser)
{
	const ADevourCharacter* Player = Cast<ADevourCharacter>(DamagedActor);
	if (!bRunning || !Player)
	{
		return;
	}
	// health already took it, so the drop since last time is what landed
	const float Health = Player->GetHealth()->GetHealth();
	const float Before = FMath::Min(LastHealth + 1000.0f, Player->GetHealth()->MaxHealth);
	const float Taken = Player->IsRolling() && Health >= LastHealth ? 0.0f : FMath::Min(Damage, FMath::Max(Before - Health, 0.0f));
	LastHealth = Health;
	if (Taken <= 0.0f)
	{
		return;
	}
	LastHitBy = Describe(DamageCauser);
	DamageBySource.FindOrAdd(Level + TEXT(":") + LastHitBy) += Taken;
	WaveDamageTaken += Taken;
}

void UDevourBotSubsystem::Log(const FString& Event)
{
	Events.Add(Event);
	UE_LOG(LogDevourBot, Display, TEXT("%s"), *Event);
}

void UDevourBotSubsystem::Finish(const FString& Result)
{
	bFinished = true;
	Log(FString::Printf(TEXT("finish result=%s level=%s time=%.0f"), *Result, *Level, PlayTime));
	WriteReport(Result);
	if (GEngine)
	{
		GEngine->AddOnScreenDebugMessage(-1, 30.0f, FColor::Yellow, FString::Printf(TEXT("Bot %s: %s after %.0f min"),
			FDevourBotProfile::Name(Skill), *Result, PlayTime / 60.0f));
	}
	if (bExitWhenDone)
	{
		FPlatformMisc::RequestExit(false);
	}
}

void UDevourBotSubsystem::WriteReport(const FString& Result)
{
	FString Out = FString::Printf(TEXT("skill=%s seed=%d result=%s time=%.0f\n"), FDevourBotProfile::Name(Skill), Seed, *Result, PlayTime);
	for (const FString& Event : Events)
	{
		Out += Event + TEXT("\n");
	}
	for (const auto& Pair : DamageBySource)
	{
		Out += FString::Printf(TEXT("damage %s=%.0f\n"), *Pair.Key, Pair.Value);
	}
	const FDevourBotActions& Actions = Brain.Actions;
	Out += FString::Printf(TEXT("actions swings=%d rolls=%d devours=%d skips=%d\n"), Actions.Swings, Actions.Rolls, Actions.Devours, Actions.Skips);
	for (const auto& Pair : Actions.Aberrations)
	{
		Out += FString::Printf(TEXT("aberration %s=%d\n"), *Pair.Key, Pair.Value);
	}
	for (const auto& Pair : Actions.FormSeconds)
	{
		Out += FString::Printf(TEXT("form_seconds %s=%.0f\n"), *Pair.Key, Pair.Value);
	}
	FString Name = FString::Printf(TEXT("%s_%d"), FDevourBotProfile::Name(Skill), Seed);
	FParse::Value(FCommandLine::Get(), TEXT("DevourBotReport="), Name);
	FFileHelper::SaveStringToFile(Out, *(FPaths::ProjectSavedDir() / TEXT("BotReports") / (Name + TEXT(".txt"))));
}
