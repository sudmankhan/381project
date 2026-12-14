#include "DevourLore.h"

#define LOCTEXT_NAMESPACE "DevourLore"

namespace DevourLore
{
	bool GetLevelCard(const FString& LevelKey, FLevelCard& Out)
	{
		if (LevelKey == TEXT("Lvl_Tutorial"))
		{
			Out.Title = LOCTEXT("TutorialTitle", "The Wake");
			Out.Line = LOCTEXT("TutorialLine", "You do not remember lying down...");
			return true;
		}
		if (LevelKey == TEXT("Lvl_Level2"))
		{
			Out.Title = LOCTEXT("Level2Title", "The Garrison Halls");
			Out.Line = LOCTEXT("Level2Line", "Empty collars hang in the alcoves.");
			return true;
		}
		if (LevelKey == TEXT("Lvl_Level3"))
		{
			Out.Title = LOCTEXT("Level3Title", "The Sepulchre Below");
			Out.Line = LOCTEXT("Level3Line", "Something is waiting for you...");
			return true;
		}
		return false;
	}

	FText GetDeathLine(const FString& LevelKey, int32 Seed)
	{
		static const FText Lines[] = {
			LOCTEXT("Death1", "The Hunger takes what you were carrying."),
			LOCTEXT("Death2", "Wake again. It will not be the first time."),
			LOCTEXT("Death3", "The dead keep their orders."),
			LOCTEXT("Death4", "Nothing you took here is yours any longer. Not even the dark."),
		};
		// the final layer gets its own voice, he is listening by then
		static const FText Deep[] = {
			LOCTEXT("DeathDeep1", "He smiles."),
			LOCTEXT("DeathDeep2", "Come closer."),
		};
		if (LevelKey == TEXT("Lvl_Level3"))
		{
			return Deep[FMath::Abs(Seed) % UE_ARRAY_COUNT(Deep)];
		}
		return Lines[FMath::Abs(Seed) % UE_ARRAY_COUNT(Lines)];
	}

	FText GetThreatLine(int32 WavesCleared)
	{
		switch (WavesCleared)
		{
		case 1:  return LOCTEXT("Threat1", "Something in the walls draws breath.");
		case 3:  return LOCTEXT("Threat3", "Something below is pulling the dead toward you. You can hear the strings.");
		case 9:  return LOCTEXT("Threat9", "He knows you are coming. He has been counting your steps.");
		default: return FText::GetEmpty();
		}
	}

	FText GetDevourLine(EDevourForm Order)
	{
		switch (Order)
		{
		case EDevourForm::Executioner: return LOCTEXT("DevourExec", "You swallow the executioner.");
		case EDevourForm::Beast:       return LOCTEXT("DevourBeast", "You swallow the beast.");
		case EDevourForm::Mauler:      return LOCTEXT("DevourMauler", "You swallow the mauler.");
		case EDevourForm::Bulwark:     return LOCTEXT("DevourBulwark", "You swallow the bulwark.");
		default:                       return LOCTEXT("DevourBase", "You swallow a name. It does not fit. It is still moving.");
		}
	}

	FText GetSkipLine()
	{
		return LOCTEXT("Skip", "You leave the captain whole. Something that was watching is not pleased.");
	}

	FText GetBossTitle() { return LOCTEXT("BossTitle", "MALAKOR"); }
	FText GetBossIntroLine() { return LOCTEXT("BossIntro", "The first Vessel."); }
	FText GetBossPhaseTwoLine() { return LOCTEXT("BossPhase2", "The mask breaks."); }
	FText GetBossFallsLine() { return LOCTEXT("BossFalls", "Here lies the first vessel. The quiet that follows is not peace."); }

	TArray<FText> GetEndingLines()
	{
		return {
			LOCTEXT("Ending1", "The vessel calls for another."),
		};
	}

	FText GetCredits()
	{
		return LOCTEXT("Credits",
			"Game by\n"
			"Sudman Khan\n"
			"Darren He");
	}
}

#undef LOCTEXT_NAMESPACE
