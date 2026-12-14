#pragma once

#include "CoreMinimal.h"
#include "DevourFormComponent.h"

// elite only swing (the aberration), numbers are multipliers on the enemy's own final attack
struct FDevourSpecialSwing
{
	float Damage = 1.0f;
	float Radius = 1.0f;
	/** absolute reach in cm before size scaling, negative keeps the normal one. 0 centers the hit on the enemy */
	float Range = -1.0f;
	float Windup = 1.0f;
	/** multiplier on the class knockback, so a class with none stays at none */
	float Knockback = 1.0f;
	float Cooldown = 6.0f;
	bool bEnabled = false;
};

// what a class changes on an enemy, as multipliers on whatever the enemy already has
// so bp tuning still counts. the table lives in the cpp
struct FDevourEnemyClassProfile
{
	float Health = 1.0f;
	float Damage = 1.0f;
	float Speed = 1.0f;
	float Range = 1.0f;
	float Radius = 1.0f;
	float Windup = 1.0f;
	float Recovery = 1.0f;
	/** elite only, above 1 swings more often. shortens the auto interval and recovery, not the wind-up */
	float EliteAttackSpeed = 1.0f;
	/** absolute impulse in cm/s, replaces the enemy's own. only bulwark sets it, every other class stays 0 */
	float Knockback = 0.0f;

	bool bGuard = false;
	bool bLunge = false;

	/** the aberration. only elites ever get to use it, a regular enemy's auto attack is its whole kit */
	FDevourSpecialSwing Special;

	/** classes come from GrantedForm, base and anything unknown gets the neutral profile */
	static const FDevourEnemyClassProfile& ForClass(EDevourForm Class);
};
