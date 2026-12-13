#pragma once

#include "CoreMinimal.h"
#include "DevourBotPath.h"
#include "DevourBotSkill.h"
#include "Combat/DevourFormComponent.h"
#include "Combat/DevourAberrationComponent.h"

class ADevourCharacter;
class ADevourEnemy;
class ADevourGroundMarker;
class APlayerController;

/** what the bot pressed, for the report */
struct FDevourBotActions
{
	int32 Swings = 0;
	int32 Rolls = 0;
	int32 Devours = 0;
	int32 Skips = 0;
	TMap<FString, int32> Aberrations;
	TMap<FString, float> FormSeconds;
};

// plays one pawn with the same calls the keys make. nothing here reads hidden state a player couldn't see
class FDevourBotBrain
{
public:

	void Init(EDevourBotSkill InSkill, int32 Seed);

	/** forgets the level, call when the pawn changes */
	void Reset();

	void Tick(ADevourCharacter* InPlayer, APlayerController* InPC, float DeltaSeconds);

	/** what it is up to right now, for stuck reports */
	FString Describe() const;

	FDevourBotActions Actions;

private:

	// a floor marker it has seen, and what it decided to do about it
	struct FThreat
	{
		double NoticeAt = 0.0;
		bool bRespects = false;
		bool bUsesRoll = false;
		float LastYaw = 0.0f;
		float YawRate = 0.0f;
	};

	struct FDanger
	{
		bool bActive = false;
		FVector Escape = FVector::ZeroVector;
		float Distance = 0.0f;
		float TimeLeft = 0.0f;
		bool bUsesRoll = false;
	};

	void TrackThreats(float DeltaSeconds);
	FDanger FindDanger(const FVector& From) const;
	/** true when standing there would be inside something it is respecting */
	bool IsHazard(const FVector& Where) const;

	ADevourEnemy* PickTarget() const;
	void Fight(ADevourEnemy* Target, float DeltaSeconds);
	bool TryDevour(float DeltaSeconds);
	void GoToExit(float DeltaSeconds);
	void ThinkForm(ADevourEnemy* Target);
	void ThinkAberration(ADevourEnemy* Target);

	/** walks toward a spot around walls. false once there */
	bool MoveTo(const FVector& Goal, float Acceptance, float DeltaSeconds);
	void Walk(const FVector& Direction);
	void Aim(const FVector& At, float DeltaSeconds);
	void TurnTo(float Yaw, float DeltaSeconds);
	void Roll(const FVector& Direction);

	float ReachOf(const ADevourEnemy* Target) const;
	int32 CountEnemiesWithin(float Radius) const;

	EDevourBotSkill Skill = EDevourBotSkill::Skilled;
	FDevourBotProfile Profile;
	FRandomStream Random;

	ADevourCharacter* Player = nullptr;
	APlayerController* PC = nullptr;
	double Now = 0.0;

	TArray<ADevourEnemy*> Enemies;
	TMap<TWeakObjectPtr<ADevourGroundMarker>, FThreat> Threats;

	TWeakObjectPtr<ADevourEnemy> CurrentTarget;
	double NextTargetAt = 0.0;
	double NextClickAt = 0.0;
	double NextFormAt = 0.0;
	double NextAberrationAt = 0.0;
	double NextAimErrorAt = 0.0;
	float AimOffset = 0.0f;
	bool bWasAttacking = false;

	// a roll needs one frame of held direction first
	FVector PendingRoll = FVector::ZeroVector;

	FDevourBotPath Grid;
	TArray<FVector> Path;
	int32 PathIndex = 0;
	double NextPathAt = 0.0;
	FVector PathGoal = FVector::ZeroVector;
	FVector StuckSample = FVector::ZeroVector;
	double NextStuckCheck = 0.0;
	double SidestepUntil = 0.0;
	float SidestepSign = 1.0f;

	// corpses it has decided to walk past
	TSet<TWeakObjectPtr<ADevourEnemy>> Ignored;
	TSet<TWeakObjectPtr<ADevourEnemy>> Considered;
};
