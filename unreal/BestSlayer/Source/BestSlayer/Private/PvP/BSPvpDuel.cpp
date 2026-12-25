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
	const int32 Ticks = Control(Hit.BaseStaggerTicks, Tick, Tps, Cfg);
	if (Ticks > 0)
	{
		Salvo.bControlled = true;
		Out.StaggerTicks = Ticks;
		Out.bInterrupt = true;
	}
	return Out;
}

int32 FBSPvpDuelVictim::Control(int32 BaseTicks, int32 Tick, int32 Tps, const FBSPvpCombatConfig& Cfg)
{
	Controls = BSPvpCombatRules::ControlsInWindow(Controls, Tick, Tps, Cfg);
	const int32 Ticks = BSPvpCombatRules::TenacityTicks(BaseTicks, Controls.Num(), Cfg);
	if (Ticks > 0) { Controls.Add(Tick); }
	return Ticks;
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

float BSPvpDuel::HealthWeight(float MaxHealth, float ItemHealth, const FBSPvpCombatConfig& Cfg)
{
	const float Own = MaxHealth - ItemHealth;
	if (Cfg.ItemHealthSoftCapK <= 0.f || ItemHealth <= 0.f || Own <= 0.f) { return 1.f; }
	const float B = ItemHealth / Own;
	return (1.f + B) / (1.f + B / (1.f + B / Cfg.ItemHealthSoftCapK));
}

float BSPvpDuel::Incoming(float Raw, float Armor, bool bPhysical, float MaxHealth, float ItemHealth, const FBSPvpCombatConfig& Cfg)
{
	const float Cut = BSPvpCombatRules::ArmorReduction(bPhysical ? Armor : Armor * Cfg.ArmorNonPhysicalRatio, Cfg);
	return Raw * (1.f - Cut) * HealthWeight(MaxHealth, ItemHealth, Cfg);
}

float BSPvpDuel::ItemHealth(const FBSHeroStats& Stats)
{
	const FBSStatValue* Health = Stats.Find(TEXT("max_health"));
	if (!Health) { return 0.f; }
	FBSStatValue Own = *Health;
	Own.Mods.RemoveAll([](const FBSStatValue::FMod& M) { return M.Source.StartsWith(TEXT("item:")) || M.Source.StartsWith(TEXT("transfo:")); });
	return FMath::Max(Health->Get() - Own.Get(), 0.f);
}

float BSPvpDuel::PowerBonus(const FBSHeroStats& Stats)
{
	float B = 0.f;
	if (const FBSStatValue* Power = Stats.Find(TEXT("damage_mult")))
	{
		for (const FBSStatValue::FMod& M : Power->Mods)
		{
			if (M.Source.StartsWith(TEXT("pvp:"))) { continue; } // objet de duel : FBSPvpItems::DuelFactor le compte, avec son plafond contre un héros
			if (M.Layer == EBSStatLayer::Add) { B += M.Value; }
			else if (M.Layer == EBSStatLayer::Mult) { B += M.Value - 1.f; }
		}
	}
	return B;
}

bool BSPvpDuel::IsCadenced(const FString& Tag)
{
	return Tag == TEXT("combo") || Tag == TEXT("finisher");
}

float BSPvpDuel::DamageStat(const FBSHeroStats& Stats, const FString& Tag, bool bUltimate, const FBSPvpCombatConfig& Cfg, bool bEmpowered, float ArmorBonus)
{
	const float BCad = IsCadenced(Tag) ? Stats.GetOr(TEXT("attack_speed_mult"), 1.f) - 1.f : 0.f;
	return BSPvpCombatRules::PowerFactor(PowerBonus(Stats) + ArmorBonus, BCad, Cfg) * BSPvpCombatRules::ExecutionFactor(bEmpowered, bUltimate, Cfg);
}
