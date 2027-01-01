// La Mère-Crachat (« le Crapaud ») : reprise de src/gameplay/bosses/mere_crachat.gd et laser_lock.gd
// (GDD design/gdd/boss-scriptes.md, refonte 2026-11-18, laser verrouillé du 2026-12-10).
// Positions en cm (Unreal), valeurs des JSON en m, m/s et s : converties avec BSUnits::Meters.

#include "Bosses/BSCrapaud.h"

#include "Match/BSArenaShiftStage.h"

#include "Audio/BSAudioSubsystem.h"
#include "Bosses/BSCrapaudEgg.h"
#include "Components/CapsuleComponent.h"
#include "Enemies/BSEnemyBase.h"
#include "Enemies/BSEnemyProjectile.h"
#include "Engine/World.h"
#include "Net/BSNetFixedZone.h"
#include "Vfx/BSVfxWorld.h"
#include "GameFramework/Character.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "Vfx/BSAaaWorld.h"

namespace
{
	const FName CrpMortar(TEXT("mortar"));
	const FName CrpJet(TEXT("jet"));
	const FName CrpBrood(TEXT("brood"));
	const FName CrpGulp(TEXT("gulp"));
	const FName CrpHop(TEXT("hop"));
	const FName CrpPounce(TEXT("pounce"));
	const FName CrpPustules(TEXT("pustules"));

	/**
	 * Valeurs de mere_crachat.gd et hazard.gd absentes de bosses.json (le jeu Godot les a en dur) : à déplacer dans les
	 * données le jour où bosses.json les porte (les JSON du jeu Godot ne sont pas modifiés par la migration).
	 */
	/** Recul de l'impact d'un crachat (hazard.gd > burst_knockback). */
	constexpr float MortarKnockbackMS = 8.f;
	/** Intervalle des secousses du laser (s) et secousse du crachat des orbes (mere_crachat.gd). */
	constexpr float JetShakeEveryS = 0.1f;
	constexpr float GulpSpitShake = 0.4f;
	/** Orbes de la Gorgée : départ à 1,8 m du sol, 3,2 m devant elle (mere_crachat.gd > _shoot). */
	constexpr float OrbHeightM = 1.8f;
	constexpr float OrbForwardM = 3.2f;
	/** Bouche du crachat du Mortier (visuel, mere_crachat.gd > _lob) : 2,6 m de haut, 2,4 m devant. */
	constexpr float LobHeightM = 2.6f;
	constexpr float LobForwardM = 2.4f;
	/** Point visé sans cible : 8 m devant elle (mere_crachat.gd). */
	constexpr float NoTargetAimM = 8.f;
	/** Bond coupé : vide laissé entre elle et le héros quand elle retombe (m). */
	constexpr float FallGapM = 0.3f;
	/** Anneau de la Gorgée : 0,7 m de large, se resserre jusqu'à 25 % (mere_crachat.gd). */
	constexpr float GulpRingWidthM = 0.7f;
	constexpr float GulpRingEndScale = 0.25f;
	/**
	 * Repère : Godot (x, z) → Unreal (X = −z, Y = x) (BSUnits, arène). Une direction d'angle a dans Godot a l'angle
	 * a + 90° dans Unreal : les positions de bond (hop_start_deg) tombent aux mêmes endroits de l'arène.
	 */
	constexpr float GodotToUnrealYawDeg = 90.f;

	float CrpM(float Meters) { return BSUnits::Meters(Meters); }
	FVector CrpFlat(const FVector& V) { return FVector(V.X, V.Y, 0.f); }
}

ABSCrapaud::ABSCrapaud()
{
	BossId = TEXT("mere_crachat");
	EggClass = ABSCrapaudEgg::StaticClass();
	OrbClass = ABSEnemyProjectile::StaticClass();
}

int32 ABSCrapaud::ReceiveHeroHit(const FBSHitPacket& Packet)
{
	// FBSHitPacket est en mètres ; la Gorgée juge le côté touché depuis l'origine du coup.
	PendingHitFrom = Packet.From * BSUnits::CmPerMeter;
	bPendingHitFrom = true;
	const int32 Final = Super::ReceiveHeroHit(Packet);
	bPendingHitFrom = false;
	return Final;
}

float ABSCrapaud::IncomingMultiplier() const
{
	// Gueule ouverte pendant la Gorgée : les coups venus de face font plus mal.
	const bool bFront = bPendingHitFrom && IsGulping()
		&& BSCrapaudMath::IsFrontHit(Forward(), GetActorLocation(), PendingHitFrom, 1.f);
	return Super::IncomingMultiplier() * (bFront ? AttackNumber(CrpGulp, TEXT("front_mult"), 2.f) : 1.f);
}

void ABSCrapaud::OnBossSetup()
{
	Acid.Duration = AttackNumber(CrpMortar, TEXT("puddle_time"), 6.f);
	Acid.TickInterval = AttackNumber(CrpMortar, TEXT("puddle_tick"), 0.5f);
	Acid.MaxPuddles = FMath::RoundToInt(AttackNumber(CrpMortar, TEXT("puddles_max"), 10.f));
	OnBossDied.AddDynamic(this, &ABSCrapaud::HandleCrapaudDied);
}

float ABSCrapaud::RootNumber(FName Key, float Default) const
{
	return Boss.GetNumber(Key, Default);
}

float ABSCrapaud::WindupSeconds() const
{
	return BSUnits::Ticks(BSBossRules::TelegraphTicks(AttackCfg.Windup, Common.MinTelegraph));
}

FVector ABSCrapaud::IdleMove(const FVector& ToTarget, float DistCm)
{
	return BSCrapaudMath::IdleMove(ToTarget, DistCm, CrpM(RootNumber(TEXT("keep_min"), 9.f)), CrpM(RootNumber(TEXT("keep_max"), 16.f)), MoveSpeedCm);
}

bool ABSCrapaud::IsGulping() const
{
	return State == EBSBossState::Active && CurrentAttack == CrpGulp;
}

// --- Préparation et départ des attaques -----------------------------------------------------------------------------

void ABSCrapaud::OnWindupStart(FName AttackId)
{
	ClearZones();
	Spots.Reset();
	bHopReady = true;
	if (AttackId == CrpMortar)
	{
		StartMortar();
	}
	else if (AttackId == CrpJet)
	{
		StartJet();
	}
	else if (AttackId == CrpBrood)
	{
		// Œufs en étoile autour d'elle, à « ring » m ; petit télégraphe vert sous chacun.
		const float Start = Rng.FRandRange(0.f, UE_TWO_PI);
		const float EggR = CrpM(N(TEXT("egg_radius"), 0.6f));
		for (const FVector& Dir : BSCrapaudMath::StarDirs(Start, FMath::RoundToInt(N(TEXT("eggs"), 3.f))))
		{
			const FVector Spot = GroundAt(GetActorLocation() + Dir * CrpM(N(TEXT("ring"), 4.5f)));
			Spots.Add(Spot);
			AddZone(EBSBossZoneShape::Disc, Spot, Dir, EggR * 2.f, 0.f, TelegraphColor);
		}
	}
	else if (AttackId == CrpPounce)
	{
		bHopReady = false; // elle vient d'elle-même au contact : pas de fuite juste après
		PounceTo = PounceTarget();
		PounceZone = AddZone(EBSBossZoneShape::Disc, PounceTo, Forward(), CrpM(N(TEXT("radius"), 4.f)), 0.f, TelegraphColor);
	}
	else if (AttackId == CrpGulp)
	{
		const float Reach = CrpM(N(TEXT("pull_radius"), 16.f));
		AddZone(EBSBossZoneShape::Annulus, GroundAt(GetActorLocation()), Forward(), Reach - CrpM(GulpRingWidthM), Reach, TelegraphColor);
	}
}

void ABSCrapaud::WindupTick(float T, float Dt, const FVector& ToTarget)
{
	if (CurrentAttack == CrpJet)
	{
		LockTick(T * WindupSeconds(), Dt);
		return;
	}
	if (CurrentAttack == CrpPounce)
	{
		// L'ombre suit le héros, puis se fige : le reste de la préparation et le vol servent à en sortir.
		if (T <= N(TEXT("follow_share"), 0.6f) && HasTarget())
		{
			PounceTo = PounceTarget();
			MoveZone(PounceZone, PounceTo);
		}
		Face(PounceTo - GetActorLocation(), Dt);
		return;
	}
	Face(ToTarget, Dt);
}

bool ABSCrapaud::OnRelease(FName AttackId)
{
	if (AttackId == CrpMortar)
	{
		const float Flight = N(TEXT("flight"), 0.5f);
		const TArray<int32> Gone = Acid.Release(Flight);
		const FVector Mouth = GroundAt(GetActorLocation()) + FVector(0.f, 0.f, CrpM(LobHeightM)) + Forward() * CrpM(LobForwardM);
		for (const FBSCrapaudAcid::FShot& Shot : Acid.GetShots())
		{
			if (Gone.Contains(Shot.Id))
			{
				BP_OnMortarLob(Shot.Id, Mouth, Shot.At, Flight, Shot.Order);
			}
		}
		UBSAudioSubsystem::Cue(this, TEXT("mere_crachat.mortar_lob"), GetActorLocation(), BossId.ToString(), true);   // `mere_crachat.gd:140`
		return false;
	}
	if (AttackId == CrpJet)
	{
		// Jamais de tir sans couloir : si le verrou n'a pas eu lieu (lock_time ≥ préparation), il se fait au départ.
		if (JetStep == EBSCrapaudJetStep::Aim)
		{
			LockJet();
		}
		JetTime = 0.f;
		JetShakeLeft = 0.f;
		JetHits.Reset();
		JetStep = EBSCrapaudJetStep::Fire;
		Shake(N(TEXT("shake"), 0.6f));
		BP_OnJetFire(JetDir, JetLen, N(TEXT("beam_time"), 2.f));
		return true;
	}
	if (AttackId == CrpBrood)
	{
		ClearZones();
		for (const FVector& Spot : Spots)
		{
			LayEgg(Spot);
		}
		Spots.Reset();
		return false;
	}
	if (AttackId == CrpPounce)
	{
		SetZonesProgress(1.f);
		bPouncing = true;
		HopTowards(PounceTo, N(TEXT("air_time"), 0.5f));
		return true;
	}
	if (AttackId == CrpGulp)
	{
		ClearZones();
		GulpTime = 0.f;
		bGulpRunning = true;
		const int32 Swallowed = Acid.Swallow();
		BP_OnAcidCleared(true);
		GulpOrbCount = BSCrapaudMath::GulpOrbs(Swallowed, FMath::RoundToInt(N(TEXT("puddles_per_orb"), 3.f)),
			FMath::RoundToInt(N(TEXT("orbs_min"), 1.f)), FMath::RoundToInt(N(TEXT("orbs_max"), 4.f)));
		BP_OnGulpStart(N(TEXT("pull_time"), 2.f), CrpM(N(TEXT("pull_radius"), 16.f)));
		return true;
	}
	return false;
}

FVector ABSCrapaud::ActiveTick(float Dt)
{
	if (CurrentAttack == CrpJet)
	{
		TickJet(Dt);
	}
	else if (CurrentAttack == CrpGulp)
	{
		TickGulp(Dt);
	}
	else if (CurrentAttack == CrpPounce && HopLeft > 0.f)
	{
		return FVector::ZeroVector; // en vol : TickHop la pose et frappe
	}
	else
	{
		FinishActive();
	}
	return FVector::ZeroVector;
}

void ABSCrapaud::BossTick(float Dt)
{
	EggClock += Dt;
	TickAcid(Dt);
	TickHop(Dt);
}

// --- Ripostes (réglages Unreal) -------------------------------------------------------------------------------------

void ABSCrapaud::OnRiposteStart(FName AttackId)
{
	Spots.Reset();
	// Ses pustules vidées, elle reste sur place : c'est la fenêtre de punition. Les glandes, elles, couvrent sa fuite.
	bHopReady = AttackId != CrpPustules;
}

void ABSCrapaud::OnStrikeLanded(const FBSBossBarrage& Barrage, const FBSBossStrike& Strike, bool bLoud)
{
	const float Along = OptionalNumber(Barrage.Attack, TEXT("puddle_at"), -1.f);
	if (Along < 0.f || Strike.bClean)
	{
		return;
	}
	const FVector At = GroundAt(Strike.Shape == FBSBossStrike::EShape::Corridor ? Strike.Center + Strike.Dir * (Strike.SizeA * Along) : Strike.Center);
	ABSAaaWorld::Toad(this, EBSAaaToad::Splash, At, Strike.SizeA, false, 0.f);
	DropPuddle(At);
}

FVector ABSCrapaud::PounceTarget() const
{
	const FVector At = HasTarget() ? GetTarget()->GetActorLocation() : GetActorLocation() + Forward() * CrpM(NoTargetAimM);
	const float Limit = CrpM(ArenaHalfSizeM - AttackNumber(CrpPounce, TEXT("radius"), 4.f));
	const FVector Spot(FMath::Clamp(At.X, ArenaCenter.X - Limit, ArenaCenter.X + Limit), FMath::Clamp(At.Y, ArenaCenter.Y - Limit, ArenaCenter.Y + Limit), 0.f);
	return GroundAt(ABSArenaShift::LandingFor(GetWorld(), Spot, GetCapsuleComponent()->GetScaledCapsuleRadius()));
}

void ABSCrapaud::CleanupEffects()
{
	ClearZones();
	EndJet();
	EndGulp(true);
	// Interrompue avant d'avoir craché (Étourdi, changement de phase) : les impacts annoncés n'ont pas lieu.
	if (State == EBSBossState::Windup)
	{
		for (const int32 Id : Acid.DropUnreleased())
		{
			BP_OnMortarCanceled(Id);
		}
		Spots.Reset();
	}
	if (HopLeft > 0.f)
	{
		DropFromHop();
	}
	HopLeft = 0.f;
	bPouncing = false;
	if (ForcedClip == CrpHop)
	{
		ForcedClip = NAME_None;
	}
}

void ABSCrapaud::HandleCrapaudDied()
{
	// Plus rien d'elle ne reste au sol : flaques, crachats et œufs disparaissent avec elle.
	Acid.Clear();
	BP_OnAcidCleared(false);
	for (const TWeakObjectPtr<ABSCrapaudEgg>& Egg : Eggs)
	{
		if (Egg.IsValid())
		{
			Egg->OnEggEnded.RemoveAll(this);
			Egg->Vanish();
		}
	}
	Eggs.Reset();
}

// --- Mortier et flaques ---------------------------------------------------------------------------------------------

void ABSCrapaud::StartMortar()
{
	// Salve centrée sur le héros visé : le premier crachat tombe sur lui, les autres autour (spread_min à spread m).
	const int32 Count = FMath::RoundToInt(N(Phases.Phase >= 2 ? TEXT("count_phase2") : TEXT("count"), 5.f));
	const FVector Center = HasTarget() ? GroundAt(GetTarget()->GetActorLocation()) : GroundAt(GetActorLocation() + Forward() * CrpM(NoTargetAimM));
	const float RadiusM = N(TEXT("radius"), 2.2f);
	const float LimitCm = CrpM(ArenaHalfSizeM - RadiusM);
	const float Telegraph = WindupSeconds() + N(TEXT("flight"), 0.5f);
	for (int32 i = 0; i < Count; ++i)
	{
		float Angle = 0.f;
		float Dist = 0.f;
		if (i > 0)
		{
			Angle = Rng.FRandRange(0.f, UE_TWO_PI);
			Dist = CrpM(Rng.FRandRange(N(TEXT("spread_min"), 2.f), N(TEXT("spread"), 7.f)));
		}
		FVector Spot = BSCrapaudMath::MortarSpot(Center, Angle, Dist, ArenaCenter, LimitCm);
		Spot.Z = GroundZ();
		const int32 Id = Acid.Mark(Spot, i, Telegraph);
		BP_OnMortarMarked(Id, Spot, CrpM(RadiusM), Telegraph);
	}
}

void ABSCrapaud::TickAcid(float Dt)
{
	const FBSCrapaudAcid::FStepResult Step = Acid.Tick(Dt);
	const float SplashR = CrpM(AttackNumber(CrpMortar, TEXT("radius"), 2.2f));
	const float PuddleR = CrpM(AttackNumber(CrpMortar, TEXT("puddle_radius"), SplashR / BSUnits::CmPerMeter));
	for (const FBSCrapaudAcid::FShot& Shot : Step.Landed)
	{
		// Impact du crachat (22 faille, recul), à la taille exacte de son télégraphe, puis flaque d'acide.
		{
			const FBSNetFixedZone Zone(Shot.At, SplashR);
			for (AActor* Hero : HeroesInDisc(Shot.At, SplashR))
			{
				HitHero(Hero, BossDamage(AttackNumber(CrpMortar, TEXT("damage"), 22.f)), MortarKnockbackMS, Shot.At, true, TEXT("hazard"), TEXT("faille"));
			}
		}
		BP_OnMortarSplash(Shot.Id, Shot.At, SplashR, Shot.Order == 0 ? FName(TEXT("mortar")) : FName(TEXT("mortar_quiet")),
			static_cast<float>(Shot.Order) * AttackNumber(CrpMortar, TEXT("sound_stagger_s"), 0.045f));
		ABSAaaWorld::Toad(this, EBSAaaToad::Splash, Shot.At, SplashR, Shot.Order == 0, static_cast<float>(Shot.Order) * AttackNumber(CrpMortar, TEXT("sound_stagger_s"), 0.045f));
		// Chute de chaque crachat, égrenée (`mere_crachat.gd > _lob`, sound_stagger_s par rang)
		UBSAudioSubsystem::CueAfter(this, static_cast<float>(Shot.Order) * AttackNumber(CrpMortar, TEXT("sound_stagger_s"), 0.045f),
			Shot.Order == 0 ? TEXT("mere_crachat.mortar_land") : TEXT("mere_crachat.mortar_land_quiet"), Shot.At, BossId.ToString(), true);
		if (IsDead())
		{
			continue;
		}
		DropPuddle(Shot.At);
	}
	// Flaques : acide doux (PV seuls, sans réaction ni recul), un coup toutes les puddle_tick s.
	const float TickDamage = BossDamage(AttackNumber(CrpMortar, TEXT("puddle_dps"), 10.f)) * Acid.TickInterval;
	for (const FBSCrapaudAcid::FPuddle& Puddle : Step.PuddleHits)
	{
		for (AActor* Hero : HeroesInDisc(Puddle.At, PuddleR))
		{
			HitHero(Hero, TickDamage, 0.f, Puddle.At, true, TEXT("hazard"), TEXT("faille"), true);
		}
	}
	for (const int32 Id : Step.Expired)
	{
		BP_OnPuddleRemoved(Id, false);
	}
}

void ABSCrapaud::DropPuddle(const FVector& At)
{
	TArray<int32> Evicted;
	const int32 PuddleId = Acid.AddPuddle(At, Evicted);
	for (const int32 Old : Evicted)
	{
		BP_OnPuddleRemoved(Old, true);
	}
	BP_OnPuddleAdded(PuddleId, At, CrpM(AttackNumber(CrpMortar, TEXT("puddle_radius"), 1.7f)), Acid.Duration);
}

TArray<FBSCrapaudGroundMark> ABSCrapaud::GetMortarMarks() const
{
	TArray<FBSCrapaudGroundMark> Out;
	const float R = CrpM(AttackNumber(CrpMortar, TEXT("radius"), 2.2f));
	for (const FBSCrapaudAcid::FShot& Shot : Acid.GetShots())
	{
		FBSCrapaudGroundMark& Mark = Out.AddDefaulted_GetRef();
		Mark.Id = Shot.Id;
		Mark.Center = Shot.At;
		Mark.RadiusCm = R;
		Mark.Progress = FMath::Clamp(Shot.Elapsed / Shot.Total, 0.f, 1.f);
		Mark.bInFlight = Shot.bReleased;
	}
	return Out;
}

TArray<FBSCrapaudGroundMark> ABSCrapaud::GetPuddles() const
{
	TArray<FBSCrapaudGroundMark> Out;
	const float R = CrpM(AttackNumber(CrpMortar, TEXT("puddle_radius"), 1.7f));
	for (const FBSCrapaudAcid::FPuddle& Puddle : Acid.GetPuddles())
	{
		FBSCrapaudGroundMark& Mark = Out.AddDefaulted_GetRef();
		Mark.Id = Puddle.Id;
		Mark.Center = Puddle.At;
		Mark.RadiusCm = R;
		Mark.Progress = FMath::Clamp(Puddle.Age / FMath::Max(Acid.Duration, 0.01f), 0.f, 1.f);
	}
	return Out;
}

// --- Laser verrouillé -----------------------------------------------------------------------------------------------

void ABSCrapaud::StartJet()
{
	// Un seul héros visé (en coop, l'un des vivants), tiré dans le flux du boss (déterministe).
	const TArray<AActor*> Heroes = LivingHeroes();
	const int32 Index = BSLaserLock::PickIndex(Heroes.Num(), Rng.FRand());
	LockHero = Heroes.IsValidIndex(Index) ? Heroes[Index] : nullptr;
	const FVector Aim = LockHero.IsValid() ? LockHero->GetActorLocation() : GetActorLocation() + Forward() * CrpM(NoTargetAimM);
	LockPoint = GroundAt(Aim);
	JetDir = BSLaserLock::AimDir(GroundAt(GetActorLocation()), LockPoint, Forward(), 1.f);
	JetLen = BSLaserLock::BeamLength(WallDistanceCm(JetDir), CrpM(N(TEXT("max_length"), 70.f)));
	JetShakeLeft = 0.f;
	JetElapsed = 0.f;
	JetHits.Reset();
	EndJet();
	JetStep = EBSCrapaudJetStep::Aim;
	BP_OnJetAim(LockHero.Get(), WindupSeconds());
}

float ABSCrapaud::WallDistanceCm(const FVector& Dir) const
{
	// Premier décor statique dans Dir, à beam.wall_ray_height du sol (au-dessus des obstacles bas) ; −1 si aucun.
	const FVector From = GroundAt(GetActorLocation()) + FVector(0.f, 0.f, CrpM(AttackNumber(CrpJet, TEXT("beam.wall_ray_height"), 2.2f)));
	const FVector To = From + Dir * CrpM(AttackNumber(CrpJet, TEXT("max_length"), 70.f));
	FHitResult Hit;
	FCollisionQueryParams Params(SCENE_QUERY_STAT(BSCrapaudWall), false, this);
	if (!GetWorld() || !GetWorld()->LineTraceSingleByObjectType(Hit, From, To, FCollisionObjectQueryParams(ECC_WorldStatic), Params))
	{
		return -1.f;
	}
	return FVector::Dist2D(From, Hit.ImpactPoint);
}

void ABSCrapaud::LockTick(float Elapsed, float Dt)
{
	JetElapsed = Elapsed;
	const float LockTime = N(TEXT("lock_time"), 1.f);
	if (JetStep == EBSCrapaudJetStep::Aim)
	{
		// La cible suit le héros visé (s'il vit encore), puis se fige au verrou.
		AActor* Victim = LockHero.Get();
		if (Victim && LivingHeroes().Contains(Victim))
		{
			LockPoint = BSLaserLock::Follow(LockPoint, Victim->GetActorLocation(), Dt, CrpM(N(TEXT("follow_speed"), 12.f)));
			LockPoint.Z = GroundZ();
		}
		JetDir = BSLaserLock::AimDir(GroundAt(GetActorLocation()), LockPoint, JetDir, 1.f);
		// Trait de visée jusqu'au mur, mesuré une fois par image (lu ensuite par le Blueprint sans nouveau tracé).
		JetLen = BSLaserLock::BeamLength(WallDistanceCm(JetDir), CrpM(N(TEXT("max_length"), 70.f)));
		if (BSLaserLock::IsLocked(Elapsed, LockTime))
		{
			LockJet();
		}
	}
	// La charge fait trembler le sol de plus en plus fort sur la fin.
	JetShakeLeft -= Dt;
	if (JetShakeLeft <= 0.f)
	{
		JetShakeLeft = JetShakeEveryS;
		const float K = FMath::Clamp(Elapsed / FMath::Max(WindupSeconds(), 0.01f), 0.f, 1.f);
		Shake(N(TEXT("charge_shake"), 0.06f) * K * K);
	}
	// Face() ignore les vecteurs de moins d'un cm : la direction unitaire est allongée.
	Face(JetDir * 100.f, Dt * N(TEXT("turn_rate"), 6.f));
}

void ABSCrapaud::LockJet()
{
	JetStep = EBSCrapaudJetStep::Locked;
	JetLen = BSLaserLock::BeamLength(WallDistanceCm(JetDir), CrpM(N(TEXT("max_length"), 70.f)));
	// Couloir de tir figé au sol, sur toute la longueur du faisceau : TOUS les héros doivent en sortir.
	const float Front = CrpM(N(TEXT("front"), 1.f));
	// Le laser se fige : il faut sortir du couloir (`mere_crachat.gd:354`, au point visé)
	UBSAudioSubsystem::Cue(this, TEXT("mere_crachat.jet_lock"), LockPoint, BossId.ToString(), true);
	BP_OnJetLocked(GroundAt(GetActorLocation()) + JetDir * Front, JetDir, FMath::Max(JetLen - Front, CrpM(0.5f)), CrpM(N(TEXT("width"), 4.5f)),
		FMath::Max(BSLaserLock::DodgeWindow(WindupSeconds(), N(TEXT("lock_time"), 1.f)), 0.f));
	ABSAaaWorld::Toad(this, EBSAaaToad::Lock, LockPoint);
}

void ABSCrapaud::TickJet(float Dt)
{
	JetTime += Dt;
	const float BeamTime = N(TEXT("beam_time"), 2.f);
	const float TickS = N(TEXT("tick"), 0.25f);
	const FVector Origin = GroundAt(GetActorLocation());
	const float FrontCm = CrpM(N(TEXT("front"), 1.f));
	const float WidthCm = CrpM(N(TEXT("width"), 4.5f));
	const auto InJet = [Origin, Dir = JetDir, Len = JetLen, FrontCm, WidthCm](const AActor& Hero)
	{
		return BSLaserLock::Hits(Origin, Dir, Len, Hero.GetActorLocation(), FrontCm, WidthCm);
	};
	// Coop : sorti du couloir avant l'allumage qu'il voit, un invité est sauf ; s'il y revient, il est touché
	const bool bLighting = JetTime < FBSNetFixedZone::LightingS;
	const FBSNetFixedZone Zone([InJet, bLighting, Self = TWeakObjectPtr<ABSCrapaud>(this)](const AActor& Hero)
	{
		const bool bIn = !bLighting || InJet(Hero);
		if (!bIn && Self.IsValid()) { Self->JetHits.Remove(const_cast<AActor*>(&Hero)); }
		return bIn;
	});
	// Tous les héros dans le faisceau, un coup toutes les « tick » s, éjectés sur le côté ; le dash latéral l'évite.
	for (AActor* Hero : LivingHeroes())
	{
		const FVector HeroAt = Hero->GetActorLocation();
		if (!InJet(*Hero))
		{
			continue;
		}
		const float* Last = JetHits.Find(Hero);
		if (!BSLaserLock::CanHit(Last ? *Last : -1.f, JetTime, TickS))
		{
			continue;
		}
		const FVector PushFrom = HeroAt - BSLaserLock::PushDir(Origin, JetDir, HeroAt) * 100.f;
		if (HitHero(Hero, BossDamage(N(TEXT("damage"), 18.f)), N(TEXT("knockback"), 9.f), PushFrom, true, CrpJet, TEXT("faille")) > 0.f)
		{
			BP_OnJetHit(Hero, HeroAt);
		}
		// Un héros invulnérable (dash) n'est pas retouché à l'image suivante : même cadence que dans Godot.
		JetHits.Add(Hero, JetTime);
	}
	// Le sol tremble tant que le rayon brûle (léger, par à-coups).
	JetShakeLeft -= Dt;
	if (JetShakeLeft <= 0.f)
	{
		JetShakeLeft = JetShakeEveryS;
		Shake(N(TEXT("hold_shake"), 0.12f) * BSLaserLock::FireEnvelope(JetTime, BeamTime, N(TEXT("beam.fade"), 0.25f)));
	}
	if (JetTime >= BeamTime)
	{
		EndJet();
		FinishActive();
	}
}

void ABSCrapaud::EndJet()
{
	if (JetStep != EBSCrapaudJetStep::None)
	{
		JetStep = EBSCrapaudJetStep::None;
		BP_OnJetEnd();
	}
}

float ABSCrapaud::GetJetLengthCm() const
{
	return JetLen;
}

float ABSCrapaud::GetJetCharge() const
{
	return JetStep == EBSCrapaudJetStep::Aim || JetStep == EBSCrapaudJetStep::Locked ? WindupAmount : 0.f;
}

float ABSCrapaud::GetJetFire() const
{
	return JetStep == EBSCrapaudJetStep::Fire
		? BSLaserLock::FireEnvelope(JetTime, AttackNumber(CrpJet, TEXT("beam_time"), 2.f), AttackNumber(CrpJet, TEXT("beam.fade"), 0.25f))
		: 0.f;
}

FVector ABSCrapaud::GetReticleCenter() const
{
	// Cible verticale au niveau du buste du héros visé (pas au sol : on comprend qu'il tire droit).
	return FVector(LockPoint.X, LockPoint.Y, GroundZ() + CrpM(AttackNumber(CrpJet, TEXT("reticle.height"), 1.3f)));
}

float ABSCrapaud::GetReticleRadiusCm() const
{
	return CrpM(BSLaserLock::ReticleRadius(JetElapsed, AttackNumber(CrpJet, TEXT("lock_time"), 1.f),
		AttackNumber(CrpJet, TEXT("reticle.radius_start"), 3.4f), AttackNumber(CrpJet, TEXT("reticle.radius_lock"), 1.5f)));
}

float ABSCrapaud::GetJetWidthCm() const
{
	return CrpM(AttackNumber(CrpJet, TEXT("width"), 4.5f));
}

float ABSCrapaud::GetJetFrontCm() const
{
	return CrpM(AttackNumber(CrpJet, TEXT("front"), 1.f));
}

float ABSCrapaud::GetGulpRadiusCm() const
{
	return CrpM(AttackNumber(CrpGulp, TEXT("pull_radius"), 16.f));
}

float ABSCrapaud::GetCorridorProgress() const
{
	if (JetStep != EBSCrapaudJetStep::Locked)
	{
		return JetStep == EBSCrapaudJetStep::Fire ? 1.f : 0.f;
	}
	const float LockTime = AttackNumber(CrpJet, TEXT("lock_time"), 1.f);
	const float Hold = FMath::Max(BSLaserLock::DodgeWindow(WindupSeconds(), LockTime), 0.01f);
	return FMath::Clamp((JetElapsed - LockTime) / Hold, 0.f, 1.f);
}

// --- Couvée ---------------------------------------------------------------------------------------------------------

void ABSCrapaud::LayEgg(const FVector& Spot)
{
	if (!EggClass || !GetWorld())
	{
		return;
	}
	// Gardé dans l'arène, à un rayon d'œuf du bord ; orientation tirée de la position (le flux du boss reste celui du Godot).
	const float Edge = FMath::Max(CrpM(ArenaHalfSizeM) - CrpM(N(TEXT("egg_radius"), 0.6f)), 0.f);
	const FVector At(FMath::Clamp(Spot.X, ArenaCenter.X - Edge, ArenaCenter.X + Edge), FMath::Clamp(Spot.Y, ArenaCenter.Y - Edge, ArenaCenter.Y + Edge), Spot.Z);
	const float Yaw = static_cast<float>(GetTypeHash(At) % 360u);
	const FTransform Xf(FRotator(0.f, Yaw, 0.f), At);
	ABSCrapaudEgg* Egg = GetWorld()->SpawnActorDeferred<ABSCrapaudEgg>(EggClass, Xf, this, nullptr,
		ESpawnActorCollisionHandlingMethod::AlwaysSpawn);
	if (!Egg)
	{
		return;
	}
	const FString* Prop = Boss.Props.Find(TEXT("egg"));
	Egg->Setup(N(TEXT("egg_health"), 60.f), N(TEXT("hatch_time"), 4.f), N(TEXT("egg_radius"), 0.6f), Prop ? *Prop : FString());
	Egg->OnEggEnded.AddUObject(this, &ABSCrapaud::HandleEggEnded);
	Egg->FinishSpawning(Xf);
	Eggs.Add(Egg);
	BP_OnEggLaid(Egg);
	ABSAaaWorld::Toad(this, EBSAaaToad::EggLaid, GroundAt(Egg->GetActorLocation()));
}

void ABSCrapaud::HandleEggEnded(ABSCrapaudEgg* Egg, bool bBroken)
{
	Eggs.RemoveAll([Egg](const TWeakObjectPtr<ABSCrapaudEgg>& E) { return !E.IsValid() || E.Get() == Egg; });
	const FVector Spot = GroundAt(Egg->GetActorLocation());
	if (bBroken)
	{
		// Brisé, il l'éclabousse : déséquilibre (Étourdi si la jauge se remplit).
		BP_OnEggBroken(Spot);
		ABSAaaWorld::Toad(this, EBSAaaToad::EggBroken, Spot);
		// Coop : deux œufs brisés coup sur coup par deux héros différents, l'acide lui revient deux fois plus fort
		AActor* Breaker = Egg->GetLastHitter();
		const float PairWindow = OptionalNumber(CrpBrood, TEXT("pair_window"), 0.f);
		const bool bPair = PairWindow > 0.f && Breaker && LastBreaker.IsValid() && LastBreaker.Get() != Breaker && EggClock - LastBreakAt <= PairWindow;
		LastBreaker = bPair ? nullptr : Breaker;
		LastBreakAt = EggClock;
		AddStaggerAmount(AttackNumber(CrpBrood, TEXT("egg_stagger"), 20.f) + (bPair ? AttackNumber(CrpBrood, TEXT("pair_stagger"), 0.f) : 0.f));
		return;
	}
	if (!IsDead())
	{
		HatchAdd(Spot);
	}
}

void ABSCrapaud::HatchAdd(const FVector& Spot)
{
	const FBSBossAttackData* Cfg = Boss.Attacks.Find(CrpBrood);
	const FString* TypeText = Cfg ? Cfg->Strings.Find(TEXT("hatch_type")) : nullptr;
	const FName Type = TypeText ? FName(**TypeText) : FName(TEXT("tireur"));
	// Les vagues le placent (loin des héros), l'annoncent et le comptent ; sans elles, il sort de l'œuf ici.
	if (OnRequestAdds.IsBound())
	{
		OnRequestAdds.Broadcast(this, Type, TArray<FVector>{Spot});
		return;
	}
	const TSubclassOf<ABSEnemyBase>* AddClass = AddClasses.Find(Type);
	if (!AddClass || !*AddClass || !GetWorld())
	{
		return;
	}
	const ACharacter* Cdo = (*AddClass)->GetDefaultObject<ACharacter>();
	const float HalfHeight = Cdo && Cdo->GetCapsuleComponent() ? Cdo->GetCapsuleComponent()->GetScaledCapsuleHalfHeight() : 90.f;
	const FVector At = Spot + FVector(0.f, 0.f, HalfHeight);
	const FTransform Xf(FRotator(0.f, (GetActorLocation() - At).Rotation().Yaw + 180.f, 0.f), At);
	ABSEnemyBase* Add = GetWorld()->SpawnActorDeferred<ABSEnemyBase>(*AddClass, Xf, nullptr, nullptr,
		ESpawnActorCollisionHandlingMethod::AdjustIfPossibleButAlwaysSpawn);
	if (Add)
	{
		Add->AISeed = static_cast<int32>(HashCombine(GetTypeHash(AISeed), GetTypeHash(Spot))); // hors du flux du boss
		Add->FinishSpawning(Xf);
	}
}

// --- Gorgée ---------------------------------------------------------------------------------------------------------

float ABSCrapaud::GetGulpRingScale() const
{
	return State == EBSBossState::Windup && CurrentAttack == CrpGulp ? FMath::Lerp(1.f, GulpRingEndScale, WindupAmount) : 1.f;
}

void ABSCrapaud::TickGulp(float Dt)
{
	GulpTime += Dt;
	const FVector Here = GroundAt(GetActorLocation());
	for (AActor* Hero : LivingHeroes())
	{
		const FVector Pull = BSCrapaudMath::PullStep(Here, Hero->GetActorLocation(), Dt, CrpM(N(TEXT("pull_stop"), 4.f)),
			CrpM(N(TEXT("pull_radius"), 16.f)), CrpM(N(TEXT("pull_speed"), 6.f)));
		if (!Pull.IsNearlyZero())
		{
			PullHero(Hero, Pull);
		}
	}
	if (GulpTime < N(TEXT("pull_time"), 2.f))
	{
		return;
	}
	const FVector Aim = HasTarget() ? TargetOffset().GetSafeNormal() : Forward();
	const float Spread = FMath::DegreesToRadians(N(TEXT("fan_deg"), 24.f));
	for (int32 i = 0; i < GulpOrbCount; ++i)
	{
		SpitOrb(BSCrapaudMath::FanDir(Aim, Spread, i, GulpOrbCount));
	}
	Shake(GulpSpitShake);
	UBSAudioSubsystem::Cue(this, TEXT("mere_crachat.gulp_spit"), GetActorLocation(), BossId.ToString(), true);   // `mere_crachat.gd:465`
	BP_OnGulpSpit(GulpOrbCount);
	ABSAaaWorld::Toad(this, EBSAaaToad::GulpSpit, GetActorLocation());
	EndGulp(false);
	FinishActive();
}

void ABSCrapaud::EndGulp(bool bInterrupted)
{
	if (!bGulpRunning)
	{
		return;
	}
	bGulpRunning = false;
	BP_OnGulpEnd(bInterrupted);
}

void ABSCrapaud::PullHero(AActor* Hero, const FVector& Delta) const
{
	// Par le composant de mouvement du personnage (balayé, s'arrête aux murs), pas par téléportation : le dash et les
	// collisions du héros restent maîtres. Repli balayé pour un héros sans CharacterMovement.
	const ACharacter* Char = Cast<ACharacter>(Hero);
	UCharacterMovementComponent* Move = Char ? Char->GetCharacterMovement() : nullptr;
	if (!Move || !Move->UpdatedComponent)
	{
		Hero->AddActorWorldOffset(Delta, true);
		return;
	}
	FHitResult Hit;
	Move->SafeMoveUpdatedComponent(Delta, Move->UpdatedComponent->GetComponentQuat(), true, Hit);
}

void ABSCrapaud::SpitOrb(const FVector& Dir)
{
	if (!OrbClass || !GetWorld())
	{
		return;
	}
	const FVector At = GroundAt(GetActorLocation()) + FVector(0.f, 0.f, CrpM(OrbHeightM)) + Dir * CrpM(OrbForwardM);
	const FTransform Xf(Dir.Rotation(), At);
	ABSEnemyProjectile* Orb = GetWorld()->SpawnActorDeferred<ABSEnemyProjectile>(OrbClass, Xf, this, nullptr,
		ESpawnActorCollisionHandlingMethod::AlwaysSpawn);
	if (!Orb)
	{
		return;
	}
	FBSOrbState OrbState;
	OrbState.Direction = Dir;
	OrbState.Speed = CrpM(N(TEXT("orb_speed"), 7.f));
	OrbState.Damage = BossDamage(N(TEXT("orb_damage"), 36.f));
	OrbState.Lifetime = N(TEXT("orb_life"), 6.f);
	Orb->VisualRadiusCm = CrpM(N(TEXT("orb_size"), 0.9f));
	Orb->HeroKnockbackMS = N(TEXT("knockback"), 9.f);
	Orb->Launch(OrbState, TEXT("faille"), this);
	Orb->FinishSpawning(Xf);
}

// --- Bond de phase 2 ------------------------------------------------------------------------------------------------

void ABSCrapaud::Tick(float DeltaSeconds)
{
	Super::Tick(DeltaSeconds);
	TickFall(DeltaSeconds); // ici, pas dans BossTick : morte en plein bond, elle doit encore toucher le sol
}

void ABSCrapaud::DropFromHop()
{
	const FVector At = GetActorLocation();
	const float Body = GetCapsuleComponent()->GetScaledCapsuleRadius();
	const float Half = GetCapsuleComponent()->GetScaledCapsuleHalfHeight();
	const float Limit = CrpM(ArenaHalfSizeM) - Body;
	FVector Spot = HasTarget()
		? BSCrapaudMath::FallSpot(At, GetTarget()->GetActorLocation(), Body + HeroRadius(GetTarget()) + CrpM(FallGapM), HopTo - HopFrom, ArenaCenter, Limit)
		: BSCrapaudMath::FallSpot(At, At + FVector(Limit, 0.0, 0.0), 0.f, HopTo - HopFrom, ArenaCenter, Limit);
	Spot = ABSArenaShift::LandingFor(GetWorld(), Spot, Body);
	// Un pilier ou une machine sous elle : elle finit son bond, dont l'arrivée est libre
	FCollisionQueryParams Query;
	Query.AddIgnoredActor(this);
	const FVector Chest(Spot.X, Spot.Y, HopFrom.Z + 20.0);
	const bool bBlocked = GetWorld()->OverlapAnyTestByObjectType(Chest, FQuat::Identity, FCollisionObjectQueryParams(ECC_WorldStatic),
		FCollisionShape::MakeCapsule(Body, FMath::Max(Half - 10.f, Body)), Query);
	FallFrom = At;
	FallTo = bBlocked ? HopTo : FVector(Spot.X, Spot.Y, HopFrom.Z);
	FallTo.Z = HopFrom.Z;
	FallSpan = FallLeft = bBlocked ? FMath::Max(HopLeft, BSCrapaudMath::FallSeconds(0.f)) : BSCrapaudMath::FallSeconds(static_cast<float>(At.Z - HopFrom.Z));
	HopLeft = 0.f;
}

void ABSCrapaud::TickFall(float Dt)
{
	if (FallLeft <= 0.f)
	{
		return;
	}
	FallLeft = FMath::Max(FallLeft - Dt, 0.f);
	SetActorLocation(BSCrapaudMath::FallPosition(FallFrom, FallTo, 1.f - FallLeft / FMath::Max(FallSpan, 0.01f)));
	if (FallLeft <= 0.f)
	{
		LandHop(FallTo);
		ABSVfxWorld::BossImpact(this, TEXT("hop"), GroundAt(FallTo), CrpM(3.f));
	}
}

void ABSCrapaud::LandHop(const FVector& At)
{
	SetActorLocation(At);
	GetCharacterMovement()->SetMovementMode(MOVE_Walking);
	// Atterrissage d'un crapaud géant : aucun dégât, la zone ne change pas.
	BP_OnHopLanded(GroundAt(At));
	ABSAaaWorld::Toad(this, EBSAaaToad::HopLand, GroundAt(At));
}

void ABSCrapaud::TickHop(float Dt)
{
	if (FallLeft > 0.f)
	{
		return; // elle retombe d'un bond coupé : rien ne repart avant le sol
	}
	if (HopLeft > 0.f)
	{
		HopLeft = FMath::Max(HopLeft - Dt, 0.f);
		const float K = 1.f - HopLeft / FMath::Max(HopSpan, 0.01f);
		SetActorLocation(BSCrapaudMath::HopPosition(HopFrom, HopTo, K, CrpM(RootNumber(TEXT("hop_height"), 2.5f))));
		if (HopLeft <= 0.f)
		{
			if (ForcedClip == CrpHop)
			{
				ForcedClip = NAME_None;
			}
			LandHop(HopTo);
			if (bPouncing)
			{
				bPouncing = false;
				ClearZones();
				GroundImpact(GroundAt(HopTo), CrpM(AttackNumber(CrpPounce, TEXT("radius"), 4.f)), BossDamage(AttackNumber(CrpPounce, TEXT("damage"), 28.f)),
					AttackNumber(CrpPounce, TEXT("knockback"), 10.f), TEXT("hazard"), CrpHop);
				return;
			}
			ABSVfxWorld::BossImpact(this, TEXT("hop"), GroundAt(HopTo), CrpM(3.f));   // `mere_crachat.gd` : disque, son de chair
		}
		return;
	}
	// Une fois par attaque, pendant la récupération : vers la plus éloignée des positions de bond.
	if (Phases.Phase < 2 || State != EBSBossState::Recover || !bHopReady || !HasTarget())
	{
		return;
	}
	bHopReady = false;
	const float Start = FMath::DegreesToRadians(RootNumber(TEXT("hop_start_deg"), 90.f) + GodotToUnrealYawDeg);
	const FVector Far = BSCrapaudMath::FarPoint(ArenaCenter, Start, FMath::RoundToInt(RootNumber(TEXT("hop_points"), 3.f)),
		CrpM(RootNumber(TEXT("hop_radius"), 12.f)), GetTarget()->GetActorLocation(), true);
	HopTowards(ABSArenaShift::LandingFor(GetWorld(), Far, GetCapsuleComponent()->GetScaledCapsuleRadius()), RootNumber(TEXT("hop_time"), 0.8f));
}

void ABSCrapaud::HopTowards(const FVector& To, float Seconds)
{
	HopFrom = GetActorLocation();
	if (FallLeft > 0.f) // repartie avant d'avoir touché le sol
	{
		HopFrom.Z = FallTo.Z;
		FallLeft = 0.f;
	}
	HopTo = FVector(To.X, To.Y, HopFrom.Z);
	HopSpan = HopLeft = FMath::Max(Seconds, 0.05f);
	ForcedClip = CrpHop;
	ForcedClipTime = HopSpan;
	GetCharacterMovement()->SetMovementMode(MOVE_Flying);
	GetCharacterMovement()->StopMovementImmediately();
	BP_OnHop(GroundAt(HopFrom), GroundAt(HopTo), HopSpan);
}

float ABSCrapaud::GroundZ() const
{
	const double Up = HopLeft > 0.f ? GetActorLocation().Z - HopFrom.Z : (FallLeft > 0.f ? GetActorLocation().Z - FallTo.Z : 0.0);
	return static_cast<float>(FeetLocation().Z - Up);
}
