#include "DevourMenuGameMode.h"
#include "DevourMenuPlayerController.h"
#include "Audio/DevourMusicComponent.h"

ADevourMenuGameMode::ADevourMenuGameMode()
{
	DefaultPawnClass = nullptr;
	HUDClass = nullptr;
	PlayerControllerClass = ADevourMenuPlayerController::StaticClass();
	Music = CreateDefaultSubobject<UDevourMusicComponent>(TEXT("Music"));
}
