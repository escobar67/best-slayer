#include "PvP/BSDebordementRules.h"

namespace BSDebordementRulesImpl
{
	/** « Pas de plafond » (INF de Godot) : plus grand que toute perte possible. */
	constexpr float NoCapPerS = 1.0e30f;
}

EBSPvpTeam BSDebordementRules::Other(EBSPvpTeam Team)
{
	return Team == EBSPvpTeam::Rouge ? EBSPvpTeam::Bleu : EBSPvpTeam::Rouge;
}

float BSDebordementRules::Side(EBSPvpTeam Team)
{
	return Team == EBSPvpTeam::Rouge ? -1.f : 1.f;
}

EBSPvpZone BSDebordementRules::ZoneOf(const FVector2D& Ground, const FBSDebordementConfig& Cfg)
{
	if (Ground.Size() < Cfg.PitRadius)
	{
		return EBSPvpZone::Centre;
	}
	return Ground.X < 0.0 ? EBSPvpZone::Rouge : EBSPvpZone::Bleu;
}

bool BSDebordementRules::Sees(EBSPvpTeam Half, const FVector2D& Ground, const FBSDebordementConfig& Cfg)
{
	return ZoneOf(Ground, Cfg) == (Half == EBSPvpTeam::Rouge ? EBSPvpZone::Rouge : EBSPvpZone::Bleu);
}

bool BSDebordementRules::SparedByBlast(bool bSent, EBSPvpTeam Sender, EBSPvpTeam Hero)
{
	return bSent && Sender == Hero;
}

FVector2D BSDebordementRules::Mirror(const FVector2D& Ground)
{
	return FVector2D(-Ground.X, Ground.Y);
}

FVector2D BSDebordementRules::Fold(const FVector2D& Ground, EBSPvpTeam Team, const FBSDebordementConfig& Cfg, float Half)
{
	const double Inner = Cfg.SpawnWallClear;
	const double Outer = Half - Cfg.SpawnEdge;
	const double X = FMath::Clamp(FMath::Abs(Ground.X), Inner, Outer) * Side(Team);
	double Z = FMath::Clamp(Ground.Y, -Outer, Outer);
	const double Keep = Cfg.PitRadius + Cfg.SpawnPitClear;
	if (FVector2D(X, Z).Size() < Keep)
	{
		const double Dz = FMath::Sqrt(static_cast<float>(FMath::Max(Keep * Keep - X * X, 0.0)));
		Z = Z >= 0.0 ? Dz : -Dz;
	}
	return FVector2D(X, Z);
}

FVector2D BSDebordementRules::FanalPos(EBSPvpTeam Team, const FBSDebordementConfig& Cfg)
{
	return FVector2D(Cfg.FanalX * Side(Team), 0.0);
}

float BSDebordementRules::FanalReach(const FBSDebordementConfig& Cfg)
{
	float Reach = Cfg.FanalRadius;
	if (Cfg.bHasStirrups)
	{
		Reach = FMath::Max(Reach, Cfg.StirrupRadius + Cfg.StirrupDepth * 0.5f);
	}
	return Reach;
}

float BSDebordementRules::FacingWallYaw(EBSPvpTeam Team)
{
	return PI * 0.5f * Side(Team);
}

TArray<FVector2D> BSDebordementRules::SpawnPoints(EBSPvpTeam Team, int32 Count, const FBSDebordementConfig& Cfg)
{
	TArray<FVector2D> Out;
	const double X = Cfg.SpawnX * Side(Team);
	for (int32 I = 0; I < Count; ++I)
	{
		Out.Add(FVector2D(X, (static_cast<double>(I) - static_cast<double>(Count - 1) * 0.5) * Cfg.SpawnSpread));
	}
	return Out;
}

FBSBreachState BSDebordementRules::BreachState(float T, const FBSDebordementConfig& Cfg)
{
	// Même parcours que Godot : liste des ouvertures jusqu'à T + every + sudden_every, en doubles (flottants de GDScript).
	const double First = Cfg.BreachFirstS;
	const double Every = Cfg.BreachEveryS;
	const double Dur = Cfg.BreachDurationS;
	const double SuddenAt = Cfg.SuddenDeathS;
	const double SuddenEvery = Cfg.BreachSuddenEveryS;
	const double Now = T;
	TArray<double> Opens;
	// garde-fou : des pas nuls ou négatifs ne doivent pas boucler sans fin (Godot bouclerait)
	if (Every > 0.0 && SuddenEvery > 0.0)
	{
		double S = First;
		while (S <= Now + Every + SuddenEvery)
		{
			Opens.Add(S);
			S += S >= SuddenAt ? SuddenEvery : Every;
		}
	}
	int32 Index = -1;
	for (int32 I = 0; I < Opens.Num(); ++I)
	{
		if (Opens[I] <= Now)
		{
			Index = I;
		}
	}
	FBSBreachState Out;
	Out.Index = Index;
	Out.bOpen = Index >= 0 && Now < Opens[Index] + Dur;
	const double NextOpen = Opens.IsValidIndex(Index + 1) ? Opens[Index + 1] : BSDebordementRulesImpl::NoCapPerS;
	Out.OpensAt = static_cast<float>(Index >= 0 ? Opens[Index] : First);
	Out.ClosesAt = static_cast<float>(Index >= 0 ? Opens[Index] + Dur : First + Dur);
	Out.NextOpen = static_cast<float>(Index >= 0 ? NextOpen : First);
	Out.bWarn = !Out.bOpen && (Index >= 0 ? NextOpen : First) - Now <= Cfg.BreachWarnS;
	return Out;
}

float BSDebordementRules::OverflowThreshold(float SuddenElapsedS, const FBSDebordementConfig& Cfg)
{
	const float Base = Cfg.OverflowThreshold;
	const float Drop = Cfg.SuddenThresholdDropPerMin * FMath::Max(SuddenElapsedS, 0.f) / 60.f;
	return FMath::Max(FMath::Min(Base, Cfg.SuddenThresholdFloor), Base - Drop);
}

float BSDebordementRules::OverflowCapPerS(bool bSudden, const FBSDebordementConfig& Cfg, bool* bHasCap)
{
	const bool bHas = bSudden ? Cfg.bHasSuddenCap : Cfg.bHasOverflowCap;
	if (bHasCap)
	{
		*bHasCap = bHas;
	}
	if (!bHas)
	{
		return BSDebordementRulesImpl::NoCapPerS;
	}
	return (bSudden ? Cfg.SuddenCapPerMin : Cfg.OverflowCapPerMin) * Cfg.FanalHealth / 60.f;
}

float BSDebordementRules::SuddenDrainPerS(bool bSudden, const FBSDebordementConfig& Cfg)
{
	return bSudden ? Cfg.SuddenDrainPerMin * Cfg.FanalHealth / 60.f : 0.f;
}

float BSDebordementRules::Pressure(float WeightedAlive, float Threshold)
{
	if (Threshold <= 0.f)
	{
		return WeightedAlive > 0.f ? 1.f : 0.f;
	}
	return FMath::Max(WeightedAlive, 0.f) / Threshold;
}

float BSDebordementRules::OverflowLossPerS(float WeightedAlive, bool bSudden, const FBSDebordementConfig& Cfg, float SuddenElapsedS)
{
	const float Excess = FMath::Max(0.f, WeightedAlive - OverflowThreshold(bSudden ? SuddenElapsedS : 0.f, Cfg));
	float Loss = Cfg.OverflowPerEnemyS * Excess;
	if (bSudden)
	{
		Loss = Loss * Cfg.SuddenDeathMult + SuddenDrainPerS(true, Cfg);
	}
	return FMath::Min(Loss, OverflowCapPerS(bSudden, Cfg));
}

float BSDebordementRules::OverflowWeight(bool bElite, bool bMiniboss, const FBSDebordementConfig& Cfg)
{
	if (bMiniboss)
	{
		return Cfg.OverflowWeightMiniboss;
	}
	return bElite ? Cfg.OverflowWeightElite : 1.f;
}

float BSDebordementRules::HeroHitLoss(bool bDefended, const FBSDebordementConfig& Cfg)
{
	return Cfg.HeroHitLoss * (bDefended ? Cfg.DefendedMult : 1.f);
}

float BSDebordementRules::ApplyLoss(float Hp, float Loss, float MaxHp, float T, const FBSDebordementConfig& Cfg)
{
	float After = FMath::Max(0.f, Hp - Loss);
	if (T < Cfg.OpeningFanalUntilS)
	{
		After = FMath::Max(After, FMath::Min(Hp, Cfg.OpeningFanalFloor * MaxHp));
	}
	return After;
}

EBSPvpWinner BSDebordementRules::WinnerOnTimeout(float RatioRouge, float RatioBleu)
{
	// is_equal_approx de Godot : égal, ou écart < 1e-5 × |a| (au moins 1e-5)
	const float Tolerance = FMath::Max(1.0e-5f * FMath::Abs(RatioRouge), 1.0e-5f);
	if (RatioRouge == RatioBleu || FMath::Abs(RatioRouge - RatioBleu) < Tolerance)
	{
		return EBSPvpWinner::Nul;
	}
	return RatioRouge > RatioBleu ? EBSPvpWinner::Rouge : EBSPvpWinner::Bleu;
}

EBSPvpWinner BSDebordementRules::WinnerOnFall(bool bRougeFell, bool bBleuFell)
{
	if (bRougeFell == bBleuFell)
	{
		return EBSPvpWinner::Nul;
	}
	return bRougeFell ? EBSPvpWinner::Bleu : EBSPvpWinner::Rouge;
}

FBSFallVerdict BSDebordementRules::FallVerdict(float RougeFellAt, float BleuFellAt, float Now, const FBSDebordementConfig& Cfg)
{
	FBSFallVerdict Out;
	const bool bRed = RougeFellAt >= 0.f;
	const bool bBlue = BleuFellAt >= 0.f;
	if (!bRed && !bBlue)
	{
		return Out;
	}
	if (bRed && bBlue)
	{
		const float Gap = BleuFellAt - RougeFellAt;
		Out.bDecided = true;
		if (FMath::Abs(Gap) > Cfg.DrawWindowS)
		{
			Out.Winner = Gap > 0.f ? EBSPvpWinner::Bleu : EBSPvpWinner::Rouge;
		}
		return Out;
	}
	const float FirstAt = bRed ? RougeFellAt : BleuFellAt;
	if (Now - FirstAt < Cfg.DrawWindowS)
	{
		return Out;
	}
	Out.bDecided = true;
	Out.Winner = bRed ? EBSPvpWinner::Bleu : EBSPvpWinner::Rouge;
	return Out;
}

float BSDebordementRules::RespawnMult(bool bSudden, bool bBreachOpen, const FBSDebordementConfig& Cfg)
{
	float M = 1.f;
	if (bSudden)
	{
		M *= Cfg.SuddenRespawnMult;
	}
	if (bBreachOpen)
	{
		M *= Cfg.BreachRespawnMult;
	}
	return M;
}

EBSPvpResult BSDebordementRules::ResultFor(EBSPvpWinner Winner, EBSPvpTeam Team)
{
	if (Winner == EBSPvpWinner::Nul)
	{
		return EBSPvpResult::Draw;
	}
	const EBSPvpWinner Mine = Team == EBSPvpTeam::Rouge ? EBSPvpWinner::Rouge : EBSPvpWinner::Bleu;
	return Winner == Mine ? EBSPvpResult::Won : EBSPvpResult::Lost;
}

FBSPressureNotches BSDebordementRules::PressureNotches(float WeightedAlive, float ThresholdNow, const FBSDebordementConfig& Cfg)
{
	FBSPressureNotches Out;
	Out.Total = FMath::Max(FMath::TruncToInt(Cfg.OverflowThreshold), 1);
	Out.Limit = FMath::Clamp(FMath::CeilToInt(ThresholdNow), 0, Out.Total);
	// roundi de Godot (moitié loin de zéro), puis borné à 0
	const int32 Rounded = WeightedAlive >= 0.f ? static_cast<int32>(WeightedAlive + 0.5f) : -static_cast<int32>(-WeightedAlive + 0.5f);
	const int32 N = FMath::Max(Rounded, 0);
	Out.Filled = FMath::Min(N, Out.Limit);
	Out.Over = FMath::Max(N - Out.Limit, 0);
	Out.bOverflowing = static_cast<float>(N) > ThresholdNow;
	Out.Count = N;
	return Out;
}

int32 BSDebordementRules::CentreBossSlot(float OpensAt, const FBSDebordementConfig& Cfg)
{
	for (int32 I = 0; I < Cfg.BossBreachesS.Num(); ++I)
	{
		if (FMath::Abs(Cfg.BossBreachesS[I] - OpensAt) < 1.f)
		{
			return I;
		}
	}
	return -1;
}

float BSDebordementRules::CentreBossHp(float HOfW, const FBSDebordementConfig& Cfg)
{
	return Cfg.BossHpPerH * FMath::Max(HOfW, 1.f);
}

EBSPvpWinner BSDebordementRules::CentreBossWinner(float DamageRouge, float DamageBleu, EBSPvpWinner LastTeam, const FBSDebordementConfig& Cfg)
{
	if (DamageRouge <= 0.f && DamageBleu <= 0.f)
	{
		return EBSPvpWinner::Nul;
	}
	if (FMath::Abs(DamageRouge - DamageBleu) <= Cfg.CentreTieRatio * FMath::Max(DamageRouge, DamageBleu) && LastTeam != EBSPvpWinner::Nul)
	{
		return LastTeam;
	}
	return DamageRouge >= DamageBleu ? EBSPvpWinner::Rouge : EBSPvpWinner::Bleu;
}

FBSCentreBossReward BSDebordementRules::CentreBossReward(float SOfW, int32 WinnerTier, float LeadIndex, const FBSDebordementConfig& Cfg)
{
	FBSCentreBossReward Out;
	Out.Rancune = Cfg.BossRancune * SOfW;
	Out.Repair = Cfg.BossRepair;
	if (WinnerTier >= 2)
	{
		Out.Rancune *= Cfg.CentreLeadRancuneMult;
		Out.Repair = 0.f;
	}
	else if (LeadIndex <= Cfg.CentreBehindIndex)
	{
		Out.Rancune *= Cfg.CentreBehindRancuneMult;
	}
	return Out;
}

float BSDebordementRules::CentreBossPartial(float TeamDamage, float BossMaxHp, float SOfW, const FBSDebordementConfig& Cfg)
{
	const float Full = Cfg.BossRancune * SOfW * Cfg.CentrePartialRancuneMult;
	const float Share = BossMaxHp > 0.f ? FMath::Clamp(TeamDamage / BossMaxHp, 0.f, 1.f) : 0.f;
	return Full * Share;
}
