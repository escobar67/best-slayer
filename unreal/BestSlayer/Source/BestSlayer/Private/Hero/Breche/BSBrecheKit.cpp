#include "Hero/Breche/BSBrecheKit.h"

#include "Combat/BSCombatMath.h"
#include "Combat/BSHitGeometry.h"
#include "Hero/Common/BSFlatJson.h"

using namespace BSBrecheConst;

namespace
{
	int32 SecondsToTicks(float Seconds)
	{
		return FMath::Max(0, FMath::RoundToInt(Seconds * 60.f));
	}

	FVector Flat(const FVector& V)
	{
		return FVector(V.X, V.Y, 0.0);
	}

	FVector FlatNormal(const FVector& V, const FVector& Fallback)
	{
		const FVector F = Flat(V);
		return F.SizeSquared() > 1e-4 ? F.GetSafeNormal() : Fallback;
	}

	float Lerp(float A, float B, float T)
	{
		return A + (B - A) * T;
	}

	FVector LerpV(const FVector& A, const FVector& B, float T)
	{
		return A + (B - A) * T;
	}

	/** Gauche du repère (Unreal : lacet positif = à droite, Z en haut). */
	FVector RightOf(const FVector& Forward)
	{
		return FVector(-Forward.Y, Forward.X, 0.0);
	}
}

// ---------------------------------------------------------------------------------------------------------------------
// Formules pures (`hero_kit.gd`)

float FBSBrecheKit::ArmorPower(float ArmorBonus, float PerPoint, float Cap, float Scale)
{
	const float S = FMath::Max(Scale, 1.f);
	return FMath::Min(FMath::Max(ArmorBonus, 0.f) * PerPoint * S, Cap * S);
}

float FBSBrecheKit::GuardArmorAfter(float Current, float StepValue, float Cap, float Level)
{
	if (Level <= 0.f)
	{
		return Current;
	}
	return FMath::Max(Current, FMath::Min(Current + StepValue * Level, Cap * Level));
}

bool FBSBrecheKit::IsPerfectGuard(float Elapsed, float Window, bool bSoft)
{
	return Window > 0.f && !bSoft && Elapsed >= 0.f && Elapsed <= Window;
}

float FBSBrecheKit::ChargeRatio(int32 Ticks, int32 MinTicks, int32 FullTicks)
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

float FBSBrecheKit::FrontBlockMultiplier(const FVector& Pos, const FVector& FacingIn, const FVector& From, float HalfAngleDeg, float Block)
{
	const FVector ToSource = Flat(From - Pos);
	const FVector Face = Flat(FacingIn);
	if (ToSource.SizeSquared() < 1e-6 || Face.SizeSquared() < 1e-6)
	{
		return 1.f;
	}
	const float Cos = static_cast<float>(FVector::DotProduct(ToSource.GetSafeNormal(), Face.GetSafeNormal()));
	const float Angle = FMath::RadiansToDegrees(FMath::Acos(FMath::Clamp(Cos, -1.f, 1.f)));
	return Angle <= HalfAngleDeg ? 1.f - FMath::Clamp(Block, 0.f, 1.f) : 1.f;
}

// ---------------------------------------------------------------------------------------------------------------------
// Configuration

void FBSBrecheKit::Configure(const FBSBrecheConfig& InConfig, const FBSFlatJson& StatsJson, IBSHeroWorld* InWorld)
{
	Config = InConfig;
	World = InWorld;
	Stats = FBSHeroStats();
	Stats.LoadCatalog(StatsJson);
	// `hero_setup.gd` : l'armure de base du héros est la base de sa stat d'armure
	if (FBSStatValue* ArmorStat = Stats.Find(TEXT("armor")))
	{
		ArmorStat->Def.Base = Config.Armor;
	}
	Body.Configure(Config.Body);
	Gauge = Config.GaugeTemplate;
	Gauge.SetCharge(0.f);
	Runner = FBSAttackRunner();
	Runner.ComboWindowTicks = Config.ComboWindowTicks;
	SpecialNames.Reset();
	SpecialCounts.Reset();
	GuardArmorValue = 0.f;
	Reset();
}

void FBSBrecheKit::Reset()
{
	Body.Reset();
	Runner.Cancel(false);
	Events.Reset();
	Move = FBSCombatMoveOutput();
	Feedback = FBSHitFeedback();
	Step = 0;
	bAttacking = false;
	bAttackBuffered = false;
	Registries.Reset();
	Volleys.Reset();
	Waves.Reset();
	LastConvergenceAt = -100.0;
	GuardLeft = 0.f;
	Stock = 0.f;
	GuardPosedAt = -100.0;
	RiposteUntil = -100.0;
	bGuardBurstUsed = false;
	bRamArmed = false;
	RamStock = 0.f;
	RamHits.Reset();
	HeldTicks = 0;
	bHoldEligible = false;
	bCharging = false;
	ChargeTicks = 0;
	RuptureTicks = 0;
	bPlunging = false;
	bHasAnchor = false;
	PlungeRecover = 0;
	UltWindupLeft = -1;
	KitInvulnTicks = 0;
	bCitadelPending = false;
	Bastion.Reset();
	BastionLeft = 0.f;
	Body.SetArmor(Stats.Get(TEXT("armor")));
}

int32 FBSBrecheKit::ApplyItemStats(const FBSFlatJson& StatsJson, const TArray<FString>& Keys, const TArray<float>& Values,
	const FString& Source)
{
	const int32 N = Stats.ApplyItem(StatsJson, Keys, Values, Source);
	Body.SetArmor(Stats.Get(TEXT("armor")));
	return N;
}

void FBSBrecheKit::SetSpecial(const FString& Special, int32 Count)
{
	for (int32 I = 0; I < SpecialNames.Num(); ++I)
	{
		if (SpecialNames[I] == Special)
		{
			if (Count <= 0)
			{
				SpecialNames.RemoveAt(I);
				SpecialCounts.RemoveAt(I);
			}
			else
			{
				SpecialCounts[I] = Count;
			}
			return;
		}
	}
	if (Count > 0)
	{
		SpecialNames.Add(Special);
		SpecialCounts.Add(Count);
	}
}

int32 FBSBrecheKit::SpecialCount(const FString& Special) const
{
	for (int32 I = 0; I < SpecialNames.Num(); ++I)
	{
		if (SpecialNames[I] == Special)
		{
			return SpecialCounts[I];
		}
	}
	return 0;
}

float FBSBrecheKit::StatOr(const TCHAR* Name, float Default) const
{
	return Stats.GetOr(FString(Name), Default);
}

float FBSBrecheKit::StockCap() const
{
	return Config.ImpactCap * StatOr(TEXT("rempart_guard_mult"), 1.f);
}

float FBSBrecheKit::ArmorPowerBonus() const
{
	return ArmorPower(StatOr(TEXT("armor"), Config.Armor) - Config.Armor, Config.ArmorDamagePerPoint,
		Config.ArmorDamageCap, StatOr(TEXT("armor_power_mult"), 1.f));
}

float FBSBrecheKit::DamageStat() const
{
	// `_hero_opts` : damage_mult × (1 + Acier résonant), × (1 + bonus) sous esquive lue
	return StatOr(TEXT("damage_mult"), 1.f) * (1.f + ArmorPowerBonus()) * Body.EmpoweredDamageFactor();
}

// ---------------------------------------------------------------------------------------------------------------------
// Événements

FBSBrecheEventData& FBSBrecheKit::Emit(EBSBrecheEvent Type)
{
	FBSBrecheEventData D;
	D.Type = Type;
	TArray<FBSBrecheEventData>& Target = bInTick ? Events : PendingEvents;
	Target.Add(D);
	return Target[Target.Num() - 1];
}

FBSHitFeedback& FBSBrecheKit::FeelTarget()
{
	return bInTick ? Feedback : PendingFeedback;
}

void FBSBrecheKit::EmitSound(const FString& Key, const FString& Fallback, const FVector& At)
{
	const FString Event = Config.Sfx(Key, Fallback);
	if (Event.IsEmpty())
	{
		return;
	}
	FBSBrecheEventData& D = Emit(EBSBrecheEvent::Sound);
	D.Name = Event;
	D.From = At;
}

void FBSBrecheKit::Cue(const TCHAR* Name)
{
	Emit(EBSBrecheEvent::ComboCue).Name = FString(Name);
}

int32 FBSBrecheKit::NewRegistry()
{
	// Les registres sont remis à zéro quand plus rien ne vit (fin des volées et des ondes)
	Registries.Add(FRegistry());
	return Registries.Num() - 1;
}

// ---------------------------------------------------------------------------------------------------------------------
// Tick

float FBSBrecheKit::MoveFactor() const
{
	// `player.gd > _speed_factor` : 0 en récupération ou en préparation d'ultime (`_breche_locked`)
	if (PlungeRecover > 0 || UltWindupLeft >= 0)
	{
		return 0.f;
	}
	float F = StatOr(TEXT("move_speed_mult"), 1.f);
	if (bAttacking)
	{
		F *= Config.AttackMoveFactor;
	}
	if (bCharging)
	{
		F *= Config.ChargeMoveFactor;
	}
	if (GuardLeft > 0.f)
	{
		F *= Config.GuardMoveMult;
	}
	return F;
}

FVector FBSBrecheKit::AimFlat(const FBSBrecheTickInput& In) const
{
	return BSHitGeometry::DirFromYaw(In.AimYawDeg);
}

void FBSBrecheKit::Tick(const FBSBrecheTickInput& In)
{
	TickInner(In);
	bInTick = false;
}

void FBSBrecheKit::TickInner(const FBSBrecheTickInput& In)
{
	// Ce que les coups reçus entre deux ticks ont produit (parade, sursaut…) sort avec ce tick
	Events = PendingEvents;
	PendingEvents.Reset();
	Feedback = PendingFeedback;
	PendingFeedback = FBSHitFeedback();
	bInTick = true;
	Move = FBSCombatMoveOutput();
	ClockSeconds += TickSeconds;
	Position = In.Position;

	bool bOverrideZ = false;
	FVector V = Body.BeginTick(In.Velocity, In.bGrounded, bOverrideZ);
	Move.bOverrideZ = bOverrideZ;
	Body.PressInputs(In.bAttackPressed, In.bDashPressed, In.bJumpPressed, In.bSkillPressed);
	KitInvulnTicks = FMath::Max(KitInvulnTicks - 1, 0);
	RuptureTicks = FMath::Max(RuptureTicks - 1, 0);

	if (World == nullptr)
	{
		Move.Velocity = V;
		return;
	}

	// Remparts, ondes, Bastion et Citadelle à retardement vivent même hors de toute action
	TickVolleys();
	TickWaves();
	TickBastion();
	if (bCitadelPending && ClockSeconds >= CitadelReleaseAt)
	{
		bCitadelPending = false;
		FImpact Impact;
		Impact.Damage = CitadelDamage;
		Impact.Knockback = Config.GravityReleaseKnockback;
		Impact.StunS = Config.GravityStunS;
		Impact.Tag = TEXT("citadelle");
		Impact.bSkill = true;
		Impact.bArea = true;
		StartWave(CitadelCenter, CitadelRadius, Config.UltWaveTime, Impact, 1.f, NewRegistry());
	}
	if (Volleys.Num() == 0 && Waves.Num() == 0)
	{
		Registries.Reset();
	}

	if (Body.IsDead())
	{
		Move.Velocity = Body.Steer(V, FVector(0, 0, 0), 0.f, In.bGrounded);
		return;
	}

	// Garde : expiration (lancer automatique avec un stock)
	if (GuardLeft > 0.f)
	{
		GuardLeft = FMath::Max(GuardLeft - TickSeconds, 0.f);
		if (GuardLeft <= 0.f)
		{
			if (Stock > 0.f && Config.bAutoThrow)
			{
				ThrowGuard(AimFlat(In));
			}
			else
			{
				Stock = 0.f;
				CloseGuard();
			}
		}
	}

	// Bélier en cours : capsule balayée du tick, puis fin au mur ou à la fin des ticks
	if (Body.IsDashing())
	{
		RamSegment(RamPrevious, In.Position);
		RamPrevious = In.Position;
		if (Body.TickDash(In.bOnWall))
		{
			EndRam(In, V);
		}
	}

	// Préparation de l'ultime
	if (UltWindupLeft >= 0)
	{
		--UltWindupLeft;
		if (UltWindupLeft < 0)
		{
			ReleaseUltimate(In);
		}
	}

	// Récupération (Poussée, bélier blindé, réception)
	if (PlungeRecover > 0)
	{
		--PlungeRecover;
	}

	// Ordre de `hero_tick.gd` : ultime, compétence, dash, attaque (charge comprise), saut
	if (In.bUltimatePressed)
	{
		TryUltimate(In);
	}
	if (Body.SkillBuffer.IsPending())
	{
		TrySkill(In);
	}
	if (Body.DashBuffer.IsPending() && RamReady(In.bGrounded))
	{
		StartRam(In);
	}
	TickCharge(In);
	if (Body.AttackBuffer.IsPending())
	{
		RequestAttack(In);
	}
	if (Body.JumpBuffer.IsPending() && CanJump(In.bGrounded))
	{
		Body.JumpBuffer.Consume();
		DoJump(In);
		V = Move.Velocity;
	}

	ProcessSwing(In);

	if (bPlunging && In.bGrounded && !Move.bJumped)
	{
		LandPlunge(In);
	}

	// Mouvement
	if (Move.bJumped)
	{
		return;
	}
	if (Body.IsDashing())
	{
		const FVector D = Body.DashVelocity();
		Move.Velocity = FVector(D.X, D.Y, 0.0);
		Move.bOverrideZ = true;
		return;
	}
	if (bPlunging)
	{
		Move.Velocity = FVector(V.X, V.Y, -Config.PlungeFallSpeed);
		Move.bOverrideZ = true;
		return;
	}
	const FVector Wanted = In.MoveDir;
	if (Flat(Wanted).SizeSquared() > 0.01 && !bAttacking && !bCharging && UltWindupLeft < 0)
	{
		FacingDir = FlatNormal(Wanted, FacingDir);
	}
	if (bAttacking || bCharging)
	{
		FacingDir = AttackDirection;
	}
	const FVector Steered = Body.Steer(V, Wanted, MoveFactor(), In.bGrounded);
	Move.Velocity = Steered;
}

// ---------------------------------------------------------------------------------------------------------------------
// Combo : « Droite, gauche, rupture »

void FBSBrecheKit::RequestAttack(const FBSBrecheTickInput& In)
{
	const bool bDashing = Body.IsDashing();
	// Rupture chargée : clic juste après une Poussée pleine, au sol → coup 3 (convergence) tout de suite
	if (RuptureTicks > 0 && !Body.IsStaggered() && In.bGrounded && !bAttacking && !bDashing)
	{
		Body.AttackBuffer.Consume();
		RuptureTicks = 0;
		PlungeRecover = 0;
		Step = 1;
		Runner.ComboWindowLeft = FMath::Max(Runner.ComboWindowLeft, 1);
		StartSwing(In);
		Cue(TEXT("charged_rupture"));
		return;
	}
	if (Body.IsStaggered() || bPlunging || PlungeRecover > 0 || UltWindupLeft >= 0)
	{
		return;
	}
	if (bCharging)
	{
		Body.AttackBuffer.Consume();
		return;
	}
	if (GuardLeft > 0.f && !bDashing)
	{
		Body.AttackBuffer.Consume();
		return;
	}
	if (bDashing)
	{
		// Clic pendant le bélier : il s'arme une fois (onde à l'arrivée)
		Body.AttackBuffer.Consume();
		bRamArmed = true;
		return;
	}
	const bool bAirborne = Body.TicksSinceFloor() >= PlungeAirborneTicks;
	if (bAirborne && (!bAttacking || Runner.Phase == FBSAttackRunner::EPhase::Recovery))
	{
		Body.AttackBuffer.Consume();
		StartPlunge(In);
		return;
	}
	if (bAttacking)
	{
		if (Runner.TicksLeft() <= Config.Body.InputBufferTicks())
		{
			Body.AttackBuffer.Consume();
			bAttackBuffered = true;
		}
		return;
	}
	Body.AttackBuffer.Consume();
	StartSwing(In);
}

void FBSBrecheKit::StartSwing(const FBSBrecheTickInput& In)
{
	Step = Runner.ComboWindowLeft > 0 ? (Step + 1) % 3 : 0;
	Runner.CloseCombo();
	bAttacking = true;
	const bool bFinisher = Step == 2;
	Runner.Start(BSCombatMath::ScaledPhases(bFinisher ? Config.FinisherPhases : Config.Phases,
		StatOr(TEXT("attack_speed_mult"), 1.f)));
	AttackDirection = BSHitGeometry::DirFromYaw(In.bHasSwingYaw ? In.SwingYawDeg : In.AimYawDeg);
	FacingDir = AttackDirection;
	FBSBrecheEventData& D = Emit(EBSBrecheEvent::SwingStart);
	D.Step = Step;
	D.Dir = AttackDirection;
}

void FBSBrecheKit::ProcessSwing(const FBSBrecheTickInput& In)
{
	if (!bAttacking)
	{
		Runner.Step();
		return;
	}
	const FBSAttackRunner::EEvent Ev = Runner.Step();
	if (Ev == FBSAttackRunner::EEvent::Active && Runner.ActiveIndex == 1)
	{
		// `rempart_combo` : coup 1 → rempart droit, coup 2 → gauche, Rupture → les deux qui convergent
		FImpact Impact;
		Impact.Damage = Config.ComboDamage[Step];
		Impact.Knockback = Config.ComboKnockback[Step];
		Impact.Tag = Step == 2 ? TEXT("finisher") : TEXT("combo");
		int32 Sides = Step == 0 ? 2 : 1;
		const float RangeMult = StatOr(TEXT("rempart_range_mult"), 1.f);
		if (Step == 2)
		{
			Sides = 3;
			Impact.bConvergence = true;
			Impact.ConvergenceDistance = Config.Convergence * RangeMult;
			Impact.Radius = Config.ShockRadius;
		}
		LaunchRemparts(AttackDirection, Config.Range * RangeMult, Sides, Impact);
		if (Step == 2)
		{
			EmitSound(TEXT("finisher"), TEXT("breche_lance"), Position);
		}
		else
		{
			EmitSound(TEXT("swing"), TEXT("breche_coup"), Position);
		}
	}
	if (Ev == FBSAttackRunner::EEvent::Done)
	{
		bAttacking = false;
		if (Step == 2)
		{
			Runner.CloseCombo();
		}
		if (bAttackBuffered)
		{
			bAttackBuffered = false;
			if (In.bGrounded)
			{
				StartSwing(In);
			}
			else
			{
				Body.AttackBuffer.Press(1);
				RequestAttack(In);
			}
		}
	}
}

void FBSBrecheKit::CancelAttack(bool bKeepCombo)
{
	if (bAttacking)
	{
		Emit(EBSBrecheEvent::AttackCancelled);
	}
	bAttacking = false;
	bAttackBuffered = false;
	Runner.Cancel(bKeepCombo);
}

void FBSBrecheKit::LaunchRemparts(const FVector& Dir, float Reach, int32 SideMask, const FImpact& Impact)
{
	const FVector D = FlatNormal(Dir, FacingDir);
	const FVector Up(0, 0, LaunchHeight);
	FVolley Volley;
	Volley.Impact = Impact;
	Volley.Registry = NewRegistry();
	Volley.Center = World->ClipPath(Position + Up, Position + Up + D * (Impact.bConvergence ? Impact.ConvergenceDistance : Reach));
	for (int32 Side = 0; Side < 2; ++Side)
	{
		if ((SideMask & (1 << Side)) == 0)
		{
			continue;
		}
		FPath Path;
		Path.Side = Side;
		Path.Start = RempartPose(Side, Position).Position;
		// En compétence, le rempart gauche dévie vers la droite et le droit vers la gauche (±0,21 rad)
		const FVector Edge = Impact.bSkill ? BSHitGeometry::RotateYaw(D, Side == 0 ? SkillEdgeDeg : -SkillEdgeDeg) : D;
		Path.End = World->ClipPath(Path.Start, Impact.bConvergence ? Volley.Center : Path.Start + Edge * Reach);
		Path.Previous = Path.Start;
		Path.Registry = Impact.bPierce ? NewRegistry() : Volley.Registry;
		Volley.Paths.Add(Path);
		FBSBrecheEventData& E = Emit(EBSBrecheEvent::RempartLaunch);
		E.Side = Side;
		E.From = Path.Start;
		E.To = Path.End;
		E.bFlag = Impact.bSkill;
		E.Radius = Impact.bConvergence ? Impact.Radius : 0.f;
		E.Duration = RempartOutboundS;
	}
	Volleys.Add(Volley);
}

void FBSBrecheKit::TickVolleys()
{
	for (int32 Index = Volleys.Num() - 1; Index >= 0; --Index)
	{
		FVolley& Volley = Volleys[Index];
		const float Previous = Volley.Elapsed;
		Volley.Elapsed = Previous + TickSeconds;
		const float Progress = FMath::Clamp(Volley.Elapsed / RempartOutboundS, 0.f, 1.f);
		if (Previous < RempartOutboundS)
		{
			const float Width = Volley.Impact.bSkill ? SkillSweepRadius : ComboSweepRadius;
			for (FPath& Path : Volley.Paths)
			{
				const FVector Next = LerpV(Path.Start, Path.End, Progress);
				TArray<uint64> Found;
				World->QuerySweep(Path.Previous, Next, Width, Found);
				for (const uint64 Id : Found)
				{
					if (ClearToTarget(Path.Start, Id))
					{
						HitOnce(Id, Path.Registry, Volley.Impact, Path.Start, true);
					}
				}
				Path.Previous = Next;
			}
			if (Progress >= 1.f && Volley.Impact.bConvergence)
			{
				// Entrechoc des deux remparts : onde de convergence (partage le registre de la volée)
				const FVector Center = World->FloorPoint(Volley.Center);
				LastConvergenceAt = ClockSeconds;
				LastConvergencePoint = Center;
				FImpact WaveImpact = Volley.Impact;
				WaveImpact.bArea = true;
				StartWave(Center, Volley.Impact.Radius, ConvergenceWaveS, WaveImpact, 0.30f, Volley.Registry);
				FeelTarget().Trauma += ShakeConvergence;
			}
		}
		if (Volley.Elapsed >= RempartVolleyS - 1e-4f)
		{
			Volleys.RemoveAt(Index);
		}
	}
}

void FBSBrecheKit::StartWave(const FVector& Center, float Radius, float Duration, const FImpact& Impact, float Fractures, int32 Registry)
{
	FWave W;
	W.Center = Center;
	W.Radius = Radius;
	W.Duration = FMath::Max(Duration, TickSeconds);
	W.Impact = Impact;
	W.Registry = Registry >= 0 ? Registry : NewRegistry();
	Waves.Add(W);
	FBSBrecheEventData& E = Emit(EBSBrecheEvent::Wave);
	E.From = Center;
	E.Radius = Radius;
	E.Duration = W.Duration;
	E.Ratio = Fractures;
	E.Name = Impact.Tag;
}

void FBSBrecheKit::TickWaves()
{
	for (int32 Index = Waves.Num() - 1; Index >= 0; --Index)
	{
		FWave& W = Waves[Index];
		W.Elapsed = FMath::Min(W.Elapsed + TickSeconds, W.Duration);
		const float Progress = W.Elapsed / W.Duration;
		TArray<uint64> Found;
		World->QueryDisc(W.Center, W.Radius * Progress, Found);
		for (const uint64 Id : Found)
		{
			if (!Registries[W.Registry].Has(Id) && ClearToTarget(W.Center + FVector(0, 0, TargetTorsoHeight), Id))
			{
				HitOnce(Id, W.Registry, W.Impact, W.Center, false);
			}
		}
		if (Progress >= 1.f - 1e-5f)
		{
			Waves.RemoveAt(Index);
		}
	}
}

bool FBSBrecheKit::ClearToTarget(const FVector& Origin, uint64 Id) const
{
	FVector Feet;
	if (!World->TargetFeet(Id, Feet))
	{
		return false;
	}
	return World->HasClearLine(Origin, Feet + FVector(0, 0, TargetTorsoHeight));
}

FBSKitHitResult FBSBrecheKit::KitHit(uint64 Id, const FImpact& Impact, const FVector& Origin)
{
	// `_breche_hit` : compétence × skill_damage_mult ; zone pour la compétence, la convergence et l'onde du bélier
	const float ChainExtra = Impact.bSkill ? StatOr(TEXT("skill_damage_mult"), 1.f) : 1.f;
	FBSKitHit Hit;
	Hit.Damage = Impact.Damage * ChainExtra;
	Hit.ChainExtra = ChainExtra;
	Hit.Knockback = Impact.Knockback;
	Hit.From = Origin;
	Hit.Tag = Impact.Tag;
	Hit.DamageType = TEXT("faille");
	Hit.bArea = Impact.bArea || Impact.bSkill || Impact.bConvergence || Impact.Tag == TEXT("dash_attack");
	Hit.bSkill = Impact.bSkill;
	Hit.bCanCrit = !Impact.bNoCrit;
	Hit.bCadenced = Impact.Tag == TEXT("combo") || Impact.Tag == TEXT("finisher");
	const FBSKitHitResult R = World->ApplyHit(Id, Hit);
	if (R.Final > 0)
	{
		Gauge.GainHit(Impact.Tag);
		if (R.bKilled)
		{
			Gauge.Gain(FBSUltimateGauge::EEvent::Kill);
		}
		Body.SpendEmpowered();
	}
	return R;
}

bool FBSBrecheKit::HitOnce(uint64 Id, int32 Registry, const FImpact& Impact, const FVector& Origin, bool bStruck)
{
	FRegistry& Reg = Registries[Registry];
	if (Reg.Has(Id))
	{
		return false;
	}
	Reg.Ids.Add(Id);
	const FBSKitHitResult R = KitHit(Id, Impact, Origin);
	if (R.Final <= 0)
	{
		return false;
	}
	if (Impact.StunS > 0.f)
	{
		World->Stun(Id, Impact.StunS);
	}
	// Force de frappe (revue AAA du 2026-11-25) : chaque rempart qui percute, et la première cible de chaque onde
	const bool bHeavy = Impact.bConvergence || Impact.bSkill || Impact.Tag == TEXT("dash_attack")
		|| Impact.Tag == TEXT("plunge") || Impact.Tag == TEXT("faille_ligne");
	if (bStruck || Registries[Registry].Ids.Num() == 1)
	{
		ImpactFeel(Impact.Tag == TEXT("citadelle") ? EFeel::Ultimate : (bHeavy ? EFeel::Heavy : EFeel::Hit), R.bCrit);
	}
	if (bStruck)
	{
		FVector Feet = Origin;
		World->TargetFeet(Id, Feet);
		FBSBrecheEventData& E = Emit(EBSBrecheEvent::RempartHit);
		E.From = World->FloorPoint(Feet);
		E.Dir = FlatNormal(Feet - Origin, FacingDir);
		E.bFlag = Impact.bSkill || Impact.bConvergence;
		EmitSound(TEXT("impact"), TEXT("breche_coup"), Feet);
	}
	return true;
}

void FBSBrecheKit::ImpactFeel(EFeel Kind, bool bCrit)
{
	// `roster_kit.gd > impact_feel` : arrêt, secousse et kick au palier du coup (critique : hit → crit)
	int32 Ms = 0;
	float Shake = 0.f;
	float Kick = 0.f;
	switch (Kind)
	{
	case EFeel::Ultimate:
		Ms = Config.HitstopUltimateMs;
		Shake = Config.ShakeUltimate;
		Kick = Config.KickFinisherM;
		break;
	case EFeel::Heavy:
		Ms = Config.HitstopHeavyMs;
		Shake = Config.ShakeFinisher;
		Kick = Config.KickFinisherM;
		break;
	default:
		Ms = bCrit ? Config.HitstopCritMs : Config.HitstopHitMs;
		Shake = bCrit ? Config.ShakeCrit : Config.ShakeHit;
		Kick = bCrit ? Config.KickCritM : Config.KickLightM;
		break;
	}
	FeelTarget().HitstopMs = FMath::Max(FeelTarget().HitstopMs, Ms);
	FeelTarget().Trauma += Shake;
	FeelTarget().KickM = FMath::Max(FeelTarget().KickM, Kick);
}

FBSRempartPose FBSBrecheKit::RempartPose(int32 Side, const FVector& HeroFeet) const
{
	// Repos (`roster_animator.gd`) : à l'épaule, un peu en arrière ; en garde, devant et serrés
	const bool bGuard = GuardLeft > 0.f;
	const float Scale = Config.StatureScale;
	const FVector F = FlatNormal(FacingDir, FVector(1, 0, 0));
	const FVector R = RightOf(F);
	const float SideSign = Side == 0 ? -1.f : 1.f;
	const FVector Rest = HeroFeet + (R * (SideSign * (bGuard ? WallGuardSide : WallRestSide))
		+ F * (bGuard ? WallGuardFront : -WallRestBack) + FVector(0, 0, WallHeight)) * Scale;
	FBSRempartPose Pose;
	Pose.Position = Rest;
	for (const FVolley& Volley : Volleys)
	{
		for (const FPath& Path : Volley.Paths)
		{
			if (Path.Side != Side)
			{
				continue;
			}
			const float Progress = FMath::Clamp(Volley.Elapsed / RempartOutboundS, 0.f, 1.f);
			const float Back = FMath::Clamp((Volley.Elapsed - RempartOutboundS) / (RempartVolleyS - RempartOutboundS), 0.f, 1.f);
			Pose.Position = LerpV(LerpV(Path.Start, Path.End, Progress), Rest, Back);
			Pose.bInFlight = true;
			Pose.SpinDeg = FMath::RadiansToDegrees(FMath::Sin(Progress * PI) * 0.28f) * (Side == 0 ? 1.f : -1.f);
		}
	}
	return Pose;
}

// ---------------------------------------------------------------------------------------------------------------------
// Garde : « Remparts impériaux »

void FBSBrecheKit::TrySkill(const FBSBrecheTickInput& In)
{
	const bool bRecast = GuardLeft > 0.f;
	// `HeroKit.skill_refusal` : mort, étourdi, verrou (préparation, récupération, bélier), recharge sauf relance
	if (Body.IsStaggered() || UltWindupLeft >= 0 || PlungeRecover > 0 || Body.IsDashing())
	{
		return;
	}
	if (!bRecast && !Body.SkillReady())
	{
		return;
	}
	Body.SkillBuffer.Consume();
	CancelCharge();
	if (bRecast)
	{
		ThrowGuard(AimFlat(In));
		return;
	}
	Stock = 0.f;
	bGuardBurstUsed = false;
	OpenGuard(Config.GuardTime);
	EmitSound(TEXT("guard"), TEXT("breche_garde"), Position);
	Body.StartSkillCooldown(FMath::Max(Config.SkillCooldown * StatOr(TEXT("skill_cooldown_mult"), 1.f), 0.f));
}

void FBSBrecheKit::OpenGuard(float Seconds)
{
	GuardLeft = Seconds;
	GuardPosedAt = ClockSeconds;
	GuardFacing = FacingDir;
	Emit(EBSBrecheEvent::GuardOpen).Dir = FacingDir;
}

void FBSBrecheKit::CloseGuard()
{
	GuardLeft = 0.f;
	Emit(EBSBrecheEvent::GuardClose).Dir = FacingDir;
}

void FBSBrecheKit::ThrowGuard(const FVector& Dir)
{
	CloseGuard();
	FImpact Impact;
	Impact.Damage = Config.SkillDamage + Stock;
	Impact.Knockback = SkillKnockback;
	Impact.Tag = Stock > 0.f ? TEXT("remparts_charges") : TEXT("remparts");
	Impact.bSkill = true;
	// Riposte de faille : relance juste après un coup encaissé → remparts traversants qui étourdissent
	const bool bRiposte = ClockSeconds <= RiposteUntil;
	if (bRiposte)
	{
		Impact.bPierce = true;
		Impact.StunS = Config.RiposteStunS;
		Cue(TEXT("riposte"));
	}
	RiposteUntil = -100.0;
	FacingDir = FlatNormal(Dir, FacingDir);
	FBSBrecheEventData& E = Emit(EBSBrecheEvent::SkillThrow);
	E.bFlag = bRiposte;
	E.Ratio = Stock;
	E.Dir = FacingDir;
	LaunchRemparts(FacingDir, Config.SkillRange, 3, Impact);
	Stock = 0.f;
	EmitSound(TEXT("skill_throw"), TEXT("breche_lance"), Position);
	EmitSound(TEXT("skill_layer"), TEXT("breche_skill_layer"), Position);
}

void FBSBrecheKit::StoreImpact(float Damage, bool bSoft, uint64 Attacker)
{
	if (!bSoft && GuardLeft > 0.f)
	{
		RiposteUntil = ClockSeconds + Config.RiposteWindowS;
	}
	if (!bSoft && !bGuardBurstUsed && SpecialCount(TEXT("unique_guard_burst")) > 0)
	{
		// Sursaut de garde (Unique) : zone autour de Brèche, une fois par garde (`_area`, sans ligne de vue)
		bGuardBurstUsed = true;
		FImpact Burst;
		Burst.Damage = Config.GuardBurstDamage;
		Burst.Knockback = SkillKnockback;
		Burst.Tag = TEXT("unique_guard_burst");
		Burst.bSkill = true;
		Burst.bArea = true;
		TArray<uint64> Found;
		World->QueryDisc(Position, Config.GuardBurstRadius, Found);
		const int32 Reg = NewRegistry();
		for (const uint64 Id : Found)
		{
			HitOnce(Id, Reg, Burst, Position, false);
		}
		FBSBrecheEventData& E = Emit(EBSBrecheEvent::GuardBurst);
		E.From = Position;
		E.Radius = Config.GuardBurstRadius;
	}
	const float Cap = StockCap();
	Stock = FMath::Min(Stock + Damage * Config.ImpactConversion, Cap);
	const float Window = FMath::Max(Config.ParryWindowS, StatOr(TEXT("perfect_guard_time"), 0.f));
	bool bPerfect = false;
	if (IsPerfectGuard(static_cast<float>(ClockSeconds - GuardPosedAt), Window, bSoft) && Stock < Cap)
	{
		bPerfect = true;
		Stock = Cap;
		GuardPosedAt = -100.0;
		if (Config.ParryStunS > 0.f && Attacker != 0)
		{
			World->Stun(Attacker, Config.ParryStunS);
		}
		FeelTarget().Trauma += ShakePerfectGuard;
		Cue(TEXT("perfect_guard"));
	}
	FBSBrecheEventData& E = Emit(EBSBrecheEvent::GuardHit);
	E.bFlag = bPerfect;
	E.Ratio = Cap > 0.f ? Stock / Cap : 0.f;
	EmitSound(TEXT("parry"), TEXT("breche_parade"), Position);
	const float Gained = GuardArmorAfter(GuardArmorValue, Config.GuardArmorStep, Config.GuardArmorCap,
		StatOr(TEXT("guard_armor_add"), 0.f));
	if (Gained > GuardArmorValue)
	{
		SetGuardArmor(Gained);
		Emit(EBSBrecheEvent::GuardArmor).Ratio = Gained;
	}
}

void FBSBrecheKit::SetGuardArmor(float Value)
{
	// Un seul modificateur, remplacé à chaque gain ; il dure toute la partie et nourrit Acier résonant
	static const TCHAR* const Source = TEXT("breche_guard_armor");
	GuardArmorValue = FMath::Max(Value, 0.f);
	Stats.RemoveSource(FString(Source));
	if (GuardArmorValue > 0.f)
	{
		Stats.AddModifier(TEXT("armor"), EBSStatLayer::Flat, GuardArmorValue, FString(Source));
	}
	Body.SetArmor(Stats.Get(TEXT("armor")));
}

// ---------------------------------------------------------------------------------------------------------------------
// Bélier (dash)

bool FBSBrecheKit::RamReady(bool bGrounded) const
{
	return !Body.IsDashing() && !Body.IsStaggered() && UltWindupLeft < 0 && PlungeRecover <= 0 && !bPlunging
		&& Body.GetDash().CanStart(bGrounded, Body.IsStaggered());
}

void FBSBrecheKit::StartRam(const FBSBrecheTickInput& In)
{
	const FVector Dir = FlatNormal(In.MoveDir, FlatNormal(FacingDir, FVector(1, 0, 0)));
	FBSDashModel& Dash = Body.GetDash();
	Dash.Speed = Config.RamSpeed * StatOr(TEXT("dash_speed_mult"), 1.f);
	Dash.DurationTicks = Config.RamTicks;
	if (!Body.TryDash(Dir, In.bGrounded, StatOr(TEXT("dash_cooldown_mult"), 1.f)))
	{
		return;
	}
	CancelCharge();
	CancelAttack(true);
	RamDir = Dir;
	FacingDir = Dir;
	RamPrevious = In.Position;
	bRamArmed = false;
	RamHits.Reset();
	// Bélier blindé : un dash en garde emporte le stock (× stock_mult) et ferme la garde
	RamStock = 0.f;
	if (GuardLeft > 0.f)
	{
		RamStock = Stock * Config.ArmoredRamStockMult;
		Stock = 0.f;
		RiposteUntil = -100.0;
		CloseGuard();
		bRamArmed = true;
		Cue(TEXT("armored_ram"));
	}
	FBSBrecheEventData& E = Emit(EBSBrecheEvent::RamStart);
	E.Dir = Dir;
	E.bFlag = RamStock > 0.f;
	EmitSound(TEXT("dash"), TEXT("dash"), Position);
}

void FBSBrecheKit::RamSegment(const FVector& From, const FVector& To)
{
	const FVector Chest(0, 0, RamChestHeight);
	TArray<uint64> Found;
	World->QuerySweep(From + Chest, To + Chest, Config.RamHitRadius, Found);
	const FVector Dir = FlatNormal(To - From, RamDir);
	for (const uint64 Id : Found)
	{
		if (RamHits.Contains(Id))
		{
			continue;
		}
		RamHits.Add(Id);
		FImpact Impact;
		Impact.Damage = Config.RamDamage * StatOr(TEXT("ram_damage_mult"), 1.f);
		Impact.Knockback = Config.RamKnockback;
		Impact.Tag = TEXT("breche_belier");
		if (KitHit(Id, Impact, From - Dir * RamOriginBack).Final > 0)
		{
			FVector Feet = To;
			World->TargetFeet(Id, Feet);
			FBSBrecheEventData& E = Emit(EBSBrecheEvent::RamHit);
			E.From = World->FloorPoint(Feet);
			E.Dir = Dir;
			EmitSound(TEXT("impact"), TEXT("breche_coup"), Feet);
			FeelTarget().Trauma += ShakeRamHit;
		}
	}
}

void FBSBrecheKit::EndRam(const FBSBrecheTickInput& In, FVector& V)
{
	Emit(EBSBrecheEvent::RamEnd).Dir = RamDir;
	if (!bRamArmed)
	{
		// `end_dash` : on garde l'élan à la vitesse de course
		const FVector Keep = RamDir * (Config.Body.MoveSpeed * StatOr(TEXT("move_speed_mult"), 1.f));
		V = FVector(Keep.X, Keep.Y, V.Z);
		return;
	}
	bRamArmed = false;
	V = FVector(0, 0, V.Z);
	PlungeRecover = Config.RamWaveRecoverTicks;
	if (Config.bRamCooldownAfterRecover)
	{
		FBSDashModel& Dash = Body.GetDash();
		Dash.CooldownTicksLeft += Config.RamWaveRecoverTicks;
		Dash.CooldownTicksTotal += Config.RamWaveRecoverTicks;
	}
	// Onde d'arrivée (`ram_burst`) ; le stock d'un Bélier blindé s'ajoute aux dégâts
	FImpact Impact;
	Impact.Damage = Config.RamWaveDamage * StatOr(TEXT("ram_damage_mult"), 1.f) + RamStock;
	Impact.Knockback = Config.RamWaveKnockback;
	Impact.Tag = RamStock > 0.f ? TEXT("belier_blinde") : TEXT("dash_attack");
	Impact.bArea = true;
	StartWave(World->FloorPoint(In.Position), Config.RamWaveRadius * StatOr(TEXT("ram_wave_mult"), 1.f), RamWaveS,
		Impact, 0.35f, NewRegistry());
	RamStock = 0.f;
	EmitSound(TEXT("quake"), TEXT("breche_coup"), In.Position);
	EmitSound(TEXT("shockwave"), TEXT("breche_shockwave"), In.Position);
	FeelTarget().Trauma += ShakeRamWave;
}

// ---------------------------------------------------------------------------------------------------------------------
// Mur d'acier → Poussée des remparts

void FBSBrecheKit::TickCharge(const FBSBrecheTickInput& In)
{
	if (In.bAttackPressed)
	{
		// Le clic qui commence le maintien doit partir du sol, hors bélier, chute ou coup spécial
		HeldTicks = 0;
		bHoldEligible = In.bGrounded && !Body.IsDashing() && !bPlunging;
	}
	if (!In.bAttackHeld)
	{
		HeldTicks = 0;
		if (bCharging)
		{
			const float Ratio = ChargeRatio(ChargeTicks, Config.ChargeMinTicks, Config.ChargeFullTicks);
			if (Ratio < 0.f)
			{
				CancelCharge();
			}
			else
			{
				ReleasePush(Ratio, In);
			}
		}
		return;
	}
	++HeldTicks;
	if (bCharging)
	{
		const bool bKeep = !Body.IsDead() && !Body.IsStaggered() && !Body.IsDashing() && UltWindupLeft < 0;
		if (!bKeep)
		{
			CancelCharge();
			return;
		}
		++ChargeTicks;
		AttackDirection = AimFlat(In);
		if (ChargeTicks == Config.ChargeMinTicks)
		{
			Emit(EBSBrecheEvent::ChargeReady);
		}
		if (ChargeTicks == Config.ChargeFullTicks)
		{
			Emit(EBSBrecheEvent::ChargeFull);
			if (!Config.ChargeFullSound.IsEmpty())
			{
				FBSBrecheEventData& S = Emit(EBSBrecheEvent::Sound);
				S.Name = Config.ChargeFullSound;
				S.From = Position;
			}
		}
		return;
	}
	const bool bCanStart = bHoldEligible && HeldTicks >= Config.ChargeHoldTicks && In.bGrounded && !Body.IsDashing()
		&& !bPlunging && PlungeRecover <= 0 && !Body.IsStaggered() && UltWindupLeft < 0
		&& Runner.Phase != FBSAttackRunner::EPhase::Windup && Runner.Phase != FBSAttackRunner::EPhase::Active;
	if (bCanStart)
	{
		CancelAttack(false);
		Runner.CloseCombo();
		bCharging = true;
		ChargeTicks = 0;
		bHoldEligible = false;
		AttackDirection = AimFlat(In);
		Emit(EBSBrecheEvent::ChargeStart).Dir = AttackDirection;
	}
}

void FBSBrecheKit::CancelCharge()
{
	if (bCharging)
	{
		bCharging = false;
		ChargeTicks = 0;
		Emit(EBSBrecheEvent::ChargeCancel);
	}
	bHoldEligible = false;
}

void FBSBrecheKit::ReleasePush(float Ratio, const FBSBrecheTickInput& In)
{
	bCharging = false;
	ChargeTicks = 0;
	const FVector Forward = AimFlat(In);
	AttackDirection = Forward;
	FacingDir = Forward;
	const float Reach = Lerp(Config.PushReachMin, Config.PushReachMax, Ratio);
	FImpact Impact;
	Impact.Damage = Lerp(Config.PushDamageMin, Config.PushDamageMax, Ratio);
	Impact.Knockback = Lerp(Config.PushKnockbackMin, Config.PushKnockbackMax, Ratio);
	Impact.Tag = TEXT("poussee");
	Impact.bNoCrit = true;
	TArray<uint64> Found;
	World->QueryWedge(In.Position, Forward, Reach, Config.PushHalfAngleDeg, Found);
	int32 Hits = 0;
	const int32 Reg = NewRegistry();
	for (const uint64 Id : Found)
	{
		Registries[Reg].Ids.Add(Id);
		if (KitHit(Id, Impact, In.Position).Final > 0)
		{
			++Hits;
		}
	}
	FBSBrecheEventData& E = Emit(EBSBrecheEvent::Push);
	E.Dir = Forward;
	E.Radius = Reach;
	E.Ratio = Ratio;
	E.Step = Hits;
	EmitSound(TEXT("thrust"), TEXT("breche_thrust"), Position);
	FeelTarget().Trauma += ShakePushBase + ShakePushRatio * Ratio;
	if (Hits > 0)
	{
		FeelTarget().HitstopMs = FMath::Max(FeelTarget().HitstopMs, Config.HitstopHeavyMs);
	}
	PlungeRecover = Config.PushRecoverTicks;
	if (Ratio >= 1.f)
	{
		RuptureTicks = Config.ChargedRuptureWindowTicks;
	}
}

// ---------------------------------------------------------------------------------------------------------------------
// Saut, Bond du bélier, Chute du rempart

bool FBSBrecheKit::CanJump(bool bGrounded) const
{
	if (Body.IsDashing() && bRamArmed)
	{
		return false;
	}
	return !Body.IsStaggered() && UltWindupLeft < 0 && PlungeRecover <= 0 && !bPlunging
		&& (bGrounded || !Body.JumpedSinceFloor());
}

void FBSBrecheKit::DoJump(const FBSBrecheTickInput& In)
{
	const bool bWasAttacking = bAttacking;
	const bool bWindowOpen = Runner.ComboWindowLeft > 0 && !Body.IsDashing();
	if (Body.IsDashing())
	{
		// Saut pendant un bélier non armé : il s'arrête là
		Body.GetDash().Stop();
		Emit(EBSBrecheEvent::RamEnd).Dir = RamDir;
	}
	Body.MarkJumped();
	FVector V = In.Velocity;
	V.Z = Config.Body.JumpVelocity * StatOr(TEXT("jump_velocity_mult"), 1.f);
	Emit(EBSBrecheEvent::Jump);
	if (bCharging)
	{
		CancelCharge();
	}
	else if (In.bGrounded && (bWasAttacking || bWindowOpen))
	{
		// Bond du bélier (`hero_moves.gd > on_jump`) : dans la direction voulue, sinon vers le viseur
		const FVector Forward = AimFlat(In);
		const FVector Dir = Flat(In.MoveDir).SizeSquared() > 0.01 ? FlatNormal(In.MoveDir, Forward) : Forward;
		if (FVector::DotProduct(Dir, Forward) >= Config.LeapMinForwardDot)
		{
			V.X = Dir.X * Config.LeapSpeed;
			V.Y = Dir.Y * Config.LeapSpeed;
			FacingDir = Dir;
			Emit(EBSBrecheEvent::Leap).Dir = Dir;
		}
	}
	Move.Velocity = V;
	Move.bOverrideZ = true;
	Move.bJumped = true;
}

void FBSBrecheKit::StartPlunge(const FBSBrecheTickInput& In)
{
	CancelAttack(false);
	bPlunging = true;
	PlungeDir = AimFlat(In);
	FacingDir = PlungeDir;
	// Ancre de rempart : une convergence récente marque le point d'où partira la faille
	bHasAnchor = ClockSeconds - LastConvergenceAt <= Config.AnchorWindowS;
	Anchor = LastConvergencePoint;
	Move.Velocity = FVector(In.Velocity.X * PlungeKeepHorizontal, In.Velocity.Y * PlungeKeepHorizontal, -Config.PlungeFallSpeed);
	Move.bOverrideZ = true;
	Emit(EBSBrecheEvent::PlungeStart).Dir = PlungeDir;
	EmitSound(TEXT("plunge"), TEXT("breche_plunge"), Position);
}

void FBSBrecheKit::LandPlunge(const FBSBrecheTickInput& In)
{
	bPlunging = false;
	PlungeRecover = Config.PlungeRecoverTicks;
	const FVector Feet = World->FloorPoint(In.Position);
	FImpact Circle;
	Circle.Damage = Config.PlungeDamage;
	Circle.Knockback = Config.PlungeKnockback;
	Circle.Tag = TEXT("plunge");
	Circle.bArea = true;
	Circle.bNoCrit = true;
	TArray<uint64> Found;
	World->QueryDisc(Feet, Config.PlungeRadius, Found);
	const int32 CircleReg = NewRegistry();
	int32 Hits = 0;
	for (const uint64 Id : Found)
	{
		Registries[CircleReg].Ids.Add(Id);
		if (KitHit(Id, Circle, Feet).Final > 0)
		{
			++Hits;
		}
	}
	FBSBrecheEventData& Land = Emit(EBSBrecheEvent::PlungeLand);
	Land.From = Feet;
	Land.Radius = Config.PlungeRadius;

	// Faille en ligne : depuis l'ancre de rempart (×2, à moins de max_distance) ou depuis le bord du cercle
	FImpact Line;
	Line.Damage = Config.LineDamage;
	Line.Knockback = Config.LineKnockback;
	Line.Tag = TEXT("faille_ligne");
	Line.bArea = true;
	Line.bNoCrit = true;
	FVector LineFrom = Feet;
	float StartDist = Config.PlungeRadius;
	const bool bAnchored = bHasAnchor && Flat(Anchor - Feet).Size() <= Config.AnchorMaxDistance;
	if (bAnchored)
	{
		LineFrom = Anchor;
		StartDist = 0.f;
		Line.Damage *= Config.AnchorDamageMult;
		Line.Tag = TEXT("ancre_rempart");
		Cue(TEXT("rupture_anchor"));
	}
	bHasAnchor = false;
	const FVector Dir = PlungeDir;
	const float Length = StartDist + Config.LineLength;
	TArray<uint64> InBox;
	World->QueryBox(LineFrom, Dir, Length, Config.LineHalfWidth, InBox);
	for (const uint64 Id : InBox)
	{
		if (Registries[CircleReg].Has(Id))
		{
			continue;
		}
		FVector TF;
		if (!World->TargetFeet(Id, TF) || FVector::DotProduct(Flat(TF - LineFrom), Dir) < StartDist)
		{
			continue;
		}
		if (KitHit(Id, Line, LineFrom).Final > 0)
		{
			++Hits;
		}
	}
	FBSBrecheEventData& L = Emit(EBSBrecheEvent::PlungeLine);
	L.From = LineFrom + Dir * StartDist;
	L.Dir = Dir;
	L.Radius = Config.LineLength;
	L.bFlag = bAnchored;
	FeelTarget().Trauma += ShakePlungeLand;
	EmitSound(TEXT("quake"), TEXT("breche_plunge"), Feet);
	if (Hits > 0)
	{
		// La chute qui touche ouvre le coup 2 du combo
		Step = 1;
		Runner.Cancel(true);
		Runner.ComboWindowLeft = FMath::Max(Runner.ComboWindowLeft, Config.PlungeRecoverTicks + PlungeFollowUpExtraTicks);
		Cue(TEXT("plunge_followup"));
		FeelTarget().HitstopMs = FMath::Max(FeelTarget().HitstopMs, Config.HitstopHeavyMs);
	}
	Move.Velocity = FVector(0, 0, In.Velocity.Z);
}

// ---------------------------------------------------------------------------------------------------------------------
// Ultime : « Citadelle de Faille »

void FBSBrecheKit::TryUltimate(const FBSBrecheTickInput& In)
{
	if (Body.IsStaggered() || !Gauge.IsFull() || UltWindupLeft >= 0 || PlungeRecover > 0 || Body.IsDashing() || bPlunging)
	{
		return;
	}
	CancelCharge();
	Gauge.Consume();
	UltWindupLeft = static_cast<int32>(Config.UltWindup * 60.f + 1e-3f);
	CancelAttack(false);
	FacingDir = AimFlat(In);
	Move.Velocity = FVector(0, 0, In.Velocity.Z);
	Emit(EBSBrecheEvent::UltWindup).Duration = Config.UltWindup;
	EmitSound(TEXT("ult_windup"), TEXT("ultimate"), Position);
}

void FBSBrecheKit::ReleaseUltimate(const FBSBrecheTickInput& In)
{
	KitInvulnTicks = FMath::Max(KitInvulnTicks, SecondsToTicks(Config.UltInvulnerability - Config.UltWindup));
	const float Charged = StatOr(TEXT("citadel_stock_mult"), 0.f);
	const bool bBastion = Config.BastionWalls > 0 && GuardLeft > 0.f && Stock >= Config.BastionMinStock;
	const float Damage = Config.UltDamage + Stock * (Charged + Config.UltStockRatio);
	if (GuardLeft > 0.f)
	{
		CloseGuard();
	}
	Stock = 0.f;
	const FVector Center = World->FloorPoint(In.Position);
	const float Radius = Config.UltDistance * StatOr(TEXT("seisme_radius_mult"), 1.f);
	if (SpecialCount(TEXT("citadel_gravity")) > 0)
	{
		// Citadelle inversée : attire depuis pull_radius_mult × rayon, puis vague qui étourdit sans repousser
		TArray<uint64> Found;
		World->QueryDisc(Center, Radius * Config.GravityPullRadiusMult, Found);
		for (const uint64 Id : Found)
		{
			if (ClearToTarget(Center + FVector(0, 0, TargetTorsoHeight), Id))
			{
				World->PullToward(Id, Center, Config.GravityForce);
			}
		}
		bCitadelPending = true;
		CitadelReleaseAt = ClockSeconds + Config.GravityDelayS;
		CitadelCenter = Center;
		CitadelRadius = Radius;
		CitadelDamage = Damage;
		FBSBrecheEventData& P = Emit(EBSBrecheEvent::CitadelPull);
		P.From = Center;
		P.Radius = Radius;
		P.Duration = Config.GravityDelayS;
	}
	else
	{
		FImpact Impact;
		Impact.Damage = Damage;
		Impact.Knockback = Config.UltKnockback;
		Impact.Tag = TEXT("citadelle");
		Impact.bSkill = true;
		Impact.bArea = true;
		StartWave(Center, Radius, Config.UltWaveTime, Impact, 1.f, NewRegistry());
	}
	if (bBastion)
	{
		Bastion.Reset();
		const FVector Dir = FlatNormal(AimFlat(In), FVector(1, 0, 0));
		const int32 Count = FMath::Max(Config.BastionWalls, 1);
		FBSBrecheEventData& B = Emit(EBSBrecheEvent::BastionRaise);
		B.From = Center;
		B.Dir = Dir;
		B.Step = Count;
		B.Radius = Config.BastionDistance;
		B.Duration = Config.BastionDurationS;
		for (int32 I = 0; I < Count; ++I)
		{
			FBastionWall W;
			W.Dir = BSHitGeometry::RotateYaw(Dir, 360.f * static_cast<float>(I) / static_cast<float>(Count));
			W.Center = World->FloorPoint(Center + W.Dir * Config.BastionDistance);
			Bastion.Add(W);
		}
		BastionLeft = Config.BastionDurationS;
		Cue(TEXT("bastion"));
	}
	if (Charged > 0.f)
	{
		// Citadelle chargée : Brèche reste en garde pour encaisser la riposte (stock du prochain lancer)
		OpenGuard(Config.UltChargedGuardTime);
	}
	FBSBrecheEventData& R = Emit(EBSBrecheEvent::UltRelease);
	R.From = Center;
	R.Radius = Radius;
	R.Ratio = Damage;
	EmitSound(TEXT("ult_release"), TEXT("boss_slam"), Center);
	FeelTarget().Trauma += ShakeUltimate;
}

void FBSBrecheKit::TickBastion()
{
	if (Bastion.Num() == 0)
	{
		return;
	}
	BastionLeft -= TickSeconds;
	if (BastionLeft <= 0.f)
	{
		Bastion.Reset();
		BastionLeft = 0.f;
		Emit(EBSBrecheEvent::BastionFall);
		return;
	}
	for (const FBastionWall& W : Bastion)
	{
		// Chaque mur détruit les orbes ennemies dans sa boîte (largeur × épaisseur)
		const FVector Side = BSHitGeometry::RotateYaw(W.Dir, 90.f);
		World->BlockProjectilesInBox(W.Center - Side * (Config.BastionWidth * 0.5f), Side, Config.BastionWidth,
			Config.BastionThickness * 0.5f);
	}
}

// ---------------------------------------------------------------------------------------------------------------------
// Coups reçus

FBSHeroHurtResult FBSBrecheKit::ReceiveHit(const FBSHeroIncomingHit& Hit)
{
	FBSHeroHitContext Ctx;
	Ctx.bAttacking = bAttacking;
	Ctx.bKitInvulnerable = UltWindupLeft >= 0 || KitInvulnTicks > 0;
	const bool bGuarding = GuardLeft > 0.f;
	// Mur d'acier : seuls les coups d'ennemis (source connue ou orbe) de face sont bloqués
	float Front = 1.f;
	if (bCharging && !Hit.bSoft && (Hit.SourceId != 0 || Hit.bFromProjectile))
	{
		Front = FrontBlockMultiplier(Hit.HeroPosition, FacingDir, Hit.From, Config.ChargeFrontHalfAngleDeg, Config.ChargeFrontBlock);
	}
	Ctx.IncomingMult = (bGuarding ? Config.GuardDamageMult : 1.f) * StatOr(TEXT("damage_taken_mult"), 1.f) * Front;
	Ctx.bAbsorbNoReaction = bGuarding || Front < 1.f;

	FBSHeroHurtResult R = Body.ReceiveHit(Hit, Ctx);
	if (R.bEvaded || R.Taken <= 0)
	{
		return R;
	}
	Gauge.TakeDamage(static_cast<float>(R.Taken));
	if (bGuarding)
	{
		// `store_impact(max(base, dégâts))` : le stock se nourrit du coup avant l'armure
		StoreImpact(FMath::Max(R.BaseBeforeArmor, static_cast<float>(R.Taken)), Hit.bSoft, Hit.SourceId);
	}
	if (R.bStaggered)
	{
		CancelAttack(false);
		CancelCharge();
	}
	if (R.bDied)
	{
		Die();
	}
	// Arrêt et secousse du coup reçu : dans R (le composant les joue tout de suite, comme le Fantassin)
	return R;
}

void FBSBrecheKit::Die()
{
	CancelAttack(false);
	CancelCharge();
	if (GuardLeft > 0.f)
	{
		CloseGuard();
	}
	Stock = 0.f;
	bPlunging = false;
	PlungeRecover = 0;
	UltWindupLeft = -1;
	bCitadelPending = false;
	bRamArmed = false;
	if (Bastion.Num() > 0)
	{
		Bastion.Reset();
		Emit(EBSBrecheEvent::BastionFall);
	}
	Volleys.Reset();
	Waves.Reset();
}
