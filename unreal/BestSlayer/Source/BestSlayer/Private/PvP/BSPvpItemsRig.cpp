#include "PvP/BSPvpItemsRig.h"

#include "Bosses/BSBossBase.h"
#include "Combat/BSHeroCombat.h"
#include "Components/CapsuleComponent.h"
#include "Enemies/BSEnemyBase.h"
#include "Engine/World.h"
#include "GameFramework/Character.h"
#include "Hero/Common/BSFlatJsonLoader.h"
#include "Hero/Common/BSHeroDuelState.h"
#include "Hero/Common/BSUltimateGauge.h"
#include "Items/BSHeroItemsComponent.h"
#include "Match/BSMatchHeroRig.h"
#include "Progression/BSProgressionSubsystem.h"
#include "PvP/BSPvpCombatRules.h"
#include "PvP/BSPvpDirector.h"
#include "PvP/BSPvpHeroes.h"
#include "Vfx/BSVfxRecipes.h"
#include "Vfx/BSVfxWorld.h"

namespace BSPvpItemsRigImpl
{
	/** Assez pour vider les PV restants malgré l'armure et la résistance. */
	constexpr float ReapOverkill = 4.f;
	constexpr double Cm = 100.0;
	/** Un état porté se redessine à ce rythme (s) ; chaque dessin vit un peu plus longtemps. */
	constexpr float HeldEveryS = 0.35f;
	constexpr float HeldLifeS = 0.6f;
	/** Durée d'un état sans fin annoncée (s). */
	constexpr float Endless = 1.0e9f;

	FVector FeetOf(const ACharacter& Body) { return Body.GetActorLocation() - FVector(0.0, 0.0, Body.GetCapsuleComponent()->GetScaledCapsuleHalfHeight()); }

	const FBSRunProgression* RunOf(const ABSPvpDirector& Owner)
	{
		const UBSProgressionSubsystem* P = Owner.GetWorld()->GetSubsystem<UBSProgressionSubsystem>();
		return P && P->IsRunning() ? P->GetRun() : nullptr;
	}
}

FBSPvpItemsRig::~FBSPvpItemsRig() = default;

void FBSPvpItemsRig::Open(const FBSPvpItemsConfig& Config) { Items = MakeUnique<FBSPvpItems>(Config, *this); }

void FBSPvpItemsRig::Wire(const FBSPvpFighter& F)
{
	if (!Items || !F.Body.IsValid()) { return; }
	TUniquePtr<FHook> Hook = MakeUnique<FHook>();
	Hook->Items = Items.Get();
	Hook->Slot = F.Slot;
	Hook->Body = F.Body.Get();
	BSPvpHeroes::Hook(*F.Body, *Hook, HookOrder, true);
	Hooks.Add(MoveTemp(Hook));
	FBSFlatJson Sheet;
	TArray<FString> Errors;
	if (BSFlatJsonLoader::LoadDataFile(FString::Printf(TEXT("heroes/%s.json"), *F.HeroId), Sheet, Errors))
	{
		Speeds.Add(F.Slot, Sheet.NumberOr(TEXT("stats.move_speed"), 5.f));
		Dashes.Add(F.Slot, Sheet.NumberOr(TEXT("dash.speed"), 24.f) * Sheet.NumberOr(TEXT("dash.ticks"), 9.f) / 60.f); // sans clé : le dash du Fantassin
	}
}

void FBSPvpItemsRig::Close()
{
	for (const TUniquePtr<FHook>& Hook : Hooks)
	{
		if (Hook->Body.IsValid()) { BSPvpHeroes::Hook(*Hook->Body, *Hook, HookOrder, false); }
	}
	Hooks.Reset();
	Items.Reset();
}

float FBSPvpItemsRig::FHook::ModifyHeroHurt(const FBSHeroHurtView& Hurt)
{
	Received = Hurt.Damage;
	return Items->Absorb(Slot, Hurt.Damage);
}

void FBSPvpItemsRig::FHook::OnHeroHurt(const FBSHeroHurtView& Hurt) { Items->OnHurt(Slot, Received, Hurt.HealthAfter, Hurt.bSoft); }

bool FBSPvpItemsRig::Take(int32 Slot, const FBSItemDef& Item)
{
	if (Item.Special.IsEmpty() || !FBSPvpCards::IsPvpId(Item.Id)) { return false; }
	if (Items) { Items->Take(Slot, Item.Special); }
	Say(EBSPvpEventType::ItemTaken, Slot, Item.Special).Count = FMath::Max(Count(Slot, *Item.Special), 1);
	return true;
}

AActor* FBSPvpItemsRig::Struck(uint64 Target) const
{
	const TWeakObjectPtr<AActor>* Found = Targets.Find(Target);
	return Found ? Found->Get() : nullptr;
}

void FBSPvpItemsRig::NoteHit(int32 Slot, const FBSMatchHit& Hit)
{
	AActor* Target = Hit.Target.Get();
	if (!Items || Hit.bItem || !Target || Hit.Damage <= 0) { return; }
	const uint64 Id = static_cast<uint64>(Target->GetUniqueID());
	EBSPvpPrey Prey = EBSPvpPrey::Monster;
	float Ratio = 1.f;
	if (const ABSEnemyBase* Enemy = Cast<ABSEnemyBase>(Target))
	{
		const FBSPvpMonster* M = Owner->MonsterOf(*Enemy);
		Ratio = Enemy->GetHealth() / FMath::Max(Enemy->GetMaxHealth(), 1.f);
		Prey = Enemy->IsA<ABSBossBase>() || (M && M->bMiniboss) ? EBSPvpPrey::Boss : (Enemy->IsElite() ? EBSPvpPrey::Elite : EBSPvpPrey::Monster);
	}
	else if (const UBSPvpHeroTag* Tag = UBSPvpHeroTag::Of(Target); Tag && Tag->Slot != Slot) { Prey = EBSPvpPrey::Hero; }
	else { return; } // la pierre du Fanal ne nourrit aucun objet
	Targets.Add(Id, Target);
	const FBSPvpFighter* F = Owner->FindFighter(Slot);
	UBSMatchHeroRig* Hero = F ? F->Rig.Get() : nullptr;
	const FBSUltimateGauge* Gauge = Hero ? Hero->MutableGauge() : nullptr;
	const FString Name = Hit.Tag.ToString();
	const bool bUltimate = Name == BSHeroTags::Name(EBSHitTag::BladeUlt) || (Gauge && Gauge->UltimateTags.Contains(Name));
	Items->OnHit(Slot, Id, Prey, Name, bUltimate, static_cast<float>(Hit.Damage), Ratio);
}

TArray<FBSPvpEvent> FBSPvpItemsRig::Step(int32 Tick)
{
	if (Items)
	{
		TArray<FBSPvpItemBody> Bodies;
		for (const FBSPvpFighter& F : Owner->GetFighters())
		{
			const ACharacter* Body = F.Body.Get();
			const UBSMatchHeroRig* Hero = F.Rig.Get();
			FBSHeroDuelState State;
			if (!Body || !Hero || !Hero->DescribeDuel(Body->GetActorLocation(), State)) { continue; }
			FBSPvpItemBody& B = Bodies.AddDefaulted_GetRef();
			B.Slot = F.Slot;
			B.Team = F.Team;
			B.At = Owner->GroundOf(*Body);
			B.FeetM = static_cast<float>(BSPvpItemsRigImpl::FeetOf(*Body).Z / BSPvpItemsRigImpl::Cm);
			B.SpeedMS = static_cast<float>(Body->GetVelocity().Size2D() / BSPvpItemsRigImpl::Cm);
			const float* Speed = Speeds.Find(F.Slot);
			B.BaseSpeedMS = Speed ? *Speed : 5.f;
			const float* Dash = Dashes.Find(F.Slot);
			B.DashM = Dash ? *Dash : 4.f;
			B.bDashing = State.DashAgeTicks >= 0;
			B.bActing = State.bActing;
			B.bAlive = !F.bDown && !Hero->IsDead();
			B.Health = Hero->GetHealth();
			B.MaxHealth = Hero->GetMaxHealth();
		}
		Items->Step(Tick, Bodies);
		Targets.Reset();
	}
	const TArray<int32> Changed = Stale;
	Stale.Reset();
	for (const int32 Slot : Changed)
	{
		const FBSPvpFighter* F = Owner->FindFighter(Slot);
		const UBSProgressionSubsystem* P = Owner->GetWorld()->GetSubsystem<UBSProgressionSubsystem>();
		const FBSHeroStats* Sheet = P ? P->StatsOf(Slot) : nullptr;
		if (Sheet && F && F->Rig.IsValid()) { F->Rig->SyncStats(*Sheet); }
	}
	TArray<FBSPvpEvent> Out = MoveTemp(Said);
	Said.Reset();
	return Out;
}

void FBSPvpItemsRig::NoteKill(int32 Slot, const ABSEnemyBase& Enemy, bool bMiniboss, bool bElite, int32 Wave, EBSPvpTeam Zone)
{
	if (!Items || Slot <= 0) { return; }
	Items->OnKill(Slot, bMiniboss ? EBSPvpPrey::Boss : (bElite ? EBSPvpPrey::Elite : EBSPvpPrey::Monster), Owner->GroundOf(Enemy), Wave, Zone != BSPvpTeams::ForSlot(Slot));
}

void FBSPvpItemsRig::NoteDown(int32 Victim, int32 Slayer)
{
	if (!Items) { return; }
	Items->OnHeroDown(Victim);
	const FBSPvpFighter* F = Owner->FindFighter(Victim);
	if (Slayer > 0 && F && F->Body.IsValid()) { Items->OnKill(Slayer, EBSPvpPrey::Hero, Owner->GroundOf(*F->Body), 0, false); }
}

// --- Effets sur les corps -----------------------------------------------------------------------------------------------

void FBSPvpItemsRig::HealBy(int32 Slot, float Amount)
{
	const FBSPvpFighter* F = Owner->FindFighter(Slot);
	if (F && F->Rig.IsValid()) { F->Rig->Heal(Amount); }
}

void FBSPvpItemsRig::SetBonus(int32 Slot, const FString& Item, const FString& Stat, EBSStatLayer Layer, float Value)
{
	const FBSRunProgression* Run = BSPvpItemsRigImpl::RunOf(*Owner);
	const FBSPlayerProgress* Sheet = Run ? Run->Player(Slot) : nullptr;
	if (!Sheet || !Sheet->Stats) { return; }
	const FString Source = FString(TEXT("pvp:")) + Item;
	Sheet->Stats->RemoveSource(Source);
	Sheet->Stats->AddModifier(Stat, Layer, Value, Source);
	Stale.AddUnique(Slot);
}

void FBSPvpItemsRig::ClearBonus(int32 Slot, const FString& Item)
{
	const FBSRunProgression* Run = BSPvpItemsRigImpl::RunOf(*Owner);
	const FBSPlayerProgress* Sheet = Run ? Run->Player(Slot) : nullptr;
	if (!Sheet || !Sheet->Stats) { return; }
	Sheet->Stats->RemoveSource(FString(TEXT("pvp:")) + Item);
	Stale.AddUnique(Slot);
}

bool FBSPvpItemsRig::Reap(int32 Slot, uint64 Target)
{
	const FBSPvpFighter* F = Owner->FindFighter(Slot);
	ABSEnemyBase* Enemy = Cast<ABSEnemyBase>(Struck(Target));
	if (!F || !F->Body.IsValid() || !Enemy || Enemy->IsDead()) { return false; }
	UBSHeroItemsComponent* Hand = UBSHeroItemsComponent::Ensure(*F->Body, FName(*F->HeroId));
	const FVector From = BSPvpItemsRigImpl::FeetOf(*Enemy) / BSPvpItemsRigImpl::Cm; // sur place : ni mur ni bouclier de face
	if (Hand) { Hand->StrikeOne(*Enemy, Enemy->GetHealth() * BSPvpItemsRigImpl::ReapOverkill, TEXT("coup_de_grace"), From); }
	return Enemy->IsDead();
}

bool FBSPvpItemsRig::ReapHero(int32 Slot, int32 Victim)
{
	const FBSPvpFighter* F = Owner->FindFighter(Slot);
	const FBSPvpFighter* Hurt = Owner->FindFighter(Victim);
	return F && F->Body.IsValid() && Hurt && Hurt->Badge.IsValid() && Hurt->Badge->Finish(Slot, *F->Body);
}

void FBSPvpItemsRig::BounceFrom(int32 Slot, uint64 Target, float RangeM, float Damage)
{
	const FBSPvpFighter* F = Owner->FindFighter(Slot);
	const AActor* First = Struck(Target);
	if (!F || !F->Body.IsValid() || !First) { return; }
	AActor* Next = nullptr;
	const FVector2D From = Owner->GroundOf(*First);
	double Best = static_cast<double>(RangeM);
	const auto Try = [&](AActor* Body)
	{
		const double D = Body && Body != First ? FVector2D::Distance(Owner->GroundOf(*Body), From) : RangeM + 1.0;
		if (D > Best) { return; }
		Best = D;
		Next = Body;
	};
	for (const ABSPvpDirector::FBody& B : Owner->GetBodies())
	{
		if (B.Enemy.IsValid() && !B.Enemy->IsDead()) { Try(B.Enemy.Get()); }
	}
	for (const FBSPvpFighter& Foe : Owner->GetFighters())
	{
		if (Foe.Badge.IsValid() && Foe.Badge->CanBeHitBy(*F->Body)) { Try(Foe.Body.Get()); }
	}
	UBSHeroItemsComponent* Hand = Next ? UBSHeroItemsComponent::Ensure(*F->Body, FName(*F->HeroId)) : nullptr;
	if (!Hand) { return; }
	const ACharacter* Stand = Cast<ACharacter>(First);
	const FVector2D To = Owner->GroundOf(*Next);
	const FVector Feet = Stand ? BSPvpItemsRigImpl::FeetOf(*Stand) : First->GetActorLocation();
	if (Hand->StrikeOne(*Next, Damage, TEXT("pvp_voisine"), Feet / BSPvpItemsRigImpl::Cm) <= 0) { return; }
	FBSPvpEvent& E = Say(EBSPvpEventType::ItemMoment, Slot, TEXT("competence_voisine"));
	E.Text = TEXT("arc");
	E.At = From;
	E.Extra = static_cast<float>(To.X);
	E.Extra2 = static_cast<float>(To.Y);
}

void FBSPvpItemsRig::PushMonsters(int32 Slot, float RadiusM, float SpeedMS)
{
	const FBSPvpFighter* F = Owner->FindFighter(Slot);
	if (!F || !F->Body.IsValid()) { return; }
	const FVector At = F->Body->GetActorLocation();
	for (const ABSPvpDirector::FBody& B : Owner->GetBodies())
	{
		ABSEnemyBase* Enemy = B.Enemy.Get();
		if (!Enemy || Enemy->IsDead() || FVector::Dist2D(Enemy->GetActorLocation(), At) > RadiusM * BSPvpItemsRigImpl::Cm) { continue; }
		Enemy->Shove((Enemy->GetActorLocation() - At).GetSafeNormal2D() * (SpeedMS * (1.f - Enemy->GetKnockbackResist()) * BSPvpItemsRigImpl::Cm));
	}
}

void FBSPvpItemsRig::BreakHero(int32 Slot, int32 By, const FVector2D& From, float SpeedMS, float Damage)
{
	const FBSPvpFighter* F = Owner->FindFighter(Slot);
	const FBSPvpFighter* Foe = Owner->FindFighter(By);
	FBSPvpMatch* Match = Owner->GetMatch();
	if (!F || !F->Badge.IsValid() || !Foe || !Foe->Body.IsValid() || !Match) { return; }
	// La Ténacité compte ce coup comme les autres : deux ondes ne figent pas un héros
	F->Badge->Break(By, *Foe->Body, Owner->FloorAt(From), SpeedMS, Damage, [Match, Slot](int32 Base) { return Match->ControlHero(Slot, Base); });
}

void FBSPvpItemsRig::DropPurse(int32 Slot, int32 Gold, const FVector2D& At)
{
	UBSProgressionSubsystem* P = Owner->GetWorld()->GetSubsystem<UBSProgressionSubsystem>();
	const FBSPvpFighter* F = Owner->FindFighter(Slot);
	if (!P || !P->IsRunning() || !F) { return; }
	const TArray<FBSResourceAmount> Gains = {{TEXT("gold"), Gold}};
	if (F->IsDriven()) { P->GetRun()->Grant(Slot, Gains); }
	else { P->DropLoot(Owner->FloorAt(At), Slot, Gains); }
}

float FBSPvpItemsRig::SlowScale(int32 Slot) const
{
	FBSPvpMatch* Match = Owner->GetMatch();
	return Match ? Match->SlowScale(Slot) : 1.f;
}

FBSPvpEvent& FBSPvpItemsRig::Say(EBSPvpEventType Type, int32 Slot, const FString& Item)
{
	FBSPvpEvent& E = Said.AddDefaulted_GetRef();
	E.Type = Type;
	E.Slot = Slot;
	E.Team = BSPvpTeams::ForSlot(Slot);
	E.Kind = Item;
	return E;
}

void FBSPvpItemsRig::Tell(int32 Slot, const FString& Item, const FString& Moment, int32 Other, float Seconds)
{
	FBSPvpEvent& E = Say(EBSPvpEventType::ItemMoment, Slot, Item);
	E.Text = Moment;
	E.Id = Other;
	E.Amount = Seconds;
}

// --- Ce que tous voient, chez l'hôte comme chez l'invité ------------------------------------------------------------------

void ABSPvpDirector::WearAura(int32 Slot, const FString& Kind, float Seconds, int32 By, const FString& Item)
{
	ItemAuras.RemoveAll([Slot, &Kind](const FItemAura& A) { return A.Slot == Slot && A.Kind == Kind; });
	FItemAura& A = ItemAuras.AddDefaulted_GetRef();
	A.Slot = Slot;
	A.Kind = Kind;
	A.Left = Seconds > 0.f ? Seconds : BSPvpItemsRigImpl::Endless;
	A.By = By;
	A.Item = Item;
}

bool ABSPvpDirector::HasAura(int32 Slot, const TCHAR* Kind) const
{
	return ItemAuras.ContainsByPredicate([Slot, Kind](const FItemAura& A) { return A.Slot == Slot && A.Kind == Kind; });
}

TArray<FBSPvpEvent> ABSPvpDirector::RecallItems() const
{
	TArray<FBSPvpEvent> Out;
	const auto Add = [&Out](EBSPvpEventType Type, int32 Slot, const FString& Item) -> FBSPvpEvent&
	{
		FBSPvpEvent& E = Out.AddDefaulted_GetRef();
		E.Type = Type;
		E.Slot = Slot;
		E.Team = BSPvpTeams::ForSlot(Slot);
		E.Kind = Item;
		E.bOn = true;
		return E;
	};
	for (const FBSPvpFighter& F : Fighters)
	{
		Add(EBSPvpEventType::ItemMoment, F.Slot, FString()).Text = TEXT("fallen"); // d'abord table rase : un état a pu finir pendant la coupure
		TArray<FString> Told;
		for (const FString& Item : DuelItems.OwnedBy(F.Slot))
		{
			if (Told.Contains(Item)) { continue; }
			Told.Add(Item);
			Add(EBSPvpEventType::ItemTaken, F.Slot, Item).Count = DuelItems.Count(F.Slot, *Item);
		}
	}
	for (const FItemAura& A : ItemAuras)
	{
		FBSPvpEvent& E = Add(EBSPvpEventType::ItemMoment, A.By, A.Item);
		E.Id = A.Slot;
		E.Text = A.Kind;
		E.Amount = A.Left < BSPvpItemsRigImpl::Endless * 0.5f ? A.Left : 0.f;
	}
	return Out;
}

void ABSPvpDirector::ShowItem(const FBSPvpEvent& E)
{
	if (E.bOn)
	{
		// Rappel à un joueur qui revient : l'état se montre, sans rejouer le geste qui l'a posé
		if (E.Type != EBSPvpEventType::ItemMoment) { return; }
		if (E.Text == TEXT("fallen")) { ItemAuras.RemoveAll([&E](const FItemAura& A) { return A.Slot == E.Slot; }); }
		else { WearAura(E.Id, E.Text, E.Amount, E.Slot, E.Kind); }
		return;
	}
	const FBSPvpFighter* F = FindFighter(E.Slot);
	ABSVfxWorld* Vfx = ABSVfxWorld::Find(this);
	if (!F || !F->Body.IsValid() || !Vfx) { return; }
	const FLinearColor Color = TeamColor(F->Team);
	const FVector Feet = BSPvpItemsRigImpl::FeetOf(*F->Body);
	const FVector Chest = F->Body->GetActorLocation();
	const auto Draw = [Vfx](const FVector& At, TFunctionRef<void(FBSVfxSim&, const FBSVfxConfig&)> Paint) { Vfx->Play(At, 0.6f, Paint); };
	if (E.Type == EBSPvpEventType::ItemTaken)
	{
		Draw(Chest, [&](FBSVfxSim& Sim, const FBSVfxConfig& Cfg) { BSVfxRecipes::ItemStar(Sim, Cfg, Chest, 90.f, Color, 0.6f); });
		return;
	}
	const FString& Moment = E.Text;
	const FBSPvpFighter* Other = FindFighter(E.Id);
	const FVector Theirs = Other && Other->Body.IsValid() ? BSPvpItemsRigImpl::FeetOf(*Other->Body) : Feet;
	const bool bWorn = Moment == TEXT("shield") || Moment == TEXT("bark") || Moment == TEXT("hooves");
	if (Moment == TEXT("fallen")) { ItemAuras.RemoveAll([&E](const FItemAura& A) { return A.Slot == E.Slot; }); return; }
	if (bWorn || Moment == TEXT("broken") || Moment == TEXT("spent"))
	{
		// Un bouclier cassé peut venir de deux cartes : son état est le même pour qui regarde
		const FString Key = bWorn ? Moment : FString(E.Kind == TEXT("ecorce_vive") ? TEXT("bark") : (E.Kind == TEXT("sabots_foudre") ? TEXT("hooves") : TEXT("shield")));
		const bool bWas = ItemAuras.RemoveAll([&E, &Key](const FItemAura& A) { return A.Slot == E.Slot && A.Kind == Key; }) > 0;
		if (bWorn)
		{
			WearAura(E.Slot, Key, E.Amount, E.Slot, E.Kind);
			if (Moment == TEXT("shield")) { SoundAt(TEXT("shield_block"), Chest); }
			else { Draw(Feet, [&](FBSVfxSim& Sim, const FBSVfxConfig& Cfg) { BSVfxRecipes::ItemReady(Sim, Cfg, Feet, Color); }); }
		}
		else if (bWas && Moment == TEXT("broken"))
		{
			Draw(Feet, [&](FBSVfxSim& Sim, const FBSVfxConfig& Cfg) { BSVfxRecipes::ItemBroken(Sim, Cfg, Feet, Color); });
			if (Key != TEXT("hooves")) { SoundAt(TEXT("wall_slam"), Chest); }
		}
	}
	else if (Moment == TEXT("wave"))
	{
		// Amount : rayon de l'onde (m), exactement la zone qui repousse
		Draw(Feet, [&](FBSVfxSim& Sim, const FBSVfxConfig& Cfg) { BSVfxRecipes::ItemRampart(Sim, Cfg, Feet, E.Amount * 100.f, Color); });
		SoundAt(TEXT("bulwark_pulse"), Chest);
	}
	else if (Moment == TEXT("slow") || Moment == TEXT("cut"))
	{
		// Chez l'invité, son propre kit ne sait pas encore que l'hôte a coupé sa garde
		if (Moment == TEXT("cut") && !DuelItems.IsOpen() && E.Id == LocalSlot && Other && Other->Body.IsValid()) { BSPvpHeroes::BreakGuard(*Other->Body); }
		WearAura(E.Id, Moment, E.Amount, E.Slot, E.Kind);
	}
	else if (Moment == TEXT("reap"))
	{
		const FVector Mark = (Other ? Theirs : Feet) + FVector(0.0, 0.0, 90.0);
		if (Other) { Draw(Mark, [&](FBSVfxSim& Sim, const FBSVfxConfig& Cfg) { BSVfxRecipes::ItemCross(Sim, Cfg, Mark, 130.f, Color); }); }
		SoundAt(TEXT("crit"), Mark);
	}
	else if (Moment == TEXT("arc"))
	{
		const FVector From = FloorAt(E.At) + FVector(0.0, 0.0, 90.0);
		const FVector To = FloorAt(FVector2D(E.Extra, E.Extra2)) + FVector(0.0, 0.0, 90.0);
		Draw(From, [&](FBSVfxSim& Sim, const FBSVfxConfig& Cfg) { BSVfxRecipes::ItemDart(Sim, Cfg, From, To, 12.f, Color); });
	}
	else if (Moment == TEXT("heal")) { Draw(Feet, [&](FBSVfxSim& Sim, const FBSVfxConfig& Cfg) { BSVfxRecipes::ItemPulse(Sim, Cfg, Feet, Color); }); }
	else if (Moment == TEXT("haste") || Moment == TEXT("bet")) { Draw(Feet, [&](FBSVfxSim& Sim, const FBSVfxConfig& Cfg) { BSVfxRecipes::ItemReady(Sim, Cfg, Feet, Color); }); }
}

void ABSPvpDirector::StepItemAuras(float Dt)
{
	using namespace BSPvpItemsRigImpl;
	for (FItemAura& A : ItemAuras) { A.Left -= Dt; }
	ItemAuras.RemoveAll([](const FItemAura& A) { return A.Left <= 0.f; });
	AuraTime += Dt;
	if (AuraTime < AuraNext || ItemAuras.Num() == 0) { return; }
	AuraNext = AuraTime + HeldEveryS;
	ABSVfxWorld* Vfx = ABSVfxWorld::Find(this);
	for (const FItemAura& A : ItemAuras)
	{
		const FBSPvpFighter* F = FindFighter(A.Slot);
		if (!Vfx || !F || F->bDown || !F->Body.IsValid()) { continue; }
		const FVector Feet = FeetOf(*F->Body);
		const FLinearColor Color = TeamColor(BSPvpTeams::ForSlot(A.By > 0 ? A.By : A.Slot)); // la couleur de qui l'a fait
		const float Phase = static_cast<float>(FMath::Fmod(static_cast<double>(AuraTime), 1000.0));
		Vfx->Play(Feet, HeldLifeS, [&](FBSVfxSim& Sim, const FBSVfxConfig& Cfg)
		{
			if (A.Kind == TEXT("shield")) { BSVfxRecipes::ItemHeldShield(Sim, Cfg, Feet, Phase, Color); }
			else if (A.Kind == TEXT("bark")) { BSVfxRecipes::ItemHeldBark(Sim, Cfg, Feet, Color); }
			else if (A.Kind == TEXT("hooves")) { BSVfxRecipes::ItemHeldCharges(Sim, Cfg, Feet, Phase, 2, Color); }
			else if (A.Kind == TEXT("slow")) { BSVfxRecipes::ItemHeldHeavy(Sim, Cfg, Feet, Phase, Color); }
			else if (A.Kind == TEXT("cut")) { BSVfxRecipes::ItemHeldCracked(Sim, Cfg, Feet, Color); }
		}, A.Slot == LocalSlot ? 1 : 3);
	}
}
