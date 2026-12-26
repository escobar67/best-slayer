#include "Hero/Breche/BSBrecheKit.h"

#include "Combat/BSCombatMath.h"
#include "Combat/BSHitGeometry.h"
#include "Hero/Common/BSFlatJson.h"

using namespace BSBrecheConst;

namespace
{
	/** Battement de la charge du Mur d'acier (`hero_moves.gd` : charge_ticks % 12). */
	constexpr int32 BrechePulseTicks = 12;

	int32 BrecheTicks(float Seconds)
	{
		return FMath::Max(0, FMath::RoundToInt(Seconds * 60.f));
	}

	FVector BrecheFlat(const FVector& V)
	{
		return FVector(V.X, V.Y, 0.0);
	}

	FVector BrecheFlatDir(const FVector& V, const FVector& Fallback)
	{
		const FVector F = BrecheFlat(V);
		return F.SizeSquared() > 1e-4 ? F.GetSafeNormal() : Fallback;
	}

	bool BrecheIsClosing(EBSBrecheEvent Type)
	{
		return Type == EBSBrecheEvent::GuardClose || Type == EBSBrecheEvent::ChargeCancel || Type == EBSBrecheEvent::AttackCancelled
			|| Type == EBSBrecheEvent::RamEnd || Type == EBSBrecheEvent::PlungeCancel || Type == EBSBrecheEvent::UltCancel
			|| Type == EBSBrecheEvent::BastionFall;
	}

	float BrecheLerp(float A, float B, float T)
	{
		return A + (B - A) * T;
	}

	FVector BrecheLerpV(const FVector& A, const FVector& B, float T)
	{
		return A + (B - A) * T;
	}

	/** Droite du repère (Unreal : lacet positif = à droite, Z en haut). */
	FVector BrecheRight(const FVector& Forward)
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
	const FVector ToSource = BrecheFlat(From - Pos);
	const FVector Face = BrecheFlat(FacingIn);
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

void FBSBrecheKit::Configure(const FBSBrecheConfig& InConfig, const FBSFlatJson& StatsJson, IBSBrecheWorld* InWorld)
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
	if (FBSStatValue* HealthStat = Stats.Find(TEXT("max_health")))
	{
		HealthStat->Def.Base = Config.Body.MaxHealth;
	}
	if (FBSStatValue* ResistStat = Stats.Find(TEXT("knockback_resist")))
	{
		ResistStat->Def.Base = Config.Body.KnockbackResist;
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

void FBSBrecheKit::SetFacing(const FVector& Dir)
{
	FacingDir = BrecheFlatDir(Dir, FacingDir);
	AttackDirection = FacingDir;
	BodyDir = FacingDir;
}

void FBSBrecheKit::Reset(float InvulnerabilityS, float HealthRatio)
{
	ResetInvulnerabilityS = InvulnerabilityS;
	ResetHealthRatio = HealthRatio;
	if (bInTick)
	{
		bResetPending = true; // les boucles du tick lisent encore volées, ondes et registres
		return;
	}
	ResetNow(false);
}

void FBSBrecheKit::ResetNow(bool bKeepTickEvents)
{
	bResetPending = false;
	// Fins déjà émises mais pas encore annoncées (mort, puis relance dans le même appel) : elles doivent sortir quand même
	TArray<FBSBrecheEventData> Closings;
	if (bKeepTickEvents)
	{
		for (const FBSBrecheEventData& E : Events) { if (BrecheIsClosing(E.Type)) { Closings.Add(E); } }
	}
	for (const FBSBrecheEventData& E : PendingEvents) { if (BrecheIsClosing(E.Type)) { Closings.Add(E); } }
	// Ce qui se voit doit être refermé : garde, charge, coup, bélier, Bastion (`roster_kit.gd > reset`)
	const bool bCloseGuard = GuardLeft > 0.f;
	const bool bCloseCharge = bCharging;
	const bool bCloseAttack = bAttacking;
	const bool bCloseRam = Body.IsDashing();
	const bool bCloseBastion = Bastion.Num() > 0;
	const bool bClosePlunge = bPlunging;
	const bool bCloseUlt = UltWindupLeft >= 0 || bCitadelPending;
	Body.Reset();
	Runner.Cancel(false);
	Events.Reset();
	Move = FBSCombatMoveOutput();
	Feedback = FBSHitFeedback();
	PendingEvents = Closings;
	PendingFeedback = FBSHitFeedback();
	bClearEffects = false;
	Step = 0;
	bAttacking = false;
	bAttackBuffered = false;
	bComboHitLive = false;
	bPlungeLink = false;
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
	FreezeTargets.Reset();
	WallSwing = 0.f;
	Body.SetArmor(Stats.Get(TEXT("armor")));
	if (ResetHealthRatio < 1.f)
	{
		// Le corps ne fait que borner ses PV à une baisse du plafond : on le baisse, puis on le rend
		const float Full = Body.GetMaxHealth();
		Body.SetMaxHealth(Full * FMath::Clamp(ResetHealthRatio, 0.01f, 1.f), false);
		Body.SetMaxHealth(Full, false);
	}
	if (ResetInvulnerabilityS > 0.f)
	{
		Body.GrantIframes(BrecheTicks(ResetInvulnerabilityS));
	}
	if (bCloseGuard) { Emit(EBSBrecheEvent::GuardClose).Dir = FacingDir; }
	if (bCloseCharge) { Emit(EBSBrecheEvent::ChargeCancel); }
	if (bCloseAttack) { Emit(EBSBrecheEvent::AttackCancelled); }
	if (bCloseRam) { Emit(EBSBrecheEvent::RamEnd).Dir = RamDir; }
	if (bClosePlunge) { Emit(EBSBrecheEvent::PlungeCancel); }
	if (bCloseUlt) { Emit(EBSBrecheEvent::UltCancel); }
	if (bCloseBastion) { Emit(EBSBrecheEvent::BastionFall); }
}

int32 FBSBrecheKit::ApplyItemStats(const FBSFlatJson& StatsJson, const TArray<FString>& Keys, const TArray<float>& Values,
	const FString& Source)
{
	const int32 N = Stats.ApplyItem(StatsJson, Keys, Values, Source);
	SyncStats();
	return N;
}

bool FBSBrecheKit::AddStatModifier(const FString& Stat, EBSStatLayer Layer, float Value, const FString& Source)
{
	const bool bAdded = Stats.AddModifier(Stat, Layer, Value, Source);
	SyncStats();
	return bAdded;
}

void FBSBrecheKit::RemoveItem(const FString& Source)
{
	Stats.RemoveSource(Source);
	SyncStats();
}

void FBSBrecheKit::SyncStats()
{
	// `stat_formulas.gd > apply_max_health_change` : les PV suivent une hausse, une baisse ne fait que les borner
	const float OldMax = Body.GetMaxHealth();
	const float NewMax = StatOr(TEXT("max_health"), Config.Body.MaxHealth);
	if (NewMax != OldMax)
	{
		Body.SetMaxHealth(NewMax, false);
		if (NewMax > OldMax)
		{
			Body.Heal(NewMax - OldMax);
		}
	}
	Body.SetArmor(StatOr(TEXT("armor"), Config.Armor));
	Body.SetKnockbackResist(StatOr(TEXT("knockback_resist"), Config.Body.KnockbackResist));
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
	D.From = Position; // par défaut, les pieds du héros ; chaque événement peut le préciser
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
	TickHeldWalls(BrecheFlat(In.Velocity).Size());
	bInTick = false;
	if (bResetPending)
	{
		ResetNow(true);
		return;
	}
	if (bClearEffects)
	{
		ClearEffects();
	}
}

void FBSBrecheKit::ClearEffects()
{
	// Mort au milieu d'un tick (l'explosion d'une cible tuée peut frapper en retour) : on attend la fin du tick,
	// les boucles des volées et des ondes sont peut-être en cours
	if (bInTick)
	{
		bClearEffects = true;
		return;
	}
	bClearEffects = false;
	if (Bastion.Num() > 0)
	{
		Bastion.Reset();
		BastionLeft = 0.f;
		Emit(EBSBrecheEvent::BastionFall);
	}
	Volleys.Reset();
	Waves.Reset();
	Registries.Reset();
}

void FBSBrecheKit::TickInner(const FBSBrecheTickInput& In)
{
	// Ce que les coups reçus entre deux ticks ont produit (parade, sursaut…) sort avec ce tick
	Events = PendingEvents;
	PendingEvents.Reset();
	Feedback = PendingFeedback;
	PendingFeedback = FBSHitFeedback();
	bInTick = true;
	FreezeTargets.Reset();
	Move = FBSCombatMoveOutput();
	Position = In.Position;
	BodyDir = In.bHasBodyDir ? BrecheFlatDir(In.BodyDir, FacingDir) : FacingDir;

	bool bOverrideZ = false;
	FVector V = Body.BeginTick(In.Velocity, In.bGrounded, bOverrideZ);
	// Seuls le dash et le saut ont une mémoire d'entrée (`tick_input_buffers`) : les autres appuis valent pour ce tick
	Body.OfferMoves(In.bDashPressed, In.bJumpPressed);
	KitInvulnTicks = FMath::Max(KitInvulnTicks - 1, 0);
	RuptureTicks = FMath::Max(RuptureTicks - 1, 0);

	if (World == nullptr)
	{
		Move.Velocity = V;
		Move.bOverrideZ = bOverrideZ;
		return;
	}

	// Fin du tick précédent, une fois le héros déplacé : segment et arrivée du bélier, réception de la chute
	if (Body.IsDashing())
	{
		RamSegment(RamPrevious, In.Position);
		RamPrevious = In.Position;
		if (Body.TickDash(In.bOnWall))
		{
			EndRam(In, V);
		}
	}
	if (bPlunging && In.bGrounded)
	{
		LandPlunge(In, V);
	}

	// `roster_kit.gd > tick` : garde, remparts, ondes, Bastion et Citadelle à retardement
	ClockSeconds += TickSeconds;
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
		StartWave(CitadelCenter, CitadelRadius, Config.UltWaveTime, Impact, 1.f, NewRegistry());
	}
	if (Volleys.Num() == 0 && Waves.Num() == 0)
	{
		Registries.Reset();
	}

	if (Body.IsDead())
	{
		Move.Velocity = Body.Steer(V, FVector(0, 0, 0), 0.f, In.bGrounded);
		Move.bOverrideZ = bOverrideZ;
		return;
	}

	// Garde : expiration (lancer automatique avec un stock)
	if (GuardLeft > 0.f)
	{
		GuardLeft = FMath::Max(GuardLeft - TickSeconds, 0.f);
		if (GuardLeft <= 0.f)
		{
			if (Config.bAutoThrow && (Stock > 0.f || Config.ClickThrowsS > 0.f))
			{
				ThrowGuard(AimFlat(In), false);
			}
			else
			{
				Stock = 0.f;
				CloseGuard();
			}
		}
	}

	// Récupération (Poussée, onde du bélier, réception), puis préparation de l'ultime
	PlungeRecover = FMath::Max(PlungeRecover - 1, 0);
	if (UltWindupLeft >= 0)
	{
		--UltWindupLeft;
		if (UltWindupLeft < 0)
		{
			ReleaseUltimate(In);
		}
	}

	// Ordre de `hero_tick.gd` : charge, attaque, compétence, ultime, puis saut, chute et dash. Un clic refusé est perdu ;
	// un clic du même tick que le bélier l'arme.
	FBSHeroReflex& Reflex = Body.Reflex;
	Reflex.BeginTick(Body.IsStaggered() || bPlunging || PlungeRecover > 0, In.bGrounded);
	TickCharge(In);
	const bool bRamInput = (In.bDashPressed || Reflex.IsHeld(EBSHeroAction::Dash)) && RamReady(In.bGrounded);
	if (In.bAttackPressed && bAttacking && !bRamInput && Reflex.ClickInSwing())
	{
		bAttackBuffered = true; // clic juste : gardé jusqu'à la fin du coup, même long
		Reflex.ForgetPress();
	}
	else if (!bRamInput && Reflex.Take(EBSHeroAction::Attack, In.bAttackPressed, AttackAnswer(In)))
	{
		RequestAttack(In, V);
	}
	const bool bHeldUp = Body.IsStaggered() || UltWindupLeft >= 0 || PlungeRecover > 0 || Body.IsDashing();
	if (Reflex.Take(EBSHeroAction::Skill, In.bSkillPressed, bHeldUp ? EBSPressAnswer::Wait
		: GuardLeft > 0.f ? EBSPressAnswer::Now : Reflex.Within(Body.SkillTicks())))
	{
		TrySkill(In);
	}
	if (Reflex.Take(EBSHeroAction::Ultimate, In.bUltimatePressed, !Gauge.IsFull() ? EBSPressAnswer::Never
		: bHeldUp || bPlunging ? EBSPressAnswer::Wait : EBSPressAnswer::Now))
	{
		TryUltimate(In, V);
	}

	if (Body.IsDashing())
	{
		if (Body.JumpBuffer.IsPending() && CanJump(In.bGrounded) && !bRamArmed)
		{
			// Saut pendant un bélier non armé : il s'arrête là, l'élan retombe à la vitesse de course
			Body.GetDash().Stop();
			ExitRam(V);
			DoJump(In, V);
			bOverrideZ = true;
		}
		else
		{
			V = Body.DashVelocity();
			V.Z = 0.0;
			bOverrideZ = true;
		}
	}
	else
	{
		ProcessSwing(In, V);
		if (Body.JumpBuffer.IsPending() && CanJump(In.bGrounded))
		{
			DoJump(In, V);
			bOverrideZ = true;
		}
		V = Body.Steer(V, In.MoveDir, MoveFactor(), In.bGrounded);
		if (bAttacking && In.bGrounded)
		{
			Reflex.ApplyStep(V, AttackDirection, BrecheFlat(In.MoveDir) * (Body.GetConfig().MoveSpeed * MoveFactor()), Runner, In.StepRoomM);
		}
		if (bPlunging)
		{
			V.Z = -Config.PlungeFallSpeed;
			bOverrideZ = true;
		}
		if (Body.DashBuffer.IsPending() && RamReady(In.bGrounded))
		{
			CancelAttack();
			StartRam(In);
			V = Body.DashVelocity();
			V.Z = 0.0;
			bOverrideZ = true;
			if (bRamInput && In.bAttackPressed)
			{
				RequestAttack(In, V);
			}
		}
	}
	Body.SettleMoves(In.bDashPressed, In.bJumpPressed);
	UpdateFacing(In);
	Move.Velocity = V;
	Move.bOverrideZ = bOverrideZ;
}

void FBSBrecheKit::UpdateFacing(const FBSBrecheTickInput& In)
{
	// `hero_tick.gd > update_body_rotation` : charge (viseur), bélier, coup en cours, sinon l'entrée
	if (bCharging)
	{
		AttackDirection = AimFlat(In);
		FacingDir = AttackDirection;
	}
	else if (Body.IsDashing())
	{
		FacingDir = RamDir;
	}
	else if (bAttacking)
	{
		FacingDir = AttackDirection;
	}
	else if (BrecheFlat(In.MoveDir).SizeSquared() > 0.01)
	{
		FacingDir = BrecheFlatDir(In.MoveDir, FacingDir);
	}
}

// ---------------------------------------------------------------------------------------------------------------------
// Combo : « Droite, gauche, rupture »

bool FBSBrecheKit::ClickThrows() const
{
	return Config.ClickThrowsS > 0.f && GuardLeft > 0.f && ClockSeconds - GuardPosedAt >= static_cast<double>(Config.ClickThrowsS)
		&& !Body.IsDead() && !Body.IsStaggered() && !Body.IsDashing() && !bCharging && UltWindupLeft < 0 && PlungeRecover <= 0;
}

EBSPressAnswer FBSBrecheKit::AttackAnswer(const FBSBrecheTickInput& In) const
{
	if (ClickThrows())
	{
		return EBSPressAnswer::Now; // le combo reprend par le lancer : un joueur lent ne perd plus la garde entière
	}
	if (Body.IsDead() || bCharging || (GuardLeft > 0.f && !Body.IsDashing()))
	{
		return EBSPressAnswer::Never; // en garde, le clic ne sert à rien : rien à garder
	}
	const bool bRupture = RuptureTicks > 0 && In.bGrounded && !bAttacking && !Body.IsStaggered();
	if (Body.IsDashing() || bRupture)
	{
		return EBSPressAnswer::Now;
	}
	if (Body.IsStaggered() || bPlunging || PlungeRecover > 0 || UltWindupLeft >= 0)
	{
		return EBSPressAnswer::Wait;
	}
	const bool bPlungeNow = !In.bGrounded && !Body.Reflex.IsThrownUp() && Body.TicksSinceFloor() >= PlungeAirborneTicks && Runner.Phase == FBSAttackRunner::EPhase::Recovery;
	return !bAttacking || bPlungeNow || Runner.TicksLeft() <= 1 ? EBSPressAnswer::Now : EBSPressAnswer::Wait;
}

void FBSBrecheKit::RequestAttack(const FBSBrecheTickInput& In, FVector& V)
{
	const bool bDashing = Body.IsDashing();
	if (ClickThrows())
	{
		ThrowGuard(AimFlat(In), true);
		WallSwing = 1.f;
		return;
	}
	// Rupture chargée : clic juste après une Poussée pleine, au sol → coup 3 (convergence) tout de suite
	if (RuptureTicks > 0 && !Body.IsDead() && !Body.IsStaggered() && In.bGrounded && !bAttacking && !bDashing)
	{
		RuptureTicks = 0;
		PlungeRecover = 0;
		Step = 1;
		Runner.ComboWindowLeft = FMath::Max(Runner.ComboWindowLeft, 1);
		StartSwing(In);
		Cue(TEXT("charged_rupture"));
		return;
	}
	if (Body.IsDead() || Body.IsStaggered() || bPlunging || PlungeRecover > 0 || UltWindupLeft >= 0 || bCharging
		|| (GuardLeft > 0.f && !bDashing))
	{
		return;
	}
	if (bDashing)
	{
		// Clic pendant le bélier : il s'arme une fois (onde à l'arrivée)
		if (!bRamArmed)
		{
			bRamArmed = true;
			WallSwing = 1.f;
			Cue(TEXT("ram_armed"));
		}
		return;
	}
	// En l'air : chute du rempart, aussi depuis la récupération d'un coup
	if (!In.bGrounded && !Body.Reflex.IsThrownUp() && Body.TicksSinceFloor() >= PlungeAirborneTicks
		&& (!bAttacking || Runner.Phase == FBSAttackRunner::EPhase::Recovery))
	{
		StartPlunge(In, V);
		return;
	}
	if (bAttacking)
	{
		// Clic gardé seulement dans la mémoire d'entrée avant la fin du coup
		if (Runner.TicksLeft() <= Config.Body.InputBufferTicks())
		{
			bAttackBuffered = true;
		}
		return;
	}
	StartSwing(In);
}

void FBSBrecheKit::StartSwing(const FBSBrecheTickInput& In)
{
	bAttackBuffered = false;
	bPlungeLink = false;
	Step = Runner.ComboWindowLeft > 0 ? (Step + 1) % 3 : 0;
	Runner.CloseCombo();
	bAttacking = true;
	bComboHitLive = true;
	const bool bFinisher = Step == 2;
	Runner.Start(BSCombatMath::ScaledPhases(bFinisher ? Config.FinisherPhases : Config.Phases,
		StatOr(TEXT("attack_speed_mult"), 1.f)));
	AttackDirection = BSHitGeometry::DirFromYaw(In.bHasSwingYaw ? In.SwingYawDeg : In.AimYawDeg);
	// On frappe vers le viseur, en hauteur aussi (`AimRules.vector(strike_yaw, aim_pitch)`)
	const float Pitch = FMath::DegreesToRadians(FMath::Clamp(In.AimPitchDeg, -89.f, 89.f));
	StrikeDirection = AttackDirection * FMath::Cos(Pitch) + FVector(0, 0, FMath::Sin(Pitch));
	FacingDir = AttackDirection;
	Body.Reflex.SwingStarted(bFinisher);
	Body.Reflex.PlanStep(bFinisher, Runner.Phases[1]);
	BodyDir = AttackDirection; // le corps se tourne net : les remparts partent de sa nouvelle pose
	WallSwing = 1.f;
	FBSBrecheEventData& D = Emit(EBSBrecheEvent::SwingStart);
	D.Step = Step;
	D.Dir = AttackDirection;
}

void FBSBrecheKit::ProcessSwing(const FBSBrecheTickInput& In, FVector& V)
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
		Body.Reflex.SwingStruck();
		Impact.Damage = Config.ComboDamage[Step] * Body.Reflex.Factor();
		Impact.Swing = Body.Reflex.CurrentSwing();
		Impact.bTemper = Body.Reflex.IsTempered();
		Impact.Knockback = Config.ComboKnockback[Step];
		Impact.Tag = Step == 2 ? TEXT("finisher") : TEXT("combo");
		int32 Sides = Step == 0 ? 2 : 1;
		const float RangeMult = StatOr(TEXT("rempart_range_mult"), 1.f);
		if (Step == 2)
		{
			Sides = 3;
			Impact.bConvergence = true;
			Impact.ConvergenceDistance = Config.Convergence * RangeMult;
			Impact.Radius = Config.ShockRadius * (Config.bShockFollowsRange ? RangeMult : 1.f);
		}
		LaunchRemparts(StrikeDirection, Config.Range * RangeMult, Sides, Impact);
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
		Body.Reflex.SwingEnded();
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
				RequestAttack(In, V); // clic gardé pendant un coup, puis saut : chute du rempart
			}
		}
	}
}

void FBSBrecheKit::CancelAttack()
{
	// `hero_attack.gd > cancel` : le combo survit si le coup coupé n'était pas la Rupture ; hors coup, la fenêtre se ferme
	const bool bKeepCombo = bAttacking && Step != 2;
	if (bAttacking)
	{
		Emit(EBSBrecheEvent::AttackCancelled);
	}
	Body.Reflex.Interrupted(false);
	bAttacking = false;
	bAttackBuffered = false;
	bPlungeLink = false;
	Runner.Cancel(bKeepCombo);
}

void FBSBrecheKit::LaunchRemparts(const FVector& Dir, float Reach, int32 SideMask, const FImpact& Impact)
{
	const FVector D = Dir.SizeSquared() > 1e-4 ? Dir.GetSafeNormal() : FacingDir;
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
		Path.Start = HeldPose(Side, Position, BodyDir, 1.f); // là où est le bouclier, élan du bras compris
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
		FVolley& Volley = Volleys[Index]; // stable pendant la boucle : rien n'ajoute ni n'efface de volée ici
		const float Previous = Volley.Elapsed;
		Volley.Elapsed = Previous + TickSeconds;
		const float Progress = FMath::Clamp(Volley.Elapsed / RempartOutboundS, 0.f, 1.f);
		if (Previous < RempartOutboundS)
		{
			const float Width = Volley.Impact.bSkill ? SkillSweepRadius : ComboSweepRadius;
			for (FPath& Path : Volley.Paths)
			{
				const FVector Next = BrecheLerpV(Path.Start, Path.End, Progress);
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
				StartWave(Center, Volley.Impact.Radius, ConvergenceWaveS, WaveImpact, ConvergenceFractures, Volley.Registry);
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
	return World->HasClearLineTo(Origin, Feet + FVector(0, 0, TargetTorsoHeight), Id);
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
	Hit.Blow = Impact.Swing;
	// `_breche_hit` et `_hit` frappent en « faille » (sans armure) ; Poussée, chute et faille en ligne restent physiques
	Hit.DamageType = Impact.bPhysical ? TEXT("physique") : TEXT("faille");
	Hit.bArea = Impact.bArea || Impact.bSkill || Impact.bConvergence || Impact.Tag == TEXT("dash_attack");
	Hit.bSkill = Impact.bSkill;
	Hit.bCanCrit = !Impact.bNoCrit;
	Hit.bCadenced = Impact.Tag == TEXT("combo") || Impact.Tag == TEXT("finisher");
	const FBSKitHitResult R = World->ApplyHit(Id, Hit);
	if (R.Final > 0)
	{
		if (R.bInterrupted)
		{
			// Le recul a coupé la préparation de l'ennemi (R7) : `_on_combat_interrupted`
			Gauge.Gain(FBSUltimateGauge::EEvent::Interrupt);
		}
		Gauge.GainHit(Impact.Tag);
		if (R.bKilled)
		{
			Gauge.Gain(FBSUltimateGauge::EEvent::Kill);
		}
		Body.SpendEmpowered();
	}
	return R;
}

void FBSBrecheKit::CreditItemHit(const FString& Tag, bool bKilled)
{
	if (Body.IsDead()) { return; }
	Gauge.GainHit(Tag);
	if (bKilled) { Gauge.Gain(FBSUltimateGauge::EEvent::Kill); }
}

bool FBSBrecheKit::HitOnce(uint64 Id, int32 Registry, const FImpact& Impact, const FVector& Origin, bool bStruck)
{
	// Aucune référence gardée au-delà de l'appel au monde : un coup peut en provoquer un autre qui ajoute un registre
	if (Registries[Registry].Has(Id))
	{
		return false;
	}
	Registries[Registry].Ids.Add(Id);
	const int32 Before = Registries[Registry].Ids.Num() - 1;
	const bool bFirst = Before == 0;
	FImpact Struck = Impact;
	if (Impact.bConvergence || Impact.bSkill || Impact.Tag == TEXT("citadelle"))
	{
		// Acier résonant : chaque ennemi pris par le même coup le fait sonner plus fort pour le suivant
		Struck.Damage *= 1.f + Config.ResonancePerHit * static_cast<float>(FMath::Min(Before, Config.ResonanceMax));
	}
	const FBSKitHitResult R = KitHit(Id, Struck, Origin);
	if (R.Final <= 0)
	{
		return false;
	}
	Body.Reflex.SwingTouched(Impact.Swing);
	if (Impact.StunS > 0.f)
	{
		World->Stun(Id, Impact.StunS);
	}
	// Force de frappe (revue AAA du 2026-11-25) : chaque rempart qui percute, et la première cible de chaque onde
	const bool bHeavy = Impact.bConvergence || Impact.bSkill || Impact.Tag == TEXT("dash_attack")
		|| Impact.Tag == TEXT("plunge") || Impact.Tag == TEXT("faille_ligne");
	if (bStruck || bFirst)
	{
		ImpactFeel(Impact.Tag == TEXT("citadelle") ? EFeel::Ultimate : Impact.bTemper ? EFeel::Temper : (bHeavy ? EFeel::Heavy : EFeel::Hit), Id);
	}
	if (bStruck)
	{
		FVector Feet = Origin;
		World->TargetFeet(Id, Feet);
		FBSBrecheEventData& E = Emit(EBSBrecheEvent::RempartHit);
		E.From = World->FloorPoint(Feet);
		E.Dir = BrecheFlatDir(Feet - Origin, FacingDir);
		E.bFlag = Impact.bSkill || Impact.bConvergence;
		EmitSound(TEXT("impact"), TEXT("breche_coup"), Feet);
	}
	return true;
}

void FBSBrecheKit::ImpactFeel(EFeel Kind, uint64 Id)
{
	// `roster_kit.gd > impact_feel` : arrêt, secousse et kick au palier du coup. Brèche n'y passe jamais le critique.
	int32 Ms = Config.HitstopHitMs;
	float Shake = Config.ShakeHit;
	float Kick = Config.KickLightM;
	if (Kind == EFeel::Ultimate)
	{
		Ms = Config.HitstopUltimateMs;
		Shake = Config.ShakeUltimate;
		Kick = Config.KickFinisherM;
	}
	else if (Kind == EFeel::Temper)
	{
		Ms = Config.HitstopTemperMs;
		Shake = Config.ShakeTemper;
		Kick = Config.KickFinisherM;
	}
	else if (Kind == EFeel::Heavy)
	{
		Ms = Config.HitstopHeavyMs;
		Shake = Config.ShakeFinisher;
		Kick = Config.KickFinisherM;
	}
	FBSHitFeedback& F = FeelTarget();
	F.HitstopMs = FMath::Max(F.HitstopMs, Ms);
	F.Trauma += Shake;
	if (!FreezeTargets.Contains(Id)) { FreezeTargets.Add(Id); }
	FVector Feet;
	if (Kick > F.KickM && World->TargetFeet(Id, Feet))
	{
		// Kick de caméra vers la cible touchée
		F.KickM = Kick;
		KickDir = BrecheFlatDir(Feet - Position, FacingDir);
	}
}

void FBSBrecheKit::TickHeldWalls(float FlatSpeed)
{
	// `roster_animator.gd > _process`, au pas fixe : élan du coup, garde, flottement, puis suivi lissé dans le repère du corps
	WallClock += TickSeconds * BrecheLerp(WallClockIdle, WallClockRun, FMath::Clamp(FlatSpeed / WallClockSpeed, 0.f, 1.f));
	WallSwing = FMath::Max(WallSwing - TickSeconds * WallSwingDecay, 0.f);
	const float Swing = FMath::Sin(WallSwing * PI);
	const float Up = WallHeight + FMath::Sin(static_cast<float>(WallClock) * WallBobSpeed) * WallBobHeight;
	const FVector Wanted = HoldsGuardPose() ? FVector(WallGuardSide, WallGuardFront, Up)
		: FVector(WallRestSide + Swing * WallSwingSide, -WallRestBack + Swing * WallSwingFront, Up);
	HeldWallBefore = HeldWall;
	HeldWall = BrecheLerpV(HeldWall, Wanted, 1.f - FMath::Exp(-WallFollow * TickSeconds));
}

FVector FBSBrecheKit::HeldPose(int32 Side, const FVector& HeroFeet, const FVector& BodyForward, float Alpha) const
{
	const FVector F = BrecheFlatDir(BodyForward, FVector(1, 0, 0));
	const FVector Held = BrecheLerpV(HeldWallBefore, HeldWall, Alpha);
	const float SideSign = Side == 0 ? -1.f : 1.f;
	return HeroFeet + (BrecheRight(F) * (SideSign * Held.X) + F * Held.Y + FVector(0, 0, Held.Z)) * Config.StatureScale;
}

FBSRempartPose FBSBrecheKit::RempartPose(int32 Side, const FVector& HeroFeet, const FVector& BodyForward, float Alpha) const
{
	const FVector Rest = HeldPose(Side, HeroFeet, BodyForward, Alpha);
	FBSRempartPose Pose;
	Pose.Position = Rest;
	// Boucliers en main légèrement ouverts, davantage en garde (lacet Unreal inversé)
	Pose.SpinDeg = FMath::RadiansToDegrees(HoldsGuardPose() ? WallGuardOpenRad : WallRestOpenRad) * (Side == 0 ? 1.f : -1.f);
	for (const FVolley& Volley : Volleys)
	{
		for (const FPath& Path : Volley.Paths)
		{
			if (Path.Side != Side)
			{
				continue;
			}
			const float Elapsed = FMath::Max(Volley.Elapsed - (1.f - Alpha) * TickSeconds, 0.f);
			const float Progress = FMath::Clamp(Elapsed / RempartOutboundS, 0.f, 1.f);
			const float Back = FMath::Clamp((Elapsed - RempartOutboundS) / (RempartVolleyS - RempartOutboundS), 0.f, 1.f);
			Pose.Position = BrecheLerpV(BrecheLerpV(Path.Start, Path.End, Progress), Rest, Back);
			Pose.bInFlight = true;
			Pose.SpinDeg += FMath::RadiansToDegrees(FMath::Sin(Progress * PI) * RempartSpinRad) * (Side == 0 ? -1.f : 1.f); // lacet Unreal inversé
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
	if (Body.IsDead() || Body.IsStaggered() || UltWindupLeft >= 0 || PlungeRecover > 0 || Body.IsDashing())
	{
		return;
	}
	if (!bRecast && !Body.SkillReady())
	{
		return;
	}
	CancelCharge();
	if (bRecast)
	{
		ThrowGuard(AimFlat(In), true);
		WallSwing = 1.f;
		return;
	}
	Stock = 0.f;
	bGuardBurstUsed = false;
	OpenGuard(Config.GuardTime);
	WallSwing = 0.f;
	EmitSound(TEXT("guard"), TEXT("breche_garde"), Position);
	Body.StartSkillCooldown(SkillCooldownTotal());
}

float FBSBrecheKit::SkillCooldownTotal() const
{
	return FMath::Max(Config.SkillCooldown * StatOr(TEXT("skill_cooldown_mult"), 1.f), 0.f);
}

void FBSBrecheKit::OpenGuard(float Seconds)
{
	GuardLeft = Seconds;
	GuardPosedAt = ClockSeconds;
	Emit(EBSBrecheEvent::GuardOpen).Dir = FacingDir;
}

void FBSBrecheKit::CloseGuard()
{
	GuardLeft = 0.f;
	Emit(EBSBrecheEvent::GuardClose).Dir = FacingDir;
}

void FBSBrecheKit::BreakGuard()
{
	CancelCharge();
	if (GuardLeft <= 0.f) { return; }
	Stock = 0.f;
	RiposteUntil = -100.0;
	CloseGuard();
}

void FBSBrecheKit::ThrowGuard(const FVector& Dir, bool bRecast)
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
	const FVector ThrowDir = BrecheFlatDir(Dir, FacingDir);
	FBSBrecheEventData& E = Emit(EBSBrecheEvent::SkillThrow);
	E.bFlag = bRiposte;
	E.Step = bRecast ? 0 : -1;
	E.Ratio = Stock;
	E.Dir = ThrowDir;
	LaunchRemparts(ThrowDir, Config.SkillRange, 3, Impact);
	if (Config.ThrowRuptureTicks > 0)
	{
		// La garde ne coupe plus le combo : elle le mène droit à la Rupture, l'acier encore chaud
		RuptureTicks = FMath::Max(RuptureTicks, Config.ThrowRuptureTicks);
		Body.Reflex.ShiftHeat(Config.ThrowRuptureHeat);
	}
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
		TArray<uint64> Found;
		World->QueryDisc(Position, Config.GuardBurstRadius, Found);
		for (const uint64 Id : Found)
		{
			KitHit(Id, Burst, Position); // `_hit` direct : ni arrêt sur image, ni kick
		}
		FBSBrecheEventData& E = Emit(EBSBrecheEvent::GuardBurst);
		E.From = Position;
		E.Radius = Config.GuardBurstRadius;
	}
	const float Cap = StockCap();
	Stock = FMath::Min(Stock + Damage * Config.ImpactConversion, Cap);
	const float Window = FMath::Max(Config.ParryWindowS, StatOr(TEXT("perfect_guard_time"), 0.f));
	bool bPerfect = false;
	if (IsPerfectGuard(static_cast<float>(ClockSeconds - GuardPosedAt) + GuardLeadS, Window, bSoft) && Stock < Cap)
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
	EmitSound(TEXT("parry"), TEXT("shield_block"), Position);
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
	// `dash_ready` : la chute n'empêche pas le dash, il la coupe
	return !Body.IsDead() && !Body.IsDashing() && !Body.IsStaggered() && UltWindupLeft < 0 && PlungeRecover <= 0
		&& Body.GetDash().CanStart(bGrounded, Body.IsStaggered());
}

void FBSBrecheKit::StartRam(const FBSBrecheTickInput& In)
{
	const FVector Dir = BrecheFlatDir(In.MoveDir, BodyDir); // sans direction : devant le corps
	FBSDashModel& Dash = Body.GetDash();
	Dash.Speed = Config.RamSpeed * StatOr(TEXT("dash_speed_mult"), 1.f);
	Dash.DurationTicks = Config.RamTicks;
	if (!Body.TryDash(Dir, In.bGrounded, StatOr(TEXT("dash_cooldown_mult"), 1.f)))
	{
		return;
	}
	CancelCharge();
	bComboHitLive = false;
	if (bPlunging)
	{
		bPlunging = false;
		Emit(EBSBrecheEvent::PlungeCancel);
	}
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
		if (RamStock > 0.f)
		{
			bRamArmed = true;
			Cue(TEXT("armored_ram"));
		}
	}
	Body.Reflex.RushStarted();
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
	const FVector Dir = BrecheFlatDir(To - From, RamDir);
	for (const uint64 Id : Found)
	{
		if (RamHits.Contains(Id))
		{
			continue;
		}
		RamHits.Add(Id);
		FImpact Impact;
		// Martelé, le bélier s'essouffle ; seule l'onde qui le suit compte (EndRam) : esquiver ne fatigue pas
		Impact.Damage = Config.RamDamage * StatOr(TEXT("ram_damage_mult"), 1.f) * Body.Reflex.RushFactor();
		if (Body.Reflex.IsRushTired()) { Body.Reflex.TellWeak(); }
		Impact.Knockback = Config.RamKnockback;
		Impact.Tag = TEXT("breche_belier");
		Impact.Swing = Body.Reflex.RushBlow();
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

void FBSBrecheKit::ExitRam(FVector& V)
{
	// `end_dash` : l'élan est gardé à la vitesse de course
	Emit(EBSBrecheEvent::RamEnd).Dir = RamDir;
	const FVector Keep = RamDir * (Config.Body.MoveSpeed * StatOr(TEXT("move_speed_mult"), 1.f));
	V = FVector(Keep.X, Keep.Y, V.Z);
}

void FBSBrecheKit::EndRam(const FBSBrecheTickInput& In, FVector& V)
{
	ExitRam(V);
	if (!bRamArmed)
	{
		return;
	}
	bRamArmed = false;
	WallSwing = 1.f;
	V = FVector(0, 0, V.Z);
	const int32 Recover = Config.RamWaveRecoverTicks + (Body.Reflex.IsRushTired() ? Body.Reflex.Config.RushTireRecover : 0);
	PlungeRecover = Recover;
	if (Config.bRamCooldownAfterRecover)
	{
		FBSDashModel& Dash = Body.GetDash();
		// La recharge entière repart de la fin de la récupération (−1 : ce tick a déjà été décompté)
		Dash.CooldownTicksTotal += Recover;
		Dash.CooldownTicksLeft = Dash.CooldownTicksTotal - 1;
	}
	// Onde d'arrivée (`ram_burst`) ; le stock d'un Bélier blindé s'ajoute aux dégâts
	FImpact Impact;
	Impact.Damage = Config.RamWaveDamage * StatOr(TEXT("ram_damage_mult"), 1.f) * Body.Reflex.RushYield() + RamStock;
	Impact.Knockback = Config.RamWaveKnockback;
	Impact.Tag = RamStock > 0.f ? TEXT("belier_blinde") : TEXT("dash_attack");
	Impact.Swing = Body.Reflex.RushBlow(); // la course et son onde : une seule frappe
	StartWave(World->FloorPoint(In.Position), Config.RamWaveRadius * StatOr(TEXT("ram_wave_mult"), 1.f), RamWaveS,
		Impact, RamWaveFractures, NewRegistry());
	RamStock = 0.f;
	EmitSound(TEXT("quake"), TEXT("breche_coup"), In.Position);
	EmitSound(TEXT("shockwave"), TEXT("breche_shockwave"), In.Position);
	FeelTarget().Trauma += ShakeRamWave;
}

// ---------------------------------------------------------------------------------------------------------------------
// Mur d'acier → Poussée des remparts

void FBSBrecheKit::TickCharge(const FBSBrecheTickInput& In)
{
	// `hero_moves.gd > tick_input`
	if (bCharging)
	{
		if (Body.IsDead() || Body.IsStaggered() || Body.IsDashing() || UltWindupLeft >= 0)
		{
			CancelCharge();
		}
		else if (In.bAttackHeld)
		{
			++ChargeTicks;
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
			else if (ChargeTicks % BrechePulseTicks == 0)
			{
				Emit(EBSBrecheEvent::ChargePulse).Ratio = FMath::Max(CurrentChargeRatio(), 0.f);
			}
		}
		else
		{
			const float Ratio = ChargeRatio(ChargeTicks, Config.ChargeMinTicks, Config.ChargeFullTicks);
			if (Ratio < 0.f)
			{
				CancelCharge();
				if (Body.Reflex.Config.bEarlyReleaseAttack && In.bGrounded && GuardLeft <= 0.f)
				{
					// Relâché trop tôt : un clic un peu long, le combo reprend là où la charge l'avait coupé
					Step = FMath::Max(ChargeLinkStep, 0);
					Runner.ComboWindowLeft = ChargeLinkStep >= 0 ? 1 : 0;
					StartSwing(In);
				}
			}
			else
			{
				ReleasePush(Ratio, In);
			}
		}
		return;
	}
	if (!In.bAttackHeld)
	{
		HeldTicks = 0;
		bHoldEligible = false;
		return;
	}
	if (In.bAttackPressed)
	{
		HeldTicks = 0;
		bHoldEligible = true;
	}
	// Un appui passé par le bélier, la chute ou l'air ne devient jamais une charge
	if (bPlunging || Body.IsDashing() || !In.bGrounded)
	{
		bHoldEligible = false;
	}
	if (!bHoldEligible)
	{
		return;
	}
	++HeldTicks;
	if (HeldTicks >= Config.ChargeHoldTicks && PlungeRecover <= 0 && !Body.IsStaggered() && UltWindupLeft < 0
		&& Runner.Phase != FBSAttackRunner::EPhase::Windup && Runner.Phase != FBSAttackRunner::EPhase::Active)
	{
		ChargeLinkStep = (bAttacking || Runner.ComboWindowLeft > 0) && Step != 2 ? Step : -1;
		CancelAttack();
		bComboHitLive = false;
		Runner.CloseCombo();
		bCharging = true;
		ChargeTicks = 0;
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
		HeldTicks = 0;
		Emit(EBSBrecheEvent::ChargeCancel);
	}
	bHoldEligible = false;
}

void FBSBrecheKit::ReleasePush(float Ratio, const FBSBrecheTickInput& In)
{
	bCharging = false;
	ChargeTicks = 0;
	HeldTicks = 0;
	const FVector Forward = AimFlat(In);
	AttackDirection = Forward;
	FacingDir = Forward;
	const float Reach = BrecheLerp(Config.PushReachMin, Config.PushReachMax, Ratio);
	FImpact Impact;
	Impact.Damage = BrecheLerp(Config.PushDamageMin, Config.PushDamageMax, Ratio);
	Impact.Knockback = BrecheLerp(Config.PushKnockbackMin, Config.PushKnockbackMax, Ratio);
	Impact.Tag = TEXT("poussee");
	Impact.bNoCrit = true;
	Impact.bPhysical = true;
	TArray<uint64> Found;
	World->QueryWedge(In.Position, Forward, Reach, Config.PushHalfAngleDeg, Found);
	int32 Hits = 0;
	for (const uint64 Id : Found)
	{
		if (KitHit(Id, Impact, In.Position).Final > 0)
		{
			++Hits;
		}
	}
	FBSBrecheEventData& E = Emit(EBSBrecheEvent::Push);
	E.Dir = Forward;
	E.Radius = Reach;
	E.HalfAngleDeg = Config.PushHalfAngleDeg;
	WallSwing = 1.f;
	E.Ratio = Ratio;
	E.Step = Hits;
	EmitSound(TEXT("thrust"), TEXT("breche_coup"), Position);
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
	return !Body.IsStaggered() && UltWindupLeft < 0 && PlungeRecover <= 0 && !bPlunging
		&& (bGrounded || !Body.JumpedSinceFloor());
}

void FBSBrecheKit::DoJump(const FBSBrecheTickInput& In, FVector& V)
{
	// `_do_jump` : le saut du combo demande un coup encore « vivant » (ni dash, ni chute, ni charge depuis)
	const bool bWasAttacking = bAttacking && bComboHitLive;
	const bool bWindowOpen = Runner.ComboWindowLeft > 0 && bComboHitLive && !bPlungeLink;
	Body.JumpBuffer.Consume();
	Body.MarkJumped();
	V.Z = Config.Body.JumpVelocity * StatOr(TEXT("jump_velocity_mult"), 1.f);
	Move.bJumped = true;
	Emit(EBSBrecheEvent::Jump);
	if (bCharging)
	{
		CancelCharge();
		return;
	}
	if (!In.bGrounded || !(bWasAttacking || bWindowOpen))
	{
		return;
	}
	// Bond du bélier (`hero_moves.gd > on_jump`) : dans la direction voulue, sinon vers le viseur
	const FVector Forward = AimFlat(In);
	const FVector Dir = BrecheFlat(In.MoveDir).SizeSquared() > 0.01 ? BrecheFlatDir(In.MoveDir, Forward) : Forward;
	if (FVector::DotProduct(Dir, Forward) >= Config.LeapMinForwardDot)
	{
		V.X = Dir.X * Config.LeapSpeed;
		V.Y = Dir.Y * Config.LeapSpeed;
		WallSwing = 1.f;
		Emit(EBSBrecheEvent::Leap).Dir = Dir;
	}
}

void FBSBrecheKit::StartPlunge(const FBSBrecheTickInput& In, FVector& V)
{
	CancelAttack();
	bComboHitLive = false;
	bPlunging = true;
	PlungeDir = AimFlat(In);
	// Ancre de rempart : une convergence récente marque le point d'où partira la faille
	bHasAnchor = ClockSeconds - LastConvergenceAt <= Config.AnchorWindowS;
	Anchor = LastConvergencePoint;
	// Une seule fois au départ : ensuite, le héros dirige sa chute comme en l'air
	V.X *= PlungeKeepHorizontal;
	V.Y *= PlungeKeepHorizontal;
	WallSwing = 1.f;
	Emit(EBSBrecheEvent::PlungeStart).Dir = PlungeDir;
}

void FBSBrecheKit::LandPlunge(const FBSBrecheTickInput& In, FVector& V)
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
	Circle.bPhysical = true;
	TArray<uint64> Found;
	World->QueryDisc(Feet, Config.PlungeRadius, Found);
	TArray<uint64> Struck;
	int32 Hits = 0;
	for (const uint64 Id : Found)
	{
		if (KitHit(Id, Circle, Feet).Final > 0)
		{
			Struck.Add(Id);
			++Hits;
		}
	}
	FBSBrecheEventData& Land = Emit(EBSBrecheEvent::PlungeLand);
	Land.From = Feet;
	Land.Radius = Config.PlungeRadius;
	WallSwing = 1.f;

	// Faille en ligne : depuis l'ancre de rempart (×2, à moins de max_distance) ou depuis le bord du cercle
	FImpact Line;
	Line.Damage = Config.LineDamage;
	Line.Knockback = Config.LineKnockback;
	Line.Tag = TEXT("faille_ligne");
	Line.bArea = true;
	Line.bNoCrit = true;
	Line.bPhysical = true;
	FVector LineFrom = Feet;
	float StartDist = Config.PlungeRadius;
	const bool bAnchored = bHasAnchor && BrecheFlat(Anchor - Feet).Size() <= Config.AnchorMaxDistance;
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
		if (Struck.Contains(Id))
		{
			continue;
		}
		FVector TF;
		if (!World->TargetFeet(Id, TF) || BrecheFlat(TF - LineFrom).Size() <= StartDist)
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
	L.Width = Config.LineHalfWidth * 2.f;
	L.bFlag = bAnchored;
	FeelTarget().Trauma += ShakePlungeLand;
	EmitSound(TEXT("plunge"), Hits > 0 ? TEXT("finisher") : TEXT("boss_slam"), Feet);
	if (Hits > 0)
	{
		// La chute qui touche ouvre le coup 2 du combo
		Step = 1;
		Runner.Cancel(true);
		Runner.ComboWindowLeft = FMath::Max(Runner.ComboWindowLeft, Config.PlungeRecoverTicks + PlungeFollowUpExtraTicks);
		bPlungeLink = true;
		Cue(TEXT("plunge_followup"));
		FeelTarget().HitstopMs = FMath::Max(FeelTarget().HitstopMs, Config.HitstopHeavyMs);
	}
	V.X = 0.0;
	V.Y = 0.0;
}

// ---------------------------------------------------------------------------------------------------------------------
// Ultime : « Citadelle de Faille »

void FBSBrecheKit::TryUltimate(const FBSBrecheTickInput& In, FVector& V)
{
	if (Body.IsDead() || Body.IsStaggered() || !Gauge.IsFull() || UltWindupLeft >= 0 || PlungeRecover > 0 || Body.IsDashing() || bPlunging)
	{
		return;
	}
	CancelCharge();
	Gauge.Consume();
	UltWindupLeft = static_cast<int32>(Config.UltWindup * 60.f + 1e-3f);
	CancelAttack();
	V.X = 0.0; // arrêt net
	V.Y = 0.0;
	FBSBrecheEventData& E = Emit(EBSBrecheEvent::UltWindup);
	E.Duration = Config.UltWindup;
	E.Radius = Config.UltDistance * StatOr(TEXT("seisme_radius_mult"), 1.f);
	E.Dir = AimFlat(In);
	EmitSound(TEXT("ult_windup"), TEXT("ultimate"), Position);
}

void FBSBrecheKit::ReleaseUltimate(const FBSBrecheTickInput& In)
{
	KitInvulnTicks = FMath::Max(KitInvulnTicks, BrecheTicks(Config.UltInvulnerability - Config.UltWindup));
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
		P.Radius = Radius * Config.GravityPullRadiusMult;
		P.Duration = Config.GravityDelayS;
	}
	else
	{
		FImpact Impact;
		Impact.Damage = Damage;
		Impact.Knockback = Config.UltKnockback;
		Impact.Tag = TEXT("citadelle");
		Impact.bSkill = true;
		StartWave(Center, Radius, Config.UltWaveTime, Impact, 1.f, NewRegistry());
	}
	if (bBastion)
	{
		Bastion.Reset();
		const FVector Dir = BrecheFlatDir(AimFlat(In), FVector(1, 0, 0));
		const int32 Count = FMath::Max(Config.BastionWalls, 1);
		for (int32 I = 0; I < Count; ++I)
		{
			FBastionWall W;
			W.Dir = BSHitGeometry::RotateYaw(Dir, 360.f * static_cast<float>(I) / static_cast<float>(Count));
			W.Center = World->FloorPoint(Center + W.Dir * Config.BastionDistance);
			Bastion.Add(W);
			FBSBrecheEventData& B = Emit(EBSBrecheEvent::BastionRaise);
			B.Step = I;
			B.From = W.Center;
			B.Dir = W.Dir;
			B.Radius = Config.BastionWidth;
			B.Width = Config.BastionThickness;
			B.Duration = Config.BastionDurationS;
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
	WallSwing = 1.f;
	R.Ratio = Damage;
	R.Dir = AimFlat(In);
	EmitSound(TEXT("ult_release"), TEXT("boss_slam"), Center);
	FeelTarget().Trauma += ShakeUltimate; // `roster_kit` 1,0 + `hero_ultimate.gd` 0,6, borné à 1 par le modèle de secousse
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

void FBSBrecheKit::DescribeDuel(const FVector& From, const FVector& HeroPosition, FBSHeroDuelState& Out) const
{
	Out.bActing = bAttacking || UltWindupLeft >= 0 || bPlunging;
	Out.bSoloInvulnerable = UltWindupLeft >= 0 || KitInvulnTicks > 0;
	Out.bDodging = Out.bSoloInvulnerable;
	Body.DescribeDuel(Out);
	Out.UltWindupS = Config.UltWindup;
	Out.UltInvulnS = Config.UltInvulnerability;
	Out.UltElapsedTicks = UltWindupLeft >= 0 ? FMath::Max(FMath::RoundToInt(Config.UltWindup * 60.f) - UltWindupLeft, 0) : -1;
	Out.bGuarding = GuardLeft > 0.f;
	Out.IncomingMult = StatOr(TEXT("damage_taken_mult"), 1.f)
		* (bCharging ? FrontBlockMultiplier(HeroPosition, FacingDir, From, Config.ChargeFrontHalfAngleDeg, Config.ChargeFrontBlock) : 1.f);
}

FBSHeroHurtResult FBSBrecheKit::ReceiveHit(const FBSHeroIncomingHit& Incoming)
{
	FBSHeroIncomingHit Hit = Incoming;
	if (Hit.bFromProjectile)
	{
		// Une orbe n'a pas de source dans le jeu : elle coupe toujours l'attaque et sa parade n'étourdit personne
		Hit.SourceId = 0;
		Hit.bInterrupts = true;
	}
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
	if (!R.bLanded)
	{
		return R;
	}
	// Seuls les dégâts passés chargent la jauge : un bouclier (Égide, carte) la prive de ce qu'il prend. Un coup mortel annulé compte (Godot)
	if (!Hit.bDuel) { Gauge.TakeDamage(R.Damage); }
	if (R.bDeathPrevented || (Body.IsDead() && !R.bDied))
	{
		return R; // le coup s'arrête là (`second_wind`), ou un coup imbriqué a déjà tué
	}
	if (bGuarding && (R.bAbsorbed || R.bSoft))
	{
		// `store_impact(max(base, dégâts))` : le stock part du coup brut, avant la garde, l'armure et les boucliers : un coup
		// entièrement absorbé remplit quand même le rempart
		StoreImpact(FMath::Max(Hit.bDuel ? Hit.DuelBase : Hit.Damage, R.Damage), Hit.bSoft, Hit.SourceId);
	}
	else if (Front < 1.f && R.bAbsorbed)
	{
		// Mur d'acier : encaissé sans réaction, la charge continue
		Emit(EBSBrecheEvent::FrontBlock).Dir = BrecheFlatDir(Hit.From - Hit.HeroPosition, FacingDir);
		EmitSound(FString(), TEXT("shield_block"), Hit.HeroPosition);
	}
	if (R.bStaggered)
	{
		CancelAttack();
		CancelCharge();
	}
	if (R.bDied)
	{
		Die();
	}
	// Arrêt et secousse du coup reçu : dans R (le composant les joue tout de suite, comme le Fantassin)
	return R;
}

void FBSBrecheKit::TakePending(TArray<FBSBrecheEventData>& OutEvents, FBSHitFeedback& OutFeedback)
{
	OutEvents = PendingEvents;
	OutFeedback = PendingFeedback;
	PendingEvents.Reset();
	PendingFeedback = FBSHitFeedback();
}

void FBSBrecheKit::StandDown()
{
	if (Body.IsDead())
	{
		return;
	}
	Die(); // même nettoyage que la mort, le héros reste debout
	if (Body.IsDashing())
	{
		Body.GetDash().Stop();
		Emit(EBSBrecheEvent::RamEnd).Dir = RamDir;
	}
	Body.Reflex.ForgetPress();
	Body.DashBuffer.Consume();
	Body.JumpBuffer.Consume();
}

void FBSBrecheKit::Die()
{
	CancelAttack();
	bComboHitLive = false;
	CancelCharge();
	if (GuardLeft > 0.f)
	{
		CloseGuard();
	}
	Stock = 0.f;
	if (bPlunging)
	{
		Emit(EBSBrecheEvent::PlungeCancel);
	}
	if (UltWindupLeft >= 0 || bCitadelPending)
	{
		Emit(EBSBrecheEvent::UltCancel);
	}
	bPlunging = false;
	PlungeRecover = 0;
	UltWindupLeft = -1;
	bCitadelPending = false;
	bRamArmed = false;
	ClearEffects();
}
