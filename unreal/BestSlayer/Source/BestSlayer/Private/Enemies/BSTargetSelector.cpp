#include "Enemies/BSTargetSelector.h"

void FBSTargetSelector::RecordHit(int64 Key, double Now, double Amount)
{
	const double Before = DamageThreat(Key, Now);
	FThreat& Hero = Threats.FindOrAdd(Key);
	Hero.LastHitAt = Now;
	if (Cfg.DamageThreatBonus > 0.f && Amount > 0.0)
	{
		Hero.Damage = Before + Amount;
		Hero.DamageAt = Now;
	}
}

double FBSTargetSelector::DamageThreat(int64 Key, double Now) const
{
	const FThreat* Hero = Threats.Find(Key);
	if (!Hero || Hero->Damage <= 0.0)
	{
		return 0.0;
	}
	return Hero->Damage * FMath::Pow(0.5, FMath::Max(Now - Hero->DamageAt, 0.0) / FMath::Max(static_cast<double>(Cfg.DamageHalfLife), 0.01));
}

bool FBSTargetSelector::Taunts(const FBSTargetCandidate& Hero) const
{
	return Hero.bGuarding && Cfg.GuardThreatBonus > 0.f && Hero.DistanceM <= static_cast<double>(Cfg.GuardRadius);
}

double FBSTargetSelector::Score(const FBSTargetCandidate& Hero, double Now, double Top) const
{
	double Bonus = 0.0;
	if (const FThreat* Known = Threats.Find(Hero.Key); Known && Now - Known->LastHitAt <= static_cast<double>(Cfg.ThreatWindow))
	{
		Bonus = Cfg.ThreatBonus;
	}
	if (Cfg.DamageThreatBonus > 0.f && Top > 0.0)
	{
		Bonus += static_cast<double>(Cfg.DamageThreatBonus) * DamageThreat(Hero.Key, Now) / Top;
	}
	if (Taunts(Hero))
	{
		Bonus = FMath::Max(Bonus, static_cast<double>(Cfg.GuardThreatBonus));
	}
	return Hero.DistanceM - Bonus;
}

int64 FBSTargetSelector::Pick(const TArray<FBSTargetCandidate>& Heroes, double Now)
{
	double Top = 0.0;
	if (Cfg.DamageThreatBonus > 0.f)
	{
		for (const FBSTargetCandidate& Hero : Heroes)
		{
			Top = FMath::Max(Top, DamageThreat(Hero.Key, Now));
		}
	}
	const FBSTargetCandidate* Best = nullptr;
	double BestScore = 0.0;
	double CurrentScore = 0.0;
	bool bBestTaunts = false;
	bool bCurrentTaunts = false;
	bool bCurrentThere = false;
	for (const FBSTargetCandidate& Hero : Heroes)
	{
		const double S = Score(Hero, Now, Top);
		const bool bTaunts = Taunts(Hero);
		if (Hero.Key == Current)
		{
			bCurrentThere = true;
			CurrentScore = S;
			bCurrentTaunts = bTaunts;
		}
		const bool bTie = Best && FMath::Abs(S - BestScore) <= 1.e-5 * FMath::Max(FMath::Abs(S), 1.0);
		if (!Best || (bTaunts && !bBestTaunts)
			|| (bTaunts == bBestTaunts && (bTie ? Hero.Slot < Best->Slot : S < BestScore)))
		{
			Best = &Hero;
			BestScore = S;
			bBestTaunts = bTaunts;
		}
	}
	if (!Best)
	{
		Current = -1;
		return Current;
	}
	if (Best->Key == Current)
	{
		return Current;
	}
	const bool bProvoked = bBestTaunts && !bCurrentTaunts;
	const bool bEarned = bBestTaunts == bCurrentTaunts && BestScore < CurrentScore - static_cast<double>(Cfg.SwitchMargin)
		&& Now - LastSwitch >= static_cast<double>(Cfg.SwitchCooldown);
	if (!bCurrentThere || bProvoked || bEarned)
	{
		SwitchTo(Best->Key, Now); // cible perdue ou provocation : tout de suite
	}
	return Current;
}

void FBSTargetSelector::SwitchTo(int64 Key, double Now)
{
	Current = Key;
	LastSwitch = Now;
}
