#include "PvP/BSPvpMatchConfig.h"

namespace BSPvpMatchConfigLoad
{
	/** Lecteur à préfixe des réglages du déroulé (nom propre à ce fichier : compilations regroupées). */
	struct FReader
	{
		const IBSPvpNumbers& Src;
		FString Root;

		FString Full(const TCHAR* Key) const { return Root + FString(Key); }
		void F(const TCHAR* Key, float& InOut) const
		{
			double Out = 0.0;
			if (Src.Number(Full(Key), Out)) { InOut = static_cast<float>(Out); }
		}
		/** int() de Godot : troncature vers zéro. */
		void I(const TCHAR* Key, int32& InOut) const
		{
			double Out = 0.0;
			if (Src.Number(Full(Key), Out)) { InOut = static_cast<int32>(Out); }
		}
		void B(const TCHAR* Key, bool& InOut) const
		{
			double Out = 0.0;
			if (Src.Number(Full(Key), Out)) { InOut = Out != 0.0; }
		}
		void S(const TCHAR* Key, FString& InOut) const
		{
			FString Out;
			if (Src.Text(Full(Key), Out)) { InOut = Out; }
		}
		void Pair(const TCHAR* Key, float& Low, float& High) const
		{
			const FReader Sub = At(Key);
			Sub.F(TEXT("0"), Low);
			Sub.F(TEXT("1"), High);
		}
		FReader At(const TCHAR* Key) const { return FReader{Src, Root + FString(Key) + FString(TEXT("."))}; }
		FReader At(const FString& Key) const { return FReader{Src, Root + Key + FString(TEXT("."))}; }
		void Numbers(const TCHAR* Key, TArray<float>& InOut) const
		{
			TArray<float> Out;
			double Value = 0.0;
			const FString P = Full(Key) + FString(TEXT("."));
			for (int32 Index = 0; Src.Number(P + FString::FromInt(Index), Value); ++Index) { Out.Add(static_cast<float>(Value)); }
			if (Out.Num() > 0) { InOut = Out; }
		}
		TArray<FString> Texts(const TCHAR* Key) const
		{
			TArray<FString> Out;
			FString Value;
			const FString P = Full(Key) + FString(TEXT("."));
			for (int32 Index = 0; Src.Text(P + FString::FromInt(Index), Value); ++Index) { Out.Add(Value); }
			return Out;
		}
	};
}

FBSPvpMatchConfig BSPvpMatchConfig::Load(const IBSPvpNumbers& Pvp, const IBSPvpNumbers& Waves, const IBSPvpNumbers& Enemies)
{
	using BSPvpMatchConfigLoad::FReader;
	FBSPvpMatchConfig C;
	const FReader Resp{Waves, TEXT("pvp_respawn.")};
	Resp.F(TEXT("base"), C.RespawnBase);
	Resp.F(TEXT("per_level"), C.RespawnPerLevel);
	Resp.F(TEXT("per_minute"), C.RespawnPerMinute);
	Resp.F(TEXT("max"), C.RespawnMax);
	const FReader D{Pvp, TEXT("modes.debordement.")};
	D.F(TEXT("breaches.return_grace_s"), C.ReturnGraceS);
	D.F(TEXT("end.timeout_s"), C.TimeoutS);
	D.F(TEXT("fanal.defended_radius"), C.DefendedRadius);
	D.I(TEXT("fanal.hits_per_s"), C.FanalHitsPerS);
	D.F(TEXT("catchup_hp_mult.0"), C.CatchupHp[0]);
	D.F(TEXT("catchup_hp_mult.1"), C.CatchupHp[1]);
	D.F(TEXT("catchup_hp_mult.2"), C.CatchupHp[2]);
	D.F(TEXT("catchup_dmg_mult.0"), C.CatchupDmg[0]);
	D.F(TEXT("catchup_dmg_mult.1"), C.CatchupDmg[1]);
	D.F(TEXT("catchup_dmg_mult.2"), C.CatchupDmg[2]);
	D.F(TEXT("confirm.bot_delay_s"), C.BotConfirmDelayS);
	D.F(TEXT("curses.curse_heavy.move_mult"), C.HeavyMoveMult);
	D.F(TEXT("gift.fuse_s"), C.GiftFuseS);
	D.F(TEXT("gift.radius"), C.GiftRadius);
	D.F(TEXT("gift.open_radius"), C.GiftOpenRadius);
	D.F(TEXT("gift.petard_spread"), C.GiftPetardSpread);
	D.F(TEXT("gift.look.scale"), C.GiftLookScale);
	D.S(TEXT("centre_boss.boss_id"), C.CentreBossId);
	D.F(TEXT("centre_boss.edge_share"), C.CentreEdgeShare);
	D.F(TEXT("centre_boss.vanish_s"), C.CentreVanishS);
	D.S(TEXT("centre_boss.spot_color"), C.CentreSpotColor);
	D.F(TEXT("centre_boss.spot_angle_deg"), C.CentreSpotAngleDeg);
	D.F(TEXT("centre_boss.spot_energy"), C.CentreSpotEnergy);
	D.S(TEXT("colors.ally"), C.AllyColor);
	D.S(TEXT("colors.enemy"), C.EnemyColor);
	D.S(TEXT("enemy_bar.fill"), C.BarFill);
	D.S(TEXT("enemy_bar.trail"), C.BarTrail);
	D.S(TEXT("enemy_bar.empty"), C.BarEmpty);
	D.B(TEXT("enemy_bar.sent_team_color"), C.bBarSentTeamColor);
	C.Menu = D.Texts(TEXT("menu"));

	const FReader Cmb{Pvp, TEXT("combat.")};
	Cmb.F(TEXT("salvo_window_s"), C.SalvoWindowS);
	Cmb.F(TEXT("salvo_window_ult_s"), C.SalvoWindowUltS);
	Cmb.F(TEXT("crit_damage_ratio"), C.CritDamageRatio);
	Cmb.B(TEXT("fractional_health"), C.bFractionalHealth);
	const FReader W{Waves, TEXT("")};
	float WaveDuration = 65.f;
	float BreakTime = 6.f;
	W.F(TEXT("wave_duration"), WaveDuration);
	W.F(TEXT("break_time"), BreakTime);
	C.MaxWaveTimeS = WaveDuration + BreakTime;
	W.F(TEXT("group_interval"), C.GroupIntervalS);
	W.I(TEXT("group_size_max"), C.GroupSizeMax);
	W.B(TEXT("modes.debordement.team_paced"), C.bTeamPaced);
	W.F(TEXT("modes.debordement.early_break_s"), C.EarlyBreakS);
	W.I(TEXT("modes.debordement.max_alive_per_half"), C.MaxAlivePerHalf);
	const FReader E{Enemies, TEXT("types.")};
	for (const FString& Type : Enemies.Children(TEXT("types")))
	{
		FBSPvpNamed& Entry = C.EnemyXp.AddDefaulted_GetRef();
		Entry.Name = Type;
		Entry.Value = 1.f; // debordement_director.gd > _base_xp : `.get("xp", 1)`
		E.At(Type).F(TEXT("xp"), Entry.Value);
	}
	E.F(TEXT("petard.damage"), C.PetardDamage);
	E.F(TEXT("petard.knockback"), C.PetardKnockback);

	const FReader B = D.At(TEXT("bots"));
	FBSPvpBotConfig& T = C.Bots;
	T.bLoaded = Pvp.Children(TEXT("modes.debordement.bots")).Num() > 0;
	B.F(TEXT("think_every_s"), T.ThinkEveryS);
	B.F(TEXT("utility.defend_base"), T.DefendBase);
	B.F(TEXT("utility.defend_pressure"), T.DefendPressure);
	B.F(TEXT("utility.invade"), T.Invade);
	B.F(TEXT("utility.boss"), T.Boss);
	B.F(TEXT("utility.retreat"), T.Retreat);
	B.F(TEXT("utility.keep_bonus"), T.KeepBonus);
	B.F(TEXT("invade.max_pressure"), T.InvadeMaxPressure);
	B.F(TEXT("invade.abort_pressure"), T.InvadeAbortPressure);
	B.F(TEXT("invade.min_hp"), T.InvadeMinHp);
	B.F(TEXT("invade.hp_advantage"), T.InvadeHpAdvantage);
	B.F(TEXT("invade.abort_hp_ratio"), T.InvadeAbortHpRatio);
	B.F(TEXT("invade.min_time_left_s"), T.InvadeMinTimeLeftS);
	B.F(TEXT("invade.chase_radius"), T.ChaseRadius);
	B.F(TEXT("boss.max_pressure"), T.BossMaxPressure);
	B.F(TEXT("boss.leave_pressure"), T.BossLeavePressure);
	B.F(TEXT("boss.min_hp"), T.BossMinHp);
	B.F(TEXT("boss.escort_max_pressure"), T.EscortMaxPressure);
	B.F(TEXT("boss.escort_leave_pressure"), T.EscortLeavePressure);
	B.F(TEXT("boss.riposte_s"), T.RiposteS);
	B.F(TEXT("boss.riposte_cooldown_s"), T.RiposteCooldownS);
	B.F(TEXT("boss.riposte_radius"), T.RiposteRadius);
	B.F(TEXT("retreat.hp"), T.RetreatHp);
	B.F(TEXT("retreat.hp_per_m"), T.RetreatHpPerM);
	B.F(TEXT("retreat.recover_hp"), T.RecoverHp);
	B.F(TEXT("target.fanal_weight"), T.FanalWeight);
	B.F(TEXT("target.self_weight"), T.SelfWeight);
	B.F(TEXT("target.weight_bonus"), T.WeightBonus);
	B.F(TEXT("target.keep_bonus"), T.TargetKeepBonus);
	B.F(TEXT("target.ally_malus"), T.AllyMalus);
	B.F(TEXT("combat.range_share"), T.RangeShare);
	B.F(TEXT("combat.face_range_mult"), T.FaceRangeMult);
	B.F(TEXT("combat.default_range"), T.DefaultRange);
	B.F(TEXT("combat.attack_every_s"), T.AttackEveryS);
	B.F(TEXT("combat.skill_every_s"), T.SkillEveryS);
	B.F(TEXT("combat.ultimate_every_s"), T.UltimateEveryS);
	B.I(TEXT("combat.ultimate_min_monsters"), T.UltimateMinMonsters);
	B.F(TEXT("combat.ultimate_radius"), T.UltimateRadius);
	B.F(TEXT("combat.dash_gap"), T.DashGap);
	B.F(TEXT("combat.dash_every_s"), T.DashEveryS);
	B.F(TEXT("duel.dodge_chance"), T.DodgeChance);
	B.F(TEXT("duel.dodge_react_s"), T.DodgeReactS);
	B.F(TEXT("duel.dodge_every_s"), T.DodgeEveryS);
	B.F(TEXT("duel.dodge_retry_s"), T.DodgeRetryS);
	B.F(TEXT("duel.dodge_radius"), T.DodgeRadius);
	B.F(TEXT("duel.dodge_see_s"), T.DodgeSeeS);
	B.F(TEXT("duel.dodge_boss_windup"), T.DodgeBossWindup);
	B.F(TEXT("duel.fog_dodge"), T.FogDodge);
	B.F(TEXT("duel.fog_slow"), T.FogSlow);
	B.I(TEXT("duel.burst_min"), T.BurstMin);
	B.I(TEXT("duel.burst_max"), T.BurstMax);
	B.F(TEXT("duel.breathe_min_s"), T.BreatheMinS);
	B.F(TEXT("duel.breathe_max_s"), T.BreatheMaxS);
	B.I(TEXT("duel.breaker_burst"), T.BreakerBurst);
	B.F(TEXT("duel.breaker_clear_m"), T.BreakerClearM);
	B.F(TEXT("move.avoid_margin"), T.AvoidMargin);
	B.F(TEXT("move.waypoint_reach"), T.WaypointReach);
	B.F(TEXT("move.gap_clear"), T.GapClear);
	B.F(TEXT("move.guard_dist"), T.GuardDist);
	B.F(TEXT("move.guard_spread"), T.GuardSpread);
	B.F(TEXT("move.stuck_s"), T.StuckS);
	B.F(TEXT("move.stuck_dist"), T.StuckDist);
	B.F(TEXT("move.unstick_s"), T.UnstickS);
	B.F(TEXT("move.ally_home_hold_s"), T.AllyHomeHoldS);
	B.F(TEXT("send.min_interval_s"), T.SendMinIntervalS);
	B.F(TEXT("send.reserve"), T.SendReserve);
	B.F(TEXT("send.monsters_pressure"), T.MonstersPressure);
	B.F(TEXT("send.finish_pressure"), T.FinishPressure);
	B.F(TEXT("send.save.max_wait_s"), T.SaveMaxWaitS);
	// hp_max absent : pas de plafond au-dessus de hp (`ret.get("hp_max", base)`)
	T.RetreatHpMax = T.RetreatHp;
	B.F(TEXT("retreat.hp_max"), T.RetreatHpMax);
	for (const FString& Name : Pvp.Children(TEXT("modes.debordement.bots.target.danger")))
	{
		FBSPvpNamed& Entry = T.Danger.AddDefaulted_GetRef();
		Entry.Name = Name;
		double Value = 0.0;
		if (Pvp.Number(FString(TEXT("modes.debordement.bots.target.danger.")) + Name, Value)) { Entry.Value = static_cast<float>(Value); }
	}
	for (const FString& Index : Pvp.Children(TEXT("modes.debordement.bots.send.rotation")))
	{
		FBSPvpRotationItem& Item = T.Rotation.AddDefaulted_GetRef();
		const FReader R = B.At(TEXT("send.rotation")).At(Index);
		R.S(TEXT("kind"), Item.Kind);
		R.I(TEXT("weight"), Item.Weight);
	}
	T.PressureKinds = B.Texts(TEXT("send.pressure_kinds"));
	T.DuelKinds = B.Texts(TEXT("send.duel_kinds"));
	T.FinishKinds = B.Texts(TEXT("send.finish_kinds"));
	T.SaveKinds = B.Texts(TEXT("send.save.kinds"));

	const FReader L = D.At(TEXT("fanal_look"));
	FBSFanalLookConfig& K = C.FanalLook;
	float LookScale[3] = {1.f, 1.f, 1.f};
	L.F(TEXT("look_scale.0"), LookScale[0]);
	L.F(TEXT("look_scale.1"), LookScale[1]);
	L.F(TEXT("look_scale.2"), LookScale[2]);
	K.LookScale = FVector(LookScale[0], LookScale[1], LookScale[2]);
	L.F(TEXT("flame_min_m"), K.FlameMinM);
	L.F(TEXT("flame_max_m"), K.FlameMaxM);
	L.Pair(TEXT("flame_size"), K.FlameSizeLow, K.FlameSizeFull);
	L.F(TEXT("flame_speed_mps"), K.FlameSpeedMps);
	L.F(TEXT("gutter_below"), K.GutterBelow);
	L.F(TEXT("lantern_floor_m"), K.LanternFloorM);
	L.S(TEXT("flame_core"), K.FlameCore);
	L.S(TEXT("flame_edge"), K.FlameEdge);
	L.S(TEXT("flame_light_color"), K.FlameLightColor);
	L.Pair(TEXT("flame_light_energy"), K.FlameLightLow, K.FlameLightFull);
	L.F(TEXT("flame_light_range_m"), K.FlameLightRangeM);
	L.F(TEXT("rift_min_m"), K.RiftMinM);
	L.F(TEXT("rift_max_m"), K.RiftMaxM);
	L.I(TEXT("rift_notches"), K.RiftNotches);
	L.F(TEXT("notch_hysteresis"), K.NotchHysteresis);
	L.F(TEXT("notch_rise_s"), K.NotchRiseS);
	L.F(TEXT("jolt_s"), K.JoltS);
	L.Pair(TEXT("faille_energy"), K.FailleEnergyLow, K.FailleEnergyFull);
	L.Pair(TEXT("rift_light_energy"), K.RiftLightLow, K.RiftLightFull);
	L.F(TEXT("rift_light_range_m"), K.RiftLightRangeM);
	L.Numbers(TEXT("gauge_at"), K.GaugeAt);
	L.F(TEXT("overflow_pulse"), K.OverflowPulse);
	L.F(TEXT("overflow_pulse_hz"), K.OverflowPulseHz);
	L.F(TEXT("wear_start"), K.WearStart);
	L.F(TEXT("wear_full"), K.WearFull);
	L.Numbers(TEXT("silhouette_at"), K.SilhouetteAt);
	L.F(TEXT("silhouette_spire_lean_deg"), K.SpireLeanDeg);
	L.F(TEXT("silhouette_pinnacle_deg"), K.PinnacleDeg);
	L.F(TEXT("silhouette_pinnacle_drop_m"), K.PinnacleDropM);
	L.Numbers(TEXT("smoke_at"), K.SmokeAt);
	L.F(TEXT("collapse_s"), K.CollapseS);
	L.F(TEXT("collapse_cradle_m"), K.CollapseCradleM);
	L.F(TEXT("collapse_head_tilt_deg"), K.CollapseHeadTiltDeg);
	L.F(TEXT("collapse_head_drop_m"), K.CollapseHeadDropM);
	return C;
}
