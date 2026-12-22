#include "PvP/BSPvpEconomy.h"

#include <cmath>

namespace BSPvpEconomyImpl
{
	/** round() de Godot : moitié loin de zéro. */
	int32 RoundHalfAway(double V)
	{
		return V >= 0.0 ? static_cast<int32>(V + 0.5) : -static_cast<int32>(-V + 0.5);
	}

	/** Budget et s(w) en double, comme les flottants de GDScript : un prix pile sur ,5 (Champion, vague 14 : 53,5) doit
	 * s'arrondir comme dans Godot. */
	double BudgetD(int32 W, const FBSPvpEconomyConfig& Cfg)
	{
		const int64 D = FMath::Max(W - Cfg.LateFromWave, 0);
		return Cfg.BudgetBase + Cfg.BudgetGrowth * static_cast<double>(W - 1) + Cfg.BudgetGrowthLate * static_cast<double>(D * D);
	}
	double ScaleD(int32 W, const FBSPvpEconomyConfig& Cfg)
	{
		const double Base = BudgetD(1, Cfg);
		return Base != 0.0 ? BudgetD(FMath::Max(W, 1), Cfg) / Base : 1.0;
	}
}

float BSPvpEconomy::WaveBudget(int32 W, const FBSPvpEconomyConfig& Cfg)
{
	return static_cast<float>(BSPvpEconomyImpl::BudgetD(W, Cfg));
}

float BSPvpEconomy::Scale(int32 W, const FBSPvpEconomyConfig& Cfg)
{
	return static_cast<float>(BSPvpEconomyImpl::ScaleD(W, Cfg));
}

float BSPvpEconomy::KillRancune(float Xp, bool bElite, float AgeS, const FBSPvpEconomyConfig& Cfg)
{
	const float Window = bElite ? Cfg.RancuneFreshEliteS : Cfg.RancuneFreshS;
	const float Fresh = 1.f + Cfg.RancuneFreshBonus * FMath::Max(0.f, 1.f - AgeS / Window);
	return Xp * (bElite ? Cfg.RancuneEliteMult : 1.f) * Fresh;
}

float BSPvpEconomy::CleanWaveBonus(float KillSum, float ClearedAfterS, const FBSPvpEconomyConfig& Cfg)
{
	if (ClearedAfterS > Cfg.RancuneCleanS)
	{
		return 0.f;
	}
	return Cfg.RancuneCleanBonus * KillSum;
}

int32 BSPvpEconomy::SendPrice(const FString& Kind, int32 W, const FBSPvpEconomyConfig& Cfg)
{
	return BSPvpEconomyImpl::RoundHalfAway(static_cast<double>(BSPvpFindNamed(Cfg.TrollCosts, Kind, 0.f)) * BSPvpEconomyImpl::ScaleD(W, Cfg));
}

int32 BSPvpEconomy::SendUnits(const FString& Kind, int32 W, const FBSPvpEconomyConfig& Cfg)
{
	const float N0 = BSPvpFindNamed(Cfg.SendUnits, Kind, 1.f);
	return BSPvpEconomyImpl::RoundHalfAway(static_cast<double>(N0) * std::sqrt(BSPvpEconomyImpl::ScaleD(W, Cfg)));
}

bool BSPvpEconomy::SendUnlocked(const FString& Kind, float TimeS, const FBSPvpEconomyConfig& Cfg)
{
	float At = Cfg.UnlockSmallS;
	if (Kind == FString(TEXT("miniboss")))
	{
		At = Cfg.UnlockMinibossS;
	}
	else if (Kind == FString(TEXT("champion")))
	{
		At = Cfg.UnlockChampionS;
	}
	return TimeS >= At;
}

bool BSPvpEconomy::SendAllowed(const TArray<float>& RecentTimes, float NowS, int32 AliveAfter, const FBSPvpEconomyConfig& Cfg)
{
	int32 Recent = 0;
	for (const float Time : RecentTimes)
	{
		if (NowS - Time < 60.f)
		{
			++Recent;
		}
	}
	return Recent < Cfg.TrollMaxPer60s && AliveAfter <= Cfg.MaxSentAlive;
}

bool BSPvpEconomy::SendFits(int32 Units, int32 Room)
{
	return Units <= 0 || Room < 0 || Units <= Room;
}

float BSPvpEconomy::LeadIndex(float CoreA, float CoreB, float LevelA, float LevelB, const FBSPvpEconomyConfig& Cfg)
{
	return (CoreA - CoreB) + Cfg.LeadLevelWeight * (LevelA - LevelB);
}

int32 BSPvpEconomy::LeadTier(float Delta, int32 PreviousTier, const FBSPvpEconomyConfig& Cfg)
{
	int32 Tier = FMath::Clamp(PreviousTier, 0, 2);
	while (Tier < 2 && Delta >= Cfg.LeadEntry[Tier])
	{
		++Tier;
	}
	while (Tier > 0 && Delta < Cfg.LeadExit[Tier - 1])
	{
		--Tier;
	}
	return Tier;
}

float BSPvpEconomy::Bounty(int32 Tier, float PricePaid, float BountyPaid60s, float OwnIncome60s, const FBSPvpEconomyConfig& Cfg)
{
	const float Kappa = Cfg.CatchupBounty[FMath::Clamp(Tier, 0, 2)];
	const float Room = FMath::Max(Cfg.CatchupBountyCap * OwnIncome60s - BountyPaid60s, 0.f);
	return FMath::Min(Kappa * PricePaid, Room);
}
