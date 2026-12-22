#include "PvP/BSPvpCombatRules.h"

namespace BSPvpCombatRulesImpl
{
	/** roundi() de Godot : moitié loin de zéro. */
	int32 RoundHalfAwayInt(double V)
	{
		return V >= 0.0 ? static_cast<int32>(V + 0.5) : -static_cast<int32>(-V + 0.5);
	}
}

float BSPvpCombatRules::ArmorReduction(float Armor, const FBSPvpCombatConfig& Cfg)
{
	const float A = FMath::Max(Armor, 0.f);
	const float Den = A + Cfg.ArmorK;
	return Den > 0.f ? FMath::Min(A / Den, Cfg.ArmorCap) : 0.f;
}

float BSPvpCombatRules::ScaleDamage(float Raw, const FString& AttackerHero, const FString& VictimHero, float VictimArmor, const FBSPvpCombatConfig& Cfg)
{
	const float Dealt = BSPvpFindNamed(Cfg.HeroDamageDealt, AttackerHero, 1.f);
	const float Taken = BSPvpFindNamed(Cfg.HeroDamageTaken, VictimHero, 1.f);
	return Raw * Cfg.DamageScale * Dealt * Taken * (1.f - ArmorReduction(VictimArmor, Cfg));
}

float BSPvpCombatRules::Power(float B, const FBSPvpCombatConfig& Cfg)
{
	if (B <= 0.f)
	{
		return 1.f + FMath::Max(B, Cfg.PowerFloor);
	}
	return 1.f + B / (1.f + B / Cfg.PowerSoftCapK);
}

float BSPvpCombatRules::Soften(float Raw, float MaxHealth, bool bUltimate, const FBSPvpCombatConfig& Cfg)
{
	const float Soft = Cfg.HitSoftShare * MaxHealth;
	const float Cap = (bUltimate ? Cfg.UltCapShare : Cfg.HitCapShare) * MaxHealth;
	float Out = Raw;
	if (Raw > Soft)
	{
		Out = Soft + Cfg.HitExcessRatio * (Raw - Soft);
	}
	return FMath::Min(Out, Cap);
}

TArray<int32> BSPvpCombatRules::ControlsInWindow(const TArray<int32>& Ticks, int32 Tick, int32 Tps, const FBSPvpCombatConfig& Cfg)
{
	const int32 Window = BSPvpCombatRulesImpl::RoundHalfAwayInt(static_cast<double>(Cfg.TenacityWindowS) * Tps);
	TArray<int32> Out;
	for (const int32 T : Ticks)
	{
		if (Tick - T < Window && T <= Tick)
		{
			Out.Add(T);
		}
	}
	return Out;
}

float BSPvpCombatRules::TenacityFactor(int32 K, const FBSPvpCombatConfig& Cfg)
{
	if (K >= Cfg.TenacityImmuneFrom)
	{
		return 0.f;
	}
	return FMath::Pow(Cfg.TenacityFactor, static_cast<float>(FMath::Max(K, 0)));
}

int32 BSPvpCombatRules::TenacityTicks(int32 Base, int32 K, const FBSPvpCombatConfig& Cfg)
{
	return BSPvpCombatRulesImpl::RoundHalfAwayInt(static_cast<double>(Base) * TenacityFactor(K, Cfg));
}

bool BSPvpCombatRules::IsHeavy(float Damage, float MaxHealth, const FBSPvpCombatConfig& Cfg)
{
	return Damage >= Cfg.InterruptMinShare * MaxHealth;
}

float BSPvpCombatRules::Knockback(float K, const FBSPvpCombatConfig& Cfg)
{
	return FMath::Min(FMath::Max(K, 0.f) * Cfg.KnockbackMult, Cfg.KnockbackMax);
}

bool BSPvpCombatRules::DashInvulnerable(int32 AgeTicks, const FBSPvpCombatConfig& Cfg)
{
	return AgeTicks < Cfg.DashInvulnTicks;
}

FBSPvpUltInvuln BSPvpCombatRules::UltInvulnTicks(float WindupS, float InvulnS, int32 Tps, const FBSPvpCombatConfig& Cfg)
{
	const float WindupMax = Cfg.UltInvulnWindupMaxS;
	const float Before = FMath::Min(FMath::Max(WindupS, 0.f), WindupMax);
	float After = FMath::Clamp(InvulnS - WindupS, 0.f, FMath::Max(Cfg.UltInvulnTotalMaxS - Before, 0.f));
	if (WindupS > WindupMax)
	{
		After = 0.f;
	}
	FBSPvpUltInvuln Out;
	Out.BeforeTicks = BSPvpCombatRulesImpl::RoundHalfAwayInt(static_cast<double>(Before) * Tps);
	Out.AfterTicks = BSPvpCombatRulesImpl::RoundHalfAwayInt(static_cast<double>(After) * Tps);
	return Out;
}

float BSPvpCombatRules::PowerFactor(float B, float BCad, const FBSPvpCombatConfig& Cfg)
{
	const float Cad = Cfg.bPowerIncludesCadence ? FMath::Max(BCad, 0.f) : 0.f;
	return Power(B + Cad, Cfg) / (1.f + Cad);
}

float BSPvpCombatRules::ExecutionFactor(bool bEmpowered, bool bUltimate, const FBSPvpCombatConfig& Cfg)
{
	const float X = FMath::Min(1.f + (bEmpowered ? Cfg.ReadDodgeDamageBonus : 0.f), Cfg.ExecutionBonusMax);
	return X * (bUltimate ? Cfg.UltDamageMult : 1.f);
}

float BSPvpCombatRules::CritKeepChance(float CritChance, const FBSPvpCombatConfig& Cfg)
{
	const float Cap = Cfg.CritChanceMax;
	return (CritChance <= Cap || CritChance <= 0.f) ? 1.f : Cap / CritChance;
}

float BSPvpCombatRules::UltPoints(float Damage, float MaxHealth, float PerShare)
{
	if (Damage <= 0.f || MaxHealth <= 0.f || PerShare <= 0.f)
	{
		return 0.f;
	}
	return Damage / MaxHealth / PerShare;
}

float FBSPvpSalvoTracker::Add(float Packet, float MaxHealth, bool bUltimate, const FBSPvpCombatConfig& Cfg)
{
	RawSum += Packet;
	const float Total = BSPvpCombatRules::Soften(RawSum, MaxHealth, bUltimate, Cfg);
	const float Delta = FMath::Max(Total - KeptSum, 0.f);
	KeptSum += Delta;
	return Delta;
}

float FBSPvpBurstWindow::Admit(float Packet, int32 Tick, float MaxHealth, const FBSPvpCombatConfig& Cfg)
{
	const int32 Window = Cfg.HeroBurstWindowTicks;
	// entrées sorties de la fenêtre glissante : purgées (sinon la liste grossit toute la partie)
	Entries.RemoveAll([Tick, Window](const FEntry& E) { return Tick - E.Tick >= Window; });
	float LostSum = 0.f;
	for (const FEntry& E : Entries)
	{
		LostSum += E.Lost;
	}
	const float Room = FMath::Max(Cfg.HeroBurstCapPerS * MaxHealth - LostSum, 0.f);
	const float Kept = FMath::Min(Packet, Room);
	if (Kept > 0.f)
	{
		FEntry& Entry = Entries.AddDefaulted_GetRef();
		Entry.Tick = Tick;
		Entry.Lost = Kept;
	}
	return Kept;
}
