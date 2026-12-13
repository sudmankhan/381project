#pragma once

#include "CoreMinimal.h"
#include "DevourBotBrain.h"
#include "Core/DevourGameInstance.h"
#include "Subsystems/GameInstanceSubsystem.h"
#include "Tickable.h"
#include "DevourBotSubsystem.generated.h"

class UDamageType;

// runs a whole playthrough: opens level 1, plays, clicks through popups and deaths, writes a report.
// lives on the game instance so it survives level travel. start it from the menu or with -DevourBot=Master
UCLASS()
class UDevourBotSubsystem : public UGameInstanceSubsystem, public FTickableGameObject
{
	GENERATED_BODY()

public:

	virtual void Initialize(FSubsystemCollectionBase& Collection) override;

	void StartRun(EDevourBotSkill InSkill);

	/** hands the controls back and puts the player's own progress back */
	void StopRun();

	bool IsRunning() const { return bRunning; }

	virtual void Tick(float DeltaTime) override;
	virtual TStatId GetStatId() const override { RETURN_QUICK_DECLARE_CYCLE_STAT(UDevourBotSubsystem, STATGROUP_Tickables); }
	virtual ETickableTickType GetTickableTickType() const override { return IsTemplate() ? ETickableTickType::Never : ETickableTickType::Conditional; }
	virtual bool IsTickable() const override { return bRunning || bAutoStart; }
	virtual bool IsTickableWhenPaused() const override { return true; }
	virtual UWorld* GetTickableGameObjectWorld() const override;

private:

	UFUNCTION()
	void HandlePlayerDamage(AActor* DamagedActor, float Damage, const UDamageType* DamageType, AController* InstigatedBy, AActor* DamageCauser);

	void WatchPlayer(class ADevourCharacter* Player);
	/** false while a card or the death screen has the game */
	bool HandleScreens(float DeltaTime);
	void TrackWave();
	void Finish(const FString& Result);
	void WriteReport(const FString& Result);
	void Log(const FString& Event);
	FString Describe(const AActor* Causer) const;

	bool bRunning = false;
	bool bAutoStart = false;
	bool bExitWhenDone = false;
	bool bFinished = false;
	bool bFast = false;
	EDevourBotSkill Skill = EDevourBotSkill::Skilled;
	int32 Seed = 0;
	int32 MaxDeathsPerLevel = 20;
	FDevourBotBrain Brain;

	// the person's progress, handed back when the bot stops
	struct FSavedProgress
	{
		TMap<EDevourForm, int32> ClassRanks;
		TSet<EDevourForm> UnlockedForms;
		TSet<EDevourAberration> UnlockedAberrations;
		TSet<EDevourForm> TutorialCardsSeen;
		EDevourAberration EquippedAberration = EDevourAberration::None;
		int32 WavesCleared = 0;
		int32 TotalKills = 0;
	};
	FSavedProgress Saved;

	TWeakObjectPtr<ADevourCharacter> Watched;
	float LastHealth = 0.0f;
	FString LastHitBy;

	FString Level;
	bool bEnteredLevels = false;
	float PlayTime = 0.0f;
	float LevelTime = 0.0f;
	float ScreenTime = 0.0f;
	float StallTime = 0.0f;
	float LastEnemyHealth = 0.0f;
	bool bCountedDeath = false;
	TMap<FString, int32> Deaths;

	int32 PendingLevel = INDEX_NONE;
	float PendingDelay = 0.0f;

	int32 Wave = 0;
	float WaveStartedAt = 0.0f;
	float WaveDamageTaken = 0.0f;
	bool bWaveOpen = false;

	TArray<FString> Events;
	TMap<FString, float> DamageBySource;
};
