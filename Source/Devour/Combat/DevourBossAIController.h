#pragma once

#include "CoreMinimal.h"
#include "DevourEnemyAIController.h"
#include "DevourBossAIController.generated.h"

// regular chase and swing from the base controller, with the boss's patterns slotted in while it is chasing
UCLASS()
class ADevourBossAIController : public ADevourEnemyAIController
{
	GENERATED_BODY()

public:

	ADevourBossAIController();

protected:

	virtual void Think() override;
};
