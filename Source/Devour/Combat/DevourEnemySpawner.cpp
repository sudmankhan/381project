#include "DevourEnemySpawner.h"
#include "Components/ArrowComponent.h"

ADevourEnemySpawner::ADevourEnemySpawner()
{
	PrimaryActorTick.bCanEverTick = false;

	// arrow shows which way the enemies face, hidden in game
	Arrow = CreateDefaultSubobject<UArrowComponent>(TEXT("Arrow"));
	SetRootComponent(Arrow);
	Arrow->ArrowSize = 2.0f;
	Arrow->SetHiddenInGame(true);
}
