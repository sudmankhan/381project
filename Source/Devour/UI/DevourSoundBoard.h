#pragma once

#include "CoreMinimal.h"

class UWorld;

// developer sound board: a volume control and a play button for every sound effect.
// opened with F7, the pause menu button, or the console command Devour.SoundBoard. not in shipping builds
namespace DevourSoundBoard
{
	/** opens the board, or closes it if it is open. does nothing while a lore card or the death screen is up */
	void Toggle(UWorld* World);
}
