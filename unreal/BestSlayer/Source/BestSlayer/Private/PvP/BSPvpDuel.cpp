#include "PvP/BSPvpDuel.h"

FBSPvpSalvoTracker& FBSPvpDuelVictim::SalvoFor(const FBSPvpDuelHit& Hit, int32 Tick, int32 Tps, const FBSPvpMatchConfig& Match)
{
	const int32 Window = FMath::TruncToInt((Hit.bUltimate ? Match.SalvoWindowUltS : Match.SalvoWindowS) * static_cast<float>(Tps));
	for (FSalvo& S : Salvos)
	{
		if (S.Slot == Hit.AttackerSlot && S.Tag == Hit.Tag && Tick - S.StartTick < Window)
		{
			return S.Tracker;
		}
	}
	// nouvelle salve : celle qu'elle remplace et les salves closes sortent de la liste
	const int32 Longest = FMath::TruncToInt(FMath::Max(Match.SalvoWindowS, Match.SalvoWindowUltS) * static_cast<float>(Tps));
	Salvos.RemoveAll([&Hit, Tick, Longest](const FSalvo& S)
	{
		return Tick - S.StartTick >= Longest || (S.Slot == Hit.AttackerSlot && S.Tag == Hit.Tag);
	});
	FSalvo& Added = Salvos.AddDefaulted_GetRef();
	Added.Slot = Hit.AttackerSlot;
	Added.Tag = Hit.Tag;
	Added.StartTick = Tick;
	return Added.Tracker;
}

FBSPvpDuelOutcome FBSPvpDuelVictim::Take(const FBSPvpDuelHit& Hit, float MaxHealth, int32 Tick, int32 Tps, const FBSPvpCombatConfig& Cfg, const FBSPvpMatchConfig& Match)
{
	FBSPvpDuelOutcome Out;
	// l'armure est déjà dans le chemin PvE : 0 ici, comme dans Godot
	const float Scaled = BSPvpCombatRules::ScaleDamage(Hit.PveDamage, Hit.AttackerHero, Hit.VictimHero, 0.f, Cfg);
	FBSPvpSalvoTracker& Salvo = SalvoFor(Hit, Tick, Tps, Match);
	const float Kept = Burst.Admit(Salvo.Add(Scaled, MaxHealth, Hit.bUltimate, Cfg), Tick, MaxHealth, Cfg);
	Salvo.Admitted += Kept;
	Out.Shown = Kept > 0.f ? FMath::Max(1, FMath::RoundToInt(Kept)) : 0;
	Out.Damage = Match.bFractionalHealth ? Kept : static_cast<float>(Out.Shown);
	Out.bCapped = Kept <= 0.f && Hit.PveDamage > 0.f;

	if (!BSPvpCombatRules::IsHeavy(Salvo.Admitted, MaxHealth, Cfg))
	{
		return Out;
	}
	Out.bLight = false;
	Out.KnockbackMS = BSPvpCombatRules::Knockback(Hit.KnockbackMS, Cfg);
	if (Salvo.bControlled)
	{
		return Out; // cette action a déjà contrôlé la victime
	}
	Controls = BSPvpCombatRules::ControlsInWindow(Controls, Tick, Tps, Cfg);
	const int32 Ticks = BSPvpCombatRules::TenacityTicks(Hit.BaseStaggerTicks, Controls.Num(), Cfg);
	if (Ticks > 0)
	{
		Controls.Add(Tick);
		Salvo.bControlled = true;
		Out.StaggerTicks = Ticks;
		Out.bInterrupt = true;
	}
	return Out;
}

int32 FBSPvpDuelVictim::ControlCount(int32 Tick, int32 Tps, const FBSPvpCombatConfig& Cfg) const
{
	return BSPvpCombatRules::ControlsInWindow(Controls, Tick, Tps, Cfg).Num();
}

float FBSPvpDuelVictim::SlowScale(int32 Tick, int32 Tps, const FBSPvpCombatConfig& Cfg) const
{
	return ControlCount(Tick, Tps, Cfg) == 0 ? 1.f : Cfg.TenacityFactor;
}

void FBSPvpDuelVictim::Reset()
{
	Salvos.Reset();
	Burst = FBSPvpBurstWindow();
	Controls.Reset();
}

bool BSPvpDuel::IsDuel(bool bDuelsOpen, EBSPvpTeam Attacker, EBSPvpTeam Victim)
{
	return bDuelsOpen && Attacker != Victim;
}

float BSPvpDuel::CritDamage(float PveCritDamage, const FBSPvpMatchConfig& Match)
{
	return 1.f + Match.CritDamageRatio * (PveCritDamage - 1.f);
}
