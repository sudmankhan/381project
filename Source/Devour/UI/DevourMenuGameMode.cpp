#include "DevourMenuGameMode.h"
#include "DevourMenuPlayerController.h"

ADevourMenuGameMode::ADevourMenuGameMode()
{
	DefaultPawnClass = nullptr;
	HUDClass = nullptr;
	PlayerControllerClass = ADevourMenuPlayerController::StaticClass();
}
