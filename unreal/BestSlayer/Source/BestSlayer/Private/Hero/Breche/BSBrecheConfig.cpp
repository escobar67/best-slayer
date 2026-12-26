#include "Hero/Breche/BSBrecheConfig.h"

#include "Hero/Common/BSFlatJson.h"

namespace
{
	TArray<int32> BrecheToInts(const TArray<float>& Values)
	{
		TArray<int32> Out;
		for (const float V : Values)
		{
			Out.Add(FMath::RoundToInt(V));
		}
		return Out;
	}

	/** Réglage [min, max] d'une charge (`hero_moves.gd > scaled`) : une liste de 2 nombres, ou un nombre seul. */
	void BrecheReadRange(const FBSFlatReader& R, const FString& Key, float& OutMin, float& OutMax)
	{
		if (!R.Raw().Range(Key, OutMin, OutMax))
		{
			OutMin = OutMax = R.Num(Key);
		}
	}
}

bool FBSBrecheConfig::Parse(const FBSFlatJson& Hero, const FBSFlatJson& Controller, const FBSFlatJson& Feedback,
	const FBSFlatJson& Loot, FBSBrecheConfig& Out, TArray<FString>& OutErrors)
{
	const int32 ErrorsBefore = OutErrors.Num();
	const FBSFlatReader H(Hero, TEXT("heroes/breche.json"), OutErrors);
	const FBSFlatReader C(Controller, TEXT("hero_controller.json"), OutErrors);
	const FBSFlatReader F(Feedback, TEXT("feedback.json"), OutErrors);
	const FBSFlatReader L(Loot, TEXT("loot_items.json"), OutErrors);
	TArray<FString>& E = OutErrors;

	// --- Corps commun (FBSHeroBody) ---
	FBSHeroBodyConfig& B = Out.Body;
	B.MaxHealth = H.Num(TEXT("stats.max_health"));
	B.MoveSpeed = H.Num(TEXT("stats.move_speed"));
	B.Armor = H.Num(TEXT("stats.armor"));
	B.DashCooldown = H.Num(TEXT("stats.dash_cooldown"));
	B.KnockbackResist = H.Opt(TEXT("stats.knockback_resist"), 0.f);
	B.DashSpeed = C.Num(TEXT("dash.speed"));
	B.DashDurationTicks = C.Int(TEXT("dash.duration_ticks"));
	B.DashCooldownMultFloor = C.Num(TEXT("dash.cooldown_mult_floor"));
	B.DashCooldownMinExtraSeconds = C.Num(TEXT("dash.cooldown_min_extra_seconds"));
	B.AirDashes = C.Int(TEXT("dash.air_dashes"));
	B.Acceleration = C.Num(TEXT("movement.acceleration"));
	B.AirControl = C.Num(TEXT("movement.air_control"));
	B.JumpVelocity = C.Num(TEXT("jump.velocity"));
	B.GravityMultiplier = C.Num(TEXT("jump.gravity_multiplier"));
	B.InputBufferSeconds = C.Num(TEXT("input.buffer_seconds"));
	B.bReadDodge = C.OptBool(TEXT("read_dodge.enabled"), false);
	B.ReadRefillAfterDashS = C.Num(TEXT("read_dodge.refill_after_dash_seconds"));
	B.ReadEmpoweredS = C.Num(TEXT("read_dodge.empowered_seconds"));
	B.ReadDamageBonus = C.Num(TEXT("read_dodge.damage_bonus"));
	B.ShakeHurt = F.Num(TEXT("shake.hurt"));
	B.HitstopHurtMs = F.Int(TEXT("hitstop_ms.hurt"));
	// Dash propre au héros : le bélier (`breche.json > dash` : speed, ticks)
	B.ApplyHeroDash(Hero);
	B.ReadReflex(Hero, Controller);
	Out.Armor = B.Armor;

	Out.ComboDamage = H.Nums(TEXT("attack.combo_damage"), 3);
	Out.ComboKnockback = H.Nums(TEXT("attack.combo_knockback"), 3);
	Out.Range = H.Num(TEXT("attack.range"));
	Out.Phases = BrecheToInts(H.Nums(TEXT("attack.phases"), 3));
	Out.FinisherPhases = BrecheToInts(H.Nums(TEXT("attack.finisher_phases"), 3));
	Out.ComboWindowTicks = H.Int(TEXT("attack.combo_window_ticks"));
	Out.AttackMoveFactor = H.Num(TEXT("attack.move_factor"));
	Out.Convergence = H.Num(TEXT("attack.convergence"));
	Out.ShockRadius = H.Num(TEXT("attack.shock_radius"));

	Out.SkillDamage = H.Num(TEXT("skill.damage"));
	Out.SkillRange = H.Num(TEXT("skill.range"));
	Out.SkillCooldown = H.Num(TEXT("skill.cooldown"));
	Out.GuardTime = H.Num(TEXT("skill.guard_time"));
	Out.bShockFollowsRange = Hero.NumberOr(TEXT("attack.shock_follows_range"), 0.f) != 0.f;
	Out.ClickThrowsS = Hero.NumberOr(TEXT("skill.click_throws_s"), 0.f);
	Out.ThrowRuptureTicks = FMath::RoundToInt(Hero.NumberOr(TEXT("skill.rupture_ticks"), 0.f));
	Out.ThrowRuptureHeat = FMath::RoundToInt(Hero.NumberOr(TEXT("skill.rupture_heat"), 0.f));
	Out.GuardDamageMult = H.Num(TEXT("skill.guard_damage_mult"));
	Out.ImpactConversion = H.Num(TEXT("skill.impact_conversion"));
	Out.ImpactCap = H.Num(TEXT("skill.impact_cap"));
	Out.bAutoThrow = H.Num(TEXT("skill.auto_throw")) != 0.f;
	Out.GuardMoveMult = H.Num(TEXT("skill.guard_move_mult"));
	Out.ParryWindowS = H.Num(TEXT("skill.parry_window_s"));
	Out.ParryStunS = H.Num(TEXT("skill.parry_stun_s"));
	Out.GuardArmorStep = H.Num(TEXT("skill.guard_armor_step"));
	Out.GuardArmorCap = H.Num(TEXT("skill.guard_armor_cap"));

	Out.UltDamage = H.Num(TEXT("ultimate.damage"));
	Out.UltStockRatio = H.Num(TEXT("ultimate.stock_ratio"));
	Out.UltDistance = H.Num(TEXT("ultimate.distance"));
	Out.UltWindup = H.Num(TEXT("ultimate.windup"));
	Out.UltKnockback = H.Num(TEXT("ultimate.knockback"));
	Out.UltWaveTime = H.Num(TEXT("ultimate.wave_time"));
	Out.UltChargedGuardTime = H.Num(TEXT("ultimate.charged_guard_time"));
	// Godot : `u.get("invulnerability", 0.5)` ; Brèche n'a pas la clé
	Out.UltInvulnerability = H.Opt(TEXT("ultimate.invulnerability"), 0.5f);
	Out.GaugeTemplate.Configure(H.Num(TEXT("ultimate.charge_max")), H.Opt(TEXT("ultimate.gain_hit"), 0.f),
		H.Opt(TEXT("ultimate.gain_kill"), 0.f), H.Opt(TEXT("ultimate.gain_burst"), 0.f),
		H.Opt(TEXT("ultimate.gain_interrupt"), 0.f), H.Opt(TEXT("ultimate.gain_per_5_damage_taken"), 0.f),
		Hero.Texts(TEXT("ultimate.tags")));

	Out.ArmorDamagePerPoint = H.Num(TEXT("passive.armor_damage_per_point"));
	Out.ArmorDamageCap = H.Num(TEXT("passive.armor_damage_cap"));
	Out.ResonancePerHit = Hero.NumberOr(TEXT("passive.resonance_per_hit"), 0.f);
	Out.ResonanceMax = FMath::RoundToInt(Hero.NumberOr(TEXT("passive.resonance_max"), 0.f));

	Out.RamSpeed = H.Num(TEXT("dash.speed"));
	Out.RamTicks = H.Int(TEXT("dash.ticks"));
	Out.RamDamage = H.Num(TEXT("dash.damage"));
	Out.RamKnockback = H.Num(TEXT("dash.knockback"));
	Out.RamHitRadius = H.Num(TEXT("dash.hit_radius"));
	Out.RamWaveDamage = H.Num(TEXT("dash_attack.damage"));
	Out.RamWaveKnockback = H.Num(TEXT("dash_attack.knockback"));
	Out.RamWaveRadius = H.Num(TEXT("dash_attack.radius"));
	Out.RamWaveRecoverTicks = H.Int(TEXT("dash_attack.recover_ticks"));
	Out.bRamCooldownAfterRecover = H.Opt(TEXT("dash_attack.cooldown_after_recover"), 0.f) != 0.f;

	Out.PlungeDamage = H.Num(TEXT("plunge.damage"));
	Out.PlungeKnockback = H.Num(TEXT("plunge.knockback"));
	Out.PlungeRadius = H.Num(TEXT("plunge.radius"));
	Out.PlungeFallSpeed = H.Num(TEXT("plunge.fall_speed"));
	Out.PlungeRecoverTicks = H.Int(TEXT("plunge.recover_ticks"));

	Out.ChargeHoldTicks = H.Int(TEXT("combos.charge.hold_ticks"));
	Out.ChargeMinTicks = H.Int(TEXT("combos.charge.min_ticks"));
	Out.ChargeFullTicks = H.Int(TEXT("combos.charge.full_ticks"));
	Out.ChargeMoveFactor = H.Num(TEXT("combos.charge.move_factor"));
	Out.ChargeFrontBlock = H.Num(TEXT("combos.charge.front_block"));
	Out.ChargeFrontHalfAngleDeg = H.Num(TEXT("combos.charge.front_half_angle_deg"));
	BrecheReadRange(H, TEXT("combos.charge.reach"), Out.PushReachMin, Out.PushReachMax);
	Out.PushHalfAngleDeg = H.Num(TEXT("combos.charge.half_angle_deg"));
	BrecheReadRange(H, TEXT("combos.charge.damage"), Out.PushDamageMin, Out.PushDamageMax);
	BrecheReadRange(H, TEXT("combos.charge.knockback"), Out.PushKnockbackMin, Out.PushKnockbackMax);
	Out.PushRecoverTicks = H.Int(TEXT("combos.charge.recover_ticks"));
	Out.LeapSpeed = H.Num(TEXT("combos.jump_cancel.leap_speed"));
	Out.LeapMinForwardDot = H.Num(TEXT("combos.jump_cancel.min_forward_dot"));
	Out.LineLength = H.Num(TEXT("combos.plunge_line.length"));
	Out.LineHalfWidth = H.Num(TEXT("combos.plunge_line.half_width"));
	Out.LineDamage = H.Num(TEXT("combos.plunge_line.damage"));
	Out.LineKnockback = H.Num(TEXT("combos.plunge_line.knockback"));
	Out.RiposteWindowS = H.Num(TEXT("combos.riposte.window_s"));
	Out.RiposteStunS = H.Num(TEXT("combos.riposte.stun_s"));
	Out.ArmoredRamStockMult = H.Num(TEXT("combos.armored_ram.stock_mult"));
	Out.ChargedRuptureWindowTicks = H.Int(TEXT("combos.charged_rupture.window_ticks"));
	Out.AnchorWindowS = H.Num(TEXT("combos.rupture_anchor.window_s"));
	Out.AnchorMaxDistance = H.Num(TEXT("combos.rupture_anchor.max_distance"));
	Out.AnchorDamageMult = H.Num(TEXT("combos.rupture_anchor.damage_mult"));
	Out.BastionMinStock = H.Num(TEXT("combos.bastion.min_stock"));
	Out.BastionWalls = H.Int(TEXT("combos.bastion.walls"));
	Out.BastionDurationS = H.Num(TEXT("combos.bastion.duration_s"));
	Out.BastionDistance = H.Num(TEXT("combos.bastion.distance"));
	Out.BastionWidth = H.Num(TEXT("combos.bastion.width"));
	Out.BastionThickness = H.Num(TEXT("combos.bastion.thickness"));
	Out.StatureScale = H.Num(TEXT("stature.scale"));
	Out.ChargeFullSound = Hero.TextOr(TEXT("combos.charge.full_sound"), FString());
	// Clés logiques lues par le kit (`player._attack_sfx`) : les autres restent côté Godot
	static const TCHAR* const SfxNames[] = {TEXT("swing"), TEXT("finisher"), TEXT("impact"), TEXT("thrust"),
		TEXT("plunge"), TEXT("parry"), TEXT("dash"), TEXT("ult_windup"), TEXT("ult_release"), TEXT("skill_throw"),
		TEXT("guard"), TEXT("quake")};
	for (const TCHAR* Name : SfxNames)
	{
		FString Event;
		if (Hero.Text(FString(TEXT("sfx.")) + FString(Name), Event))
		{
			Out.SfxKeys.Add(FString(Name));
			Out.SfxEvents.Add(Event);
		}
	}

	Out.TurnSpeed = C.Num(TEXT("movement.turn_speed"));
	Out.bSuperArmor = C.OptBool(TEXT("super_armor.enabled"), false);
	Out.bBossesInterrupt = C.OptBool(TEXT("super_armor.bosses_interrupt"), true);
	Out.SuperArmorInterrupters = Controller.Texts(TEXT("super_armor.interrupters"));

	Out.HitstopHitMs = F.Int(TEXT("hitstop_ms.hit"));
	Out.HitstopHeavyMs = F.Int(TEXT("hitstop_ms.heavy"));
	Out.HitstopUltimateMs = F.Int(TEXT("hitstop_ms.ultimate"));
	Out.ShakeHit = F.Num(TEXT("shake.hit"));
	Out.ShakeFinisher = F.Num(TEXT("shake.finisher"));
	Out.HitstopTemperMs = F.OptInt(TEXT("hitstop_ms.temper"), Out.HitstopHeavyMs);
	Out.ShakeTemper = F.Opt(TEXT("shake.temper"), Out.ShakeFinisher);
	Out.ShakeUltimate = F.Num(TEXT("shake.ultimate"));
	Out.KickLightM = F.Num(TEXT("shake.kick.light_m"));
	Out.KickFinisherM = F.Num(TEXT("shake.kick.finisher_m"));

	Out.HitstopReturnS = F.Num(TEXT("hitstop_return.s"));
	Out.HitstopReturnMaxM = F.Num(TEXT("hitstop_return.max_m"));
	Out.FreezeShakeM = F.Num(TEXT("hitstop_freeze.shake_m"));
	Out.FreezeShakeHz = F.Num(TEXT("hitstop_freeze.shake_hz"));
	Out.DashFovKickDeg = F.Num(TEXT("dash_fov_kick"));
	Out.DashFovLerpK = C.Num(TEXT("dash.fov_lerp_k"));

	Out.GravityDelayS = L.Num(TEXT("special_params.citadel_gravity.delay"));
	Out.GravityForce = L.Num(TEXT("special_params.citadel_gravity.force"));
	Out.GravityPullRadiusMult = L.Num(TEXT("special_params.citadel_gravity.pull_radius_mult"));
	Out.GravityReleaseKnockback = L.Num(TEXT("special_params.citadel_gravity.release_knockback"));
	Out.GravityStunS = L.Num(TEXT("special_params.citadel_gravity.stun"));
	Out.GuardBurstDamage = L.Num(TEXT("special_params.unique_guard_burst.damage"));
	Out.GuardBurstRadius = L.Num(TEXT("special_params.unique_guard_burst.radius"));

	// Cohérence : un combo incomplet rendrait le kit injouable
	if (Out.ComboDamage.Num() != 3 || Out.ComboKnockback.Num() != 3)
	{
		E.Add(TEXT("heroes/breche.json > attack : combo_damage et combo_knockback ont 3 coups (droite, gauche, rupture)"));
	}
	if (Out.Phases.Num() != 3 || Out.FinisherPhases.Num() != 3)
	{
		E.Add(TEXT("heroes/breche.json > attack : phases et finisher_phases ont 3 valeurs (préparation, coup, récupération)"));
	}
	return OutErrors.Num() == ErrorsBefore;
}
