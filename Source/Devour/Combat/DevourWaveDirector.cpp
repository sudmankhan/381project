#include "DevourWaveDirector.h"
#include "Components/ArrowComponent.h"

ADevourWaveDirector::ADevourWaveDirector()
{
	PrimaryActorTick.bCanEverTick = false;

	// only so it can be clicked in the viewport, hidden in game
	Arrow = CreateDefaultSubobject<UArrowComponent>(TEXT("Arrow"));
	SetRootComponent(Arrow);
	Arrow->ArrowSize = 3.0f;
	Arrow->SetHiddenInGame(true);
}

int32 ADevourWaveDirector::GetLastWave() const
{
	int32 Last = 0;
	for (const FDevourWaveEntry& Entry : Entries)
	{
		// rows with no class can't spawn anything, don't let them stretch the wave count
		if (Entry.EnemyClass)
		{
			Last = FMath::Max(Last, Entry.Wave);
		}
	}
	return Last;
}

FTransform ADevourWaveDirector::GetSpawnTransform(const FDevourWaveEntry& Entry, int32 Index) const
{
	const TArray<TObjectPtr<AActor>>& Points = Entry.SpawnPoints.IsEmpty() ? DefaultSpawnPoints : Entry.SpawnPoints;

	// skip empty slots so a deleted point doesn't crash or stall the wave
	TArray<const AActor*, TInlineAllocator<8>> Valid;
	for (const TObjectPtr<AActor>& Point : Points)
	{
		if (Point)
		{
			Valid.Add(Point);
		}
	}
	return Valid.IsEmpty() ? GetActorTransform() : Valid[Index % Valid.Num()]->GetActorTransform();
}
