#pragma once

#include "CoreMinimal.h"
#include "AIController.h"
#include "DevourEnemyAIController.generated.h"

class ADevourEnemy;

UENUM(BlueprintType)
enum class EDevourAIState : uint8
{
	Idle,
	Chase,
	Attack,
	Recover,
	Dead,
	Lunge
};

// small state machine on a timer, not a bt. attacks go through the enemy's melee comp
UCLASS()
class ADevourEnemyAIController : public AAIController
{
	GENERATED_BODY()

public:

	ADevourEnemyAIController();

	UFUNCTION(BlueprintPure, Category = "AI")
	EDevourAIState GetState() const { return State; }

	void NotifyDied();

protected:

	/** idle enemies start chasing inside this */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "AI", meta = (ClampMin = 0, Units = "cm"))
	float AggroRange = 1200.0f;

	/** chasing enemies give up past this, bigger than aggro so they don't flicker at the edge */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "AI", meta = (ClampMin = 0, Units = "cm"))
	float LoseRange = 2000.0f;

	/** extra pause after a swing on top of the melee recovery, so there's an opening */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "AI", meta = (ClampMin = 0, Units = "s"))
	float RecoverDelay = 0.4f;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "AI", meta = (ClampMin = 0.02, Units = "s"))
	float ThinkInterval = 0.1f;

	/** draws the state over the enemy's head */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "AI|Debug")
	bool bDebugAI = false;

	virtual void OnPossess(APawn* InPawn) override;
	virtual void OnUnPossess() override;

	/** virtual so the boss controller can slot its patterns in before the normal chase and swing */
	virtual void Think();

	/** the chase isn't getting anywhere: no path to the target, or the enemy hasn't moved for a second. regular enemies just keep trying */
	virtual void OnChaseBlocked(ADevourEnemy* Enemy, APawn* Target, bool bNoPath) {}

private:

	void SetState(EDevourAIState NewState, float Duration = 0.0f);

	// false while the director's attacker cap is full
	bool HasAttackSlot(const ADevourEnemy* Enemy);

	// where a bulwark should stand to cover its nearest ally. false when it has none to cover
	bool FindCoverPosition(const ADevourEnemy* Enemy, const AActor* Target, FVector& OutPosition) const;

	TWeakObjectPtr<class ADevourWaveDirector> Director;
	bool bDirectorSearched = false;
	double NextLungeTime = 0.0;
	double NextSpecialTime = 0.0;
	double NextAutoTime = 0.0;
	// the swing in progress was the aberration, rest when it ends
	bool bRestAfterSwing = false;

	EDevourAIState State = EDevourAIState::Idle;
	double StateEndTime = 0.0;
	double NextRepathTime = 0.0;
	bool bWarnedNoPath = false;
	double NextProgressCheck = 0.0;
	FVector LastProgressPos = FVector::ZeroVector;
	FTimerHandle ThinkTimer;
};
