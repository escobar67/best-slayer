#include "PvP/BSPvpDuelGuard.h"

#include "PvP/BSPvpCombatRules.h"

namespace BSPvpDuelGuardImpl
{
	int32 Ticks(float Seconds)
	{
		return FMath::Max(FMath::RoundToInt(Seconds * static_cast<float>(FBSPvpDuelGuard::Tps)), 0);
	}
}

void FBSPvpDuelGuard::Respawn(int32 Tick, const FBSPvpCombatConfig& Cfg)
{
	SafeUntil = Tick + BSPvpDuelGuardImpl::Ticks(Cfg.SpawnInvulnS);
	SpawnUntil = Cfg.bSpawnInvulnBreaks ? SafeUntil : 0;
	WoundUntil = 0;
	bWasCasting = false;
}

bool FBSPvpDuelGuard::Watch(const FBSHeroDuelState& State, int32 Tick, const FBSPvpCombatConfig& Cfg)
{
	bool bBroken = false;
	if (Tick < SpawnUntil && State.bActing)
	{
		SafeUntil = 0;
		SpawnUntil = 0;
		bBroken = true;
	}
	const bool bCasting = State.UltElapsedTicks >= 0;
	if (bWasCasting && !bCasting && !State.bDead)
	{
		SafeUntil = FMath::Max(SafeUntil, Tick + BSPvpCombatRules::UltInvulnTicks(State.UltWindupS, State.UltInvulnS, Tps, Cfg).AfterTicks);
	}
	bWasCasting = bCasting;
	return bBroken;
}

bool FBSPvpDuelGuard::Blocks(const FBSHeroDuelState& State, int32 Tick, const FBSPvpCombatConfig& Cfg) const
{
	if (State.bDead || Tick < SafeUntil || (!Cfg.bMonsterIframesSeparate && State.bSoloInvulnerable))
	{
		return true;
	}
	if (State.bDashStrike)
	{
		return Cfg.bDashStrikeInvulnerable;
	}
	if (State.DashAgeTicks >= 0 && BSPvpCombatRules::DashInvulnerable(State.DashAgeTicks, Cfg))
	{
		return true;
	}
	return State.bLungeGuard
		|| (State.UltElapsedTicks >= 0 && State.UltElapsedTicks < BSPvpCombatRules::UltInvulnTicks(State.UltWindupS, State.UltInvulnS, Tps, Cfg).BeforeTicks);
}

void FBSPvpDuelGuard::Struck(int32 Tick, const FBSPvpCombatConfig& Cfg)
{
	WoundUntil = Tick + BSPvpDuelGuardImpl::Ticks(Cfg.HealWoundTimeS);
	SafeUntil = FMath::Max(SafeUntil, Tick + Cfg.HitInvulnTicks);
}

void FBSPvpDuelGuard::Spared(int32 Tick, const FBSPvpCombatConfig& Cfg)
{
	SafeUntil = FMath::Max(SafeUntil, Tick + BSPvpDuelGuardImpl::Ticks(Cfg.LastBreathInvulnS));
}

float FBSPvpDuelGuard::HealShare(int32 Tick, const FBSPvpCombatConfig& Cfg) const
{
	return Tick < WoundUntil ? Cfg.HealWoundMult : 1.f;
}
