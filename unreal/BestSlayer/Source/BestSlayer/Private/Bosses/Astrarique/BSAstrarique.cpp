// L'Astrarique : reprise de src/gameplay/bosses/astrarique.gd et boss_guard.gd (GDD design/gdd/boss-scriptes.md).
// Positions en cm (Unreal), valeurs des JSON en m, m/s et s : converties avec BSUnits::Meters.

#include "Bosses/Astrarique/BSAstrarique.h"

#include "Audio/BSAudioSubsystem.h"
#include "BestSlayer.h"
#include "Bosses/Astrarique/BSAstrariqueVisuals.h"
#include "Components/CapsuleComponent.h"
#include "Data/BSGameDataSubsystem.h"
#include "Net/BSNetFixedZone.h"
#include "Vfx/BSVfxWorld.h"

namespace
{
	const FName AstraOrbits(TEXT("orbits"));
	const FName AstraPendulum(TEXT("pendulum"));
	const FName AstraAlignment(TEXT("alignment"));
	const FName AstraDial(TEXT("dial"));
	const FName AstraEcho(TEXT("echo"));
	/** Type des dégâts : Faille (astrarique.gd > enemy_opts). */
	const FName AstraDamageType(TEXT("faille"));

	/** Point visé sans cible : 6 m devant elle (astrarique.gd > _on_windup_start). */
	constexpr float AstraNoTargetAimM = 6.f;
	/** Hauteur du poids au plus bas de sa course (astrarique.gd > _swing). */
	constexpr float AstraWeightLowM = 1.2f;
	/** Propre à Unreal : le poids remonte de 1,4 m aux bouts de la ligne, comme un vrai pendule (visuel seulement). */
	constexpr float AstraWeightLiftM = 1.4f;

	float AstraM(float Meters) { return BSUnits::Meters(Meters); }
}

ABSAstrarique::ABSAstrarique()
{
	BossId = TEXT("astrarique");
	// Boîte de collision d'astrarique.tscn (4,6 × 6,0 × 4,4 m) ; presentation.json > body la remplace quand il y est.
	GetCapsuleComponent()->InitCapsuleSize(225.f, 300.f);
	AstralVisuals = CreateDefaultSubobject<UBSAstrariqueVisuals>(TEXT("AstralVisuals"));
	AstralVisuals->SetupAttachment(GetCapsuleComponent());
}

void ABSAstrarique::OnBossSetup()
{
	TArray<FString> Errors;
	AstralData.Load(UBSGameDataSubsystem::ResolveDataDirectory(), Errors);
	for (const FString& Line : Errors)
	{
		UE_LOG(LogBestSlayer, Error, TEXT("%s : %s"), *GetName(), *Line);
	}
	ClosedMult = Boss.GetNumber(TEXT("guard.closed_damage_mult"), BSAstrariqueMath::DefaultClosedMult);
	// L'entrée imposée par la partie (partie_courte.json > boss_intro_time, pensée pour le Contremaître) ne doit pas couper
	// la sienne avant son cri et sa carte-titre (arrival > reveal_t).
	const float Reveal = Boss.GetNumber(TEXT("arrival.reveal_t"), 0.f);
	if (IntroTimeOverride >= 0.f && IntroTimeOverride < Reveal)
	{
		UE_LOG(LogBestSlayer, Log, TEXT("%s : entrée imposée %.2f s allongée à %.2f s"), *GetName(), IntroTimeOverride, Reveal);
		IntroTimeOverride = Reveal;
	}
	OnBossDied.AddDynamic(this, &ABSAstrarique::HandleAstrariqueDied);
	AstralVisuals->Begin(*this);
}

bool ABSAstrarique::IsGuardClosed() const
{
	return State != EBSBossState::Recover && State != EBSBossState::Stunned;
}

float ABSAstrarique::IncomingMultiplier() const
{
	return Super::IncomingMultiplier() * BSAstrariqueMath::GuardMult(IsGuardClosed(), ClosedMult);
}

void ABSAstrarique::Tick(float DeltaSeconds)
{
	Super::Tick(DeltaSeconds);
	// La base remplit toutes les zones ensemble ; la droite et les lignes du Pendule ont chacune leur horloge.
	RefreshZoneProgress();
	if (DeathClock >= 0.f && !bShattered)
	{
		// Mort en éclats de Faille (boss_shatter.gd) : éclat, gerbe et secousse au moment où le clip « death » se brise.
		DeathClock += DeltaSeconds;
		if (DeathClock >= Boss.GetNumber(TEXT("model.shatter.at_s"), 1.3f))
		{
			bShattered = true;
			AstralVisuals->Shatter();
			OnShattered();
			for (const FString& Sound : {AstralData.ShatterSound, AstralData.ShatterSound2})
			{
				if (!Sound.IsEmpty()) { AstralCue(Sound, GetActorLocation()); }
			}
			Shake(Boss.GetNumber(TEXT("model.shatter.shake"), 0.9f));
		}
	}
}

void ABSAstrarique::HandleAstrariqueDied()
{
	DeathClock = 0.f;
	AstralCue(TEXT("bos_astrarique_death"), GetActorLocation());
}

void ABSAstrarique::AstralCue(const FString& EventName, const FVector& At) const
{
	UBSAudioSubsystem::Cue(this, EventName, At, TEXT("astrarique"), true);
}

void ABSAstrarique::StrikeFeel(FName Attack, const FVector& At, float RadiusCm)
{
	// Son, secousse et recul seulement (`boss_impact_fx.gd > feel`) : le trait du coup est dessiné par AstralVisuals
	BP_OnImpact(Attack, At, RadiusCm);
	ABSVfxWorld::BossFeel(this, Attack, At);
}

// --- À chaque pas ---------------------------------------------------------------------------------------------------

void ABSAstrarique::BossTick(float Dt)
{
	if (State != SeenState)
	{
		// Sons d'état (boss_base.gd : bos_<id>_recover, _stunned) ; les préparations et les départs sont posés plus bas.
		if (State == EBSBossState::Recover)
		{
			AstralCue(TEXT("bos_astrarique_recover"), GetActorLocation());
		}
		else if (State == EBSBossState::Stunned)
		{
			AstralCue(TEXT("bos_astrarique_stunned"), GetActorLocation());
		}
		SeenState = State;
	}
	if (State == EBSBossState::Intro && !bRoared && HasTarget())
	{
		IntroClock += Dt;
		if (IntroClock >= Boss.GetNumber(TEXT("arrival.roar_t"), 0.f))
		{
			bRoared = true;
			AstralCue(TEXT("bos_astrarique_intro"), GetActorLocation());
			Shake(Boss.GetNumber(TEXT("arrival.roar_shake"), 0.f));
		}
	}
	const bool bClosed = IsGuardClosed();
	if (bClosed != bGuardWasClosed)
	{
		bGuardWasClosed = bClosed;
		BP_OnGuardChanged(bClosed);
	}
	if (bWeightOut)
	{
		// Le poids finit son dernier balayage après l'attaque, puis disparaît.
		WeightClock += Dt;
		const float Swing = AttackNumber(AstraPendulum, TEXT("swing_time"), 0.25f);
		if (Pendulum.IsFinished(HasTarget()) && WeightClock > Pendulum.LastSwingEnd(Swing) + 0.05f)
		{
			bWeightOut = false;
		}
	}
}

// --- Ripostes, écho et parallaxe (réglages Unreal) -------------------------------------------------------------------

void ABSAstrarique::OnRiposteStart(FName AttackId)
{
	CleanupEffects();
	ClearZones();
	AttackCenter = FeetLocation();
	AstralCue(TEXT("bos_astrarique_windup_") + AttackId.ToString(), GetActorLocation());
}

void ABSAstrarique::OnStrikeLanded(const FBSBossBarrage& Barrage, const FBSBossStrike& Strike, bool bLoud)
{
	// Elle joue elle-même ses sons (BossSound se tait pour elle) : une note par lune, un souffle pour les rayons
	if (bLoud && Barrage.bScripted) { AstralCue(TEXT("bos_astrarique_strike_") + Barrage.Attack.ToString(), Strike.Center); }
}

void ABSAstrarique::OnPincer()
{
	if (IsGuardClosed())
	{
		AstralCue(TEXT("bos_astrarique_parallax"), GetActorLocation());
		BreakOpen(Boss.GetNumber(TEXT("pincer.open"), 0.f));
	}
}

FBSBossStrike ABSAstrarique::EchoLine(const FVector& From, const FVector& Dir, float LengthCm, float WidthCm) const
{
	FBSBossStrike S;
	S.Shape = FBSBossStrike::EShape::Corridor;
	S.Center = From;
	S.Dir = Dir;
	S.SizeA = LengthCm;
	S.SizeB = WidthCm;
	S.At = AttackNumber(AstraEcho, TEXT("delay"), 1.f);
	S.Warn = AttackNumber(AstraEcho, TEXT("warn"), 0.9f);
	return S;
}

void ABSAstrarique::FinishWithEcho(const TArray<FBSBossStrike>& Replay)
{
	if (Phases.Phase < 2 || !HasAttack(AstraEcho) || Replay.Num() == 0)
	{
		FinishActive();
		return;
	}
	TArray<FBSBossStrike> Strikes = Replay;
	const float Gap = AttackNumber(AstraEcho, TEXT("gap"), 0.f);
	for (int32 i = 0; i < Strikes.Num() && CurrentAttack == AstraPendulum; ++i)
	{
		Strikes[i].At += Gap * static_cast<float>(i);
	}
	const FName Done = CurrentAttack;
	// L'ouverture rétrécit avec la difficulté, jamais au point de couper la fin de l'écho
	const float Open = OptionalNumber(Done, TEXT("echo_recover"), -1.f);
	FinishActive(Open < 0.f ? Open : FMath::Max(Open, Strikes.Last().At + 0.2f));
	if (State == EBSBossState::Recover) // un enchaînement (Cauchemar) prend la place de l'écho : jamais les deux
	{
		AstralCue(TEXT("bos_astrarique_echo"), GetActorLocation());
		StartMemory(AstraEcho, Strikes);
	}
}

void ABSAstrarique::OnPhaseEntered(int32 NewPhase)
{
	AstralCue(TEXT("bos_astrarique_phase"), GetActorLocation());
	AstralVisuals->PhasePulse();
}

// --- Préparations ---------------------------------------------------------------------------------------------------

void ABSAstrarique::OnWindupStart(FName AttackId)
{
	CleanupEffects();
	ClearZones();
	AttackCenter = FeetLocation();
	ActiveClock = 0.f;
	const FVector Through = OnGround(HasTarget() ? GetTarget()->GetActorLocation() : AttackCenter + Forward() * AstraM(AstraNoTargetAimM));
	AstralCue(TEXT("bos_astrarique_windup_") + AttackId.ToString(), GetActorLocation());

	if (AttackId == AstraOrbits)
	{
		TArray<FBSAstrariqueRing> Rings = AstralData.RingsOf(Phases.Phase);
		// Bandes au sol dessinées par UBSAstrariqueVisuals, à la portée exacte des orbes : chaque
		// anneau tourne avec les siennes, ce que le décalque commun (M_DangerZone) ne sait pas montrer.
		for (FBSAstrariqueRing& Ring : Rings)
		{
			Ring.Radius = AstraM(Ring.Radius);
			if (!AstralVisuals->DrawsOrbitBands())
			{
				const float ReachCm = AstraM(N(TEXT("orb_radius"), 0.7f) + N(TEXT("hero_radius"), 0.5f));
				AddZone(EBSBossZoneShape::Annulus, AttackCenter, FVector::ForwardVector, FMath::Max(Ring.Radius - ReachCm, 0.f), Ring.Radius + ReachCm, TelegraphColor);
			}
		}
		Orbits.Begin(AttackCenter, Rings);
		OrbitClock = -BSUnits::Ticks(BSBossRules::TelegraphTicks(AttackCfg.Windup, Common.MinTelegraph));
	}
	else if (AttackId == AstraPendulum)
	{
		Pendulum.Total = FMath::RoundToInt(Phases.Phase >= 2 ? N(TEXT("lines_phase2"), 4.f) : N(TEXT("lines"), 3.f));
		Pendulum.Gap = N(TEXT("gap"), 0.5f);
		Pendulum.Telegraph = FMath::Max(N(TEXT("line_telegraph"), 0.7f), Common.MinTelegraph);
		Pendulum.Length = AstraM(N(TEXT("length"), 24.f));
		Pendulum.HalfWidth = AstraM(N(TEXT("width"), 2.5f)) * 0.5f;
		const float WindupS = BSUnits::Ticks(BSBossRules::TelegraphTicks(AttackCfg.Windup, Common.MinTelegraph));
		ShowPendulumLine(Pendulum.AddFirst(Through, Rng.FRandRange(0.f, UE_TWO_PI), WindupS));
		WeightClock = -WindupS;
		bWeightOut = true;
	}
	else if (AttackId == AstraAlignment)
	{
		AxisDir = BSAstrariqueMath::DirFromAngle(Rng.FRandRange(0.f, UE_TWO_PI));
		AxisThrough = Through;
		AxisFrom = Through - AxisDir * (AstraM(N(TEXT("length"), 30.f)) * 0.5f);
		MarkCount = FMath::RoundToInt(N(TEXT("marks"), 3.f));
	}
	else if (AttackId == AstraDial)
	{
		DialStart = Rng.FRandRange(0.f, UE_TWO_PI);
		DialSectors = FMath::Max(FMath::RoundToInt(Phases.Phase >= 2 ? N(TEXT("sectors_phase2"), 6.f) : N(TEXT("sectors"), 4.f)), 1);
		DialStage = 0;
		DialProgress = 0.f;
	}
}

void ABSAstrarique::WindupTick(float T, float Dt, const FVector& ToTarget)
{
	Face(ToTarget, Dt);
	if (CurrentAttack == AstraOrbits)
	{
		OrbitClock = FMath::Min(OrbitClock + Dt, 0.f);
	}
	else if (CurrentAttack == AstraAlignment)
	{
		// Les marques s'allument une à une, puis la droite se dessine.
		const int32 Lit = BSAstrariqueMath::AlignMarksLit(T, MarkCount);
		while (MarksLit < Lit)
		{
			AddZone(EBSBossZoneShape::Disc, GetMarkLocation(MarksLit), AxisDir, AstraM(N(TEXT("mark_radius"), 1.2f)), 0.f, TelegraphColor);
			++MarksLit;
		}
		if (AxisZone == 0 && BSAstrariqueMath::AlignLineProgress(T) >= 0.f)
		{
			AxisZone = AddZone(EBSBossZoneShape::Corridor, AxisFrom, AxisDir, AstraM(N(TEXT("length"), 30.f)), AstraM(N(TEXT("width"), 2.2f)), TelegraphColor);
		}
	}
	else if (CurrentAttack == AstraDial)
	{
		DialProgress = T;
	}
}

FVector ABSAstrarique::GetMarkLocation(int32 MarkIndex) const
{
	return BSAstrariqueMath::AlignMark(AxisThrough, AxisDir, MarkIndex, MarkCount, AstraM(AttackNumber(AstraAlignment, TEXT("mark_gap"), 6.f)));
}

void ABSAstrarique::ShowPendulumLine(const FBSAstrariquePendulum::FLine& Line)
{
	LineZones.Add(Line.Id, AddZone(EBSBossZoneShape::Corridor, Line.From, Line.Dir, Pendulum.Length, Pendulum.HalfWidth * 2.f, TelegraphColor));
}

void ABSAstrarique::RefreshZoneProgress()
{
	if (AxisZone == 0 && LineZones.IsEmpty())
	{
		return;
	}
	for (FBSBossZone& Zone : Zones)
	{
		if (Zone.Id == AxisZone)
		{
			Zone.Progress = bBeamOn ? 1.f : FMath::Max(BSAstrariqueMath::AlignLineProgress(WindupAmount), 0.f);
			continue;
		}
		for (const FBSAstrariquePendulum::FLine& Line : Pendulum.Lines)
		{
			const int32* ZoneId = LineZones.Find(Line.Id);
			if (ZoneId && *ZoneId == Zone.Id)
			{
				Zone.Progress = FBSAstrariquePendulum::Progress(Line, WeightClock);
				break;
			}
		}
	}
}

void ABSAstrarique::RemoveZoneById(int32 ZoneId)
{
	Zones.RemoveAll([ZoneId](const FBSBossZone& Zone) { return Zone.Id == ZoneId; });
}

// --- Départ et phase active -----------------------------------------------------------------------------------------

bool ABSAstrarique::OnRelease(FName AttackId)
{
	ActiveClock = 0.f;
	AstralCue(TEXT("bos_astrarique_attack_") + AttackId.ToString(), GetActorLocation());
	if (AttackId == AstraOrbits)
	{
		ClearZones();
		OrbitClock = 0.f;
		OrbHitCooldowns.Reset();
		BP_OnOrbitsStart(AttackCenter, N(TEXT("duration"), 5.f));
	}
	else if (AttackId == AstraPendulum)
	{
		WeightClock = 0.f;
	}
	else if (AttackId == AstraAlignment)
	{
		// Les marques s'effacent, le couloir reste plein sous le laser tant qu'il frappe.
		const int32 KeepId = AxisZone;
		Zones.RemoveAll([KeepId](const FBSBossZone& Zone) { return Zone.Id != KeepId && !Zone.bOwnClock; });
		MarksLit = 0;
		BeamHit.Reset();
		bBeamOn = true;
		const float LengthCm = AstraM(N(TEXT("length"), 30.f));
		const float WidthCm = AstraM(N(TEXT("width"), 2.2f));
		AstralVisuals->LineBlast(AxisFrom, AxisDir, LengthCm, 1.5f);
		BP_OnAlignmentFire(AxisFrom, AxisDir, LengthCm, WidthCm, N(TEXT("beam_time"), 0.6f));
		// Le choc se ressent depuis le point visé, où se tient le héros (Godot : depuis le boss).
		StrikeFeel(AstraAlignment, AxisThrough, WidthCm * 0.5f);
	}
	else if (AttackId == AstraDial)
	{
		DetonateDial(0);
		if (State == EBSBossState::Windup)
		{
			DialStage = 1;
			DialProgress = 0.f;
		}
	}
	else
	{
		return false;
	}
	// Un coup renvoyé a pu l'étourdir pendant la détonation : l'Étourdi l'emporte.
	return State == EBSBossState::Windup;
}

FVector ABSAstrarique::ActiveTick(float Dt)
{
	ActiveClock += Dt;
	if (CurrentAttack == AstraOrbits)
	{
		TickOrbits(Dt);
	}
	else if (CurrentAttack == AstraPendulum)
	{
		TickPendulum();
	}
	else if (CurrentAttack == AstraAlignment)
	{
		TickAlignment();
	}
	else if (CurrentAttack == AstraDial)
	{
		TickDial();
	}
	else
	{
		FinishActive();
	}
	return FVector::ZeroVector;
}

FVector ABSAstrarique::GetOrbLocation(int32 OrbIndex) const
{
	if (!Orbits.Orbs.IsValidIndex(OrbIndex))
	{
		return AttackCenter;
	}
	return Orbits.Position(OrbIndex, FMath::Max(OrbitClock, 0.f)) + FVector(0.f, 0.f, AstraM(AttackNumber(AstraOrbits, TEXT("orb_height"), 1.f)));
}

void ABSAstrarique::TickOrbits(float Dt)
{
	OrbitClock = ActiveClock;
	for (TPair<TWeakObjectPtr<AActor>, float>& Pair : OrbHitCooldowns)
	{
		Pair.Value -= Dt;
	}
	const float Reach = AstraM(N(TEXT("orb_radius"), 0.7f) + N(TEXT("hero_radius"), 0.5f));
	for (AActor* Hero : LivingHeroes())
	{
		const float* Left = OrbHitCooldowns.Find(Hero);
		if (Left && *Left > 0.f)
		{
			continue;
		}
		const int32 Orb = Orbits.Touching(Hero->GetActorLocation(), OrbitClock, Reach);
		// Un coup esquivé (0 dégât) ne lance pas le répit : l'orbe suivant peut toucher.
		if (Orb >= 0 && HitHero(Hero, BossDamage(N(TEXT("damage"), 12.f)), N(TEXT("knockback"), 4.f), GetOrbLocation(Orb), false, TEXT("orbit"), AstraDamageType) > 0.f)
		{
			OrbHitCooldowns.Add(Hero, N(TEXT("hit_cooldown"), 0.8f));
		}
	}
	if (IsStillActive() && ActiveClock >= N(TEXT("duration"), 5.f))
	{
		Orbits.Clear();
		FinishActive();
	}
}

void ABSAstrarique::TickPendulum()
{
	// WeightClock avance dans BossTick, appelé juste avant : même horloge que l'attaque.
	if (HasTarget() && Pendulum.WantsLine(ActiveClock))
	{
		ShowPendulumLine(Pendulum.AddNext(OnGround(GetTarget()->GetActorLocation()), Rng.FRandRange(0.f, UE_TWO_PI), ActiveClock));
	}
	const TArray<FBSAstrariquePendulum::FLine> Due = Pendulum.TakeDue(ActiveClock);
	for (const FBSAstrariquePendulum::FLine& Line : Due)
	{
		if (!IsStillActive())
		{
			return;
		}
		{
			const auto OnLine = [From = Line.From, Dir = Line.Dir, Length = Pendulum.Length, HalfWidth = Pendulum.HalfWidth](const AActor& Hero)
			{
				return BSAstrariqueMath::InCorridor(Hero.GetActorLocation(), From, Dir, Length, HalfWidth);
			};
			const FBSNetFixedZone Zone(OnLine);
			for (AActor* Hero : LivingHeroes())
			{
				if (OnLine(*Hero))
				{
					HitHero(Hero, BossDamage(N(TEXT("damage"), 20.f)), N(TEXT("knockback"), 10.f), Line.From, true, TEXT("pendulum"), AstraDamageType);
				}
			}
		}
		if (const int32* ZoneId = LineZones.Find(Line.Id))
		{
			RemoveZoneById(*ZoneId);
			LineZones.Remove(Line.Id);
		}
		AstralVisuals->LineBlast(Line.From, Line.Dir, Pendulum.Length, 1.f);
		BP_OnPendulumStrike(Line.From, Line.Dir, Pendulum.Length, Pendulum.HalfWidth * 2.f);
		StrikeFeel(AstraPendulum, Line.From + Line.Dir * (Pendulum.Length * 0.5f), Pendulum.HalfWidth);
	}
	if (IsStillActive() && Pendulum.IsFinished(HasTarget()))
	{
		// Le balancier revient : les lignes repassent à rebours
		TArray<FBSBossStrike> Back;
		for (int32 i = Pendulum.Lines.Num() - 1; i >= 0; --i)
		{
			const FBSAstrariquePendulum::FLine& Line = Pendulum.Lines[i];
			Back.Add(EchoLine(Line.From, Line.Dir, Pendulum.Length, Pendulum.HalfWidth * 2.f));
		}
		FinishWithEcho(Back);
	}
}

bool ABSAstrarique::GetWeightLocation(FVector& OutLocation) const
{
	float Height = 0.f;
	if (!bWeightOut || !Pendulum.WeightAt(WeightClock, AttackNumber(AstraPendulum, TEXT("swing_time"), 0.25f), OutLocation, Height))
	{
		return false;
	}
	OutLocation.Z = AttackCenter.Z + AstraM(AstraWeightLowM + AstraWeightLiftM * Height);
	return true;
}

FVector ABSAstrarique::GetWeightAnchor() const
{
	return Pendulum.AnchorAt(WeightClock, AttackNumber(AstraPendulum, TEXT("swing_time"), 0.25f));
}

void ABSAstrarique::TickAlignment()
{
	const float LengthCm = AstraM(N(TEXT("length"), 30.f));
	const float HalfWidthCm = AstraM(N(TEXT("width"), 2.2f)) * 0.5f;
	const auto InBeam = [From = AxisFrom, Dir = AxisDir, LengthCm, HalfWidthCm](const AActor& Hero)
	{
		return BSAstrariqueMath::InCorridor(Hero.GetActorLocation(), From, Dir, LengthCm, HalfWidthCm);
	};
	// En sortir à temps vaut pour l'allumage : traverser un rayon déjà allumé à l'écran blesse. Le rayon dure : qui en est
	// sorti puis y revient est touché comme les autres
	const bool bLighting = ActiveClock < FBSNetFixedZone::LightingS;
	const FBSNetFixedZone Zone([InBeam, bLighting, Self = TWeakObjectPtr<ABSAstrarique>(this)](const AActor& Hero)
	{
		const bool bIn = !bLighting || InBeam(Hero);
		if (!bIn && Self.IsValid()) { Self->BeamHit.Remove(const_cast<AActor*>(&Hero)); }
		return bIn;
	});
	for (AActor* Hero : LivingHeroes())
	{
		if (!BeamHit.Contains(Hero) && InBeam(*Hero))
		{
			BeamHit.Add(Hero); // une seule fois par tir, même esquivé
			HitHero(Hero, BossDamage(N(TEXT("damage"), 26.f)), N(TEXT("knockback"), 6.f), AxisFrom, true, TEXT("alignment"), AstraDamageType);
		}
	}
	if (IsStillActive() && ActiveClock >= N(TEXT("beam_time"), 0.6f))
	{
		bBeamOn = false;
		AxisZone = 0;
		ClearZones();
		// L'axe a tourné d'un quart de ciel, autour du même point visé
		const FVector Turned = BSBossRiposteRules::Turned(AxisDir, 90.f);
		FinishWithEcho({EchoLine(AxisThrough - Turned * (LengthCm * 0.5f), Turned, LengthCm, HalfWidthCm * 2.f)});
	}
}

void ABSAstrarique::TickDial()
{
	const float Wait = BSUnits::Ticks(BSBossRules::TelegraphTicks(N(TEXT("second_delay"), 0.8f), Common.MinTelegraph));
	DialProgress = FMath::Clamp(ActiveClock / FMath::Max(Wait, 0.01f), 0.f, 1.f);
	if (ActiveClock >= Wait - 1e-3f)
	{
		DetonateDial(1);
		if (IsStillActive())
		{
			DialStage = -1;
			// Les aiguilles : une ligne sur chaque frontière de quartier. Ce qui était le bord sûr ne l'est plus.
			TArray<FBSBossStrike> Hands;
			for (int32 i = 0; i < DialSectors; ++i)
			{
				Hands.Add(EchoLine(AttackCenter, BSAstrariqueMath::DirFromAngle(DialStart + UE_TWO_PI * static_cast<float>(i) / static_cast<float>(DialSectors)),
					AstraM(N(TEXT("radius"), 14.f)), AstraM(AttackNumber(AstraEcho, TEXT("hand_width"), 1.6f))));
			}
			FinishWithEcho(Hands);
		}
	}
}

void ABSAstrarique::DetonateDial(int32 Stage)
{
	const float RadiusCm = AstraM(N(TEXT("radius"), 14.f));
	const auto OnDial = [Center = AttackCenter, Start = DialStart, Sectors = DialSectors, RadiusCm, Stage](const AActor& Hero)
	{
		return BSAstrariqueMath::DialHits(Hero.GetActorLocation(), Center, Start, Sectors, RadiusCm, Stage);
	};
	const FBSNetFixedZone Zone(OnDial);
	for (AActor* Hero : LivingHeroes())
	{
		if (OnDial(*Hero))
		{
			HitHero(Hero, BossDamage(N(TEXT("damage"), 24.f)), N(TEXT("knockback"), 8.f), AttackCenter, true, TEXT("dial"), AstraDamageType);
		}
	}
	AstralVisuals->DialBlast(Stage);
	BP_OnDialBlast(Stage, AttackCenter, DialStart, DialSectors, RadiusCm);
	// Seuls les quartiers qui frappent détonent : le couloir sûr reste lisible. Un seul son et une seule secousse.
	BP_OnImpact(AstraDial, AttackCenter, RadiusCm);
	ABSVfxWorld::BossSectors(this, AstraDial, AttackCenter, BSAstrariqueMath::DialDirs(DialStart, DialSectors, Stage), RadiusCm,
		360.f / static_cast<float>(DialSectors));
}

void ABSAstrarique::CleanupEffects()
{
	Orbits.Clear();
	OrbHitCooldowns.Reset();
	Pendulum.Clear();
	LineZones.Reset();
	bWeightOut = false;
	MarksLit = 0;
	AxisZone = 0;
	bBeamOn = false;
	BeamHit.Reset();
	DialStage = -1;
	DialProgress = 0.f;
}
