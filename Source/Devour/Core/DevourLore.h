#pragma once

#include "CoreMinimal.h"
#include "Combat/DevourFormComponent.h"

// all the story text the game shows, in one place so it can be rewritten without touching any widget.
// names and places come from the "Lore and Integration Ideas" doc and are placeholders until the team signs them off
namespace DevourLore
{
	struct FLevelCard
	{
		FText Title;
		FText Line;
	};

	/** level key is the map name, for example "Lvl_Tutorial". false when the level has no card */
	bool GetLevelCard(const FString& LevelKey, FLevelCard& Out);

	/** a line from the Hunger for the You Died screen. Seed picks one, so the same death doesn't flicker between lines */
	FText GetDeathLine(const FString& LevelKey, int32 Seed);

	/** shown after a wave is cleared, rises with threat. empty when this wave count has no message */
	FText GetThreatLine(int32 WavesCleared);

	/** after devouring an elite of this order */
	FText GetDevourLine(EDevourForm Order);

	/** after skipping an elite corpse */
	FText GetSkipLine();

	/** when the player first meets the boss, and when phase two starts */
	FText GetBossTitle();
	FText GetBossIntroLine();
	FText GetBossPhaseTwoLine();
	FText GetBossFallsLine();

	/** the ending, shown one at a time over black once the last level is cleared */
	TArray<FText> GetEndingLines();
	FText GetCredits();
}
