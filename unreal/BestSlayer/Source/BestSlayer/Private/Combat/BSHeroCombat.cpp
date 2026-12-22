#include "Combat/BSHeroCombat.h"

#include "Combat/BSCombatMath.h"
#include "Combat/BSHitGeometry.h"

namespace
{
	constexpr float TickSeconds = 1.f / 60.f;

	FVector MoveTowardFlat(const FVector& Current, const FVector& Target, float MaxDelta)
	{
		const FVector Delta(Target.X - Current.X, Target.Y - Current.Y, 0.f);
		const float Len = Delta.Size();
		if (Len <= MaxDelta || Len < 1e-6f)
		{
			return FVector(Target.X, Target.Y, Current.Z);
		}
		const FVector Step = Delta / Len * MaxDelta;
		return FVector(Current.X + Step.X, Current.Y + Step.Y, Current.Z);
	}
}

void FBSHeroCombat::ApplyTuning(const FBSCombatConfig& InConfig)
{
	Config = InConfig;
	Runner.ComboWindowTicks = Config.ComboWindowTicks;
	Dash.Speed = Config.DashSpeed;
	Dash.DurationTicks = Config.DashDurationTicks;
	Dash.CooldownSeconds = Config.DashCooldown;
	Dash.CooldownMultFloor = Config.DashCooldownMultFloor;
	Dash.CooldownMinExtraSeconds = Config.DashCooldownMinExtraSeconds;
	Dash.AirDashes = Config.AirDashes;
}

void FBSHeroCombat::Configure(const FBSCombatConfig& InConfig)
{
	ApplyTuning(InConfig);
	Reset();
}

void FBSHeroCombat::Retune(const FBSCombatConfig& InConfig)
{
	const float OldMax = Config.MaxHealth;
	ApplyTuning(InConfig);
	if (!bDead)
	{
		Health = FMath::Min(Health + FMath::Max(Config.MaxHealth - OldMax, 0.f), Config.MaxHealth);
	}
}

void FBSHeroCombat::Reset(float HealthRatio, float InvulnerabilitySeconds)
{
	Runner.Cancel(false);
	Dash.Reset();
	Events.Reset();
	Move = FBSCombatMoveOutput();
	SwingHits.Reset();
	ComboStepIndex = 0;
	bAttacking = false;
	bAttackBuffered = false;
	bComboHitLive = false;
	bPauseReady = false;
	bMoulinet = false;
	Special = ESpecial::None;
	IdleTicks = 999;
	TicksSinceDash = 999;
	DashBuffer = 0;
	JumpBuffer = 0;
	StrikeTicksLeft = 0;
	StrikeRecover = 0;
	bStrikeConnected = false;
	bPlunging = false;
	PlungeWindup = 0;
	PlungeRecover = 0;
	TicksSinceFloor = 0;
	bJumpedSinceFloor = false;
	Health = FMath::Clamp(Config.MaxHealth * HealthRatio, FMath::Min(1.f, Config.MaxHealth), Config.MaxHealth);
	bDead = false;
	HurtTicks = FMath::Max(FMath::CeilToInt(InvulnerabilitySeconds * 60.f - 1e-4f), 0);
	StaggerTicks = 0;
	bKnockPending = false;
	bKnockHasDir = false;
	KnockVelocity = FVector(0, 0, 0);
	AimPitch = 0.f;
	bReadThisDash = false;
	ReadTicks = 0;
	bReadSpent = false;
}

FBSCombatEventData& FBSHeroCombat::EmitData(EBSCombatEvent Type)
{
	FBSCombatEventData& E = Events.AddDefaulted_GetRef();
	E.Type = Type;
	E.Step = ComboStepIndex;
	E.bFinisher = IsFinisher();
	E.bMoulinet = bMoulinet;
	E.Dir = AttackDirection;
	return E;
}

void FBSHeroCombat::Emit(EBSCombatEvent Type)
{
	EmitData(Type);
}

bool FBSHeroCombat::IsFinisher() const
{
	return Special == ESpecial::None && ComboStepIndex == Config.ComboSize() - 1;
}

// --- Tick ---------------------------------------------------------------------------------------------------------

void FBSHeroCombat::Tick(const FBSCombatTickInput& In)
{
	Events.Reset();
	Move = FBSCombatMoveOutput();
	Move.Velocity = In.Velocity;
	AimPitch = In.AimPitchDeg;
	if (bKnockPending)
	{
		// Recul du coup reçu (apply_knockback) et petit bond, posés juste après le coup côté Godot
		bKnockPending = false;
		if (bKnockHasDir)
		{
			Move.Velocity.X = KnockVelocity.X;
			Move.Velocity.Y = KnockVelocity.Y;
		}
		Move.Velocity.Z = KnockVelocity.Z;
		Move.bOverrideZ = true;
	}

	// Fin du tick précédent côté Godot (après le déplacement) : réception de la plongée, contact avec le sol
	if (bPlunging && In.bGrounded && PlungeWindup <= 0)
	{
		LandPlunge(In);
	}
	if (In.bGrounded)
	{
		TicksSinceFloor = 0;
		bJumpedSinceFloor = false;
		Dash.OnFloorContact();
	}
	else
	{
		++TicksSinceFloor;
	}

	// Compteurs (hero_tick.gd)
	if (Dash.CooldownTicksLeft > 0)
	{
		--Dash.CooldownTicksLeft;
	}
	PlungeRecover = FMath::Max(PlungeRecover - 1, 0);
	if (!Dash.IsDashing())
	{
		TicksSinceDash = FMath::Min(TicksSinceDash + 1, 999);
	}
	IdleTicks = bAttacking ? 0 : FMath::Min(IdleTicks + 1, 999);
	HurtTicks = FMath::Max(HurtTicks - 1, 0);
	if (bReadSpent)
	{
		bReadSpent = false;
		ReadTicks = 0;
	}
	else
	{
		ReadTicks = FMath::Max(ReadTicks - 1, 0);
	}
	StaggerTicks = FMath::Max(StaggerTicks - 1, 0);

	if (bDead)
	{
		// Mort : plus aucune action, l'élan retombe
		ProcessMovement(In, false);
		return;
	}

	// Mémoire d'entrée (F7) : un appui recharge sa mémoire, qui s'use d'un tick à chaque tick sans appui
	const int32 Keep = Config.InputBufferTicks() + 1;
	DashBuffer = In.bDashPressed ? Keep : FMath::Max(DashBuffer - 1, 0);
	JumpBuffer = In.bJumpPressed ? Keep : FMath::Max(JumpBuffer - 1, 0);

	if (In.bAttackPressed)
	{
		RequestAttack(In);
	}
	const bool bDashPressed = DashBuffer > 0;
	const bool bJumpPressed = JumpBuffer > 0;

	if (StrikeTicksLeft > 0)
	{
		ProcessStrike(In);
	}
	else if (Dash.IsDashing())
	{
		if (bJumpPressed && CanJump(In.bGrounded))
		{
			EndDash(); // saut pendant le dash : le dash s'arrête, l'élan horizontal est gardé
			JumpBuffer = 0;
			Move.Velocity.Z = Config.JumpVelocity;
			Move.bOverrideZ = true;
			Move.bJumped = true;
			bJumpedSinceFloor = true;
			Emit(EBSCombatEvent::Jump);
		}
		else
		{
			ProcessDash(In);
		}
	}
	else
	{
		ProcessSwing(In);
		ProcessStrikeRecover(In);
		ProcessMovement(In, bJumpPressed);
		if (bPlunging)
		{
			if (PlungeWindup > 0)
			{
				// Suspension : il arme l'estoc au sommet du saut, lame pointée vers le sol, puis tombe
				--PlungeWindup;
				Move.Velocity = FVector(0.f, 0.f, Config.PlungeWindupRise);
				Move.bOverrideZ = true;
				if (PlungeWindup == 0)
				{
					Emit(EBSCombatEvent::PlungeDive);
				}
			}
			else
			{
				Move.Velocity.Z = -Config.PlungeFallSpeed;
				Move.bOverrideZ = true;
			}
		}
		if (bDashPressed && DashReady(In.bGrounded))
		{
			CancelAttack(); // dash-cancel : le combo en cours est gardé (technique avancée)
			DashBuffer = 0;
			StartDash(In);
		}
	}
}

// --- Combo ---------------------------------------------------------------------------------------------------------

void FBSHeroCombat::RequestAttack(const FBSCombatTickInput& In)
{
	if (bPlunging || PlungeRecover > 0 || StaggerTicks > 0 || bDead)
	{
		return;
	}
	// Attaque en dash : pendant le dash, ou juste après (fenêtre courte) sans coup en cours
	if (Dash.IsDashing() || (TicksSinceDash <= Config.DashAttackWindowTicks && !bAttacking))
	{
		StartDashAttack(In);
		return;
	}
	// En l'air : estoc plongeant, aussi depuis la récupération d'un coup (clic, saut, clic)
	const bool bAttackDone = !bAttacking || (Special == ESpecial::None && Runner.Phase == FBSAttackRunner::EPhase::Recovery);
	if (!In.bGrounded && TicksSinceFloor >= PlungeAirborneTicks && bAttackDone)
	{
		StartPlunge(In);
		return;
	}
	if (bAttacking)
	{
		// Clic gardé pour un enchaînement fluide, seulement dans la mémoire d'entrée avant la fin du coup
		// (un clic au début d'un finisher ne déclenche pas un coup de plus). La percée le garde sur toute sa durée.
		if (Special != ESpecial::None || Runner.TicksLeft() <= Config.InputBufferTicks())
		{
			bAttackBuffered = true;
		}
		return;
	}
	StartSwing(In);
}

bool FBSHeroCombat::PauseFinisherReady() const
{
	const int32 N = Config.ComboSize();
	if (Config.PauseMaxTicks <= 0 || bAttacking || ComboStepIndex != N - 2 || Runner.ComboWindowLeft > 0)
	{
		return false;
	}
	return IdleTicks >= Config.PauseMinTicks && IdleTicks <= Config.PauseMaxTicks;
}

void FBSHeroCombat::StartSwing(const FBSCombatTickInput& In)
{
	const int32 N = Config.ComboSize();
	if (N <= 0)
	{
		return;
	}
	bAttackBuffered = false;
	bMoulinet = false;
	if (bPauseReady && PauseFinisherReady())
	{
		// Clic, clic, pause, clic : Moulinet
		ComboStepIndex = N - 1;
		bMoulinet = true;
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
	Runner.Start(BSCombatMath::ScaledPhases(bFinisher ? Config.FinisherPhases : Config.Phases, Config.AttackSpeed));
	// On frappe vers le viseur (centre de l'écran), aimanté vers l'ennemi proche de l'axe
	AttackDirection = BSHitGeometry::DirFromYaw(In.bHasSwingYaw ? In.SwingYawDeg : In.AimYawDeg);
	FacingDir = AttackDirection;
	const float Step = bFinisher ? Config.FinisherStepForward : Config.StepForward;
	Move.Velocity.X += AttackDirection.X * Step;
	Move.Velocity.Y += AttackDirection.Y * Step;
	SwingHits.Reset();
	Emit(EBSCombatEvent::SwingStart);
}

void FBSHeroCombat::ProcessSwing(const FBSCombatTickInput& In)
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
		const int32 K = Runner.ActiveIndex;
		const int32 N = Runner.Phases[1];
		if (bMoulinet)
		{
			// Moulinet : tour complet au premier tick actif, plus loin que la lame (radius_mult)
			if (K == 1)
			{
				FBSCombatEventData& E = EmitData(EBSCombatEvent::SwingActive);
				E.ActiveIndex = K;
				E.ActiveCount = N;
				E.bDisc = true;
				E.Reach = SwordReach() * Config.PauseRadiusMult;
				E.HalfAngleDeg = 180.f;
			}
		}
		else
		{
			// Secteur balayé tick par tick (F4), à l'envers au coup 2
			const FVector2D Sec = FBSAttackRunner::Sector(K, N, Config.HalfAngleDeg, ComboStepIndex == 1);
			FBSCombatEventData& E = EmitData(EBSCombatEvent::SwingActive);
			E.ActiveIndex = K;
			E.ActiveCount = N;
			E.Dir = BSHitGeometry::RotateYaw(AttackDirection, (Sec.X + Sec.Y) * 0.5f);
			E.HalfAngleDeg = FMath::Abs(Sec.Y - Sec.X) * 0.5f + 2.f;
			E.Reach = SwordReach();
			E.PitchDeg = AimPitch;
			if (K == 1 && Config.CloseRange > 0.f)
			{
				// Une cible collée au héros est touchée dès le premier tick
				FBSCombatEventData& Close = EmitData(EBSCombatEvent::SwingActive);
				Close.ActiveIndex = K;
				Close.ActiveCount = N;
				Close.bDisc = true;
				Close.Reach = Config.CloseRange;
				Close.HalfAngleDeg = 180.f;
			}
		}
	}
	else if (Ev == FBSAttackRunner::EEvent::Done)
	{
		bAttacking = false;
		bPauseReady = Special == ESpecial::None && bComboHitLive && ComboStepIndex == Config.ComboSize() - 2 && In.bGrounded;
		Special = ESpecial::None;
		if (IsFinisher())
		{
			Runner.CloseCombo();
		}
		Emit(EBSCombatEvent::SwingEnd);
		if (bAttackBuffered)
		{
			if (In.bGrounded)
			{
				StartSwing(In);
			}
			else
			{
				bAttackBuffered = false;
				RequestAttack(In); // clic gardé pendant un coup puis saut : estoc plongeant
			}
		}
	}
}

void FBSHeroCombat::CancelAttack()
{
	if (bAttacking)
	{
		Emit(EBSCombatEvent::AttackCancelled);
	}
	bMoulinet = false;
	StrikeRecover = 0;
	Runner.Cancel(bAttacking && !IsFinisher() && Special == ESpecial::None);
	bAttacking = false;
	Special = ESpecial::None;
	bAttackBuffered = false;
}

int32 FBSHeroCombat::NextStepPreview() const
{
	const int32 N = Config.ComboSize();
	if (N <= 0)
	{
		return 0;
	}
	if (bPauseReady && PauseFinisherReady())
	{
		return N - 1;
	}
	if (ComboStepIndex >= 0 && (bAttacking || Runner.ComboWindowLeft > 0))
	{
		return (ComboStepIndex + 1) % N;
	}
	return 0;
}

bool FBSHeroCombat::RegisterTarget(uint64 TargetId)
{
	if (SwingHits.Contains(TargetId))
	{
		return false;
	}
	SwingHits.Add(TargetId);
	return true;
}

FBSHitSpec FBSHeroCombat::CurrentHit() const
{
	FBSHitSpec Hit;
	if (Special == ESpecial::Dash)
	{
		Hit.Damage = Config.DashAttackDamage;
		Hit.Knockback = Config.DashAttackKnockback;
		Hit.Tag = EBSHitTag::DashAttack;
		return Hit;
	}
	if (!Config.ComboDamage.IsValidIndex(ComboStepIndex))
	{
		return Hit;
	}
	if (bMoulinet)
	{
		Hit.Damage = Config.ComboDamage[ComboStepIndex] * Config.PauseDamageMult;
		Hit.Knockback = Config.PauseKnockback;
		Hit.Tag = EBSHitTag::Moulinet;
		return Hit;
	}
	Hit.Damage = Config.ComboDamage[ComboStepIndex];
	Hit.Knockback = Config.ComboKnockback.IsValidIndex(ComboStepIndex) ? Config.ComboKnockback[ComboStepIndex] : 0.f;
	Hit.Tag = IsFinisher() ? EBSHitTag::Finisher : EBSHitTag::Combo;
	return Hit;
}

FBSHitSpec FBSHeroCombat::PlungeStabHit() const
{
	FBSHitSpec Hit;
	Hit.Damage = Config.PlungeStabDamage;
	Hit.Knockback = Config.PlungeKnockback;
	Hit.Tag = EBSHitTag::PlungeStab;
	Hit.bCanCrit = false;
	return Hit;
}

FBSHitSpec FBSHeroCombat::PlungeWaveHit() const
{
	FBSHitSpec Hit;
	Hit.Damage = Config.PlungeDamage;
	Hit.Knockback = Config.PlungeKnockback;
	Hit.Tag = EBSHitTag::PlungeWave;
	Hit.bCanCrit = false;
	Hit.bArea = true;
	return Hit;
}

FBSHitFeedback FBSHeroCombat::ReportHits(EBSHitSource Source, int32 Count, bool bAnyCrit)
{
	FBSHitFeedback Fb;
	if (Source == EBSHitSource::Plunge)
	{
		Fb.Trauma = PlungeLandTrauma; // la réception secoue toujours
		if (Count > 0)
		{
			// Une plongée réussie ouvre le finisher après l'atterrissage
			ComboStepIndex = Config.ComboSize() - 2;
			Runner.Cancel(true);
			Runner.ComboWindowLeft = FMath::Max(Runner.ComboWindowLeft, Config.PlungeRecoverTicks + PlungeFollowUpExtraTicks);
			Fb.HitstopMs = Config.HitstopHeavyMs;
			Emit(EBSCombatEvent::FollowUpOpened);
		}
		return Fb;
	}
	if (Count <= 0)
	{
		return Fb;
	}
	if (Source == EBSHitSource::Lunge)
	{
		// Percée = coup lourd (feedback.json > heavy) ; secousse et kick de finisher
		bStrikeConnected = true;
		Fb.HitstopMs = bAnyCrit ? Config.HitstopCritMs : Config.HitstopHeavyMs;
		Fb.Trauma = Config.ShakeFinisher;
		Fb.KickM = Config.KickFinisherM;
		return Fb;
	}
	// Coup du combo : finisher > critique > coup
	if (IsFinisher())
	{
		Fb.HitstopMs = Config.HitstopFinisherMs;
		Fb.Trauma = Config.ShakeFinisher;
		Fb.KickM = Config.KickFinisherM;
	}
	else if (bAnyCrit)
	{
		Fb.HitstopMs = Config.HitstopCritMs;
		Fb.Trauma = Config.ShakeCrit;
		Fb.KickM = Config.KickCritM;
	}
	else
	{
		Fb.HitstopMs = Config.HitstopHitMs;
		Fb.Trauma = Config.ShakeHit;
		Fb.KickM = Config.KickLightM;
	}
	return Fb;
}

FBSHitFeedback FBSHeroCombat::ReflectFeedback() const
{
	// Godot : tier = finisher si finisher, sinon crit si any_crit (jamais vrai sans touche), sinon hit ; kick si hit_count > 0
	FBSHitFeedback Fb;
	const bool bFinisher = IsFinisher();
	Fb.HitstopMs = bFinisher ? Config.HitstopFinisherMs : Config.HitstopHitMs;
	Fb.Trauma = bFinisher ? Config.ShakeFinisher : Config.ShakeHit;
	return Fb;
}

// --- Dash et percée -----------------------------------------------------------------------------------------------

bool FBSHeroCombat::DashReady(bool bGrounded) const
{
	return StaggerTicks <= 0 && !bDead && Dash.CanStart(bGrounded, false);
}

void FBSHeroCombat::StartDash(const FBSCombatTickInput& In)
{
	ClearComboFlags();
	const FVector Wanted = In.MoveDir.Size() > 0.1f ? In.MoveDir : FacingDir;
	if (!Dash.TryStart(Wanted, In.bGrounded, false, 1.f))
	{
		return;
	}
	bPlunging = false;
	PlungeWindup = 0;
	bReadThisDash = false;
	FacingDir = Dash.Direction;
	FBSCombatEventData& E = EmitData(EBSCombatEvent::DashStart);
	E.Dir = Dash.Direction;
}

void FBSHeroCombat::ProcessDash(const FBSCombatTickInput& In)
{
	const FVector V = Dash.DashVelocity();
	Move.Velocity = FVector(V.X, V.Y, 0.f);
	Move.bOverrideZ = true;
	if (--Dash.TicksLeft <= 0)
	{
		EndDash();
	}
}

void FBSHeroCombat::EndDash()
{
	Dash.Stop();
	TicksSinceDash = 0;
	// L'élan de course est gardé à la sortie du dash
	Move.Velocity.X = Dash.Direction.X * Config.MoveSpeed;
	Move.Velocity.Y = Dash.Direction.Y * Config.MoveSpeed;
	FBSCombatEventData& E = EmitData(EBSCombatEvent::DashEnd);
	E.Dir = Dash.Direction;
}

void FBSHeroCombat::StartDashAttack(const FBSCombatTickInput& In)
{
	const bool bFromDash = (Dash.IsDashing() || TicksSinceDash < 999) && Dash.Direction.Size() > 0.1f;
	const FVector Dir = bFromDash ? Dash.Direction : BSHitGeometry::DirFromYaw(In.AimYawDeg);
	Dash.Stop();
	TicksSinceDash = 999; // une seule percée par dash
	ClearComboFlags();
	bAttackBuffered = false;
	Special = ESpecial::Dash;
	bStrikeConnected = false;
	ComboStepIndex = -1;
	Runner.CloseCombo();
	bAttacking = true;
	bMoulinet = false;
	AttackDirection = FVector(Dir.X, Dir.Y, 0.f).GetSafeNormal();
	FacingDir = AttackDirection;
	StrikeTicksLeft = Config.DashAttackStrikeTicks;
	StrikeRecover = 0;
	SwingHits.Reset();
	Emit(EBSCombatEvent::LungeStart);
}

void FBSHeroCombat::ProcessStrike(const FBSCombatTickInput& In)
{
	--StrikeTicksLeft;
	const float Speed = Config.DashAttackStrikeSpeed;
	Move.Velocity.X = AttackDirection.X * Speed;
	Move.Velocity.Y = AttackDirection.Y * Speed;
	if (!In.bGrounded)
	{
		Move.Velocity.Z = 0.f; // la percée ne tombe pas
		Move.bOverrideZ = true;
	}
	// Balayage entre la position actuelle et la suivante : rien ne passe entre deux ticks
	FBSCombatEventData& E = EmitData(EBSCombatEvent::LungeSweep);
	E.From = In.Position + FVector(0.f, 0.f, LungeChestHeight);
	E.To = E.From + FVector(Move.Velocity.X, Move.Velocity.Y, 0.f) * TickSeconds;
	E.Reach = Config.DashAttackHitRadius;
	if (StrikeTicksLeft <= 0)
	{
		StrikeRecover = Config.DashAttackRecoverTicks;
		Move.Velocity.X = AttackDirection.X * Config.MoveSpeed * LungeExitSpeedFactor;
		Move.Velocity.Y = AttackDirection.Y * Config.MoveSpeed * LungeExitSpeedFactor;
		Emit(EBSCombatEvent::LungeEnd);
	}
}

void FBSHeroCombat::ProcessStrikeRecover(const FBSCombatTickInput& In)
{
	if (StrikeRecover <= 0)
	{
		return;
	}
	if (--StrikeRecover > 0 || Special != ESpecial::Dash)
	{
		return;
	}
	bAttacking = false;
	Special = ESpecial::None;
	if (bStrikeConnected)
	{
		// Percée qui touche : le clic suivant est le coup 2 du combo
		ComboStepIndex = 0;
		Runner.Cancel(true);
		Emit(EBSCombatEvent::FollowUpOpened);
	}
	if (bAttackBuffered)
	{
		bAttackBuffered = false;
		StartSwing(In);
	}
}

// --- Estoc plongeant ---------------------------------------------------------------------------------------------

void FBSHeroCombat::StartPlunge(const FBSCombatTickInput& In)
{
	CancelAttack();
	ClearComboFlags();
	SwingHits.Reset(); // l'estoc et l'onde sont un nouveau coup : la cible du coup précédent est touchable
	bPlunging = true;
	PlungeDir = BSHitGeometry::DirFromYaw(In.AimYawDeg);
	FacingDir = PlungeDir;
	Move.Velocity.X *= 0.3f;
	Move.Velocity.Y *= 0.3f;
	PlungeWindup = Config.PlungeWindupTicks;
	if (PlungeWindup > 0)
	{
		Move.Velocity = FVector(0.f, 0.f, Config.PlungeWindupRise);
	}
	else
	{
		Move.Velocity.Z = -Config.PlungeFallSpeed;
	}
	Move.bOverrideZ = true;
	FBSCombatEventData& E = EmitData(EBSCombatEvent::PlungeStart);
	E.Dir = PlungeDir;
}

void FBSHeroCombat::LandPlunge(const FBSCombatTickInput& In)
{
	bPlunging = false;
	PlungeRecover = Config.PlungeRecoverTicks;
	Move.Velocity.X = 0.f;
	Move.Velocity.Y = 0.f;
	FBSCombatEventData& E = EmitData(EBSCombatEvent::PlungeLand);
	E.Dir = PlungeDir;
	E.From = In.Position;
	E.To = In.Position + PlungeDir * Config.PlungeStabOffset;
	E.Reach = Config.PlungeRadius;
}

// --- Déplacement ---------------------------------------------------------------------------------------------------

bool FBSHeroCombat::CanJump(bool bGrounded) const
{
	return !bPlunging && PlungeRecover <= 0 && StaggerTicks <= 0 && !bDead && (bGrounded || !bJumpedSinceFloor);
}

void FBSHeroCombat::ProcessMovement(const FBSCombatTickInput& In, bool bJumpPressed)
{
	if (bJumpPressed && CanJump(In.bGrounded))
	{
		JumpBuffer = 0;
		bJumpedSinceFloor = true;
		Move.Velocity.Z = Config.JumpVelocity;
		Move.bOverrideZ = true;
		Move.bJumped = true;
		Emit(EBSCombatEvent::Jump);
	}
	float Speed = Config.MoveSpeed * (bAttacking ? Config.MoveFactor : 1.f);
	if (PlungeRecover > 0 || StrikeRecover > 0)
	{
		Speed = 0.f;
	}
	FVector Target = FVector(In.MoveDir.X, In.MoveDir.Y, 0.f) * Speed;
	float Accel = In.bGrounded ? Config.Acceleration : Config.Acceleration * Config.AirControl;
	if (bDead)
	{
		Target = FVector(0, 0, 0);
		Accel = DeathDecel;
	}
	else if (StaggerTicks > 0)
	{
		Target = FVector(0, 0, 0);
		Accel = BSCombatMath::KnockbackDecel; // F5 : le recul décélère à 30 m/s²
	}
	Move.Velocity = MoveTowardFlat(Move.Velocity, Target, Accel * TickSeconds);
	// Le corps se tourne vers l'entrée, aussi pendant l'étourdissement (`hero_tick.gd > update_body_rotation`)
	if (!bAttacking && !bPlunging && !bDead && In.MoveDir.Size() > 0.1f)
	{
		FacingDir = FVector(In.MoveDir.X, In.MoveDir.Y, 0.f).GetSafeNormal();
	}
}

// --- Coups reçus ---------------------------------------------------------------------------------------------------

bool FBSHeroCombat::Interrupts(const FBSCombatConfig& InConfig, const FString& EnemyId, bool bBoss)
{
	if (!InConfig.bSuperArmor)
	{
		return true;
	}
	if (bBoss)
	{
		return InConfig.bBossesInterrupt;
	}
	// Source inconnue : le coup coupe (prudence, comme Godot)
	return EnemyId.IsEmpty() || InConfig.SuperArmorInterrupters.Contains(EnemyId);
}

float FBSHeroCombat::Heal(float Amount)
{
	if (bDead || Amount <= 0.f)
	{
		return 0.f;
	}
	const float Before = Health;
	Health = FMath::Min(Health + Amount, FMath::Max(Config.MaxHealth, Health));
	return Health - Before;
}

void FBSHeroCombat::SurviveLethalHit(float HealthLeft, float InvulnerabilitySeconds)
{
	if (bDead)
	{
		return;
	}
	HurtHooks.Survive(Health, HealthLeft, Config.MaxHealth);
	HurtTicks = FMath::Max(HurtTicks, FMath::CeilToInt(InvulnerabilitySeconds * 60.f - 1e-4f));
}

FBSHurtResult FBSHeroCombat::ReceiveHitFrom(const FBSIncomingHit& Hit, uint64 SourceId, bool bFromProjectile, FBSHookedHit* OutHook)
{
	FBSHurtResult R;
	FBSHookedHit Unused;
	FBSHookedHit& Hook = OutHook ? *OutHook : Unused;
	Hook = FBSHookedHit();
	if (bDead || Hit.Damage <= 0.f)
	{
		return R;
	}
	if (IsInvulnerable())
	{
		R.bEvaded = true;
		// Esquive lue (`hero_hurt.gd > on_hit_evaded`) : seulement pendant le dash ou la percée qui le prolonge,
		// une fois par dash ; le dash redevient prêt peu après la fin du dash, le prochain coup est renforcé
		const bool bDodging = Dash.IsDashing() || (StrikeTicksLeft > 0 && Special == ESpecial::Dash);
		if (Config.bReadDodge && bDodging && !bReadThisDash && !Hit.bSoft)
		{
			bReadThisDash = true;
			const int32 DashLeft = Dash.IsDashing() ? Dash.TicksLeft : 0;
			const float Refill = FMath::Max(Config.ReadRefillAfterDashS, Config.DashCooldownMinExtraSeconds);
			const int32 RefillTicks = FMath::Max(0, FMath::CeilToInt(Refill * 60.f - 1e-4f));
			Dash.CooldownTicksLeft = FMath::Min(Dash.CooldownTicksLeft, DashLeft + RefillTicks);
			ReadTicks = FMath::Max(0, FMath::CeilToInt(Config.ReadEmpoweredS * 60.f - 1e-4f));
			bReadSpent = false;
			R.bReadDodge = true;
		}
		return R;
	}
	const int32 Final = BSCombatMath::ResolveDamage(Hit.Damage, 1.f, false, 1.f, 0.f, Config.Armor, Hit.bPhysical);
	if (Final <= 0)
	{
		return R;
	}
	R.Taken = Final;
	R.bSoft = Hit.bSoft;
	Hook.bLanded = true;
	Hook.AfterArmor = Final;
	if (HurtHooks.IsEmpty())
	{
		Health = FMath::Max(Health - static_cast<float>(Final), 0.f);
	}
	else
	{
		FBSHeroHurtView View;
		View.SourceId = SourceId;
		View.bFromProjectile = bFromProjectile;
		View.bSoft = Hit.bSoft;
		View.bPhysical = Hit.bPhysical;
		View.From = Hit.From;
		View.HeroPosition = Hit.HeroPosition;
		View.RawDamage = Hit.Damage;
		View.AfterArmor = Final;
		const EBSHeroHurtOutcome Outcome = HurtHooks.Resolve(View, Health, bDead);
		R.Taken = FMath::CeilToInt(View.Damage);
		Hook.bDeathPrevented = Outcome == EBSHeroHurtOutcome::DeathPrevented;
		if (Outcome != EBSHeroHurtOutcome::Landed)
		{
			return R;
		}
	}

	if (Hit.bSoft)
	{
		// Coup doux (brûlure continue) : les PV seulement, aucune réaction ni invulnérabilité (`hero_hurt.gd > on_damage`)
	}
	else if (bAttacking && !Hit.bInterrupts)
	{
		// Super-armure du combo : le coup blesse sans couper l'enchaînement
		HurtTicks = FMath::Max(HurtTicks, Config.HurtIframesTicks);
		R.bKeptAttack = true;
		R.Trauma = Config.ShakeHurt * SuperArmorTraumaFactor;
	}
	else
	{
		// Recul loin de l'origine du coup ; un coup venu d'aplomb garde l'élan horizontal (apply_knockback)
		const FVector Flat(Hit.HeroPosition.X - Hit.From.X, Hit.HeroPosition.Y - Hit.From.Y, 0.f);
		const float Speed = Hit.Knockback * (1.f - FMath::Clamp(Config.KnockbackResist, 0.f, BSCombatMath::KnockbackResistMax));
		bKnockHasDir = Flat.SizeSquared() > 1e-6f && Speed > 0.f;
		const FVector Dir = bKnockHasDir ? Flat.GetSafeNormal() : FVector(0, 0, 0);
		KnockVelocity = FVector(Dir.X * Speed, Dir.Y * Speed, HurtHopSpeed);
		bKnockPending = true;
		HurtTicks = FMath::Max(HurtTicks, Config.HurtIframesTicks);
		StaggerTicks = FMath::Max(StaggerTicks, Config.HurtStaggerTicks);
		R.bCancelledAttack = bAttacking;
		CancelAttack();
		R.bStaggered = true;
		R.Trauma = Config.ShakeHurt;
		R.HitstopMs = Config.HitstopHurtMs;
		R.Knockback = Hit.Knockback;
	}
	if (Health <= 0.f)
	{
		bDead = true;
		R.bCancelledAttack |= bAttacking;
		R.bCancelledDash = Dash.IsDashing();
		CancelAttack();
		Dash.Stop();
		bPlunging = false;
		PlungeWindup = 0;
		R.bDied = true;
	}
	return R;
}
