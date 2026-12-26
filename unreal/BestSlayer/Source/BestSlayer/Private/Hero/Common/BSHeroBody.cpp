#include "Hero/Common/BSHeroBody.h"

#include "Combat/BSCombatMath.h"
#include "Hero/Common/BSFlatJson.h"

namespace
{
	/** Même pas que FBSHeroCombat (BSHeroCombat.cpp > MoveTowardFlat) : rapproche XY de Target d'au plus MaxDelta. */
	FVector StepTowardFlat(const FVector& Current, const FVector& Target, float MaxDelta)
	{
		const FVector Flat(Current.X, Current.Y, 0.0);
		const FVector Delta = Target - Flat;
		const double Len = Delta.Size();
		FVector Out = (Len <= MaxDelta || Len < 1e-9) ? Target : Flat + Delta * (MaxDelta / Len);
		Out.Z = Current.Z;
		return Out;
	}

	int32 SecondsToTicks(float Seconds)
	{
		return FMath::Max(0, FMath::CeilToInt(Seconds * 60.f - 1e-4f));
	}
}

FBSHeroBodyConfig FBSHeroBodyConfig::FromCombatConfig(const FBSCombatConfig& C)
{
	FBSHeroBodyConfig B;
	B.MaxHealth = C.MaxHealth;
	B.Armor = C.Armor;
	B.MoveSpeed = C.MoveSpeed;
	B.DashCooldown = C.DashCooldown;
	B.DashSpeed = C.DashSpeed;
	B.DashDurationTicks = C.DashDurationTicks;
	B.DashCooldownMultFloor = C.DashCooldownMultFloor;
	B.DashCooldownMinExtraSeconds = C.DashCooldownMinExtraSeconds;
	B.AirDashes = C.AirDashes;
	B.Acceleration = C.Acceleration;
	B.AirControl = C.AirControl;
	B.JumpVelocity = C.JumpVelocity;
	B.GravityMultiplier = C.GravityMultiplier;
	B.InputBufferSeconds = C.InputBufferSeconds;
	B.HurtIframesTicks = C.HurtIframesTicks;
	B.HurtStaggerTicks = C.HurtStaggerTicks;
	B.ShakeHurt = C.ShakeHurt;
	B.HitstopHurtMs = C.HitstopHurtMs;
	B.KnockbackResist = C.KnockbackResist;
	B.bReadDodge = C.bReadDodge;
	B.ReadRefillAfterDashS = C.ReadRefillAfterDashS;
	B.ReadEmpoweredS = C.ReadEmpoweredS;
	B.ReadDamageBonus = C.ReadDamageBonus;
	B.Reflex = C.Reflex;
	return B;
}

void FBSHeroBodyConfig::ApplyHeroDash(const FBSFlatJson& HeroJson)
{
	DashSpeed = HeroJson.NumberOr(TEXT("dash.speed"), DashSpeed);
	DashDurationTicks = HeroJson.IntOr(TEXT("dash.ticks"), DashDurationTicks);
}

void FBSHeroBodyConfig::ReadReflex(const FBSFlatJson& HeroJson, const FBSFlatJson& ControllerJson)
{
	Reflex.Read([&ControllerJson](const TCHAR* Path, float Default) { return ControllerJson.NumberOr(Path, Default); },
		[&HeroJson](const TCHAR* Path, float Default) { return HeroJson.NumberOr(Path, Default); });
}

void FBSHeroBody::Configure(const FBSHeroBodyConfig& InConfig)
{
	Config = InConfig;
	Reset();
}

void FBSHeroBody::Reset()
{
	Dash = FBSDashModel();
	Dash.Speed = Config.DashSpeed;
	Dash.DurationTicks = Config.DashDurationTicks;
	Dash.CooldownSeconds = Config.DashCooldown;
	Dash.CooldownMultFloor = Config.DashCooldownMultFloor;
	Dash.CooldownMinExtraSeconds = Config.DashCooldownMinExtraSeconds;
	Dash.AirDashes = Config.AirDashes;
	Health = Config.MaxHealth;
	bDead = false;
	HurtTicks = 0;
	StaggerTicks = 0;
	bKnockPending = false;
	bKnockHasDir = false;
	KnockVelocity = FVector(0, 0, 0);
	bReadThisDash = false;
	ReadTicks = 0;
	bReadSpent = false;
	SkillTicksLeft = 0;
	SkillTicksTotal = 0;
	SinceFloor = 0;
	bJumpedSinceFloor = false;
	AttackBuffer = FBSInputBuffer();
	DashBuffer = FBSInputBuffer();
	JumpBuffer = FBSInputBuffer();
	SkillBuffer = FBSInputBuffer();
	Reflex.Config = Config.Reflex;
	Reflex.Reset();
}

void FBSHeroBody::Revive(float InvulnerabilitySeconds, float HealthRatio)
{
	Reset();
	if (HealthRatio < 1.f)
	{
		Health = Config.MaxHealth * FMath::Max(HealthRatio, 0.01f);
	}
	GrantIframes(SecondsToCooldownTicks(InvulnerabilitySeconds));
}

FVector FBSHeroBody::BeginTick(const FVector& Velocity, bool bGrounded, bool& bOutOverrideZ)
{
	FVector V = Velocity;
	bOutOverrideZ = false;
	if (bKnockPending)
	{
		// Recul et petit bond du coup reçu, posés au tick suivant (même ordre que FBSHeroCombat::Tick)
		bKnockPending = false;
		if (bKnockHasDir)
		{
			V.X = KnockVelocity.X;
			V.Y = KnockVelocity.Y;
		}
		V.Z = KnockVelocity.Z;
		bOutOverrideZ = true;
	}
	if (bGrounded)
	{
		SinceFloor = 0;
		bJumpedSinceFloor = false;
		Dash.OnFloorContact();
	}
	else
	{
		++SinceFloor;
	}
	if (Dash.CooldownTicksLeft > 0)
	{
		--Dash.CooldownTicksLeft;
	}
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
	SkillTicksLeft = FMath::Max(SkillTicksLeft - 1, 0);
	AttackBuffer.Tick();
	DashBuffer.Tick();
	JumpBuffer.Tick();
	SkillBuffer.Tick();
	return V;
}

void FBSHeroBody::PressInputs(bool bAttack, bool bDashKey, bool bJump, bool bSkill)
{
	// Un appui vaut pour ce tick + la mémoire (F7) : +1 car Tick() la décrémente au début du tick suivant
	const int32 Ticks = Config.InputBufferTicks() + 1;
	if (bAttack) { AttackBuffer.Press(Ticks); }
	if (bDashKey) { DashBuffer.Press(Ticks); }
	if (bJump) { JumpBuffer.Press(Ticks); }
	if (bSkill) { SkillBuffer.Press(Ticks); }
}

void FBSHeroBody::OfferMoves(bool bDashPressed, bool bJumpPressed)
{
	if (Reflex.HasMemory())
	{
		DashBuffer.TicksLeft = bDashPressed || Reflex.IsHeld(EBSHeroAction::Dash) ? 1 : 0;
		JumpBuffer.TicksLeft = bJumpPressed || Reflex.IsHeld(EBSHeroAction::Jump) ? 1 : 0;
	}
	else
	{
		PressInputs(false, bDashPressed, bJumpPressed, false);
	}
	bOfferedDash = DashBuffer.IsPending();
	bOfferedJump = JumpBuffer.IsPending();
}

void FBSHeroBody::SettleMoves(bool bDashPressed, bool bJumpPressed)
{
	Reflex.Settle(EBSHeroAction::Jump, bJumpPressed, bOfferedJump && !JumpBuffer.IsPending(), EBSPressAnswer::Wait);
	Reflex.Settle(EBSHeroAction::Dash, bDashPressed, bOfferedDash && !DashBuffer.IsPending(),
		Reflex.Within(FMath::Max(Dash.CooldownTicksLeft, 1)));
}

bool FBSHeroBody::TryDash(const FVector& Dir, bool bGrounded, float CooldownMult)
{
	if (bDead)
	{
		return false;
	}
	const FVector Flat = FVector(Dir.X, Dir.Y, 0.0).GetSafeNormal();
	if (!Dash.TryStart(Flat.SizeSquared() > 0.5 ? Flat : FVector(1, 0, 0), bGrounded, StaggerTicks > 0, CooldownMult))
	{
		return false;
	}
	bReadThisDash = false;
	DashBuffer.TicksLeft = 0;
	return true;
}

bool FBSHeroBody::TickDash(bool bOnWall)
{
	if (!Dash.IsDashing())
	{
		return false;
	}
	// Comme FBSHeroCombat::ProcessDash : la recharge, elle, avance dans BeginTick (une seule fois par tick)
	if (bOnWall || --Dash.TicksLeft <= 0)
	{
		Dash.Stop();
		return true;
	}
	return false;
}

FVector FBSHeroBody::Steer(const FVector& Velocity, const FVector& MoveDir, float SpeedFactor, bool bGrounded) const
{
	FVector Target = FVector(MoveDir.X, MoveDir.Y, 0.0) * (Config.MoveSpeed * SpeedFactor);
	float Accel = bGrounded ? Config.Acceleration : Config.Acceleration * Config.AirControl;
	if (bDead)
	{
		Target = FVector(0, 0, 0);
		Accel = FBSHeroCombat::DeathDecel;
	}
	else if (StaggerTicks > 0)
	{
		Target = FVector(0, 0, 0);
		Accel = BSCombatMath::KnockbackDecel;
	}
	return StepTowardFlat(Velocity, Target, Accel * TickSeconds);
}

void FBSHeroBody::StartSkillCooldown(float Seconds)
{
	// `player.gd > _cooldown_ticks` : arrondi au tick supérieur (0,7 s = 42 ticks, jamais 43)
	SkillTicksTotal = SecondsToCooldownTicks(Seconds);
	SkillTicksLeft = SkillTicksTotal;
}

void FBSHeroBody::RestoreSkillCooldown(float Left, float Total)
{
	SkillTicksLeft = SecondsToCooldownTicks(Left);
	SkillTicksTotal = FMath::Max(SecondsToCooldownTicks(Total), SkillTicksLeft);
}

float FBSHeroBody::CooldownAfterCut(float Left, float Cut, float Floor)
{
	// HeroKit.cooldown_after_cut : une coupe nulle ou négative ne change rien, plancher jamais négatif.
	if (Cut <= 0.f)
	{
		return Left;
	}
	return FMath::Max(Left - Cut, FMath::Min(Left, FMath::Max(Floor, 0.f)));
}

void FBSHeroBody::CutSkillCooldown(float CutSeconds, float FloorSeconds)
{
	const float Left = CooldownAfterCut(SkillCooldownLeft(), CutSeconds, FloorSeconds);
	SkillTicksLeft = SecondsToCooldownTicks(Left);
}

float FBSHeroBody::Heal(float Amount)
{
	if (bDead || Amount <= 0.f)
	{
		return 0.f;
	}
	const float Before = Health;
	Health = FMath::Min(Health + Amount * HealMult, Config.MaxHealth);
	return Health - Before;
}

void FBSHeroBody::SetMaxHealth(float Value, bool bKeepRatio)
{
	const float NewMax = FMath::Max(Value, 1.f);
	const float Ratio = Config.MaxHealth > 0.f ? Health / Config.MaxHealth : 1.f;
	Config.MaxHealth = NewMax;
	if (!bDead)
	{
		Health = bKeepRatio ? FMath::Max(NewMax * Ratio, 1.f) : FMath::Min(Health, NewMax);
	}
}

void FBSHeroBody::SurviveLethalHit(float HealthLeft, float InvulnerabilitySeconds)
{
	if (bDead)
	{
		return;
	}
	HurtHooks.Survive(Health, HealthLeft, Config.MaxHealth);
	GrantIframes(SecondsToCooldownTicks(InvulnerabilitySeconds));
}

bool FBSHeroBody::ApplyHookedDamage(const FBSHeroIncomingHit& Hit, int32 AfterArmor, FBSHeroHurtResult& R)
{
	FBSHeroHurtView View;
	View.SourceId = Hit.SourceId;
	View.bFromProjectile = Hit.bFromProjectile;
	View.bSoft = Hit.bSoft;
	View.bPhysical = Hit.bPhysical;
	View.From = Hit.From;
	View.HeroPosition = Hit.HeroPosition;
	View.RawDamage = Hit.Damage;
	View.AfterArmor = AfterArmor;
	const EBSHeroHurtOutcome Outcome = HurtHooks.Resolve(View, Health, bDead);
	R.Damage = View.Damage;
	R.Taken = FMath::CeilToInt(View.Damage);
	R.bDeathPrevented = Outcome == EBSHeroHurtOutcome::DeathPrevented;
	return Outcome == EBSHeroHurtOutcome::Landed;
}

void FBSHeroBody::DescribeDuel(FBSHeroDuelState& Out) const
{
	Out.bDead = bDead;
	Out.DashAgeTicks = Dash.IsDashing() ? Dash.DurationTicks - Dash.TicksLeft : -1;
	Out.bActing |= SkillTicksLeft > 0;
	Out.bSoloInvulnerable |= IsInvulnerable();
	Out.bDodging |= Dash.IsDashing();
	Out.bEmpowered = IsEmpowered();
	Out.Armor = Config.Armor;
	Out.HurtStaggerTicks = Config.HurtStaggerTicks;
}

FBSHeroHurtResult FBSHeroBody::ReceiveHit(const FBSHeroIncomingHit& Hit, const FBSHeroHitContext& Ctx)
{
	FBSHeroHurtResult R;
	R.SourceId = Hit.SourceId;
	R.bFromProjectile = Hit.bFromProjectile;
	const float Base = Hit.Damage * (Hit.bDuel ? 1.f : FMath::Max(Ctx.IncomingMult, 0.f)); // entre héros : déjà compté
	R.BaseBeforeArmor = Base;
	if (bDead || Base <= 0.f)
	{
		return R;
	}
	if (!Hit.bDuel && (IsInvulnerable() || Ctx.bKitInvulnerable))
	{
		R.bEvaded = true;
		// Esquive lue (`hero_hurt.gd > on_hit_evaded`) : pendant le dash ou ce que le kit compte comme esquive
		const bool bDodging = Dash.IsDashing() || Ctx.bKitDodging;
		if (Config.bReadDodge && bDodging && !bReadThisDash && !Hit.bSoft)
		{
			bReadThisDash = true;
			const int32 DashLeft = Dash.IsDashing() ? Dash.TicksLeft : 0;
			const float Refill = FMath::Max(Config.ReadRefillAfterDashS, Config.DashCooldownMinExtraSeconds);
			Dash.CooldownTicksLeft = FMath::Min(Dash.CooldownTicksLeft, DashLeft + SecondsToTicks(Refill));
			ReadTicks = SecondsToTicks(Config.ReadEmpoweredS);
			Reflex.ReadDodged();
			bReadSpent = false;
			R.bReadDodge = true;
		}
		return R;
	}
	const int32 Final = BSCombatMath::ResolveDamage(Base, 1.f, false, 1.f, 0.f, Hit.bDuel ? 0.f : Config.Armor, Hit.bPhysical);
	if (Final <= 0)
	{
		return R;
	}
	R.bLanded = true;
	R.bSoft = Hit.bSoft;
	R.Damage = static_cast<float>(Final);
	R.Taken = Final;
	R.AfterArmor = Final;
	if (HurtHooks.IsEmpty())
	{
		Health = FMath::Max(Health - R.Damage, 0.f);
	}
	else if (!ApplyHookedDamage(Hit, Final, R))
	{
		return R;
	}

	if (Hit.bSoft)
	{
		// Coup doux : les PV seulement
	}
	else if (Ctx.bAbsorbNoReaction)
	{
		// Encaissé sans réaction (garde de Brèche) : ni recul, ni interruption, ni gel, ni invulnérabilité courte
		// (`hero_hurt.gd > on_damage` sort avant `_hurt_ticks`) : chaque coup d'une rafale compte
		R.bAbsorbed = true;
		R.bKeptAttack = Ctx.bAttacking;
	}
	else if (Hit.bDuel && Hit.DuelStaggerTicks <= 0)
	{
		R.bKeptAttack = Ctx.bAttacking; // coup léger entre héros : les PV et le son, sans réaction
	}
	else if (!Hit.bDuel && Ctx.bAttacking && !Hit.bInterrupts)
	{
		GrantIframes(Config.HurtIframesTicks);
		R.bKeptAttack = true;
		R.Trauma = Config.ShakeHurt * FBSHeroCombat::SuperArmorTraumaFactor;
	}
	else
	{
		const FVector Flat(Hit.HeroPosition.X - Hit.From.X, Hit.HeroPosition.Y - Hit.From.Y, 0.f);
		const float Speed = Hit.Knockback * (1.f - FMath::Clamp(Config.KnockbackResist, 0.f, BSCombatMath::KnockbackResistMax));
		bKnockHasDir = Flat.SizeSquared() > 1e-6f && Speed > 0.f;
		const FVector Dir = bKnockHasDir ? Flat.GetSafeNormal() : FVector(0, 0, 0);
		KnockVelocity = FVector(Dir.X * Speed, Dir.Y * Speed, FBSHeroCombat::HurtHopSpeed);
		bKnockPending = true;
		if (!Hit.bDuel) { GrantIframes(Config.HurtIframesTicks); }
		StaggerTicks = FMath::Max(StaggerTicks, Hit.bDuel ? Hit.DuelStaggerTicks : Config.HurtStaggerTicks);
		Reflex.Interrupted(true);
		R.bCancelledAttack = Ctx.bAttacking;
		R.bStaggered = true;
		R.Trauma = Config.ShakeHurt;
		R.HitstopMs = Config.HitstopHurtMs;
		R.Knockback = Hit.Knockback;
	}
	if (Health <= 0.f)
	{
		bDead = true;
		R.bCancelledAttack |= Ctx.bAttacking;
		R.bCancelledDash = Dash.IsDashing();
		Dash.Stop();
		R.bDied = true;
	}
	return R;
}
