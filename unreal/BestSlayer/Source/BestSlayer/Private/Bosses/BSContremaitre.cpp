// Le Contremaître : reprise de src/gameplay/bosses/contremaitre.gd (GDD Boss scriptés, refonte 2026-11-18).
// Positions en cm (Unreal), valeurs des JSON en m, m/s et s : converties avec BSUnits::Meters.

#include "Bosses/BSContremaitre.h"

#include "Match/BSArenaShiftStage.h"
#include "Audio/BSAudioSubsystem.h"

#include "Components/CapsuleComponent.h"
#include "Enemies/BSEnemyBase.h"
#include "CoreGlobals.h"
#include "Engine/World.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "Net/BSNetFixedZone.h"
#include "Vfx/BSVfxWorld.h"

namespace
{
	const FName CtmHook(TEXT("hook"));
	const FName CtmPilon(TEXT("pilon"));
	const FName CtmChain(TEXT("chain"));
	const FName CtmFurnace(TEXT("furnace"));
	const FName CtmRam(TEXT("ram"));
	const FName CtmLeap(TEXT("leap"));
	const FName CtmSpent(TEXT("spent"));
	const FName CtmPurge(TEXT("purge"));
	const FName CtmGutters(TEXT("gutters"));

	/** Repli si furnace.molten_color manque : orange du feu (code couleur du jeu). */
	const FLinearColor FireOrangeFallback = FLinearColor::FromSRGBColor(FColor(255, 138, 31));

	float CtmM(float Meters) { return BSUnits::Meters(Meters); }
	FVector CtmFlat(const FVector& V) { return FVector(V.X, V.Y, 0.f); }
}

namespace
{
	FLinearColor MoltenOf(const FBSBossData& Boss)
	{
		const FBSBossAttackData* F = Boss.Attacks.Find(TEXT("furnace"));
		const FLinearColor* C = F ? F->Colors.Find(TEXT("molten_color")) : nullptr;
		return C ? *C : FireOrangeFallback;
	}
}

ABSContremaitre::ABSContremaitre()
{
	BossId = TEXT("contremaitre");
}

void ABSContremaitre::OnBossSetup()
{
	HookPoint = GetActorLocation();
}

FVector ABSContremaitre::IdleMove(const FVector& ToTarget, float DistCm)
{
	// Hors de portée de toutes ses attaques, il presse le pas : on ne le promène pas à distance.
	const float Rush = DistCm > CtmM(Boss.RushRange) ? Boss.RushSpeedMult : 1.f;
	return ToTarget / FMath::Max(DistCm, 1.f) * MoveSpeedCm * Rush;
}

float ABSContremaitre::IncomingMultiplier() const
{
	// Essoufflé après la Coulée : fourneau ouvert, il encaisse davantage.
	const float Exposed = SpentLeft > 0.f ? AttackNumber(CtmFurnace, TEXT("exposed_mult"), 1.5f) : 1.f;
	return Super::IncomingMultiplier() * Exposed;
}

// --- Préparation et départ des attaques -----------------------------------------------------------------------------

void ABSContremaitre::OnWindupStart(FName AttackId)
{
	ClearZones();
	const FVector Here = FeetLocation();
	if (AttackId == CtmHook)
	{
		HookDir = HasTarget() ? TargetOffset().GetSafeNormal() : Forward();
		HookZone = AddSweep(Here, HookDir, CtmM(N(TEXT("range"), 14.f)), CtmM(N(TEXT("width"), 1.4f)) * 0.5f, TelegraphColor);
	}
	else if (AttackId == CtmPilon)
	{
		PilonCenter = PilonTarget();
		PilonZone = AddZone(EBSBossZoneShape::Disc, PilonCenter, Forward(), CtmM(N(TEXT("radius"), 3.5f)), 0.f, TelegraphColor);
	}
	else if (AttackId == CtmChain)
	{
		AddZone(EBSBossZoneShape::Annulus, Here, Forward(), CtmM(N(TEXT("inner"), 4.f)), CtmM(N(TEXT("outer"), 9.f)), TelegraphColor);
	}
	else if (AttackId == CtmRam)
	{
		RamLeft = FMath::RoundToInt(N(Phases.Phase >= 2 ? TEXT("charges_phase2") : TEXT("charges"), 1.f));
		AimRam();
	}
	else if (AttackId == CtmLeap)
	{
		LeapTo = LeapTarget();
		LeapZone = AddZone(EBSBossZoneShape::Disc, LeapTo, Forward(), CtmM(N(TEXT("radius"), 4.5f)), 0.f, TelegraphColor);
	}
	else if (AttackId == CtmFurnace)
	{
		Lanes = BSContremaitreMath::StarDirs(Rng.FRandRange(0.f, UE_TWO_PI), FMath::RoundToInt(N(TEXT("lanes"), 5.f)));
		for (const FVector& Dir : Lanes)
		{
			AddZone(EBSBossZoneShape::Corridor, Here + Dir * CtmM(N(TEXT("start"), 1.7f)), Dir, CtmM(N(TEXT("length"), 12.f)),
				CtmM(N(TEXT("width"), 1.8f)), MoltenOf(Boss));
		}
	}
}

void ABSContremaitre::WindupTick(float T, float Dt, const FVector& ToTarget)
{
	if (CurrentAttack == CtmHook)
	{
		Face(HookDir, Dt);
	}
	else if (CurrentAttack == CtmRam)
	{
		Face(RamDir, Dt);
	}
	else if (CurrentAttack == CtmLeap)
	{
		// La zone d'atterrissage suit le héros, puis se fige : le reste de la préparation sert à en sortir.
		if (T <= N(TEXT("follow_share"), 0.6f) && HasTarget())
		{
			LeapTo = LeapTarget();
			MoveZone(LeapZone, LeapTo);
		}
		Face(LeapTo - GetActorLocation(), Dt);
	}
	else
	{
		Face(ToTarget, Dt);
	}
}

bool ABSContremaitre::OnRelease(FName AttackId)
{
	if (AttackId == CtmHook)
	{
		SetZonesProgress(1.f); // la bande reste tant que le crochet vole (SetHookStep l'efface)
		HookFrom = FeetLocation() + FVector(0.f, 0.f, CtmM(N(TEXT("height"), 1.4f)));
		HookDist = 0.f;
		HookPoint = HookFrom;
		Hooked = nullptr;
		SetHookStep(EBSHookStep::Fly);
	}
	else if (AttackId == CtmPilon)
	{
		PilonDone = 0;
		PilonStrike();
		// Un pilon à un seul impact a déjà fini : la base passe à la récupération.
		return PilonWait >= 0.f;
	}
	else if (AttackId == CtmChain)
	{
		ChainTime = 0.f;
		const FVector F = Forward();
		ChainAngle = FMath::Atan2(F.Y, F.X);
		ChainHits.Reset();
	}
	else if (AttackId == CtmRam)
	{
		StartRamRun();
	}
	else if (AttackId == CtmLeap)
	{
		// La zone de la préparation reste la même (même contour organique) : elle se fige, pleine, au décollage.
		MoveZone(LeapZone, LeapTo);
		SetZonesProgress(1.f);
		LeapFrom = GetActorLocation();
		LeapT = 0.f;
		bLeapWhistled = false;
		GetCharacterMovement()->SetMovementMode(MOVE_Flying);
		GetCharacterMovement()->StopMovementImmediately();
		Shake(0.3f);
	}
	else if (AttackId == CtmFurnace)
	{
		BurnLeft = N(TEXT("burn_time"), 2.f);
		BurnTick = 0.f;
		// La fonte creuse le sol : ses rigoles se rallumeront sous ses grands chocs (phase 2).
		Gutters.Reset();
		for (const FVector& Dir : Lanes)
		{
			FBSBossStrike S;
			S.Shape = FBSBossStrike::EShape::Corridor;
			S.Center = FeetLocation() + Dir * CtmM(N(TEXT("start"), 1.7f));
			S.Dir = Dir;
			S.SizeA = CtmM(N(TEXT("length"), 12.f));
			S.SizeB = CtmM(OptionalNumber(CtmGutters, TEXT("width"), 1.8f));
			S.At = S.Warn = OptionalNumber(CtmGutters, TEXT("delay"), 1.1f);
			Gutters.Add(S);
		}
		GuttersRest = N(TEXT("burn_time"), 2.f) + OptionalNumber(CtmGutters, TEXT("rest"), 5.f);
		// Les couloirs du télégraphe cèdent la place à la fonte elle-même : double coup de poings au sol.
		ClearZones();
		Burn(BossDamage(N(TEXT("damage"), 30.f)), N(TEXT("knockback"), 8.f));
		BP_OnFurnace(Lanes, CtmM(N(TEXT("start"), 1.7f)), CtmM(N(TEXT("length"), 12.f)), CtmM(N(TEXT("width"), 1.8f)), MoltenOf(Boss),
			N(TEXT("flow_time"), 0.18f));
		BP_OnImpact(TEXT("furnace"), FeetLocation(), CtmM(N(TEXT("start"), 1.7f)));
		ABSVfxWorld::BossImpact(this, TEXT("furnace"), FeetLocation(), CtmM(N(TEXT("start"), 1.7f)));
		ABSVfxWorld::Furnace(this, Lanes, CtmM(N(TEXT("start"), 1.7f)), CtmM(N(TEXT("length"), 12.f)), CtmM(N(TEXT("width"), 1.8f)),
			N(TEXT("flow_time"), 0.18f));
	}
	return true;
}

FVector ABSContremaitre::ActiveTick(float Dt)
{
	if (HookStep != EBSHookStep::None)
	{
		TickHook(Dt);
		return FVector::ZeroVector;
	}
	if (CurrentAttack == CtmPilon)
	{
		return TickPilon(Dt);
	}
	if (CurrentAttack == CtmChain)
	{
		TickChain(Dt);
	}
	else if (CurrentAttack == CtmRam)
	{
		return TickRam(Dt);
	}
	else if (CurrentAttack == CtmLeap)
	{
		TickLeap(Dt);
	}
	else if (CurrentAttack == CtmFurnace)
	{
		BurnLeft -= Dt;
		BurnTick -= Dt;
		if (BurnTick <= 0.f)
		{
			BurnTick = N(TEXT("tick"), 0.5f);
			Burn(BossDamage(N(TEXT("burn_dps"), 16.f)) * BurnTick, 0.f);
		}
		if (BurnLeft <= 0.f)
		{
			// Essoufflé : il s'affaisse, poings au sol, le temps de la fenêtre de punition.
			Spend(N(TEXT("exhausted"), 1.5f));
			BP_OnFurnaceEnd();
			ABSVfxWorld::FurnaceEnd(this);
			FinishActive(SpentLeft);
		}
	}
	else
	{
		FinishActive();
	}
	return FVector::ZeroVector;
}

void ABSContremaitre::Spend(float Seconds)
{
	SpentLeft = Seconds;
	ForcedClip = CtmSpent;
	ForcedClipTime = Seconds;
}

// --- Ripostes, rigoles et coup de main (réglages Unreal) ------------------------------------------------------------

void ABSContremaitre::OnRiposteStart(FName AttackId)
{
	SpentLeft = 0.f;
	StuckLeft = 0.f;
	ForcedClip = NAME_None;
}

float ABSContremaitre::OnRiposteDone(FName AttackId)
{
	if (AttackId != CtmPurge)
	{
		return -1.f;
	}
	// La Purge vide son fourneau : il reste ouvert, comme après la Coulée. Qui est sorti à temps revient frapper.
	Spend(AttackNumber(CtmPurge, TEXT("exhausted"), 1.5f));
	return SpentLeft;
}

void ABSContremaitre::Relight()
{
	if (Phases.Phase < 2 || GuttersRest > 0.f || Gutters.Num() == 0 || !HasAttack(CtmGutters))
	{
		return;
	}
	GuttersRest = OptionalNumber(CtmGutters, TEXT("rest"), 5.f);
	StartMemory(CtmGutters, Gutters);
	UBSAudioSubsystem::Cue(this, TEXT("contremaitre.gutters"), Gutters[0].Center, TEXT("contremaitre"), true);
}

void ABSContremaitre::OnHeroHit(AActor* Hero, float Applied, FName Tag)
{
	// Coup de main (coop) : les alliés du héros accroché frappent la machine, le treuil lâche. Seul, on sort au dash.
	const int32 Needed = FMath::RoundToInt(OptionalNumber(CtmHook, TEXT("cut_hits"), 0.f));
	if (Needed <= 0 || (HookStep != EBSHookStep::Pull && HookStep != EBSHookStep::Slam) || !Hooked.IsValid() || Hero == Hooked.Get())
	{
		return;
	}
	CutHits += BSBossRiposteRules::CutWorth(Stagger.GainFor(Tag.IsNone() ? FName(TEXT("normal")) : Tag, false), OptionalNumber(CtmHook, TEXT("cut_heavy_gain"), 0.f), Needed);
	if (CutHits >= Needed)
	{
		UBSAudioSubsystem::Cue(this, TEXT("contremaitre.hook_planted"), HookPoint, TEXT("contremaitre"), true);
		Hooked = nullptr;
		BreakOpen(AttackNumber(CtmHook, TEXT("cut_open"), 1.5f));
		AddStaggerAmount(AttackNumber(CtmHook, TEXT("cut_stagger"), 0.f));
	}
}

void ABSContremaitre::BossTick(float Dt)
{
	GuttersRest = FMath::Max(GuttersRest - Dt, 0.f);
	SpentLeft = FMath::Max(SpentLeft - Dt, 0.f);
	StuckLeft = FMath::Max(StuckLeft - Dt, 0.f);
	if (SpentLeft <= 0.f && StuckLeft <= 0.f && ForcedClip == CtmSpent)
	{
		ForcedClip = NAME_None;
	}
}

void ABSContremaitre::OnPhaseEntered(int32 NewPhase)
{
	if (NewPhase != 2)
	{
		return;
	}
	if (HasAttack(CtmGutters))
	{
		NextAttack = CtmFurnace; // il ouvre la phase en coulant ses rigoles dans le sol
	}
	// Phase 2 : il siffle des renforts autour de lui (bosses.json > phase2_adds, phase2_add_type, phase2_add_distance).
	const int32 Count = Boss.Phase2Adds;
	TArray<FVector> Points;
	for (int32 i = 0; i < Count; ++i)
	{
		const float A = UE_TWO_PI * static_cast<float>(i) / static_cast<float>(FMath::Max(Count, 1));
		Points.Add(FeetLocation() + FVector(FMath::Cos(A), FMath::Sin(A), 0.f) * CtmM(Boss.Phase2AddDistance));
	}
	// Les vagues les placent au sol, dans l'arène, loin des héros, les annoncent et les comptent.
	if (OnRequestAdds.IsBound())
	{
		OnRequestAdds.Broadcast(this, Boss.Phase2AddType, Points);
		return;
	}
	const TSubclassOf<ABSEnemyBase>* AddClass = AddClasses.Find(Boss.Phase2AddType);
	if (!AddClass || !*AddClass || !GetWorld())
	{
		return;
	}
	const ACharacter* Cdo = (*AddClass)->GetDefaultObject<ACharacter>();
	const float HalfHeight = Cdo && Cdo->GetCapsuleComponent() ? Cdo->GetCapsuleComponent()->GetScaledCapsuleHalfHeight() : 90.f;
	for (FVector Feet : Points)
	{
		// Sans directeur de vagues : gardé dans l'arène (carré de demi-côté ArenaHalfSizeM, marge d'un mètre).
		const float Limit = CtmM(ArenaHalfSizeM - 1.f);
		Feet = GroundAt(FVector(FMath::Clamp(Feet.X, ArenaCenter.X - Limit, ArenaCenter.X + Limit),
			FMath::Clamp(Feet.Y, ArenaCenter.Y - Limit, ArenaCenter.Y + Limit), Feet.Z));
		const FVector At = Feet + FVector(0.f, 0.f, HalfHeight);
		const FTransform Xf(FRotator(0.f, (GetActorLocation() - At).Rotation().Yaw, 0.f), At);
		ABSEnemyBase* Add = GetWorld()->SpawnActorDeferred<ABSEnemyBase>(*AddClass, Xf, nullptr, nullptr,
			ESpawnActorCollisionHandlingMethod::AdjustIfPossibleButAlwaysSpawn);
		if (Add)
		{
			Add->AISeed = static_cast<int32>(HashCombine(GetTypeHash(AISeed), GetTypeHash(Feet))); // hors du flux du boss
			Add->FinishSpawning(Xf);
		}
	}
}

void ABSContremaitre::CleanupEffects()
{
	ClearZones();
	if (BurnLeft > 0.f)
	{
		BP_OnFurnaceEnd();
		ABSVfxWorld::FurnaceEnd(this);
	}
	ForcedClip = NAME_None;
	if (HookStep != EBSHookStep::None)
	{
		HookStep = EBSHookStep::None;
		BP_OnHook(EBSHookStep::None, HookPoint);
	}
	BurnLeft = 0.f;
	bRamRunning = false;
	bRamRetarget = false;
	StuckLeft = 0.f;
	RestoreCollision();
	if (LeapT >= 0.f)
	{
		// Étourdi en plein saut : il retombe là où il est, au sol.
		SetActorLocation(FVector(GetActorLocation().X, GetActorLocation().Y, LeapFrom.Z));
		GetCharacterMovement()->SetMovementMode(MOVE_Walking);
	}
	LeapT = -1.f;
}

// --- Grappin --------------------------------------------------------------------------------------------------------

float ABSContremaitre::FollowUpWindupS(FName From, FName To) const
{
	if (From != CtmHook || To != CtmPilon)
	{
		return 0.f;
	}
	const float Alone = FMath::Max(AttackNumber(CtmHook, TEXT("slam_windup"), 0.5f), Common.MinTelegraph);
	// À plusieurs, le treuil peine sous le poids : le pilon tarde, les alliés ont le temps de frapper la machine
	return LivingHeroes().Num() > 1 ? FMath::Max(Alone, OptionalNumber(CtmHook, TEXT("coop_slam_windup"), 0.f)) : Alone;
}

void ABSContremaitre::SetHookStep(EBSHookStep Step)
{
	HookStep = Step;
	StepTime = 0.f;
	if (Step == EBSHookStep::Pull || Step == EBSHookStep::Anchored) { ClearZones(); } // le crochet ne blesse plus
	BP_OnHook(Step, HookPoint);
	if (Step == EBSHookStep::Anchored) { UBSAudioSubsystem::Cue(this, TEXT("contremaitre.hook_planted"), HookPoint, TEXT("contremaitre"), true); }
}

void ABSContremaitre::TickHook(float Dt)
{
	StepTime += Dt;
	switch (HookStep)
	{
	case EBSHookStep::Fly:
	{
		const float Range = CtmM(AttackNumber(CtmHook, TEXT("range"), 14.f));
		const FVector Before = HookFrom + HookDir * HookDist;
		HookDist = FMath::Min(HookDist + CtmM(AttackNumber(CtmHook, TEXT("speed"), 30.f)) * Dt, Range);
		// Le crochet traverse le décor (contremaitre.gd) : il frappe tout le couloir annoncé, derrière un pilier aussi
		const FVector After = HookFrom + HookDir * HookDist;
		HookPoint = After;
		const float HalfW = CtmM(AttackNumber(CtmHook, TEXT("width"), 1.4f)) * 0.5f;
		for (AActor* Hero : LivingHeroes())
		{
			const FVector P = FVector(Hero->GetActorLocation().X, Hero->GetActorLocation().Y, After.Z);
			const float D = FMath::PointDistToSegment(P, Before, After);
			if (D <= HalfW + HeroRadius(Hero)
				&& HitHero(Hero, BossDamage(AttackNumber(CtmHook, TEXT("damage"), 12.f)), 0.f, GetActorLocation(), false, CtmHook) > 0.f)
			{
				Hooked = Hero;
				CutHits = 0;
				SetHookStep(EBSHookStep::Pull);
				return;
			}
		}
		if (HookDist >= Range)
		{
			SetHookStep(EBSHookStep::Anchored); // clang sec du crochet planté (son dans le Blueprint)
		}
		break;
	}
	case EBSHookStep::Pull:
	{
		AActor* Hero = Hooked.Get();
		if (!Hero || !LivingHeroes().Contains(Hero))
		{
			EndHook(false);
			return;
		}
		const FVector ToBoss = CtmFlat(GetActorLocation() - Hero->GetActorLocation());
		if (ToBoss.Size() <= CtmM(AttackNumber(CtmHook, TEXT("pull_to"), 3.f)) || StepTime >= AttackNumber(CtmHook, TEXT("pull_max_time"), 1.f))
		{
			SlamWait = FollowUpWindupS(CtmHook, CtmPilon);
			// Le coup de pilon qui suit : le modèle joue attack_pilon, les valeurs restent celles du grappin.
			CurrentAttack = CtmPilon;
			PilonCenter = GroundAt(Hero->GetActorLocation());
			PilonZone = AddZone(EBSBossZoneShape::Disc, PilonCenter, Forward(), CtmM(AttackNumber(CtmPilon, TEXT("radius"), 3.5f)), 0.f, TelegraphColor);
			SetHookStep(EBSHookStep::Slam);
			// Coup lisible malgré sa préparation courte : pilon levé, lueur et son de préparation comme une attaque tirée.
			BP_OnWindup(TEXT("hook_slam"), SlamWait);
			return;
		}
		Hero->AddActorWorldOffset(ToBoss.GetSafeNormal() * CtmM(AttackNumber(CtmHook, TEXT("pull_speed"), 22.f)) * Dt, true);
		HookPoint = Hero->GetActorLocation();
		break;
	}
	case EBSHookStep::Slam:
	{
		SetZonesProgress(StepTime / SlamWait);
		SetGlow(FMath::Min(StepTime / SlamWait * 4.f, 1.f), StepTime / SlamWait);
		if (StepTime >= SlamWait)
		{
			SetGlow(0.f);
			const float R = CtmM(AttackNumber(CtmPilon, TEXT("radius"), 3.5f));
			GroundImpact(PilonCenter, R, BossDamage(AttackNumber(CtmPilon, TEXT("damage"), 26.f)), AttackNumber(CtmPilon, TEXT("knockback"), 10.f), CtmPilon, CtmPilon);
			EndHook(false);
		}
		break;
	}
	case EBSHookStep::Anchored:
		if (StepTime >= AttackNumber(CtmHook, TEXT("anchor_time"), 1.6f))
		{
			EndHook(Phases.Phase >= 2 && Rng.FRand() < AttackNumber(CtmHook, TEXT("chain_chance"), 0.5f));
		}
		break;
	default:
		break;
	}
}

void ABSContremaitre::EndHook(bool bChainNext)
{
	ClearZones();
	HookStep = EBSHookStep::None;
	BP_OnHook(EBSHookStep::None, HookPoint);
	Hooked = nullptr;
	if (bChainNext && HasTarget())
	{
		BeginAttack(CtmChain);
	}
	else
	{
		FinishActive();
	}
}

// --- Marche du pilon ------------------------------------------------------------------------------------------------

FVector ABSContremaitre::PilonTarget() const
{
	return GroundAt(GetActorLocation() + Forward() * CtmM(AttackNumber(CtmPilon, TEXT("reach"), 4.f)));
}

void ABSContremaitre::PilonStrike()
{
	ClearZones();
	PilonZone = 0;
	const int32 Hits = FMath::RoundToInt(AttackNumber(CtmPilon, Phases.Phase >= 2 ? TEXT("hits_phase2") : TEXT("hits"), 3.f));
	const bool bLast = PilonDone + 1 >= Hits;
	GroundImpact(PilonCenter, CtmM(AttackNumber(CtmPilon, TEXT("radius"), 3.5f)), BossDamage(AttackNumber(CtmPilon, TEXT("damage"), 26.f)),
		AttackNumber(CtmPilon, TEXT("knockback"), 10.f), CtmPilon, bLast ? FName(TEXT("pilon_final")) : CtmPilon);
	++PilonDone;
	if (bLast)
	{
		// L'onde naît sous le boss : un coup de talon visible à son pied la fait partir.
		const float RingStart = AttackNumber(CtmPilon, TEXT("ring_start"), 2.f);
		BP_OnImpact(TEXT("pilon_stomp"), FeetLocation(), CtmM(RingStart));
		ABSVfxWorld::BossImpact(this, TEXT("pilon_stomp"), FeetLocation(), CtmM(RingStart));
		SpawnShockwave(FeetLocation(), RingStart, AttackNumber(CtmPilon, TEXT("ring_end"), 11.f), AttackNumber(CtmPilon, TEXT("ring_time"), 0.9f),
			AttackNumber(CtmPilon, TEXT("ring_width"), 1.f), BossDamage(AttackNumber(CtmPilon, TEXT("ring_damage"), 24.f)),
			AttackNumber(CtmPilon, TEXT("jump_height"), 0.6f), TEXT("pilon_ring"));
		Relight();
		PilonWait = -1.f;
		if (State == EBSBossState::Active)
		{
			FinishActive();
		}
		return;
	}
	PilonWait = FMath::Max(AttackNumber(CtmPilon, TEXT("interval"), 0.55f), Common.MinTelegraph);
	PilonSpan = PilonWait;
}

FVector ABSContremaitre::TickPilon(float Dt)
{
	if (PilonZone == 0) // les zones des rigoles peuvent rester au sol
	{
		// Il avance d'un pas vers sa cible, puis annonce l'impact suivant là où il regarde.
		if (HasTarget())
		{
			Face(TargetOffset(), Dt * 3.f);
		}
		PilonCenter = PilonTarget();
		// Le dernier coup est annoncé à part (pilon_final) : le Blueprint montre que l'onde à sauter va suivre.
		const int32 Hits = FMath::RoundToInt(AttackNumber(CtmPilon, Phases.Phase >= 2 ? TEXT("hits_phase2") : TEXT("hits"), 3.f));
		PilonZone = AddZone(EBSBossZoneShape::Disc, PilonCenter, Forward(), CtmM(AttackNumber(CtmPilon, TEXT("radius"), 3.5f)), 0.f, TelegraphColor,
			PilonDone + 1 >= Hits ? FName(TEXT("pilon_final")) : NAME_None);
	}
	PilonWait -= Dt;
	SetZonesProgress(1.f - PilonWait / FMath::Max(PilonSpan, 0.01f));
	if (PilonWait <= 0.f)
	{
		PilonStrike();
		return FVector::ZeroVector;
	}
	// La marque suit le pas : l'impact tombe toujours devant lui.
	PilonCenter = PilonTarget();
	MoveZone(PilonZone, PilonCenter);
	return PilonWait > AttackNumber(CtmPilon, TEXT("plant_time"), 0.25f) ? Forward() * CtmM(AttackNumber(CtmPilon, TEXT("step_speed"), 3.5f)) : FVector::ZeroVector;
}

// --- Moulinet -------------------------------------------------------------------------------------------------------

FVector ABSContremaitre::GetWhirlPoint() const
{
	const FVector Dir(FMath::Cos(ChainAngle), FMath::Sin(ChainAngle), 0.f);
	const float Reach = CtmM(AttackNumber(CtmChain, TEXT("outer"), 9.f) * AttackNumber(CtmChain, TEXT("chain_reach"), 0.95f));
	return FeetLocation() + Dir * Reach + FVector(0.f, 0.f, CtmM(AttackNumber(CtmChain, TEXT("chain_height"), 0.35f)));
}

void ABSContremaitre::TickChain(float Dt)
{
	const float TurnTime = FMath::Max(N(TEXT("turn_time"), 0.9f), 0.05f);
	const float Before = ChainAngle;
	ChainTime += Dt;
	ChainAngle += UE_TWO_PI / TurnTime * Dt;
	const int32 Turn = FMath::FloorToInt(ChainTime / TurnTime);
	const FVector Center = FeetLocation();
	for (AActor* Hero : LivingHeroes())
	{
		const FVector Feet = HeroFeet(Hero);
		if (!BSContremaitreMath::InAnnulus(Feet, Center, CtmM(N(TEXT("inner"), 4.f)), CtmM(N(TEXT("outer"), 9.f)))
			|| Feet.Z - Center.Z >= CtmM(N(TEXT("jump_height"), 0.6f)))
		{
			continue;
		}
		const FVector Rel = Feet - Center;
		const int32* Last = ChainHits.Find(Hero);
		if (BSContremaitreMath::ChainCrossed(FMath::Atan2(Rel.Y, Rel.X), Before, ChainAngle) && (!Last || *Last < Turn))
		{
			ChainHits.Add(Hero, Turn);
			HitHero(Hero, BossDamage(N(TEXT("damage"), 22.f)), N(TEXT("knockback"), 12.f), Center, true, CtmChain);
		}
	}
	if (ChainTime >= TurnTime * N(TEXT("turns"), 2.f))
	{
		ClearZones();
		FinishActive();
	}
}

// --- Coulée ---------------------------------------------------------------------------------------------------------

float ABSContremaitre::GetFurnaceFlow() const
{
	const float Total = FMath::Max(AttackNumber(CtmFurnace, TEXT("burn_time"), 2.f), 0.01f);
	return BurnLeft > 0.f ? 1.f - BurnLeft / Total : 0.f;
}

void ABSContremaitre::Burn(float Amount, float KnockbackMS)
{
	const FVector Here = FeetLocation();
	const float Start = CtmM(AttackNumber(CtmFurnace, TEXT("start"), 1.7f));
	const float Length = CtmM(AttackNumber(CtmFurnace, TEXT("length"), 12.f));
	const float HalfW = CtmM(AttackNumber(CtmFurnace, TEXT("width"), 1.8f)) * 0.5f;
	const auto InLane = [Dirs = Lanes, Here, Start, Length, HalfW](const AActor& Hero)
	{
		for (const FVector& Dir : Dirs)
		{
			if (BSContremaitreMath::InCorridor(Hero.GetActorLocation(), Here + Dir * Start, Dir, Length, HalfW)) { return true; }
		}
		return false;
	};
	const FBSNetFixedZone Zone(InLane);
	for (AActor* Hero : LivingHeroes())
	{
		if (InLane(*Hero))
		{
			HitHero(Hero, Amount, KnockbackMS, Here, true, CtmFurnace, TEXT("feu"), KnockbackMS <= 0.f);
		}
	}
}

// --- Bélier ---------------------------------------------------------------------------------------------------------

void ABSContremaitre::AimRam()
{
	ClearZones();
	FVector To = HasTarget() ? TargetOffset() : Forward();
	RamDir = To.SizeSquared() > 1.f ? To.GetSafeNormal() : Forward();
	RamFrom = GroundAt(GetActorLocation());
	const FVector FromArenaM = CtmFlat(RamFrom - ArenaCenter) / BSUnits::CmPerMeter;
	const float LenM = BSContremaitreMath::RamLength(FromArenaM, RamDir, WallDistanceM(RamDir), ArenaHalfSizeM,
		AttackNumber(CtmRam, TEXT("max_length"), 40.f), AttackNumber(CtmRam, TEXT("min_length"), 10.f), AttackNumber(CtmRam, TEXT("wall_margin"), 2.5f));
	RamLen = CtmM(LenM);
	AddSweep(RamFrom, RamDir, RamLen, CtmM(AttackNumber(CtmRam, TEXT("width"), 4.f)) * 0.5f, TelegraphColor);
}

float ABSContremaitre::WallDistanceM(const FVector& Dir) const
{
	// Premier décor statique dans Dir, à wall_ray_height du sol ; −1 si aucun.
	const FVector From = FeetLocation() + FVector(0.f, 0.f, CtmM(AttackNumber(CtmRam, TEXT("wall_ray_height"), 1.f)));
	const FVector To = From + Dir * CtmM(AttackNumber(CtmRam, TEXT("max_length"), 40.f));
	FHitResult Hit;
	FCollisionQueryParams Params(SCENE_QUERY_STAT(BSRamWall), false, this);
	if (!GetWorld() || !GetWorld()->LineTraceSingleByObjectType(Hit, From, To, FCollisionObjectQueryParams(ECC_WorldStatic), Params))
	{
		return -1.f;
	}
	return FVector::Dist2D(From, Hit.ImpactPoint) / BSUnits::CmPerMeter;
}

void ABSContremaitre::StartRamRun()
{
	bRamRunning = true;
	bRamRetarget = false;
	RamHits.Reset();
	RamStall = 0;
	RamFrom = GroundAt(GetActorLocation());
	RamStallFrame = 0;
	RamFrames = 0;
	// Charge : il traverse héros et sbires (le corps percute par requête), pas le décor.
	if (!bPassThroughPawns)
	{
		bPassThroughPawns = true;
		PawnResponseBeforeRam = GetCapsuleComponent()->GetCollisionResponseToChannel(ECC_Pawn);
		GetCapsuleComponent()->SetCollisionResponseToChannel(ECC_Pawn, ECR_Ignore);
	}
	SetZonesProgress(1.f);
	BP_OnRamStart(RamDir);
	ABSVfxWorld::RamStart(this, RamDir);
	UBSAudioSubsystem::Cue(this, TEXT("contremaitre.ram_start"), GetActorLocation(), TEXT("contremaitre"), true);
}

void ABSContremaitre::RestoreCollision()
{
	if (bPassThroughPawns)
	{
		bPassThroughPawns = false;
		GetCapsuleComponent()->SetCollisionResponseToChannel(ECC_Pawn, PawnResponseBeforeRam);
	}
}

FVector ABSContremaitre::TickRam(float Dt)
{
	if (bRamRetarget)
	{
		StepTime += Dt;
		const float Wait = FMath::Max(AttackNumber(CtmRam, TEXT("retarget_windup"), 0.6f), Common.MinTelegraph);
		SetZonesProgress(StepTime / Wait);
		Face(RamDir, Dt * 2.f);
		if (StepTime >= Wait)
		{
			StartRamRun();
		}
		return FVector::ZeroVector;
	}
	if (!bRamRunning)
	{
		return FVector::ZeroVector;
	}
	Face(RamDir, Dt * 4.f);
	const FVector Here = GroundAt(GetActorLocation());
	const float Along = FVector::DotProduct(Here - RamFrom, RamDir);
	// Son corps percute tout héros sur son passage, une fois par charge, et l'éjecte sur le côté.
	const float Half = CtmM(AttackNumber(CtmRam, TEXT("width"), 4.f)) * 0.5f;
	for (AActor* Hero : HeroesInDisc(Here, Half))
	{
		if (RamHits.Contains(Hero))
		{
			continue;
		}
		const FVector Rel = CtmFlat(Hero->GetActorLocation() - Here);
		FVector Side = Rel - RamDir * FVector::DotProduct(Rel, RamDir);
		Side = Side.Size() > 5.f ? Side.GetSafeNormal() : FVector::CrossProduct(RamDir, FVector::UpVector);
		const FVector PushFrom = Hero->GetActorLocation() - Side * 100.f;
		if (HitHero(Hero, BossDamage(AttackNumber(CtmRam, TEXT("damage"), 34.f)), AttackNumber(CtmRam, TEXT("knockback"), 14.f), PushFrom, false, CtmRam) > 0.f)
		{
			RamHits.Add(Hero);
			Shake(0.35f);
		}
	}
	// Bloqué par un obstacle bas : il s'y écrase aussi (on peut l'arrêter avec le décor).
	const float Speed = CtmM(AttackNumber(CtmRam, TEXT("speed"), 19.f));
	// Vitesse réelle du composant (après glissement contre le décor), lue une fois par image : un à-coup de l'image
	// (plusieurs pas d'IA par image) ne passe pas pour un mur. La première image de la charge ne compte pas.
	if (GFrameCounter != RamStallFrame)
	{
		RamStallFrame = GFrameCounter;
		const float Real = GetCharacterMovement()->Velocity.Size2D();
		RamStall = (++RamFrames > 2 && Real < Speed * 0.3f) ? RamStall + 1 : 0;
	}
	if (Along >= RamLen - 20.f || RamStall >= 3)
	{
		RamCrash();
		return FVector::ZeroVector;
	}
	return RamDir * Speed;
}

void ABSContremaitre::RamCrash()
{
	ClearZones();
	RestoreCollision();
	bRamRunning = false;
	const float Width = CtmM(AttackNumber(CtmRam, TEXT("width"), 4.f));
	// Le mur encaisse : éclats de pierre, poussière qui retombe, étincelles sur l'avant du robot.
	BP_OnRamCrash(GetActorLocation() + RamDir * Width * 0.5f, -RamDir);
	ABSVfxWorld::RamCrash(this, GetActorLocation() + RamDir * Width * 0.5f, -RamDir);
	BP_OnImpact(TEXT("ram_crash"), FeetLocation(), CtmM(1.5f));
	Shake(AttackNumber(CtmRam, TEXT("crash_shake"), 0.7f));
	SpawnShockwave(FeetLocation(), 1.5f, AttackNumber(CtmRam, TEXT("crash_ring_end"), 8.f), AttackNumber(CtmRam, TEXT("crash_ring_time"), 0.6f),
		AttackNumber(CtmRam, TEXT("crash_ring_width"), 1.f), BossDamage(AttackNumber(CtmRam, TEXT("crash_ring_damage"), 18.f)),
		AttackNumber(CtmRam, TEXT("jump_height"), 0.6f), TEXT("ram_ring"));
	Relight();
	--RamLeft;
	if (RamLeft > 0 && HasTarget())
	{
		AimRam();
		bRamRetarget = true;
		StepTime = 0.f;
		BP_OnRamRetarget(RamDir, FMath::Max(AttackNumber(CtmRam, TEXT("retarget_windup"), 0.6f), Common.MinTelegraph));
		UBSAudioSubsystem::Cue(this, TEXT("boss.windup"), GetActorLocation(), BossId.ToString(), true);   // `contremaitre.gd:599`
		return;
	}
	// Coincé contre le mur, sonné : la fenêtre de punition.
	StuckLeft = AttackNumber(CtmRam, TEXT("stuck"), 1.4f);
	ForcedClip = CtmSpent;
	ForcedClipTime = StuckLeft;
	FinishActive(StuckLeft);
}

// --- Chute de la presse ---------------------------------------------------------------------------------------------

FVector ABSContremaitre::LeapTarget() const
{
	// Sous le héros visé, gardé dans l'arène (carré de demi-côté ArenaHalfSizeM, moins le rayon).
	const FVector At = HasTarget() ? GetTarget()->GetActorLocation() : GetActorLocation() + Forward() * CtmM(8.f);
	const float Limit = CtmM(ArenaHalfSizeM - AttackNumber(CtmLeap, TEXT("radius"), 4.5f));
	const FVector Spot(FMath::Clamp(At.X, ArenaCenter.X - Limit, ArenaCenter.X + Limit), FMath::Clamp(At.Y, ArenaCenter.Y - Limit, ArenaCenter.Y + Limit), 0.f);
	return GroundAt(ABSArenaShift::LandingFor(GetWorld(), Spot, GetCapsuleComponent()->GetScaledCapsuleRadius()));
}

void ABSContremaitre::TickLeap(float Dt)
{
	if (LeapT < 0.f)
	{
		return;
	}
	const float Air = FMath::Max(N(TEXT("air_time"), 1.f), 0.1f);
	const float Rise = N(TEXT("rise_share"), 0.4f);
	const float Hold = N(TEXT("hold_share"), 0.2f);
	LeapT += Dt;
	const float K = FMath::Clamp(LeapT / Air, 0.f, 1.f);
	const FVector Ground(LeapTo.X, LeapTo.Y, LeapFrom.Z);
	SetActorLocation(FMath::Lerp(LeapFrom, Ground, BSContremaitreMath::LeapGlide(K, Rise, Hold))
		+ FVector(0.f, 0.f, CtmM(BSContremaitreMath::LeapHeight(K, N(TEXT("height"), 7.f), Rise, Hold))));
	// Sifflement de la masse qui tombe, avant le contact.
	if (!bLeapWhistled && LeapT >= Air - N(TEXT("whistle_lead_s"), 0.6f))
	{
		bLeapWhistled = true;
		BP_OnLeapWhistle(LeapTo);
		UBSAudioSubsystem::Cue(this, TEXT("contremaitre.leap_whistle"), LeapTo + FVector(0.f, 0.f, 600.f), TEXT("contremaitre"), true);
	}
	if (K < 1.f)
	{
		return;
	}
	LeapT = -1.f;
	SetActorLocation(Ground);
	GetCharacterMovement()->SetMovementMode(MOVE_Walking);
	ClearZones();
	GroundImpact(LeapTo, CtmM(N(TEXT("radius"), 4.5f)), BossDamage(N(TEXT("damage"), 32.f)), N(TEXT("knockback"), 12.f), CtmPilon, CtmLeap);
	Shake(N(TEXT("shake"), 0.9f));
	SpawnShockwave(LeapTo, N(TEXT("ring_start"), 4.f), N(TEXT("ring_end"), 14.f), N(TEXT("ring_time"), 0.9f), N(TEXT("ring_width"), 1.f),
		BossDamage(N(TEXT("ring_damage"), 22.f)), N(TEXT("jump_height"), 0.6f), TEXT("leap_ring"));
	Relight();
	FinishActive();
}
