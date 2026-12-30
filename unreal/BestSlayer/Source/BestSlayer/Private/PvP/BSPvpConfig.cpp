#include "PvP/BSPvpConfig.h"

float BSPvpFindNamed(const TArray<FBSPvpNamed>& Values, const FString& Name, float Default, bool* bFound)
{
	for (const FBSPvpNamed& Entry : Values)
	{
		if (Entry.Name == Name)
		{
			if (bFound) { *bFound = true; }
			return Entry.Value;
		}
	}
	if (bFound) { *bFound = false; }
	return Default;
}

const FBSPvpSendSpec* FBSDebordementConfig::FindSend(const FString& Kind) const
{
	for (const FBSPvpSendSpec& Spec : Sends)
	{
		if (Spec.Name == Kind)
		{
			return &Spec;
		}
	}
	return nullptr;
}

namespace BSPvpConfigLoad
{
	/** Lecteur à préfixe : Get(« fanal.health ») lit « <Root>.fanal.health ». */
	struct FPvpReader
	{
		const IBSPvpNumbers& Src;
		FString Root;

		FString Full(const FString& Key) const { return Root.IsEmpty() ? Key : Root + FString(TEXT(".")) + Key; }
		float Get(const FString& Key, float Default) const
		{
			double Out = 0.0;
			return Src.Number(Full(Key), Out) ? static_cast<float>(Out) : Default;
		}
		double GetD(const FString& Key, double Default) const
		{
			double Out = 0.0;
			return Src.Number(Full(Key), Out) ? Out : Default;
		}
		bool Has(const FString& Key, float& Out) const
		{
			double Value = 0.0;
			if (!Src.Number(Full(Key), Value))
			{
				return false;
			}
			Out = static_cast<float>(Value);
			return true;
		}
		bool GetText(const FString& Key, FString& Out) const { return Src.Text(Full(Key), Out); }
		/** Liste de nombres « Prefix.0 », « Prefix.1 »… (s'arrête au premier index absent). */
		TArray<float> Numbers(const FString& Prefix) const
		{
			TArray<float> Out;
			double Value = 0.0;
			for (int32 I = 0; Src.Number(Full(Prefix + FString(TEXT(".")) + FString::FromInt(I)), Value); ++I)
			{
				Out.Add(static_cast<float>(Value));
			}
			return Out;
		}
		/** Liste de textes « Prefix.0 », « Prefix.1 »… */
		TArray<FString> Texts(const FString& Prefix) const
		{
			TArray<FString> Out;
			FString Value;
			for (int32 I = 0; Src.Text(Full(Prefix + FString(TEXT(".")) + FString::FromInt(I)), Value); ++I)
			{
				Out.Add(Value);
			}
			return Out;
		}
		bool HasObject(const FString& Prefix) const { return Src.Children(Full(Prefix)).Num() > 0; }
		/** int() de Godot : troncature vers zéro. */
		int32 GetInt(const FString& Key, int32 Default) const
		{
			double Out = 0.0;
			return Src.Number(Full(Key), Out) ? static_cast<int32>(Out) : Default;
		}
		TArray<FBSPvpNamed> Named(const FString& Prefix) const
		{
			TArray<FBSPvpNamed> Out;
			for (const FString& Child : Src.Children(Full(Prefix)))
			{
				double Value = 0.0;
				if (Src.Number(Full(Prefix + FString(TEXT(".")) + Child), Value))
				{
					FBSPvpNamed& Entry = Out.AddDefaulted_GetRef();
					Entry.Name = Child;
					Entry.Value = static_cast<float>(Value);
				}
			}
			return Out;
		}
	};
}

FBSDebordementConfig BSPvpConfig::LoadDebordement(const IBSPvpNumbers& Pvp, const IBSPvpNumbers& Arena)
{
	using BSPvpConfigLoad::FPvpReader;
	FBSDebordementConfig C;
	const FPvpReader L{Arena, TEXT("layout")};
	C.PitRadius = L.Get(TEXT("pit_radius"), C.PitRadius);
	C.SpawnWallClear = L.Get(TEXT("spawn_wall_clear"), C.SpawnWallClear);
	C.SpawnEdge = L.Get(TEXT("spawn_edge"), C.SpawnEdge);
	C.SpawnPitClear = L.Get(TEXT("spawn_pit_clear"), C.SpawnPitClear);
	C.FanalX = L.Get(TEXT("fanal_x"), C.FanalX);
	C.FanalRadius = L.Get(TEXT("fanal_radius"), C.FanalRadius);
	// fanal_stirrups : objet présent dès qu'un de ses champs l'est (debordement_rules.gd > fanal_reach)
	float StirrupRadius = 0.f;
	float StirrupDepth = 0.f;
	const bool bRadius = L.Has(TEXT("fanal_stirrups.radius"), StirrupRadius);
	const bool bDepth = L.Has(TEXT("fanal_stirrups.size.0"), StirrupDepth);
	C.bHasStirrups = bRadius || bDepth || Arena.Children(TEXT("layout.fanal_stirrups")).Num() > 0;
	C.StirrupRadius = bRadius ? StirrupRadius : 0.f;
	C.StirrupDepth = bDepth ? StirrupDepth : 0.f;
	C.SpawnX = L.Get(TEXT("spawn_x"), C.SpawnX);
	C.SpawnSpread = L.Get(TEXT("spawn_spread"), C.SpawnSpread);

	const FPvpReader D{Pvp, TEXT("modes.debordement")};
	C.BreachFirstS = D.Get(TEXT("breaches.first_s"), C.BreachFirstS);
	C.BreachEveryS = D.Get(TEXT("breaches.every_s"), C.BreachEveryS);
	C.BreachDurationS = D.Get(TEXT("breaches.duration_s"), C.BreachDurationS);
	C.BreachWarnS = D.Get(TEXT("breaches.warn_s"), C.BreachWarnS);
	C.BreachSuddenEveryS = D.Get(TEXT("breaches.sudden_every_s"), C.BreachSuddenEveryS);
	C.SuddenDeathS = D.Get(TEXT("end.sudden_death_s"), C.SuddenDeathS);

	C.FanalHealth = D.Get(TEXT("fanal.health"), C.FanalHealth);
	C.OverflowThreshold = D.Get(TEXT("fanal.overflow_threshold"), C.OverflowThreshold);
	C.SuddenThresholdDropPerMin = D.Get(TEXT("fanal.sudden_threshold_drop_per_min"), C.SuddenThresholdDropPerMin);
	C.SuddenThresholdFloor = D.Get(TEXT("fanal.sudden_threshold_floor"), C.SuddenThresholdFloor);
	C.SuddenDrainPerMin = D.Get(TEXT("fanal.sudden_drain_per_min"), C.SuddenDrainPerMin);
	C.bHasOverflowCap = D.Has(TEXT("fanal.overflow_cap_per_min"), C.OverflowCapPerMin);
	C.bHasSuddenCap = D.Has(TEXT("fanal.sudden_cap_per_min"), C.SuddenCapPerMin);
	C.OverflowPerEnemyS = D.Get(TEXT("fanal.overflow_per_enemy_s"), C.OverflowPerEnemyS);
	C.SuddenDeathMult = D.Get(TEXT("fanal.sudden_death_mult"), C.SuddenDeathMult);
	C.HeroHitLoss = D.Get(TEXT("fanal.hero_hit_loss"), C.HeroHitLoss);
	C.DefendedMult = D.Get(TEXT("fanal.defended_mult"), C.DefendedMult);

	C.OverflowWeightElite = D.Get(TEXT("overflow_weight.elite"), C.OverflowWeightElite);
	C.OverflowWeightMiniboss = D.Get(TEXT("overflow_weight.miniboss"), C.OverflowWeightMiniboss);
	C.OpeningFanalUntilS = D.Get(TEXT("opening_fanal_until_s"), C.OpeningFanalUntilS);
	C.OpeningFanalFloor = D.Get(TEXT("opening_fanal_floor"), C.OpeningFanalFloor);

	C.DrawWindowS = D.Get(TEXT("end.draw_window_s"), C.DrawWindowS);
	C.SuddenRespawnMult = D.Get(TEXT("end.sudden_respawn_mult"), C.SuddenRespawnMult);
	C.BreachRespawnMult = D.Get(TEXT("breaches.respawn_mult"), C.BreachRespawnMult);

	// sends : les objets sont des envois, les nombres directs des réglages communs (spread, arrive_edge…)
	for (const FString& Name : Pvp.Children(TEXT("modes.debordement.sends")))
	{
		const FString P = FString(TEXT("sends.")) + Name;
		if (!D.HasObject(P))
		{
			continue;
		}
		FBSPvpSendSpec& Spec = C.Sends.AddDefaulted_GetRef();
		Spec.Name = Name;
		Spec.bHasType = D.GetText(P + FString(TEXT(".type")), Spec.Type);
		Spec.bElite = D.Get(P + FString(TEXT(".elite")), 0.f) != 0.f;
		Spec.bMiniboss = D.Get(P + FString(TEXT(".miniboss")), 0.f) != 0.f;
		Spec.Affixes = D.Texts(P + FString(TEXT(".affixes")));
		D.GetText(P + FString(TEXT(".affix")), Spec.Affix);
		D.GetText(P + FString(TEXT(".affix2")), Spec.Affix2);
		Spec.HpMult = D.Get(P + FString(TEXT(".hp_mult")), Spec.HpMult);
		Spec.ScaleMult = D.Get(P + FString(TEXT(".scale_mult")), Spec.ScaleMult);
		Spec.ArriveDelayS = D.Get(P + FString(TEXT(".arrive_delay_s")), Spec.ArriveDelayS);
		Spec.ArriveInsetM = D.Get(P + FString(TEXT(".arrive_inset_m")), Spec.ArriveInsetM);
	}
	C.SendsSpread = D.Get(TEXT("sends.spread"), C.SendsSpread);
	C.SendsFanalClearM = D.Get(TEXT("sends.fanal_clear_m"), C.SendsFanalClearM);
	const float Delay = D.Get(TEXT("sends.arrive_delay_s"), 0.f);
	C.SendsArriveDelayS = D.Get(TEXT("sends.arrive_delay_for_all"), 0.f) != 0.f ? Delay : 0.f; // Godot écrit ce délai sans s'en servir
	C.SendsArriveEdge = D.Get(TEXT("sends.arrive_edge"), C.SendsArriveEdge);
	C.TrollCooldownS = D.Get(TEXT("troll_cooldown_s"), C.TrollCooldownS);
	C.bHasMinibossCooldown = D.Has(TEXT("miniboss_cooldown_s"), C.MinibossCooldownS);
	C.ConfirmAboveRancune = D.Get(TEXT("confirm.above_rancune"), C.ConfirmAboveRancune);
	C.ConfirmWindowS = D.Get(TEXT("confirm.window_s"), C.ConfirmWindowS);
	for (const FString& Name : Pvp.Children(TEXT("modes.debordement.curses")))
	{
		FBSPvpNamed& Curse = C.CurseDurations.AddDefaulted_GetRef();
		Curse.Name = Name;
		Curse.Value = D.Get(FString(TEXT("curses.")) + Name + FString(TEXT(".duration_s")), 0.f);
	}
	C.bHasGift = D.HasObject(TEXT("gift"));
	C.GiftGoldChance = D.Get(TEXT("gift.gold_chance"), C.GiftGoldChance);
	C.GiftGoldPerLevel = D.Get(TEXT("gift.gold_per_level"), C.GiftGoldPerLevel);
	C.GiftPetards = D.GetInt(TEXT("gift.petards"), C.GiftPetards);
	C.GiftDropX = D.Get(TEXT("gift.drop_x"), C.GiftDropX);
	if (D.HasObject(TEXT("gift.drop_lanes_z")) || D.Numbers(TEXT("gift.drop_lanes_z")).Num() > 0)
	{
		C.GiftDropLanesZ = D.Numbers(TEXT("gift.drop_lanes_z"));
	}

	C.BossBreachesS = D.Numbers(TEXT("boss_breaches_s"));
	C.BossHpPerH = D.Get(TEXT("boss_hp_per_h"), C.BossHpPerH);
	C.BossRancune = D.Get(TEXT("boss_rancune"), C.BossRancune);
	C.BossRepair = D.Get(TEXT("boss_repair"), C.BossRepair);
	C.CentreTieRatio = D.Get(TEXT("centre_boss.tie_ratio"), C.CentreTieRatio);
	C.CentrePartialRancuneMult = D.Get(TEXT("centre_boss.partial_rancune_mult"), C.CentrePartialRancuneMult);
	C.CentreLeadRancuneMult = D.Get(TEXT("centre_boss.lead_rancune_mult"), C.CentreLeadRancuneMult);
	C.CentreBehindIndex = D.Get(TEXT("centre_boss.behind_index"), C.CentreBehindIndex);
	C.CentreBehindRancuneMult = D.Get(TEXT("centre_boss.behind_rancune_mult"), C.CentreBehindRancuneMult);
	return C;
}

FBSPvpEconomyConfig BSPvpConfig::LoadEconomy(const IBSPvpNumbers& Pvp, const IBSPvpNumbers& Waves)
{
	using BSPvpConfigLoad::FPvpReader;
	FBSPvpEconomyConfig C;
	const FPvpReader D{Pvp, TEXT("modes.debordement")};
	C.RancuneFreshS = D.Get(TEXT("rancune_fresh_s"), C.RancuneFreshS);
	C.RancuneFreshEliteS = D.Get(TEXT("rancune_fresh_elite_s"), C.RancuneFreshEliteS);
	C.RancuneFreshBonus = D.Get(TEXT("rancune_fresh_bonus"), C.RancuneFreshBonus);
	C.RancuneEliteMult = D.Get(TEXT("rancune_elite_mult"), C.RancuneEliteMult);
	C.RancuneCleanS = D.Get(TEXT("rancune_clean_s"), C.RancuneCleanS);
	C.RancuneCleanBonus = D.Get(TEXT("rancune_clean_bonus"), C.RancuneCleanBonus);
	C.TrollCosts = D.Named(TEXT("troll_costs"));
	C.SendUnits = D.Named(TEXT("send_units"));
	C.UnlockSmallS = D.Get(TEXT("send_unlock_s.small"), C.UnlockSmallS);
	C.UnlockChampionS = D.Get(TEXT("send_unlock_s.champion"), C.UnlockChampionS);
	C.UnlockMinibossS = D.Get(TEXT("send_unlock_s.miniboss"), C.UnlockMinibossS);
	C.TrollMaxPer60s = D.GetInt(TEXT("troll_max_per_60s"), C.TrollMaxPer60s);
	C.MaxSentAlive = D.GetInt(TEXT("max_sent_alive"), C.MaxSentAlive);
	C.LeadLevelWeight = D.Get(TEXT("lead_level_weight"), C.LeadLevelWeight);
	for (int32 I = 0; I < 2; ++I)
	{
		C.LeadEntry[I] = D.Get(FString(TEXT("lead_entry.")) + FString::FromInt(I), C.LeadEntry[I]);
		C.LeadExit[I] = D.Get(FString(TEXT("lead_exit.")) + FString::FromInt(I), C.LeadExit[I]);
	}
	for (int32 I = 0; I < 3; ++I)
	{
		C.CatchupBounty[I] = D.Get(FString(TEXT("catchup_bounty.")) + FString::FromInt(I), C.CatchupBounty[I]);
	}
	C.CatchupBountyCap = D.Get(TEXT("catchup_bounty_cap"), C.CatchupBountyCap);

	const FPvpReader W{Waves, FString()};
	C.BudgetBase = W.GetD(TEXT("budget_base"), C.BudgetBase);
	C.BudgetGrowth = W.GetD(TEXT("budget_growth"), C.BudgetGrowth);
	C.BudgetGrowthLate = W.GetD(TEXT("budget_growth_late"), C.BudgetGrowthLate);
	C.LateFromWave = W.GetInt(TEXT("late_from_wave"), C.LateFromWave);
	return C;
}

FBSPvpCombatConfig BSPvpConfig::LoadCombat(const IBSPvpNumbers& Pvp)
{
	using BSPvpConfigLoad::FPvpReader;
	FBSPvpCombatConfig C;
	const FPvpReader R{Pvp, TEXT("combat")};
	C.ArmorK = R.Get(TEXT("armor_k"), C.ArmorK);
	C.ArmorCap = R.Get(TEXT("armor_cap"), C.ArmorCap);
	C.ArmorNonPhysicalRatio = R.Get(TEXT("armor_nonphysical_ratio"), C.ArmorNonPhysicalRatio);
	C.ItemHealthSoftCapK = R.Get(TEXT("item_health_soft_cap_k"), C.ItemHealthSoftCapK);
	C.DamageScale = R.Get(TEXT("damage_scale"), C.DamageScale);
	C.HeroDamageDealt = R.Named(TEXT("hero_damage_dealt"));
	C.HeroDamageTaken = R.Named(TEXT("hero_damage_taken"));
	C.PowerSoftCapK = R.Get(TEXT("power_soft_cap_k"), C.PowerSoftCapK);
	C.PowerFloor = R.Get(TEXT("power_floor"), C.PowerFloor);
	C.bPowerIncludesCadence = R.Get(TEXT("power_includes_cadence"), C.bPowerIncludesCadence ? 1.f : 0.f) != 0.f;
	C.HitSoftShare = R.Get(TEXT("hit_soft_share"), C.HitSoftShare);
	C.HitExcessRatio = R.Get(TEXT("hit_excess_ratio"), C.HitExcessRatio);
	C.HitCapShare = R.Get(TEXT("hit_cap_share"), C.HitCapShare);
	// Godot : `cfg.get("ult_cap_share", 0.3)` (même défaut que le coup simple)
	C.UltCapShare = R.Get(TEXT("ult_cap_share"), C.UltCapShare);
	C.HeroBurstCapPerS = R.Get(TEXT("hero_burst_cap_per_s"), C.HeroBurstCapPerS);
	C.HeroBurstWindowTicks = R.GetInt(TEXT("hero_burst_window_ticks"), C.HeroBurstWindowTicks);
	C.TenacityWindowS = R.Get(TEXT("tenacity_window_s"), C.TenacityWindowS);
	C.TenacityFactor = R.Get(TEXT("tenacity_factor"), C.TenacityFactor);
	C.TenacityImmuneFrom = R.GetInt(TEXT("tenacity_immune_from"), C.TenacityImmuneFrom);
	C.InterruptMinShare = R.Get(TEXT("interrupt_min_share"), C.InterruptMinShare);
	C.KnockbackMult = R.Get(TEXT("knockback_mult"), C.KnockbackMult);
	C.KnockbackMax = R.Get(TEXT("knockback_max"), C.KnockbackMax);
	C.DashInvulnTicks = R.GetInt(TEXT("dash_invuln_ticks"), C.DashInvulnTicks);
	C.UltInvulnWindupMaxS = R.Get(TEXT("ult_invuln_windup_max_s"), C.UltInvulnWindupMaxS);
	C.UltTelegraphMinS = R.Get(TEXT("ult_telegraph_min_s"), C.UltTelegraphMinS);
	C.UltInvulnTotalMaxS = R.Get(TEXT("ult_invuln_total_max_s"), C.UltInvulnTotalMaxS);
	C.ReadDodgeDamageBonus = R.Get(TEXT("read_dodge_damage_bonus"), C.ReadDodgeDamageBonus);
	C.ExecutionBonusMax = R.Get(TEXT("execution_bonus_max"), C.ExecutionBonusMax);
	C.UltDamageMult = R.Get(TEXT("ult_damage_mult"), C.UltDamageMult);
	C.CritChanceMax = R.Get(TEXT("crit_chance_max"), C.CritChanceMax);
	C.HitInvulnTicks = R.GetInt(TEXT("i_frames_global"), C.HitInvulnTicks);
	C.bMonsterIframesSeparate = R.Get(TEXT("monster_iframes_separate"), 1.f) != 0.f;
	C.CappedEveryTicks = R.GetInt(TEXT("capped_feedback.every_ticks"), C.CappedEveryTicks);
	C.bDashStrikeInvulnerable = R.Get(TEXT("dash_strike_invulnerable"), 0.f) != 0.f;
	C.DashCooldownFloorMult = R.Get(TEXT("dash_cooldown_floor_mult"), C.DashCooldownFloorMult);
	C.UltShareDealt = R.Get(TEXT("ult_gain_per_hp_share_dealt"), C.UltShareDealt);
	C.UltShareTaken = R.Get(TEXT("ult_gain_per_hp_share_taken"), C.UltShareTaken);
	C.UltMonsterMult = R.Get(TEXT("ult_monster_gain_mult"), C.UltMonsterMult);
	C.UltKeepOnDeath = R.Get(TEXT("ult_keep_on_death"), C.UltKeepOnDeath);
	C.HealWoundMult = R.Get(TEXT("heal_wound_mult"), C.HealWoundMult);
	C.HealWoundTimeS = R.Get(TEXT("heal_wound_time_s"), C.HealWoundTimeS);
	C.RustMarkHeroS = R.Get(TEXT("rust_mark_duration_on_hero_s"), C.RustMarkHeroS);
	C.LastBreathPerLife = R.GetInt(TEXT("last_breath_per_life"), C.LastBreathPerLife);
	C.LastBreathRechargeS = R.Get(TEXT("last_breath_recharge_s"), C.LastBreathRechargeS);
	C.LastBreathInvulnS = R.Get(TEXT("last_breath_invuln_s"), C.LastBreathInvulnS);
	C.SpawnInvulnS = R.Get(TEXT("spawn_invuln_s"), C.SpawnInvulnS);
	C.bSpawnInvulnBreaks = R.Get(TEXT("spawn_invuln_breaks_on_attack"), 1.f) != 0.f;
	C.GuardDamageMult = R.Get(TEXT("guard_damage_mult"), C.GuardDamageMult);
	C.bGuardStockUnscaled = R.Get(TEXT("guard_stock_uses_unscaled"), 1.f) != 0.f;
	return C;
}
