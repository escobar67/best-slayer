#include "Hero/Severe/BSSevereKit.h"

#include "Combat/BSCombatMath.h"
#include "Combat/BSHitGeometry.h"

namespace
{
	const TCHAR* const SevereFire = TEXT("feu");

	double SevereFlatDistance(const FVector& A, const FVector& B)
	{
		return FVector(A.X - B.X, A.Y - B.Y, 0.0).Size();
	}

	/** Distance à plat du point P au segment [A, B] (Geometry2D.get_closest_point_to_segment). */
	double SevereFlatSegmentDistance(const FVector& P, const FVector& A, const FVector& B)
	{
		const FVector Ab(B.X - A.X, B.Y - A.Y, 0.0);
		const FVector Ap(P.X - A.X, P.Y - A.Y, 0.0);
		const double Len2 = Ab.SizeSquared();
		const double T = Len2 > 1e-12 ? FMath::Clamp(FVector::DotProduct(Ap, Ab) / Len2, 0.0, 1.0) : 0.0;
		return (Ap - Ab * T).Size();
	}

	/** Direction 3D d'un lacet et d'un tangage (degrés, tangage positif = vers le haut), `AimRules.vector`. */
	FVector SevereAimVector(float YawDeg, float PitchDeg)
	{
		const float Pitch = FMath::DegreesToRadians(PitchDeg);
		const FVector Flat = BSHitGeometry::DirFromYaw(YawDeg);
		return Flat * FMath::Cos(Pitch) + FVector(0, 0, FMath::Sin(Pitch));
	}

	/** `hero_moves.gd > scaled` : valeur d'une plage [min, max] pour une part de charge. */
	float SevereScaled(const float (&Range)[2], float Ratio)
	{
		return Range[0] + (Range[1] - Range[0]) * FMath::Clamp(Ratio, 0.f, 1.f);
	}
}

// --- Réglages et stats --------------------------------------------------------------------------------------------

void FBSSevereKit::Configure(const FBSSevereConfig& InConfig, const FBSHeroStats& Catalog)
{
	Config = InConfig;
	Stats = Catalog;
	if (FBSStatValue* Health = Stats.Find(TEXT("max_health")))
	{
		Health->Def.Base = Config.Body.MaxHealth;
	}
	if (FBSStatValue* Armor = Stats.Find(TEXT("armor")))
	{
		Armor->Def.Base = Config.Body.Armor;
	}
	Body.Configure(Config.Body);
	Gauge.Configure(Config.UltChargeMax, Config.UltGainHit, Config.UltGainKill, Config.UltGainBurst, Config.UltGainInterrupt,
		Config.UltGainPer5DamageTaken, Config.UltTags);
	Runner = FBSAttackRunner();
	Runner.ComboWindowTicks = Config.ComboWindowTicks;
	Crescents.Configure(Config);
	Events.Reset();
	Specials.Reset();
	Respawn();
	SyncStats();
}

void FBSSevereKit::SyncStats()
{
	const float OldMax = Body.GetMaxHealth();
	const float NewMax = Stats.GetOr(TEXT("max_health"), Config.Body.MaxHealth);
	if (NewMax != OldMax)
	{
		// `stat_formulas.gd > apply_max_health_change` : les PV suivent une hausse, une baisse ne fait que les borner
		Body.SetMaxHealth(NewMax, false);
		if (NewMax > OldMax)
		{
			Body.Heal(NewMax - OldMax);
		}
	}
	Body.SetArmor(Stats.GetOr(TEXT("armor"), Config.Body.Armor));
	Body.SetKnockbackResist(Stats.GetOr(TEXT("knockback_resist"), Config.Body.KnockbackResist));
	Body.SetMoveSpeed(Config.Body.MoveSpeed * Stats.GetOr(TEXT("move_speed_mult"), 1.f));
	Crescents.SetExtraFragments(Stats.GetInt(TEXT("crescent_count_add")));
}

void FBSSevereKit::SetSpecialCount(const FString& SpecialName, int32 Count)
{
	for (FSpecial& S : Specials)
	{
		if (S.Name == SpecialName)
		{
			S.Count = FMath::Max(Count, 0);
			return;
		}
	}
	FSpecial S;
	S.Name = SpecialName;
	S.Count = FMath::Max(Count, 0);
	Specials.Add(S);
}

int32 FBSSevereKit::SpecialCount(const FString& SpecialName) const
{
	for (const FSpecial& S : Specials)
	{
		if (S.Name == SpecialName)
		{
			return S.Count;
		}
	}
	return 0;
}

float FBSSevereKit::DamageStat() const
{
	return Stats.GetOr(TEXT("damage_mult"), 1.f) * Body.EmpoweredDamageFactor();
}

// --- Règles pures -------------------------------------------------------------------------------------------------

float FBSSevereKit::ChargeRatioOf(int32 Ticks, int32 MinTicks, int32 FullTicks)
{
	if (Ticks < MinTicks)
	{
		return -1.f;
	}
	if (FullTicks <= MinTicks)
	{
		return 1.f;
	}
	return FMath::Clamp(static_cast<float>(Ticks - MinTicks) / static_cast<float>(FullTicks - MinTicks), 0.f, 1.f);
}

int32 FBSSevereKit::FanCount(const FBSSevereConfig& C, int32 Bonus)
{
	const int32 Count = C.ChargeBaseProjectiles + FMath::Max(Bonus, 0) / FMath::Max(C.ChargeBonusPerProjectile, 1);
	return C.ChargeMaxProjectiles > 0 ? FMath::Min(Count, C.ChargeMaxProjectiles) : Count;
}

float FBSSevereKit::GroundDistance(float PitchDeg, float Height, float MinM, float MaxM)
{
	const float Pitch = FMath::DegreesToRadians(PitchDeg);
	if (Pitch > -0.0001f || Height <= 0.f)
	{
		return MaxM;
	}
	return FMath::Clamp(Height / FMath::Tan(-Pitch), MinM, MaxM);
}

float FBSSevereKit::ChargeRatio() const
{
	return ChargeRatioOf(ChargeTicks, Config.ChargeMinTicks, Config.ChargeFullTicks);
}

float FBSSevereKit::SealRadius() const
{
	return Config.SealRadius * Stats.GetOr(TEXT("braise_radius_mult"), 1.f);
}

bool FBSSevereKit::IsInvulnerable() const
{
	return Body.IsInvulnerable() || IsDashStrikeGuarded() || UltWindupTicks >= 0;
}

bool FBSSevereKit::IsDashStrikeGuarded() const
{
	return Body.Reflex.GuardsDashStrike(StrikeTicksLeft, Config.DashAttackStrikeTicks, Body.ReadThisDash());
}

float FBSSevereKit::AimGroundDistance(float MaxM, const IBSHeroWorld& InWorld) const
{
	// Hauteur de la poitrine au-dessus du sol réel (lévitation, rebord) ; sans sol sous elle : hauteur de la fiche
	const float Height = static_cast<float>(Feet.Z - InWorld.FloorPointWithin(Feet, FBSSevereConstants::AimFloorProbe).Z) + Config.AimOriginHeight;
	return GroundDistance(AimPitch, Height, FMath::Min(Config.AimGroundMinM, MaxM), MaxM);
}

FVector FBSSevereKit::AimForward() const
{
	return BSHitGeometry::DirFromYaw(AimYaw);
}

FVector FBSSevereKit::GroundAhead(const FVector& Offset) const
{
	const FVector Start = Feet + FVector(0, 0, 1);
	return FloorPoint(World->ClipPath(Start, Start + Offset));
}

bool FBSSevereKit::ClearTo(const FVector& Origin, uint64 Enemy) const
{
	FVector Target;
	if (!World->TargetFeet(Enemy, Target))
	{
		return false;
	}
	return World->HasClearLine(Origin, Target + FVector(0, 0, FBSSevereConstants::TargetAimHeight));
}

// --- Événements ---------------------------------------------------------------------------------------------------

void FBSSevereKit::Emit(EBSSevereEvent Type, const FString& Name, const FVector& At, float Value, float Value2)
{
	FBSSevereEventData E;
	E.Type = Type;
	E.Name = Name;
	E.At = At;
	E.Dir = AttackDirection;
	E.Value = Value;
	E.Value2 = Value2;
	Events.Add(E);
}

void FBSSevereKit::Sound(const FString& Name, const FVector& At)
{
	if (!Name.IsEmpty())
	{
		Emit(EBSSevereEvent::Sound, Name, At);
	}
}

void FBSSevereKit::Shake(float Amount)
{
	Emit(EBSSevereEvent::Shake, FString(), Feet, Amount);
}

void FBSSevereKit::EmitFeel(uint64 Target, const FString& Hitstop, const FString& ShakeKey, const FString& Kick)
{
	FBSSevereEventData E;
	E.Type = EBSSevereEvent::Feel;
	E.Name = Hitstop;
	E.Name2 = ShakeKey;
	E.Name3 = Kick;
	E.Target = Target;
	FVector To = Feet;
	if (World != nullptr)
	{
		World->TargetFeet(Target, To);
	}
	E.At = To;
	const FVector Flat = FVector(To.X - Feet.X, To.Y - Feet.Y, 0.0).GetSafeNormal();
	E.Dir = Flat.SizeSquared() > 0.5 ? Flat : AttackDirection;
	Events.Add(E);
}

void FBSSevereKit::Feel(uint64 Target, const FString& Kind, bool bCrit)
{
	// `roster_kit.gd > impact_feel` : un critique léger passe au palier « crit » ; un projectile simple ne pousse pas la caméra
	const bool bUpgraded = bCrit && (Kind == TEXT("projectile") || Kind == TEXT("hit"));
	const FString Tier = bUpgraded ? FString(TEXT("crit")) : Kind;
	FString ShakeKey = Tier;
	FString Kick;
	if (Tier == TEXT("heavy"))
	{
		ShakeKey = TEXT("finisher");
		Kick = TEXT("finisher");
	}
	else if (Tier == TEXT("ultimate") || Tier == TEXT("temper"))
	{
		Kick = TEXT("finisher");
	}
	else if (Tier == TEXT("crit"))
	{
		Kick = TEXT("crit");
	}
	else if (Tier == TEXT("hit"))
	{
		Kick = TEXT("light");
	}
	EmitFeel(Target, Tier, ShakeKey, Kick);
}

// --- Tick ---------------------------------------------------------------------------------------------------------

void FBSSevereKit::Tick(const FBSSevereTickInput& In, IBSHeroWorld& InWorld)
{
	constexpr float Dt = FBSHeroBody::TickSeconds;
	World = &InWorld;
	Feet = In.Position;
	Velocity = In.Velocity;
	bGrounded = In.bGrounded;
	AimYaw = In.AimYawDeg;
	AimPitch = In.AimPitchDeg;
	SwingYaw = In.SwingYawDeg;
	bHasSwingYaw = In.bHasSwingYaw;

	if (Body.IsDead())
	{
		bool bIgnoredZ = false;
		Velocity = Body.BeginTick(Velocity, bGrounded, bIgnoredZ);
		Velocity = Body.Steer(Velocity, FVector(0, 0, 0), 0.f, bGrounded);
		Velocity.Z -= Config.Gravity * Config.Body.GravityMultiplier * Stats.GetOr(TEXT("gravity_mult"), 1.f) * Dt;
		Crescents.UpdateLift(Dt, true);
		bWasGrounded = bGrounded;
		Move.Velocity = Velocity;
		World = nullptr;
		return;
	}

	// Contact du sol : Godot le constate à la fin du pas précédent, Unreal au début de celui-ci
	if (bGrounded)
	{
		bAirCastUsed = false;
		if (!bWasGrounded)
		{
			Sound(TEXT("severe_pose"), Feet);
			Emit(EBSSevereEvent::Landed, FString(), FloorPoint(Feet));
		}
	}
	bWasGrounded = bGrounded;

	KitTick(Dt);

	bool bOverrideZ = false;
	Velocity = Body.BeginTick(Velocity, bGrounded, bOverrideZ);
	PlungeRecover = FMath::Max(PlungeRecover - 1, 0);
	if (!Body.IsDashing())
	{
		TicksSinceDash = FMath::Min(TicksSinceDash + 1, 9999);
	}
	if (UltWindupTicks >= 0 && --UltWindupTicks < 0)
	{
		ReleaseUltimate();
	}
	Body.Reflex.BeginTick(Body.IsStaggered() || AirCastLeft > 0 || PlungeRecover > 0 || StrikeTicksLeft > 0 || StrikeRecover > 0, bGrounded);
	TickChargeInput(In);
	Body.OfferMoves(In.bDashPressed, In.bJumpPressed);
	const bool bDash = Body.DashBuffer.IsPending();
	const bool bJump = Body.JumpBuffer.IsPending();
	if (In.bAttackPressed && bAttacking && !bSpecialDash && Body.Reflex.ClickInSwing())
	{
		bAttackBuffered = true; // clic juste : gardé jusqu'à la fin du coup, même long
		Body.Reflex.ForgetPress();
	}
	else if (Body.Reflex.Take(EBSHeroAction::Attack, In.bAttackPressed, AttackAnswer()))
	{
		RequestAttack();
	}
	const bool bHeldUp = Body.IsStaggered() || IsCasting();
	if (Body.Reflex.Take(EBSHeroAction::Skill, In.bSkillPressed, bHeldUp ? EBSPressAnswer::Wait : Body.Reflex.Within(Body.SkillTicks())))
	{
		UseSkill();
	}
	if (Body.Reflex.Take(EBSHeroAction::Ultimate, In.bUltimatePressed, !Gauge.IsFull() ? EBSPressAnswer::Never
		: bHeldUp || Body.IsDashing() || StrikeTicksLeft > 0 ? EBSPressAnswer::Wait : EBSPressAnswer::Now))
	{
		UseUltimate();
	}

	const FVector InputDir(In.MoveDir.X, In.MoveDir.Y, 0.0);
	if (StrikeTicksLeft > 0)
	{
		ProcessStrike();
	}
	else if (Body.IsDashing())
	{
		if (bJump && CanJump())
		{
			// Saut pendant le dash : le dash s'arrête, l'élan horizontal est gardé
			EndDash();
			Body.JumpBuffer.TicksLeft = 0;
			DoJump();
		}
		else
		{
			ProcessDash();
		}
	}
	else
	{
		ProcessAttack();
		ProcessStrikeRecover();
		ProcessMovement(InputDir, bJump);
		if (AirCastLeft > 0)
		{
			ProcessAirCast();
		}
		if (bDash && DashReady())
		{
			CancelAttack();   // dash-cancel : on garde le combo en cours
			StartDash(InputDir);
		}
	}
	Body.SettleMoves(In.bDashPressed, In.bJumpPressed);
	UpdateBodyRotation(Dt, InputDir);
	Move.Velocity = Velocity;
	World = nullptr;
}

void FBSSevereKit::KitTick(float Dt)
{
	KitClock += Dt;
	Crescents.SetBody(Feet, BodyYaw);
	Crescents.Tick(Dt, *World, *this);
	WatchEdge(Dt);
	TickPyres();
	TickSevereCombos();
	Bolts.Tick(Dt, *World, *this);
	if (EchoIn >= 0.f)
	{
		EchoIn -= Dt;
		if (EchoIn < 0.f)
		{
			ReleaseCrownEcho();
		}
	}
	if (ZoneLeft > 0)
	{
		PulseIn -= Dt;
		if (PulseIn <= 0.f)
		{
			PulseIn = Config.PulseInterval * Stats.GetOr(TEXT("braise_interval_mult"), 1.f);
			--ZoneLeft;
			TArray<uint64> Touched;
			KitArea(Zone, SealRadius(), Config.SkillDamage, TEXT("braise"), Touched);
			Emit(EBSSevereEvent::SealPulse, FString(), Zone, SealRadius());
			LaunchEmbers();
			if (ZoneLeft == 0)
			{
				if (SpecialCount(TEXT("unique_seal_burst")) > 0)
				{
					Detonate(Zone, false, true, 1.f, TEXT("detonation_braise"));
				}
				else
				{
					ClearSeal();
				}
			}
		}
	}
}

void FBSSevereKit::UpdateBodyRotation(float Dt, const FVector& InputDir)
{
	if (IsCasting())
	{
		BodyYaw = AimYaw;
		return;
	}
	FVector Look = InputDir;
	if (bCharging)
	{
		Look = AimForward();
	}
	else if (Body.IsDashing())
	{
		Look = Body.GetDash().Direction;
	}
	else if (bAttacking)
	{
		Look = AttackDirection;
	}
	if (Look.Size() > 0.1)
	{
		const float Delta = FMath::UnwindDegrees(BSHitGeometry::YawFromDir(Look) - BodyYaw);
		BodyYaw = FMath::UnwindDegrees(BodyYaw + Delta * (1.f - FMath::Exp(-Config.TurnSpeed * Dt)));
	}
}

// --- Attaque : croissants -----------------------------------------------------------------------------------------

EBSPressAnswer FBSSevereKit::AttackAnswer() const
{
	if (Body.IsDead() || bCharging)
	{
		return EBSPressAnswer::Never;
	}
	if (Body.IsStaggered() || PlungeRecover > 0 || IsCasting())
	{
		return EBSPressAnswer::Wait;
	}
	if (!bAttacking || Body.IsDashing())
	{
		return EBSPressAnswer::Now;
	}
	if (bSpecialDash)
	{
		return StrikeTicksLeft <= 0 && StrikeRecover <= 1 ? EBSPressAnswer::Now : EBSPressAnswer::Wait;
	}
	const bool bAirCastNow = !bGrounded && !Body.Reflex.IsThrownUp() && !bAirCastUsed && Runner.Phase == FBSAttackRunner::EPhase::Recovery
		&& Body.TicksSinceFloor() >= (Body.JumpedSinceFloor() ? FBSSevereConstants::AirborneTicksAfterJump : FBSSevereConstants::AirborneTicks);
	return bAirCastNow || Runner.TicksLeft() <= 1 ? EBSPressAnswer::Now : EBSPressAnswer::Wait;
}

void FBSSevereKit::RequestAttack()
{
	if (Body.IsDead() || Body.IsStaggered() || PlungeRecover > 0 || IsCasting() || bCharging)
	{
		return;
	}
	if (Body.IsDashing() || (TicksSinceDash <= Config.DashAttackWindowTicks && !bAttacking))
	{
		StartDashAttack();
		return;
	}
	const int32 AirborneTicks = Body.JumpedSinceFloor() ? FBSSevereConstants::AirborneTicksAfterJump
		: FBSSevereConstants::AirborneTicks;
	const bool bAttackDone = !bAttacking || (!bSpecialDash && Runner.Phase == FBSAttackRunner::EPhase::Recovery);
	if (!bGrounded && !Body.Reflex.IsThrownUp() && Body.TicksSinceFloor() >= AirborneTicks && bAttackDone)
	{
		if (!bAirCastUsed)
		{
			StartAirCast();
		}
		return;
	}
	if (bAttacking)
	{
		if (bSpecialDash || Runner.TicksLeft() <= Config.Body.InputBufferTicks())
		{
			bAttackBuffered = true;
		}
		return;
	}
	StartAttack();
}

void FBSSevereKit::StartAttack()
{
	bAttackBuffered = false;
	const int32 Step = Crescents.NextStep();
	if (Step < 0)
	{
		// Aucun croissant prêt : le clic reste en mémoire et part au retour d'un croissant
		bAttackBuffered = true;
		return;
	}
	CurrentStep = Step;
	bPendingDashLink = false;
	Runner.CloseCombo();
	bAttacking = true;
	bComboHitLive = true;
	const float Haste = Stats.GetOr(TEXT("attack_speed_mult"), 1.f);
	Crescents.SetHaste(Haste);
	Runner.Start(BSCombatMath::ScaledPhases(Config.PhasesFor(Step), Haste));
	Body.Reflex.SwingStarted(IsFinisher());
	const float Yaw = bHasSwingYaw ? SwingYaw : AimYaw;
	AttackDirection = BSHitGeometry::DirFromYaw(Yaw);
	AimDirection = SevereAimVector(Yaw, AimPitch);
	BodyYaw = FMath::UnwindDegrees(Yaw);
	Crescents.Reserve(static_cast<float>(Runner.Phases[0]) * FBSHeroBody::TickSeconds);
	Emit(EBSSevereEvent::Attacked, FString(), Feet);
	Events.Last().Step = Step;
}

void FBSSevereKit::ProcessAttack()
{
	const FBSAttackRunner::EEvent Event = Runner.Step();
	if (!bAttacking)
	{
		if (bAttackBuffered)
		{
			StartAttack();
		}
		return;
	}
	if (Event == FBSAttackRunner::EEvent::Active)
	{
		if (Runner.ActiveIndex == 1)
		{
			// Le croissant emporte la chaleur de son lancer : il touchera plus tard
			const int32 Slot = FMath::Clamp(CurrentStep, 0, 2);
			Body.Reflex.SwingStruck();
			CrescentFactor[Slot] = Body.Reflex.Factor();
			CrescentSwing[Slot] = Body.Reflex.CurrentSwing();
			if (Slot == 2) { bCrescentTemper = Body.Reflex.IsTempered(); }
		}
		if (Runner.ActiveIndex == 1 && Crescents.Cast(CurrentStep, AimDirection))
		{
			if (CurrentStep < 2)
			{
				Sound(Config.Sounds.Swing, Feet);
			}
			Emit(EBSSevereEvent::CrescentThrown, FString(), Feet);
			Events.Last().Step = CurrentStep;
			Events.Last().Dir = AimDirection;
		}
	}
	else if (Event == FBSAttackRunner::EEvent::Done)
	{
		bAttacking = false;
		bSpecialDash = false;
		Body.Reflex.SwingEnded();
		if (IsFinisher())
		{
			Runner.CloseCombo();
		}
		if (bAttackBuffered)
		{
			if (bGrounded)
			{
				StartAttack();
			}
			else
			{
				bAttackBuffered = false;
				RequestAttack();   // clic gardé pendant un coup puis saut : Frappe céleste
			}
		}
	}
}

void FBSSevereKit::CancelAttack()
{
	Body.Reflex.Interrupted(false);
	StrikeRecover = 0;
	bPendingDashLink = false;
	Runner.Cancel(bAttacking && !IsFinisher() && !bSpecialDash);
	bAttacking = false;
	bSpecialDash = false;
	bAttackBuffered = false;
}

void FBSSevereKit::OnCrescentHit(uint64 Enemy, int32 Step, const FVector& Origin)
{
	FVector EnemyFeet = Origin;
	World->TargetFeet(Enemy, EnemyFeet);
	const float SkillMult = Stats.GetOr(TEXT("skill_damage_mult"), 1.f);
	FBSKitHit Hit;
	Hit.From = Origin;
	Hit.DamageType = SevereFire;
	if (Step == FBSSevereCrescents::UltimateHit)
	{
		Hit.Damage = Config.UltDamage * CrownScale * SkillMult;
		Hit.Knockback = Config.UltKnockback;
		Hit.Tag = TEXT("couronne");
		Hit.bArea = true;
		Hit.bSkill = true;
		Hit.ChainExtra = SkillMult;
		if (DealHit(Enemy, Hit).Final > 0)
		{
			Feel(Enemy, TEXT("ultimate"), false);
			if (bCrownEchoWave)
			{
				const int32 Count = FMath::RoundToInt(Config.EchoBraises * Stat(TEXT("couronne_echo_mult")));
				for (int32 I = 0; I < Count; ++I)
				{
					AddBraise(Enemy);
				}
			}
			if (PyresRemaining > 0)
			{
				PlantPyre(EnemyFeet);
			}
		}
		return;
	}
	Hit.Damage = Config.ComboDamage[Step] * CrescentFactor[FMath::Clamp(Step, 0, 2)] + (Step == 2 ? Crescents.FinisherBonus() : 0.f);
	if (Step == 2 && Crescents.IsOnEdge()) { Hit.Damage *= 1.f + Config.EdgeBonus; }
	Hit.Knockback = Config.ComboKnockback[Step];
	Hit.Tag = Step == 2 ? TEXT("finisher") : TEXT("combo");
	Hit.Blow = CrescentSwing[FMath::Clamp(Step, 0, 2)]; // celui du lancer, pas du coup en cours : le croissant vole encore
	Hit.bCanCrit = true;
	const FBSKitHitResult R = DealHit(Enemy, Hit);
	if (R.Final > 0)
	{
		AddBraise(Enemy);
		Body.Reflex.SwingTouched(CrescentSwing[FMath::Clamp(Step, 0, 2)]);
		if (Step == 2)
		{
			Detonate(EnemyFeet, false, false, 1.f, TEXT("detonation_braise"));
		}
		Feel(Enemy, Step != 2 ? TEXT("projectile") : bCrescentTemper ? TEXT("temper") : TEXT("heavy"), R.bCrit);
		Sound(Config.Sounds.Impact, EnemyFeet);
	}
}

void FBSSevereKit::WatchEdge(float Dt)
{
	// L'ennemi visé est à la distance où les croissants s'écartent : ils s'allument, le joueur n'a rien à lire
	float Want = 0.f;
	if (Config.EdgeTo > Config.EdgeFrom && !IsCasting() && !Body.IsDead())
	{
		TArray<uint64> Seen;
		World->QueryWedge(Feet, BSHitGeometry::DirFromYaw(AimYaw), Config.EdgeTo, FBSSevereConstants::EdgeHalfAngleDeg, Seen);
		for (const uint64 Enemy : Seen)
		{
			FVector At;
			if (World->TargetFeet(Enemy, At) && FVector(At.X - Feet.X, At.Y - Feet.Y, 0.0).Size() >= Config.EdgeFrom) { Want = 1.f; }
		}
	}
	EdgeLit += FMath::Clamp(Want - EdgeLit, -Dt * FBSSevereConstants::EdgeFadeSpeed, Dt * FBSSevereConstants::EdgeFadeSpeed);
}

void FBSSevereKit::OnCrescentSplit(const FVector& Center)
{
	LaunchShards(Center);
	Shake(FBSSevereConstants::SplitShake);
	Sound(Config.Sounds.Finisher, Center);
	Emit(EBSSevereEvent::CrescentSplit, FString(), Center);
}

void FBSSevereKit::OnProjectileReflected(uint64 Orb)
{
	Emit(EBSSevereEvent::ProjectileReflected, FString(), Feet);
	Events.Last().Target = Orb;
	if (Config.bHasCounterSpell)
	{
		CutSkillCooldown(Config.CounterSpellRefundS);
		Cue(TEXT("counter_spell"));
	}
}

// --- Dash et Comète -----------------------------------------------------------------------------------------------

bool FBSSevereKit::DashReady() const
{
	return !IsCasting() && Body.GetDash().CanStart(bGrounded, Body.IsStaggered());
}

void FBSSevereKit::StartDash(const FVector& InputDir)
{
	MovesCancel();
	ClearComboFlags();
	const FVector Dir = InputDir.Size() > 0.1 ? InputDir : BSHitGeometry::DirFromYaw(BodyYaw);
	if (!Body.TryDash(Dir, bGrounded, Stats.GetOr(TEXT("dash_cooldown_mult"), 1.f)))
	{
		return;
	}
	Sound(TEXT("severe_glisse"), Feet);
	Emit(EBSSevereEvent::DashStart, FString(), Feet);
	Events.Last().Dir = Body.GetDash().Direction;
}

void FBSSevereKit::ProcessDash()
{
	Velocity = Body.DashVelocity() * Stats.GetOr(TEXT("dash_speed_mult"), 1.f);
	if (Body.TickDash(false))
	{
		EndDash();
	}
}

void FBSSevereKit::EndDash()
{
	Body.GetDash().Stop();
	TicksSinceDash = 0;
	const FVector Run = Body.GetDash().Direction * Body.GetConfig().MoveSpeed;
	Velocity.X = Run.X;
	Velocity.Y = Run.Y;
}

void FBSSevereKit::StartDashAttack()
{
	// Pendant ou juste après un dash : la Comète garde la direction de ce dash
	const FVector Dir = Body.IsDashing() || TicksSinceDash < 999 ? Body.GetDash().Direction : AimForward();
	Body.GetDash().Stop();
	TicksSinceDash = 999;
	ClearComboFlags();
	bAttackBuffered = false;
	bSpecialDash = true;
	bSealCarried = false;
	bDashStrikeConnected = false;
	bPendingDashLink = false;
	CurrentStep = -1;
	Runner.CloseCombo();
	bAttacking = true;
	AttackDirection = FVector(Dir.X, Dir.Y, 0.0).GetSafeNormal();
	BodyYaw = BSHitGeometry::YawFromDir(AttackDirection);
	StrikeTicksLeft = Config.DashAttackStrikeTicks;
	StrikeRecover = 0;
	StrikeDamage = Config.DashAttackDamage * Body.Reflex.RushYield();
	StrikeHits.Reset();
	Body.Reflex.RushStarted();
	Sound(TEXT("severe_glisse"), Feet);
	Special(TEXT("dash"));
}

void FBSSevereKit::ProcessStrike()
{
	--StrikeTicksLeft;
	const FVector Run = AttackDirection * Config.DashAttackStrikeSpeed;
	Velocity = FVector(Run.X, Run.Y, bGrounded ? Velocity.Z : 0.0);
	// Balayage entre la position actuelle et la suivante : rien ne passe entre deux ticks
	const FVector From = Feet + FVector(0, 0, FBSSevereConstants::StrikeChestHeight);
	const FVector To = From + Velocity * FBSHeroBody::TickSeconds;
	if (!bSealCarried)
	{
		bSealCarried = CarrySeal(From, To, AttackDirection);
	}
	TArray<uint64> Swept;
	World->QuerySweep(From, To, Config.DashAttackHitRadius, Swept);
	TArray<uint64> Landed;
	bool bAnyCrit = false;
	for (const uint64 Enemy : Swept)
	{
		if (StrikeHits.Contains(Enemy))
		{
			continue;
		}
		StrikeHits.Add(Enemy);
		FBSKitHit Hit;
		Hit.Damage = StrikeDamage;
		Hit.Knockback = Config.DashAttackKnockback;
		Hit.From = Feet - AttackDirection;
		Hit.Tag = TEXT("dash_attack");
		Hit.Blow = Body.Reflex.RushBlow();
		Hit.bCanCrit = true;
		const FBSKitHitResult R = DealHit(Enemy, Hit);
		bAnyCrit = bAnyCrit || R.bCrit;
		if (R.Final > 0)
		{
			if (!Body.Reflex.IsRushWeak()) { OnDashHit(Enemy); } // essoufflée, la Comète ne pose rien
			Landed.Add(Enemy);
		}
	}
	if (Landed.Num() > 0)
	{
		bDashStrikeConnected = true;
		Sound(Config.Sounds.DashImpact, Feet);
		// Un seul arrêt et une seule secousse par tick de ruée ; les autres cibles se figent avec elle
		const FString Stop = bAnyCrit ? TEXT("heavy_crit") : TEXT("heavy");
		for (int32 I = 0; I < Landed.Num(); ++I)
		{
			EmitFeel(Landed[I], Stop, I == 0 ? TEXT("finisher") : TEXT(""), I == 0 ? TEXT("finisher") : TEXT(""));
			Events.Last().Dir = AttackDirection;
		}
	}
	if (StrikeTicksLeft <= 0)
	{
		StrikeRecover = Config.DashAttackRecoverTicks + Body.Reflex.WeakRecover();
		const FVector Exit = AttackDirection * (Config.Body.MoveSpeed * FBSSevereConstants::StrikeExitSpeedFactor);
		Velocity.X = Exit.X;
		Velocity.Y = Exit.Y;
	}
}

void FBSSevereKit::ProcessStrikeRecover()
{
	if (StrikeRecover <= 0 || --StrikeRecover > 0 || !bSpecialDash)
	{
		return;
	}
	bAttacking = false;
	bSpecialDash = false;
	if (bDashStrikeConnected)
	{
		CurrentStep = 0;
		Runner.Cancel(true);
		bPendingDashLink = true;
		Cue(TEXT("dash_followup"));
	}
	if (bAttackBuffered)
	{
		StartAttack();
	}
}

bool FBSSevereKit::CarrySeal(const FVector& From, const FVector& To, const FVector& Dir)
{
	if (!Config.bHasSealCarry || ZoneLeft <= 0 || SevereFlatSegmentDistance(Zone, From, To) > SealRadius())
	{
		return false;
	}
	Zone = FloorPoint(Zone + FVector(Dir.X, Dir.Y, 0.0).GetSafeNormal() * Config.SealCarryDistance);
	Emit(EBSSevereEvent::SealMoved, FString(), Zone, SealRadius());
	Cue(TEXT("seal_carry"));
	return true;
}

void FBSSevereKit::OnDashHit(uint64 Target)
{
	FVector TargetPos;
	if (World->TargetFeet(Target, TargetPos))
	{
		TArray<uint64> Touched;
		KitArea(TargetPos, FBSSevereConstants::DashBraiseRadius, FBSSevereConstants::DashBraiseDamage, TEXT("braise_dash"), Touched);
	}
}

// --- Déplacement, élévation, Frappe céleste -----------------------------------------------------------------------

bool FBSSevereKit::CanJump() const
{
	return !Body.IsStaggered() && !IsCasting() && PlungeRecover <= 0 && (bGrounded || !Body.JumpedSinceFloor());
}

void FBSSevereKit::ProcessMovement(const FVector& InputDir, bool bJumpPressed)
{
	if (bJumpPressed && CanJump())
	{
		Body.JumpBuffer.TicksLeft = 0;
		DoJump();
	}
	else if (!bGrounded)
	{
		Velocity.Z = FMath::Max(Velocity.Z - static_cast<double>(Config.Gravity * Config.LevitationGravityMultiplier * FBSHeroBody::TickSeconds),
			-static_cast<double>(Config.FallSpeedMax));
	}
	float Factor = (bAttacking ? Config.MoveFactor : 1.f) * (bCharging ? Config.ChargeMoveFactor : 1.f);
	if (PlungeRecover > 0 || StrikeRecover > 0 || IsCasting())
	{
		Factor = 0.f;
	}
	Velocity = Body.Steer(Velocity, InputDir, Factor, bGrounded);
}

void FBSSevereKit::DoJump()
{
	const bool bWasAttacking = bAttacking && !bSpecialDash && bComboHitLive;
	const bool bWindowOpen = Runner.ComboWindowLeft > 0 && bComboHitLive && !bPendingDashLink && !Body.IsDashing();
	Body.MarkJumped();
	Velocity.Z = Config.RiseVelocity;
	Sound(TEXT("severe_envol"), Feet);
	Emit(EBSSevereEvent::Rise, FString(), FloorPoint(Feet));
	OnJump(bWasAttacking, bWindowOpen, bGrounded);
}

void FBSSevereKit::OnJump(bool bWasAttacking, bool bWindowOpen, bool bWasOnFloor)
{
	if (bCharging)
	{
		CancelCharge();
		return;
	}
	if (!Config.bHasJumpCancel || !bWasOnFloor || !(bWasAttacking || bWindowOpen))
	{
		return;
	}
	if (Config.bJumpCancelWindowOnly && (bWasAttacking || !bWindowOpen))
	{
		return;
	}
	EmberRise();
}

void FBSSevereKit::EmberRise()
{
	const FVector Center = FloorPoint(Feet);
	TArray<uint64> Enemies;
	World->QueryDisc(Center, Config.JumpCancelRadius, Enemies);
	for (const uint64 Enemy : Enemies)
	{
		FBSKitHit Hit;
		Hit.Damage = Config.JumpCancelDamage;
		Hit.Knockback = Config.JumpCancelKnockback;
		Hit.From = Center;
		Hit.Tag = TEXT("envol_braise");
		Hit.DamageType = SevereFire;
		Hit.bArea = true;
		DealHit(Enemy, Hit);
	}
	Emit(EBSSevereEvent::Eruption, TEXT("ember_rise"), Center, Config.JumpCancelRadius, 0.6f);
	Sound(TEXT("severe_braise"), Center);
	Special(TEXT("ember_rise"));
}

void FBSSevereKit::StartAirCast()
{
	CancelAttack();
	bAirCastUsed = true;
	AirCastLeft = Config.AirCastHoverTicks;
	AirCastTick = 0;
	Velocity = FVector(0, 0, 0);
	BodyYaw = AimYaw;
	const float ImpactTime = static_cast<float>(Config.AirCastImpactTick) * FBSHeroBody::TickSeconds;
	AirTarget = GroundAhead(AimForward() * Config.AirCastForwardOffset);
	bHasAirTarget = true;
	Crescents.SetBody(Feet, BodyYaw);
	Crescents.Slam(AirTarget, ImpactTime);
	Emit(EBSSevereEvent::AirCastTelegraph, FString(), AirTarget, Config.AirCastRadius, ImpactTime);
	Sound(TEXT("severe_outils"), Feet);
	Special(TEXT("plunge"));
}

void FBSSevereKit::ProcessAirCast()
{
	Velocity = FVector(0, 0, 0);
	++AirCastTick;
	--AirCastLeft;
	if (AirCastTick == Config.AirCastImpactTick)
	{
		const int32 Hits = SeverePlunge();
		Shake(Config.AirCastShake);
		if (Hits > 0)
		{
			EmitFeel(0, TEXT("heavy"), TEXT(""), TEXT(""));
		}
	}
	if (AirCastLeft <= 0)
	{
		Velocity.Z = -Config.AirCastDescentSpeed;
	}
}

int32 FBSSevereKit::SeverePlunge()
{
	const FVector Center = bHasAirTarget ? AirTarget : FloorPoint(Feet);
	bHasAirTarget = false;
	Emit(EBSSevereEvent::Eruption, TEXT("plunge"), Center, Config.AirCastRadius, 1.f);
	Sound(Config.Sounds.Plunge, Center);
	int32 Count = 0;
	TArray<uint64> Enemies;
	World->QueryDisc(Center, Config.AirCastRadius, Enemies);
	for (const uint64 Enemy : Enemies)
	{
		FBSKitHit Hit;
		Hit.Damage = Config.AirCastDamage * Stats.GetOr(TEXT("eruption_damage_mult"), 1.f);
		Hit.Knockback = Config.AirCastKnockback;
		Hit.From = Center;
		Hit.Tag = TEXT("plunge");
		Hit.DamageType = SevereFire;
		Hit.bArea = true;
		Count += DealHit(Enemy, Hit).Final > 0 ? 1 : 0;
	}
	// Chute ardente : l'onde fait détoner le Sceau à toute distance et rend de la recharge
	const bool bAnyRange = Stat(TEXT("air_detonate")) > 0.f;
	if (bAnyRange && ZoneLeft > 0)
	{
		CutSkillCooldown(Config.AirCastSealRefund);
	}
	Detonate(Center, bAnyRange, false, 1.f, TEXT("detonation_braise"));
	return Count;
}

// --- Clic maintenu : Éventail d'éclats ----------------------------------------------------------------------------

bool FBSSevereKit::CanStartCharge() const
{
	return bGrounded && !Body.IsDead() && !Body.IsDashing() && StrikeTicksLeft <= 0 && StrikeRecover <= 0 && PlungeRecover <= 0
		&& !Body.IsStaggered() && !IsCasting();
}

bool FBSSevereKit::CanKeepCharging() const
{
	return !Body.IsDead() && !Body.IsStaggered() && !Body.IsDashing() && UltWindupTicks < 0;
}

void FBSSevereKit::TickChargeInput(const FBSSevereTickInput& In)
{
	if (bCharging)
	{
		if (!CanKeepCharging())
		{
			CancelCharge();
		}
		else if (In.bAttackHeld)
		{
			++ChargeTicks;
			const float Ratio = ChargeRatio();
			if (Ratio >= 0.f && !bChargeReadyShown)
			{
				bChargeReadyShown = true;
				Cue(TEXT("charge_ready"));
			}
			if (Ratio >= 1.f && !bChargeFullShown)
			{
				bChargeFullShown = true;
				Sound(Config.Sounds.ChargeFull, Feet);
				Cue(TEXT("charge_full"));
			}
		}
		else
		{
			ReleaseCharge();
		}
		return;
	}
	if (!In.bAttackHeld)
	{
		HoldTicks = 0;
		bHoldEligible = false;
		return;
	}
	if (In.bAttackPressed)
	{
		HoldTicks = 0;
		bHoldEligible = true;
	}
	// Un appui consommé par un coup spécial (Comète, Frappe céleste) ne devient jamais une charge
	if (bSpecialDash || Body.IsDashing() || !bGrounded)
	{
		bHoldEligible = false;
	}
	if (!bHoldEligible || !Config.bHasCharge)
	{
		return;
	}
	++HoldTicks;
	const bool bSwinging = Runner.Phase == FBSAttackRunner::EPhase::Windup || Runner.Phase == FBSAttackRunner::EPhase::Active;
	if (HoldTicks >= Config.ChargeHoldTicks && CanStartCharge() && !bSwinging)
	{
		StartCharge();
	}
}

void FBSSevereKit::StartCharge()
{
	CancelAttack();
	ClearComboFlags();
	Runner.CloseCombo();
	bCharging = true;
	ChargeTicks = 0;
	bChargeReadyShown = false;
	bChargeFullShown = false;
	Special(TEXT("charge"));
}

void FBSSevereKit::CancelCharge()
{
	bHoldEligible = false;
	if (!bCharging)
	{
		return;
	}
	bCharging = false;
	ChargeTicks = 0;
	HoldTicks = 0;
	Special(TEXT("charge_cancel"));
}

void FBSSevereKit::MovesCancel()
{
	CancelCharge();
	HoldTicks = 0;
}

void FBSSevereKit::ReleaseCharge()
{
	const float Ratio = ChargeRatio();
	bCharging = false;
	HoldTicks = 0;
	ChargeTicks = 0;
	if (Ratio < 0.f)
	{
		Special(TEXT("charge_cancel"));
		if (Body.Reflex.Config.bEarlyReleaseAttack && bGrounded)
		{
			StartAttack(); // relâché trop tôt : un clic un peu long, le croissant suivant part
		}
		return;
	}
	AttackDirection = AimForward();
	BodyYaw = AimYaw;
	Special(TEXT("charge_release"));
	ReleaseFan(AttackDirection, Ratio);
}

void FBSSevereKit::ReleaseFan(const FVector& Forward, float Ratio)
{
	const int32 Count = FanShards();
	const float Spread = Config.FanSpreadDeg(Count, Ratio);
	const FVector Origin = Feet + FVector(0, 0, FBSSevereConstants::FanOriginHeight) + Forward * FBSSevereConstants::FanOriginForward;
	FBSKitBolt Proto;
	Proto.Left = Config.ChargeRange;
	Proto.Speed = Config.ChargeSpeed;
	Proto.Radius = Config.ChargeHitRadius;
	Proto.Damage = SevereScaled(Config.ChargeDamage, Ratio);
	Proto.BlastRadius = Config.ChargeBlastRadius;
	Proto.BlastDamage = SevereScaled(Config.ChargeBlastDamage, Ratio);
	Proto.bPiercing = true;
	Proto.bBlastOnContact = Config.bChargeBlastOnContact;
	Proto.Knockback = Config.ChargeKnockback;
	Proto.Tag = TEXT("eventail");
	TArray<FVector> Dirs;
	FBSKitBolts::Fan(Forward, Count, Spread, Dirs);
	for (const FVector& Dir : Dirs)
	{
		Bolts.Spawn(Origin, Dir, Proto);
	}
	Emit(EBSSevereEvent::FanRelease, FString(), Origin, Ratio, static_cast<float>(Count));
	Sound(Config.Sounds.Thrust, Feet);
	PlungeRecover = Config.ChargeRecoverTicks;
}

// --- Compétence : Sceau de braise ---------------------------------------------------------------------------------

void FBSSevereKit::UseSkill()
{
	if (Body.IsDead() || Body.IsStaggered() || IsCasting() || !Body.SkillReady())
	{
		return;
	}
	MovesCancel();
	ClearSeal();
	Zone = GroundAhead(AimForward() * AimGroundDistance(Config.SkillRange, *World));
	ZoneLeft = Config.Pulses + Stats.GetInt(TEXT("braise_pulses_add"));
	ZoneTotal = ZoneLeft;
	PulseIn = 0.f;
	bSealShown = true;
	Emit(EBSSevereEvent::SealPlaced, FString(), Zone, SealRadius());
	Sound(TEXT("severe_braise"), Feet);
	Sound(TEXT("severe_fireball"), Zone);
	Body.StartSkillCooldown(SkillCooldownTotal());
}

float FBSSevereKit::SkillCooldownTotal() const
{
	return FMath::Max(Config.SkillCooldown * Stats.GetOr(TEXT("skill_cooldown_mult"), 1.f), 0.f);
}

void FBSSevereKit::CutSkillCooldown(float Seconds)
{
	Body.CutSkillCooldown(Seconds, Config.CooldownCutFloor);
}

void FBSSevereKit::ClearSeal()
{
	if (bSealShown)
	{
		bSealShown = false;
		Emit(EBSSevereEvent::SealCleared, FString(), Zone);
	}
}

void FBSSevereKit::Detonate(const FVector& Point, bool bAnyRange, bool bCompleted, float Mult, const FString& Tag)
{
	if ((ZoneLeft <= 0 && !bCompleted) || (!bAnyRange && (Point - Zone).Size() > SealRadius()))
	{
		return;
	}
	const int32 PulsesLeft = ZoneLeft;
	ZoneLeft = 0;
	ClearSeal();
	// Braise contenue : seules les pulsations de base restantes s'ajoutent à la détonation (pas celles du Soufflet ardent)
	const float Contained = Stat(TEXT("seal_contained_mult"));
	const int32 BaseLeft = FMath::Max(PulsesLeft - FMath::Max(Stats.GetInt(TEXT("braise_pulses_add")), 0), 0);
	const float Bonus = static_cast<float>(BaseLeft) * FMath::Max(Config.SkillDamage, 0.f) * FMath::Max(Contained, 0.f);
	const int32 Fallen = FMath::Max(ZoneTotal - PulsesLeft, 0);
	const float Base = Config.DetonationDamage + Config.DetonationPerPulse * static_cast<float>(Fallen);
	const float Radius = SealRadius() + Config.DetonationRadiusBonus;
	TArray<uint64> Touched;
	KitArea(Zone, Radius, (Base * Stats.GetOr(TEXT("braise_detonation_mult"), 1.f) + Bonus) * Mult, Tag, Touched);
	ConsumeBraises(Touched);
	Emit(EBSSevereEvent::Eruption, TEXT("detonation"), Zone, Radius, 0.9f);
	if (Contained > 0.f)
	{
		for (int32 I = 0; I < PulsesLeft; ++I)
		{
			LaunchEmbers();
		}
	}
	Sound(TEXT("severe_couronne"), Zone);
}

void FBSSevereKit::LaunchEmbers()
{
	const int32 Count = static_cast<int32>(Stat(TEXT("ember_count_add")));
	if (Count <= 0)
	{
		return;
	}
	TArray<uint64> Near;
	World->QueryDisc(Zone, Config.EmberRange, Near);
	TArray<uint64> Targets;
	FBSKitBolts::EmberTargets(*World, Near, Zone, SealRadius(), Count, Targets);
	FBSKitBolt Proto;
	Proto.Left = Config.EmberFlight;
	Proto.Speed = Config.EmberSpeed;
	Proto.Radius = Config.EmberHitRadius;
	Proto.Damage = Config.EmberDamage;
	Proto.Knockback = Config.EmberKnockback;
	Proto.Tag = TEXT("flammeche");
	Proto.bSkill = true;
	for (const uint64 Target : Targets)
	{
		FVector TargetPos;
		if (!World->TargetFeet(Target, TargetPos))
		{
			continue;
		}
		const FVector Away(TargetPos.X - Zone.X, TargetPos.Y - Zone.Y, 0.0);
		Proto.TargetId = Target;
		Bolts.Spawn(Zone + FVector(0, 0, FBSSevereConstants::EmberOriginHeight), Away.Size() > 0.1 ? Away.GetSafeNormal() : FVector(0, 0, 1), Proto);
	}
}

void FBSSevereKit::LaunchShards(const FVector& Center)
{
	const int32 Count = static_cast<int32>(Stat(TEXT("shard_count_add")));
	if (Count <= 0)
	{
		return;
	}
	FBSKitBolt Proto;
	Proto.Left = Config.ShardRange;
	Proto.Speed = Config.ShardSpeed;
	Proto.Radius = Config.ShardHitRadius;
	Proto.Damage = Config.ShardDamage;
	Proto.Knockback = Config.ShardKnockback;
	Proto.Tag = TEXT("tesson");
	TArray<FVector> Dirs;
	FBSKitBolts::Fan(AttackDirection, Count, FBSKitBolts::FanSpread(Count, Config.ShardStepDeg, Config.ShardSpreadDeg), Dirs);
	for (const FVector& Dir : Dirs)
	{
		Bolts.Spawn(Center, Dir, Proto);
	}
}

// --- Ultime : Couronne ardente ------------------------------------------------------------------------------------

void FBSSevereKit::UseUltimate()
{
	if (Body.IsDead() || Body.IsStaggered() || UltWindupTicks >= 0 || Body.IsDashing() || StrikeTicksLeft > 0 || !Gauge.IsFull())
	{
		return;
	}
	MovesCancel();
	Gauge.Consume();
	UltWindupTicks = FMath::FloorToInt(Config.UltWindup * 60.f + 1e-4f);
	CancelAttack();
	Emit(EBSSevereEvent::UltimateWindup, FString(), Feet, Config.UltWindup);
	Events.Last().Dir = AimForward();
	Sound(Config.Sounds.UltWindup, Feet);
	Velocity.X = 0.0;
	Velocity.Y = 0.0;
	Crescents.ChargeUltimate();
}

void FBSSevereKit::ReleaseUltimate()
{
	Body.GrantIframes(FMath::RoundToInt((Config.UltInvulnerability - Config.UltWindup) * 60.f));
	const FVector Dir = AimForward();
	CrownScale = 1.f;
	bCrownEchoWave = false;
	Pyres.Reset();
	PyresRemaining = SpecialCount(TEXT("crown_pyres")) > 0 ? Config.PyreMax : 0;
	const FVector Ground = FloorPoint(Feet);
	Crescents.ReleaseUltimate(Dir, Config.UltDistance, Config.UltHalfAngleDeg, Config.UltTravelTime, Ground, *World);
	Sound(Config.Sounds.UltRelease, Feet);
	if (Stat(TEXT("couronne_echo_mult")) > 0.f)
	{
		EchoIn = Config.EchoWaveDelay;
		EchoDir = Dir;
	}
	Emit(EBSSevereEvent::UltimateWave, FString(), Ground, Config.UltDistance, Config.UltHalfAngleDeg);
	Events.Last().Dir = Dir;
	Shake(FBSSevereConstants::UltimateShake);
}

void FBSSevereKit::ReleaseCrownEcho()
{
	EchoIn = -1.f;
	PyresRemaining = 0;
	CrownScale = Stat(TEXT("couronne_echo_mult"));
	if (CrownScale <= 0.f || Body.IsDead())
	{
		CrownScale = 1.f;
		return;
	}
	bCrownEchoWave = true;
	// La première vague repousse ses cibles : la seconde porte plus loin pour les rattraper
	const float Reach = Config.UltDistance * Config.EchoWaveReach;
	const FVector Ground = FloorPoint(Feet);
	Crescents.ReleaseCone(EchoDir, Reach, Config.UltHalfAngleDeg, Config.UltTravelTime, Ground);
	Sound(Config.Sounds.UltRelease, Feet);
	Emit(EBSSevereEvent::UltimateWave, TEXT("echo"), Ground, Reach, Config.UltHalfAngleDeg);
	Events.Last().Dir = EchoDir;
	Shake(FBSSevereConstants::EchoWaveShake);
}

void FBSSevereKit::PlantPyre(const FVector& Position)
{
	const FVector Center = FloorPoint(Position);
	for (const FPyre& P : Pyres)
	{
		if ((Center - P.Center).SizeSquared() < static_cast<double>(FMath::Square(Config.PyreRadius)))
		{
			return;
		}
	}
	FPyre P;
	P.Center = Center;
	P.Release = KitClock + Config.PyreDelay;
	Pyres.Add(P);
	--PyresRemaining;
	Emit(EBSSevereEvent::PyrePlanted, FString(), Center, Config.PyreRadius, Config.PyreDelay);
}

void FBSSevereKit::TickPyres()
{
	while (Pyres.Num() > 0 && KitClock >= Pyres[0].Release)
	{
		FPyre P = Pyres[0];
		Pyres.RemoveAt(0);
		Emit(EBSSevereEvent::Eruption, TEXT("pyre"), P.Center, Config.PyreRadius, 1.f);
		Sound(Config.Sounds.Plunge, P.Center);
		TArray<uint64> Enemies;
		World->QueryDisc(P.Center, Config.PyreRadius, Enemies);
		for (const uint64 Enemy : Enemies)
		{
			if (!P.Hits.Contains(Enemy) && ClearTo(P.Center + FVector(0, 0, FBSSevereConstants::TargetAimHeight), Enemy))
			{
				P.Hits.Add(Enemy);
				KitHit(Enemy, Config.UltDamage * Config.PyreDamageRatio, P.Center, TEXT("bûcher"));
			}
		}
	}
}

void FBSSevereKit::TickSevereCombos()
{
	TArray<FVector> Parked;
	for (FBSSevereCrescents::FFragment& F : Crescents.GetFragments())
	{
		if (F.Phase == FBSSevereCrescents::EPhase::Parked)
		{
			Parked.Add(F.Pos);
		}
		if (F.Phase != FBSSevereCrescents::EPhase::Returning)
		{
			F.bBurning = false;
		}
		else if (Config.bHasBurningReturn)
		{
			// Retour brûlant : entrer dans le Sceau lui prend une pulsation, puis le croissant brûle ce qu'il croise
			const double Radius = SealRadius();
			if (!F.bBurning && ZoneLeft > 0 && SevereFlatDistance(F.Pos, Zone) <= Radius && SevereFlatDistance(F.LastPos, Zone) > Radius)
			{
				F.bBurning = true;
				F.BurnHits.Reset();
				if (--ZoneLeft <= 0)
				{
					ClearSeal();
				}
				Cue(TEXT("burning_return"));
			}
			if (F.bBurning)
			{
				TArray<uint64> Swept;
				World->QuerySweep(F.LastPos, F.Pos, Config.BurningReturnHitRadius, Swept);
				for (const uint64 Enemy : Swept)
				{
					if (!F.BurnHits.Contains(Enemy))
					{
						F.BurnHits.Add(Enemy);
						KitHit(Enemy, Config.BurningReturnDamage, F.LastPos, TEXT("retour_brulant"));
					}
				}
			}
		}
		F.LastPos = F.Pos;
	}
	// Éclats enflammés : un éclat de l'Éventail qui frôle un croissant posé s'enflamme et explose encore une fois
	if (Config.bHasIgnitedShards && Parked.Num() > 0)
	{
		for (FBSKitBolt& Bolt : Bolts.Active())
		{
			if (Bolt.bIgnited || Bolt.Tag != TEXT("eventail"))
			{
				continue;
			}
			for (const FVector& Point : Parked)
			{
				if ((Bolt.Pos - Point).Size() <= Config.IgnitedShardsRadius)
				{
					Bolt.bIgnited = true;
					Bolt.bBlasted = false;
					Bolt.bPiercing = false;
					Bolt.Damage *= Config.IgnitedShardsDamageMult;
					Bolt.BlastDamage *= Config.IgnitedShardsDamageMult;
					Cue(TEXT("ignited_shards"));
					break;
				}
			}
		}
	}
	// Couronne scellée : la vague de l'ultime qui atteint le centre du Sceau le fait détoner, plus fort
	if (Config.bHasSealedCrown && ZoneLeft > 0)
	{
		const FBSSevereCrescents::FCone Cone = Crescents.ConeState();
		if (Cone.bActive)
		{
			const FVector ToZone(Zone.X - Cone.Origin.X, Zone.Y - Cone.Origin.Y, 0.0);
			const double Dist = ToZone.Size();
			const float Angle = Dist < 0.01 ? 0.f
				: FMath::Abs(FMath::UnwindDegrees(BSHitGeometry::YawFromDir(ToZone) - BSHitGeometry::YawFromDir(Cone.Direction)));
			if (Dist <= Cone.Reach && Angle <= Cone.HalfAngleDeg)
			{
				Detonate(Zone, true, false, Config.SealedCrownDetonationMult, TEXT("couronne_scellee"));
				Cue(TEXT("sealed_crown"));
			}
		}
	}
}

// --- Projectiles --------------------------------------------------------------------------------------------------

void FBSSevereKit::OnBoltHit(FBSKitBolt& Bolt, uint64 Enemy, const FVector& Origin)
{
	FVector EnemyFeet = Bolt.Pos;
	World->TargetFeet(Enemy, EnemyFeet);
	if (Bolt.bBlastOnContact && !Bolt.bBlasted && Bolt.Tag == TEXT("eventail"))
	{
		FanBlast(Bolt, EnemyFeet);
	}
	FBSKitHit Hit;
	Hit.ChainExtra = Bolt.bSkill ? Stats.GetOr(TEXT("skill_damage_mult"), 1.f) : 1.f;
	Hit.Damage = Bolt.Damage * Hit.ChainExtra;
	Hit.Knockback = Bolt.Knockback;
	Hit.From = Origin;
	Hit.Tag = Bolt.Tag;
	Hit.DamageType = SevereFire;
	Hit.bSkill = Bolt.bSkill;
	if (DealHit(Enemy, Hit).Final > 0)
	{
		if (Config.BraiseFromTags.Contains(Bolt.Tag))
		{
			AddBraise(Enemy);
		}
		Feel(Enemy, TEXT("projectile"), false);
		Sound(Config.Sounds.BoltImpact, EnemyFeet);
	}
	Emit(EBSSevereEvent::BoltHit, Bolt.Tag, EnemyFeet);
	Events.Last().Target = Enemy;
}

void FBSSevereKit::OnBoltEnd(FBSKitBolt& Bolt, const FVector& Position, uint64 Struck)
{
	if (Bolt.Tag == TEXT("eventail") && !Bolt.bBlasted)
	{
		FanBlast(Bolt, Position);
	}
}

void FBSSevereKit::FanBlast(FBSKitBolt& Bolt, const FVector& Position)
{
	Bolt.bBlasted = true;
	TArray<uint64> Enemies;
	World->QueryDisc(Position, Bolt.BlastRadius, Enemies);
	for (const uint64 Enemy : Enemies)
	{
		FBSKitHit Hit;
		Hit.Damage = Bolt.BlastDamage;
		Hit.From = Position;
		Hit.Tag = Bolt.bIgnited ? TEXT("eclat_enflamme") : TEXT("eventail_explosion");
		Hit.DamageType = SevereFire;
		Hit.bArea = true;
		DealHit(Enemy, Hit);
	}
	Emit(EBSSevereEvent::Eruption, TEXT("fan"), FloorPoint(Position), Bolt.BlastRadius, 0.6f);
}

// --- Braises (passif Braise royale) -------------------------------------------------------------------------------

int32 FBSSevereKit::BraiseCount(uint64 Enemy) const
{
	for (const FBraise& B : Braises)
	{
		if (B.Enemy == Enemy)
		{
			return B.Expiry > KitClock ? B.Count : 0;
		}
	}
	return 0;
}

void FBSSevereKit::AddBraise(uint64 Enemy)
{
	if (!Config.bHasBraise)
	{
		return;
	}
	FBraise Entry;
	Entry.Enemy = Enemy;
	Entry.Count = FMath::Min(BraiseCount(Enemy) + 1, Config.BraiseMaxStacks);
	Entry.Expiry = KitClock + Config.BraiseDuration;
	// Les braises éteintes sont oubliées au passage : la liste reste courte sur une longue partie
	const float Now = KitClock;
	Braises.RemoveAll([Enemy, Now](const FBraise& B) { return B.Enemy == Enemy || B.Expiry <= Now; });
	Braises.Add(Entry);
}

void FBSSevereKit::ConsumeBraises(const TArray<uint64>& Touched)
{
	if (!Config.bHasBraise)
	{
		return;
	}
	for (const uint64 Enemy : Touched)
	{
		const int32 Count = BraiseCount(Enemy);
		Braises.RemoveAll([Enemy](const FBraise& B) { return B.Enemy == Enemy; });
		if (Count > 0)
		{
			KitHit(Enemy, Config.BraiseDamagePerStack * static_cast<float>(Count), Zone, TEXT("braise_royale"));
			Feel(Enemy, TEXT("heavy"), false);
		}
	}
}

// --- Coups --------------------------------------------------------------------------------------------------------

FBSKitHitResult FBSSevereKit::DealHit(uint64 Target, const FBSKitHit& Hit)
{
	const bool bEmpowered = Body.IsEmpowered();
	const FBSKitHitResult R = World->ApplyHit(Target, Hit);
	if (R.Final > 0)
	{
		Gauge.GainHit(Hit.Tag);
		if (bEmpowered)
		{
			Body.SpendEmpowered();
		}
	}
	if (R.bInterrupted)
	{
		Gauge.Gain(FBSUltimateGauge::EEvent::Interrupt);
	}
	if (R.bKilled)
	{
		Gauge.Gain(FBSUltimateGauge::EEvent::Kill);
	}
	return R;
}

void FBSSevereKit::CreditItemHit(const FString& Tag, bool bKilled)
{
	if (Body.IsDead()) { return; }
	Gauge.GainHit(Tag);
	if (bKilled) { Gauge.Gain(FBSUltimateGauge::EEvent::Kill); }
}

int32 FBSSevereKit::KitHit(uint64 Target, float Damage, const FVector& Origin, const FString& Tag)
{
	FBSKitHit Hit;
	Hit.ChainExtra = Stats.GetOr(TEXT("skill_damage_mult"), 1.f);
	Hit.Damage = Damage * Hit.ChainExtra;
	Hit.Knockback = FBSSevereConstants::KitAreaKnockback;
	Hit.From = Origin;
	Hit.Tag = Tag;
	Hit.DamageType = SevereFire;
	Hit.bArea = true;
	Hit.bSkill = true;
	Hit.bCanCrit = true;
	return DealHit(Target, Hit).Final;
}

void FBSSevereKit::KitArea(const FVector& Center, float Radius, float Damage, const FString& Tag, TArray<uint64>& OutTouched)
{
	TArray<uint64> Enemies;
	World->QueryDisc(Center, Radius, Enemies);
	for (const uint64 Enemy : Enemies)
	{
		if (KitHit(Enemy, Damage, Center, Tag) > 0)
		{
			OutTouched.Add(Enemy);
		}
	}
}

// --- Coups reçus, mort --------------------------------------------------------------------------------------------

void FBSSevereKit::DescribeDuel(const FVector& /*From*/, const FVector& /*HeroPosition*/, FBSHeroDuelState& Out) const
{
	Out.bActing = bAttacking || StrikeTicksLeft > 0 || UltWindupTicks >= 0 || AirCastLeft > 0;
	Out.bSoloInvulnerable = IsInvulnerable();
	Out.bDodging = StrikeTicksLeft > 0 || UltWindupTicks >= 0;
	Body.DescribeDuel(Out);
	Out.bDashStrike = StrikeTicksLeft > 0;
	Out.UltWindupS = Config.UltWindup;
	Out.UltInvulnS = Config.UltInvulnerability;
	Out.UltElapsedTicks = UltWindupTicks >= 0 ? FMath::Max(FMath::RoundToInt(Config.UltWindup * 60.f) - UltWindupTicks, 0) : -1;
	Out.IncomingMult = Stats.GetOr(TEXT("damage_taken_mult"), 1.f);
}

FBSHeroHurtResult FBSSevereKit::ReceiveHit(const FBSHeroIncomingHit& Hit)
{
	FBSHeroHitContext Ctx;
	Ctx.bAttacking = bAttacking;
	Ctx.bKitDodging = IsDashStrikeGuarded();
	Ctx.bKitInvulnerable = Ctx.bKitDodging || UltWindupTicks >= 0;
	Ctx.IncomingMult = Stats.GetOr(TEXT("damage_taken_mult"), 1.f);
	const FBSHeroHurtResult R = Body.ReceiveHit(Hit, Ctx);
	if (R.Damage > 0.f && !Hit.bDuel)
	{
		Gauge.TakeDamage(R.Damage);
	}
	if (R.bStaggered)
	{
		CancelAttack();
		MovesCancel();
	}
	if (R.bDied)
	{
		Die();
	}
	return R;
}

void FBSSevereKit::StandDown()
{
	MovesCancel();
	ClearComboFlags();
	CancelAttack();
	Body.Reflex.ForgetPress();
	StrikeTicksLeft = 0;
	AirCastLeft = 0;
	bHasAirTarget = false;
	EchoIn = -1.f;
	Body.DashBuffer.Consume();
	Body.JumpBuffer.Consume();
	// Éclats, bûchers, Couronne et Sceau déjà partis ne touchent plus personne ; les croissants reviennent en orbite
	for (const FBSKitBolt& B : Bolts.Active())
	{
		Emit(EBSSevereEvent::Fizzle, FString(), B.Pos);
	}
	Crescents.Recall();
	ClearFires();
	Emit(EBSSevereEvent::StandDown);
	if (UltWindupTicks >= 0)
	{
		UltWindupTicks = -1;
		Emit(EBSSevereEvent::UltimateCancel);
	}
}

void FBSSevereKit::Die()
{
	MovesCancel();
	ClearComboFlags();
	AirCastLeft = 0;
	bHasAirTarget = false;
	PlungeRecover = 0;
	CancelAttack();
	StrikeTicksLeft = 0;
	ResetKit();
	UltWindupTicks = -1;
	Emit(EBSSevereEvent::Died, FString(), Feet);
}

void FBSSevereKit::ResetKit()
{
	Crescents.Reset();
	ClearFires();
}

void FBSSevereKit::ClearFires()
{
	Bolts.Clear();
	EchoIn = -1.f;
	CrownScale = 1.f;
	bCrownEchoWave = false;
	Pyres.Reset();
	PyresRemaining = 0;
	Braises.Reset();
	ZoneLeft = 0;
	ClearSeal();
}

void FBSSevereKit::PlaceAt(const FVector& NewFeet, float YawDeg)
{
	Feet = NewFeet;
	BodyYaw = YawDeg;
	Crescents.SetBody(Feet, BodyYaw);
	Crescents.SnapToOrbit();
}

void FBSSevereKit::Respawn(float InvulnerabilitySeconds, float HealthRatio)
{
	Body.Revive(InvulnerabilitySeconds, HealthRatio);
	MovesCancel();
	ClearComboFlags();
	CancelAttack();
	Runner.CloseCombo();
	StrikeTicksLeft = 0;
	AirCastLeft = 0;
	bAirCastUsed = false;
	bHasAirTarget = false;
	PlungeRecover = 0;
	TicksSinceDash = 999;
	UltWindupTicks = -1;
	CurrentStep = 0;
	bWasGrounded = true;
	ResetKit();
}
