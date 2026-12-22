// Le Contremaître : reprise de src/gameplay/bosses/contremaitre.gd (GDD Boss scriptés, refonte 2026-11-18).
// Positions en cm (Unreal), valeurs des JSON en m, m/s et s : converties avec BSUnits::Meters.

#include "Bosses/BSContremaitre.h"
#include "Audio/BSAudioSubsystem.h"

#include "Components/CapsuleComponent.h"
#include "Enemies/BSEnemyBase.h"
#include "Engine/World.h"
#include "GameFramework/CharacterMovementComponent.h"

namespace
{
	const FName Hook(TEXT("hook"));
	const FName Pilon(TEXT("pilon"));
	const FName Chain(TEXT("chain"));
	const FName Furnace(TEXT("furnace"));
	const FName Ram(TEXT("ram"));
	const FName Leap(TEXT("leap"));
	const FName Spent(TEXT("spent"));

	/** Repli si furnace.molten_color manque : orange du feu (code couleur du jeu). */
	const FLinearColor FireOrangeFallback(1.f, 0.54f, 0.12f, 1.f);

	float M(float Meters) { return BSUnits::Meters(Meters); }
	FVector Flat(const FVector& V) { return FVector(V.X, V.Y, 0.f); }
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
	const float Rush = DistCm > M(Boss.RushRange) ? Boss.RushSpeedMult : 1.f;
	return ToTarget / FMath::Max(DistCm, 1.f) * MoveSpeedCm * Rush;
}

float ABSContremaitre::IncomingMultiplier() const
{
	// Essoufflé après la Coulée : fourneau ouvert, il encaisse davantage.
	const float Exposed = SpentLeft > 0.f ? AttackNumber(Furnace, TEXT("exposed_mult"), 1.5f) : 1.f;
	return Super::IncomingMultiplier() * Exposed;
}

// --- Préparation et départ des attaques -----------------------------------------------------------------------------

void ABSContremaitre::OnWindupStart(FName AttackId)
{
	ClearZones();
	const FVector Here = FeetLocation();
	if (AttackId == Hook)
	{
		HookDir = HasTarget() ? TargetOffset().GetSafeNormal() : Forward();
		HookZone = AddZone(EBSBossZoneShape::Corridor, Here, HookDir, M(N(TEXT("range"), 14.f)), M(N(TEXT("width"), 1.4f)), TelegraphColor);
	}
	else if (AttackId == Pilon)
	{
		PilonCenter = PilonTarget();
		PilonZone = AddZone(EBSBossZoneShape::Disc, PilonCenter, Forward(), M(N(TEXT("radius"), 3.5f)), 0.f, TelegraphColor);
	}
	else if (AttackId == Chain)
	{
		AddZone(EBSBossZoneShape::Annulus, Here, Forward(), M(N(TEXT("inner"), 4.f)), M(N(TEXT("outer"), 9.f)), TelegraphColor);
	}
	else if (AttackId == Ram)
	{
		RamLeft = FMath::RoundToInt(N(Phases.Phase >= 2 ? TEXT("charges_phase2") : TEXT("charges"), 1.f));
		AimRam();
	}
	else if (AttackId == Leap)
	{
		LeapTo = LeapTarget();
		LeapZone = AddZone(EBSBossZoneShape::Disc, LeapTo, Forward(), M(N(TEXT("radius"), 4.5f)), 0.f, TelegraphColor);
	}
	else if (AttackId == Furnace)
	{
		Lanes = BSContremaitreMath::StarDirs(Rng.FRandRange(0.f, UE_TWO_PI), FMath::RoundToInt(N(TEXT("lanes"), 5.f)));
		for (const FVector& Dir : Lanes)
		{
			AddZone(EBSBossZoneShape::Corridor, Here + Dir * M(N(TEXT("start"), 1.7f)), Dir, M(N(TEXT("length"), 12.f)),
				M(N(TEXT("width"), 1.8f)), MoltenOf(Boss));
		}
	}
}

void ABSContremaitre::WindupTick(float T, float Dt, const FVector& ToTarget)
{
	if (CurrentAttack == Hook)
	{
		Face(HookDir, Dt);
	}
	else if (CurrentAttack == Ram)
	{
		Face(RamDir, Dt);
	}
	else if (CurrentAttack == Leap)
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
	if (AttackId == Hook)
	{
		ClearZones();
		HookFrom = FeetLocation() + FVector(0.f, 0.f, M(N(TEXT("height"), 1.4f)));
		HookDist = 0.f;
		HookPoint = HookFrom;
		Hooked = nullptr;
		SetHookStep(EBSHookStep::Fly);
	}
	else if (AttackId == Pilon)
	{
		PilonDone = 0;
		PilonStrike();
		// Un pilon à un seul impact a déjà fini : la base passe à la récupération.
		return PilonWait >= 0.f;
	}
	else if (AttackId == Chain)
	{
		ChainTime = 0.f;
		const FVector F = Forward();
		ChainAngle = FMath::Atan2(F.Y, F.X);
		ChainHits.Reset();
	}
	else if (AttackId == Ram)
	{
		StartRamRun();
	}
	else if (AttackId == Leap)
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
	else if (AttackId == Furnace)
	{
		BurnLeft = N(TEXT("burn_time"), 2.f);
		BurnTick = 0.f;
		// Les couloirs du télégraphe cèdent la place à la fonte elle-même : double coup de poings au sol.
		ClearZones();
		Burn(BossDamage(N(TEXT("damage"), 30.f)), N(TEXT("knockback"), 8.f));
		BP_OnFurnace(Lanes, M(N(TEXT("start"), 1.7f)), M(N(TEXT("length"), 12.f)), M(N(TEXT("width"), 1.8f)), MoltenOf(Boss),
			N(TEXT("flow_time"), 0.18f));
		BP_OnImpact(TEXT("furnace"), FeetLocation(), M(N(TEXT("start"), 1.7f)));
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
	if (CurrentAttack == Pilon)
	{
		return TickPilon(Dt);
	}
	if (CurrentAttack == Chain)
	{
		TickChain(Dt);
	}
	else if (CurrentAttack == Ram)
	{
		return TickRam(Dt);
	}
	else if (CurrentAttack == Leap)
	{
		TickLeap(Dt);
	}
	else if (CurrentAttack == Furnace)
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
			SpentLeft = N(TEXT("exhausted"), 1.5f);
			ForcedClip = Spent;
			ForcedClipTime = SpentLeft;
			BP_OnFurnaceEnd();
			FinishActive(SpentLeft);
		}
	}
	else
	{
		FinishActive();
	}
	return FVector::ZeroVector;
}

void ABSContremaitre::BossTick(float Dt)
{
	SpentLeft = FMath::Max(SpentLeft - Dt, 0.f);
	StuckLeft = FMath::Max(StuckLeft - Dt, 0.f);
	if (SpentLeft <= 0.f && StuckLeft <= 0.f && ForcedClip == Spent)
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
	// Phase 2 : il siffle des renforts autour de lui (bosses.json > phase2_adds, phase2_add_type, phase2_add_distance).
	const int32 Count = Boss.Phase2Adds;
	TArray<FVector> Points;
	for (int32 i = 0; i < Count; ++i)
	{
		const float A = UE_TWO_PI * static_cast<float>(i) / static_cast<float>(FMath::Max(Count, 1));
		Points.Add(FeetLocation() + FVector(FMath::Cos(A), FMath::Sin(A), 0.f) * M(Boss.Phase2AddDistance));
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
		const float Limit = M(ArenaHalfSizeM - 1.f);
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
		ShoveHeroesOut();
	}
	LeapT = -1.f;
}

// --- Grappin --------------------------------------------------------------------------------------------------------

void ABSContremaitre::SetHookStep(EBSHookStep Step)
{
	HookStep = Step;
	StepTime = 0.f;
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
		const float Range = M(AttackNumber(Hook, TEXT("range"), 14.f));
		const FVector Before = HookFrom + HookDir * HookDist;
		HookDist = FMath::Min(HookDist + M(AttackNumber(Hook, TEXT("speed"), 30.f)) * Dt, Range);
		FVector After = HookFrom + HookDir * HookDist;
		// Le crochet se plante dans le décor qu'il rencontre : un pilier ou une caisse protège du grappin.
		FHitResult Wall;
		FCollisionQueryParams WallParams(SCENE_QUERY_STAT(BSHookWall), false, this);
		const bool bWall = GetWorld()->LineTraceSingleByObjectType(Wall, Before, After, FCollisionObjectQueryParams(ECC_WorldStatic), WallParams);
		if (bWall)
		{
			After = Wall.ImpactPoint;
			HookDist = FVector::Dist(HookFrom, After);
		}
		HookPoint = After;
		const float HalfW = M(AttackNumber(Hook, TEXT("width"), 1.4f)) * 0.5f;
		for (AActor* Hero : LivingHeroes())
		{
			const FVector P = FVector(Hero->GetActorLocation().X, Hero->GetActorLocation().Y, After.Z);
			const float D = FMath::PointDistToSegment(P, Before, After);
			if (D <= HalfW + HeroRadius(Hero)
				&& HitHero(Hero, BossDamage(AttackNumber(Hook, TEXT("damage"), 12.f)), 0.f, GetActorLocation(), false, Hook) > 0.f)
			{
				Hooked = Hero;
				SetHookStep(EBSHookStep::Pull);
				return;
			}
		}
		if (bWall || HookDist >= Range)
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
		const FVector ToBoss = Flat(GetActorLocation() - Hero->GetActorLocation());
		if (ToBoss.Size() <= M(AttackNumber(Hook, TEXT("pull_to"), 3.f)) || StepTime >= AttackNumber(Hook, TEXT("pull_max_time"), 1.f))
		{
			// Le coup de pilon qui suit : le modèle joue attack_pilon, les valeurs restent celles du grappin.
			CurrentAttack = Pilon;
			PilonCenter = GroundAt(Hero->GetActorLocation());
			PilonZone = AddZone(EBSBossZoneShape::Disc, PilonCenter, Forward(), M(AttackNumber(Pilon, TEXT("radius"), 3.5f)), 0.f, TelegraphColor);
			SetHookStep(EBSHookStep::Slam);
			// Coup lisible malgré sa préparation courte : pilon levé, lueur et son de préparation comme une attaque tirée.
			BP_OnWindup(TEXT("hook_slam"), FMath::Max(AttackNumber(Hook, TEXT("slam_windup"), 0.5f), Common.MinTelegraph));
			return;
		}
		Hero->AddActorWorldOffset(ToBoss.GetSafeNormal() * M(AttackNumber(Hook, TEXT("pull_speed"), 22.f)) * Dt, true);
		HookPoint = Hero->GetActorLocation();
		break;
	}
	case EBSHookStep::Slam:
	{
		const float Wait = FMath::Max(AttackNumber(Hook, TEXT("slam_windup"), 0.5f), Common.MinTelegraph);
		SetZonesProgress(StepTime / Wait);
		SetGlow(FMath::Min(StepTime / Wait * 4.f, 1.f));
		if (StepTime >= Wait)
		{
			SetGlow(0.f);
			const float R = M(AttackNumber(Pilon, TEXT("radius"), 3.5f));
			GroundImpact(PilonCenter, R, BossDamage(AttackNumber(Pilon, TEXT("damage"), 26.f)), AttackNumber(Pilon, TEXT("knockback"), 10.f), Pilon);
			EndHook(false);
		}
		break;
	}
	case EBSHookStep::Anchored:
		if (StepTime >= AttackNumber(Hook, TEXT("anchor_time"), 1.6f))
		{
			EndHook(Phases.Phase >= 2 && Rng.FRand() < AttackNumber(Hook, TEXT("chain_chance"), 0.5f));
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
		BeginAttack(Chain);
	}
	else
	{
		FinishActive();
	}
}

// --- Marche du pilon ------------------------------------------------------------------------------------------------

FVector ABSContremaitre::PilonTarget() const
{
	return GroundAt(GetActorLocation() + Forward() * M(AttackNumber(Pilon, TEXT("reach"), 4.f)));
}

void ABSContremaitre::PilonStrike()
{
	ClearZones();
	const int32 Hits = FMath::RoundToInt(AttackNumber(Pilon, Phases.Phase >= 2 ? TEXT("hits_phase2") : TEXT("hits"), 3.f));
	const bool bLast = PilonDone + 1 >= Hits;
	GroundImpact(PilonCenter, M(AttackNumber(Pilon, TEXT("radius"), 3.5f)), BossDamage(AttackNumber(Pilon, TEXT("damage"), 26.f)),
		AttackNumber(Pilon, TEXT("knockback"), 10.f), bLast ? FName(TEXT("pilon_final")) : Pilon);
	++PilonDone;
	if (bLast)
	{
		// L'onde naît sous le boss : un coup de talon visible à son pied la fait partir.
		const float RingStart = AttackNumber(Pilon, TEXT("ring_start"), 2.f);
		BP_OnImpact(TEXT("pilon_stomp"), FeetLocation(), M(RingStart));
		SpawnShockwave(FeetLocation(), RingStart, AttackNumber(Pilon, TEXT("ring_end"), 11.f), AttackNumber(Pilon, TEXT("ring_time"), 0.9f),
			AttackNumber(Pilon, TEXT("ring_width"), 1.f), BossDamage(AttackNumber(Pilon, TEXT("ring_damage"), 24.f)),
			AttackNumber(Pilon, TEXT("jump_height"), 0.6f), TEXT("pilon_ring"));
		PilonWait = -1.f;
		if (State == EBSBossState::Active)
		{
			FinishActive();
		}
		return;
	}
	PilonWait = FMath::Max(AttackNumber(Pilon, TEXT("interval"), 0.55f), Common.MinTelegraph);
	PilonSpan = PilonWait;
}

FVector ABSContremaitre::TickPilon(float Dt)
{
	if (Zones.IsEmpty())
	{
		// Il avance d'un pas vers sa cible, puis annonce l'impact suivant là où il regarde.
		if (HasTarget())
		{
			Face(TargetOffset(), Dt * 3.f);
		}
		PilonCenter = PilonTarget();
		// Le dernier coup est annoncé à part (pilon_final) : le Blueprint montre que l'onde à sauter va suivre.
		const int32 Hits = FMath::RoundToInt(AttackNumber(Pilon, Phases.Phase >= 2 ? TEXT("hits_phase2") : TEXT("hits"), 3.f));
		PilonZone = AddZone(EBSBossZoneShape::Disc, PilonCenter, Forward(), M(AttackNumber(Pilon, TEXT("radius"), 3.5f)), 0.f, TelegraphColor,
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
	return PilonWait > AttackNumber(Pilon, TEXT("plant_time"), 0.25f) ? Forward() * M(AttackNumber(Pilon, TEXT("step_speed"), 3.5f)) : FVector::ZeroVector;
}

// --- Moulinet -------------------------------------------------------------------------------------------------------

FVector ABSContremaitre::GetWhirlPoint() const
{
	const FVector Dir(FMath::Cos(ChainAngle), FMath::Sin(ChainAngle), 0.f);
	const float Reach = M(AttackNumber(Chain, TEXT("outer"), 9.f) * AttackNumber(Chain, TEXT("chain_reach"), 0.95f));
	return FeetLocation() + Dir * Reach + FVector(0.f, 0.f, M(AttackNumber(Chain, TEXT("chain_height"), 0.35f)));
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
		if (!BSContremaitreMath::InAnnulus(Feet, Center, M(N(TEXT("inner"), 4.f)), M(N(TEXT("outer"), 9.f)))
			|| Feet.Z - Center.Z >= M(N(TEXT("jump_height"), 0.6f)))
		{
			continue;
		}
		const FVector Rel = Feet - Center;
		const int32* Last = ChainHits.Find(Hero);
		if (BSContremaitreMath::ChainCrossed(FMath::Atan2(Rel.Y, Rel.X), Before, ChainAngle) && (!Last || *Last < Turn))
		{
			ChainHits.Add(Hero, Turn);
			HitHero(Hero, BossDamage(N(TEXT("damage"), 22.f)), N(TEXT("knockback"), 12.f), Center, true, Chain);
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
	const float Total = FMath::Max(AttackNumber(Furnace, TEXT("burn_time"), 2.f), 0.01f);
	return BurnLeft > 0.f ? 1.f - BurnLeft / Total : 0.f;
}

void ABSContremaitre::Burn(float Amount, float KnockbackMS)
{
	const FVector Here = FeetLocation();
	const float Start = M(AttackNumber(Furnace, TEXT("start"), 1.7f));
	const float Length = M(AttackNumber(Furnace, TEXT("length"), 12.f));
	const float HalfW = M(AttackNumber(Furnace, TEXT("width"), 1.8f)) * 0.5f;
	for (AActor* Hero : LivingHeroes())
	{
		for (const FVector& Dir : Lanes)
		{
			if (BSContremaitreMath::InCorridor(Hero->GetActorLocation(), Here + Dir * Start, Dir, Length, HalfW))
			{
				HitHero(Hero, Amount, KnockbackMS, Here, true, Furnace, TEXT("feu"), KnockbackMS <= 0.f);
				break;
			}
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
	const FVector FromArenaM = Flat(RamFrom - ArenaCenter) / BSUnits::CmPerMeter;
	const float LenM = BSContremaitreMath::RamLength(FromArenaM, RamDir, WallDistanceM(RamDir), ArenaHalfSizeM,
		AttackNumber(Ram, TEXT("max_length"), 40.f), AttackNumber(Ram, TEXT("min_length"), 10.f), AttackNumber(Ram, TEXT("wall_margin"), 2.5f));
	RamLen = M(LenM);
	AddZone(EBSBossZoneShape::Corridor, RamFrom, RamDir, RamLen, M(AttackNumber(Ram, TEXT("width"), 4.f)), TelegraphColor);
}

float ABSContremaitre::WallDistanceM(const FVector& Dir) const
{
	// Premier décor statique dans Dir, à wall_ray_height du sol ; −1 si aucun.
	const FVector From = FeetLocation() + FVector(0.f, 0.f, M(AttackNumber(Ram, TEXT("wall_ray_height"), 1.f)));
	const FVector To = From + Dir * M(AttackNumber(Ram, TEXT("max_length"), 40.f));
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
		const float Wait = FMath::Max(AttackNumber(Ram, TEXT("retarget_windup"), 0.6f), Common.MinTelegraph);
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
	const float Half = M(AttackNumber(Ram, TEXT("width"), 4.f)) * 0.5f;
	for (AActor* Hero : HeroesInDisc(Here, Half))
	{
		if (RamHits.Contains(Hero))
		{
			continue;
		}
		const FVector Rel = Flat(Hero->GetActorLocation() - Here);
		FVector Side = Rel - RamDir * FVector::DotProduct(Rel, RamDir);
		Side = Side.Size() > 5.f ? Side.GetSafeNormal() : FVector::CrossProduct(RamDir, FVector::UpVector);
		const FVector PushFrom = Hero->GetActorLocation() - Side * 100.f;
		if (HitHero(Hero, BossDamage(AttackNumber(Ram, TEXT("damage"), 34.f)), AttackNumber(Ram, TEXT("knockback"), 14.f), PushFrom, false, Ram) > 0.f)
		{
			RamHits.Add(Hero);
			Shake(0.35f);
		}
	}
	// Bloqué par un obstacle bas : il s'y écrase aussi (on peut l'arrêter avec le décor).
	const float Speed = M(AttackNumber(Ram, TEXT("speed"), 19.f));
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
	const float Width = M(AttackNumber(Ram, TEXT("width"), 4.f));
	// Le mur encaisse : éclats de pierre, poussière qui retombe, étincelles sur l'avant du robot.
	BP_OnRamCrash(GetActorLocation() + RamDir * Width * 0.5f, -RamDir);
	BP_OnImpact(TEXT("ram_crash"), FeetLocation(), M(1.5f));
	Shake(AttackNumber(Ram, TEXT("crash_shake"), 0.7f));
	SpawnShockwave(FeetLocation(), 1.5f, AttackNumber(Ram, TEXT("crash_ring_end"), 8.f), AttackNumber(Ram, TEXT("crash_ring_time"), 0.6f),
		AttackNumber(Ram, TEXT("crash_ring_width"), 1.f), BossDamage(AttackNumber(Ram, TEXT("crash_ring_damage"), 18.f)),
		AttackNumber(Ram, TEXT("jump_height"), 0.6f), TEXT("ram_ring"));
	--RamLeft;
	if (RamLeft > 0 && HasTarget())
	{
		AimRam();
		bRamRetarget = true;
		StepTime = 0.f;
		BP_OnRamRetarget(RamDir, FMath::Max(AttackNumber(Ram, TEXT("retarget_windup"), 0.6f), Common.MinTelegraph));
		return;
	}
	// Coincé contre le mur, sonné : la fenêtre de punition.
	StuckLeft = AttackNumber(Ram, TEXT("stuck"), 1.4f);
	ForcedClip = Spent;
	ForcedClipTime = StuckLeft;
	FinishActive(StuckLeft);
}

// --- Chute de la presse ---------------------------------------------------------------------------------------------

FVector ABSContremaitre::LeapTarget() const
{
	// Sous le héros visé, gardé dans l'arène (carré de demi-côté ArenaHalfSizeM, moins le rayon).
	const FVector At = HasTarget() ? GetTarget()->GetActorLocation() : GetActorLocation() + Forward() * M(8.f);
	const float Limit = M(ArenaHalfSizeM - AttackNumber(Leap, TEXT("radius"), 4.5f));
	return GroundAt(FVector(FMath::Clamp(At.X, ArenaCenter.X - Limit, ArenaCenter.X + Limit),
		FMath::Clamp(At.Y, ArenaCenter.Y - Limit, ArenaCenter.Y + Limit), 0.f));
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
		+ FVector(0.f, 0.f, M(BSContremaitreMath::LeapHeight(K, N(TEXT("height"), 7.f), Rise, Hold))));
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
	ShoveHeroesOut();
	ClearZones();
	GroundImpact(LeapTo, M(N(TEXT("radius"), 4.5f)), BossDamage(N(TEXT("damage"), 32.f)), N(TEXT("knockback"), 12.f), Leap);
	Shake(N(TEXT("shake"), 0.9f));
	SpawnShockwave(LeapTo, N(TEXT("ring_start"), 4.f), N(TEXT("ring_end"), 14.f), N(TEXT("ring_time"), 0.9f), N(TEXT("ring_width"), 1.f),
		BossDamage(N(TEXT("ring_damage"), 22.f)), N(TEXT("jump_height"), 0.6f), TEXT("leap_ring"));
	FinishActive();
}

void ABSContremaitre::ShoveHeroesOut()
{
	// Il retombe sans balayage : un héros resté dessous (esquive, pas de recul) est sorti de sa capsule, au bord.
	const float Body = GetCapsuleComponent()->GetScaledCapsuleRadius();
	for (AActor* Hero : LivingHeroes())
	{
		const FVector Away = Flat(Hero->GetActorLocation() - GetActorLocation());
		const float Need = Body + HeroRadius(Hero);
		const float D = Away.Size();
		if (D < Need)
		{
			const FVector Dir = D > 1.f ? Away / D : Forward();
			Hero->AddActorWorldOffset(Dir * (Need - D + 5.f), true);
		}
	}
}
