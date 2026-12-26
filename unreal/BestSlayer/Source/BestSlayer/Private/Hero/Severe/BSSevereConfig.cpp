#include "Hero/Severe/BSSevereConfig.h"

#include "Hero/Common/BSFlatJson.h"
#include "Hero/Common/BSKitBolts.h"

namespace
{
	/** Liste [min, max] ou nombre seul (`hero_moves.gd > scaled`) ; Default si la clé manque. */
	void SevereReadRange(const FBSFlatJson& J, const FString& Key, float (&Out)[2])
	{
		float Lo = Out[0];
		float Hi = Out[1];
		if (J.Range(Key, Lo, Hi))
		{
			Out[0] = Lo;
			Out[1] = Hi;
		}
	}

	TArray<int32> SevereToInts(const TArray<float>& Values)
	{
		TArray<int32> Out;
		for (const float V : Values)
		{
			Out.Add(FMath::RoundToInt(V));
		}
		return Out;
	}
}

bool FBSSevereConfig::Load(const FBSFlatJson& Hero, const FBSFlatJson& Controller, const FBSFlatJson& Feedback,
	const FBSFlatJson& Stats, const FBSFlatJson& Loot, FBSSevereConfig& Out, TArray<FString>& Errors)
{
	const int32 ErrorsBefore = Errors.Num();
	FBSFlatReader H(Hero, TEXT("heroes/severe.json"), Errors);
	FBSFlatReader C(Controller, TEXT("hero_controller.json"), Errors);
	FBSFlatReader F(Feedback, TEXT("feedback.json"), Errors);
	FBSFlatReader S(Stats, TEXT("stats.json"), Errors);
	FBSFlatReader L(Loot, TEXT("loot_items.json"), Errors);

	// --- Corps : mêmes sources que le chargeur du Fantassin (FBSCombatDataLoader), dash propre à Sévère ---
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
	B.ApplyHeroDash(Hero);
	B.ReadReflex(Hero, Controller);
	B.Acceleration = C.Num(TEXT("movement.acceleration"));
	B.AirControl = C.Num(TEXT("movement.air_control"));
	B.JumpVelocity = C.Num(TEXT("jump.velocity"));
	B.GravityMultiplier = C.Num(TEXT("jump.gravity_multiplier"));
	B.InputBufferSeconds = C.Num(TEXT("input.buffer_seconds"));
	B.bReadDodge = Controller.BoolOr(TEXT("read_dodge.enabled"), false);
	B.ReadRefillAfterDashS = C.Opt(TEXT("read_dodge.refill_after_dash_seconds"), 0.f);
	B.ReadEmpoweredS = C.Opt(TEXT("read_dodge.empowered_seconds"), 0.f);
	B.ReadDamageBonus = C.Opt(TEXT("read_dodge.damage_bonus"), 0.f);
	B.HitstopHurtMs = F.Int(TEXT("hitstop_ms.hurt"));
	B.ShakeHurt = F.Num(TEXT("shake.hurt"));
	B.KnockbackResist = S.Num(TEXT("stats.knockback_resist.base"));
	Out.TurnSpeed = C.Num(TEXT("movement.turn_speed"));
	Out.AimOriginHeight = C.Opt(TEXT("aim.origin_height"), 1.2f);
	Out.AimGroundMinM = C.Opt(TEXT("aim.ground_min_m"), 1.5f);

	// --- Attaque ---
	Out.ComboDamage = H.Nums(TEXT("attack.combo_damage"), 3);
	Out.ComboKnockback = H.Nums(TEXT("attack.combo_knockback"), 3);
	Out.Range = H.Num(TEXT("attack.range"));
	Out.Phases = SevereToInts(H.Nums(TEXT("attack.phases"), 3));
	Out.FinisherPhases = SevereToInts(H.Nums(TEXT("attack.finisher_phases"), 3));
	Out.ComboWindowTicks = H.Int(TEXT("attack.combo_window_ticks"));
	Out.MoveFactor = H.Opt(TEXT("attack.move_factor"), 1.f);
	Out.HoldTime = H.Num(TEXT("attack.hold_time"));
	Out.OutboundTime = H.Num(TEXT("attack.outbound_time"));
	Out.SplitTime = H.Num(TEXT("attack.split_time"));
	Out.SplitWidth = H.Num(TEXT("attack.split_width"));
	Out.ReturnTime = H.Num(TEXT("attack.return_time"));
	Out.FlightHasteFloor = H.Opt(TEXT("attack.flight_haste_floor"), 0.f);
	Out.FloorClearance = H.Opt(TEXT("attack.floor_clearance"), 0.35f);
	Out.ReturnRadius = H.Opt(TEXT("attack.return_radius"), 0.f);
	Out.EdgeBonus = H.Opt(TEXT("attack.edge_bonus"), 0.f);
	Out.EdgeFrom = H.Opt(TEXT("attack.edge_from"), 0.f);
	Out.EdgeTo = H.Opt(TEXT("attack.edge_to"), 0.f);
	Out.FinisherBonusPerExtra = H.Opt(TEXT("attack.finisher_bonus_per_extra"), 8.f);
	Out.ShardDamage = H.Opt(TEXT("attack.shard_damage"), 8.f);
	Out.ShardRange = H.Opt(TEXT("attack.shard_range"), 7.f);
	Out.ShardSpeed = H.Opt(TEXT("attack.shard_speed"), 22.f);
	Out.ShardSpreadDeg = H.Opt(TEXT("attack.shard_spread_deg"), 50.f);
	Out.ShardStepDeg = H.Opt(TEXT("attack.shard_step_deg"), 12.f);
	Out.ShardHitRadius = H.Opt(TEXT("attack.shard_hit_radius"), 0.45f);
	Out.ShardKnockback = H.Opt(TEXT("attack.shard_knockback"), 2.f);

	// --- Compétence ---
	Out.SkillDamage = H.Opt(TEXT("skill.damage"), 12.f);
	Out.SkillRange = H.Opt(TEXT("skill.range"), 4.7f);
	Out.SkillCooldown = H.Num(TEXT("skill.cooldown"));
	Out.SealRadius = H.Opt(TEXT("skill.radius"), 2.5f);
	Out.Pulses = H.OptInt(TEXT("skill.pulses"), 4);
	Out.PulseInterval = H.Opt(TEXT("skill.pulse_interval"), 0.35f);
	Out.DetonationDamage = H.Opt(TEXT("skill.detonation_damage"), 26.f);
	Out.DetonationPerPulse = H.Opt(TEXT("skill.detonation_per_pulse"), 0.f);
	Out.DetonationRadiusBonus = H.Opt(TEXT("skill.detonation_radius_bonus"), 0.5f);
	Out.EmberDamage = H.Opt(TEXT("skill.ember_damage"), 18.f);
	Out.EmberRange = H.Opt(TEXT("skill.ember_range"), 10.f);
	Out.EmberSpeed = H.Opt(TEXT("skill.ember_speed"), 18.f);
	Out.EmberFlight = H.Opt(TEXT("skill.ember_flight"), 15.f);
	Out.EmberHitRadius = H.Opt(TEXT("skill.ember_hit_radius"), 0.45f);
	Out.EmberKnockback = H.Opt(TEXT("skill.ember_knockback"), 0.f);
	Out.CooldownCutFloor = H.Opt(TEXT("skill.cooldown_cut_floor"), 0.f);

	// --- Ultime ---
	Out.UltDamage = H.Num(TEXT("ultimate.damage"));
	Out.UltDistance = H.Num(TEXT("ultimate.distance"));
	Out.UltKnockback = H.Num(TEXT("ultimate.knockback"));
	Out.UltHalfAngleDeg = H.Num(TEXT("ultimate.half_angle_deg"));
	Out.UltTravelTime = H.Num(TEXT("ultimate.travel_time"));
	Out.UltWindup = H.Opt(TEXT("ultimate.windup"), 0.3f);
	Out.UltInvulnerability = H.Opt(TEXT("ultimate.invulnerability"), 0.5f);
	Out.EchoWaveDelay = H.Opt(TEXT("ultimate.echo_wave_delay"), 0.5f);
	Out.EchoWaveReach = H.Opt(TEXT("ultimate.echo_wave_reach"), 1.f);
	Out.EchoBraises = H.Opt(TEXT("ultimate.echo_braises"), 0.f);
	Out.UltChargeMax = H.Opt(TEXT("ultimate.charge_max"), 100.f);
	Out.UltGainHit = H.Opt(TEXT("ultimate.gain_hit"), 0.f);
	Out.UltGainKill = H.Opt(TEXT("ultimate.gain_kill"), 0.f);
	Out.UltGainBurst = H.Opt(TEXT("ultimate.gain_burst"), 0.f);
	Out.UltGainInterrupt = H.Opt(TEXT("ultimate.gain_interrupt"), 0.f);
	Out.UltGainPer5DamageTaken = H.Opt(TEXT("ultimate.gain_per_5_damage_taken"), 0.f);
	Out.UltTags = Hero.Texts(TEXT("ultimate.tags"));

	// --- Passif ---
	Out.bHasBraise = Hero.HasObject(TEXT("passive.braise"));
	Out.BraiseMaxStacks = H.OptInt(TEXT("passive.braise.max_stacks"), 3);
	Out.BraiseDuration = H.Opt(TEXT("passive.braise.duration"), 4.f);
	Out.BraiseDamagePerStack = H.Opt(TEXT("passive.braise.damage_per_stack"), 10.f);
	Out.BraiseFromTags = Hero.Texts(TEXT("passive.braise.from_tags"));

	// --- Lévitation (obligatoire : Sévère ne marche pas) ---
	Out.RiseVelocity = H.Num(TEXT("levitation.rise_velocity"));
	Out.LevitationGravityMultiplier = H.Num(TEXT("levitation.gravity_multiplier"));
	Out.FallSpeedMax = H.Num(TEXT("levitation.fall_speed_max"));
	Out.HoverHeight = H.Num(TEXT("levitation.hover_height"));
	Out.HoverBob = H.Num(TEXT("levitation.bob_height"));
	Out.AirCastHoverTicks = H.Int(TEXT("levitation.air_cast.hover_ticks"));
	Out.AirCastImpactTick = H.Int(TEXT("levitation.air_cast.impact_tick"));
	Out.AirCastDamage = H.Opt(TEXT("levitation.air_cast.damage"), 28.f);
	Out.AirCastKnockback = H.Opt(TEXT("levitation.air_cast.knockback"), 14.f);
	Out.AirCastRadius = H.Opt(TEXT("levitation.air_cast.radius"), 3.4f);
	Out.AirCastForwardOffset = H.Opt(TEXT("levitation.air_cast.forward_offset"), 0.f);
	Out.AirCastDescentSpeed = H.Num(TEXT("levitation.air_cast.descent_speed"));
	Out.AirCastShake = H.Opt(TEXT("levitation.air_cast.shake"), 0.45f);
	Out.AirCastSealRefund = H.Opt(TEXT("levitation.air_cast.seal_refund"), 1.f);

	// --- Combos ---
	Out.bHasCharge = Hero.HasObject(TEXT("combos.charge"));
	if (Out.bHasCharge)
	{
		Out.ChargeHoldTicks = H.OptInt(TEXT("combos.charge.hold_ticks"), 16);
		Out.ChargeMinTicks = H.OptInt(TEXT("combos.charge.min_ticks"), 18);
		Out.ChargeFullTicks = H.OptInt(TEXT("combos.charge.full_ticks"), 54);
		Out.ChargeMoveFactor = H.Opt(TEXT("combos.charge.move_factor"), 0.4f);
		Out.ChargeBaseProjectiles = H.OptInt(TEXT("combos.charge.base_projectiles"), 2);
		Out.ChargeBonusPerProjectile = FMath::Max(H.OptInt(TEXT("combos.charge.bonus_per_projectile"), 1), 1);
		Out.ChargeMaxProjectiles = H.OptInt(TEXT("combos.charge.max_projectiles"), 0);
		Out.bChargeSpreadStep = Hero.Has(TEXT("combos.charge.spread_step_deg"));
		Out.ChargeSpreadStepDeg = H.Opt(TEXT("combos.charge.spread_step_deg"), 0.f);
		SevereReadRange(Hero, TEXT("combos.charge.spread_deg"), Out.ChargeSpreadDeg);
		SevereReadRange(Hero, TEXT("combos.charge.damage"), Out.ChargeDamage);
		SevereReadRange(Hero, TEXT("combos.charge.blast_damage"), Out.ChargeBlastDamage);
		Out.bChargeBlastOnContact = Hero.BoolOr(TEXT("combos.charge.blast_on_contact"), false);
		Out.ChargeBlastRadius = H.Opt(TEXT("combos.charge.blast_radius"), 1.5f);
		Out.ChargeRange = H.Opt(TEXT("combos.charge.range"), 9.f);
		Out.ChargeSpeed = H.Opt(TEXT("combos.charge.speed"), 24.f);
		Out.ChargeHitRadius = H.Opt(TEXT("combos.charge.hit_radius"), 0.5f);
		Out.ChargeKnockback = H.Opt(TEXT("combos.charge.knockback"), 3.f);
		Out.ChargeRecoverTicks = H.OptInt(TEXT("combos.charge.recover_ticks"), 8);
		Out.Sounds.ChargeFull = Hero.TextOr(TEXT("combos.charge.full_sound"), Out.Sounds.ChargeFull);
	}
	Out.bHasJumpCancel = Hero.HasObject(TEXT("combos.jump_cancel"));
	Out.JumpCancelRadius = H.Opt(TEXT("combos.jump_cancel.radius"), 2.6f);
	Out.JumpCancelDamage = H.Opt(TEXT("combos.jump_cancel.damage"), 10.f);
	Out.JumpCancelKnockback = H.Opt(TEXT("combos.jump_cancel.knockback"), 10.f);
	Out.bJumpCancelWindowOnly = Hero.BoolOr(TEXT("combos.jump_cancel.window_only"), false);
	Out.bHasSealCarry = Hero.HasObject(TEXT("combos.seal_carry"));
	Out.SealCarryDistance = H.Opt(TEXT("combos.seal_carry.distance"), 3.f);
	Out.bHasBurningReturn = Hero.HasObject(TEXT("combos.burning_return"));
	Out.BurningReturnDamage = H.Opt(TEXT("combos.burning_return.damage"), 20.f);
	Out.BurningReturnHitRadius = H.Opt(TEXT("combos.burning_return.hit_radius"), 0.72f);
	Out.bHasIgnitedShards = Hero.HasObject(TEXT("combos.ignited_shards"));
	Out.IgnitedShardsRadius = H.Opt(TEXT("combos.ignited_shards.radius"), 0.9f);
	Out.IgnitedShardsDamageMult = H.Opt(TEXT("combos.ignited_shards.damage_mult"), 1.5f);
	Out.bHasSealedCrown = Hero.HasObject(TEXT("combos.sealed_crown"));
	Out.SealedCrownDetonationMult = H.Opt(TEXT("combos.sealed_crown.detonation_mult"), 1.5f);
	Out.bHasCounterSpell = Hero.HasObject(TEXT("combos.counter_spell"));
	Out.CounterSpellRefundS = H.Opt(TEXT("combos.counter_spell.refund_s"), 0.5f);

	// --- Comète : valeurs de player.gd, remplacées par `dash_attack` de la fiche (merge Godot) ---
	Out.DashAttackDamage = H.Opt(TEXT("dash_attack.damage"), Out.DashAttackDamage);
	Out.DashAttackKnockback = H.Opt(TEXT("dash_attack.knockback"), Out.DashAttackKnockback);
	Out.DashAttackStrikeSpeed = H.Opt(TEXT("dash_attack.strike_speed"), Out.DashAttackStrikeSpeed);
	Out.DashAttackStrikeTicks = H.OptInt(TEXT("dash_attack.strike_ticks"), Out.DashAttackStrikeTicks);
	Out.DashAttackHitRadius = H.Opt(TEXT("dash_attack.hit_radius"), Out.DashAttackHitRadius);
	Out.DashAttackRecoverTicks = H.OptInt(TEXT("dash_attack.recover_ticks"), Out.DashAttackRecoverTicks);
	Out.DashAttackWindowTicks = H.OptInt(TEXT("dash_attack.window_ticks"), Out.DashAttackWindowTicks);

	// --- Bûchers (objet légendaire « crown_pyres ») ---
	Out.PyreMax = L.OptInt(TEXT("special_params.crown_pyres.max_pyres"), 3);
	Out.PyreRadius = L.Opt(TEXT("special_params.crown_pyres.radius"), 2.2f);
	Out.PyreDelay = L.Opt(TEXT("special_params.crown_pyres.delay"), 0.55f);
	Out.PyreDamageRatio = L.Opt(TEXT("special_params.crown_pyres.damage_ratio"), 0.75f);

	// --- Orbite ---
	FBSSevereOrbit& O = Out.Orbit;
	O.Speed = H.Opt(TEXT("orbit.speed"), 2.4f);
	O.Gap = H.Opt(TEXT("orbit.gap"), 0.55f);
	O.PatternTime = H.Opt(TEXT("orbit.pattern_time"), 3.f);
	O.BlendTime = H.Opt(TEXT("orbit.blend_time"), 0.8f);
	O.Spin = H.Opt(TEXT("orbit.spin"), 0.f);
	O.SizeFirst = H.Opt(TEXT("orbit.size_first"), 1.65f);
	O.SizeExtra = H.Opt(TEXT("orbit.size_extra"), 1.25f);
	O.RollSpeed = H.Opt(TEXT("orbit.roll_speed"), 1.5f);
	O.Patterns.Reset();
	const int32 PatternCount = Hero.ArrayNum(TEXT("orbit.patterns"));
	for (int32 I = 0; I < PatternCount; ++I)
	{
		const FString P = FBSFlatJson::Key(TEXT("orbit.patterns"), I);
		FBSSevereOrbitPattern Pat;
		Pat.RadiusX = Hero.NumberOr(FBSFlatJson::Key(P, TEXT("radius.0")), 0.9f);
		Pat.RadiusZ = Hero.NumberOr(FBSFlatJson::Key(P, TEXT("radius.1")), 0.8f);
		Pat.Height = Hero.NumberOr(FBSFlatJson::Key(P, TEXT("height")), 1.3f);
		Pat.WaveAmp = Hero.NumberOr(FBSFlatJson::Key(P, TEXT("wave.0")), 0.f);
		Pat.WaveFreq = Hero.NumberOr(FBSFlatJson::Key(P, TEXT("wave.1")), 1.f);
		Pat.Lobes = Hero.NumberOr(FBSFlatJson::Key(P, TEXT("lobes")), 1.f);
		Pat.TiltDeg = Hero.NumberOr(FBSFlatJson::Key(P, TEXT("tilt_deg")), 0.f);
		O.Patterns.Add(Pat);
	}
	if (O.Patterns.Num() == 0)
	{
		O.Patterns.Add(FBSSevereOrbitPattern());   // Godot : [{}] sans motif
	}

	// --- Sons (`_attack_sfx(key, repli)`) ---
	FBSSevereSounds& Snd = Out.Sounds;
	Snd.Swing = Hero.TextOr(TEXT("sfx.swing"), TEXT(""));
	Snd.Finisher = Hero.TextOr(TEXT("sfx.finisher"), Snd.Finisher);
	Snd.Impact = Hero.TextOr(TEXT("sfx.impact"), Snd.Impact);
	Snd.Thrust = Hero.TextOr(TEXT("sfx.thrust"), Snd.Thrust);
	Snd.Plunge = Hero.TextOr(TEXT("sfx.plunge"), Snd.Plunge);
	Snd.UltWindup = Hero.TextOr(TEXT("sfx.ult_windup"), Snd.UltWindup);
	Snd.UltRelease = Hero.TextOr(TEXT("sfx.ult_release"), Snd.UltRelease);
	Snd.DashImpact = Hero.TextOr(TEXT("sfx.impact"), Snd.DashImpact);
	Snd.BoltImpact = Hero.TextOr(TEXT("sfx.impact"), TEXT(""));

	// --- Cohérence ---
	if (Out.ComboDamage.Num() != 3 || Out.ComboKnockback.Num() != 3)
	{
		Errors.Add(TEXT("heroes/severe.json > attack : combo_damage et combo_knockback ont 3 coups (gauche, droite, finisher)"));
	}
	if (Out.Phases.Num() != 3 || Out.FinisherPhases.Num() != 3)
	{
		Errors.Add(TEXT("heroes/severe.json > attack : phases et finisher_phases ont 3 valeurs (préparation, coup, récupération)"));
	}
	if (Out.AirCastImpactTick < 1 || Out.AirCastImpactTick > Out.AirCastHoverTicks)
	{
		Errors.Add(TEXT("heroes/severe.json > levitation.air_cast : impact_tick doit tomber pendant hover_ticks"));
	}
	return Errors.Num() == ErrorsBefore;
}

float FBSSevereConfig::FanSpreadDeg(int32 Count, float Ratio) const
{
	return bChargeSpreadStep
		? FBSKitBolts::FanSpread(Count, ChargeSpreadStepDeg, FBSSevereConstants::FanMaxSpreadDeg)
		: FMath::Lerp(ChargeSpreadDeg[0], ChargeSpreadDeg[1], FMath::Clamp(Ratio, 0.f, 1.f));
}
