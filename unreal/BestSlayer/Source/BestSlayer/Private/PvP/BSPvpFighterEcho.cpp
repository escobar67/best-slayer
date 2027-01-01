#include "PvP/BSPvpFighterEcho.h"

#include "Audio/BSAudioRules.h"
#include "Audio/BSAudioSubsystem.h"
#include "Bosses/BSBossBase.h"
#include "Combat/BSHeroCombat.h"
#include "Combat/BSHittable.h"
#include "CoreGlobals.h"
#include "Data/BSGameDataSubsystem.h"
#include "Enemies/BSEnemyBase.h"
#include "Engine/World.h"
#include "GameFramework/Character.h"
#include "Hero/Common/BSFlatJsonLoader.h"
#include "Match/BSBuildFormComponent.h"
#include "Match/BSMatchHeroRig.h"
#include "Vfx/BSAaaExtra.h"
#include "Vfx/BSDemainFx.h"
#include "Vfx/BSVfxWorld.h"

namespace BSPvpFighterEchoImpl
{
	const TCHAR* const Fantassin = TEXT("fantassin");
	/** Rang des effets d'un autre héros dans le budget de lisibilité : après les siens, avant l'ambiance. */
	constexpr int32 Rank = 3;
	constexpr float StruckS = 0.5f;
	constexpr int32 AllyStars = 3;

	FString StruckId(const AActor& Target)
	{
		if (const ABSEnemyBase* Enemy = Cast<ABSEnemyBase>(&Target)) { return Enemy->EnemyId.ToString(); }
		const ABSBossBase* Boss = Cast<ABSBossBase>(&Target);
		return Boss ? Boss->BossId.ToString() : FString();
	}
}

void UBSPvpFighterEcho::Attach(ACharacter& Body, UBSMatchHeroRig& InRig)
{
	if (Body.GetNetMode() == NM_DedicatedServer || Body.FindComponentByClass<UBSPvpFighterEcho>())
	{
		return;
	}
	UBSPvpFighterEcho* Echo = NewObject<UBSPvpFighterEcho>(&Body);
	Echo->RegisterComponent();
	Echo->Listen(InRig);
}

void UBSPvpFighterEcho::Listen(UBSMatchHeroRig& InRig)
{
	Rig = &InRig;
	FBSCombatFxConfig::Load(UBSGameDataSubsystem::ResolveDataDirectory(), Config); // échec déjà signalé par ABSCombatFx
	FBSFlatJson Feedback;
	TArray<FString> Errors;
	BSFlatJsonLoader::LoadDataFile(TEXT("feedback.json"), Feedback, Errors);
	const FString Tint = Feedback.TextOr(FString(TEXT("impact.hero_colors.")) + InRig.HeroId.ToString(), FString());
	HeroColor = BSVfxMath::HexToLinear(Tint, Config.HeroColor);
	InRig.OnHit.AddUObject(this, &UBSPvpFighterEcho::ShowHit);

	UBSHeroCombatComponent* Kit = GetOwner()->FindComponentByClass<UBSHeroCombatComponent>();
	if (!Kit)
	{
		return; // les autres kits portent leurs sons
	}
	Combat = Kit;
	Kit->OnCombatEventBP.AddUniqueDynamic(this, &UBSPvpFighterEcho::HandleCombat);
	Kit->OnFantassinEvent.AddUObject(this, &UBSPvpFighterEcho::HandleKit);
	Kit->OnHitLandedBP.AddUniqueDynamic(this, &UBSPvpFighterEcho::HandleLanded);
	Kit->OnHeroHurtBP.AddUniqueDynamic(this, &UBSPvpFighterEcho::HandleHurt);
	Kit->OnOrbsReflectedBP.AddUniqueDynamic(this, &UBSPvpFighterEcho::HandleReflected);
}

float UBSPvpFighterEcho::AsideDb() const
{
	const UBSMatchHeroRig* R = Rig.Get();
	return R ? R->GetAsideDb() : 0.f;
}

ABSVfxWorld* UBSPvpFighterEcho::Stage() const
{
	return AsideDb() < 0.f && GetOwner() ? ABSVfxWorld::FindFor(*GetOwner()) : ABSVfxWorld::Find(this);
}

void UBSPvpFighterEcho::Say(const FString& CueName, const FVector& At) const
{
	const UBSAudioSubsystem::FAside Low(this, AsideDb());
	if (!CueName.IsEmpty()) { UBSAudioSubsystem::Cue(this, CueName, At, BSPvpFighterEchoImpl::Fantassin); }
}

void UBSPvpFighterEcho::Slash(const FVector& Dir, float ReachCm, float HalfDeg, float Side, float TiltDeg, bool bFinisher, float LifeS, float Weight)
{
	if (ABSVfxWorld* Vfx = Stage())
	{
		const FVector Chest = GetOwner()->GetActorLocation() + FVector(0, 0, 25);
		FBSFormSwing Cut;
		Cut.Center = Chest;
		Cut.Dir = Dir;
		Cut.ReachCm = ReachCm;
		Cut.HalfDeg = HalfDeg;
		Cut.Side = Side;
		Cut.TiltDeg = TiltDeg;
		Cut.bFinisher = bFinisher;
		Cut.Weight = Weight;
		if (UBSBuildFormComponent::Swing(GetOwner(), Cut)) { return; }
		Vfx->Play(Chest, LifeS, [&](FBSVfxSim& Sim, const FBSVfxConfig& Cfg)
		{
			BSAaaRecipes::SwordArc(Sim, Cfg, Chest, Dir, ReachCm, HalfDeg, Side, TiltDeg, bFinisher, HeroColor, Weight);
		}, BSPvpFighterEchoImpl::Rank);
	}
}

void UBSPvpFighterEcho::HandleCombat(const FBSCombatEventInfo& Event)
{
	// Son de la réception au point d'impact, le reste sur le héros
	Say(UBSAudioSubsystem::CombatCue(Event), Event.Kind == EBSCombatEventKind::PlungeLand ? Event.To : GetOwner()->GetActorLocation());
	// Mêmes lames que celles du joueur (ABSCombatFx::HandleCombatEvent)
	if (Event.Kind == EBSCombatEventKind::LungeStart)
	{
		Slash(Event.Direction, 240.f, 60.f, 1.f, -8.f, false, Config.SlashDash.LifeS, 1.f);
		return;
	}
	if (Event.Kind != EBSCombatEventKind::SwingActive || !Event.IsFirstActive() || !Combat.IsValid())
	{
		return;
	}
	if (Event.bMoulinet)
	{
		Slash(Event.Direction, Event.ReachCm, 180.f, 1.f, 8.f, false, Config.SlashSpin.LifeS, 1.f);
	}
	else if (!Event.bDisc) // le disque collé au corps double le secteur du même coup
	{
		const FBSHeroCombat& Rules = Combat->GetCombat();
		const bool bEven = Event.Step % 2 == 0;
		const float Side = Event.bFinisher || bEven ? 1.f : -1.f;
		const float Tilt = Event.bFinisher ? Config.TiltDeg[2] : Config.TiltDeg[bEven ? 0 : 1] * Side;
		const float Life = (Event.bFinisher ? Config.SlashFinisher : Config.SlashCombo).LifeS;
		Slash(Rules.AttackDir(), Event.ReachCm, FMath::Max(Rules.GetConfig().HalfAngleDeg, Event.bFinisher ? 80.f : 45.f), Side, Tilt, Event.bFinisher, Life,
			Rules.IsReturnCutActive() ? 1.23f : 1.f);
	}
}

void UBSPvpFighterEcho::HandleKit(const FBSFantassinEventData& Event)
{
	Say(UBSAudioSubsystem::FantassinCue(Event), Event.At * 100.0); // positions du kit en mètres
}

void UBSPvpFighterEcho::HandleLanded(const FBSHitLandedInfo& Hit)
{
	const UBSAudioSubsystem::FAside Low(this, AsideDb());
	if (UBSAudioSubsystem* Audio = GetWorld()->GetSubsystem<UBSAudioSubsystem>()) { Audio->PlayHit(Hit, GetOwner()->GetActorLocation()); }
}

void UBSPvpFighterEcho::HandleHurt(const FBSHeroHurtInfo& Hurt)
{
	if (Hurt.bReadDodge) { Say(TEXT("hero.read_dodge"), GetOwner()->GetActorLocation()); }
	else if (Hurt.bLanded && !Hurt.bSoft && !Hurt.bEvaded && !(Rig.IsValid() && Rig->bHurtSoundElsewhere))
	{
		const UBSAudioSubsystem* Audio = GetWorld()->GetSubsystem<UBSAudioSubsystem>();
		const float Share = Hurt.MaxHealth > 0.f ? static_cast<float>(Hurt.Taken) / Hurt.MaxHealth : -1.f;
		Say(Audio ? FString(FBSAudioRules::HurtCue(Audio->GetConfig(), Share)) : FString(TEXT("hero.hurt")), GetOwner()->GetActorLocation());
	}
}

void UBSPvpFighterEcho::HandleReflected(int32 Count, FName SoundEvent)
{
	UBSAudioSubsystem* Audio = Count > 0 ? GetWorld()->GetSubsystem<UBSAudioSubsystem>() : nullptr;
	const UBSAudioSubsystem::FAside Low(this, AsideDb());
	if (Audio && !SoundEvent.IsNone()) { Audio->PlayEvent(SoundEvent.ToString(), GetOwner()->GetActorLocation()); }
}

void UBSPvpFighterEcho::ShowHit(const FBSMatchHit& Hit)
{
	using namespace BSPvpFighterEchoImpl;
	const AActor* Target = Hit.Target.Get();
	if (HitFrame != GFrameCounter)
	{
		HitFrame = GFrameCounter;
		HitStars.Reset();
	}
	const bool bRoom = HitStars.Num() < (AsideDb() < 0.f ? AllyStars : 1) && !HitStars.Contains(Target);
	ABSVfxWorld* Vfx = Target && Hit.Damage > 0 && bRoom ? Stage() : nullptr;
	// Percée et Élan de Demain-9 : son compagnon pose déjà l'étoile sur la cible
	if (!Vfx || FBSDemainFx::OwnsImpact(Hit.Tag.ToString()))
	{
		return;
	}
	HitStars.Add(Target);
	const FVector From = GetOwner()->GetActorLocation();
	const FVector Body = Target->GetActorLocation();
	FVector At = Body + (From - Body).GetSafeNormal2D() * (Target->GetSimpleCollisionRadius() * 0.8)
		+ FVector(0, 0, FMath::Min(Target->GetSimpleCollisionHalfHeight() * 0.15f, 30.f));
	if (const IBSHittable* Hittable = Cast<IBSHittable>(Target)) { Hittable->GetStrikePoint(From, At); }
	const FVector Along = Hit.Direction.IsNearlyZero() ? (Body - From).GetSafeNormal2D() : Hit.Direction.GetSafeNormal();
	const BSAaaRecipes::EWeight Weight = Hit.Tag == TEXT("finisher") ? BSAaaRecipes::EWeight::Heavy : BSAaaRecipes::EWeight::Light;
	const FString Id = StruckId(*Target);
	const IBSHittable* Struck = Cast<IBSHittable>(Target);
	const BSAaaRecipes::EMatter Matter = Struck && Struck->IsStone() ? BSAaaRecipes::EMatter::Stone : BSAaaRecipes::MatterOf(Id);
	const int32 Mine = ++Serial;
	Vfx->Play(At, StruckS, [&](FBSVfxSim& Sim, const FBSVfxConfig& Cfg) { BSAaaRecipes::Struck(Sim, Cfg, Matter, Weight, At, Along, HeroColor, Mine, false, Cfg.RemainsOf(Id)); }, Rank);
}
