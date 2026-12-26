#include "Hero/Demain9/BSDemain9Config.h"

#include "Hero/Common/BSFlatJson.h"

namespace
{
	TArray<int32> D9ToInts(const TArray<float>& In)
	{
		TArray<int32> Out;
		for (const float V : In)
		{
			Out.Add(FMath::RoundToInt(V));
		}
		return Out;
	}

	/** Valeur [min, max] ou nombre seul (`hero_moves.gd > scaled`) ; absente : erreur nommée. */
	void D9ReadRange(const FBSFlatJson& Json, const FString& Key, float& OutMin, float& OutMax, TArray<FString>& Errors)
	{
		if (!Json.Range(Key, OutMin, OutMax))
		{
			Errors.Add(FString(TEXT("heroes/demain_9.json > ")) + Key + TEXT(" : absent"));
		}
	}
}

bool FBSDemain9Config::Load(const FBSFlatJson& Hero, const FBSFlatJson& Controller, const FBSFlatJson& Feedback,
	const FBSFlatJson& Loot, FBSDemain9Config& Out, TArray<FString>& OutErrors)
{
	const int32 ErrorsBefore = OutErrors.Num();
	const FBSFlatReader H(Hero, TEXT("heroes/demain_9.json"), OutErrors);
	const FBSFlatReader C(Controller, TEXT("hero_controller.json"), OutErrors);
	const FBSFlatReader F(Feedback, TEXT("feedback.json"), OutErrors);

	// --- Corps commun : stats du héros, contrôleur, coups reçus ---
	FBSHeroBodyConfig& B = Out.Body;
	B.MaxHealth = H.Num(TEXT("stats.max_health"));
	B.Armor = H.Opt(TEXT("stats.armor"), 0.f);
	B.MoveSpeed = H.Num(TEXT("stats.move_speed"));
	B.DashCooldown = H.Num(TEXT("stats.dash_cooldown"));
	B.DashSpeed = C.Num(TEXT("dash.speed"));
	B.DashDurationTicks = C.Int(TEXT("dash.duration_ticks"));
	B.DashCooldownMultFloor = C.Num(TEXT("dash.cooldown_mult_floor"));
	B.DashCooldownMinExtraSeconds = C.Num(TEXT("dash.cooldown_min_extra_seconds"));
	B.AirDashes = C.Int(TEXT("dash.air_dashes"));
	B.ApplyHeroDash(Hero); // dash propre (heroes/demain_9.json > dash : speed 30, ticks 10)
	B.ReadReflex(Hero, Controller);
	B.Acceleration = C.Num(TEXT("movement.acceleration"));
	B.AirControl = C.Num(TEXT("movement.air_control"));
	B.JumpVelocity = C.Num(TEXT("jump.velocity"));
	B.GravityMultiplier = C.Num(TEXT("jump.gravity_multiplier"));
	B.InputBufferSeconds = C.Num(TEXT("input.buffer_seconds"));
	B.ShakeHurt = F.Num(TEXT("shake.hurt"));
	B.HitstopHurtMs = F.Int(TEXT("hitstop_ms.hurt"));
	B.bReadDodge = C.OptBool(TEXT("read_dodge.enabled"), false);
	B.ReadRefillAfterDashS = C.Opt(TEXT("read_dodge.refill_after_dash_seconds"), 0.f);
	B.ReadEmpoweredS = C.Opt(TEXT("read_dodge.empowered_seconds"), 0.f);
	B.ReadDamageBonus = C.Opt(TEXT("read_dodge.damage_bonus"), 0.f);
	Out.CritChanceBase = H.Opt(TEXT("stats.crit_chance"), 0.f);

	// --- attack ---
	Out.ComboDamage = H.Nums(TEXT("attack.combo_damage"), 3);
	Out.ComboKnockback = H.Nums(TEXT("attack.combo_knockback"), 3);
	Out.Range = H.Num(TEXT("attack.range"));
	Out.HalfAngleDeg = H.Num(TEXT("attack.half_angle_deg"));
	Out.Phases = D9ToInts(H.Nums(TEXT("attack.phases"), 3));
	Out.FinisherPhases = D9ToInts(H.Nums(TEXT("attack.finisher_phases"), 3));
	Out.ComboWindowTicks = H.Int(TEXT("attack.combo_window_ticks"));
	Out.AttackMoveFactor = H.Num(TEXT("attack.move_factor"));

	// --- dash_attack : fusion sur les défauts de player.gd (window_ticks absent de la fiche) ---
	Out.DashAttackDamage = H.Num(TEXT("dash_attack.damage"));
	Out.DashAttackKnockback = H.Num(TEXT("dash_attack.knockback"));
	Out.DashAttackStrikeTicks = H.Int(TEXT("dash_attack.strike_ticks"));
	Out.DashAttackStrikeSpeed = H.Num(TEXT("dash_attack.strike_speed"));
	Out.DashAttackHitRadius = H.Num(TEXT("dash_attack.hit_radius"));
	Out.DashAttackRecoverTicks = H.Int(TEXT("dash_attack.recover_ticks"));
	Out.DashAttackMissRecoverTicks = H.Int(TEXT("dash_attack.miss_recover_ticks"));
	Out.DashAttackWindowTicks = H.OptInt(TEXT("dash_attack.window_ticks"), 6);

	// --- skill ---
	Out.SkillDamage = H.Num(TEXT("skill.damage"));
	Out.SkillRange = H.Num(TEXT("skill.range"));
	Out.SkillCooldown = H.Num(TEXT("skill.cooldown"));
	Out.ReturnTime = H.Num(TEXT("skill.return_time"));
	Out.MarkTime = H.Num(TEXT("skill.mark_time"));
	Out.MarkBonus = H.Num(TEXT("skill.mark_bonus"));
	Out.DepartureEcho = H.Opt(TEXT("skill.departure_echo"), 0.f);
	Out.SweetFrom = H.Opt(TEXT("skill.sweet_from"), 0.f);
	Out.SweetMult = H.Opt(TEXT("skill.sweet_mult"), 1.f);
	Out.EarlyMult = H.Opt(TEXT("skill.early_mult"), 1.f);
	Out.LostMult = H.Opt(TEXT("skill.lost_mult"), 1.f);
	Out.DepartureRadius = H.Opt(TEXT("skill.departure_radius"), 2.8f);
	Out.EchoReturns = H.Opt(TEXT("skill.echo_returns"), 0.f);
	Out.MarkBurstRatio = H.Opt(TEXT("skill.mark_burst_ratio"), 0.f);
	Out.MarkBurstRadius = H.Opt(TEXT("skill.mark_burst_radius"), 0.f);
	Out.CooldownCutFloor = H.Opt(TEXT("skill.cooldown_cut_floor"), 0.f);
	Out.OutboundDamageRatio = H.Num(TEXT("skill.outbound_damage_ratio"));

	// --- ultimate ---
	Out.UltDamage = H.Num(TEXT("ultimate.damage"));
	Out.UltDistance = H.Num(TEXT("ultimate.distance"));
	Out.UltWindup = H.Num(TEXT("ultimate.windup"));
	Out.UltInvulnerability = H.Num(TEXT("ultimate.invulnerability"));
	Out.UltStrikes = H.Int(TEXT("ultimate.strikes"));
	Out.UltMaxTargets = H.Int(TEXT("ultimate.max_targets"));
	Out.UltStrikeSpacing = H.Num(TEXT("ultimate.strike_spacing"));
	Out.UltEchoDelay = H.Num(TEXT("ultimate.echo_delay"));
	Out.UltStepInterval = H.Num(TEXT("ultimate.step_interval"));
	Out.UltEchoInterval = H.Num(TEXT("ultimate.echo_interval"));
	Out.UltRadius = H.Num(TEXT("ultimate.radius"));
	// Plan d'ultime : défauts de `cast_camera.gd` pour une clé absente, aucun plan si la fiche n'a pas le bloc
	Out.bHasUltCamera = Hero.Has(TEXT("vfx.aaa.ult_camera.zoom_fov_deg"));
	Out.UltCamZoomFovDeg = H.Opt(TEXT("vfx.aaa.ult_camera.zoom_fov_deg"), -12.f);
	Out.UltCamZoomDistanceM = H.Opt(TEXT("vfx.aaa.ult_camera.zoom_distance"), -1.4f);
	Out.UltCamSnapFovDeg = H.Opt(TEXT("vfx.aaa.ult_camera.snap_fov_deg"), 9.f);
	Out.UltCamSnapDistanceM = H.Opt(TEXT("vfx.aaa.ult_camera.snap_distance"), 1.2f);
	Out.UltCamSnapS = H.Opt(TEXT("vfx.aaa.ult_camera.snap_s"), 0.08f);
	Out.UltCamSettleS = H.Opt(TEXT("vfx.aaa.ult_camera.settle_s"), 0.45f);
	Out.UltCamMaxHoldS = H.Opt(TEXT("vfx.aaa.ult_camera.max_hold_s"), 0.6f);
	Out.UltChargeMax = FMath::Max(H.Opt(TEXT("ultimate.charge_max"), 100.f), 1.f);
	Out.UltGainHit = H.Opt(TEXT("ultimate.gain_hit"), 0.f);
	Out.UltGainKill = H.Opt(TEXT("ultimate.gain_kill"), 0.f);
	Out.UltGainInterrupt = H.Opt(TEXT("ultimate.gain_interrupt"), 0.f);
	Out.UltGainPer5DamageTaken = H.Opt(TEXT("ultimate.gain_per_5_damage_taken"), 0.f);
	Out.UltTags = Hero.Texts(TEXT("ultimate.tags"));

	// --- passive ---
	Out.Omnivamp = H.Num(TEXT("passive.omnivamp"));
	Out.AreaOmnivamp = H.Num(TEXT("passive.area_omnivamp"));
	Out.OmnivampRange = H.Num(TEXT("passive.omnivamp_range"));
	Out.HealCapacity = H.Num(TEXT("passive.heal_capacity"));
	Out.HealRegen = H.Num(TEXT("passive.heal_regen"));
	Out.ReserveBonusPerLevel = H.Opt(TEXT("passive.reserve_bonus_per_level"), 0.5f);
	Out.ReturnReserveIcd = H.Opt(TEXT("passive.return_reserve_icd"), 3.6f);

	// --- combos > dive (défauts de hero_moves.gd quand une clé manque) ---
	Out.DiveSpeedH = H.Opt(TEXT("combos.dive.speed_h"), 15.f);
	Out.DiveSpeedV = H.Opt(TEXT("combos.dive.speed_v"), 15.f);
	Out.DiveHitRadius = H.Opt(TEXT("combos.dive.hit_radius"), 0.9f);
	Out.DiveDamage = H.Opt(TEXT("combos.dive.damage"), 18.f);
	Out.DiveDamagePerBounce = H.Opt(TEXT("combos.dive.damage_per_bounce"), 4.f);
	Out.DiveKnockback = H.Opt(TEXT("combos.dive.knockback"), 8.f);
	Out.DiveMaxTicks = H.OptInt(TEXT("combos.dive.max_ticks"), 30);
	Out.DiveBounceUp = H.Opt(TEXT("combos.dive.bounce_up"), 8.5f);
	Out.DiveBounceBack = H.Opt(TEXT("combos.dive.bounce_back"), 3.f);
	Out.DiveMaxBounces = H.OptInt(TEXT("combos.dive.max_bounces"), 3);
	Out.DiveMissRecoverTicks = H.OptInt(TEXT("combos.dive.miss_recover_ticks"), 10);
	if (!Hero.HasObject(TEXT("combos.dive")))
	{
		OutErrors.Add(TEXT("heroes/demain_9.json > combos.dive : absent (Piqué)"));
	}

	// --- combos > charge (Élan) ---
	Out.bHasCharge = Hero.HasObject(TEXT("combos.charge"));
	if (Out.bHasCharge)
	{
		Out.ChargeHoldTicks = H.OptInt(TEXT("combos.charge.hold_ticks"), 16);
		Out.ChargeMinTicks = H.OptInt(TEXT("combos.charge.min_ticks"), 18);
		Out.ChargeFullTicks = H.OptInt(TEXT("combos.charge.full_ticks"), 54);
		Out.ChargeMoveFactor = H.Opt(TEXT("combos.charge.move_factor"), 0.4f);
		D9ReadRange(Hero, TEXT("combos.charge.damage"), Out.ChargeDamageMin, Out.ChargeDamageMax, OutErrors);
		D9ReadRange(Hero, TEXT("combos.charge.knockback"), Out.ChargeKnockbackMin, Out.ChargeKnockbackMax, OutErrors);
		D9ReadRange(Hero, TEXT("combos.charge.strike_ticks"), Out.ChargeStrikeTicksMin, Out.ChargeStrikeTicksMax, OutErrors);
		Out.ChargeStrikeSpeed = H.Opt(TEXT("combos.charge.strike_speed"), 26.f);
		Out.ChargeHitRadius = H.Opt(TEXT("combos.charge.hit_radius"), 1.3f);
		Out.ChargeRecoverTicks = H.OptInt(TEXT("combos.charge.recover_ticks"), 8);
		Out.bChargeEcho = Hero.Has(TEXT("combos.charge.echo_delay_ticks"));
		Out.ChargeEchoDelayTicks = H.OptInt(TEXT("combos.charge.echo_delay_ticks"), 24);
		Out.ChargeEchoDamageRatio = H.Opt(TEXT("combos.charge.echo_damage_ratio"), 0.6f);
		Out.ChargeFullSound = Hero.TextOr(TEXT("combos.charge.full_sound"), TEXT("gem"));
	}

	// --- combos > pause_finisher (Talon à retardement) ---
	Out.bHasPause = Hero.HasObject(TEXT("combos.pause_finisher"));
	Out.PauseMinTicks = H.OptInt(TEXT("combos.pause_finisher.pause_min"), 12);
	Out.PauseMaxTicks = H.OptInt(TEXT("combos.pause_finisher.pause_max"), 40);
	Out.HeelEchoDelayTicks = H.OptInt(TEXT("combos.pause_finisher.echo_delay_ticks"), 21);
	Out.HeelEchoDamageRatio = H.Opt(TEXT("combos.pause_finisher.echo_damage_ratio"), 0.7f);

	// --- Combos de l'audit des héros (2026-12-05) : présents = actifs ---
	Out.bParadox = Hero.HasObject(TEXT("combos.paradox"));
	Out.ParadoxDamageRatio = H.Opt(TEXT("combos.paradox.damage_ratio"), 1.f);
	Out.bAnchoredDive = Hero.HasObject(TEXT("combos.anchored_dive"));
	Out.AnchoredDiveBounce = H.OptInt(TEXT("combos.anchored_dive.bounce"), 3);
	Out.AnchoredDiveRefundS = H.Opt(TEXT("combos.anchored_dive.refund_s"), 0.5f);
	Out.bReverseElan = Hero.HasObject(TEXT("combos.reverse_elan"));
	Out.bCounterTime = Hero.HasObject(TEXT("combos.counter_time"));
	Out.bHeelRefund = Hero.HasObject(TEXT("combos.heel_refund"));
	Out.HeelRefundDash = H.Opt(TEXT("combos.heel_refund.dash_refund"), 0.5f);
	Out.HeelRefundCooldownS = H.Opt(TEXT("combos.heel_refund.cooldown_s"), 2.f);

	// --- Légendaires (loot_items.json > special_params), défauts de ItemDB.special_param côté Godot ---
	Out.EchoMarksDamageBonus = Loot.NumberOr(TEXT("special_params.echo_marks.damage_bonus"), 0.5f);
	Out.EchoMarksMarkTime = Loot.NumberOr(TEXT("special_params.echo_marks.mark_time"), 0.f);
	Out.ZeroPointRadius = Loot.NumberOr(TEXT("special_params.zero_point.radius"), 3.6f);
	Out.ZeroPointPoolRatio = Loot.NumberOr(TEXT("special_params.zero_point.pool_ratio"), 0.5f);
	Out.AnchorBurstDamage = Loot.NumberOr(TEXT("special_params.unique_anchor_burst.damage"), 30.f);
	Out.AnchorBurstRadius = Loot.NumberOr(TEXT("special_params.unique_anchor_burst.radius"), 2.8f);

	// --- hero_controller.json : visée et super-armure ---
	Out.MeleeSnapDeg = C.Num(TEXT("aim.assist.melee_snap_deg"));
	Out.MeleeSnapRangeM = C.Opt(TEXT("aim.assist.melee_snap_range_m"), 4.5f);
	Out.AimOriginHeight = C.Opt(TEXT("aim.origin_height"), 1.2f);
	Out.bSuperArmor = C.OptBool(TEXT("super_armor.enabled"), false);
	Out.SuperArmorInterrupters = Controller.Texts(TEXT("super_armor.interrupters"));
	Out.bBossesInterrupt = C.OptBool(TEXT("super_armor.bosses_interrupt"), true);

	// --- feedback.json ---
	Out.HitstopHitMs = F.Int(TEXT("hitstop_ms.hit"));
	Out.HitstopHeavyMs = F.Int(TEXT("hitstop_ms.heavy"));
	Out.HitstopCritMs = F.Int(TEXT("hitstop_ms.crit"));
	Out.HitstopHeavyCritMs = F.OptInt(TEXT("hitstop_ms.heavy_crit"), Out.HitstopCritMs);
	Out.HitstopFinisherMs = F.Int(TEXT("hitstop_ms.finisher"));
	Out.HitstopTemperMs = F.OptInt(TEXT("hitstop_ms.temper"), Out.HitstopFinisherMs);
	Out.HitstopUltimateMs = F.Int(TEXT("hitstop_ms.ultimate"));
	Out.ShakeHit = F.Num(TEXT("shake.hit"));
	Out.ShakeCrit = F.Num(TEXT("shake.crit"));
	Out.ShakeFinisher = F.Num(TEXT("shake.finisher"));
	Out.ShakeTemper = F.Opt(TEXT("shake.temper"), Out.ShakeFinisher);
	Out.ShakeProjectile = F.Num(TEXT("shake.projectile"));
	Out.ShakeUltimate = F.Num(TEXT("shake.ultimate"));
	Out.KickLightM = F.Num(TEXT("shake.kick.light_m"));
	Out.KickCritM = F.Num(TEXT("shake.kick.crit_m"));
	Out.KickFinisherM = F.Num(TEXT("shake.kick.finisher_m"));

	// Cohérence : un combo de Demain-9 a trois coups (demi-angles propres à chaque coup, voir FBSDemain9Kit)
	if (Out.ComboDamage.Num() != 3 || Out.ComboKnockback.Num() != 3)
	{
		OutErrors.Add(TEXT("heroes/demain_9.json > attack : combo_damage et combo_knockback ont 3 coups"));
	}
	if (Out.Phases.Num() != 3 || Out.FinisherPhases.Num() != 3)
	{
		OutErrors.Add(TEXT("heroes/demain_9.json > attack : phases et finisher_phases ont 3 valeurs"));
	}
	return OutErrors.Num() == ErrorsBefore;
}
