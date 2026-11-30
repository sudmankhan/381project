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
	Stagger,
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

	/** heavy hits cancel a swing, light ones are shrugged off mid swing. returns false when the hit react shouldn't play */
	bool NotifyStaggered(float Duration, bool bHeavy);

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

private:

	void SetState(EDevourAIState NewState, float Duration = 0.0f);

	// false while the director's attacker cap is full
	bool HasAttackSlot(const ADevourEnemy* Enemy);

	TWeakObjectPtr<class ADevourWaveDirector> Director;
	bool bDirectorSearched = false;
	double NextLungeTime = 0.0;
	double NextSpecialTime = 0.0;

	EDevourAIState State = EDevourAIState::Idle;
	double StateEndTime = 0.0;
	double NextRepathTime = 0.0;
	bool bWarnedNoPath = false;
	FTimerHandle ThinkTimer;
};
