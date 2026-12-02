#pragma once

#include "CoreMinimal.h"
#include "Components/ActorComponent.h"
#include "DevourEnemyAnimComponent.generated.h"

class UAnimSequence;
class USoundBase;
class USkeletalMeshComponent;

// the sequences and sounds one enemy look uses. a bp child fills this in, an empty set leaves the enemy on its anim blueprint
USTRUCT(BlueprintType)
struct FDevourEnemyAnimSet
{
	GENERATED_BODY()

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Anim")
	TObjectPtr<UAnimSequence> Idle;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Anim")
	TObjectPtr<UAnimSequence> Move;

	/** the speed (cm/s) the move sequence looks right at, playback scales around it so feet don't skate */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Anim", meta = (ClampMin = 1, Units = "cm/s"))
	float MoveReferenceSpeed = 350.0f;

	/** one is picked per swing. stretched to fit the swing's windup and recovery */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Anim")
	TArray<TObjectPtr<UAnimSequence>> Attacks;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Anim")
	TObjectPtr<UAnimSequence> HitLight;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Anim")
	TObjectPtr<UAnimSequence> HitHeavy;

	/** with one set the corpse plays this and stays put, without it the body goes ragdoll */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Anim")
	TObjectPtr<UAnimSequence> Death;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Sound")
	TObjectPtr<USoundBase> AttackSound;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Sound")
	TObjectPtr<USoundBase> IdleSound;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Sound")
	TObjectPtr<USoundBase> BlockSound;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Sound")
	TObjectPtr<USoundBase> DeathSound;

	/** idle sound plays at a random gap between these while the enemy is alive */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Sound", meta = (ClampMin = 1, Units = "s"))
	FVector2D IdleSoundGap = FVector2D(7.0f, 14.0f);

	bool IsUsed() const { return Idle != nullptr; }
};

// drives an enemy's mesh straight from sequences, no anim blueprint. snaps between clips, so it's the stand in
// until a real anim graph exists. does nothing when the owner's set has no idle
UCLASS(ClassGroup = (Devour), meta = (BlueprintSpawnableComponent))
class UDevourEnemyAnimComponent : public UActorComponent
{
	GENERATED_BODY()

public:

	UDevourEnemyAnimComponent();

	/** call from the owner's begin play, with the set it was configured with */
	void Init(const FDevourEnemyAnimSet& InSet);

	bool IsActive() const { return bActive; }

	/** stretches an attack clip over Duration seconds */
	void PlayAttack(float Duration);

	void PlayHit(bool bHeavy);

	/** a one off clip outside the set, stretched over Duration seconds. nothing happens without a clip */
	void PlayClip(UAnimSequence* Clip, float Duration) { PlayAction(Clip, Duration); }

	void PlayBlock();

	/** returns true if a death clip took over, so the owner skips the ragdoll */
	bool PlayDeath();

protected:

	virtual void EndPlay(const EEndPlayReason::Type EndPlayReason) override;

private:

	void UpdateLocomotion();
	void ActionDone();
	void IdleSoundTick();
	void PlayAction(UAnimSequence* Clip, float Duration);
	void PlaySound(USoundBase* Sound) const;
	USkeletalMeshComponent* GetMesh() const;

	FDevourEnemyAnimSet Set;
	bool bActive = false;
	bool bDead = false;
	bool bInAction = false;
	TWeakObjectPtr<UAnimSequence> Current;

	FTimerHandle LocomotionTimer;
	FTimerHandle ActionTimer;
	FTimerHandle IdleSoundTimer;
};
