#include "DevourLore.h"

#define LOCTEXT_NAMESPACE "DevourLore"

namespace DevourLore
{
	bool GetLevelCard(const FString& LevelKey, FLevelCard& Out)
	{
		if (LevelKey == TEXT("Lvl_Tutorial"))
		{
			Out.Title = LOCTEXT("TutorialTitle", "The Wake");
			Out.Line = LOCTEXT("TutorialLine", "The first door only opens for those who have taken a name.");
			return true;
		}
		if (LevelKey == TEXT("Lvl_Level2"))
		{
			Out.Title = LOCTEXT("Level2Title", "The Garrison Halls");
			Out.Line = LOCTEXT("Level2Line", "Empty collars hang in the alcoves. Others came before you.");
			return true;
		}
		if (LevelKey == TEXT("Lvl_Level3"))
		{
			Out.Title = LOCTEXT("Level3Title", "The Sepulchre Below");
			Out.Line = LOCTEXT("Level3Line", "The seal on the last door was cut from the outside.");
			return true;
		}
		return false;
	}

	FText GetDeathLine(const FString& LevelKey, int32 Seed)
	{
		static const FText Lines[] = {
			LOCTEXT("Death1", "The Hunger takes what you were carrying."),
			LOCTEXT("Death2", "You are emptied. Wake again."),
			LOCTEXT("Death3", "The dead keep their orders. You are not yet one of them."),
			LOCTEXT("Death4", "Nothing you took here is yours any longer."),
		};
		// the final layer gets its own voice, he is listening by then
		static const FText Deep[] = {
			LOCTEXT("DeathDeep1", "He felt you fall."),
			LOCTEXT("DeathDeep2", "Come closer. He is not finished with you."),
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
		case 1:  return LOCTEXT("Threat1", "The Hunger stirs.");
		case 3:  return LOCTEXT("Threat3", "Something below is pulling its soldiers harder.");
		case 6:  return LOCTEXT("Threat6", "The dead move as one now.");
		case 9:  return LOCTEXT("Threat9", "He knows you are coming.");
		default: return FText::GetEmpty();
		}
	}

	FText GetDevourLine(EDevourForm Order)
	{
		switch (Order)
		{
		case EDevourForm::Executioner: return LOCTEXT("DevourExec", "You take the headsman's name. The cut is yours.");
		case EDevourForm::Beast:       return LOCTEXT("DevourBeast", "You take the hunter's name. The hunger runs faster.");
		case EDevourForm::Mauler:      return LOCTEXT("DevourMauler", "You take the quarryman's name. The ground answers you.");
		case EDevourForm::Bulwark:     return LOCTEXT("DevourBulwark", "You take the warden's name. The gate is yours to keep.");
		default:                       return LOCTEXT("DevourBase", "You take a name. It does not fit yet.");
		}
	}

	FText GetSkipLine()
	{
		return LOCTEXT("Skip", "You let the captain rest. A vow settles on you.");
	}

	FText GetBossTitle() { return LOCTEXT("BossTitle", "THE DEVOURER"); }
	FText GetBossIntroLine() { return LOCTEXT("BossIntro", "The first Vessel, who was never emptied."); }
	FText GetBossPhaseTwoLine() { return LOCTEXT("BossPhase2", "The mask breaks. The Hunger wakes."); }
	FText GetBossFallsLine() { return LOCTEXT("BossFalls", "Here lies a Vessel who was never emptied."); }
}

#undef LOCTEXT_NAMESPACE
