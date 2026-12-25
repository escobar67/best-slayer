#include "Enemies/BSBestiary.h"

#include "Audio/BSAudioSubsystem.h"
#include "Bosses/BSBossHitTag.h"
#include "Combat/BSCombatMath.h"
#include "Components/CapsuleComponent.h"
#include "Components/SkeletalMeshComponent.h"
#include "Enemies/BSEnemyBody.h"
#include "Enemies/BSEnemyCues.h"
#include "Enemies/BSEnemyFx.h"
#include "Engine/World.h"
#include "EngineUtils.h"
#include "PvP/BSHeroRoster.h"
#include "Vfx/BSVfxDanger.h"
#include "Vfx/BSVfxWorld.h"

namespace BSBestiaryActorDetail
{
	auto Getter(const FBSEnemyData& D)
	{
		return [&D](const TCHAR* Key, float Default) { return D.GetNumber(FName(Key), Default); };
	}

	FVector FeetOf(const AActor& Actor) { return Actor.GetActorLocation() - FVector(0.0, 0.0, Actor.GetSimpleCollisionHalfHeight()); }

	/** Geste dessiné au sol : la forme dit déjà d'où vient le coup. */
	EBSLateKind LookOf(EBSBestiaryAttack Kind)
	{
		switch (Kind)
		{
		case EBSBestiaryAttack::Swing:
		case EBSBestiaryAttack::Hook: return EBSLateKind::LongReap;
		case EBSBestiaryAttack::Overload: return EBSLateKind::Gust;
		case EBSBestiaryAttack::Dump: return EBSLateKind::Vise; // remplissage qui part de lui, sans chevron
		default: return EBSLateKind::None; // fente de Faille
		}
	}

	/** Étiquette du coup, son du départ : « type.nom ». */
	const TCHAR* NameOf(EBSBestiaryAttack Kind)
	{
		switch (Kind)
		{
		case EBSBestiaryAttack::Trace: return TEXT("trace");
		case EBSBestiaryAttack::Point: return TEXT("point");
		case EBSBestiaryAttack::Swing: return TEXT("swing");
		case EBSBestiaryAttack::Overload: return TEXT("overload");
		case EBSBestiaryAttack::Hook: return TEXT("hook");
		default: return TEXT("dump");
		}
	}

	/** Un allié compte pour le Glaneur dans ce rayon (cm). */
	constexpr double AllyRadius = 1400.0;
	/** Deux esquives dont les bouts sont si proches sont la même (cm). */
	constexpr double SameDash = 60.0;
	constexpr int32 Steps = 5;
	/** Valeur de jauge qui dit à l'invité « hotte renversée ». */
	constexpr int32 Spilled = 99;
	constexpr float RemindS = 2.f;
}

// ---------------------------------------------------------------- Commun

ABSBestiaryFoe::ABSBestiaryFoe()
{
	CreateDefaultSubobject<UBSEnemyBody>(TEXT("Body"));
}

void ABSBestiaryFoe::FillSense(FBSEnemySense& Sense)
{
	Sense.Position = GetFeet();
	Sense.ArenaCenter = ArenaCentre();
	Sense.HeroPos = Target.IsValid() ? BSBestiaryActorDetail::FeetOf(*Target) : Sense.Position;
}

bool ABSBestiaryFoe::SenseLineOfSight(bool bDecisionTick)
{
	if (bDecisionTick && Target.IsValid())
	{
		const FVector Chest(0.0, 0.0, 100.0);
		bSees = !BSEnemyWorld::DecorBlocks(GetWorld(), GetFeet() + Chest, BSBestiaryActorDetail::FeetOf(*Target) + Chest, this, nullptr, DecorChannel);
	}
	return bSees;
}

void ABSBestiaryFoe::OnPhaseEntered(EBSEnemyPhase NewPhase)
{
	if (NewPhase == EBSEnemyPhase::Stunned || NewPhase == EBSEnemyPhase::Dead)
	{
		Mind->Drop();
	}
	if (NewPhase == EBSEnemyPhase::Windup)
	{
		const TArray<FBSAttackZone> Zones = Mind->Zones(GetFeet(), Forward());
		if (Zones.Num() > 0)
		{
			FBSEnemyCue Cue;
			Cue.Kind = EBSEnemyCue::BestiaryOpen;
			Cue.At = Zones[0].Origin;
			Cue.Dir = Zones[0].Dir;
			Cue.LengthCm = Zones[0].FarCm;
			Cue.Seconds = WindupDuration;
			Cue.Zone = static_cast<int32>(Mind->GetAttack());
			SendCue(Cue);
			OpenFloor(Zones[0].Middle(), Zones[0].ReachCm() + 80.f);
		}
		ShowOmen();
	}
	else if (NewPhase != EBSEnemyPhase::Active && !NeedsOmen())
	{
		HideOmen();
	}
}

void ABSBestiaryFoe::OpenFloor(const FVector& At, float ReachCm) const
{
	Floor.Open(At, ReachCm, FloorProbe());
}

void ABSBestiaryFoe::PerformAction(const FBSEnemyIntent& Intent)
{
	if (Intent.Action != EBSEnemyAction::StrikeZones)
	{
		return;
	}
	const FBSBestiaryMove Move = Mind->Current(); // copie : une riposte peut couper le coup
	const TArray<FBSAttackZone> Zones = Mind->Zones(GetFeet(), Forward());
	const FName Tag(*FString::Printf(TEXT("%s_%s"), *EnemyId.ToString(), BSBestiaryActorDetail::NameOf(Mind->GetAttack())));
	const float Damage = Data.Damage * AttackDamageMult();
	AActor* Credit = StrikeCredit();
	ShowStrike();
	StrikeZones(Zones, Damage, Move.KnockbackMS, false, Tag);
	if (Move.FoeShare > 0.f || Move.FoeStunS > 0.f)
	{
		HurtFoes(Zones, Move.FoeShare, Move.KnockbackMS, Move.FoeStunS, Credit, Tag);
	}
	if (!IsDead() && Zones.Num() > 0)
	{
		OnStruckOut(Zones[0].Middle());
	}
}

int32 ABSBestiaryFoe::HurtFoes(const TArray<FBSAttackZone>& Zones, float Share, float KnockbackMS, float StunS, AActor* Credit, FName Tag)
{
	TArray<TWeakObjectPtr<ABSEnemyBase>> Caught;
	for (TActorIterator<ABSEnemyBase> It(GetWorld()); It; ++It)
	{
		ABSEnemyBase* Foe = *It;
		if (Foe == this || Foe->IsDead() || Foe->IsInvulnerableNow() || Foe->ActorHasTag(TEXT("Boss")))
		{
			continue;
		}
		const FVector Feet = Foe->GetGroundPoint();
		for (const FBSAttackZone& Zone : Zones)
		{
			if (Zone.Contains(Feet) && !BSEnemyWorld::CoveredFromArea(GetWorld(), AI.AreaCover, Tag, Zone.Origin, Feet))
			{
				Caught.Add(Foe);
				break;
			}
		}
	}
	const FVector From = Zones.Num() > 0 ? Zones[0].Origin : GetFeet();
	int32 Count = 0;
	for (const TWeakObjectPtr<ABSEnemyBase>& Held : Caught)
	{
		ABSEnemyBase* Foe = Held.Get();
		if (!Foe || Foe->IsDead())
		{
			continue; // tué par la chute d'un voisin entre-temps
		}
		const bool bBig = Foe->IsElite();
		Foe->ApplyResolvedHit(BSBestiaryRules::FoeDamage(Foe->GetMaxHealth(), Share, bBig, EliteFoeShare()), KnockbackMS, From, true, Credit ? Credit : this);
		if (!Foe->IsDead() && Foe->CanBeStunned())
		{
			Foe->Stun(bBig ? StunS * 0.5f : StunS);
		}
		++Count;
	}
	return Count;
}

void ABSBestiaryFoe::ShowStrike()
{
	const EBSBestiaryAttack Kind = GetAttack();
	const TArray<FBSAttackZone> Zones = Mind->Zones(GetFeet(), Forward());
	if (Kind == EBSBestiaryAttack::None || Zones.Num() == 0)
	{
		return;
	}
	const FVector At = Zones[0].Middle();
	const FLinearColor Color = BSVfxDanger::Seen(TelegraphColor);
	if (ABSVfxWorld* Vfx = ABSVfxWorld::Find(this))
	{
		OpenFloor(At, Zones[0].ReachCm() + 80.f);
		Vfx->Play(At, 1.2f, [&](FBSVfxSim& Sim, const FBSVfxConfig& Cfg)
		{
			if (Kind == EBSBestiaryAttack::Dump)
			{
				BSEnemyFx::DumpBurst(Sim, Cfg, Zones[0], Floor, Color);
				return;
			}
			if (Kind == EBSBestiaryAttack::Overload)
			{
				BSEnemyFx::BellBurst(Sim, Cfg, Zones[0], Floor, Color);
				return;
			}
			BSEnemyFx::ZoneBurst(Sim, Cfg, Zones, Floor, BSBestiaryActorDetail::LookOf(Kind), Color);
		});
	}
	const FString Id = EnemyId.ToString();
	UBSAudioSubsystem::Cue(this, FString::Printf(TEXT("%s.%s"), *Id, BSBestiaryActorDetail::NameOf(Kind)), At, Id);
	if (Kind == EBSBestiaryAttack::Overload || Kind == EBSBestiaryAttack::Dump)
	{
		BSEnemyCues::ShakeNear(this, TEXT("tank_slam"), GetFeet());
	}
}

void ABSBestiaryFoe::DrawOmen(const FVector& Camera, float EnergyRef, FBSVfxMesh& Glow, FBSVfxMesh& Dust) const
{
	if (Phase != EBSEnemyPhase::Windup)
	{
		return;
	}
	const BSEnemyFx::FView View{Camera, AIClock(), EnergyRef};
	const float Share = FMath::Clamp(PhaseTime / FMath::Max(WindupDuration, 0.01f), 0.f, 1.f);
	const FLinearColor Color = BSVfxDanger::Seen(TelegraphColor);
	for (const FBSAttackZone& Zone : Mind->Zones(GetFeet(), Forward()))
	{
		if (!Floor.IsAround(Zone.Middle()))
		{
			OpenFloor(Zone.Middle(), Zone.ReachCm() + 80.f);
		}
		BSEnemyFx::AttackZone(Glow, Zone, Floor, Share, BSBestiaryActorDetail::LookOf(GetAttack()), View, Color);
	}
}

void ABSBestiaryFoe::FollowAttack(EBSBestiaryAttack Kind, const FVector& From, const FVector& Span, float WarnS)
{
	FBSBestiaryMove Move = Mind->MoveOf(Kind);
	Move.Far = static_cast<float>(Span.Size2D());
	Move.Windup = WarnS;
	Mind->Mirror(Kind, Move, TArray<FBSAttackZone>());
	bTold = Phase != EBSEnemyPhase::Windup;
	if (Phase == EBSEnemyPhase::Windup && WarnS > 0.f)
	{
		WindupDuration = WarnS; // durée tirée chez l'hôte, arrivée après la phase
	}
	ShowOmen();
}

void ABSBestiaryFoe::FollowStep(EBSEnemyPhase Before, EBSEnemyPhase After)
{
	const bool bFired = Before == EBSEnemyPhase::Windup && (After == EBSEnemyPhase::Active || After == EBSEnemyPhase::Recover);
	if (After == EBSEnemyPhase::Windup)
	{
		bTold = false;
		ShowOmen();
		return;
	}
	if (bFired)
	{
		ShowStrike(); // un instantané perdu peut sauter la phase active
	}
	if ((After == EBSEnemyPhase::Move || After == EBSEnemyPhase::Stunned) && !bTold)
	{
		Mind->Drop();
	}
	if (After != EBSEnemyPhase::Active && !NeedsOmen())
	{
		HideOmen();
	}
}

void ABSBestiaryFoe::SendGauge(int32 Value, const FVector& From, float FlightS)
{
	FBSEnemyCue Cue;
	Cue.Kind = EBSEnemyCue::BestiaryGauge;
	Cue.At = From;
	Cue.Seconds = FlightS;
	Cue.Zone = Value;
	SendCue(Cue);
	SinceGaugeS = 0.f;
}

void ABSBestiaryFoe::RemindGauge(int32 Value, float Dt)
{
	SinceGaugeS += Dt;
	if (Value > 0 && SinceGaugeS >= BSBestiaryActorDetail::RemindS)
	{
		SendGauge(Value, GetFeet(), 0.f);
	}
}

FVector ABSBestiaryFoe::BoneOr(FName Bone, float UpCm) const
{
	return GetMesh() && GetMesh()->DoesSocketExist(Bone) ? GetMesh()->GetSocketLocation(Bone) : GetFeet() + FVector(0.0, 0.0, UpCm * GetActorScale3D().Z);
}

void ABSBestiaryFoe::ApplySteps()
{
	if (!StepBones || AppliedSteps == WantedSteps)
	{
		return;
	}
	AppliedSteps = WantedSteps;
	for (int32 I = 1; I <= BSBestiaryActorDetail::Steps; ++I)
	{
		const FName Bone(*FString::Printf(TEXT("%s%d"), StepBones, I));
		if (I <= WantedSteps)
		{
			GetMesh()->UnHideBoneByName(Bone);
		}
		else
		{
			GetMesh()->HideBoneByName(Bone, PBO_None);
		}
	}
}

FString ABSBestiaryFoe::StepBodyClip(bool bFinished, bool& bOutHold, bool& bOutLoop)
{
	ApplySteps(); // appelé une fois le modèle en place
	const bool bOwn = ClipAttack != EBSBestiaryAttack::None && GetAttack() == ClipAttack;
	const int32 Wanted = !bOwn ? 0 : Phase == EBSEnemyPhase::Windup ? 1 : Phase == EBSEnemyPhase::Active || (Phase == EBSEnemyPhase::Recover && ClipStage == 2) ? 2 : 0;
	bOutHold = Wanted != 0;
	bOutLoop = false;
	if (Wanted == ClipStage)
	{
		return FString();
	}
	ClipStage = Wanted;
	if (Wanted == 0)
	{
		bOutLoop = true;
		return FString(TEXT("idle")); // l'animateur commun reprend la main
	}
	return Wanted == 1 ? FString(Clip) + TEXT("_windup") : FString(Clip);
}

// ---------------------------------------------------------------- Arpenteur

ABSArpenteur::ABSArpenteur()
{
	EnemyId = TEXT("arpenteur");
	Mind = &Brain;
	ClipAttack = EBSBestiaryAttack::Point;
	Clip = TEXT("point");
}

void ABSArpenteur::SetupFromData(const FBSEnemyData& InData)
{
	Brain.T = FBSArpenteurTuning::FromData(BSBestiaryActorDetail::Getter(InData));
	FBSStreamDice Dice(Rng);
	Brain.Begin(Dice);
}

bool ABSArpenteur::IsTaken(const FVector& From, const FVector& To) const
{
	for (TActorIterator<ABSArpenteur> It(GetWorld()); It; ++It)
	{
		if (*It != this && !It->IsDead() && It->Brain.Holds(From, To, static_cast<float>(BSBestiaryActorDetail::SameDash)))
		{
			return true;
		}
	}
	return false;
}

void ABSArpenteur::OnStep(float Dt)
{
	Brain.Age(Dt);
	for (FWatched& W : Watched)
	{
		W.bSeen = false;
	}
	BSHeroRoster::ForEach(*this, [this](APawn& Hero)
	{
		FWatched* Mine = Watched.FindByPredicate([&Hero](const FWatched& W) { return W.Hero.Get() == &Hero; });
		if (!Mine)
		{
			Mine = &Watched.AddDefaulted_GetRef();
			Mine->Hero = &Hero;
		}
		if (!Mine->Kit.IsBound())
		{
			Mine->Kit.Bind(&Hero);
		}
		Mine->bSeen = true;
		if (Mine->Watch.Step(Mine->Kit.IsDashing(), BSBestiaryActorDetail::FeetOf(Hero)) && Phase == EBSEnemyPhase::Move && Brain.IsReady()
			&& !IsTaken(Mine->Watch.From, Mine->Watch.To) && Brain.NoteDash(GetFeet(), Mine->Watch.From, Mine->Watch.To))
		{
			Dashed = &Hero;
		}
	});
	// Mort, parti ou réapparu ailleurs : son tracé ne se poursuit pas d'un corps à l'autre
	Watched.RemoveAll([](const FWatched& W) { return !W.bSeen; });
}

void ABSArpenteur::DrawOmen(const FVector& Camera, float EnergyRef, FBSVfxMesh& Glow, FBSVfxMesh& Dust) const
{
	Super::DrawOmen(Camera, EnergyRef, Glow, Dust);
	const TArray<FBSAttackZone> Zones = Brain.Zones(GetFeet(), Forward());
	if (Phase != EBSEnemyPhase::Windup || Zones.Num() == 0)
	{
		return;
	}
	const BSEnemyFx::FView View{Camera, AIClock(), EnergyRef};
	const float Share = FMath::Clamp(PhaseTime / FMath::Max(WindupDuration, 0.01f), 0.f, 1.f);
	BSEnemyFx::CompassThread(Glow, BoneOr(TEXT("Plumb"), 120.f), Zones[0], Share, View, BSVfxDanger::Seen(TelegraphColor));
}

void ABSArpenteur::FollowAttack(EBSBestiaryAttack Kind, const FVector& From, const FVector& Span, float WarnS)
{
	Super::FollowAttack(Kind, From, Span, WarnS);
	if (Kind == EBSBestiaryAttack::Trace)
	{
		const FVector Pad = Span.GetSafeNormal2D() * static_cast<double>(Brain.T.PadCm);
		Mind->Mirror(Kind, Brain.T.Trace, Brain.TraceZones(From + Pad, From + Span - Pad));
	}
}

// ---------------------------------------------------------------- Bourdon

ABSBourdon::ABSBourdon()
{
	EnemyId = TEXT("bourdon");
	Mind = &Brain;
	ClipAttack = EBSBestiaryAttack::Overload;
	Clip = TEXT("overload");
	StepBones = TEXT("Crack");
}

void ABSBourdon::SetupFromData(const FBSEnemyData& InData)
{
	Brain.T = FBSBourdonTuning::FromData(BSBestiaryActorDetail::Getter(InData));
}

void ABSBourdon::OnStep(float Dt)
{
	Brain.Gauge.SetDeaf(Phase == EBSEnemyPhase::Stunned);
	Brain.Gauge.Step(Brain.T, Dt);
	const int32 Rung = Brain.Gauge.GetRung(Brain.T);
	if (Rung != ShownRung && Brain.GetAttack() != EBSBestiaryAttack::Overload)
	{
		ShowRung(Rung);
		SendGauge(ShownRung, GetFeet(), 0.f);
	}
	RemindGauge(ShownRung, Dt);
}

float ABSBourdon::IncomingMultiplier(const FVector& From, bool bArea) const
{
	return Heard >= 0.f ? Heard : Brain.Gauge.IsBraced(Brain.T) ? Brain.T.Brace : 1.f;
}

namespace BSBestiaryActorDetail
{
	/** Numéro de la frappe donné par le kit (FBSHitPacket::Blow) ; 0 tant que le paquet n'en porte pas : le geste et le temps suffisent. */
	template <typename TPacket>
	int32 BlowOf(const TPacket& Packet)
	{
		if constexpr (requires { Packet.Blow; }) { return Packet.Blow; } else { return 0; }
	}
}

void ABSBourdon::HearBlow(const FBSHitPacket& Packet)
{
	const FName Tag = BSBossHitTag::Of(Packet.TagName, Packet.Tag);
	AActor* Source = Packet.Source.Get();
	FBSBellBlow Blow;
	Blow.Hero = IsHero(Source) ? Source->GetUniqueID() : 0;
	Blow.Gesture = static_cast<EBSBellGesture>(FMath::Clamp(FMath::RoundToInt(Data.GetNumber(FName(*(FString(TEXT("moves.gauge.gestures.")) + Tag.ToString())), 0.f)), 0, static_cast<int32>(EBSBellGesture::Ultimate)));
	Blow.Number = BSBestiaryActorDetail::BlowOf(Packet);
	Blow.Share = static_cast<float>(BSCombatMath::ResolveDamage(Packet.BaseDamage, Packet.DamageStat, Packet.bCrit, Packet.CritDamage,
		Data.GetResistance(Packet.DamageType), Data.Armor, Packet.bPhysical)) / FMath::Max(GetMaxHealth(), 1.f);
	const FBSBellAnswer Answer = Brain.Gauge.Strike(Brain.T, Blow);
	Heard = Answer.Mult;
	if (Answer.bRang)
	{
		Ringer = Source;
	}
	if (Answer.bInSilence)
	{
		ShowSilence(Packet.From * BSUnits::CmPerMeter);
	}
}

int32 ABSBourdon::ReceiveHeroHit(const FBSHitPacket& Packet)
{
	if (!CanReceiveHeroHit())
	{
		return 0;
	}
	HearBlow(Packet);
	const int32 Dealt = Super::ReceiveHeroHit(Packet);
	EndBlow();
	return Dealt;
}

void ABSBourdon::ShowSilence(const FVector& From) const
{
	const FVector Out = (From - GetActorLocation()).GetSafeNormal2D();
	const FVector At = BoneOr(TEXT("Bell"), 130.f) + Out * 60.0;
	if (ABSVfxWorld* Vfx = ABSVfxWorld::Find(this))
	{
		Vfx->Play(At, 0.6f, [&](FBSVfxSim& Sim, const FBSVfxConfig& Cfg) { BSEnemyFx::ClearChime(Sim, Cfg, At, Out); });
	}
	UBSAudioSubsystem::Cue(this, TEXT("bourdon.silence"), At, EnemyId.ToString());
}

void ABSBourdon::OnStruck(AActor* Source, FName Tag, float KnockbackMS, const FVector& From, bool bArea)
{
	if (Brain.Gauge.IsFull(Brain.T))
	{
		Flinch.Clear(); // pleine, plus rien ne la fait taire : elle répond tout de suite
	}
}

void ABSBourdon::OnPhaseEntered(EBSEnemyPhase NewPhase)
{
	if (NewPhase == EBSEnemyPhase::Stunned)
	{
		Brain.Gauge.Reopen(); // étourdie, elle se tait
	}
	Super::OnPhaseEntered(NewPhase);
	if (NewPhase == EBSEnemyPhase::Windup && Brain.GetAttack() == EBSBestiaryAttack::Overload)
	{
		UBSAudioSubsystem::Cue(this, TEXT("bourdon.rise"), GetActorLocation(), EnemyId.ToString());
	}
}

void ABSBourdon::ShowRung(int32 Rung)
{
	const int32 Cracks = Rung > 0 ? FMath::Clamp(Rung * BSBestiaryActorDetail::Steps / FMath::Max(Brain.Gauge.Limit(Brain.T), 1), 1, BSBestiaryActorDetail::Steps) : 0;
	if (Rung > ShownRung)
	{
		// La note monte avec elle : on l'entend sans la regarder
		UBSAudioSubsystem::Cue(this, FString::Printf(TEXT("bourdon.ring_%d"), Cracks), GetActorLocation(), EnemyId.ToString());
	}
	ShownRung = Rung;
	ShownCracks = Cracks;
	ShowSteps(Cracks);
}

void ABSBourdon::FollowGauge(int32 Value, const FVector& From, float FlightS)
{
	Brain.Gauge.Mirror(Value);
	ShowRung(Value);
}

float ABSBourdon::StepBodyLift(float Dt)
{
	const bool bRising = GetAttack() == EBSBestiaryAttack::Overload && Phase == EBSEnemyPhase::Windup;
	const float Force = IsDead() ? 0.f : bRising ? 5.f : static_cast<float>(ShownCracks);
	TrembleS = Force > 0.f ? TrembleS + Dt * (22.f + 9.f * Force) : 0.f;
	return FMath::Abs(FMath::Sin(TrembleS)) * 0.7f * Force;
}

// ---------------------------------------------------------------- Glaneur

ABSGlaneur::ABSGlaneur()
{
	EnemyId = TEXT("glaneur");
	Mind = &Brain;
	ClipAttack = EBSBestiaryAttack::Dump;
	Clip = TEXT("dump");
	StepBones = TEXT("Scrap");
}

void ABSGlaneur::BeginPlay()
{
	Super::BeginPlay();
	DeathHandle = BSEnemyCues::OnCue().AddUObject(this, &ABSGlaneur::HearDeath);
}

void ABSGlaneur::EndPlay(const EEndPlayReason::Type EndPlayReason)
{
	BSEnemyCues::OnCue().Remove(DeathHandle);
	Super::EndPlay(EndPlayReason);
}

void ABSGlaneur::SetupFromData(const FBSEnemyData& InData)
{
	Brain.T = FBSGlaneurTuning::FromData(BSBestiaryActorDetail::Getter(InData));
}

void ABSGlaneur::FillSense(FBSEnemySense& Sense)
{
	Super::FillSense(Sense);
	if (Sense.bDecisionTick)
	{
		bAlliesNear = false;
		for (TActorIterator<ABSEnemyBase> It(GetWorld()); It && !bAlliesNear; ++It)
		{
			bAlliesNear = *It != this && !It->IsDead() && !It->ActorHasTag(TEXT("Boss")) && It->EnemyId != EnemyId
				&& (It->GetFeet() - Sense.Position).Size2D() <= BSBestiaryActorDetail::AllyRadius;
		}
	}
	Sense.bHasAllies = bAlliesNear;
}

void ABSGlaneur::HearDeath(const FBSEnemyCue& Cue)
{
	if (Cue.Kind != EBSEnemyCue::Died || !Cue.Enemy.IsValid() || Cue.Enemy.Get() == this || Cue.Enemy->GetWorld() != GetWorld() || IsDead()
		|| Phase == EBSEnemyPhase::Stunned || Phase == EBSEnemyPhase::Spawn)
	{
		return;
	}
	if (Brain.Reach(static_cast<float>((Cue.At - GetFeet()).Size2D())))
	{
		// Même départ et même vol chez l'invité
		SendGauge(Brain.GetLoad(), Cue.At, Brain.T.CatchS);
		Flying.Add({Cue.At, 0.f, Brain.T.CatchS});
		ShowOmen();
	}
}

void ABSGlaneur::StepFlying(float Dt)
{
	for (int32 I = Flying.Num() - 1; I >= 0; --I)
	{
		Flying[I].Age += Dt;
		if (Flying[I].Age >= Flying[I].LifeS)
		{
			Flying.RemoveAt(I);
		}
	}
	if (Flying.Num() == 0 && Phase != EBSEnemyPhase::Windup && Phase != EBSEnemyPhase::Active)
	{
		HideOmen();
	}
}

void ABSGlaneur::OnStep(float Dt)
{
	if (Brain.StepLoad(Dt) > 0)
	{
		UBSAudioSubsystem::Cue(this, TEXT("glaneur.catch"), GetActorLocation(), EnemyId.ToString());
	}
	if (Brain.GetLoad() != ShownLoad)
	{
		ShownLoad = Brain.GetLoad();
		ShowSteps(ShownLoad);
		SendGauge(ShownLoad, GetFeet(), 0.f);
	}
	RemindGauge(ShownLoad, Dt);
	StepFlying(Dt);
}

void ABSGlaneur::FollowGauge(int32 Value, const FVector& From, float FlightS)
{
	if (FlightS > 0.f)
	{
		Flying.Add({From, 0.f, FlightS});
		ShowOmen();
		return;
	}
	if (Value > Brain.GetLoad() && Value != BSBestiaryActorDetail::Spilled)
	{
		UBSAudioSubsystem::Cue(this, TEXT("glaneur.catch"), GetActorLocation(), EnemyId.ToString());
	}
	else if (Value == BSBestiaryActorDetail::Spilled)
	{
		ShowSpill(FMath::Max(Brain.GetLoad(), 1));
		Value = 0;
	}
	Brain.SetLoad(Value);
	ShowSteps(Brain.GetLoad());
}

float ABSGlaneur::FacingDot(const FVector& From) const
{
	const FVector Way = (From - GetActorLocation()).GetSafeNormal2D();
	return Way.IsNearlyZero() ? 1.f : static_cast<float>(FVector::DotProduct(Way, Forward()));
}

float ABSGlaneur::IncomingMultiplier(const FVector& From, bool bArea) const
{
	return Brain.Guard(FacingDot(From), bArea);
}

void ABSGlaneur::OnStruck(AActor* Source, FName Tag, float KnockbackMS, const FVector& From, bool bArea)
{
	if (Brain.GetLoad() >= Brain.T.DumpFrom && IsHero(Source) && Brain.IsFromBehind(FacingDot(From)) && Reaction.IsFinal(Tag, KnockbackMS))
	{
		Stun(Brain.T.ToppleS); // la hotte l'emporte
	}
}

void ABSGlaneur::OnPhaseEntered(EBSEnemyPhase NewPhase)
{
	Super::OnPhaseEntered(NewPhase);
	if (NewPhase == EBSEnemyPhase::Active && Brain.GetAttack() == EBSBestiaryAttack::Dump)
	{
		Brain.Spill(); // tout part avec le coup ; ses dégâts sont déjà pesés
	}
	else if (NewPhase == EBSEnemyPhase::Stunned && !IsLeaving())
	{
		SpillOut();
	}
}

void ABSGlaneur::OnDeath(bool bByDamage)
{
	Super::OnDeath(bByDamage);
	if (bByDamage)
	{
		SpillOut();
	}
}

void ABSGlaneur::SpillOut()
{
	const int32 Pieces = Brain.Spill();
	if (Pieces <= 0)
	{
		return;
	}
	ShownLoad = 0;
	ShowSteps(0);
	SendGauge(BSBestiaryActorDetail::Spilled, GetFeet(), 0.f);
	ShowSpill(Pieces);
	TArray<FBSAttackZone> Around;
	Around.Add(FBSAttackZone::Arc(GetFeet(), Forward(), 0.f, Brain.T.SpillRadius, 180.f));
	AActor* Credit = IsHero(GetKiller()) ? GetKiller() : LastPusher.Get();
	HurtFoes(Around, Brain.SpillShare(Pieces), 6.f, 0.f, Credit, TEXT("glaneur_spill"));
}

void ABSGlaneur::ShowSpill(int32 Pieces)
{
	const FVector At = GetFeet();
	if (ABSVfxWorld* Vfx = ABSVfxWorld::Find(this))
	{
		Vfx->Play(At, 1.2f, [&](FBSVfxSim& Sim, const FBSVfxConfig& Cfg) { BSEnemyFx::ScrapSpill(Sim, Cfg, At, Forward() * -1.0, Pieces); });
	}
	UBSAudioSubsystem::Cue(this, TEXT("glaneur.spill"), At, EnemyId.ToString());
}

void ABSGlaneur::DrawOmen(const FVector& Camera, float EnergyRef, FBSVfxMesh& Glow, FBSVfxMesh& Dust) const
{
	Super::DrawOmen(Camera, EnergyRef, Glow, Dust);
	const BSEnemyFx::FView View{Camera, AIClock(), EnergyRef};
	const FVector Basket = BoneOr(TEXT("Hotte"), 170.f);
	for (const FFlying& F : Flying)
	{
		BSEnemyFx::ScrapFlight(Glow, Dust, F.From + FVector(0.0, 0.0, 60.0), Basket, F.Age / FMath::Max(F.LifeS, 0.01f), View);
	}
}
