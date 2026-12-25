#include "PvP/BSPvpHeroes.h"

#include "Enemies/BSEnemyBase.h"

#include "Combat/BSCombatMath.h"
#include "Combat/BSEnemyHit.h"
#include "Combat/BSHeroCombatComponent.h"
#include "Engine/World.h"
#include "GameFramework/Character.h"
#include "Hero/Breche/BSBrecheComponent.h"
#include "Hero/Common/BSUltimateGauge.h"
#include "Hero/Demain9/BSDemain9KitComponent.h"
#include "Hero/Severe/BSSevereKitComponent.h"
#include "Match/BSMatchHeroRig.h"
#include "Match/BSMatchMarker.h"
#include "PvP/BSPvpCombatRules.h"
#include "PvP/BSPvpEffects.h"

namespace BSPvpHeroesImpl
{
	UBSPvpHeroTag* BadgeOf(ACharacter& Hero)
	{
		return Hero.CreateDefaultSubobject<UBSPvpHeroTag>(TEXT("Insigne"));
	}

	/** Branche ou retire le relevé du corps du héros. */
	void Measure(const AActor& Hero, FBSPvpHurtMeter& Meter, bool bOn) { BSPvpHeroes::Hook(Hero, Meter, FBSPvpHurtMeter::Order, bOn); }

	bool IsUltimate(const FBSHitPacket& Packet, const FString& Action, const FBSUltimateGauge* Gauge)
	{
		return Packet.Tag == EBSHitTag::BladeUlt || (Gauge && Gauge->UltimateTags.Contains(Action));
	}
}

UBSPvpHeroTag* UBSPvpHeroTag::Of(const AActor* Actor)
{
	return Actor ? Actor->FindComponentByClass<UBSPvpHeroTag>() : nullptr;
}

bool UBSPvpHeroTag::CanBeHitBy(const AActor& Attacker) const
{
	const UBSPvpHeroTag* By = Of(&Attacker);
	return By && By->Team != Team && CanBeHit();
}

bool UBSPvpHeroTag::CanBeHit() const
{
	const UBSMatchHeroRig* Rig = UBSMatchHeroRig::Of(GetOwner());
	return bDuelOpen && Rig && Rig->IsReady() && !Rig->IsDead();
}

void UBSPvpHeroTag::Watch(int32 InTick)
{
	Tick = InTick;
	UBSMatchHeroRig* Rig = UBSMatchHeroRig::Of(GetOwner());
	FBSHeroDuelState State;
	if (!Rig || !Rig->DescribeDuel(GetOwner()->GetActorLocation(), State))
	{
		return;
	}
	if (Guard.Watch(State, Tick, Rules))
	{
		Rig->DropProtection();
		if (GuardMark.IsValid()) { GuardMark->Leave(); }
	}
	Rig->SetDuelRules(Rules.UltMonsterMult, Rules.DashCooldownFloorMult, Guard.HealShare(Tick, Rules));
	Rig->SetDuelKit(Rules.UltTelegraphMinS, Rules.RustMarkHeroS, Rules.LastBreathPerLife > 0, Rules.LastBreathRechargeS);
}

void UBSPvpHeroTag::Forget()
{
	Residue = 0.f;
	ResidueBase = 0.f;
	Credit.Forget();
	Guard.Respawn(Tick, Rules);
	if (UBSMatchHeroRig* Rig = UBSMatchHeroRig::Of(GetOwner())) { Rig->RearmBreath(); } // une cape prête à chaque vie
}

void UBSPvpHeroTag::Fall()
{
	UBSMatchHeroRig* Rig = UBSMatchHeroRig::Of(GetOwner());
	if (FBSUltimateGauge* Gauge = Rig ? Rig->MutableGauge() : nullptr) { Gauge->SetCharge(Gauge->Charge * Rules.UltKeepOnDeath); }
}

void UBSPvpHeroTag::ShowDenied(const FVector& FromCm)
{
	const double Now = GetWorld()->GetTimeSeconds();
	if (Now - CappedAt < Rules.CappedEveryTicks / static_cast<double>(FBSPvpDuelGuard::Tps))
	{
		return;
	}
	CappedAt = Now;
	const FVector At = GetOwner()->GetActorLocation();
	if (ABSPvpEffects* Fx = ABSPvpEffects::Ensure(*GetWorld())) { Fx->PlayCapped(At + FVector(0.f, 0.f, 20.f), FromCm - At); }
}

int32 UBSPvpHeroTag::Take(const FBSHitPacket& Packet)
{
	AActor* Hero = GetOwner();
	AActor* Attacker = Packet.Source.Get();
	const UBSPvpHeroTag* Foe = Of(Attacker);
	IBSHeroDamageable* Body = Cast<IBSHeroDamageable>(Hero);
	UBSMatchHeroRig* Mine = UBSMatchHeroRig::Of(Hero);
	UBSMatchHeroRig* Theirs = UBSMatchHeroRig::Of(Attacker);
	if (!Foe || !Body || !Mine || !Theirs || Foe->Team == Team || !CanBeHit() || (!OnDuel.IsBound() && !Mirror))
	{
		return 0;
	}
	FBSEnemyHitPacket Blow;
	Blow.From = Packet.From * 100.0;
	Blow.DamageType = Packet.bPhysical ? FName(TEXT("physique")) : Packet.DamageType;
	Blow.bArea = Packet.bArea;
	Blow.Source = Attacker;
	FBSHeroDuelState State;
	FBSHeroDuelState Striker;
	Mine->DescribeDuel(Blow.From, State);
	Theirs->DescribeDuel(Blow.From, Striker);

	FBSUltimateGauge* TheirGauge = Theirs->MutableGauge();
	FBSPvpDuelHit Hit;
	Hit.AttackerSlot = Foe->Slot;
	Hit.AttackerHero = Theirs->HeroId.ToString();
	Hit.VictimHero = Mine->HeroId.ToString();
	Hit.Tag = Packet.TagName.IsNone() ? FString(BSHeroTags::Name(Packet.Tag)) : Packet.TagName.ToString();
	Hit.bUltimate = BSPvpHeroesImpl::IsUltimate(Packet, Hit.Tag, TheirGauge);
	const float Raw = Weigh ? Weigh(Packet, Foe->Slot, Hit.bUltimate, Striker.bEmpowered)
		: BSCombatMath::ResolveDamageExact(Packet.BaseDamage, Packet.DamageStat, Packet.bCrit, Packet.CritDamage, 0.f, 0.f, Packet.bPhysical);
	// Garde, mutateurs et armure de la victime comptent avant l'échelle PvP, comme dans Combat.apply
	const float Taken = State.IncomingMult * (State.bGuarding ? Rules.GuardDamageMult : 1.f);
	Hit.PveDamage = BSPvpDuel::Incoming(Raw * Taken, State.Armor, Packet.bPhysical, Mine->GetMaxHealth(), ItemHealth ? ItemHealth() : 0.f, Rules);
	Hit.KnockbackMS = Packet.Knockback;
	Hit.BaseStaggerTicks = State.HurtStaggerTicks;
	Hit.bSeenOpen = bSeenOpen;
	Blow.Tag = FName(*Hit.Tag);
	if (Guard.Blocks(State, Tick, Rules))
	{
		// Son kit voit passer le coup pour l'esquive lue, seulement s'il l'ignore lui aussi
		Blow.Damage = Hit.PveDamage;
		if (State.bSoloInvulnerable && !Mirror) { Body->ReceiveEnemyHit(Blow); }
		ShowDenied(Blow.From);
		return 0;
	}
	if (Mirror) { return Mirror(Packet); }
	const FBSPvpDuelOutcome Outcome = OnDuel.Execute(Slot, Hit);
	if (Outcome.bCapped) { ShowDenied(Blow.From); }
	if (Outcome.Damage <= 0.f)
	{
		return 0;
	}
	Guard.Struck(Tick, Rules);
	// Jauge de l'attaquant : le coup entier, bouclier compris ; son kit ne compte pas la touche une seconde fois
	const float MaxHealth = Mine->GetMaxHealth();
	if (TheirGauge)
	{
		if (!Hit.bUltimate) { TheirGauge->Add(BSPvpCombatRules::UltPoints(Outcome.Damage, MaxHealth, Rules.UltShareDealt)); }
		TheirGauge->SkipNextHit();
	}

	Residue += Outcome.Damage;
	ResidueBase += Rules.bGuardStockUnscaled ? Raw : Outcome.Damage;
	const float Whole = static_cast<float>(FMath::FloorToInt(Residue + 0.0001f));
	if (Whole >= 1.f)
	{
		Residue -= Whole;
		Blow.bDuel = true;
		Blow.Damage = Whole;
		Blow.DuelBase = ResidueBase;
		Blow.DuelStaggerTicks = Outcome.StaggerTicks;
		Blow.Knockback = Outcome.bInterrupt ? Outcome.KnockbackMS * 100.f : 0.f;
		ResidueBase = 0.f;
		const float Before = Mine->GetHealth();
		FBSPvpHurtMeter Meter;
		BSPvpHeroesImpl::Measure(*Hero, Meter, true);
		Body->ReceiveEnemyHit(Blow);
		BSPvpHeroesImpl::Measure(*Hero, Meter, false);
		// Jauge de la victime : seulement ce que ses boucliers d'objets ont laissé passer
		if (FBSUltimateGauge* Gauge = Mine->MutableGauge()) { Gauge->Add(BSPvpCombatRules::UltPoints(Meter.Taken(Whole), MaxHealth, Rules.UltShareTaken)); }
		Credit.Struck(Foe->Slot, Before, Mine->GetHealth());
		if (Whole >= Before && Mine->GetHealth() > 0.f && Mine->GetHealth() < Before) { Guard.Spared(Tick, Rules); }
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

bool UBSPvpHeroTag::Finish(int32 BySlot, AActor& By)
{
	AActor* Hero = GetOwner();
	IBSHeroDamageable* Body = Cast<IBSHeroDamageable>(Hero);
	UBSMatchHeroRig* Mine = UBSMatchHeroRig::Of(Hero);
	FBSHeroDuelState State;
	if (Mirror || !Body || !Mine || !CanBeHit() || !Mine->DescribeDuel(By.GetActorLocation(), State) || Guard.Blocks(State, Tick, Rules))
	{
		return false;
	}
	const float Before = Mine->GetHealth();
	FBSEnemyHitPacket Blow;
	Blow.From = By.GetActorLocation();
	Blow.DamageType = FName(TEXT("physique"));
	Blow.Source = &By;
	Blow.Tag = FName(TEXT("coup_de_grace"));
	Blow.bDuel = true;
	Blow.Damage = static_cast<float>(FMath::CeilToInt(Before));
	Blow.DuelBase = Blow.Damage;
	Body->ReceiveEnemyHit(Blow);
	Credit.Struck(BySlot, Before, Mine->GetHealth());
	if (Mine->GetHealth() > 0.f && Mine->GetHealth() < Before) { Guard.Spared(Tick, Rules); }
	return Mine->GetHealth() <= 0.f;
}

bool UBSPvpHeroTag::Break(int32 BySlot, AActor& By, const FVector& From, float SpeedMS, float Damage, TFunctionRef<int32(int32)> Control)
{
	AActor* Hero = GetOwner();
	IBSHeroDamageable* Body = Cast<IBSHeroDamageable>(Hero);
	UBSMatchHeroRig* Mine = UBSMatchHeroRig::Of(Hero);
	FBSHeroDuelState State;
	if (Mirror || !Body || !Mine || !CanBeHit() || !Mine->DescribeDuel(From, State) || Guard.Blocks(State, Tick, Rules)) { return false; }
	BSPvpHeroes::BreakGuard(*Hero);
	const float Push = BSPvpCombatRules::Knockback(SpeedMS, Rules) * 100.f;
	const float Before = Mine->GetHealth();
	// Un héros à son dernier PV garde la vie : l'onde ouvre, elle n'achève pas
	const float Hurt = FMath::Min(FMath::Max(1.f, FMath::FloorToFloat(Damage)), FMath::CeilToFloat(Before) - 1.f);
	const int32 Ticks = Hurt >= 1.f ? Control(State.HurtStaggerTicks) : 0;
	if (Hurt >= 1.f)
	{
		FBSEnemyHitPacket Blow;
		Blow.From = From;
		Blow.DamageType = FName(TEXT("faille"));
		Blow.Source = &By;
		Blow.Tag = FName(TEXT("garde_brisee"));
		Blow.bArea = true;
		Blow.bDuel = true;
		Blow.Damage = Blow.DuelBase = Hurt;
		Blow.DuelStaggerTicks = Ticks;
		Blow.Knockback = Ticks > 0 ? Push : 0.f;
		Body->ReceiveEnemyHit(Blow);
		Credit.Struck(BySlot, Before, Mine->GetHealth());
	}
	if (ACharacter* Walker = Ticks > 0 ? nullptr : Cast<ACharacter>(Hero))
	{
		// Déjà étourdi deux fois : il recule, son geste continue
		Walker->LaunchCharacter((Hero->GetActorLocation() - From).GetSafeNormal2D() * Push, true, false);
	}
	return true;
}

void BSPvpHeroes::BreakGuard(const AActor& Hero)
{
	if (UBSBrecheComponent* K = Hero.FindComponentByClass<UBSBrecheComponent>()) { K->MutableKit().BreakGuard(); }
}

void BSPvpHeroes::Hook(const AActor& Hero, IBSHeroHurtHook& Hook, int32 Order, bool bOn)
{
	const auto Set = [&Hook, Order, bOn](auto& Hurtable)
	{
		if (bOn) { Hurtable.AddHurtHook(&Hook, Order); }
		else { Hurtable.RemoveHurtHook(&Hook); }
	};
	if (UBSSevereKitComponent* K = Hero.FindComponentByClass<UBSSevereKitComponent>()) { Set(K->MutableKit().GetBody()); }
	if (UBSDemain9KitComponent* K = Hero.FindComponentByClass<UBSDemain9KitComponent>()) { Set(K->MutableKit().GetBody()); }
	if (UBSBrecheComponent* K = Hero.FindComponentByClass<UBSBrecheComponent>()) { Set(K->MutableKit().GetBody()); }
	if (UBSHeroCombatComponent* K = Hero.FindComponentByClass<UBSHeroCombatComponent>()) { Set(K->MutableCombat()); }
}

void BSPvpHeroes::SpareSender(ABSEnemyBase& Enemy, EBSPvpTeam Sender)
{
	Enemy.SparesFromBlast = [Sender](const AActor& Actor)
	{
		const UBSPvpHeroTag* Tag = UBSPvpHeroTag::Of(&Actor);
		return Tag && BSDebordementRules::SparedByBlast(true, Sender, Tag->Team);
	};
}

UClass* BSPvpHeroes::ClassFor(const FString& HeroId)
{
	if (HeroId == TEXT("fantassin")) { return ABSPvpFantassin::StaticClass(); }
	if (HeroId == TEXT("severe")) { return ABSPvpSevere::StaticClass(); }
	if (HeroId == TEXT("demain_9")) { return ABSPvpDemain9::StaticClass(); }
	if (HeroId == TEXT("breche")) { return ABSPvpBreche::StaticClass(); }
	return nullptr;
}
