#pragma once

#include "CoreMinimal.h"

class UWorld;

// small grid A* over what actually blocks the player. the navmesh has holes in doorways, and can be missing outright
class FDevourBotPath
{
public:

	/** forgets the level */
	void Reset() { Cells.Reset(); }

	/** waypoints from From toward To. ends as close as it could get when To can't be stood on */
	TArray<FVector> Find(UWorld* World, const FVector& From, const FVector& To);

private:

	struct FCell
	{
		float Floor;
		bool bOpen;
	};

	/** null when there is no floor within a step of FromFloor */
	const FCell* Look(UWorld* World, const FIntPoint& At, float FromFloor);

	// level geometry doesn't move, so each cell is only tested once. one floor per spot, levels never stack
	TMap<FIntPoint, FCell> Cells;
};
