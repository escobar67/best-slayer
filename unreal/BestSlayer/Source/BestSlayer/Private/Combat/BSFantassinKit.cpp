#include "Combat/BSFantassinKit.h"

#include "Combat/BSHitGeometry.h"
#include "Hero/Common/BSFlatJson.h"

namespace BSFantassinKitDetail
{
	constexpr float TickS = 1.f / 60.f;

	int32 TicksUp(float Seconds)
	{
		return FMath::Max(FMath::CeilToInt(Seconds * 60.f - 1e-3f), 0);
	}

	/** Direction visée en hauteur ; un viseur baissé garde la lame à plat (à 1,1 m elle touche déjà les ennemis au sol). */
	FVector AimUp(float YawDeg, float PitchDeg)
	{
		const float Pitch = FMath::DegreesToRadians(FMath::Clamp(PitchDeg, 0.f, 89.f));
		const FVector Flat = BSHitGeometry::DirFromYaw(YawDeg);
		return FVector(Flat.X * FMath::Cos(Pitch), Flat.Y * FMath::Cos(Pitch), FMath::Sin(Pitch));
	}

	FVector TurnYaw(const FVector& Dir, float Deg)
	{
		const FVector Flat = BSHitGeometry::RotateYaw(FVector(Dir.X, Dir.Y, 0.0), Deg);
		return FVector(Flat.X, Flat.Y, Dir.Z);
	}
}

// --- Réglages ------------------------------------------------------------------------------------------------------

bool FBSFantassinConfig::Load(const FBSFlatJson& Hero, const FBSFlatJson& Feedback, const FBSFlatJson& Loot, FBSFantassinConfig& Out,
	TArray<FString>& OutErrors)
{
	const int32 Before = OutErrors.Num();
	const FBSFlatReader H(Hero, TEXT("heroes/fantassin.json"), OutErrors);
	Out.Cooldown = H.Num(TEXT("skill.cooldown"));
	Out.CatchRefund = H.Num(TEXT("skill.catch_refund"));
	Out.Damage = H.Num(TEXT("skill.damage"));
	Out.Range = H.Num(TEXT("skill.range"));
	Out.ReturnCutTicks = H.Int(TEXT("skill.return_cut_ticks"));
	Out.ReturnCutBonus = H.Num(TEXT("skill.return_cut_bonus"));
	Out.MaxFanDeg = H.Num(TEXT("skill.max_fan_deg"));
	Out.MaxMarks = H.Int(TEXT("passive.max_marks"));
	Out.MarkDuration = H.Num(TEXT("passive.mark_duration"));
	Out.RipDamagePerMark = H.Num(TEXT("passive.rip_damage_per_mark"));
	Out.HealPerMark = H.Opt(TEXT("passive.heal_per_mark"), 0.f);
	Out.CooldownCutPerMark = H.Num(TEXT("passive.cooldown_cut_per_mark"));
	Out.CooldownCutMaxPerThrow = H.Opt(TEXT("passive.cooldown_cut_max_per_throw"), -1.f);
	Out.BurstDamage = H.Num(TEXT("passive.burst_damage"));
	Out.BurstRadius = H.Num(TEXT("passive.burst_radius"));
	Out.ChargeMax = H.Num(TEXT("ultimate.charge_max"));
	Out.GainHit = H.Num(TEXT("ultimate.gain_hit"));
	Out.GainKill = H.Num(TEXT("ultimate.gain_kill"));
	Out.GainBurst = H.Num(TEXT("ultimate.gain_burst"));
	Out.GainInterrupt = H.Num(TEXT("ultimate.gain_interrupt"));
	Out.GainPer5DamageTaken = H.Num(TEXT("ultimate.gain_per_5_damage_taken"));
	Out.UltimateTags = Hero.Texts(TEXT("ultimate.tags"));
	Out.UltWindup = H.Num(TEXT("ultimate.windup"));
	Out.UltInvulnerability = H.Num(TEXT("ultimate.invulnerability"));
	Out.UltBlades = H.Int(TEXT("ultimate.blades"));
	Out.UltDistance = H.Num(TEXT("ultimate.distance"));
	Out.UltDamage = H.Num(TEXT("ultimate.damage"));
	Out.UltKnockback = H.Num(TEXT("ultimate.knockback"));
	Out.ChargeRustMarks = H.OptInt(TEXT("combos.charge.rust_marks"), 1);
	Out.MoulinetRustMarks = H.OptInt(TEXT("combos.pause_finisher.rust_marks"), 1);
	Out.StabRustMarks = H.OptInt(TEXT("plunge.stab_rust_marks"), 1);
	Out.DevourMinMarks = H.OptInt(TEXT("combos.plunge_devour.min_marks"), 0);
	Out.DashCatchRadius = H.Num(TEXT("combos.dash_catch.radius"));
	Out.DashCatchMinFlightS = H.Num(TEXT("combos.dash_catch.min_flight_s"));
	Out.DashCatchFinisherTicks = H.Int(TEXT("combos.dash_catch.finisher_ticks"));
	Out.SpinThrowBlades = H.Int(TEXT("combos.spin_throw.blades"));
	Out.SpinThrowDamageMult = H.Num(TEXT("combos.spin_throw.damage_mult"));
	Out.SpinThrowRange = H.Num(TEXT("combos.spin_throw.range"));
	Out.SpinThrowLateTicks = H.Int(TEXT("combos.spin_throw.late_ticks"));

	const FBSFlatReader L(Loot, TEXT("loot_items.json"), OutErrors);
	Out.RecallBladeCount = L.Int(TEXT("special_params.unique_recall_blades.count"));
	Out.RecallBladeSpreadRad = L.Num(TEXT("special_params.unique_recall_blades.spread_rad"));
	Out.TwinAngleDeg = L.Num(TEXT("special_params.twin_boomerang.angle_deg"));
	Out.StormBladesAdd = L.Int(TEXT("special_params.storm_blades.blades_add"));
	Out.UndertowBlades = L.Int(TEXT("special_params.storm_undertow.blades"));
	Out.UndertowRadius = L.Num(TEXT("special_params.storm_undertow.radius"));
	Out.UndertowDamageRatio = L.Num(TEXT("special_params.storm_undertow.damage_ratio"));
	Out.UndertowPull = L.Opt(TEXT("special_params.storm_undertow.pull_force"), 0.f);
	Out.StormRustMarks = L.Int(TEXT("special_params.storm_rust.marks"));
	Out.StormRustBurstLockS = L.Num(TEXT("special_params.storm_rust.burst_gain_lock"));
	Out.StormRustDamageBonus = L.Num(TEXT("special_params.storm_rust.damage_bonus"));

	const FBSFlatReader F(Feedback, TEXT("feedback.json"), OutErrors);
	Out.HitstopHitMs = F.Int(TEXT("hitstop_ms.hit"));
	Out.HitstopHeavyMs = F.Int(TEXT("hitstop_ms.heavy"));
	Out.HitstopUltimateMs = F.Int(TEXT("hitstop_ms.ultimate"));
	Out.BladeUltHitstopGapS = F.Num(TEXT("blade_ult_hitstop_gap_s"));
	return OutErrors.Num() == Before;
}

int32* FBSFantassinSpecials::Find(const FString& Name)
{
	if (Name == TEXT("unique_recall_blades")) { return &UniqueRecallBlades; }
	if (Name == TEXT("storm_undertow")) { return &StormUndertow; }
	if (Name == TEXT("twin_boomerang")) { return &TwinBoomerang; }
	if (Name == TEXT("storm_blades")) { return &StormBlades; }
	if (Name == TEXT("storm_rust")) { return &StormRust; }
	return nullptr;
}

void FBSFantassinKit::Configure(const FBSFantassinConfig& InConfig)
{
	Config = InConfig;
	Gauge.Configure(Config.ChargeMax, Config.GainHit, Config.GainKill, Config.GainBurst, Config.GainInterrupt,
		Config.GainPer5DamageTaken, Config.UltimateTags);
	Reset(false);
}

void FBSFantassinKit::DescribeDuel(FBSHeroDuelState& Out) const
{
	Out.UltWindupS = Config.UltWindup;
	Out.UltInvulnS = Config.UltInvulnerability;
	Out.UltElapsedTicks = UltWindupTicks >= 0 ? FMath::Max(FMath::RoundToInt(Config.UltWindup * 60.f) - UltWindupTicks, 0) : -1;
	Out.bActing |= UltWindupTicks >= 0 || CooldownTicks > 0;
}

void FBSFantassinKit::Reset(bool bKeepGauge)
{
	Blades.Reset();
	Marks.Reset();
	Events.Reset();
	ConvergenceHits.Reset();
	CooldownTicks = 0;
	CutBudget = -1.f;
	bManualRecall = false;
	UltWindupTicks = -1;
	BurstGainLockTicks = 0;
	StormHitstopTicks = 0;
	if (!bKeepGauge)
	{
		Gauge.Reset();
	}
}

float FBSFantassinKit::FanStepDeg(int32 Total, float StepDeg, float MaxSideDeg)
{
	const int32 PerSide = FMath::Max(Total, 1) / 2; // lames d'un côté : 2 lames → 1, 3 → 1, 4 → 2
	return PerSide == 0 ? 0.f : FMath::Min(StepDeg, MaxSideDeg / static_cast<float>(PerSide));
}

float FBSFantassinKit::FanOffsetDeg(int32 Index, float StepDeg)
{
	if (Index <= 0)
	{
		return 0.f;
	}
	return StepDeg * static_cast<float>((Index + 1) / 2) * (Index % 2 == 1 ? 1.f : -1.f);
}

FBSFantassinEventData& FBSFantassinKit::Emit(EBSFantassinEvent Type, const FVector& At)
{
	FBSFantassinEventData& E = Events.AddDefaulted_GetRef();
	E.Type = Type;
	E.At = At;
	return E;
}

void FBSFantassinKit::StandDown()
{
	// Les lames déjà parties ne touchent plus personne (Godot refuse tout coup dès la fin)
	for (const FBSBlade& Blade : Blades)
	{
		Emit(EBSFantassinEvent::BladeFizzle, Blade.Position);
	}
	Blades.Reset();
	bManualRecall = false;
	if (UltWindupTicks >= 0)
	{
		UltWindupTicks = -1;
		Emit(EBSFantassinEvent::UltCancel, FVector(0, 0, 0));
	}
}

float FBSFantassinKit::CooldownRatio() const
{
	if (HasBladeOut())
	{
		return 1.f;
	}
	const int32 Total = BSFantassinKitDetail::TicksUp(CooldownTotal());
	return Total > 0 ? FMath::Clamp(static_cast<float>(CooldownTicks) / static_cast<float>(Total), 0.f, 1.f) : 0.f;
}

void FBSFantassinKit::CutCooldown(float Seconds)
{
	if (Seconds > 0.f)
	{
		CooldownTicks = BSFantassinKitDetail::TicksUp(FMath::Max(CooldownLeft() - Seconds, 0.f));
	}
}

int32 FBSFantassinKit::MarksOn(uint64 TargetId) const
{
	for (const FMark& M : Marks)
	{
		if (M.TargetId == TargetId)
		{
			return M.Count;
		}
	}
	return 0;
}

FBSFantassinKit::FMark* FBSFantassinKit::FindMark(uint64 TargetId)
{
	for (FMark& M : Marks)
	{
		if (M.TargetId == TargetId)
		{
			return &M;
		}
	}
	return nullptr;
}

void FBSFantassinKit::MarkedTargets(TArray<uint64>& Out) const
{
	Out.Reset();
	for (const FMark& M : Marks)
	{
		Out.Add(M.TargetId);
	}
}

bool FBSFantassinKit::HasBladeOut() const
{
	for (const FBSBlade& B : Blades)
	{
		if (!B.bFromUlt)
		{
			return true;
		}
	}
	return false;
}

// --- Tick -----------------------------------------------------------------------------------------------------------

void FBSFantassinKit::PreTick(const FVector& Feet, FBSHeroCombat& Combat, IBSHeroWorld& World)
{
	CooldownTicks = FMath::Max(CooldownTicks - 1, 0);
	BurstGainLockTicks = FMath::Max(BurstGainLockTicks - 1, 0);
	StormHitstopTicks = FMath::Max(StormHitstopTicks - 1, 0);
	for (int32 I = Marks.Num() - 1; I >= 0; --I)
	{
		Marks[I].Left -= BSFantassinKitDetail::TickS;
		if (Marks[I].Left <= 0.f || !World.IsAlive(Marks[I].TargetId))
		{
			Marks.RemoveAt(I);
		}
	}
	if (Combat.IsDead())
	{
		// Mort : lames, préparation et fenêtres s'arrêtent ; la jauge est gardée (`hero_hurt.gd > die`)
		Blades.Reset();
		UltWindupTicks = -1;
		bManualRecall = false;
		return;
	}
	if (UltWindupTicks >= 0 && --UltWindupTicks < 0)
	{
		ReleaseUltimate(Feet, Combat, World);
	}
}

void FBSFantassinKit::Act(const FBSCombatTickInput& In, bool bSkillPressed, bool bUltimatePressed, FBSHeroCombat& Combat, IBSHeroWorld& World)
{
	if (Combat.IsDead())
	{
		return;
	}
	FBSHeroReflex& Reflex = Combat.GetReflex();
	const bool bHurt = Combat.IsStaggered();
	const EBSPressAnswer SkillAnswer = bHurt ? EBSPressAnswer::Wait : HasBladeOut() ? EBSPressAnswer::Now : Reflex.Within(CooldownTicks);
	if (Reflex.Take(EBSHeroAction::Skill, bSkillPressed, SkillAnswer) && !bHurt)
	{
		UseSkill(In, Combat, World);
	}
	const EBSPressAnswer UltAnswer = !Gauge.IsFull() || Combat.IsUltimateWindingUp() ? EBSPressAnswer::Never
		: bHurt ? EBSPressAnswer::Wait : EBSPressAnswer::Now;
	if (Reflex.Take(EBSHeroAction::Ultimate, bUltimatePressed, UltAnswer) && !bHurt)
	{
		UseUltimate(In, Combat);
	}
	if (Combat.IsDashing())
	{
		TryDashCatch(In, Combat);
	}
}

// --- Lame boomerang --------------------------------------------------------------------------------------------------

FBSBlade& FBSFantassinKit::SpawnBlade(const FVector& Feet, const FVector& Dir, bool bPrimary)
{
	FBSBlade& B = Blades.AddDefaulted_GetRef();
	B.Id = NextBladeId++;
	B.Direction = Dir;
	B.Position = Feet + FVector(0.0, 0.0, HandHeight) + Dir * BladeStartAhead;
	B.Damage = Config.Damage * Stats.SkillDamageMult;
	B.MaxDistance = Config.Range * Stats.BladeRangeMult;
	B.ReturnMult = Stats.BladeReturnMult;
	B.Knockback = BladeKnockback;
	B.bPrimary = bPrimary;
	return B;
}

void FBSFantassinKit::UseSkill(const FBSCombatTickInput& In, FBSHeroCombat& Combat, IBSHeroWorld& World)
{
	using namespace BSFantassinKitDetail;
	const FVector Hand = In.Position + FVector(0.0, 0.0, HandHeight);
	const FVector Aim = AimUp(In.AimYawDeg, In.AimPitchDeg);
	if (HasBladeOut())
	{
		// Rappel : pas de recharge à attendre, et la charge en cours est gardée (Estoc chargé armé)
		bool bPrimaryRecalled = false;
		for (FBSBlade& B : Blades)
		{
			if (!B.bFromUlt && !B.bReturning)
			{
				StartReturn(B);
				bPrimaryRecalled |= B.bPrimary;
			}
		}
		if (!bPrimaryRecalled)
		{
			return;
		}
		bManualRecall = true;
		int32 Extra = 0;
		if (Specials.UniqueRecallBlades > 0)
		{
			Extra = Config.RecallBladeCount;
			const float Spread = FMath::RadiansToDegrees(Config.RecallBladeSpreadRad);
			for (int32 I = 0; I < Extra; ++I)
			{
				const float T = static_cast<float>(I) / static_cast<float>(FMath::Max(Extra - 1, 1));
				SpawnBlade(In.Position, TurnYaw(Aim, FMath::Lerp(-Spread * 0.5f, Spread * 0.5f, T)), false);
			}
		}
		FBSFantassinEventData& E = Emit(EBSFantassinEvent::BladeRecall, Hand);
		E.Dir = Aim;
		E.Count = Extra;
		return;
	}
	if (CooldownTicks > 0)
	{
		return;
	}
	const bool bSpin = Config.SpinThrowBlades > 0 && Combat.IsSpinThrowOpen(Config.SpinThrowLateTicks);
	Combat.CancelCharge();
	Combat.FaceTowards(Aim);
	bManualRecall = false;
	int32 Total = 0;
	if (bSpin)
	{
		// Moulinet-Lame : les lames partent en cercle, plus courtes et moins fortes
		Total = Config.SpinThrowBlades;
		const FVector Flat = BSHitGeometry::DirFromYaw(In.AimYawDeg);
		for (int32 I = 0; I < Total; ++I)
		{
			FBSBlade& B = SpawnBlade(In.Position, TurnYaw(Flat, 360.f * static_cast<float>(I) / static_cast<float>(Total)), I == 0);
			B.Damage *= Config.SpinThrowDamageMult;
			B.MaxDistance = Config.SpinThrowRange * Stats.BladeRangeMult;
		}
	}
	else
	{
		Total = FMath::Max(1 + Specials.TwinBoomerang + FMath::RoundToInt(Stats.BladeCountAdd), 1);
		const float Step = FanStepDeg(Total, Config.TwinAngleDeg, Config.MaxFanDeg);
		for (int32 I = 0; I < Total; ++I)
		{
			SpawnBlade(In.Position, TurnYaw(Aim, FanOffsetDeg(I, Step)), I == 0);
		}
	}
	CooldownTicks = TicksUp(CooldownTotal());
	CutBudget = Config.CooldownCutMaxPerThrow;
	FBSFantassinEventData& E = Emit(bSpin ? EBSFantassinEvent::SpinThrow : EBSFantassinEvent::BladeThrow, Hand);
	E.Dir = Aim;
	E.Count = Total;
	E.Radius = bSpin ? Config.SpinThrowRange * Stats.BladeRangeMult : 0.f;
}

void FBSFantassinKit::StartReturn(FBSBlade& Blade)
{
	Blade.bReturning = true;
	Blade.Hits.Reset(); // elle peut retoucher les mêmes ennemis au retour
	if (!Blade.bFromUlt)
	{
		FBSFantassinEventData& E = Emit(EBSFantassinEvent::BladeTurn, Blade.Position);
		E.Dir = Blade.Direction;
		E.BladeId = Blade.Id;
		E.bSecondary = !Blade.bPrimary;
	}
}

void FBSFantassinKit::Caught(const FVector& Feet, FBSHeroCombat& Combat)
{
	CooldownTicks = BSFantassinKitDetail::TicksUp(CooldownLeft() * (1.f - Config.CatchRefund));
	const bool bCut = bManualRecall && !Combat.IsDead();
	bManualRecall = false;
	FBSFantassinEventData& E = Emit(EBSFantassinEvent::BladeCatch, Feet + FVector(0.0, 0.0, HandHeight));
	E.bEmpowered = bCut;
	E.Trauma = bCut ? CatchTrauma : 0.f; // la lame rappelée pèse dans la main ; jamais de gel, le coup suivant doit partir
	if (bCut)
	{
		Combat.OpenReturnCut(Config.ReturnCutTicks, Config.ReturnCutBonus * Stats.RecallCutMult);
	}
}

void FBSFantassinKit::TryDashCatch(const FBSCombatTickInput& In, FBSHeroCombat& Combat)
{
	int32 Index = 0;
	while (Index < Blades.Num() && !Blades[Index].bPrimary)
	{
		++Index;
	}
	if (Index >= Blades.Num() || Config.DashCatchFinisherTicks <= 0)
	{
		return;
	}
	const FVector Chest = In.Position + FVector(0.0, 0.0, HandHeight);
	const FBSBlade& B = Blades[Index];
	// Une lame qui vient de partir ne compte pas (lancer puis dash collé = rattrapage gratuit)
	if (B.FlightTime < Config.DashCatchMinFlightS || (B.Position - Chest).Size() > Config.DashCatchRadius)
	{
		return;
	}
	Blades.RemoveAt(Index);
	Caught(In.Position, Combat);
	Combat.OpenDashCatch(Config.DashCatchFinisherTicks);
}

void FBSFantassinKit::TickBlades(const FVector& Feet, FBSHeroCombat& Combat, IBSHeroWorld& World)
{
	using namespace BSFantassinKitDetail;
	if (Combat.IsDead())
	{
		Blades.Reset();
		return;
	}
	const FVector Hand = Feet + FVector(0.0, 0.0, HandHeight);
	bool bCaught = false;
	bool bUltCaught = false;
	int32 UltLeft = 0;
	for (int32 I = 0; I < Blades.Num();)
	{
		FBSBlade& B = Blades[I];
		B.FlightTime += TickS;
		const FVector Prev = B.Position;
		bool bGone = B.FlightTime >= BladeLifeS;
		if (!bGone && !B.bReturning)
		{
			const FVector Next = B.Position + B.Direction * (BladeSpeed * TickS);
			if (!World.HasClearLine(B.Position, Next))
			{
				StartReturn(B);
			}
			else
			{
				B.Position = Next;
				B.Travelled += BladeSpeed * TickS;
				if (B.Travelled >= B.MaxDistance)
				{
					StartReturn(B);
				}
			}
		}
		else if (!bGone)
		{
			const FVector To = Hand - B.Position;
			const float Left = static_cast<float>(To.Size());
			if (Left < BladeCatchDistance)
			{
				bCaught |= B.bPrimary;
				bUltCaught |= B.bFromUlt;
				bGone = true;
			}
			else
			{
				const FVector Next = B.Position + To / Left * FMath::Min(BladeReturnSpeed * TickS, Left);
				if (B.bConverging && !World.HasClearLine(B.Position, Next))
				{
					bGone = true; // le Ressac s'arrête aux murs
				}
				else
				{
					B.Position = Next;
				}
			}
		}
		if (bGone)
		{
			Blades.RemoveAt(I);
			continue;
		}
		B.Velocity = (B.Position - Prev) / TickS;
		UltLeft += B.bFromUlt ? 1 : 0;
		HitWithBlade(B, Prev, Feet, Combat, World);
		++I;
	}
	if (bUltCaught && UltLeft == 0)
	{
		Emit(EBSFantassinEvent::UltCaught, Hand).bFromUlt = true;
	}
	if (bCaught)
	{
		Caught(Feet, Combat);
	}
}

void FBSFantassinKit::HitWithBlade(FBSBlade& Blade, const FVector& Prev, const FVector& Feet, FBSHeroCombat& Combat, IBSHeroWorld& World)
{
	TArray<uint64> Found;
	World.QueryProjectiles(Prev, Blade.Position, BladeHitRadius, Found);
	for (const uint64 Orb : Found)
	{
		if (Blade.Hits.Contains(Orb))
		{
			continue;
		}
		Blade.Hits.Add(Orb);
		// À l'aller l'orbe suit la lame ; au retour elle repart loin du héros
		const FVector Travel = Blade.bReturning ? Blade.Position - Feet : Blade.Direction;
		const FVector Flat = FVector(Travel.X, Travel.Y, 0.0).GetSafeNormal();
		if (World.ReflectProjectile(Orb, Flat))
		{
			FBSFantassinEventData& E = Emit(EBSFantassinEvent::OrbReflected, Blade.Position);
			E.Dir = Flat;
			E.BladeId = Blade.Id;
		}
	}
	World.QuerySweep(Prev, Blade.Position, BladeHitRadius, Found);
	for (const uint64 Id : Found)
	{
		if (Blade.Hits.Contains(Id))
		{
			continue;
		}
		Blade.Hits.Add(Id);
		if (Blade.bConverging)
		{
			if (ConvergenceHits.Contains(Id))
			{
				continue;
			}
			ConvergenceHits.Add(Id);
		}
		const float Bonus = Rip(Id, !Blade.bFromUlt, Combat, World);
		if (Blade.bFromUlt && Specials.StormRust > 0)
		{
			AddMarks(Id, Config.StormRustMarks, World); // Tempête d'Emprise : arrachées puis reposées
		}
		FBSKitHit Hit;
		Hit.Damage = Blade.Damage * (Blade.bReturning ? Blade.ReturnMult : 1.f) + Bonus;
		Hit.Knockback = Blade.Knockback;
		Hit.From = Blade.Position;
		Hit.Tag = Blade.bFromUlt ? TEXT("blade_ult") : TEXT("blade");
		Hit.bSkill = true;
		Hit.bCanCrit = true;
		Hit.ChainExtra = Stats.SkillDamageMult;
		const FBSKitHitResult Result = World.ApplyHit(Id, Hit);
		if (Result.Final <= 0)
		{
			continue;
		}
		NoteHit(Hit.Tag, Result);
		FBSFantassinEventData& E = Emit(EBSFantassinEvent::BladeHit, Blade.Position);
		E.Dir = Blade.Direction;
		E.TargetId = Id;
		E.BladeId = Blade.Id;
		E.bFromUlt = Blade.bFromUlt;
		E.Trauma = Blade.bFromUlt ? StormHitTrauma : BladeHitTrauma;
		if (!Blade.bFromUlt)
		{
			E.HitstopMs = Config.HitstopHitMs;
		}
		else if (StormHitstopTicks <= 0)
		{
			// Huit lames à la fois : un arrêt lourd de temps en temps, pas une image figée en continu
			StormHitstopTicks = BSFantassinKitDetail::TicksUp(Config.BladeUltHitstopGapS);
			E.HitstopMs = Config.HitstopHeavyMs;
		}
	}
}

// --- Emprise ---------------------------------------------------------------------------------------------------------

void FBSFantassinKit::AddMarks(uint64 TargetId, int32 Count, IBSHeroWorld& World)
{
	if (Count <= 0 || !World.IsAlive(TargetId))
	{
		return;
	}
	FMark* M = FindMark(TargetId);
	if (M == nullptr)
	{
		M = &Marks.AddDefaulted_GetRef();
		M->TargetId = TargetId;
	}
	const int32 Before = M->Count;
	M->Count = FMath::Min(M->Count + Count, MarkLimit());
	M->Left = HeroMarkS > 0.f && World.IsHero(TargetId) ? HeroMarkS : Config.MarkDuration;
	FVector Feet = FVector(0, 0, 0);
	World.TargetFeet(TargetId, Feet);
	FBSFantassinEventData& E = Emit(EBSFantassinEvent::EmpriseMark, Feet);
	E.TargetId = TargetId;
	E.Count = M->Count;
	E.bEmpowered = Before < Config.MaxMarks && M->Count >= Config.MaxMarks; // mûre : l'éclat est prêt
}

float FBSFantassinKit::Rip(uint64 TargetId, bool bReduceCooldown, FBSHeroCombat& Combat, IBSHeroWorld& World)
{
	const int32 Count = MarksOn(TargetId);
	if (Count <= 0)
	{
		return 0.f;
	}
	for (int32 I = Marks.Num() - 1; I >= 0; --I)
	{
		if (Marks[I].TargetId == TargetId)
		{
			Marks.RemoveAt(I);
		}
	}
	const float Number = static_cast<float>(Count);
	Combat.Heal(Config.HealPerMark * Number); // le Consumé dévore l'énergie arrachée
	if (bReduceCooldown)
	{
		float Cut = Config.CooldownCutPerMark * Number;
		if (CutBudget >= 0.f)
		{
			Cut = FMath::Min(Cut, CutBudget);
			CutBudget -= Cut;
		}
		CutCooldown(Cut);
	}
	FVector Feet = FVector(0, 0, 0);
	World.TargetFeet(TargetId, Feet);
	{
		FBSFantassinEventData& E = Emit(EBSFantassinEvent::EmpriseRip, Feet);
		E.TargetId = TargetId;
		E.Count = Count;
	}
	if (Count >= Config.MaxMarks)
	{
		// L'Emprise éclate autour de l'ennemi ; un éclat dans le vide ne charge pas l'ultime
		TArray<uint64> Others;
		World.QueryDisc(Feet, Config.BurstRadius, Others);
		bool bAnyOther = false;
		for (const uint64 Other : Others)
		{
			if (Other == TargetId)
			{
				continue;
			}
			bAnyOther = true;
			FBSKitHit Hit;
			Hit.Damage = Config.BurstDamage;
			Hit.Knockback = BurstKnockback;
			Hit.From = Feet;
			Hit.Tag = TEXT("rust_burst");
			Hit.bArea = true;
			Hit.bSkill = true;
			NoteHit(Hit.Tag, World.ApplyHit(Other, Hit));
		}
		FBSFantassinEventData& E = Emit(EBSFantassinEvent::EmpriseBurst, Feet);
		E.TargetId = TargetId;
		E.Radius = Config.BurstRadius;
		E.Trauma = BurstTrauma;
		if (BurstGainLockTicks <= 0 && bAnyOther)
		{
			Gauge.Gain(FBSUltimateGauge::EEvent::Burst);
		}
	}
	return Config.RipDamagePerMark * Number * Stats.SkillDamageMult;
}

float FBSFantassinKit::Devour(uint64 TargetId, FBSHeroCombat& Combat, IBSHeroWorld& World)
{
	return Config.DevourMinMarks > 0 && MarksOn(TargetId) >= Config.DevourMinMarks ? Rip(TargetId, false, Combat, World) : 0.f;
}

void FBSFantassinKit::OnMeleeLanded(uint64 TargetId, EBSHitTag Tag, const FBSHeroCombat& Combat, IBSHeroWorld& World)
{
	const int32 Recall = Combat.IsReturnCutActive() ? FMath::RoundToInt(Stats.RecallRustMarks) : 0;
	switch (Tag)
	{
	case EBSHitTag::Combo:
	case EBSHitTag::Finisher:
	case EBSHitTag::DashAttack:
		AddMarks(TargetId, 1 + Recall, World);
		break;
	case EBSHitTag::Moulinet:
		AddMarks(TargetId, Config.MoulinetRustMarks + Recall, World);
		break;
	case EBSHitTag::ChargeThrust:
		AddMarks(TargetId, Config.ChargeRustMarks + Recall, World);
		break;
	case EBSHitTag::PlungeStab:
	case EBSHitTag::Devour:
		AddMarks(TargetId, Config.StabRustMarks, World);
		break;
	case EBSHitTag::RisingSlash:
		AddMarks(TargetId, 1, World);
		break;
	default:
		break; // onde de choc, lames et éclats ne posent rien
	}
}

// --- Tempête dévorante -------------------------------------------------------------------------------------------------

void FBSFantassinKit::NoteHit(const FString& Tag, const FBSKitHitResult& Result)
{
	if (Result.Final <= 0)
	{
		return;
	}
	Gauge.GainHit(Tag);
	if (Result.bKilled)
	{
		Gauge.Gain(FBSUltimateGauge::EEvent::Kill);
	}
	if (Result.bInterrupted)
	{
		Gauge.Gain(FBSUltimateGauge::EEvent::Interrupt);
	}
}

void FBSFantassinKit::UseUltimate(const FBSCombatTickInput& In, FBSHeroCombat& Combat)
{
	if (UltWindupTicks >= 0 || !Gauge.Consume())
	{
		return;
	}
	UltWindupTicks = FMath::FloorToInt(Config.UltWindup * 60.f + 1e-3f);
	Combat.BeginUltimateWindup(UltHopSpeed);
	FBSFantassinEventData& E = Emit(EBSFantassinEvent::UltWindup, In.Position);
	E.Dir = BSHitGeometry::DirFromYaw(In.AimYawDeg);
	E.Radius = Config.UltWindup;
	E.Count = Config.UltBlades + Specials.StormBlades * Config.StormBladesAdd;
}

void FBSFantassinKit::SpawnStormBlade(const FVector& At, const FVector& Dir, float Power, bool bConverging)
{
	FBSBlade& B = Blades.AddDefaulted_GetRef();
	B.Id = NextBladeId++;
	B.Position = At;
	B.Direction = Dir;
	B.Damage = Config.UltDamage * Stats.SkillDamageMult * Power;
	B.MaxDistance = Config.UltDistance;
	B.Knockback = Config.UltKnockback;
	B.bFromUlt = true;
	B.bConverging = bConverging;
	B.bReturning = bConverging;
}

void FBSFantassinKit::ReleaseUltimate(const FVector& Feet, FBSHeroCombat& Combat, IBSHeroWorld& World)
{
	using namespace BSFantassinKitDetail;
	// Le tick en cours décompte aussitôt : un tick de plus pour garder la durée des données
	Combat.EndUltimateWindup(TicksUp(Config.UltInvulnerability - Config.UltWindup) + 1);
	const float Power = 1.f + (Specials.StormRust > 0 ? Config.StormRustDamageBonus : 0.f);
	const int32 Count = Config.UltBlades + Specials.StormBlades * Config.StormBladesAdd;
	const FVector Hand = Feet + FVector(0.0, 0.0, HandHeight);
	for (int32 I = 0; I < Count; ++I)
	{
		const FVector Dir = BSHitGeometry::DirFromYaw(360.f * static_cast<float>(I) / static_cast<float>(FMath::Max(Count, 1)));
		SpawnStormBlade(Hand + Dir * BladeStartAhead, Dir, Power, false);
	}
	if (Specials.StormUndertow > 0)
	{
		// Ressac : les ennemis sont aspirés vers le héros et des lames convergent depuis le bord de la zone
		ConvergenceHits.Reset();
		if (Config.UndertowPull > 0.f)
		{
			TArray<uint64> Near;
			World.QueryDisc(Feet, Config.UndertowRadius, Near);
			for (const uint64 Id : Near)
			{
				World.PullToward(Id, Feet, Config.UndertowPull);
			}
		}
		for (int32 I = 0; I < Config.UndertowBlades; ++I)
		{
			const FVector Out = BSHitGeometry::DirFromYaw(360.f * (static_cast<float>(I) + 0.5f) / static_cast<float>(Config.UndertowBlades));
			const FVector Edge = Hand + Out * Config.UndertowRadius;
			FVector Start = World.ClipPath(Hand, Edge);
			if ((Start - Edge).SizeSquared() > 1e-6)
			{
				Start = Start - Out * 0.12; // 20 cm du mur en tout, ClipPath s'arrête déjà à 8 cm
			}
			if ((Start - Hand).SizeSquared() > 1.0)
			{
				SpawnStormBlade(Start, FVector(-Out.X, -Out.Y, 0.0), Config.UndertowDamageRatio * Power, true);
			}
		}
	}
	if (Specials.StormRust > 0)
	{
		// Tempête d'Emprise : la lame est prête aussitôt, et les éclats ne rechargent pas la jauge un moment
		CooldownTicks = 0;
		BurstGainLockTicks = TicksUp(Config.StormRustBurstLockS);
	}
	FBSFantassinEventData& E = Emit(EBSFantassinEvent::UltRelease, Feet);
	E.Count = Count;
	E.Radius = Config.UltDistance;
	E.HitstopMs = Config.HitstopUltimateMs;
	E.Trauma = UltTrauma;
}
