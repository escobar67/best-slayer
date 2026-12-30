#include "Hero/Demain9/BSDemain9Kit.h"

#include "Combat/BSCombatMath.h"
#include "Combat/BSHitGeometry.h"

// Demain-9 en logique pure : portage fidèle du jeu Godot (voir l'en-tête pour les fichiers sources et la machine d'états).
// Chaque fonction cite la fonction Godot qu'elle reprend ; l'ordre du tick est celui de `hero_tick.gd > step`.

namespace
{
	const double D9KitDt = 1.0 / 60.0;

	FVector D9FlatOf(const FVector& V)
	{
		return FVector(V.X, V.Y, 0.0);
	}

	double D9Dist2D(const FVector& A, const FVector& B)
	{
		const double DX = A.X - B.X;
		const double DY = A.Y - B.Y;
		return FMath::Sqrt(static_cast<float>(DX * DX + DY * DY));
	}

	/** Point de [A ; B] le plus proche de P, à plat (`Geometry2D.get_closest_point_to_segment`). */
	FVector D9ClosestOnSegment2D(const FVector& P, const FVector& A, const FVector& B)
	{
		const FVector AB = D9FlatOf(B - A);
		const double L2 = AB.SizeSquared();
		if (L2 < 1e-12)
		{
			return D9FlatOf(A);
		}
		const double T = FMath::Clamp(FVector::DotProduct(D9FlatOf(P - A), AB) / L2, 0.0, 1.0);
		return D9FlatOf(A) + AB * T;
	}

	/** Distance à plat entre deux segments (`Geometry2D.get_closest_points_between_segments`). */
	double D9SegmentDistance2D(const FVector& A, const FVector& B, const FVector& C, const FVector& D)
	{
		// Segments qui se croisent : distance nulle
		const FVector R = D9FlatOf(B - A);
		const FVector S = D9FlatOf(D - C);
		const double Den = R.X * S.Y - R.Y * S.X;
		if (FMath::Abs(Den) > 1e-12)
		{
			const FVector AC = D9FlatOf(C - A);
			const double T = (AC.X * S.Y - AC.Y * S.X) / Den;
			const double U = (AC.X * R.Y - AC.Y * R.X) / Den;
			if (T >= 0.0 && T <= 1.0 && U >= 0.0 && U <= 1.0)
			{
				return 0.0;
			}
		}
		double Best = D9Dist2D(C, D9ClosestOnSegment2D(C, A, B));
		Best = FMath::Min(Best, D9Dist2D(D, D9ClosestOnSegment2D(D, A, B)));
		Best = FMath::Min(Best, D9Dist2D(A, D9ClosestOnSegment2D(A, C, D)));
		Best = FMath::Min(Best, D9Dist2D(B, D9ClosestOnSegment2D(B, C, D)));
		return Best;
	}

	float D9LerpRange(float Min, float Max, float Ratio)
	{
		const float T = FMath::Clamp(Ratio, 0.f, 1.f);
		return Min + (Max - Min) * T;
	}

	bool D9IsReturnTag(const FString& Tag)
	{
		return Tag == TEXT("retour") || Tag == TEXT("retour_marque");
	}
}

// --- Règles pures -------------------------------------------------------------------------------------------------

float FBSDemain9Kit::ChargeRatioFor(int32 Ticks, int32 MinTicks, int32 FullTicks)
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

float FBSDemain9Kit::DiveDamageFor(float Base, float PerBounce, int32 Bounces)
{
	return Base + PerBounce * static_cast<float>(FMath::Max(Bounces, 0));
}

int32 FBSDemain9Kit::CooldownTicks(double Seconds)
{
	return FMath::Max(0, FMath::CeilToInt(static_cast<float>(Seconds * 60.0 - TickEpsilon)));
}

// --- Montage ------------------------------------------------------------------------------------------------------

void FBSDemain9Kit::Configure(const FBSDemain9Config& InConfig)
{
	Config = InConfig;
	Body.Configure(Config.Body);
	Runner.ComboWindowTicks = Config.ComboWindowTicks;
	Gauge.Configure(Config.UltChargeMax, Config.UltGainHit, Config.UltGainKill, 0.f, Config.UltGainInterrupt,
		Config.UltGainPer5DamageTaken, Config.UltTags);
	// `heroes/demain_9.json > stats.crit_chance` remplace la base du catalogue (`stat_block.gd > set_base`)
	if (FBSStatValue* Crit = Stats.Find(TEXT("crit_chance")))
	{
		Crit->Def.Base = Config.CritChanceBase;
	}
	// `player.gd > _build_stat_block` : PV max et armure de la fiche remplacent aussi la base du catalogue
	if (FBSStatValue* MaxHp = Stats.Find(TEXT("max_health")))
	{
		MaxHp->Def.Base = Config.Body.MaxHealth;
	}
	if (FBSStatValue* Armor = Stats.Find(TEXT("armor")))
	{
		Armor->Def.Base = Config.Body.Armor;
	}
	ResetState();
}

bool FBSDemain9Kit::RemoveSpecial(const FString& Name)
{
	for (int32 I = Specials.Num() - 1; I >= 0; --I)
	{
		if (Specials[I] == Name)
		{
			Specials.RemoveAt(I);
			return true;
		}
	}
	return false;
}

void FBSDemain9Kit::RefreshStats()
{
	Body.SetArmor(Stat(TEXT("armor"), Config.Body.Armor));
	Body.SetKnockbackResist(Stat(TEXT("knockback_resist"), Config.Body.KnockbackResist));
	const float OldMax = Body.GetMaxHealth();
	const float NewMax = Stat(TEXT("max_health"), Config.Body.MaxHealth);
	if (FMath::Abs(NewMax - OldMax) > 1e-3f)
	{
		Body.SetMaxHealth(NewMax, false);
		if (NewMax > OldMax && !Body.IsDead())
		{
			Body.Heal(NewMax - OldMax); // F5 : les PV actuels suivent la hausse du maximum
		}
	}
}

int32 FBSDemain9Kit::SpecialCount(const FString& Name) const
{
	int32 N = 0;
	for (const FString& S : Specials)
	{
		if (S == Name)
		{
			++N;
		}
	}
	return N;
}

void FBSDemain9Kit::Reset()
{
	if (!bTicking)
	{
		Events.Reset();
	}
	StopEverything();
	const TArray<FBSDemain9EventData> Stopped = Events;
	RefreshStats();
	Body.Reset();
	ResetState();
	Events = Stopped;
}

void FBSDemain9Kit::Respawn(float InvulnerabilitySeconds, float HealthRatio)
{
	Reset();
	const float Ratio = FMath::Clamp(HealthRatio, 0.01f, 1.f);
	if (Ratio < 1.f)
	{
		// Body n'expose pas de PV directs : on baisse le maximum un instant, puis on le rend sans soigner
		const float Full = Body.GetMaxHealth();
		Body.SetMaxHealth(Full * Ratio, false);
		Body.SetMaxHealth(Full, false);
	}
	Body.GrantIframes(FMath::Max(0, FMath::RoundToInt(InvulnerabilitySeconds * 60.f)));
}

void FBSDemain9Kit::StopEverything()
{
	CancelAttack();
	if (Body.IsDashing())
	{
		const FVector D = Body.GetDash().Direction;
		Body.GetDash().Stop();
		Emit(EBSDemain9Event::DashEnd).Dir = D;
	}
	const bool bHadEchoes = !Echoes.IsEmpty() || !UltEchoes.IsEmpty();
	CancelMoves(true);
	if (bHadEchoes)
	{
		Emit(EBSDemain9Event::EchoesCleared);
	}
	StrikeTicksLeft = 0;
	PlungeRecover = 0;
	if (ReturnLeft > 0.0)
	{
		ReturnLeft = 0.0;
		ClearAnchor();
	}
	bAnchorHeld = false;
	bAnchoredChain = false;
	while (!Marks.IsEmpty())
	{
		ClearMark(Marks.Num() - 1, false);
	}
	if (IsCasting())
	{
		Emit(EBSDemain9Event::UltimateCancel);
	}
	UltWindupTicks = -1;
	bUltReturn = false;
	UltTargets.Reset();
	UltEchoes.Reset();
	ZeroPointEchoes = 0;
	ZeroPointPool = 0.f;
}

void FBSDemain9Kit::ResetState()
{
	Runner.Cancel(false);
	Events.Reset();
	Hits.Reset();
	Move = FBSDemain9Move();
	Feedback = FBSDemain9Feedback();
	ComboStepIndex = 0;
	bAttacking = false;
	bAttackBuffered = false;
	bComboHitLive = false;
	bPauseReady = false;
	bPauseVariant = false;
	bSwingCutDone = false;
	SwingHits.Reset();
	SwingOrbs.Reset();
	Special = ESpecial::None;
	TicksSinceDash = 999;
	StrikeTicksLeft = 0;
	StrikeRecover = 0;
	bStrikeConnected = false;
	PlungeRecover = 0;
	IdleTicks = 999;
	HoldTicks = 0;
	bHoldEligible = false;
	bCharging = false;
	ChargeTicks = 0;
	bEchoOnStrikeEnd = false;
	Echoes.Reset();
	bDiving = false;
	DiveTicks = 0;
	DiveBounceCount = 0;
	DiveHits.Reset();
	bAnchoredChain = false;
	Marks.Reset();
	ReturnLeft = 0.0;
	bAnchorHeld = false;
	HeelReadyAt = 0.0;
	ReserveReadyAt = 0.0;
	HealReserveValue = HealCapacityNow();
	UltWindupTicks = -1;
	PostUltIframes = 0;
	bUltReturn = false;
	UltTargets.Reset();
	UltEchoes.Reset();
	ZeroPointEchoes = 0;
	ZeroPointPool = 0.f;
	bAbandonAsked = false;
	bStandDownAsked = false;
}

// --- Outils -------------------------------------------------------------------------------------------------------

FBSDemain9EventData& FBSDemain9Kit::Emit(EBSDemain9Event Type)
{
	FBSDemain9EventData& E = Events.AddDefaulted_GetRef();
	E.Type = Type;
	E.From = Pos;
	E.Dir = AttackDirection;
	return E;
}

void FBSDemain9Kit::EmitCue(EBSDemain9Cue Cue)
{
	Emit(EBSDemain9Event::Cue).Cue = Cue;
}

FVector FBSDemain9Kit::AimForward(const FBSDemain9Input& In) const
{
	return BSHitGeometry::DirFromYaw(In.AimYawDeg);
}

FBSKitHitResult FBSDemain9Kit::Land(IBSHeroWorld& World, uint64 Id, FBSKitHit Hit)
{
	const FBSKitHitResult R = World.ApplyHit(Id, Hit);
	if (R.Final <= 0)
	{
		return R;
	}
	FBSDemain9HitRecord& Rec = Hits.AddDefaulted_GetRef();
	Rec.Target = Id;
	Rec.Tag = Hit.Tag;
	Rec.DamageType = Hit.DamageType;
	Rec.Final = R.Final;
	Rec.bCrit = R.bCrit;
	Rec.bKilled = R.bKilled;
	Rec.bArea = Hit.bArea;
	Rec.bEmpowered = Body.IsEmpowered();
	Rec.Blow = Hit.Blow;
	Rec.From = Hit.From;
	// `hero_ultimate.gd > on_hit_landed` : jauge (sauf coups de l'ultime) ; `hero_progress.gd` : kill et Temps volé
	Gauge.GainHit(Hit.Tag);
	if (R.bKilled)
	{
		Gauge.Gain(FBSUltimateGauge::EEvent::Kill);
	}
	if (Body.IsEmpowered())
	{
		Body.SpendEmpowered();
	}
	RunnerHeal(Hit, R, Id, World);
	return R;
}

void FBSDemain9Kit::CreditItemHit(const FBSKitHit& Hit, const FBSKitHitResult& Result, uint64 Target, IBSHeroWorld& World)
{
	if (Body.IsDead()) { return; }
	Gauge.GainHit(Hit.Tag);
	if (Result.bKilled) { Gauge.Gain(FBSUltimateGauge::EEvent::Kill); }
	RunnerHeal(Hit, Result, Target, World);
}

void FBSDemain9Kit::NotifyInterrupted()
{
	if (!Body.IsDead())
	{
		Gauge.Gain(FBSUltimateGauge::EEvent::Interrupt);
	}
}

// --- Tick (`hero_tick.gd > step`) ---------------------------------------------------------------------------------

void FBSDemain9Kit::Tick(const FBSDemain9Input& In, IBSHeroWorld& World)
{
	bTicking = true;
	TickState(In, World);
	if (Gauge.ConsumeFilledSignal())
	{
		Emit(EBSDemain9Event::UltimateReady);
	}
	bTicking = false;
}

void FBSDemain9Kit::TickState(const FBSDemain9Input& In, IBSHeroWorld& World)
{
	Events.Reset();
	Hits.Reset();
	Feedback = FBSDemain9Feedback();
	Move = FBSDemain9Move();
	Pos = In.Position;
	AimPitch = In.AimPitchDeg;
	RefreshStats();
	FVector V = In.Velocity;

	if (bStandDownAsked)
	{
		bStandDownAsked = false;
		if (!Body.IsDead())
		{
			StopEverything();
			Body.Reflex.ForgetPress();
			Body.DashBuffer.Consume();
			Body.JumpBuffer.Consume();
		}
	}
	// Fin du tick Godot précédent (après move_and_slide) : arrivée au sol du Piqué, contact au sol
	if (bDiving && In.bGrounded)
	{
		DiveLand();
		V.X = 0.0;
		V.Y = 0.0;
	}
	if (In.bGrounded)
	{
		OnFloor();
	}

	bool bOverrideZ = false;
	V = Body.BeginTick(V, In.bGrounded, bOverrideZ);
	Move.Velocity = V;
	Move.bOverrideZ = bOverrideZ;

	if (Body.IsDead())
	{
		Move.Velocity = Body.Steer(Move.Velocity, FVector(0, 0, 0), 0.f, In.bGrounded);
		return;
	}

	if (bAbandonAsked)
	{
		bAbandonAsked = false; // ici et pas à la demande : les événements d'avant le tick seraient effacés
		CancelCharge();
	}
	KitTick(World);
	Body.Reflex.BeginTick(Body.IsStaggered() || bDiving || PlungeRecover > 0 || StrikeTicksLeft > 0 || StrikeRecover > 0, In.bGrounded);
	PlungeRecover = FMath::Max(PlungeRecover - 1, 0);
	PostUltIframes = FMath::Max(PostUltIframes - 1, 0);
	if (!Body.IsDashing())
	{
		TicksSinceDash = FMath::Min(TicksSinceDash + 1, 1000);
	}
	if (UltWindupTicks >= 0)
	{
		--UltWindupTicks;
		if (UltWindupTicks < 0)
		{
			ReleaseUltimate(In, World);
		}
	}
	if (!IsCasting())
	{
		TickInput(In);
	}
	TickEchoes(World);

	Body.OfferMoves(In.bDashPressed, In.bJumpPressed);
	const bool bDashPressed = Body.DashBuffer.IsPending();
	const bool bJumpPressed = Body.JumpBuffer.IsPending();
	if (In.bAttackPressed && bAttacking && Special == ESpecial::None && Body.Reflex.ClickInSwing())
	{
		bAttackBuffered = true; // clic juste : gardé jusqu'à la fin du coup, même long
		Body.Reflex.ForgetPress();
	}
	else if (Body.Reflex.Take(EBSHeroAction::Attack, In.bAttackPressed, AttackAnswer(In)))
	{
		RequestAttack(In, World);
	}
	const bool bHeldUp = Body.IsStaggered() || IsCasting();
	if (Body.Reflex.Take(EBSHeroAction::Skill, In.bSkillPressed, bHeldUp ? EBSPressAnswer::Wait
		: ReturnLeft > 0.0 ? EBSPressAnswer::Now : Body.Reflex.Within(Body.SkillTicks())))
	{
		UseSkill(In, World);
	}
	if (Body.Reflex.Take(EBSHeroAction::Ultimate, In.bUltimatePressed, !Gauge.IsFull() ? EBSPressAnswer::Never
		: bHeldUp || Body.IsDashing() || StrikeTicksLeft > 0 ? EBSPressAnswer::Wait : EBSPressAnswer::Now))
	{
		UseUltimate(In);
	}
	RunActions(In, World, bDashPressed, bJumpPressed);
	Body.SettleMoves(In.bDashPressed, In.bJumpPressed);
	UpdateFacing(In);
}

void FBSDemain9Kit::RunActions(const FBSDemain9Input& In, IBSHeroWorld& World, bool bDashPressed, bool bJumpPressed)
{
	if (StrikeTicksLeft > 0 && Special == ESpecial::Charge && bDashPressed && DashReady(In.bGrounded))
	{
		// Le dash annule la ruée de l'Élan (audit 2026-12-04, point 56)
		StrikeTicksLeft = 0;
		CancelAttack();
		StartDash(In);
	}
	else if (StrikeTicksLeft > 0)
	{
		ProcessStrike(In, World);
	}
	else if (Body.IsDashing())
	{
		if (bJumpPressed && CanJump(In.bGrounded))
		{
			EndDash(); // saut pendant le dash : le dash s'arrête, l'élan horizontal est gardé
			Body.JumpBuffer.Consume();
			DoJump();
		}
		else
		{
			ProcessDash();
		}
	}
	else
	{
		ProcessSwing(In, World);
		ProcessStrikeRecover(In);
		ProcessMovement(In, bJumpPressed);
		if (bDiving)
		{
			TickDive(World);
		}
		if (bDashPressed && DashReady(In.bGrounded))
		{
			CancelAttack(); // dash-cancel : le combo en cours est gardé
			StartDash(In);
		}
	}
}

void FBSDemain9Kit::UpdateFacing(const FBSDemain9Input& In)
{
	// `hero_tick.gd > update_body_rotation` (sans le lissage, fait par le personnage)
	FVector Look = D9FlatOf(In.MoveDir);
	if (bCharging)
	{
		Look = AimForward(In);
	}
	else if (bDiving)
	{
		Look = DiveDir;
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
		FacingDir = Look.GetSafeNormal2D();
	}
}

bool FBSDemain9Kit::IsInvulnerable() const
{
	return Body.IsInvulnerable() || IsDashStrikeGuarded() || UltWindupTicks >= 0
		|| PostUltIframes > 0;
}

bool FBSDemain9Kit::IsDashStrikeGuarded() const
{
	return Special == ESpecial::Dash && Body.Reflex.GuardsDashStrike(StrikeTicksLeft, Config.DashAttackStrikeTicks, Body.ReadThisDash());
}

bool FBSDemain9Kit::IsFinisher() const
{
	return Special == ESpecial::None && ComboStepIndex == Config.ComboSize() - 1;
}

int32 FBSDemain9Kit::NextStepPreview() const
{
	const int32 N = Config.ComboSize();
	if (bPauseReady && PauseFinisherReady())
	{
		return N - 1;
	}
	if (N > 0 && ComboStepIndex >= 0 && (bAttacking || Runner.ComboWindowLeft > 0))
	{
		return (ComboStepIndex + 1) % N;
	}
	return 0;
}

float FBSDemain9Kit::ChargeRatio() const
{
	return bCharging ? ChargeRatioFor(ChargeTicks, Config.ChargeMinTicks, Config.ChargeFullTicks) : -1.f;
}

bool FBSDemain9Kit::AnchorPoint(FVector& Out) const
{
	if (ReturnLeft <= 0.0)
	{
		return false;
	}
	Out = Anchor;
	return true;
}

float FBSDemain9Kit::AnchorDuration() const
{
	return Config.ReturnTime * Stat(TEXT("anchor_time_mult"), 1.f);
}

float FBSDemain9Kit::AnchorRatio() const
{
	const float D = AnchorDuration();
	return ReturnLeft > 0.0 && D > 0.f ? FMath::Clamp(static_cast<float>(ReturnLeft) / D, 0.f, 1.f) : -1.f;
}

bool FBSDemain9Kit::IsEchoRipe() const
{
	const float Left = AnchorRatio();
	return Config.SweetFrom > 0.f && Left >= 0.f && Left <= 1.f - Config.SweetFrom;
}

bool FBSDemain9Kit::IsMarked(uint64 Id) const
{
	for (const FMark& M : Marks)
	{
		if (M.Id == Id)
		{
			return M.Until >= ClockS;
		}
	}
	return false;
}

float FBSDemain9Kit::HealCapacityNow() const
{
	const float Level = Stat(TEXT("return_reserve"), 0.f);
	const float Bonus = FMath::Max(Level - 1.f, 0.f) * Config.ReserveBonusPerLevel;
	return Config.HealCapacity * (1.f + Bonus);
}

// --- Coups reçus (`hero_hurt.gd > on_damage`) ----------------------------------------------------------------------

void FBSDemain9Kit::DescribeDuel(const FVector& /*From*/, const FVector& /*HeroPosition*/, FBSHeroDuelState& Out) const
{
	Out.bActing = bAttacking || StrikeTicksLeft > 0 || UltWindupTicks >= 0 || bDiving;
	Out.bSoloInvulnerable = IsInvulnerable() || PostUltIframes > 0;
	Out.bDodging = (StrikeTicksLeft > 0 && Special == ESpecial::Dash) || UltWindupTicks >= 0 || PostUltIframes > 0;
	Body.DescribeDuel(Out);
	Out.bDashStrike = StrikeTicksLeft > 0 && Special == ESpecial::Dash;
	Out.UltWindupS = Config.UltWindup;
	Out.UltInvulnS = Config.UltInvulnerability;
	Out.UltElapsedTicks = UltWindupTicks >= 0 ? FMath::Max(FMath::RoundToInt(Config.UltWindup * 60.f) - UltWindupTicks, 0) : -1;
	Out.IncomingMult = Stat(TEXT("damage_taken_mult"), 1.f);
}

FBSHeroHurtResult FBSDemain9Kit::ReceiveHit(const FBSHeroIncomingHit& Hit)
{
	if (!bTicking)
	{
		Events.Reset();
	}
	FBSHeroHitContext Ctx;
	Ctx.IncomingMult = Stat(TEXT("damage_taken_mult"), 1.f);
	Ctx.bAttacking = bAttacking && Config.bSuperArmor;
	// Percée (ruée du dash) et préparation de l'ultime : invulnérables ; la ruée de l'Élan reste vulnérable
	Ctx.bKitDodging = IsDashStrikeGuarded();
	Ctx.bKitInvulnerable = Ctx.bKitDodging || UltWindupTicks >= 0 || PostUltIframes > 0;
	const FBSHeroHurtResult R = Body.ReceiveHit(Hit, Ctx);
	if (R.Taken > 0 && !Hit.bDuel)
	{
		Gauge.TakeDamage(static_cast<float>(R.Taken));
	}
	if (R.bDied)
	{
		// `hero_life.gd > die` : ruée coupée, kit remis à zéro (ancre, marques, ultime) ; la jauge est gardée
		StopEverything();
	}
	else if (R.bStaggered)
	{
		// GDD Contrôleur (« Étourdi : aucune action, décélération ») : la ruée de l'Élan s'arrête. Godot la laisse finir.
		StrikeTicksLeft = 0;
		CancelAttack();
		CancelMoves(false);
	}
	if (R.bCancelledDash)
	{
		Emit(EBSDemain9Event::DashEnd).Dir = Body.GetDash().Direction;
	}
	return R;
}

// --- Combo « Contretemps » (`hero_attack.gd`) ----------------------------------------------------------------------

EBSPressAnswer FBSDemain9Kit::AttackAnswer(const FBSDemain9Input& In) const
{
	if (Body.IsDead() || bCharging)
	{
		return EBSPressAnswer::Never;
	}
	if (Body.IsStaggered() || PlungeRecover > 0 || IsCasting() || bDiving)
	{
		return EBSPressAnswer::Wait;
	}
	if (!bAttacking || Body.IsDashing())
	{
		return EBSPressAnswer::Now;
	}
	if (Special != ESpecial::None)
	{
		return StrikeTicksLeft <= 0 && StrikeRecover <= 1 ? EBSPressAnswer::Now : EBSPressAnswer::Wait;
	}
	const bool bDiveNow = !In.bGrounded && !Body.Reflex.IsThrownUp() && Body.TicksSinceFloor() >= DiveAirborneTicks && Runner.Phase == FBSAttackRunner::EPhase::Recovery;
	return bDiveNow || Runner.TicksLeft() <= 1 ? EBSPressAnswer::Now : EBSPressAnswer::Wait;
}

void FBSDemain9Kit::RequestAttack(const FBSDemain9Input& In, IBSHeroWorld& World)
{
	if (Body.IsDead() || Body.IsStaggered() || PlungeRecover > 0 || IsCasting())
	{
		return;
	}
	if (bCharging || bDiving)
	{
		return;
	}
	// Percée : pendant le dash, ou juste après (fenêtre courte) hors attaque
	if (Body.IsDashing() || (TicksSinceDash <= Config.DashAttackWindowTicks && !bAttacking))
	{
		StartDashAttack(In);
		return;
	}
	// En l'air depuis 4 ticks : Piqué (aussi depuis la récupération d'un coup)
	const bool bAttackDone = !bAttacking || (Special == ESpecial::None && Runner.Phase == FBSAttackRunner::EPhase::Recovery);
	if (!In.bGrounded && !Body.Reflex.IsThrownUp() && Body.TicksSinceFloor() >= DiveAirborneTicks && bAttackDone)
	{
		if (CanDive(In.bGrounded))
		{
			StartDive(In);
		}
		return;
	}
	if (bAttacking)
	{
		// Mémoire de clic (F7) : seulement dans les derniers ticks d'un coup, toute la ruée pour une ruée
		if (Special != ESpecial::None || Runner.TicksLeft() <= Body.GetConfig().InputBufferTicks())
		{
			bAttackBuffered = true;
		}
		return;
	}
	(void)World;
	StartSwing(In);
}

bool FBSDemain9Kit::PauseFinisherReady() const
{
	if (!Config.bHasPause || bAttacking || ComboStepIndex != Config.ComboSize() - 2 || Runner.ComboWindowLeft > 0)
	{
		return false;
	}
	return IdleTicks >= Config.PauseMinTicks && IdleTicks <= Config.PauseMaxTicks;
}

void FBSDemain9Kit::StartSwing(const FBSDemain9Input& In)
{
	bAttackBuffered = false;
	const int32 N = Config.ComboSize();
	bPauseVariant = false;
	if (bPauseReady && PauseFinisherReady())
	{
		// Clic, clic, pause, clic : Talon à retardement
		ComboStepIndex = N - 1;
		bPauseVariant = true;
	}
	else if (Runner.ComboWindowLeft > 0)
	{
		ComboStepIndex = (ComboStepIndex + 1) % N;
	}
	else
	{
		ComboStepIndex = 0;
	}
	Runner.CloseCombo();
	bAttacking = true;
	bComboHitLive = true;
	bPauseReady = false;
	const bool bFinisher = IsFinisher();
	Runner.Start(BSCombatMath::ScaledPhases(bFinisher ? Config.FinisherPhases : Config.Phases, Stat(TEXT("attack_speed_mult"), 1.f)));
	AttackDirection = BSHitGeometry::DirFromYaw(In.bHasSwingYaw ? In.SwingYawDeg : In.AimYawDeg);
	FacingDir = AttackDirection;
	Move.Velocity += AttackDirection * (bFinisher ? FinisherStepForward : StepForward);
	Body.Reflex.SwingStarted(bFinisher);
	Body.Reflex.PlanStep(bFinisher, Runner.Phases[1]);
	SwingHits.Reset();
	SwingOrbs.Reset();
	bSwingCutDone = false;
	FBSDemain9EventData& E = Emit(EBSDemain9Event::SwingStart);
	E.Step = ComboStepIndex;
	E.bFinisher = bFinisher;
	E.bPause = bPauseVariant;
}

void FBSDemain9Kit::ProcessSwing(const FBSDemain9Input& In, IBSHeroWorld& World)
{
	const FBSAttackRunner::EEvent Ev = Runner.Step();
	if (!bAttacking)
	{
		if (bAttackBuffered)
		{
			StartSwing(In);
		}
		return;
	}
	if (Ev == FBSAttackRunner::EEvent::Active)
	{
		if (Runner.ActiveIndex == 1)
		{
			Body.Reflex.SwingStruck();
		}
		DealHits(Runner.ActiveIndex, Runner.Phases[1], World);
	}
	else if (Ev == FBSAttackRunner::EEvent::Done)
	{
		bAttacking = false;
		Body.Reflex.SwingEnded();
		bPauseReady = Special == ESpecial::None && bComboHitLive && ComboStepIndex == Config.ComboSize() - 2 && In.bGrounded;
		Special = ESpecial::None;
		const bool bFinisher = IsFinisher();
		if (bFinisher)
		{
			Runner.CloseCombo();
		}
		FBSDemain9EventData& E = Emit(EBSDemain9Event::SwingEnd);
		E.Step = ComboStepIndex;
		E.bFinisher = bFinisher;
		if (bAttackBuffered)
		{
			if (In.bGrounded)
			{
				StartSwing(In);
			}
			else
			{
				bAttackBuffered = false;
				RequestAttack(In, World); // clic gardé puis saut : Piqué
			}
		}
	}
}

void FBSDemain9Kit::DealHits(int32 K, int32 N, IBSHeroWorld& World)
{
	const int32 StepIdx = FMath::Clamp(ComboStepIndex, 0, 2);
	const bool bFinisher = IsFinisher();
	const float HeroAngle = SwingHalfAngles[StepIdx];
	const float HeroRange = Config.Range * (ComboStepIndex == 1 ? Step2RangeFactor : 1.f);

	// Secteur balayé tick par tick (F4), à l'envers au coup 2, incliné vers le viseur
	const FVector2D Sec = FBSAttackRunner::Sector(K, N, HeroAngle, ComboStepIndex == 1);
	const FVector SecDir = BSHitGeometry::RotateYaw(AttackDirection, static_cast<float>((Sec.X + Sec.Y) * 0.5));
	const float SecHalf = static_cast<float>(FMath::Abs(Sec.Y - Sec.X) * 0.5) + 2.f;
	TArray<uint64> Targets;
	World.QueryWedgePitched(Pos, SecDir, HeroRange, SecHalf, AimPitch, Config.AimOriginHeight, Targets);
	{
		FBSDemain9EventData& E = Emit(EBSDemain9Event::SwingActive);
		E.Step = ComboStepIndex;
		E.ActiveIndex = K;
		E.ActiveCount = N;
		E.Dir = SecDir;
		E.Reach = HeroRange;
		E.HalfAngleDeg = SecHalf;
		E.PitchDeg = AimPitch;
		E.bFinisher = bFinisher;
	}
	if (K == 1)
	{
		TArray<uint64> Close;
		World.QueryDisc(Pos, CloseRange, Close);
		for (const uint64 Id : Close)
		{
			Targets.Add(Id);
		}
	}
	if (bPauseVariant && K == 1)
	{
		ScheduleHeelEcho(Pos, AttackDirection, HeroRange, HeroAngle, Config.ComboDamage[StepIdx] * Body.Reflex.Factor(), Config.ComboKnockback[StepIdx]);
	}

	int32 HitCount = 0;
	bool bAnyCrit = false;
	for (const uint64 Id : Targets)
	{
		if (SwingHits.Contains(Id))
		{
			continue;
		}
		SwingHits.Add(Id);
		FBSKitHit Hit;
		Hit.Damage = Config.ComboDamage[StepIdx] * Body.Reflex.Factor();
		Hit.Knockback = Config.ComboKnockback[StepIdx];
		Hit.From = Pos;
		Hit.Tag = bFinisher ? TEXT("finisher") : TEXT("combo");
		Hit.DamageType = TEXT("physique");
		Hit.bCanCrit = true;
		Hit.bCadenced = true;
		Hit.Blow = Body.Reflex.CurrentSwing();
		const FBSKitHitResult R = Land(World, Id, Hit);
		bAnyCrit = bAnyCrit || R.bCrit;
		if (R.Final <= 0)
		{
			continue;
		}
		OnMeleeHit(Id, bFinisher, World);
		Feedback.FrozenTargets.Add(Id);
		++HitCount;
	}
	if (HitCount > 0 && !bSwingCutDone)
	{
		// Augment « Mesure d'avance » : une seule réduction de recharge par coup
		bSwingCutDone = true;
		const float Cut = Stat(TEXT("kick_cooldown_cut"), 0.f);
		const float Left = Body.SkillCooldownLeft();
		if (FBSHeroBody::CooldownAfterCut(Left, Cut, Config.CooldownCutFloor) < Left)
		{
			Body.CutSkillCooldown(Cut, Config.CooldownCutFloor);
			EmitCue(EBSDemain9Cue::TempoCut);
		}
	}

	// Orbes ennemies renvoyées d'un coup d'épée
	int32 OrbCount = 0;
	TArray<uint64> Orbs;
	World.QueryProjectilesWedge(Pos, AttackDirection, Config.Range + 0.5f, FMath::Min(Config.HalfAngleDeg + 15.f, 89.f), Orbs);
	for (const uint64 Orb : Orbs)
	{
		if (SwingOrbs.Contains(Orb))
		{
			continue;
		}
		SwingOrbs.Add(Orb);
		if (World.ReflectProjectile(Orb, AttackDirection))
		{
			++OrbCount;
		}
	}
	if (OrbCount > 0)
	{
		Emit(EBSDemain9Event::OrbReflected).Count = OrbCount;
	}
	if (HitCount > 0)
	{
		FBSDemain9EventData& E = Emit(EBSDemain9Event::Impact);
		E.Step = ComboStepIndex;
		E.Count = HitCount;
		E.bFinisher = bFinisher;
		E.bCrit = bAnyCrit;
		E.Tag = bFinisher ? TEXT("finisher") : TEXT("combo");
	}
	if (HitCount > 0) { Body.Reflex.SwingTouched(Body.Reflex.CurrentSwing()); }
	if (HitCount + OrbCount > 0)
	{
		// Paliers de force de frappe : finisher > critique > coup
		if (bFinisher)
		{
			Feedback.Stop(Body.Reflex.IsTempered() ? Config.HitstopTemperMs : Config.HitstopFinisherMs);
			Feedback.Shake(Body.Reflex.IsTempered() ? Config.ShakeTemper : Config.ShakeFinisher);
			if (HitCount > 0) { Feedback.Kick(Config.KickFinisherM, AttackDirection); }
		}
		else if (bAnyCrit)
		{
			Feedback.Stop(Config.HitstopCritMs);
			Feedback.Shake(Config.ShakeCrit);
			if (HitCount > 0) { Feedback.Kick(Config.KickCritM, AttackDirection); }
		}
		else
		{
			Feedback.Stop(Config.HitstopHitMs);
			Feedback.Shake(Config.ShakeHit);
			if (HitCount > 0) { Feedback.Kick(Config.KickLightM, AttackDirection); }
		}
	}
}

void FBSDemain9Kit::CancelAttack()
{
	// `hero_attack.gd > cancel` : le combo est gardé s'il n'était pas fini
	const bool bWas = bAttacking;
	const bool bKeep = bAttacking && !IsFinisher() && Special == ESpecial::None;
	Body.Reflex.Interrupted(false);
	bPauseVariant = false;
	StrikeRecover = 0;
	Runner.Cancel(bKeep);
	bAttacking = false;
	Special = ESpecial::None;
	bAttackBuffered = false;
	if (bWas)
	{
		Emit(EBSDemain9Event::AttackCancelled);
	}
}

// --- Dash, percée, ruées (`hero_rush.gd`) --------------------------------------------------------------------------

bool FBSDemain9Kit::RunnerLocked() const
{
	return IsCasting() || (StrikeRecover > 0 && !bStrikeConnected);
}

bool FBSDemain9Kit::DashReady(bool bGrounded) const
{
	return Body.GetDash().CanStart(bGrounded, Body.IsStaggered()) && !RunnerLocked() && !Body.IsDead();
}

void FBSDemain9Kit::StartDash(const FBSDemain9Input& In)
{
	CancelMoves(false);
	ClearComboFlags();
	const FVector Wanted = D9FlatOf(In.MoveDir);
	const FVector Dir = Wanted.Size() > 0.1 ? Wanted.GetSafeNormal() : FacingDir;
	if (!Body.TryDash(Dir, In.bGrounded, Stat(TEXT("dash_cooldown_mult"), 1.f)))
	{
		return;
	}
	FBSDemain9EventData& E = Emit(EBSDemain9Event::DashStart);
	E.Dir = Body.GetDash().Direction;
	E.Ticks = Body.GetDash().DurationTicks;
}

void FBSDemain9Kit::ProcessDash()
{
	// `hero_rush.gd > process_dash` : vitesse imposée, à plat (sans arrêt au mur pour Demain-9)
	Move.Velocity = Body.DashVelocity() * Stat(TEXT("dash_speed_mult"), 1.f);
	Move.Velocity.Z = 0.0;
	Move.bOverrideZ = true;
	if (Body.TickDash(false))
	{
		EndDash();
	}
}

void FBSDemain9Kit::EndDash()
{
	Body.GetDash().Stop();
	TicksSinceDash = 0;
	const FVector D = Body.GetDash().Direction;
	const float Speed = Config.Body.MoveSpeed * Stat(TEXT("move_speed_mult"), 1.f);
	Move.Velocity.X = D.X * Speed;
	Move.Velocity.Y = D.Y * Speed;
	Emit(EBSDemain9Event::DashEnd).Dir = D;
}

void FBSDemain9Kit::StartDashAttack(const FBSDemain9Input& In)
{
	const FVector DashDir = Body.GetDash().Direction;
	const bool bFromDash = (Body.IsDashing() || TicksSinceDash < 999) && DashDir.Size() > 0.1;
	const FVector Dir = bFromDash ? DashDir : AimForward(In);
	if (Body.IsDashing())
	{
		Emit(EBSDemain9Event::DashEnd).Dir = DashDir; // la percée prend la suite : la traînée du dash se ferme
	}
	Body.GetDash().Stop();
	TicksSinceDash = 999; // une seule percée par dash
	const float Damage = Config.DashAttackDamage * Body.Reflex.RushYield();
	StartLunge(Dir, ESpecial::Dash, Damage, Config.DashAttackKnockback, Config.DashAttackStrikeTicks,
		Config.DashAttackStrikeSpeed, Config.DashAttackHitRadius, Config.DashAttackRecoverTicks + Body.Reflex.WeakRecover(), TEXT("dash_attack"));
}

void FBSDemain9Kit::StartLunge(const FVector& Dir, ESpecial Kind, float Damage, float Knockback, int32 StrikeTicks,
	float InStrikeSpeed, float HitRadius, int32 RecoverTicks, const FString& Tag)
{
	ClearComboFlags();
	bAttackBuffered = false;
	Special = Kind;
	StrikeDamage = Damage;
	StrikeKnockback = Knockback;
	StrikeSpeed = InStrikeSpeed;
	StrikeRadius = HitRadius;
	StrikeRecoverTicks = RecoverTicks;
	StrikeTag = Tag;
	StrikeFrom = Pos;
	bStrikeConnected = false;
	ComboStepIndex = -1;
	Runner.CloseCombo();
	bAttacking = true;
	AttackDirection = D9FlatOf(Dir).GetSafeNormal();
	FacingDir = AttackDirection;
	StrikeTicksLeft = StrikeTicks;
	StrikeRecover = 0;
	Body.Reflex.RushStarted();
	SwingHits.Reset();
	FBSDemain9EventData& E = Emit(EBSDemain9Event::LungeStart);
	E.bCharge = Kind == ESpecial::Charge;
	E.Ticks = StrikeTicks;
	E.Tag = Tag;
}

void FBSDemain9Kit::ProcessStrike(const FBSDemain9Input& In, IBSHeroWorld& World)
{
	--StrikeTicksLeft;
	Move.Velocity.X = AttackDirection.X * StrikeSpeed;
	Move.Velocity.Y = AttackDirection.Y * StrikeSpeed;
	if (!In.bGrounded)
	{
		Move.Velocity.Z = 0.0; // la percée ne tombe pas
		Move.bOverrideZ = true;
	}
	// Balayage entre la position actuelle et la suivante : rien ne passe entre deux ticks
	const FVector From = Pos + FVector(0, 0, ChestHeight);
	const FVector To = From + Move.Velocity * D9KitDt;
	TArray<uint64> Targets;
	World.QuerySweep(From, To, StrikeRadius, Targets);
	int32 HitCount = 0;
	bool bAnyCrit = false;
	for (const uint64 Id : Targets)
	{
		if (SwingHits.Contains(Id))
		{
			continue;
		}
		SwingHits.Add(Id);
		FBSKitHit Hit;
		Hit.Damage = StrikeDamage;
		Hit.Knockback = StrikeKnockback;
		Hit.From = Pos - AttackDirection;
		Hit.Tag = StrikeTag;
		Hit.Blow = Body.Reflex.RushBlow();
		Hit.bCanCrit = true;
		const FBSKitHitResult R = Land(World, Id, Hit);
		bAnyCrit = bAnyCrit || R.bCrit;
		if (R.Final <= 0)
		{
			continue;
		}
		if (Special == ESpecial::Dash)
		{
			OnDashHit(Id, World);
		}
		Feedback.FrozenTargets.Add(Id);
		++HitCount;
	}
	if (HitCount > 0)
	{
		// Paliers : critique > coup spécial lourd ; secousse et kick de finisher (percée et Élan)
		bStrikeConnected = true;
		FBSDemain9EventData& Hitting = Emit(EBSDemain9Event::Impact);
		Hitting.Count = HitCount;
		Hitting.bCrit = bAnyCrit;
		Hitting.bCharge = Special == ESpecial::Charge;
		Hitting.Tag = StrikeTag;
		Feedback.Stop(bAnyCrit ? Config.HitstopHeavyCritMs : Config.HitstopHeavyMs);
		Feedback.Shake(Config.ShakeFinisher);
		Feedback.Kick(Config.KickFinisherM, AttackDirection);
	}
	if (StrikeTicksLeft <= 0)
	{
		StrikeRecover = StrikeRecoverTicks;
		if (Special == ESpecial::Dash && !bStrikeConnected)
		{
			StrikeRecover = Config.DashAttackMissRecoverTicks; // percée ratée : punie
		}
		OnStrikeEnd(Special, StrikeFrom, Pos, StrikeDamage, StrikeKnockback);
		Move.Velocity.X = AttackDirection.X * Config.Body.MoveSpeed * LungeExitSpeedFactor;
		Move.Velocity.Y = AttackDirection.Y * Config.Body.MoveSpeed * LungeExitSpeedFactor;
		FBSDemain9EventData& E = Emit(EBSDemain9Event::LungeEnd);
		E.bCharge = Special == ESpecial::Charge;
		E.From = StrikeFrom;
		E.To = Pos;
		E.Count = bStrikeConnected ? 1 : 0;
		E.Ticks = StrikeRecover;
	}
}

void FBSDemain9Kit::ProcessStrikeRecover(const FBSDemain9Input& In)
{
	if (StrikeRecover <= 0)
	{
		return;
	}
	--StrikeRecover;
	if (StrikeRecover > 0 || Special == ESpecial::None)
	{
		return;
	}
	const ESpecial Kind = Special;
	bAttacking = false;
	Special = ESpecial::None;
	if (bStrikeConnected && Kind == ESpecial::Dash)
	{
		// Percée qui touche : le clic suivant est le coup 2
		ComboStepIndex = 0;
		Runner.Cancel(true);
		EmitCue(EBSDemain9Cue::DashFollowUp);
	}
	else if (bStrikeConnected)
	{
		// Élan qui touche : le clic suivant est le finisher
		ComboStepIndex = Config.ComboSize() - 2;
		Runner.Cancel(true);
		EmitCue(EBSDemain9Cue::ChargeFollowUp);
	}
	if (bAttackBuffered)
	{
		bAttackBuffered = false;
		StartSwing(In);
	}
}

void FBSDemain9Kit::RefundDashCooldown(float Fraction)
{
	// `player.gd > refund_dash_cooldown` : rend une part de la recharge totale
	FBSDashModel& D = Body.GetDash();
	const int32 Refund = FMath::RoundToInt(static_cast<float>(D.CooldownTicksFor(Stat(TEXT("dash_cooldown_mult"), 1.f))) * Fraction);
	D.CooldownTicksLeft = FMath::Max(0, D.CooldownTicksLeft - Refund);
}

// --- Charge de l'Élan, échos, Piqué (`hero_moves.gd`) --------------------------------------------------------------

void FBSDemain9Kit::TickInput(const FBSDemain9Input& In)
{
	IdleTicks = (bAttacking || bDiving) ? 0 : FMath::Min(IdleTicks + 1, 999);
	const bool bHeld = In.bAttackHeld;
	if (bCharging)
	{
		if (!CanKeepCharging())
		{
			CancelCharge();
		}
		else if (bHeld)
		{
			++ChargeTicks;
			const float Ratio = ChargeRatio();
			if (Ratio >= 0.f && !bChargeReadyShown)
			{
				bChargeReadyShown = true;
				Emit(EBSDemain9Event::ChargeReady);
			}
			if (Ratio >= 1.f && !bChargeFullShown)
			{
				bChargeFullShown = true;
				Emit(EBSDemain9Event::ChargeFull).Tag = Config.ChargeFullSound;
			}
		}
		else
		{
			ReleaseCharge(In);
		}
		return;
	}
	if (!bHeld)
	{
		HoldTicks = 0;
		bHoldEligible = false;
		return;
	}
	if (In.bAttackPressed)
	{
		HoldTicks = 0; // nouvel appui : le compte repart
		bHoldEligible = true;
	}
	// Un appui consommé par un coup spécial (Piqué, percée) ne devient jamais une charge
	if (Special != ESpecial::None || bDiving || Body.IsDashing() || !In.bGrounded)
	{
		bHoldEligible = false;
	}
	if (!bHoldEligible || !Config.bHasCharge)
	{
		return;
	}
	++HoldTicks;
	// La charge attend que le coup en cours ait frappé (jamais pendant sa préparation ni sa phase active)
	const bool bSwingBusy = Runner.Phase == FBSAttackRunner::EPhase::Windup || Runner.Phase == FBSAttackRunner::EPhase::Active;
	if (HoldTicks >= Config.ChargeHoldTicks && CanStartCharge(In.bGrounded) && !bSwingBusy)
	{
		StartCharge();
	}
}

bool FBSDemain9Kit::CanStartCharge(bool bGrounded) const
{
	return bGrounded && !Body.IsDead() && !Body.IsDashing() && StrikeTicksLeft <= 0 && StrikeRecover <= 0
		&& PlungeRecover <= 0 && !Body.IsStaggered() && UltWindupTicks < 0 && !bDiving;
}

bool FBSDemain9Kit::CanKeepCharging() const
{
	return !Body.IsDead() && !Body.IsStaggered() && !Body.IsDashing() && UltWindupTicks < 0;
}

void FBSDemain9Kit::StartCharge()
{
	const bool bLink = bAttacking ? Special == ESpecial::None : Runner.ComboWindowLeft > 0;
	ChargeLinkStep = bLink && !IsFinisher() ? ComboStepIndex : -1;
	CancelAttack();
	ClearComboFlags();
	Runner.CloseCombo();
	bCharging = true;
	ChargeTicks = 0;
	bChargeReadyShown = false;
	bChargeFullShown = false;
	Emit(EBSDemain9Event::ChargeStart);
}

void FBSDemain9Kit::CancelCharge()
{
	bHoldEligible = false;
	if (!bCharging)
	{
		return;
	}
	bCharging = false;
	ChargeTicks = 0;
	HoldTicks = 0;
	Emit(EBSDemain9Event::ChargeCancel);
}

void FBSDemain9Kit::ReleaseCharge(const FBSDemain9Input& In)
{
	const float Ratio = ChargeRatio();
	bCharging = false;
	HoldTicks = 0;
	ChargeTicks = 0;
	if (Ratio < 0.f)
	{
		Emit(EBSDemain9Event::ChargeCancel);
		if (Body.Reflex.Config.bEarlyReleaseAttack && In.bGrounded)
		{
			// Relâché trop tôt : un clic un peu long, le combo reprend là où la charge l'avait coupé
			ComboStepIndex = FMath::Max(ChargeLinkStep, 0);
			Runner.ComboWindowLeft = ChargeLinkStep >= 0 ? 1 : 0;
			StartSwing(In);
		}
		return;
	}
	const FVector Forward = AimForward(In);
	AttackDirection = Forward;
	FBSDemain9EventData& E = Emit(EBSDemain9Event::ChargeRelease);
	E.Dir = Forward;
	E.Ratio = Ratio;
	// `hero_moves.gd > _release_lunge` : valeurs [min, max] interpolées par la charge
	bEchoOnStrikeEnd = Ratio >= 1.f && Config.bChargeEcho;
	StartLunge(Forward, ESpecial::Charge, D9LerpRange(Config.ChargeDamageMin, Config.ChargeDamageMax, Ratio),
		D9LerpRange(Config.ChargeKnockbackMin, Config.ChargeKnockbackMax, Ratio),
		FMath::RoundToInt(D9LerpRange(Config.ChargeStrikeTicksMin, Config.ChargeStrikeTicksMax, Ratio)), Config.ChargeStrikeSpeed,
		Config.ChargeHitRadius, Config.ChargeRecoverTicks, TEXT("elan"));
}

void FBSDemain9Kit::CancelMoves(bool bClearEchoes)
{
	CancelCharge();
	HoldTicks = 0;
	if (bDiving)
	{
		bDiving = false;
		Emit(EBSDemain9Event::DiveEnd).Dir = DiveDir;
	}
	bEchoOnStrikeEnd = false;
	if (bClearEchoes)
	{
		Echoes.Reset();
	}
}

void FBSDemain9Kit::ScheduleHeelEcho(const FVector& Origin, const FVector& Dir, float Reach, float HalfAngle, float Damage, float Knockback)
{
	FEcho& Echo = Echoes.AddDefaulted_GetRef();
	Echo.Id = NextEchoId++;
	Echo.Ticks = Config.HeelEchoDelayTicks;
	Echo.bSweep = false;
	Echo.From = Origin;
	Echo.Dir = Dir;
	Echo.Reach = Reach;
	Echo.HalfAngle = HalfAngle;
	Echo.Damage = Damage * Config.HeelEchoDamageRatio;
	Echo.FullDamage = Damage;
	Echo.Knockback = Knockback;
	Echo.Tag = TEXT("talon_echo");
	FBSDemain9EventData& E = Emit(EBSDemain9Event::EchoScheduled);
	E.From = Origin;
	E.To = Origin + Dir * Reach;
	E.EchoId = Echo.Id;
	E.Dir = Dir;
	E.Reach = Reach;
	E.HalfAngleDeg = HalfAngle;
	E.Ticks = Echo.Ticks;
	E.Tag = Echo.Tag;
}

void FBSDemain9Kit::OnStrikeEnd(ESpecial Kind, const FVector& From, const FVector& To, float Damage, float Knockback)
{
	if (Kind != ESpecial::Charge || !bEchoOnStrikeEnd)
	{
		return;
	}
	bEchoOnStrikeEnd = false;
	FVector Start = From;
	FString Tag = TEXT("elan_echo");
	// Élan inversé : ancre posée, l'écho part de l'ancre vers Demain-9
	if (Config.bReverseElan && ReturnLeft > 0.0 && (Anchor - To).Size() > ReverseElanMinDistance)
	{
		Start = Anchor;
		Tag = TEXT("elan_inverse");
		EmitCue(EBSDemain9Cue::ReverseElan);
	}
	FEcho& Echo = Echoes.AddDefaulted_GetRef();
	Echo.Id = NextEchoId++;
	Echo.Ticks = Config.ChargeEchoDelayTicks;
	Echo.bSweep = true;
	Echo.From = Start;
	Echo.To = To;
	Echo.Radius = Config.ChargeHitRadius;
	Echo.Damage = Damage * Config.ChargeEchoDamageRatio;
	Echo.FullDamage = Damage;
	Echo.Knockback = Knockback;
	Echo.Tag = Tag;
	FBSDemain9EventData& E = Emit(EBSDemain9Event::EchoScheduled);
	E.bCharge = true;
	E.EchoId = Echo.Id;
	E.From = Start;
	E.To = To;
	E.Radius = Echo.Radius;
	E.Ticks = Echo.Ticks;
	E.Tag = Tag;
}

void FBSDemain9Kit::TriggerParadox(const FVector& From, const FVector& To, float Ratio, IBSHeroWorld& World)
{
	if (Echoes.IsEmpty())
	{
		return;
	}
	TArray<FEcho> Keep;
	TArray<FEcho> Fired;
	for (const FEcho& Echo : Echoes)
	{
		bool bCrossed = false;
		if (Echo.bSweep)
		{
			// Zone de l'Élan : le segment de la ruée, épaissi de son rayon
			bCrossed = D9SegmentDistance2D(From, To, Echo.From, Echo.To) <= Echo.Radius;
		}
		else
		{
			const FVector Center = Echo.From + Echo.Dir * (Echo.Reach * 0.5f);
			bCrossed = D9Dist2D(Center, D9ClosestOnSegment2D(Center, From, To)) <= Echo.Reach * 0.5f;
		}
		if (bCrossed) { Fired.Add(Echo); } else { Keep.Add(Echo); }
	}
	Echoes = Keep;
	for (FEcho& Echo : Fired)
	{
		Echo.Damage = Echo.FullDamage * Ratio;
		Echo.Tag = TEXT("paradoxe");
		Echo.bMark = true;
		EmitCue(EBSDemain9Cue::Paradox);
		FireEcho(Echo, World);
	}
}

void FBSDemain9Kit::TickEchoes(IBSHeroWorld& World)
{
	if (Echoes.IsEmpty())
	{
		return;
	}
	TArray<FEcho> Keep;
	TArray<FEcho> Due;
	for (FEcho Echo : Echoes)
	{
		--Echo.Ticks;
		if (Echo.Ticks > 0) { Keep.Add(Echo); } else { Due.Add(Echo); }
	}
	Echoes = Keep;
	for (const FEcho& Echo : Due)
	{
		FireEcho(Echo, World);
	}
}

void FBSDemain9Kit::FireEcho(const FEcho& Echo, IBSHeroWorld& World)
{
	TArray<uint64> Targets;
	if (Echo.bSweep)
	{
		const FVector Up(0, 0, ChestHeight);
		World.QuerySweep(Echo.From + Up, Echo.To + Up, Echo.Radius, Targets);
	}
	else
	{
		World.QueryWedge(Echo.From, Echo.Dir, Echo.Reach, Echo.HalfAngle, Targets);
	}
	int32 Count = 0;
	for (const uint64 Id : Targets)
	{
		FBSKitHit Hit;
		Hit.Damage = Echo.Damage;
		Hit.Knockback = Echo.Knockback;
		Hit.From = Echo.From;
		Hit.Tag = Echo.Tag;
		if (Land(World, Id, Hit).Final > 0)
		{
			++Count;
			if (Echo.bMark)
			{
				Mark(Id, 0.f, World);
			}
		}
	}
	FBSDemain9EventData& E = Emit(EBSDemain9Event::EchoFired);
	E.bCharge = Echo.bSweep;
	E.EchoId = Echo.Id;
	E.From = Echo.From;
	E.To = Echo.To;
	E.Dir = Echo.Dir;
	E.Reach = Echo.Reach;
	E.HalfAngleDeg = Echo.HalfAngle;
	E.Radius = Echo.Radius;
	E.Count = Count;
	E.Tag = Echo.Tag;
	if (Count > 0)
	{
		Feedback.Stop(Config.HitstopHitMs);
	}
}

bool FBSDemain9Kit::CanDive(bool bGrounded) const
{
	return !bDiving && DiveBounceCount < Config.DiveMaxBounces && !bGrounded;
}

void FBSDemain9Kit::StartDive(const FBSDemain9Input& In)
{
	CancelAttack();
	ClearComboFlags();
	bDiving = true;
	DiveTicks = 0;
	DiveHits.Reset();
	// Ancre plongeante : un Piqué lancé ancre posée suspend le temps de l'ancre jusqu'au sol
	if (Config.bAnchoredDive && ReturnLeft > 0.0 && !bAnchorHeld)
	{
		bAnchorHeld = true;
		bAnchoredChain = true;
		EmitCue(EBSDemain9Cue::AnchoredDive);
	}
	DiveDir = AimForward(In);
	AttackDirection = DiveDir;
	Emit(EBSDemain9Event::DiveStart).Dir = DiveDir;
}

void FBSDemain9Kit::TickDive(IBSHeroWorld& World)
{
	if (!bDiving)
	{
		return;
	}
	++DiveTicks;
	Move.Velocity = D9FlatOf(DiveDir).GetSafeNormal() * Config.DiveSpeedH + FVector(0, 0, -Config.DiveSpeedV);
	Move.bOverrideZ = true;
	const FVector From = Pos + FVector(0, 0, DiveSweepHeight);
	const FVector To = From + Move.Velocity * D9KitDt;
	const float Damage = DiveDamageFor(Config.DiveDamage, Config.DiveDamagePerBounce, DiveBounceCount)
		* Stat(TEXT("pique_damage_mult"), 1.f);
	TArray<uint64> Targets;
	World.QuerySweep(From, To, Config.DiveHitRadius, Targets);
	int32 Count = 0;
	for (const uint64 Id : Targets)
	{
		if (DiveHits.Contains(Id))
		{
			continue;
		}
		DiveHits.Add(Id);
		FBSKitHit Hit;
		Hit.Damage = Damage;
		Hit.Knockback = Config.DiveKnockback;
		Hit.From = Pos - DiveDir;
		Hit.Tag = TEXT("pique");
		if (Land(World, Id, Hit).Final > 0)
		{
			++Count;
		}
	}
	if (Count > 0)
	{
		Bounce();
	}
	else if (DiveTicks >= Config.DiveMaxTicks)
	{
		bDiving = false;
		Emit(EBSDemain9Event::DiveEnd).Dir = DiveDir;
	}
}

void FBSDemain9Kit::Bounce()
{
	bDiving = false;
	++DiveBounceCount;
	if (bAnchoredChain && DiveBounceCount == Config.AnchoredDiveBounce)
	{
		Body.CutSkillCooldown(Config.AnchoredDiveRefundS, Config.CooldownCutFloor);
		EmitCue(EBSDemain9Cue::AnchoredDiveRefund);
	}
	Move.Velocity = D9FlatOf(DiveDir) * -Config.DiveBounceBack + FVector(0, 0, Config.DiveBounceUp);
	Move.bOverrideZ = true;
	Feedback.Stop(Config.HitstopHitMs);
	Feedback.Shake(DiveBounceTrauma);
	FBSDemain9EventData& E = Emit(EBSDemain9Event::DiveBounce);
	E.Dir = DiveDir;
	E.Count = DiveBounceCount;
}

void FBSDemain9Kit::DiveLand()
{
	if (!bDiving)
	{
		return;
	}
	bDiving = false;
	PlungeRecover = Config.DiveMissRecoverTicks;
	Emit(EBSDemain9Event::DiveLand).Ticks = PlungeRecover;
}

void FBSDemain9Kit::OnFloor()
{
	DiveBounceCount = 0;
	if (bAnchoredChain)
	{
		bAnchoredChain = false;
		bAnchorHeld = false;
	}
}

// --- Kit : Aller-retour, marques, Temps volé (`roster_kit.gd`) -----------------------------------------------------

void FBSDemain9Kit::KitTick(IBSHeroWorld& World)
{
	ClockS += D9KitDt;
	HealReserveValue = FMath::Min(HealCapacityNow(), HealReserveValue + static_cast<float>(D9KitDt) * Config.HealRegen);
	for (int32 I = Marks.Num() - 1; I >= 0; --I)
	{
		if (Marks[I].Until < ClockS)
		{
			ClearMark(I, false);
		}
	}
	if (ReturnLeft > 0.0 && !bAnchorHeld)
	{
		const bool bWasRipe = IsEchoRipe();
		ReturnLeft = FMath::Max(ReturnLeft - D9KitDt, 0.0);
		if (!bWasRipe && IsEchoRipe()) { EmitCue(EBSDemain9Cue::EchoRipe); }
		if (ReturnLeft <= 0.0)
		{
			ClearAnchor();
			if (Config.EchoReturns > 0.f && !Body.IsDead())
			{
				FBSDemain9EventData& Alone = Emit(EBSDemain9Event::Return);
				Alone.From = OutboundEnd;
				Alone.To = Anchor;
				Alone.Dir = D9FlatOf(Anchor - OutboundEnd).GetSafeNormal();
				Alone.Tag = TEXT("echo_seul");
				if (Config.DepartureEcho > 0.f)
				{
					Alone.Radius = Config.DepartureRadius;
					Alone.bDisc = true;
					KitArea(World, OutboundEnd, Config.DepartureRadius, Config.DepartureEcho * Config.LostMult, TEXT("retour"));
				}
				CutReturn(OutboundEnd, Anchor, Config.EchoReturns, World);
			}
		}
	}
	if (bUltReturn)
	{
		TickUltimateTravel(World);
	}
	else if (!UltEchoes.IsEmpty())
	{
		UltEchoLeft -= D9KitDt;
		if (UltEchoLeft <= 0.0)
		{
			UltEchoLeft = Config.UltEchoInterval;
			const FVector At = UltEchoes[0];
			UltEchoes.RemoveAt(0);
			const bool bEchoMarks = SpecialCount(TEXT("echo_marks")) > 0;
			float Damage = UltEchoDamage * Stat(TEXT("echo_damage_mult"), 1.f);
			if (bEchoMarks)
			{
				Damage *= 1.f + Config.EchoMarksDamageBonus;
			}
			const TArray<uint64> Touched = KitArea(World, At, Config.UltRadius, Damage, TEXT("echo"));
			FBSDemain9EventData& E = Emit(EBSDemain9Event::UltimateEcho);
			E.To = At;
			E.Radius = Config.UltRadius;
			E.Count = Touched.Num();
			E.Tag = TEXT("echo");
			UltimateFeel(UltEchoes.IsEmpty() && !bUltFinalFelt, Touched);
			if (ZeroPointEchoes > 0)
			{
				ZeroPointPool += Damage * static_cast<float>(Touched.Num());
			}
			if (UltEchoes.IsEmpty() && ZeroPointEchoes > 0)
			{
				ReleaseZeroPoint(At, World);
			}
			// Légendaire « Trois temps » : chaque écho marque ses cibles ; le dernier recharge l'Aller-retour
			if (bEchoMarks)
			{
				for (const uint64 Id : Touched)
				{
					Mark(Id, Config.EchoMarksMarkTime, World);
				}
				if (UltEchoes.IsEmpty())
				{
					Body.CutSkillCooldown(Body.SkillCooldownLeft() + 1.f, 0.f);
					EmitCue(EBSDemain9Cue::EchoMarksReset);
				}
			}
		}
	}
}

float FBSDemain9Kit::SkillCooldownTotal() const
{
	return FMath::Max(Config.SkillCooldown * Stat(TEXT("skill_cooldown_mult"), 1.f), 0.f);
}

void FBSDemain9Kit::RefundSkillCooldown(float Fraction)
{
	Body.CutSkillCooldown(SkillCooldownTotal() * FMath::Max(Fraction, 0.f), Config.CooldownCutFloor);
}

void FBSDemain9Kit::UseSkill(const FBSDemain9Input& In, IBSHeroWorld& World)
{
	// `hero_skill.gd > use` et `HeroKit.skill_refusal` : le rappel de l'ancre passe même en recharge
	const bool bRecast = ReturnLeft > 0.0;
	if (Body.IsDead() || Body.IsStaggered() || IsCasting())
	{
		return;
	}
	if (!bRecast && !Body.SkillReady())
	{
		return;
	}
	CancelMoves(false);
	KitUseSkill(AimForward(In), World);
	if (!bRecast)
	{
		Body.StartSkillCooldown(SkillCooldownTotal());
	}
}

void FBSDemain9Kit::KitUseSkill(const FVector& Direction, IBSHeroWorld& World)
{
	if (ReturnLeft > 0.0)
	{
		ReturnToAnchor(World);
		return;
	}
	Anchor = Pos;
	ReturnLeft = AnchorDuration();
	FBSDemain9EventData& E = Emit(EBSDemain9Event::AnchorPlaced);
	E.From = World.FloorPoint(Anchor);
	E.Ticks = FMath::RoundToInt(static_cast<float>(ReturnLeft) * 60.f);
	E.Dir = Direction;
	const FVector Start = Pos;
	StepBy(Direction * Config.SkillRange, World);
	OutboundEnd = Pos;
	MarkOutbound(Start, Pos, World);
}

void FBSDemain9Kit::ClearAnchor()
{
	Emit(EBSDemain9Event::AnchorCleared).From = Anchor;
}

void FBSDemain9Kit::ClearMark(int32 I, bool bConsumed)
{
	const uint64 Id = Marks[I].Id;
	Marks.RemoveAt(I);
	FBSDemain9EventData& E = Emit(EBSDemain9Event::MarkCleared);
	E.TargetId = Id;
	E.Count = bConsumed ? 1 : 0;
}

void FBSDemain9Kit::StepBy(const FVector& Offset, IBSHeroWorld& World)
{
	const FVector Start = Pos;
	Pos = World.MoveHero(Offset);
	Move.Velocity.X = 0.0;
	Move.Velocity.Y = 0.0;
	FBSDemain9EventData& E = Emit(EBSDemain9Event::Step);
	E.From = Start;
	E.To = Pos;
}

void FBSDemain9Kit::MarkOutbound(const FVector& Start, const FVector& Finish, IBSHeroWorld& World)
{
	// Augment « Premier pas » : l'aller marque ; niveau 2, il frappe aussi
	const int32 Level = FMath::RoundToInt(Stat(TEXT("outbound_mark"), 0.f));
	if (Level <= 0 || (Start - Finish).SizeSquared() <= 0.01)
	{
		return;
	}
	const FVector Up(0, 0, ChestHeight);
	TArray<uint64> Targets;
	World.QuerySweep(Start + Up, Finish + Up, ReturnSweepRadius, Targets);
	for (const uint64 Id : Targets)
	{
		Mark(Id, 0.f, World);
		if (Level >= 2)
		{
			KitHit(World, Id, Config.SkillDamage * Config.OutboundDamageRatio, Start, TEXT("aller"));
		}
	}
}

void FBSDemain9Kit::SetMark(uint64 Id, double Until, IBSHeroWorld& World)
{
	bool bFound = false;
	for (FMark& M : Marks)
	{
		if (M.Id == Id)
		{
			M.Until = Until;
			bFound = true;
		}
	}
	if (!bFound)
	{
		FMark& M = Marks.AddDefaulted_GetRef();
		M.Id = Id;
		M.Until = Until;
	}
	FBSDemain9EventData& E = Emit(EBSDemain9Event::MarkPlaced);
	E.TargetId = Id;
	E.Ticks = FMath::Max(0, FMath::RoundToInt(static_cast<float>((Until - ClockS) * 60.0)));
	FVector Feet;
	if (World.TargetFeet(Id, Feet))
	{
		E.To = Feet;
	}
}

void FBSDemain9Kit::Mark(uint64 Id, float Duration, IBSHeroWorld& World)
{
	// `roster_kit.gd > _mark` : la marque la plus longue est gardée
	double Until = ClockS + (Duration > 0.f ? Duration : Config.MarkTime);
	for (const FMark& M : Marks)
	{
		if (M.Id == Id)
		{
			Until = FMath::Max(Until, M.Until);
		}
	}
	SetMark(Id, Until, World);
}

void FBSDemain9Kit::OnMeleeHit(uint64 Id, bool bFinisher, IBSHeroWorld& World)
{
	// `roster_kit.gd > on_melee_hit` : le finisher marque (la marque est remplacée)
	if (bFinisher)
	{
		SetMark(Id, ClockS + Config.MarkTime, World);
	}
}

void FBSDemain9Kit::OnDashHit(uint64 Id, IBSHeroWorld& World)
{
	// Talon suspendu : percée sur une cible marquée, remise de dash (une fois toutes les cooldown_s)
	if (Config.bHeelRefund && IsMarked(Id) && ClockS >= HeelReadyAt)
	{
		HeelReadyAt = ClockS + Config.HeelRefundCooldownS;
		RefundDashCooldown(Config.HeelRefundDash);
		EmitCue(EBSDemain9Cue::HeelRefund);
	}
	SetMark(Id, ClockS + Config.MarkTime, World);
}

void FBSDemain9Kit::BurstMarks(const TArray<uint64>& Harvested, IBSHeroWorld& World)
{
	if (Config.MarkBurstRatio <= 0.f || Config.MarkBurstRadius <= 0.f) { return; }
	const float Damage = (Config.SkillDamage + Config.MarkBonus) * Config.MarkBurstRatio;
	TArray<uint64> Struck; // un ennemi entre deux marques n'encaisse qu'un éclat
	for (const uint64 Source : Harvested)
	{
		FVector At;
		if (!World.TargetFeet(Source, At)) { continue; }
		TArray<uint64> Near;
		World.QueryDisc(At, Config.MarkBurstRadius, Near);
		for (const uint64 Id : Near)
		{
			if (Id == Source || Struck.Contains(Id)) { continue; }
			Struck.Add(Id);
			KitHit(World, Id, Damage, At, TEXT("eclat_marque"));
		}
		for (int32 I = Events.Num() - 1; I >= 0; --I)
		{
			FBSDemain9EventData& E = Events[I];
			if (E.Type != EBSDemain9Event::MarkCleared || E.TargetId != Source) { continue; }
			E.Radius = Config.MarkBurstRadius; // l'affichage : l'éclat part de la marque
			E.To = At;
			break;
		}
	}
}

void FBSDemain9Kit::ReturnToAnchor(IBSHeroWorld& World)
{
	const FVector Start = Pos;
	bAnchorHeld = false;
	const bool bRipe = IsEchoRipe();
	const FVector Offset = D9FlatOf(Anchor - Start);
	if (Offset.Size() > 0.001)
	{
		FacingDir = Offset.GetSafeNormal();
	}
	StepBy(Offset, World);
	const FVector Finish = Pos;
	ReturnLeft = 0.0;
	ClearAnchor();
	FBSDemain9EventData& Ret = Emit(EBSDemain9Event::Return);
	Ret.From = Start;
	Ret.To = Finish;
	Ret.Dir = FacingDir;
	if (SpecialCount(TEXT("unique_anchor_burst")) > 0)
	{
		Ret.Radius = Config.AnchorBurstRadius;
		Ret.bDisc = true;
		KitArea(World, Start, Config.AnchorBurstRadius, Config.AnchorBurstDamage, TEXT("unique_anchor_burst"));
	}
	if (Config.DepartureEcho > 0.f && !Ret.bDisc)
	{
		// L'écho resté au départ frappe à sa place : rentrer tard ne fait plus perdre la foule qu'il quitte
		Ret.Radius = Config.DepartureRadius;
		Ret.bDisc = true;
		Ret.bFinisher = bRipe;
		KitArea(World, Start, Config.DepartureRadius, Config.DepartureEcho * (bRipe ? Config.SweetMult : Config.EarlyMult), TEXT("retour"));
	}
	CutReturn(Start, Finish, 1.f, World);
}

void FBSDemain9Kit::CutReturn(const FVector& Start, const FVector& Finish, float Share, IBSHeroWorld& World)
{
	if ((Start - Finish).SizeSquared() <= 0.01)
	{
		return;
	}
	const FVector Up(0, 0, ChestHeight);
	TArray<uint64> Targets;
	World.QuerySweep(Start + Up, Finish + Up, ReturnSweepRadius, Targets);
	bool bMarkedHit = false;
	bool bMarkedCrit = false;
	int32 Count = 0;
	TArray<uint64> Harvested;
	for (const uint64 Id : Targets)
	{
		const bool bMarked = IsMarked(Id);
		const float Bonus = bMarked ? Config.MarkBonus : 0.f;
		// Contre-temps : le retour interrompt une préparation, quel que soit le recul
		const bool bInWindup = Config.bCounterTime && World.IsWindingUp(Id);
		const FBSKitHitResult R = KitHit(World, Id, (Config.SkillDamage + Bonus) * Share, Start, bMarked ? TEXT("retour_marque") : TEXT("retour"));
		if (R.Final <= 0)
		{
			continue;
		}
		++Count;
		if (bInWindup && World.InterruptWindup(Id))
		{
			Gauge.Gain(FBSUltimateGauge::EEvent::Interrupt);
			EmitCue(EBSDemain9Cue::CounterTime);
			Events[Events.Num() - 1].TargetId = Id;
		}
		if (bMarked)
		{
			for (int32 I = Marks.Num() - 1; I >= 0; --I)
			{
				if (Marks[I].Id == Id) { ClearMark(I, true); }
			}
			bMarkedHit = true;
			Harvested.Add(Id);
			bMarkedCrit = bMarkedCrit || R.bCrit;
			Feedback.FrozenTargets.Add(Id);
		}
	}
	BurstMarks(Harvested, World);
	// `Ret` peut avoir bougé (tableau agrandi) : on retrouve l'événement par son type
	for (int32 I = Events.Num() - 1; I >= 0; --I)
	{
		if (Events[I].Type == EBSDemain9Event::Return)
		{
			Events[I].Count = Count;
			break;
		}
	}
	// Paradoxe : le retour qui traverse un écho en attente le déclenche
	if (Config.bParadox)
	{
		TriggerParadox(Start, Finish, Config.ParadoxDamageRatio, World);
	}
	if (bMarkedHit)
	{
		// Le retour qui récolte une marque pèse comme un coup lourd (unreal/DECISIONS.md, D-07) ; Godot n'y met rien
		Feedback.Stop(bMarkedCrit ? Config.HitstopHeavyCritMs : Config.HitstopHeavyMs);
		Feedback.Shake(Config.ShakeFinisher);
		Feedback.Kick(Config.KickFinisherM, FacingDir);
		RefundDashCooldown(Stat(TEXT("runner_dash_refund"), 0.f));
		// Augment « Boucle temporelle »
		const float Loop = Stat(TEXT("return_skill_refund"), 0.f);
		if (Loop > 0.f)
		{
			RefundSkillCooldown(Loop);
		}
		// Augment « Temps rendu » (au plus une fois toutes les return_reserve_icd s)
		if (Stat(TEXT("return_reserve"), 0.f) > 0.f && ClockS >= ReserveReadyAt)
		{
			HealReserveValue = HealCapacityNow();
			ReserveReadyAt = ClockS + Config.ReturnReserveIcd;
			EmitCue(EBSDemain9Cue::ReserveRefill);
		}
	}
}

FBSKitHitResult FBSDemain9Kit::KitHit(IBSHeroWorld& World, uint64 Id, float Damage, const FVector& Origin, const FString& Tag)
{
	// `roster_kit.gd > _hit` : × skill_damage_mult, recul 5, type « faille », zone sauf le retour, critique tiré
	const float ChainExtra = Stat(TEXT("skill_damage_mult"), 1.f);
	FBSKitHit Hit;
	Hit.Damage = Damage * ChainExtra;
	Hit.ChainExtra = ChainExtra;
	Hit.Knockback = KitKnockback;
	Hit.From = Origin;
	Hit.Tag = Tag;
	Hit.DamageType = TEXT("faille");
	Hit.bArea = !D9IsReturnTag(Tag);
	Hit.bSkill = true;
	Hit.bCanCrit = true;
	return Land(World, Id, Hit);
}

void FBSDemain9Kit::UltimateFeel(bool bFinal, const TArray<uint64>& Touched)
{
	// Présentation seule (unreal/DECISIONS.md, D-07). Un seul gel, sur le coup final : le budget est de 160 ms par seconde
	if (Touched.IsEmpty())
	{
		return;
	}
	if (!bFinal)
	{
		Feedback.Shake(Config.ShakeProjectile);
		return;
	}
	Feedback.Stop(Config.HitstopUltimateMs);
	Feedback.Shake(Config.ShakeUltimate);
	Feedback.Kick(Config.KickFinisherM, FacingDir);
	for (const uint64 Id : Touched) { Feedback.FrozenTargets.Add(Id); }
}

TArray<uint64> FBSDemain9Kit::KitArea(IBSHeroWorld& World, const FVector& Center, float Radius, float Damage, const FString& Tag)
{
	TArray<uint64> Targets;
	World.QueryDisc(Center, Radius, Targets);
	TArray<uint64> Touched;
	for (const uint64 Id : Targets)
	{
		if (KitHit(World, Id, Damage, Center, Tag).Final > 0)
		{
			Touched.Add(Id);
		}
	}
	return Touched;
}

void FBSDemain9Kit::RunnerHeal(const FBSKitHit& Hit, const FBSKitHitResult& Result, uint64 Target, IBSHeroWorld& World)
{
	// Passif « Temps volé » (`roster_kit.gd > runner_heal`) : soin borné par la réserve et les PV manquants
	if (!D9IsReturnTag(Hit.Tag))
	{
		FVector Feet;
		if (!World.TargetFeet(Target, Feet))
		{
			return;
		}
		if ((Feet - Pos).SizeSquared() > Config.OmnivampRange * Config.OmnivampRange)
		{
			return;
		}
	}
	const float Rate = (Hit.bArea ? Config.AreaOmnivamp : Config.Omnivamp) * Stat(TEXT("runner_heal_mult"), 1.f);
	const float Missing = Body.GetMaxHealth() - Body.GetHealth();
	const float Amount = FMath::Min(FMath::Min(static_cast<float>(Result.Final) * Rate, HealReserveValue), Missing);
	if (Amount <= 0.f)
	{
		return;
	}
	HealReserveValue -= Amount;
	Body.Heal(Amount);
}

// --- Ultime « Trois secondes d'avance » (`hero_ultimate.gd`, `roster_kit.gd > ultimate`) --------------------------

void FBSDemain9Kit::UseUltimate(const FBSDemain9Input& In)
{
	if (Body.IsDead() || Body.IsStaggered() || IsCasting() || Body.IsDashing() || StrikeTicksLeft > 0 || !Gauge.IsFull())
	{
		return;
	}
	CancelMoves(false);
	Gauge.Consume();
	UltWindupTicks = static_cast<int32>(Config.UltWindup * 60.f + TickEpsilon);
	CancelAttack();
	Move.Velocity.X = 0.0;
	Move.Velocity.Y = 0.0;
	FBSDemain9EventData& E = Emit(EBSDemain9Event::UltimateWindup);
	E.Ticks = UltWindupTicks;
	E.Dir = AimForward(In);
}

void FBSDemain9Kit::ReleaseUltimate(const FBSDemain9Input& In, IBSHeroWorld& World)
{
	PostUltIframes = FMath::Max(PostUltIframes, FMath::Max(0, FMath::RoundToInt((Config.UltInvulnerability - Config.UltWindup) * 60.f)));
	UltOrigin = Pos;
	UltTargets.Reset();
	const TArray<uint64> Picked = UltimateTargets(World, Config.UltDistance);
	// Audit des héros 2026-12-05 : `strikes` appuis répartis à tour de rôle sur les cibles
	const int32 Strikes = FMath::Max(Config.UltStrikes, Picked.Num());
	if (!Picked.IsEmpty())
	{
		for (int32 I = 0; I < Strikes; ++I)
		{
			UltTargets.Add(Picked[I % Picked.Num()]);
		}
	}
	bUltReturn = !UltTargets.IsEmpty();
	UltEchoes.Reset();
	bUltFinalFelt = false;
	ZeroPointEchoes = 0;
	ZeroPointPool = 0.f;
	UltEchoDamage = Config.UltDamage;
	UltEchoLeft = Config.UltEchoDelay;
	UltStepIn = 0.0;
	Feedback.Shake(UltReleaseTrauma);
	FBSDemain9EventData& E = Emit(EBSDemain9Event::UltimateRelease);
	E.Count = Picked.Num();
	E.Dir = AimForward(In);
	if (!bUltReturn)
	{
		Emit(EBSDemain9Event::UltimateLand).To = Pos;
	}
}

TArray<uint64> FBSDemain9Kit::UltimateTargets(IBSHeroWorld& World, float Reach) const
{
	// Cibles vivantes les plus proches du point d'incantation (distance 3D aux pieds), puis par identifiant
	TArray<uint64> Found;
	// Godot parcourt tous les ennemis vivants en distance 3D : disques empilés sur toute la hauteur, puis tri exact
	const int32 Bands = FMath::CeilToInt(Reach / DiscBandHeight);
	for (int32 B = -Bands; B <= Bands; ++B)
	{
		World.QueryDisc(UltOrigin + FVector(0, 0, B * DiscBandHeight), Reach, Found);
	}
	TArray<uint64> Ids;
	TArray<double> Dist;
	for (const uint64 Id : Found)
	{
		FVector Feet;
		if (Ids.Contains(Id) || !World.IsAlive(Id) || !World.TargetFeet(Id, Feet))
		{
			continue;
		}
		const double D2 = (Feet - UltOrigin).SizeSquared();
		if (D2 > static_cast<double>(Reach) * Reach)
		{
			continue;
		}
		int32 At = Ids.Num();
		while (At > 0 && (Dist[At - 1] > D2 || (Dist[At - 1] == D2 && Ids[At - 1] > Id)))
		{
			--At;
		}
		Ids.Insert(Id, At);
		Dist.Insert(D2, At);
	}
	while (Ids.Num() > Config.UltMaxTargets)
	{
		Ids.RemoveAt(Ids.Num() - 1);
	}
	return Ids;
}

void FBSDemain9Kit::TickUltimateTravel(IBSHeroWorld& World)
{
	UltStepIn -= D9KitDt;
	if (UltStepIn > 0.0)
	{
		return;
	}
	UltStepIn = Config.UltStepInterval;
	while (!UltTargets.IsEmpty())
	{
		const uint64 Id = UltTargets[0];
		UltTargets.RemoveAt(0);
		FVector At;
		if (!World.IsAlive(Id) || !World.TargetFeet(Id, At))
		{
			continue;
		}
		const FVector Advance = D9FlatOf(At - Pos);
		const double Len = Advance.Size();
		const double Spacing = FMath::Min(static_cast<double>(Config.UltStrikeSpacing), Len);
		if (Len > 0.001)
		{
			FacingDir = Advance / Len;
		}
		StepBy(Len > 0.0 ? Advance - Advance / Len * Spacing : Advance, World);
		if ((Pos - At).SizeSquared() <= static_cast<double>(Config.UltRadius) * Config.UltRadius)
		{
			FBSDemain9EventData& E = Emit(EBSDemain9Event::UltimateStrike);
			E.TargetId = Id;
			E.To = At;
			E.Dir = FacingDir;
			const bool bLanded = KitHit(World, Id, UltEchoDamage, Pos, TEXT("appui")).Final > 0;
			// Dernier appui : plus aucune cible prévue n'est debout (les mortes sont sautées)
			bool bMore = false;
			for (const uint64 Next : UltTargets) { bMore = bMore || World.IsAlive(Next); }
			if (bLanded)
			{
				UltimateFeel(!bMore, {Id});
				bUltFinalFelt = !bMore;
			}
			UltEchoes.Add(At);
			if (SpecialCount(TEXT("zero_point")) > 0)
			{
				++ZeroPointEchoes;
				ZeroPointPool += UltEchoDamage;
			}
		}
		return;
	}
	// Plus de cible : retour au point d'incantation (posé sans collision, comme Godot)
	StepBy(D9FlatOf(UltOrigin - Pos), World);
	Pos = UltOrigin;
	Move.bTeleport = true;
	Move.TeleportTo = UltOrigin;
	bUltReturn = false;
	Emit(EBSDemain9Event::UltimateLand).To = UltOrigin;
}

void FBSDemain9Kit::ReleaseZeroPoint(const FVector& At, IBSHeroWorld& World)
{
	// Légendaire « Point zéro » : rejoue pool_ratio des dégâts de l'ultime en zone, derrière une ligne de vue
	const FVector Center = World.FloorPoint(At);
	const float Damage = ZeroPointPool * Config.ZeroPointPoolRatio;
	ZeroPointPool = 0.f;
	const FVector Up(0, 0, ClearLineHeight);
	TArray<uint64> Targets;
	World.QueryDisc(Center, Config.ZeroPointRadius, Targets);
	int32 Count = 0;
	for (const uint64 Id : Targets)
	{
		FVector Feet;
		if (!World.TargetFeet(Id, Feet) || !World.HasClearLine(Center + Up, Feet + Up))
		{
			continue;
		}
		if (KitHit(World, Id, Damage, Center, TEXT("point_zero")).Final > 0)
		{
			++Count;
		}
	}
	if (Count > 0) { Feedback.Shake(Config.ShakeUltimate); } // sans gel : celui de l'ultime vient de passer
	FBSDemain9EventData& E = Emit(EBSDemain9Event::ZeroPoint);
	E.To = Center;
	E.Radius = Config.ZeroPointRadius;
	E.Count = Count;
	ZeroPointEchoes = 0;
}

// --- Déplacement (`player.gd > _process_movement`, `_do_jump`) ------------------------------------------------------

bool FBSDemain9Kit::CanJump(bool bGrounded) const
{
	return !Body.IsStaggered() && !RunnerLocked() && PlungeRecover <= 0 && (bGrounded || !Body.JumpedSinceFloor());
}

void FBSDemain9Kit::DoJump()
{
	Body.MarkJumped();
	Move.Velocity.Z = Config.Body.JumpVelocity * Stat(TEXT("jump_velocity_mult"), 1.f);
	Move.bOverrideZ = true;
	Move.bJumped = true;
	Emit(EBSDemain9Event::Jump);
	// `hero_moves.gd > on_jump` : un saut coupe la charge (Demain-9 n'a pas de « jump_cancel »)
	CancelCharge();
}

void FBSDemain9Kit::ProcessMovement(const FBSDemain9Input& In, bool bJumpPressed)
{
	if (bJumpPressed && CanJump(In.bGrounded))
	{
		Body.JumpBuffer.Consume();
		DoJump();
	}
	// La gravité est celle du personnage (CharacterMovement) ; seule la vitesse horizontale est décidée ici
	float Factor = (bAttacking ? Config.AttackMoveFactor : 1.f) * (bCharging ? Config.ChargeMoveFactor : 1.f)
		* Stat(TEXT("move_speed_mult"), 1.f);
	if (PlungeRecover > 0 || StrikeRecover > 0 || IsCasting())
	{
		Factor = 0.f;
	}
	Move.Velocity = Body.Steer(Move.Velocity, In.MoveDir, Factor, In.bGrounded);
	if (bAttacking && Special == ESpecial::None && In.bGrounded)
	{
		Body.Reflex.ApplyStep(Move.Velocity, AttackDirection, D9FlatOf(In.MoveDir) * (Body.GetConfig().MoveSpeed * Factor), Runner, In.StepRoomM);
	}
}
