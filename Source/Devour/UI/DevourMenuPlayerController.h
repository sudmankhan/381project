#pragma once

#include "CoreMinimal.h"
#include "GameFramework/PlayerController.h"
#include "DevourMenuPlayerController.generated.h"

class UDevourMenuWidget;

// shows the menu and handles the debug unlock key
UCLASS()
class ADevourMenuPlayerController : public APlayerController
{
	GENERATED_BODY()

protected:

	virtual void BeginPlay() override;
	virtual void SetupInputComponent() override;

private:

	void UnlockNextLevel();

	UPROPERTY(Transient)
	TObjectPtr<UDevourMenuWidget> Menu;
};
