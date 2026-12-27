// Le Grand Recycleur : reprise de src/gameplay/bosses/grand_recycleur.gd (GDD design/gdd/boss-scriptes.md > Le Grand
// Recycleur, refonte 2026-11-18). Positions en cm (Unreal) ; valeurs des JSON en m, m/s et s, converties avec
// BSUnits::Meters. Repère : X_Unreal = −z_Godot, Y_Unreal = x_Godot ; l'arène Godot est centrée sur 0, ici sur ArenaCenter.
// Les calculs sans monde (positions, rebonds, calendriers) sont dans BSRecycleurLogic, testés dans le cloud.

#include "Bosses/BSRecycleur.h"

#include "Audio/BSAudioSubsystem.h"
#include "BestSlayer.h"
#include "Bosses/BSRecycleurProps.h"
#include "Components/CapsuleComponent.h"
#include "Data/BSAssetPaths.h"
#include "Enemies/BSEnemyBase.h"
#include "Engine/StaticMesh.h"
#include "Engine/World.h"
#include "Net/BSNetFixedZone.h"
#include "Vfx/BSVfxWorld.h"

namespace
{
	const FName Claws(TEXT("claws"));
	const FName ClawsFinal(TEXT("claws_final"));
	const FName PressMove(TEXT("press"));
	const FName CubesAttack(TEXT("cubes"));
	const FName SawsAttack(TEXT("saws"));
	const FName Magnet(TEXT("magnet"));
	const FName Meltdown(TEXT("meltdown"));
	const FName MeltdownWave(TEXT("meltdown_wave"));
	const FName Vent(TEXT("vent"));
	const FName FireType(TEXT("feu"));

	/** Couleurs des télégraphes de grand_recycleur.gd (RED, ORANGE) : rouge = corps à corps, orange = projectiles et feu. Ce sont
	 *  des valeurs d'écran : servies telles quelles, le rouge virait au saumon et l'orange à l'or des récompenses. */
	const FLinearColor RedMark = FLinearColor::FromSRGBColor(FColor(255, 38, 26)).CopyWithNewOpacity(0.30f);
	const FLinearColor RedMarkFinal = RedMark.CopyWithNewOpacity(0.55f);
	const FLinearColor OrangeMark = FLinearColor::FromSRGBColor(FColor(255, 138, 31)).CopyWithNewOpacity(0.30f);

	/**
	 * Valeurs codées en dur dans grand_recycleur.gd (pas dans bosses.json, écarts signalés dans la PR) :
	 * cible des cubes sans héros (8 m devant), bout du télégraphe des scies (3,5 m + mark_length) et leur lancer (4 m), roulis des
	 * scies (14 rad/s), pas des broyeurs (0,5 s), type et positions des renforts ((±8 ; 0 ; 4) m Godot), marge du
	 * contact de l'Aimant (0,6 m), anneau du télégraphe de la Fonte (+1 m).
	 */
	constexpr float CubeAimAheadM = 8.f;
	constexpr float SawMarkStartM = 3.5f;
	constexpr float SawLaunchM = 4.f;
	constexpr float SawRollRadPerS = 14.f;
	constexpr float GrinderTickS = 0.5f;
	const FName RecycleurAddType(TEXT("faucheur"));
	constexpr float AddSideM = 8.f;
	constexpr float AddBackM = 4.f;
	constexpr float MagnetReachM = 0.6f;
	constexpr float MeltMarkWidthM = 1.f;

	float RecM(float Meters) { return BSUnits::Meters(Meters); }
	FVector RecFlat(const FVector& V) { return FVector(V.X, V.Y, 0.f); }

	UStaticMesh* LoadProp(const FBSBossData& Data, FName Key)
	{
		const FString* Path = Data.Props.Find(Key);
		if (!Path || Path->IsEmpty())
		{
			return nullptr;
		}
		// Modèle pas encore importé : repli silencieux sur la forme du moteur (comme BossZones.prop dans Godot).
		return LoadObject<UStaticMesh>(nullptr, **Path, nullptr, LOAD_NoWarn | LOAD_Quiet);
	}
}

ABSGrandRecycleur::ABSGrandRecycleur()
{
	BossId = TEXT("grand_recycleur");
	CubeClass = ABSRecycleurCube::StaticClass();
	SawClass = ABSRecycleurSaw::StaticClass();
	// Boîte de collision de grand_recycleur.tscn (5,2 × 5,6 × 5,4 m) ; presentation.json > body la remplace quand il y est.
	GetCapsuleComponent()->InitCapsuleSize(260.f, 280.f);
}

// --- Mise en place --------------------------------------------------------------------------------------------------

void ABSGrandRecycleur::OnBossSetup()
{
	// Apparition « assemble » (bosses.json > arrival, valeurs en s).
	Timing.LiftT = Boss.GetNumber(TEXT("arrival.lift_t"), Timing.LiftT);
	Timing.FlightS = Boss.GetNumber(TEXT("arrival.flight_s"), Timing.FlightS);
	Timing.SnapEveryS = Boss.GetNumber(TEXT("arrival.snap_every_s"), Timing.SnapEveryS);
	Timing.SnapMinS = Boss.GetNumber(TEXT("arrival.snap_min_s"), Timing.SnapMinS);
	Timing.BuildEndT = Boss.GetNumber(TEXT("arrival.build_end_t"), Timing.BuildEndT);
	Timing.JoinDelayS = Boss.GetNumber(TEXT("arrival.join_delay_s"), Timing.JoinDelayS);
	Timing.RevealDelayS = Boss.GetNumber(TEXT("arrival.reveal_delay_s"), Timing.RevealDelayS);
	Timing.SpinInS = Boss.GetNumber(TEXT("arrival.spin.in_s"), Timing.SpinInS);
	Timing.SpinRampS = Boss.GetNumber(TEXT("arrival.spin.ramp_s"), Timing.SpinRampS);
	Timing.SpinRampPow = Boss.GetNumber(TEXT("arrival.spin.ramp_pow"), Timing.SpinRampPow);
	Timing.SpinOutS = Boss.GetNumber(TEXT("arrival.spin.out_s"), Timing.SpinOutS);

	// Rouages vivants (model > rouages_vivants).
	ShoulderRpm = Boss.GetNumber(TEXT("model.rouages_vivants.rpm"), ShoulderRpm);
	Spin.SparkMinRpm = Boss.GetNumber(TEXT("model.rouages_vivants.spark_min_rpm"), Spin.SparkMinRpm);
	Spin.SparkFullRpm = Boss.GetNumber(TEXT("model.rouages_vivants.spark_full_rpm"), Spin.SparkFullRpm);
	Spin.BlurMinRpm = Boss.GetNumber(TEXT("model.rouages_vivants.blur.min_rpm"), Spin.BlurMinRpm);
	Spin.BlurFullRpm = Boss.GetNumber(TEXT("model.rouages_vivants.blur.full_rpm"), Spin.BlurFullRpm);
	Spin.StreamRate = Boss.GetNumber(TEXT("model.rouages_vivants.stream.rate"), Spin.StreamRate);
	Spin.SparkEveryMinS = Boss.GetNumber(TEXT("model.rouages_vivants.spark_every_s_0"), Spin.SparkEveryMinS);
	Spin.SparkEveryMaxS = Boss.GetNumber(TEXT("model.rouages_vivants.spark_every_s_1"), Spin.SparkEveryMaxS);

	// L'entrée imposée par la partie (partie_courte.json > boss_intro_time, pensée pour le Contremaître) ne doit pas couper
	// l'assemblage : elle est allongée jusqu'à la carte-titre. Sans entrée imposée, intro_time (10,8 s) la contient déjà.
	const float Reveal = Timing.RevealTime(FMath::Max(AssemblePieces, 1));
	if (IntroTimeOverride >= 0.f && IntroTimeOverride < Reveal)
	{
		UE_LOG(LogBestSlayer, Log, TEXT("%s : entrée imposée %.2f s allongée à %.2f s (assemblage)"), *GetName(), IntroTimeOverride, Reveal);
		IntroTimeOverride = Reveal;
	}

	CubeMesh = LoadProp(Boss, TEXT("cube"));
	SawMesh = LoadProp(Boss, TEXT("saw"));
	OnBossDied.AddDynamic(this, &ABSGrandRecycleur::HandleBossDied);
}

bool ABSGrandRecycleur::CanUseAttack(FName AttackId, float DistM) const
{
	// L'Aimant n'a de sens qu'avec assez de cubes à rappeler (grand_recycleur.gd > _can_use).
	if (AttackId == Magnet)
	{
		return GetCubeCount() >= FMath::RoundToInt(AttackNumber(Magnet, TEXT("min_cubes"), 2.f));
	}
	return true;
}

FVector ABSGrandRecycleur::IdleMove(const FVector& ToTarget, float DistCm)
{
	// Il ne colle pas le héros : sous idle_min_dist, il reste planté et laisse ses attaques faire le travail.
	if (DistCm < RecM(Boss.GetNumber(TEXT("idle_min_dist"), 5.f)))
	{
		return FVector::ZeroVector;
	}
	return ToTarget / FMath::Max(DistCm, 1.f) * MoveSpeedCm;
}

float ABSGrandRecycleur::IncomingMultiplier() const
{
	// Après la Fonte il évacue la chaleur : cœur à nu, il encaisse davantage.
	const float Exposed = ExposedLeft > 0.f ? AttackNumber(Meltdown, TEXT("exposed_mult"), 1.5f) : 1.f;
	return Super::IncomingMultiplier() * Exposed;
}

// --- Préparation et départ des attaques -----------------------------------------------------------------------------

void ABSGrandRecycleur::OnWindupStart(FName AttackId)
{
	ClearZones();
	Spots.Reset();
	const FVector Here = FeetLocation();
	const FVector Fwd = HasTarget() ? RecFlat(TargetOffset()).GetSafeNormal() : Forward();
	if (AttackId == Claws)
	{
		Spots = BSRecycleurMath::ClawSpots(Here, Fwd, RecM(N(TEXT("reach"), 4.5f)), RecM(N(TEXT("side"), 3.2f)));
		for (FVector& Spot : Spots)
		{
			Spot = Ground(Spot); // zones et impacts sur le sol de l'arène, pas à Z = 0
		}
		for (int32 i = 0; i < 2; ++i)
		{
			AddZone(EBSBossZoneShape::Disc, Spots[i], Fwd, RecM(N(TEXT("radius"), 3.5f)), 0.f, RedMark);
		}
	}
	else if (AttackId == PressMove)
	{
		Spots.Add(Fwd);
		AddZone(EBSBossZoneShape::Corridor, Here + Fwd * RecM(N(TEXT("start"), 2.5f)), Fwd, RecM(N(TEXT("length"), 9.f)),
			RecM(N(TEXT("width"), 5.f)), RedMark);
	}
	else if (AttackId == CubesAttack)
	{
		const AActor* Hero = GetTarget();
		const FVector Aim = Hero ? Ground(HeroFeet(Hero)) : Here + Fwd * RecM(CubeAimAheadM);
		const float Size = RecM(N(TEXT("size"), 2.f));
		const float Limit = BSRecycleurMath::CubeLimit(Phases.Phase, ArenaEdgeCm(), EdgeMarginCm(), Size);
		const int32 Count = FMath::RoundToInt(N(TEXT("count"), 3.f));
		for (int32 i = 0; i < Count; ++i)
		{
			// Le premier tombe sur le héros, les autres autour (flux « boss » : partie rejouable).
			const float Angle = Rng.FRandRange(0.f, UE_TWO_PI);
			const float Dist = i == 0 ? 0.f : RecM(Rng.FRandRange(N(TEXT("spread_min"), 5.f), N(TEXT("spread"), 11.f)));
			const FVector Spot = Ground(BSRecycleurMath::CubeSpot(Aim, Angle, Dist, Limit, ArenaCenter));
			Spots.Add(Spot);
			// Zone EXACTE de ce qui frappe : disque de 0,75 × côté (Godot annonçait le carré du cube, plus petit que le
			// coup : on se faisait toucher hors de la zone orange).
			AddZone(EBSBossZoneShape::Disc, Spot, FVector::ForwardVector, Size * 0.75f, 0.f, OrangeMark);
		}
	}
	else if (AttackId == SawsAttack)
	{
		const float Angle = FMath::DegreesToRadians(N(TEXT("angle_deg"), 35.f));
		Spots = BSRecycleurMath::SawDirs(Fwd, Angle, FMath::RoundToInt(N(TEXT("count"), 2.f)));
		SawZones.Reset();
		for (const FVector& Dir : Spots)
		{
			// Tout ce que touche la scie, corps du héros compris, dès son lancer
			SawZones.Add(AddSweep(Here + Dir * RecM(SawLaunchM), Dir, SawMarkCm(), RecM(N(TEXT("radius"), 1.2f)), OrangeMark));
		}
	}
	else if (AttackId == Magnet)
	{
		MagnetZones.Reset();
		for (ABSRecycleurCube* Cube : ValidCubes())
		{
			FVector Dir;
			float Length = 0.f;
			const FVector From = Ground(Cube->GetActorLocation());
			BSRecycleurMath::MagnetLane(From, Here, Dir, Length);
			// Tout ce que touche le cube traîné (width / 2 + 0,6 m autour de lui), jusqu'à son arrêt contre le boss.
			const int32 Lane = AddSweep(From, Dir, FMath::Max(Length - RecM(N(TEXT("arrive"), 3.5f)), 0.f), RecM(N(TEXT("width"), 2.2f)) * 0.5f + RecM(MagnetReachM), OrangeMark);
			MagnetZones.Add(Cube, Lane);
		}
	}
	else if (AttackId == Meltdown)
	{
		const float Ring = RecM(N(TEXT("ring_start"), 3.f));
		AddZone(EBSBossZoneShape::Annulus, Here, Fwd, Ring, Ring + RecM(MeltMarkWidthM), OrangeMark);
	}
}

void ABSGrandRecycleur::WindupTick(float T, float Dt, const FVector& ToTarget)
{
	// La Presse est verrouillée dès l'annonce : le rectangle ne suit pas le héros, on en sort sur le côté ; le corps
	// s'aligne sur le rectangle (la mâchoire montre où elle tombe).
	if (CurrentAttack == PressMove && Spots.Num() > 0)
	{
		Face(Spots[0], Dt);
	}
	else
	{
		Face(ToTarget, Dt);
	}
}

bool ABSGrandRecycleur::OnRelease(FName AttackId)
{
	if (AttackId == Claws)
	{
		const float Last = FMath::Max(N(TEXT("final_delay"), 0.6f), Common.MinTelegraph);
		Claw.Start(N(TEXT("gap"), 0.45f), Last);
		FinalClawZone = 0;
		return true;
	}
	if (AttackId == PressMove)
	{
		ClearZones();
		PressSlam();
	}
	else if (AttackId == CubesAttack)
	{
		ClearZones();
		for (const FVector& Spot : Spots)
		{
			DropCube(Spot);
		}
	}
	else if (AttackId == SawsAttack)
	{
		for (int32 i = 0; i < Spots.Num(); ++i)
		{
			LaunchSaw(Spots[i], SawZones.IsValidIndex(i) ? SawZones[i] : 0);
		}
		ClearZones();
	}
	else if (AttackId == Magnet)
	{
		TArray<ABSRecycleurCube*> Called = ValidCubes();
		for (ABSRecycleurCube* Cube : Called)
		{
			FPulledCube& P = Pulled.AddDefaulted_GetRef();
			P.Cube = Cube;
			P.ZoneId = MagnetZones.FindRef(Cube);
			HoldZone(P.ZoneId); // elle reste tant que le cube blesse, même si le boss passe à autre chose
			Cube->SetPulled(true);
		}
		MagnetZones.Reset();
		ClearZones();
		Cubes.Reset();
		BP_OnMagnetPull(Called);
	}
	else if (AttackId == Meltdown)
	{
		ClearZones();
		MeltTime = 0.f;
		TArray<float> Delays;
		for (int32 i = 0;; ++i)
		{
			const FName Key(*FString::Printf(TEXT("waves_%d"), i));
			const FBSBossAttackData* Cfg = Boss.Attacks.Find(Meltdown);
			if (!Cfg || !Cfg->Numbers.Contains(Key))
			{
				break;
			}
			Delays.Add(Cfg->Numbers.FindRef(Key));
		}
		if (Delays.Num() == 0)
		{
			Delays = {0.f, 0.6f, 1.5f}; // repli de grand_recycleur.gd
		}
		// Trois vraies ondes de fonte, chacune avec son souffle, son flash et sa secousse (audit P1-9, P1-19).
		for (const float Delay : Delays)
		{
			SpawnShockwave(FeetLocation(), N(TEXT("ring_start"), 3.f), N(TEXT("ring_end"), 16.f), N(TEXT("ring_time"), 1.3f),
				N(TEXT("ring_width"), 1.2f), BossDamage(N(TEXT("damage"), 30.f)), N(TEXT("jump_height"), 0.6f), MeltdownWave, Delay);
		}
		MeltDuration = BSRecycleurMeltdown::ActiveDuration(Delays, N(TEXT("settle"), 0.5f));
		BP_OnMeltdown(Delays.Num());
		return true;
	}
	return false;
}

FVector ABSGrandRecycleur::ActiveTick(float Dt)
{
	if (CurrentAttack == Claws)
	{
		TickClaws(Dt);
	}
	else if (CurrentAttack == Meltdown)
	{
		MeltTime += Dt;
		if (MeltTime >= MeltDuration)
		{
			// Il évacue la chaleur : cœur à nu le temps de la récupération (fenêtre de punition).
			ExposedLeft = N(TEXT("exposed"), 2.5f);
			ForcedClip = Vent;
			ForcedClipTime = ExposedLeft;
			BP_OnVent(ExposedLeft);
			FinishActive(ExposedLeft);
		}
	}
	else
	{
		FinishActive();
	}
	return FVector::ZeroVector;
}

void ABSGrandRecycleur::BossTick(float Dt)
{
	ElapsedS += Dt;
	ExposedLeft = FMath::Max(ExposedLeft - Dt, 0.f);
	if (ExposedLeft <= 0.f && ForcedClip == Vent)
	{
		ForcedClip = NAME_None;
	}
	// Scies et cubes rappelés vivent leur vie, même pendant un Étourdi ou un changement de phase.
	TickSaws(Dt);
	TickPulled(Dt);
	const EBSBossState S = GetBossState();
	if (S == EBSBossState::Intro || S == EBSBossState::Transition || IsDead())
	{
		return;
	}
	TickGrinders(Dt);
	TickAdds(Dt);
}

float ABSGrandRecycleur::OnRiposteDone(FName AttackId)
{
	// Il a craché sa ferraille : la carcasse bée, le cœur est à nu le temps qu'il la rappelle.
	const float Exposed = OptionalNumber(AttackId, TEXT("exposed"), 0.f);
	if (Exposed <= 0.f)
	{
		return -1.f;
	}
	ExposedLeft = Exposed;
	ForcedClip = Vent;
	ForcedClipTime = Exposed;
	BP_OnVent(Exposed);
	return Exposed;
}

void ABSGrandRecycleur::OnPincer()
{
	// Tenaille (coop) : tiré de deux côtés à la fois, son assemblage se disloque
	UBSAudioSubsystem::Cue(this, TEXT("grand_recycleur.pincer"), GetActorLocation(), BossId.ToString(), true);
	AddStaggerAmount(Boss.GetNumber(TEXT("pincer.stagger"), 0.f));
}

void ABSGrandRecycleur::OnPhaseEntered(int32 NewPhase)
{
	if (NewPhase == 2 && !bGrinders)
	{
		bGrinders = true;
		EdgeTick = 0.f;
		BP_OnGrindersStart(ArenaCenter, GetGrinderInnerEdgeCm(), EdgeMarginCm());
	}
	if (NewPhase == 3)
	{
		AddsLeft = 0.f; // première fournée dès la fin du changement de phase, comme dans Godot
	}
}

void ABSGrandRecycleur::CleanupEffects()
{
	ClearZones();
	// Griffes coupées par un Étourdi ou un changement de phase : la séquence s'arrête, la centrale n'est plus annoncée.
	Claw.Step = 3;
	FinalClawZone = 0;
}

void ABSGrandRecycleur::EndPlay(const EEndPlayReason::Type EndPlayReason)
{
	// Démontage du niveau : pas d'effets, les accessoires sont détruits tout de suite.
	ClearProps(EndPlayReason != EEndPlayReason::Destroyed);
	Super::EndPlay(EndPlayReason);
}

// --- Griffes --------------------------------------------------------------------------------------------------------

void ABSGrandRecycleur::TickClaws(float Dt)
{
	if (Spots.Num() < 3)
	{
		FinishActive();
		return;
	}
	const FBSClawSequence::FStrikes Strikes = Claw.Advance(Dt);
	const float Radius = RecM(N(TEXT("radius"), 3.5f));
	const float FinalRadius = RecM(N(TEXT("final_radius"), 4.5f));
	if (Strikes.bLeft)
	{
		ClawHit(Spots[0], Radius, Claws);
	}
	if (Strikes.bRight)
	{
		ClawHit(Spots[1], Radius, Claws);
		// Les deux griffes ont frappé : la centrale s'annonce, plus large et plus opaque.
		ClearZones();
		FinalClawZone = AddZone(EBSBossZoneShape::Disc, Spots[2], Forward(), FinalRadius, 0.f, RedMarkFinal, ClawsFinal);
	}
	if (FinalClawZone != 0 && !Strikes.bCenter)
	{
		for (FBSBossZone& Z : Zones)
		{
			if (Z.Id == FinalClawZone)
			{
				Z.Progress = Claw.FinalProgress();
			}
		}
	}
	if (Strikes.bCenter)
	{
		ClawHit(Spots[2], FinalRadius, ClawsFinal);
		ClearZones();
		FinalClawZone = 0;
		SpawnShockwave(FeetLocation(), N(TEXT("ring_start"), 2.5f), N(TEXT("ring_end"), 12.f), N(TEXT("ring_time"), 0.9f),
			N(TEXT("ring_width"), 1.f), BossDamage(N(TEXT("ring_damage"), 24.f)), N(TEXT("jump_height"), 0.6f), ClawsFinal);
		FinishActive();
	}
}

void ABSGrandRecycleur::ClawHit(const FVector& Spot, float RadiusCm, FName Feel)
{
	const FBSNetFixedZone Zone(Spot, RadiusCm);
	for (AActor* Hero : HeroesInDisc(Spot, RadiusCm))
	{
		HitHero(Hero, BossDamage(N(TEXT("damage"), 30.f)), N(TEXT("knockback"), 10.f), Spot, true, Claws);
	}
	// Impact à la taille EXACTE de la zone qui frappe (audit des ondes 2026-12-13 P0-1).
	BP_OnImpact(Feel, Spot, RadiusCm);
	ABSVfxWorld::BossImpact(this, Feel, Spot, RadiusCm);
}

// --- Presse ---------------------------------------------------------------------------------------------------------

void ABSGrandRecycleur::PressSlam()
{
	const FVector Dir = Spots.Num() > 0 ? Spots[0] : Forward();
	const float Length = RecM(N(TEXT("length"), 9.f));
	const float Width = RecM(N(TEXT("width"), 5.f));
	const FVector From = FeetLocation() + Dir * RecM(N(TEXT("start"), 2.5f));
	// Même test que BossZones.in_corridor : le point du héros dans le rectangle (le long de Dir, demi-largeur).
	const auto Under = [From, Dir, Length, Width](const AActor& Hero)
	{
		const FVector Rel = RecFlat(Hero.GetActorLocation() - From);
		const float Along = FVector::DotProduct(Rel, Dir);
		const float Side = FMath::Abs(FVector::DotProduct(Rel, BSRecycleurMath::RightOf(Dir)));
		return Along >= 0.f && Along <= Length && Side <= Width * 0.5f;
	};
	const FBSNetFixedZone Zone(Under);
	for (AActor* Hero : LivingHeroes())
	{
		if (Under(*Hero))
		{
			HitHero(Hero, BossDamage(N(TEXT("damage"), 45.f)), N(TEXT("knockback"), 14.f), GetActorLocation(), true, PressMove);
		}
	}
	// La plaque s'abat sur le rectangle EXACT qui frappe (audit des ondes 2026-12-13 P0-3).
	BP_OnPressSlam(From, Dir, Length, Width);
	ABSVfxWorld::PressSlam(this, From, Dir, Length, Width);
}

// --- Compactage : cubes de ferraille --------------------------------------------------------------------------------

TArray<ABSRecycleurCube*> ABSGrandRecycleur::ValidCubes() const
{
	TArray<ABSRecycleurCube*> Out;
	for (const TWeakObjectPtr<ABSRecycleurCube>& C : Cubes)
	{
		if (C.IsValid() && !C->IsBroken())
		{
			Out.Add(C.Get());
		}
	}
	return Out;
}

int32 ABSGrandRecycleur::GetCubeCount() const
{
	return ValidCubes().Num();
}

void ABSGrandRecycleur::DropCube(const FVector& Spot)
{
	const float SizeM = CubeSizeM();
	const float HitRadius = RecM(SizeM * 0.75f);
	const FBSNetFixedZone Zone(Spot, HitRadius);
	for (AActor* Hero : HeroesInDisc(Spot, HitRadius))
	{
		HitHero(Hero, BossDamage(AttackNumber(CubesAttack, TEXT("damage"), 25.f)), AttackNumber(CubesAttack, TEXT("knockback"), 8.f),
			Spot, true, TEXT("cube"));
	}
	// Au-delà de max cubes, le plus ancien s'enfonce (retiré sans éclats).
	Cubes.RemoveAll([](const TWeakObjectPtr<ABSRecycleurCube>& C) { return !C.IsValid() || C->IsBroken(); });
	const int32 MaxCubes = FMath::RoundToInt(AttackNumber(CubesAttack, TEXT("max"), 5.f));
	while (Cubes.Num() > 0 && Cubes.Num() >= MaxCubes)
	{
		if (Cubes[0].IsValid())
		{
			Cubes[0]->Break(false);
		}
		Cubes.RemoveAt(0);
	}
	UWorld* World = GetWorld();
	if (World && CubeClass)
	{
		const FTransform Xf(FRotator::ZeroRotator, Spot);
		ABSRecycleurCube* Cube = World->SpawnActorDeferred<ABSRecycleurCube>(CubeClass, Xf, this, nullptr,
			ESpawnActorCollisionHandlingMethod::AlwaysSpawn);
		if (Cube)
		{
			Cube->Setup(SizeM, AttackNumber(CubesAttack, TEXT("health"), 600.f), CubeMesh);
			Cube->FinishSpawning(Xf);
			// Le boss traverse ses propres cubes (retour de Juan David du 2026-12-12 : « le boss flotte ») ; les héros,
			// les scies et les ennemis butent toujours dessus.
			GetCapsuleComponent()->IgnoreActorWhenMoving(Cube, true);
			Cubes.Add(Cube);
			BP_OnCubeSpat(Cube, Spot);
		}
	}
	// Le cube s'écrase sur sa zone exacte (rayon des dégâts : 0,75 × côté ; audit des ondes 2026-12-13 P0-1).
	BP_OnImpact(CubesAttack, Spot, HitRadius);
	ABSVfxWorld::BossImpact(this, CubesAttack, Spot, HitRadius);
}

// --- Scies ----------------------------------------------------------------------------------------------------------

float ABSGrandRecycleur::SawMarkCm() const
{
	return BSRecycleurMath::SawMarkLength(RecM(SawLaunchM), RecM(SawMarkStartM + AttackNumber(SawsAttack, TEXT("mark_length"), 5.f)),
		RecM(AttackNumber(SawsAttack, TEXT("radius"), 1.2f)) + HeroRadius(GetTarget()));
}

void ABSGrandRecycleur::LaunchSaw(const FVector& Dir, int32 ZoneId)
{
	const float RadiusM = AttackNumber(SawsAttack, TEXT("radius"), 1.2f);
	FSawRun& Run = Saws.AddDefaulted_GetRef();
	Run.Pos = FeetLocation() + Dir * RecM(SawLaunchM) + FVector(0.f, 0.f, RecM(RadiusM));
	Run.Dir = Dir;
	Run.Life = AttackNumber(SawsAttack, TEXT("life"), 6.f);
	Run.ZoneId = ZoneId;
	Run.MarkLeft = SawMarkCm();
	HoldZone(ZoneId);
	UWorld* World = GetWorld();
	if (World && SawClass)
	{
		const FTransform Xf(FRotator(0.f, Dir.Rotation().Yaw, 0.f), Run.Pos);
		ABSRecycleurSaw* Saw = World->SpawnActorDeferred<ABSRecycleurSaw>(SawClass, Xf, this, nullptr,
			ESpawnActorCollisionHandlingMethod::AlwaysSpawn);
		if (Saw)
		{
			Saw->Setup(RadiusM, SawMesh);
			Saw->FinishSpawning(Xf);
			Saw->BP_OnLaunched(Dir);
			Run.Actor = Saw;
		}
	}
}

void ABSGrandRecycleur::TickSaws(float Dt)
{
	if (Saws.Num() == 0)
	{
		return;
	}
	const float Radius = RecM(AttackNumber(SawsAttack, TEXT("radius"), 1.2f));
	const float Speed = RecM(AttackNumber(SawsAttack, TEXT("speed"), 9.f));
	const float HalfCube = RecM(CubeSizeM()) * 0.5f;
	const float Edge = BSRecycleurMath::SawEdge(Phases.Phase, ArenaEdgeCm(), EdgeMarginCm(), Radius);
	const float JumpCm = RecM(AttackNumber(SawsAttack, TEXT("jump_height"), 0.6f));
	const float FloorZ = FeetLocation().Z;
	const TArray<ABSRecycleurCube*> Blocks = ValidCubes();
	for (int32 i = Saws.Num() - 1; i >= 0; --i)
	{
		FSawRun& Run = Saws[i];
		Run.Life -= Dt;
		if (Run.Life <= 0.f)
		{
			DropZone(Run.ZoneId);
			if (Run.Actor.IsValid())
			{
				Run.Actor->Retire();
			}
			Saws.RemoveAt(i);
			continue;
		}
		FVector Pos = Run.Pos + Run.Dir * Speed * Dt;
		// Rebond sur le bord (bord intérieur des broyeurs en phase 2+), puis sur les cubes, qu'elle abîme.
		const FVector BeforeEdge = Run.Dir;
		FVector Dir = BSRecycleurMath::Bounce(Pos - ArenaCenter, Run.Dir, Edge);
		if (!Dir.Equals(BeforeEdge, 1e-4f) && Run.Actor.IsValid())
		{
			Run.Actor->BP_OnBounce((Dir - BeforeEdge).GetSafeNormal(), false);
		}
		for (ABSRecycleurCube* Cube : Blocks)
		{
			if (Cube->IsBroken())
			{
				continue; // cassé par une autre scie ce pas-ci
			}
			bool bHit = false;
			const FVector CubeAt = Cube->GetActorLocation();
			const FVector BeforeCube = Dir;
			Dir = BSRecycleurMath::SawCubeBounce(Pos, Dir, FVector(CubeAt.X, CubeAt.Y, Pos.Z), HalfCube, Radius, bHit);
			if (bHit)
			{
				if (Run.Actor.IsValid())
				{
					Run.Actor->BP_OnBounce((Dir - BeforeCube).GetSafeNormal(), true);
				}
				Cube->ApplyDamage(AttackNumber(SawsAttack, TEXT("cube_damage"), 200.f), Pos);
			}
		}
		// Au bout du chemin annoncé, ou déviée : sa bande ne dit plus rien
		Run.MarkLeft = Dir.Equals(Run.Dir, 1e-4f) ? Run.MarkLeft - Speed * Dt : 0.f;
		if (Run.MarkLeft <= 0.f) { DropZone(Run.ZoneId); }
		Run.Dir = Dir;
		Run.Pos = Pos;
		Run.Roll += SawRollRadPerS * Dt;
		if (Run.Actor.IsValid())
		{
			Run.Actor->Place(Pos, Dir, Run.Roll);
		}
		// Coups : disque au sol ; un héros en l'air au-dessus de jump_height passe par-dessus.
		for (TPair<TWeakObjectPtr<AActor>, float>& Cd : Run.Cooldowns)
		{
			Cd.Value -= Dt;
		}
		for (AActor* Hero : HeroesInDisc(Ground(Pos), Radius))
		{
			const float* Wait = Run.Cooldowns.Find(Hero);
			if (HeroFeet(Hero).Z - FloorZ >= JumpCm || (Wait && *Wait > 0.f))
			{
				continue;
			}
			if (HitHero(Hero, BossDamage(AttackNumber(SawsAttack, TEXT("damage"), 18.f)), AttackNumber(SawsAttack, TEXT("knockback"), 8.f),
				Pos, true, TEXT("saw")) > 0.f)
			{
				Run.Cooldowns.Add(Hero, AttackNumber(SawsAttack, TEXT("hit_cooldown"), 0.6f));
			}
		}
	}
}

// --- Aimant ---------------------------------------------------------------------------------------------------------

void ABSGrandRecycleur::TickPulled(float Dt)
{
	if (Pulled.Num() == 0)
	{
		return;
	}
	const float Speed = RecM(AttackNumber(Magnet, TEXT("speed"), 16.f));
	const float Arrive = RecM(AttackNumber(Magnet, TEXT("arrive"), 3.5f));
	const float Reach = RecM(AttackNumber(Magnet, TEXT("width"), 2.2f)) * 0.5f + RecM(MagnetReachM);
	const FVector BossAt = FeetLocation();
	for (int32 i = Pulled.Num() - 1; i >= 0; --i)
	{
		FPulledCube& P = Pulled[i];
		// Cube cassé en route (scie, coups du héros) : retiré de la liste avant tout.
		ABSRecycleurCube* Cube = P.Cube.Get();
		if (!Cube || Cube->IsBroken())
		{
			DropZone(P.ZoneId);
			Pulled.RemoveAt(i);
			continue;
		}
		const FVector At = Cube->GetActorLocation();
		bool bArrived = false;
		const FVector Next = BSRecycleurMath::MagnetStep(Ground(At), BossAt, Speed, Dt, Arrive, bArrived);
		if (bArrived)
		{
			// Avalé contre lui : choc sans dégâts, à 0,4 × arrive (grand_recycleur.gd > _tick_pulled).
			BP_OnImpact(Magnet, Ground(At), Arrive * 0.4f);
			ABSVfxWorld::BossImpact(this, Magnet, Ground(At), Arrive * 0.4f);
			Cube->Break(false);
			DropZone(P.ZoneId);
			Pulled.RemoveAt(i);
			continue;
		}
		Cube->SetActorLocation(FVector(Next.X, Next.Y, At.Z));
		for (AActor* Hero : HeroesInDisc(Ground(Next), Reach))
		{
			if (P.Hit.Contains(Hero))
			{
				continue;
			}
			if (HitHero(Hero, BossDamage(AttackNumber(Magnet, TEXT("damage"), 30.f)), AttackNumber(Magnet, TEXT("knockback"), 10.f),
				Ground(Next), true, Magnet) > 0.f)
			{
				P.Hit.Add(Hero);
			}
		}
	}
}

// --- Broyeurs (phase 2+) et renforts (phase 3) ----------------------------------------------------------------------

float ABSGrandRecycleur::GetGrinderInnerEdgeCm() const
{
	return BSRecycleurMath::GrinderInnerEdge(ArenaEdgeCm(), EdgeMarginCm());
}

void ABSGrandRecycleur::TickGrinders(float Dt)
{
	if (!bGrinders)
	{
		return;
	}
	EdgeTick -= Dt;
	if (EdgeTick > 0.f)
	{
		return;
	}
	EdgeTick = GrinderTickS;
	const float Inner = GetGrinderInnerEdgeCm();
	const float Damage = Boss.GetNumber(TEXT("edge_damage_per_s"), 10.f) * GrinderTickS;
	for (AActor* Hero : LivingHeroes())
	{
		if (BSRecycleurMath::InGrinder(Hero->GetActorLocation() - ArenaCenter, Inner))
		{
			HitHero(Hero, Damage, 0.f, Hero->GetActorLocation(), true, TEXT("grinder"), FireType, true);
		}
	}
}

void ABSGrandRecycleur::TickAdds(float Dt)
{
	if (Phases.Phase < 3)
	{
		return;
	}
	AddsLeft -= Dt;
	if (AddsLeft > 0.f)
	{
		return;
	}
	AddsLeft = Boss.GetNumber(TEXT("adds_interval"), 10.f);
	CallAdds();
}

void ABSGrandRecycleur::CallAdds()
{
	const int32 Count = FMath::RoundToInt(Boss.GetNumber(TEXT("adds_count"), 2.f));
	TArray<FVector> Points;
	for (int32 i = 0; i < Count; ++i)
	{
		// Godot : (8 ; 0 ; 4) puis (−8 ; 0 ; 4) autour du boss → Unreal (−4 m ; ±8 m) ; au-delà de 2, alternance.
		const float SideM = (i % 2 == 0) ? AddSideM : -AddSideM;
		Points.Add(FeetLocation() + FVector(-RecM(AddBackM), RecM(SideM), 0.f));
	}
	BP_OnCallAdds(Count);
	// Les vagues les placent au sol, dans l'arène, loin des héros, les annoncent et les comptent.
	if (OnRequestAdds.IsBound())
	{
		OnRequestAdds.Broadcast(this, RecycleurAddType, Points);
		return;
	}
	const TSubclassOf<ABSEnemyBase>* AddClass = AddClasses.Find(RecycleurAddType);
	UWorld* World = GetWorld();
	if (!AddClass || !*AddClass || !World)
	{
		return;
	}
	const ACharacter* Cdo = (*AddClass)->GetDefaultObject<ACharacter>();
	const float HalfHeight = Cdo && Cdo->GetCapsuleComponent() ? Cdo->GetCapsuleComponent()->GetScaledCapsuleHalfHeight() : 90.f;
	const float Limit = GetGrinderInnerEdgeCm() - RecM(1.f); // jamais dans les broyeurs
	for (const FVector& Point : Points)
	{
		const FVector Feet = Ground(FVector(FMath::Clamp(Point.X, ArenaCenter.X - Limit, ArenaCenter.X + Limit),
			FMath::Clamp(Point.Y, ArenaCenter.Y - Limit, ArenaCenter.Y + Limit), Point.Z));
		const FVector At = Feet + FVector(0.f, 0.f, HalfHeight);
		const FTransform Xf(FRotator(0.f, (GetActorLocation() - At).Rotation().Yaw, 0.f), At);
		ABSEnemyBase* Add = World->SpawnActorDeferred<ABSEnemyBase>(*AddClass, Xf, nullptr, nullptr,
			ESpawnActorCollisionHandlingMethod::AdjustIfPossibleButAlwaysSpawn);
		if (Add)
		{
			Add->AISeed = static_cast<int32>(HashCombine(GetTypeHash(AISeed), GetTypeHash(Feet))); // hors du flux du boss
			Add->FinishSpawning(Xf);
		}
	}
}

// --- Présentation ---------------------------------------------------------------------------------------------------

float ABSGrandRecycleur::GetShoulderSawPower() const
{
	if (IsDead())
	{
		return 0.f;
	}
	// Pendant l'entrée : arrêtées jusqu'au gros plan, puis montée en régime ; ensuite, plein régime.
	// Horloge de l'entrée elle-même (StateTicks) : si l'entrée attend un héros, les scies attendent aussi.
	return GetBossState() == EBSBossState::Intro ? Timing.SpinPower(BSUnits::Ticks(StateTicks), FMath::Max(AssemblePieces, 1)) : 1.f;
}

float ABSGrandRecycleur::GetShoulderSawRpm() const
{
	return ShoulderRpm * GetShoulderSawPower();
}

float ABSGrandRecycleur::GetPartRevealTime(int32 Part, int32 PartCount) const
{
	const int32 Pieces = FMath::Max(AssemblePieces, 1);
	return Timing.LandTime(FBSAssembleTiming::LastPieceOfPart(Part, Pieces, FMath::Max(PartCount, 1)), Pieces);
}

// --- Mort -----------------------------------------------------------------------------------------------------------

void ABSGrandRecycleur::HandleBossDied()
{
	if (bGrinders)
	{
		bGrinders = false;
		BP_OnGrindersEnd();
	}
	ClearProps(false);
}

void ABSGrandRecycleur::ClearProps(bool bSilent)
{
	for (FSawRun& Run : Saws)
	{
		DropZone(Run.ZoneId);
		if (Run.Actor.IsValid())
		{
			if (bSilent)
			{
				Run.Actor->Destroy();
			}
			else
			{
				Run.Actor->Retire();
			}
		}
	}
	Saws.Reset();
	TArray<ABSRecycleurCube*> Left;
	for (const TWeakObjectPtr<ABSRecycleurCube>& C : Cubes)
	{
		if (C.IsValid())
		{
			Left.Add(C.Get());
		}
	}
	for (const FPulledCube& P : Pulled)
	{
		DropZone(P.ZoneId);
		if (P.Cube.IsValid())
		{
			Left.Add(P.Cube.Get());
		}
	}
	Cubes.Reset();
	Pulled.Reset();
	for (ABSRecycleurCube* Cube : Left)
	{
		if (bSilent)
		{
			Cube->Destroy();
		}
		else
		{
			Cube->Break(false);
		}
	}
}
