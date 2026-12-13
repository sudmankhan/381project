#pragma once

#include "CoreMinimal.h"
#include "GameFramework/GameModeBase.h"
#include "DevourMenuGameMode.generated.h"

// set as the game mode override on the main menu map. no pawn, just the menu controller
UCLASS()
class ADevourMenuGameMode : public AGameModeBase
{
	GENERATED_BODY()

public:

	ADevourMenuGameMode();

private:

	UPROPERTY()
	TObjectPtr<class UDevourMusicComponent> Music;
};
