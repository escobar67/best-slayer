#include "PvP/BSPvpHeroes.h"

#include "Combat/BSCombatMath.h"
#include "Combat/BSEnemyHit.h"
#include "Combat/BSHeroCombatComponent.h"
#include "Engine/World.h"
#include "GameFramework/Character.h"
#include "Hero/Demain9/BSDemain9KitComponent.h"
#include "Hero/Severe/BSSevereKitComponent.h"
#include "Match/BSMatchHeroRig.h"
#include "PvP/BSPvpEffects.h"

namespace BSPvpHeroesImpl
{
	/** Gerbe grise d'un coup plafonné : au plus une toutes les 12 images de jeu (`capped_feedback.every_ticks`). */
	constexpr double CappedEveryS = 12.0 / 60.0;

	UBSPvpHeroTag* BadgeOf(ACharacter& Hero)
	{
		return Hero.CreateDefaultSubobject<UBSPvpHeroTag>(TEXT("Insigne"));
	}

	bool IsUltimate(const FBSHitPacket& Packet, const FString& Action)
	{
		return Packet.Tag == EBSHitTag::BladeUlt || Action.Contains(TEXT("ult"));
	}
}

UBSPvpHeroTag* UBSPvpHeroTag::Of(const AActor* Actor)
{
	return Actor ? Actor->FindComponentByClass<UBSPvpHeroTag>() : nullptr;
}

bool UBSPvpHeroTag::CanBeHit() const
{
	const UBSMatchHeroRig* Rig = UBSMatchHeroRig::Of(GetOwner());
	return bDuelNear && Rig && Rig->IsReady() && !Rig->IsDead();
}

bool UBSPvpHeroTag::IsUntouchable() const
{
	const AActor* Hero = GetOwner();
	if (const UBSHeroCombatComponent* Combat = Hero->FindComponentByClass<UBSHeroCombatComponent>()) { return Combat->IsInvulnerable(); }
	if (const UBSSevereKitComponent* Severe = Hero->FindComponentByClass<UBSSevereKitComponent>()) { return Severe->IsInvulnerable(); }
	if (const UBSDemain9KitComponent* Demain = Hero->FindComponentByClass<UBSDemain9KitComponent>()) { return Demain->IsInvulnerable(); }
	return false;
}

int32 UBSPvpHeroTag::LastFoe(float WindowS) const
{
	return FoeSlot > 0 && GetWorld()->GetTimeSeconds() - FoeAt <= static_cast<double>(WindowS) ? FoeSlot : 0;
}

void UBSPvpHeroTag::Forget()
{
	Residue = 0.f;
	FoeSlot = 0;
}

int32 UBSPvpHeroTag::Take(const FBSHitPacket& Packet)
{
	AActor* Hero = GetOwner();
	AActor* Attacker = Packet.Source.Get();
	const UBSPvpHeroTag* Foe = Of(Attacker);
	IBSHeroDamageable* Body = Cast<IBSHeroDamageable>(Hero);
	if (!Foe || !Body || Foe->Team == Team || !CanBeHit() || !OnDuel.IsBound())
	{
		return 0;
	}
	const UBSMatchHeroRig* Mine = UBSMatchHeroRig::Of(Hero);
	const UBSMatchHeroRig* Theirs = UBSMatchHeroRig::Of(Attacker);
	FBSPvpDuelHit Hit;
	Hit.AttackerSlot = Foe->Slot;
	Hit.AttackerHero = Theirs ? Theirs->HeroId.ToString() : FString();
	Hit.VictimHero = Mine ? Mine->HeroId.ToString() : FString();
	Hit.Tag = Packet.TagName.IsNone() ? FString(BSHeroTags::Name(Packet.Tag)) : Packet.TagName.ToString();
	Hit.bUltimate = BSPvpHeroesImpl::IsUltimate(Packet, Hit.Tag);
	Hit.PveDamage = Weigh ? Weigh(Packet, Foe->Slot, Hit.bUltimate) : BSCombatMath::ResolveDamageExact(Packet.BaseDamage, Packet.DamageStat, Packet.bCrit, Packet.CritDamage, 0.f, 0.f, Packet.bPhysical);
	Hit.KnockbackMS = Packet.Knockback;
	Hit.BaseStaggerTicks = 1; // le kit de la victime connaît la durée de sa réaction ; la partie dit s'il réagit

	FBSEnemyHitPacket Blow;
	Blow.From = Packet.From * 100.0;
	Blow.DamageType = Packet.bPhysical ? FName(TEXT("physique")) : Packet.DamageType;
	Blow.bArea = Packet.bArea;
	Blow.Tag = FName(*Hit.Tag);
	Blow.Source = Attacker;
	if (IsUntouchable())
	{
		// Le coup passe au kit pour son esquive lue, sans entamer ni salve ni plafond
		Blow.Damage = Hit.PveDamage;
		return static_cast<int32>(Body->ReceiveEnemyHit(Blow));
	}
	const FBSPvpDuelOutcome Outcome = OnDuel.Execute(Slot, Hit);
	const double Now = GetWorld()->GetTimeSeconds();
	if (Outcome.bCapped && Now - CappedAt >= BSPvpHeroesImpl::CappedEveryS)
	{
		CappedAt = Now;
		if (ABSPvpEffects* Fx = ABSPvpEffects::Ensure(*GetWorld()))
		{
			Fx->PlayCapped(Hero->GetActorLocation() + FVector(0.f, 0.f, 20.f), Blow.From - Hero->GetActorLocation());
		}
	}
	if (Outcome.Damage <= 0.f)
	{
		return 0;
	}
	FoeSlot = Foe->Slot;
	FoeAt = Now;
	Residue += Outcome.Damage;
	const float Whole = static_cast<float>(FMath::FloorToInt(Residue + 0.0001f));
	if (Whole >= 1.f)
	{
		Residue -= Whole;
		Blow.Damage = Whole;
		Blow.bSoft = !Outcome.bInterrupt;
		Blow.Knockback = Outcome.bInterrupt ? Outcome.KnockbackMS * 100.f : 0.f;
		Body->ReceiveEnemyHit(Blow);
	}
	if (!Outcome.bInterrupt && Outcome.KnockbackMS > 0.f)
	{
		// Immunisé par la Ténacité : il recule sans que son attaque soit coupée
		const FVector Away = (Hero->GetActorLocation() - Blow.From).GetSafeNormal2D();
		if (ACharacter* Walker = Cast<ACharacter>(Hero)) { Walker->LaunchCharacter(Away * (Outcome.KnockbackMS * 100.f), true, false); }
	}
	return Outcome.Shown;
}

ABSPvpFantassin::ABSPvpFantassin() { Badge = BSPvpHeroesImpl::BadgeOf(*this); }
ABSPvpSevere::ABSPvpSevere() { Badge = BSPvpHeroesImpl::BadgeOf(*this); }
ABSPvpDemain9::ABSPvpDemain9() { Badge = BSPvpHeroesImpl::BadgeOf(*this); }
ABSPvpBreche::ABSPvpBreche() { Badge = BSPvpHeroesImpl::BadgeOf(*this); }

UClass* BSPvpHeroes::ClassFor(const FString& HeroId)
{
	if (HeroId == TEXT("fantassin")) { return ABSPvpFantassin::StaticClass(); }
	if (HeroId == TEXT("severe")) { return ABSPvpSevere::StaticClass(); }
	if (HeroId == TEXT("demain_9")) { return ABSPvpDemain9::StaticClass(); }
	if (HeroId == TEXT("breche")) { return ABSPvpBreche::StaticClass(); }
	return nullptr;
}
