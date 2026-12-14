#include "DevourEnemyProfile.h"

namespace
{
	FDevourSpecialSwing MakeSpecial(float Damage, float Radius, float Range, float Windup, float Knockback, float Cooldown)
	{
		FDevourSpecialSwing Swing;
		Swing.Damage = Damage;
		Swing.Radius = Radius;
		Swing.Range = Range;
		Swing.Windup = Windup;
		Swing.Knockback = Knockback;
		Swing.Cooldown = Cooldown;
		Swing.bEnabled = true;
		return Swing;
	}

	FDevourEnemyClassProfile MakeExecutioner()
	{
		// slow and heavy, the wide swing is the whole point
		FDevourEnemyClassProfile P;
		P.Damage = 1.6f;
		P.Speed = 0.85f;
		P.Range = 1.15f;
		P.Radius = 1.3f;
		P.Windup = 1.5f;
		P.Recovery = 1.2f;
		// the player-style circle reads badly on an enemy, so the aberration is a much bigger sweep, telegraphed and committed
		P.Special = MakeSpecial(1.6f, 2.8f, -1.0f, 1.5f, 1.0f, 6.0f);
		return P;
	}

	FDevourEnemyClassProfile MakeBeast()
	{
		// glass cannon that closes the gap with a lunge
		FDevourEnemyClassProfile P;
		P.Health = 0.7f;
		P.Damage = 0.9f;
		P.Speed = 1.35f;
		P.Windup = 0.6f;
		P.Recovery = 0.7f;
		P.bLunge = true;
		P.Special = MakeSpecial(1.3f, 1.0f, -1.0f, 0.5f, 1.0f, 4.0f);
		return P;
	}

	FDevourEnemyClassProfile MakeMauler()
	{
		// slow and heavy, the answer is to dodge the slow swing
		FDevourEnemyClassProfile P;
		P.Health = 2.0f;
		P.Damage = 1.5f;
		P.Speed = 0.7f;
		P.Radius = 1.4f;
		P.Windup = 1.4f;
		P.Recovery = 1.3f;
		// stomp centered on the enemy
		P.Special = MakeSpecial(1.6f, 2.6f, 0.0f, 1.6f, 1.0f, 8.0f);
		return P;
	}

	FDevourEnemyClassProfile MakeBulwark()
	{
		// blocks one frontal attack, then its guard is down for a few seconds. flank it or wait it out. the only class that knocks back
		FDevourEnemyClassProfile P;
		P.Health = 1.3f;
		P.Damage = 0.85f;
		P.Speed = 0.8f;
		// the elite pokes more often than other elites
		P.EliteAttackSpeed = 1.4f;
		P.bGuard = true;
		P.Knockback = 700.0f;
		P.Special = MakeSpecial(1.2f, 0.9f, -1.0f, 0.7f, 1.5f, 5.0f);
		return P;
	}
}

const FDevourEnemyClassProfile& FDevourEnemyClassProfile::ForClass(EDevourForm Class)
{
	static const FDevourEnemyClassProfile Neutral;
	static const FDevourEnemyClassProfile Executioner = MakeExecutioner();
	static const FDevourEnemyClassProfile Beast = MakeBeast();
	static const FDevourEnemyClassProfile Mauler = MakeMauler();
	static const FDevourEnemyClassProfile Bulwark = MakeBulwark();

	switch (Class)
	{
	case EDevourForm::Executioner: return Executioner;
	case EDevourForm::Beast:       return Beast;
	case EDevourForm::Mauler:      return Mauler;
	case EDevourForm::Bulwark:     return Bulwark;
	default:                       return Neutral;
	}
}
