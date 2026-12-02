#include "DevourLore.h"

#define LOCTEXT_NAMESPACE "DevourLore"

namespace DevourLore
{
	bool GetLevelCard(const FString& LevelKey, FLevelCard& Out)
	{
		if (LevelKey == TEXT("Lvl_Tutorial"))
		{
			Out.Title = LOCTEXT("TutorialTitle", "The Wake");
			Out.Line = LOCTEXT("TutorialLine", "You do not remember lying down. The door is already open.");
			return true;
		}
		if (LevelKey == TEXT("Lvl_Level2"))
		{
			Out.Title = LOCTEXT("Level2Title", "The Garrison Halls");
			Out.Line = LOCTEXT("Level2Line", "Empty collars hang in the alcoves. Some are still warm.");
			return true;
		}
		if (LevelKey == TEXT("Lvl_Level3"))
		{
			Out.Title = LOCTEXT("Level3Title", "The Sepulchre Below");
			Out.Line = LOCTEXT("Level3Line", "The seal on the last door was cut from the outside. Something wanted you to hear it open.");
			return true;
		}
		return false;
	}

	FText GetDeathLine(const FString& LevelKey, int32 Seed)
	{
		static const FText Lines[] = {
			LOCTEXT("Death1", "The Hunger takes what you were carrying. It was hungry before you came."),
			LOCTEXT("Death2", "You are emptied. Wake again. It will not be the first time."),
			LOCTEXT("Death3", "The dead keep their orders. You are not yet one of them. Listen."),
			LOCTEXT("Death4", "Nothing you took here is yours any longer. Not even the dark."),
		};
		// the final layer gets its own voice, he is listening by then
		static const FText Deep[] = {
			LOCTEXT("DeathDeep1", "He felt you fall. He is smiling."),
			LOCTEXT("DeathDeep2", "Come closer. He has kept your place."),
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
		case 6:  return LOCTEXT("Threat6", "The dead move as one now. They are no longer looking for you. They are looking at you.");
		case 9:  return LOCTEXT("Threat9", "He knows you are coming. He has been counting your steps.");
		default: return FText::GetEmpty();
		}
	}

	FText GetDevourLine(EDevourForm Order)
	{
		switch (Order)
		{
		case EDevourForm::Executioner: return LOCTEXT("DevourExec", "You swallow the headsman's name. Your hands remember a cut you never made.");
		case EDevourForm::Beast:       return LOCTEXT("DevourBeast", "You swallow the hunter's name. Your limbs bend the wrong way, and run.");
		case EDevourForm::Mauler:      return LOCTEXT("DevourMauler", "You swallow the quarryman's name. The ground beneath you flinches.");
		case EDevourForm::Bulwark:     return LOCTEXT("DevourBulwark", "You swallow the warden's name. Something behind the gate stops knocking.");
		default:                       return LOCTEXT("DevourBase", "You swallow a name. It does not fit. It is still moving.");
		}
	}

	FText GetSkipLine()
	{
		return LOCTEXT("Skip", "You leave the captain whole. Something that was watching is not pleased.");
	}

	FText GetBossTitle() { return LOCTEXT("BossTitle", "THE DEVOURER"); }
	FText GetBossIntroLine() { return LOCTEXT("BossIntro", "The first Vessel. He was never emptied. He was only filled."); }
	FText GetBossPhaseTwoLine() { return LOCTEXT("BossPhase2", "The mask breaks. What was holding it shut was not the mask."); }
	FText GetBossFallsLine() { return LOCTEXT("BossFalls", "Here lies a Vessel who was never emptied. The quiet that follows is not peace."); }
}

#undef LOCTEXT_NAMESPACE
