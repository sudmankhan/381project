#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "DevourEnemy.h"
#include "DevourEnemySpawner.generated.h"

class UArrowComponent;

// place one per enemy group. the wave component spawns Count enemies here when its Wave starts.
// if a level has any of these, placed enemies stop being wave templates
UCLASS()
class ADevourEnemySpawner : public AActor
{
	GENERATED_BODY()

public:

	ADevourEnemySpawner();

	/** which wave this belongs to, 1 based */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Spawner", meta = (ClampMin = 1))
	int32 Wave = 1;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Spawner")
	TSubclassOf<ADevourEnemy> EnemyClass;

	/** enemies spawned here that wave, one at a time at the wave's spawn interval */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Spawner", meta = (ClampMin = 1))
	int32 Count = 1;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Spawner|Enemy")
	EDevourEnemyTier Tier = EDevourEnemyTier::Regular;

	/** class marker. kills of it score toward that class, and an elite gives it up when devoured */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Spawner|Enemy")
	EDevourForm GrantedForm = EDevourForm::Base;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Spawner|Enemy")
	EDevourAberration GrantedAberration = EDevourAberration::None;

	/** 0 keeps the enemy class's own max health */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Spawner|Enemy", meta = (ClampMin = 0))
	float MaxHealth = 0.0f;

	/** tutorial gate: the next wave waits until this one's corpse is devoured. needs Tier = Elite */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Spawner|Enemy")
	bool bRequiresDevour = false;

private:

	UPROPERTY(VisibleAnywhere)
	TObjectPtr<UArrowComponent> Arrow;
};
