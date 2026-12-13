#pragma once

#include "CoreMinimal.h"

enum class EDevourBotSkill : uint8
{
	Novice,
	Skilled,
	Master
};

// how human the bot is. none of these touch the game's numbers, only how well it plays them
struct FDevourBotProfile
{
	// seconds before a telegraph registers, give or take ReactionJitter
	float Reaction = 0.3f;
	float ReactionJitter = 0.1f;
	/** chance a noticed telegraph gets respected at all */
	float DodgeChance = 0.7f;
	/** chance to reach for the roll when walking out won't make it */
	float RollChance = 0.7f;
	/** rolls so the i-frames cover the hit, instead of panic rolling on sight */
	bool bTimesRolls = true;
	/** camera turn speed */
	float TurnRate = 450.0f;
	/** degrees of slop on where it aims */
	float AimError = 8.0f;
	/** pause between one swing ending and the next click */
	float HesitateMin = 0.08f;
	float HesitateMax = 0.2f;
	/** keeps mashing into the next combo step even with a hit coming */
	bool bGreedy = false;
	/** seconds between looking at the form keys */
	float FormThink = 1.5f;
	/** picks forms and aberrations for the situation, not at random */
	bool bPicksCounters = true;
	/** swaps between every learned aberration as cooldowns allow */
	bool bRotatesAberrations = false;
	/** chance per think to press the aberration when it is ready */
	float AberrationChance = 0.7f;
	/** goes for the boss's soft back, backs off when nearly dead */
	bool bPositions = false;
	/** won't eat with something in its face */
	bool bDevoursSafely = true;
	/** skips corpses once that rank is maxed, for the damage buff */
	bool bSkipsMaxedRanks = true;

	static FDevourBotProfile For(EDevourBotSkill Skill)
	{
		FDevourBotProfile P;
		if (Skill == EDevourBotSkill::Novice)
		{
			P.Reaction = 0.55f;
			P.ReactionJitter = 0.18f;
			P.DodgeChance = 0.4f;
			P.RollChance = 0.3f;
			P.bTimesRolls = false;
			P.TurnRate = 240.0f;
			P.AimError = 18.0f;
			P.HesitateMin = 0.2f;
			P.HesitateMax = 0.6f;
			P.bGreedy = true;
			P.FormThink = 20.0f;
			P.bPicksCounters = false;
			P.AberrationChance = 0.25f;
			P.bDevoursSafely = false;
			P.bSkipsMaxedRanks = false;
		}
		else if (Skill == EDevourBotSkill::Master)
		{
			P.Reaction = 0.22f;
			P.ReactionJitter = 0.05f;
			P.DodgeChance = 0.93f;
			P.RollChance = 0.95f;
			P.TurnRate = 720.0f;
			P.AimError = 3.0f;
			P.HesitateMin = 0.0f;
			P.HesitateMax = 0.05f;
			P.FormThink = 0.5f;
			P.bRotatesAberrations = true;
			P.AberrationChance = 1.0f;
			P.bPositions = true;
		}
		return P;
	}

	static const TCHAR* Name(EDevourBotSkill Skill)
	{
		switch (Skill)
		{
		case EDevourBotSkill::Novice: return TEXT("Novice");
		case EDevourBotSkill::Master: return TEXT("Master");
		default:                      return TEXT("Skilled");
		}
	}
};
