// ABSAaaWorld, côté boss : Mère-Crachat (laser, bile, Gorgée, bond, œufs), chaîne du Contremaître, broyeurs du Grand
// Recycleur. Tout est lu sur l'état public des boss ; les seuls moments invisibles de l'extérieur arrivent par Toad().

#include "Vfx/BSAaaWorld.h"

#include "Audio/BSAudioSubsystem.h"
#include "Bosses/BSContremaitre.h"
#include "Bosses/BSCrapaud.h"
#include "Bosses/BSRecycleur.h"
#include "Bosses/BSRecycleurProps.h"
#include "Components/SkeletalMeshComponent.h"
#include "Engine/World.h"
#include "EngineUtils.h"
#include "Presentation/BSBossStage.h"
#include "ProceduralMeshComponent.h"
#include "Vfx/BSAaaExtra.h"
#include "Vfx/BSVfxWorld.h"

namespace BSAaaBossDetail
{
	/** Gueule de la Mère-Crachat, devant le centre de sa capsule (même point que le laser qui frappe). */
	constexpr double MouthForwardCm = 150.0;
	/** Cloche des crachats (cm au sommet, comme l'ancien visuel de Match/). */
	constexpr double SpitApexCm = 700.0;
	/** Clés des traînes de crachat, hors des plages d'ABSVfxWorld. */
	constexpr int32 SpitTrail = 300000;
	/** Les broyeurs du bord brûlent (type « feu ») : l'orange du feu, chez l'hôte comme chez l'invité (BSNetBossDangers). */
	const FLinearColor GrinderFire = FLinearColor::FromSRGBColor(FColor(255, 138, 31));
	constexpr float DrumRadiusCm = 95.f;
	constexpr float DrumDegPerS = 260.f;
}

void ABSAaaWorld::Sound(const TCHAR* Event, const FVector& At) const
{
	if (UBSAudioSubsystem* Audio = GetWorld()->GetSubsystem<UBSAudioSubsystem>())
	{
		Audio->PlayEvent(Event, At);
	}
}

FVector ABSAaaWorld::ToadMouth(const ABSCrapaud& Boss)
{
	return Boss.GetActorLocation() + Boss.GetActorForwardVector() * BSAaaBossDetail::MouthForwardCm;
}

void ABSAaaWorld::Toad(const ABSCrapaud* Boss, EBSAaaToad Moment, const FVector& At, float RadiusCm, bool bFirst, float SoundDelayS)
{
	ABSAaaWorld* W = Find(Boss);
	ABSVfxWorld* Fx = W ? W->Vfx.Get() : nullptr;
	if (!Fx)
	{
		return;
	}
	const float BodyCm = Boss->GetSimpleCollisionRadius();
	switch (Moment)
	{
	case EBSAaaToad::Splash:
		Fx->Play(At, 0.8f, [&](FBSVfxSim& Sim, const FBSVfxConfig& Cfg) { BSAaaRecipes::AcidSplash(Sim, Cfg, At, RadiusCm, bFirst); });
		// Son : BSCrapaud > UBSAudioSubsystem::CueAfter (mere_crachat.mortar_land / _quiet, audio_cues.json), décalé de SoundDelayS
		static_cast<void>(SoundDelayS);
		break;
	case EBSAaaToad::Lock:
		// son : BSCrapaud > Cue mere_crachat.jet_lock ; la gerbe du verrou est jouée par FBSAaaLaser
		break;
	case EBSAaaToad::GulpSpit:
	{
		const FVector Mouth = ToadMouth(*Boss);
		Fx->Play(At, 0.8f, [&](FBSVfxSim& Sim, const FBSVfxConfig& Cfg) { BSAaaRecipes::GulpSpit(Sim, Cfg, Mouth, Boss->GetActorForwardVector()); });
		// son : BSCrapaud > Cue mere_crachat.gulp_spit (audio_cues.json)
		break;
	}
	case EBSAaaToad::HopLand:
		Fx->Play(At, 1.f, [&](FBSVfxSim& Sim, const FBSVfxConfig& Cfg) { BSAaaRecipes::HopLand(Sim, Cfg, At, BodyCm); });
		break; // disque, souffle d'air, secousse et son : ABSVfxWorld::BossImpact, appelé au même endroit
	case EBSAaaToad::EggLaid:
		Fx->Play(At, 0.5f, [&](FBSVfxSim& Sim, const FBSVfxConfig& Cfg) { BSAaaRecipes::AcidSplash(Sim, Cfg, At, 70.f, false); });
		break;
	case EBSAaaToad::EggBroken:
		Fx->Play(At, 0.8f, [&](FBSVfxSim& Sim, const FBSVfxConfig& Cfg) { BSAaaRecipes::EggBreak(Sim, Cfg, At); });
		W->Sound(TEXT("imp_mere_crachat"), At);
		break;
	}
}

void ABSAaaWorld::StepToad(float Dt)
{
	ABSVfxWorld* Fx = Vfx.Get();
	const ABSCrapaud* Boss = ToadBoss.Get();
	if (Boss && Boss->IsDead())
	{
		Boss = nullptr;
	}
	FBSAaaLaserPose Pose;
	if (Boss)
	{
		const EBSCrapaudJetStep Step = Boss->GetJetStep();
		Pose.Mouth = ToadMouth(*Boss);
		Pose.FloorZ = static_cast<float>(Boss->GetLockPoint().Z);
		Pose.bShown = Step != EBSCrapaudJetStep::None;
		Pose.bFiring = Step == EBSCrapaudJetStep::Fire;
		Pose.bLocked = Pose.bFiring || Step == EBSCrapaudJetStep::Locked;
		const FVector Aim = Step == EBSCrapaudJetStep::Aim ? Boss->GetReticleCenter() - Pose.Mouth : Boss->GetJetDirection();
		Pose.Dir = Aim.IsNearlyZero() ? Boss->GetActorForwardVector() : Aim.GetSafeNormal();
		Pose.LengthCm = FMath::Max(Boss->GetJetLengthCm() - static_cast<float>(BSAaaBossDetail::MouthForwardCm), 10.f);
		Pose.Charge = Boss->GetJetCharge();
		Pose.Fire = Boss->GetJetFire();
		Pose.ReticleAt = Boss->GetReticleCenter();
		Pose.ReticleCm = Boss->GetReticleRadiusCm();
		if (Pose.bFiring && !bLaserSeen)
		{
			// Son du départ : bos_mere_crachat_attack_jet (animateur du boss, audio_cues.json), comme Godot ; rien en plus ici
			Air.Play(TEXT("severe_fan"), FVector(Pose.Mouth.X, Pose.Mouth.Y, Pose.FloorZ), 0.f, DustUnder());
		}
	}
	bLaserSeen = Pose.bFiring;
	const bool bGulp = Boss && Boss->GetCurrentAttack() == FName(TEXT("gulp"));
	const float GulpWant = !bGulp ? 0.f : Boss->IsGulping() ? 1.f : 0.55f * Boss->GetWindupAmount();
	GulpK = FMath::FInterpTo(GulpK, GulpWant, Dt, 9.f);

	for (FPool& Pool : Pools) { Pool.bSeen = false; }
	for (FSpit& Spit : Spits) { Spit.bSeen = false; }
	const float FloorZ = Boss ? static_cast<float>(Boss->GetActorLocation().Z) - Boss->GetSimpleCollisionHalfHeight() : 0.f;
	Fx->Sustain(Pose.bShown ? Pose.FloorZ : FloorZ, [&](FBSVfxSim& Sim, const FBSVfxConfig& Cfg)
	{
		Laser.Step(Pose, Dt, Sim, Cfg);
		if (!Boss)
		{
			return;
		}
		for (const FBSCrapaudGroundMark& Mark : Boss->GetMortarMarks())
		{
			if (!Mark.bInFlight)
			{
				continue;
			}
			FSpit* Mine = Spits.FindByPredicate([&](const FSpit& S) { return S.Id == Mark.Id; });
			if (!Mine)
			{
				Mine = &Spits.AddDefaulted_GetRef();
				Mine->Id = Mark.Id;
				Mine->From = Mark.Progress;
			}
			Mine->bSeen = true;
			const double T = FMath::Clamp((Mark.Progress - Mine->From) / FMath::Max(1.f - Mine->From, 0.01f), 0.f, 1.f);
			const FVector Flight = Pose.Mouth + (Mark.Center - Pose.Mouth) * T + FVector(0, 0, 4.0 * BSAaaBossDetail::SpitApexCm * T * (1.0 - T));
			// Trente gouttes par seconde au plus, quelle que soit la cadence d'images
			Mine->Debt += Dt * 30.f;
			const bool bDrip = Mine->Debt >= 1.f;
			if (bDrip) { Mine->Debt = FMath::Min(Mine->Debt - 1.f, 1.f); }
			BSAaaRecipes::AcidFlight(Sim, Cfg, BSAaaBossDetail::SpitTrail + Mark.Id % 1000, Flight, bDrip);
		}
		for (const FBSCrapaudGroundMark& Puddle : Boss->GetPuddles())
		{
			FPool* Mine = Pools.FindByPredicate([&](const FPool& P) { return P.Id == Puddle.Id; });
			if (!Mine)
			{
				Mine = &Pools.AddDefaulted_GetRef();
				Mine->Id = Puddle.Id;
				Mine->Serial = Puddle.Id * 131;
			}
			Mine->bSeen = true;
			BSAaaRecipes::AcidPuddle(Sim, Cfg, Puddle.Center, Puddle.RadiusCm, Puddle.Progress, Dt, Mine->Debt, Mine->Serial);
		}
	});
	Pools.RemoveAll([](const FPool& P) { return !P.bSeen; });
	Spits.RemoveAll([](const FSpit& S) { return !S.bSeen; });
}

// --- Contremaître ---------------------------------------------------------------------------------------------------

void ABSAaaWorld::StepForeman(float Dt)
{
	SolidBuffer.Reset();
	ChainK = 0.f;
	bOwnChain = false;
	const ABSContremaitre* Boss = Foreman.Get();
	if (!Boss || Boss->IsDead() || Boss->IsHidden()) // caché : la partie est finie, son attaque s'arrête avec lui
	{
		HookStepSeen = 0;
		bWhirlSeen = false;
		return;
	}
	const EBSHookStep Step = Boss->GetHookStep();
	const bool bWhirl = Boss->IsWhirling();
	const USkeletalMeshComponent* Body = Boss->GetMesh();
	// La chaîne part du dernier maillon du modèle, sinon de la main, sinon du torse
	FVector Hand = Boss->GetActorLocation() + Boss->GetActorForwardVector() * 120.0 + FVector(0, 0, 60);
	for (const TCHAR* Bone : {TEXT("chaine_4"), TEXT("hand_l")})
	{
		if (Body && Body->GetBoneIndex(FName(Bone)) != INDEX_NONE)
		{
			Hand = Body->GetBoneLocation(FName(Bone));
			break;
		}
	}
	// Il lance la chaîne de son modèle (Juan David, 2026-12-10) : ses os et ses maillons, ici seulement la chaleur
	if (const FBSBossChain* Own = Step != EBSHookStep::None || bWhirl ? UBSBossStage::ChainOf(Boss) : nullptr)
	{
		bOwnChain = true;
		Own->Shown(OwnPath, OwnEdge);
		if (OwnPath.Num() > 0) { Hand = OwnPath[0]; }
	}
	if (Step != EBSHookStep::None)
	{
		FVector Hook = Boss->GetHookPoint();
		if (bOwnChain && Step == EBSHookStep::Anchored) { Hook.Z = Boss->GetActorLocation().Z - static_cast<double>(Boss->GetSimpleCollisionHalfHeight()) + 20.0; } // il s'est planté au sol
		const FVector Line = Hook - Hand;
		// Tendue quand elle tire, molle quand elle vole ou pend
		const float Slack = Step == EBSHookStep::Pull ? 0.01f : Step == EBSHookStep::Fly ? 0.05f : 0.09f;
		ChainFrom = Hand;
		ChainTo = Hook;
		ChainSag = static_cast<float>(Line.Size()) * Slack;
		ChainK = Step == EBSHookStep::Fly || Step == EBSHookStep::Pull ? 1.f : 0.45f;
		if (!bOwnChain) { BSAaaRecipes::Chain(SolidBuffer, Hand, Hook, ChainSag, 34.f); }
		HeadDir = Line.IsNearlyZero() ? Boss->GetActorForwardVector() : Line.GetSafeNormal();
		HeadCm = 84.f;
		if (!bOwnChain) { BSAaaRecipes::Hook(SolidBuffer, Hook, HeadDir, HeadCm); }
		if (static_cast<int32>(Step) != HookStepSeen)
		{
			const bool bHard = Step == EBSHookStep::Anchored || Step == EBSHookStep::Pull;
			Vfx->Play(Hook, 0.5f, [&](FBSVfxSim& Sim, const FBSVfxConfig& Cfg)
			{
				FBSVfxEmit E;
				E.Count = bHard ? 34 : 12;
				E.Speed = bHard ? 1.3f : 0.8f;
				Sim.Burst(Cfg.Bursts.Sparks, E, Hook, (Hand - Hook).GetSafeNormal() + FVector(0, 0, 0.6), Cfg.Fire.Hot);
				if (Step == EBSHookStep::Anchored)
				{
					FBSVfxEmit Chips;
					Chips.Count = 9;
					Sim.Burst(Cfg.Bursts.Rock, Chips, Hook, FVector(0, 0, 1), Cfg.Stone);
					Sim.Burst(Cfg.Bursts.Smoke, Chips, Hook, FVector(0, 0, 1), Cfg.Soot);
				}
			});
			// Lancer et ancrage ont déjà leur son (clip du boss, contremaitre.hook_planted) : seule la traction en manque
			if (Step == EBSHookStep::Pull) { Sound(TEXT("imp_contremaitre"), Hook); }
		}
		HookSeen = Hook;
	}
	else if (bWhirl)
	{
		const FVector Mass = Boss->GetWhirlPoint();
		const FVector Out = Mass - Hand;
		ChainFrom = Hand;
		ChainTo = Mass;
		ChainSag = static_cast<float>(Out.Size()) * 0.02f;
		ChainK = 1.f;
		if (!bOwnChain) { BSAaaRecipes::Chain(SolidBuffer, Hand, Mass, ChainSag, 34.f); }
		HeadDir = FVector::ZeroVector;
		HeadCm = 74.f;
		HeadSpin = FMath::Fmod(Clock * 420.f, 360.f);
		if (!bOwnChain) { BSAaaRecipes::Weight(SolidBuffer, Mass, HeadCm, HeadSpin); }
		HeatDebt += Dt * 40.f;
		const int32 Count = FMath::FloorToInt(HeatDebt);
		if (Count > 0)
		{
			HeatDebt -= static_cast<float>(Count);
			const FVector Tangent = FVector::CrossProduct(FVector(0, 0, 1), Out).GetSafeNormal();
			Vfx->Sustain(static_cast<float>(Boss->GetActorLocation().Z) - Boss->GetSimpleCollisionHalfHeight(), [&](FBSVfxSim& Sim, const FBSVfxConfig& Cfg)
			{
				// La masse racle le sol : étincelles arrachées derrière elle
				FBSVfxEmit E;
				E.Count = Count;
				E.Speed = 0.9f;
				E.Size = 0.9f;
				E.Life = 0.7f;
				Sim.Burst(Cfg.Bursts.Sparks, E, Mass, (FVector(0, 0, 0.5) - Tangent).GetSafeNormal(), Cfg.Fire.Color);
			});
		}
	}
	ChainDustIn -= Dt;
	if (ChainK > 0.9f && ChainDustIn <= 0.f)
	{
		// L'air et la poussière suivent la tête : son passage se voit même derrière la mêlée
		ChainDustIn = 0.06f;
		const float FloorZ = static_cast<float>(Boss->GetActorLocation().Z) - Boss->GetSimpleCollisionHalfHeight();
		Vfx->Sustain(FloorZ, [&](FBSVfxSim& Sim, const FBSVfxConfig& Cfg)
		{
			FBSVfxEmit E;
			E.Count = 1;
			E.Speed = 0.5f;
			E.Size = 0.8f;
			E.Alpha = 0.7f;
			Sim.Burst(Cfg.Bursts.Smoke, E, FVector(ChainTo.X, ChainTo.Y, FloorZ + 15.0), FVector(0, 0, 1), Cfg.Stone);
		});
	}
	HookStepSeen = static_cast<int32>(Step);
	bWhirlSeen = bWhirl;
}

// --- Grand Recycleur ------------------------------------------------------------------------------------------------

void ABSAaaWorld::ScrapBreak(const AActor* Scrap, UMeshComponent* Shown, float SizeCm)
{
	ABSAaaWorld* W = Find(Scrap);
	if (!W || !W->Vfx.IsValid())
	{
		return;
	}
	const FVector At = Shown ? Shown->Bounds.Origin : Scrap->GetActorLocation();
	W->Vfx->Play(At, 0.9f, [&](FBSVfxSim& Sim, const FBSVfxConfig& Cfg) { BSAaaRecipes::ScrapBreak(Sim, Cfg, At, SizeCm); });
	W->Sound(TEXT("imp_grand_recycleur"), At);
	if (Shown)
	{
		Shown->SetVisibility(false, true);
	}
}

FVector ABSAaaWorld::RecyclerCore() const
{
	const ABSGrandRecycleur* Boss = Recycler.Get();
	return Boss ? Boss->GetActorLocation() + Boss->GetActorForwardVector() * (Boss->GetSimpleCollisionRadius() * 0.9) + FVector(0, 0, Boss->GetSimpleCollisionHalfHeight() * 0.2) : FVector::ZeroVector;
}

void ABSAaaWorld::StepRecyclerHeart(float Dt)
{
	PulledScrap.Reset();
	const ABSGrandRecycleur* Boss = Recycler.Get();
	const bool bAlive = Boss && !Boss->IsDead();
	const bool bOpen = bAlive && Boss->IsExposed();
	if (bOpen && !bVentSeen) { Sound(TEXT("recycleur_vapeur"), RecyclerCore()); }
	bVentSeen = bOpen;
	OpenK = FMath::FInterpConstantTo(OpenK, bOpen ? 1.f : 0.f, Dt, 4.f);
	if (!bAlive)
	{
		return;
	}
	for (TActorIterator<ABSRecycleurCube> It(GetWorld()); It; ++It)
	{
		if (It->IsPulled()) { PulledScrap.Add(*It); }
	}
	const bool bMelt = Boss->GetCurrentAttack() == TEXT("meltdown") && (Boss->GetBossState() == EBSBossState::Windup || Boss->GetBossState() == EBSBossState::Active);
	MeltIn -= Dt;
	if ((!bMelt && !bOpen) || MeltIn > 0.f)
	{
		return;
	}
	MeltIn = 0.07f;
	const FVector Core = RecyclerCore();
	const FVector Facing = Boss->GetActorForwardVector();
	const float Wide = Boss->GetSimpleCollisionRadius();
	Vfx->Sustain(static_cast<float>(Boss->GetActorLocation().Z) - Boss->GetSimpleCollisionHalfHeight(), [&](FBSVfxSim& Sim, const FBSVfxConfig& Cfg)
	{
		if (bMelt) { BSAaaRecipes::MeltHeat(Sim, Cfg, Core, Facing, Wide); }
		else { BSAaaRecipes::VentSteam(Sim, Cfg, Core, Facing, Wide); }
	});
}

void ABSAaaWorld::StepRecycler(float Dt)
{
	using namespace BSAaaBossDetail;
	TArray<FBSAaaZoneMark> Bands;
	const ABSGrandRecycleur* Boss = Recycler.Get();
	if (Boss && !Boss->IsDead() && Boss->AreGrindersActive())
	{
		const float FloorZ = static_cast<float>(Boss->GetActorLocation().Z) - Boss->GetSimpleCollisionHalfHeight();
		const FVector Center(Boss->ArenaCenter.X, Boss->ArenaCenter.Y, FloorZ);
		BSAaaZone::GrinderBands(Center, Boss->GetGrinderInnerEdgeCm(), Boss->GetGrinderWidthCm(), GrinderFire, Bands);
		for (int32 I = 0; I < Bands.Num(); ++I)
		{
			FeedZone(Boss, 900000 + I, Bands[I]);
			ShowDecal(Bands[I]);
		}
		DrumDeg = FMath::Fmod(DrumDeg + DrumDegPerS * Dt, 360.f);
		// Copeaux arrachés tout le long des rouleaux, et leur grincement à tour de rôle sur les quatre côtés
		HeatDebt += Dt * 26.f;
		const int32 Count = FMath::Min(FMath::FloorToInt(HeatDebt), 6);
		HeatDebt = FMath::Min(HeatDebt - static_cast<float>(Count), 1.f);
		Vfx->Sustain(FloorZ, [&](FBSVfxSim& Sim, const FBSVfxConfig& Cfg)
		{
			for (int32 I = 0; I < Count; ++I)
			{
				++DrumSerial;
				const FBSAaaZoneMark& Band = Bands[DrumSerial % Bands.Num()];
				const FVector At = Band.Center + Band.Dir * (Band.HalfAlong * (2.f * BSVfxMath::Hash(DrumSerial, 1) - 1.f)) + FVector(0, 0, DrumRadiusCm * 0.7);
				const FVector In = (Center - Band.Center).GetSafeNormal2D();
				FBSVfxEmit E;
				E.Count = 3;
				Sim.Burst(Cfg.Bursts.Sparks, E, At, (In * 0.5 + FVector(0, 0, 1)).GetSafeNormal(), Cfg.Fire.Color);
			}
		});
		SawSoundIn -= Dt;
		if (SawSoundIn <= 0.f)
		{
			// Raclements espacés sans rythme : la boucle des scies fait le fond
			++DrumSerial;
			SawSoundIn = FMath::Lerp(1.3f, 2.6f, BSVfxMath::Hash(DrumSerial, 6));
			Sound(TEXT("rec_etincelles"), Bands[DrumSerial % Bands.Num()].Center);
		}
	}
	else
	{
		SawSoundIn = 0.f;
	}
	ShowDrums(Bands);
}

void ABSAaaWorld::ShowDrums(const TArray<FBSAaaZoneMark>& Bands)
{
	using namespace BSAaaBossDetail;
	if (!SolidMaster)
	{
		return;
	}
	while (Drums.Num() < Bands.Num())
	{
		UProceduralMeshComponent* Drum = NewObject<UProceduralMeshComponent>(this);
		Drum->SetUsingAbsoluteLocation(true);
		Drum->SetUsingAbsoluteRotation(true);
		Drum->SetUsingAbsoluteScale(true);
		Drum->SetupAttachment(RootComponent);
		Drum->SetCollisionEnabled(ECollisionEnabled::NoCollision);
		Drum->SetCanEverAffectNavigation(false);
		Drum->RegisterComponent();
		FBSVfxMesh Shape;
		BSAaaZone::GrinderDrum(Bands[Drums.Num()].HalfAlong * 2.f, DrumRadiusCm, Shape);
		TArray<FColor> Colors;
		for (const FLinearColor& C : Shape.Colors) { Colors.Add(C.ToFColor(false)); }
		const TArray<FVector> NoNormals;
		const TArray<FProcMeshTangent> NoTangents;
		Drum->CreateMeshSection(0, Shape.Vertices, Shape.Triangles, NoNormals, Shape.UVs, Colors, NoTangents, false);
		Drum->SetMaterial(0, SolidMaster);
		Drums.Add(Drum);
	}
	for (int32 I = 0; I < Drums.Num(); ++I)
	{
		const bool bOn = I < Bands.Num();
		Drums[I]->SetVisibility(bOn);
		if (bOn)
		{
			// Axe le long de la bande, à demi enterré, il mord vers l'intérieur de l'arène
			const FQuat Along(FRotator(0.f, Bands[I].Dir.Rotation().Yaw, 0.f));
			Drums[I]->SetWorldLocationAndRotation(Bands[I].Center, Along * FQuat(FVector(1, 0, 0), FMath::DegreesToRadians(DrumDeg)));
		}
	}
}
