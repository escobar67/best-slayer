#include "Items/BSHeroItemsComponent.h"

#include "Audio/BSAudioSubsystem.h"
#include "BestSlayer.h"
#include "Bosses/BSBossBase.h"
#include "Combat/BSHeroCombatComponent.h"
#include "Combat/BSHitGeometry.h"
#include "Combat/BSHittable.h"
#include "Components/CapsuleComponent.h"
#include "Enemies/BSEnemyBase.h"
#include "Engine/OverlapResult.h"
#include "Engine/World.h"
#include "GameFramework/Pawn.h"
#include "EngineUtils.h"
#include "GameFramework/Character.h"
#include "Hero/Breche/BSBrecheComponent.h"
#include "Hero/Common/BSFlatJsonLoader.h"
#include "Hero/Common/BSKitHitPacket.h"
#include "Hero/Demain9/BSDemain9KitComponent.h"
#include "Hero/Severe/BSSevereKitComponent.h"
#include "Items/BSItemCueFx.h"
#include "Match/BSBuildFormComponent.h"
#include "Match/BSMatchDirector.h"
#include "Match/BSMatchHeroRig.h"
#include "Vfx/BSVfxRecipes.h"
#include "Vfx/BSVfxWorld.h"

namespace BSHeroItemsDetail
{
	constexpr double ItemsCm = 100.0;
	/** Mêmes bandes que `hit_query.gd` : boîte de −0,4 à 2,2 m, disque de 2,4 m de haut. */
	constexpr float BandMinZ = -0.4f;
	constexpr float BandMaxZ = 2.2f;
	constexpr float DiscHeight = 2.4f;
	constexpr float GatherMargin = 2.f;
	constexpr double WallGap = 0.08;
	/** Le finisher souffle devant le héros (m, `hero_attack.gd > trigger_ranged_finisher`, `deal_hits`). */
	constexpr double FinisherAhead = 1.5;

	/** Pieds, rayon et hauteur d'une cible (m) : sa capsule, sinon ses bornes. */
	void ItemTargetShape(const AActor& Struck, FVector& OutFeet, float& OutRadius, float& OutHeight)
	{
		const ACharacter* Walker = Cast<ACharacter>(&Struck);
		if (const UCapsuleComponent* Capsule = Walker ? Walker->GetCapsuleComponent() : nullptr)
		{
			const double Half = Capsule->GetScaledCapsuleHalfHeight();
			OutFeet = (Struck.GetActorLocation() - FVector(0.0, 0.0, Half)) / ItemsCm;
			OutRadius = Capsule->GetScaledCapsuleRadius() / static_cast<float>(ItemsCm);
			OutHeight = static_cast<float>(2.0 * Half / ItemsCm);
			return;
		}
		FVector Origin;
		FVector Extent;
		Struck.GetActorBounds(true, Origin, Extent);
		OutFeet = (Origin - FVector(0.0, 0.0, Extent.Z)) / ItemsCm;
		OutRadius = static_cast<float>(FMath::Max(Extent.X, Extent.Y) / ItemsCm);
		OutHeight = static_cast<float>(2.0 * Extent.Z / ItemsCm);
	}

	bool IsStanding(const AActor* Struck)
	{
		if (const ABSEnemyBase* Enemy = Cast<ABSEnemyBase>(Struck)) { return !Enemy->IsDead(); }
		if (const ABSBossBase* Boss = Cast<ABSBossBase>(Struck)) { return !Boss->IsDead(); }
		const IBSHittable* Hittable = Cast<IBSHittable>(Struck);
		return Hittable && Hittable->CanReceiveHeroHit();
	}
}

float FBSDeferredItemHurtHook::ModifyHeroHurt(const FBSHeroHurtView& Hurt)
{
	++*Depth;
	const float Left = FBSItemHurtHook::ModifyHeroHurt(Hurt);
	--*Depth;
	return Left;
}

bool FBSDeferredItemHurtHook::PreventHeroDeath(const FBSHeroHurtView& Hurt)
{
	++*Depth;
	const bool bSaved = FBSItemHurtHook::PreventHeroDeath(Hurt);
	--*Depth;
	return bSaved;
}

void FBSDeferredItemHurtHook::OnHeroHurt(const FBSHeroHurtView& Hurt)
{
	++*Depth;
	FBSItemHurtHook::OnHeroHurt(Hurt);
	--*Depth;
}

UBSHeroItemsComponent::UBSHeroItemsComponent()
{
	PrimaryComponentTick.bCanEverTick = true;
}

UBSHeroItemsComponent* UBSHeroItemsComponent::Ensure(ACharacter& Hero, FName InHeroId)
{
	if (UBSHeroItemsComponent* Found = Hero.FindComponentByClass<UBSHeroItemsComponent>())
	{
		return Found->IsReady() ? Found : nullptr;
	}
	UBSHeroItemsComponent* Made = NewObject<UBSHeroItemsComponent>(&Hero, TEXT("HeroItems"));
	Made->RegisterComponent();
	return Made->Setup(Hero, InHeroId) ? Made : nullptr;
}

bool UBSHeroItemsComponent::LoadData(TArray<FString>& OutErrors)
{
	FBSFlatJson Loot;
	FBSFlatJson Forge;
	FBSFlatJson StatsJson;
	FBSFlatJson EnemiesJson;
	FBSFlatJson Controller;
	bool bOk = BSFlatJsonLoader::LoadDataFile(TEXT("loot_items.json"), Loot, OutErrors);
	bOk &= BSFlatJsonLoader::LoadDataFile(TEXT("forge.json"), Forge, OutErrors);
	bOk &= BSFlatJsonLoader::LoadDataFile(TEXT("stats.json"), StatsJson, OutErrors);
	bOk &= BSFlatJsonLoader::LoadDataFile(TEXT("enemies.json"), EnemiesJson, OutErrors);
	bOk &= BSFlatJsonLoader::LoadDataFile(TEXT("hero_controller.json"), Controller, OutErrors);
	if (!bOk || !Data.Load(Loot, Forge, StatsJson, OutErrors))
	{
		return false;
	}
	const FBSFlatReader S(StatsJson, TEXT("stats.json"), OutErrors);
	ChainFree = S.Num(TEXT("damage_chain.free_until"));
	ChainSoftCap = S.Num(TEXT("damage_chain.soft_cap"));
	const FBSFlatReader C(Controller, TEXT("hero_controller.json"), OutErrors);
	DashExtraS = C.Opt(TEXT("dash.cooldown_min_extra_seconds"), 0.25f);
	const FBSFlatReader E(EnemiesJson, TEXT("enemies.json"), OutErrors);
	Cover.bEnabled = E.OptBool(TEXT("ai.area_cover.enabled"), true);
	Cover.OriginLift = E.Opt(TEXT("ai.area_cover.origin_lift_m"), 0.6f);
	Cover.TargetLift = E.Opt(TEXT("ai.area_cover.target_lift_m"), 0.9f);
	Cover.BossTargetLift = E.Opt(TEXT("ai.area_cover.boss_target_lift_m"), 2.f);
	Cover.MinDistance = E.Opt(TEXT("ai.area_cover.min_distance_m"), 0.5f);
	Cover.ExemptTags = EnemiesJson.Texts(TEXT("ai.area_cover.exempt_tags"));
	return OutErrors.IsEmpty();
}

bool UBSHeroItemsComponent::Setup(ACharacter& Hero, FName InHeroId)
{
	Body = &Hero;
	HeroId = InHeroId;
	Severe = Hero.FindComponentByClass<UBSSevereKitComponent>();
	Demain9 = Hero.FindComponentByClass<UBSDemain9KitComponent>();
	Breche = Hero.FindComponentByClass<UBSBrecheComponent>();
	Fantassin = Hero.FindComponentByClass<UBSHeroCombatComponent>();
	TArray<FString> Errors;
	const bool bLoaded = LoadData(Errors);
	for (const FString& Error : Errors) { UE_LOG(LogBestSlayer, Error, TEXT("Effets d'objets : %s"), *Error); }
	if (!bLoaded)
	{
		return false;
	}
	Effects = MakeUnique<FBSItemEffects>(*this, Data.Effects, Specials);
	Feed = MakeUnique<FBSItemFeed>(*Effects, FBSItemFeedRules::ForHero(HeroId.ToString()));
	Hook = MakeUnique<FBSDeferredItemHurtHook>(*Effects, HurtDepth);
	Bind();
	SetHook(true);
	return true;
}

void UBSHeroItemsComponent::Bind()
{
	if (UBSSevereKitComponent* K = Severe.Get())
	{
		K->OnRosterHitBP.AddUniqueDynamic(this, &UBSHeroItemsComponent::HandleSevereHit);
		K->OnSevereEventBP.AddUniqueDynamic(this, &UBSHeroItemsComponent::HandleSevereEvent);
		AddTickPrerequisiteComponent(K);
	}
	if (UBSDemain9KitComponent* K = Demain9.Get())
	{
		K->OnDemain9HitBP.AddUniqueDynamic(this, &UBSHeroItemsComponent::HandleDemain9Hit);
		K->OnDemain9EventBP.AddUniqueDynamic(this, &UBSHeroItemsComponent::HandleDemain9Event);
		AddTickPrerequisiteComponent(K);
	}
	if (UBSBrecheComponent* K = Breche.Get())
	{
		K->OnHitLanded.AddUObject(this, &UBSHeroItemsComponent::HandleBrecheHit);
		K->OnBrecheEvent.AddUObject(this, &UBSHeroItemsComponent::HandleBrecheEvent);
		AddTickPrerequisiteComponent(K);
	}
	if (UBSHeroCombatComponent* K = Fantassin.Get())
	{
		K->OnHitLanded.AddUObject(this, &UBSHeroItemsComponent::HandleFantassinHit);
		K->OnCombatEvent.AddUObject(this, &UBSHeroItemsComponent::HandleFantassinEvent);
		AddTickPrerequisiteComponent(K);
	}
}

void UBSHeroItemsComponent::Unbind()
{
	if (UBSSevereKitComponent* K = Severe.Get())
	{
		K->OnRosterHitBP.RemoveDynamic(this, &UBSHeroItemsComponent::HandleSevereHit);
		K->OnSevereEventBP.RemoveDynamic(this, &UBSHeroItemsComponent::HandleSevereEvent);
	}
	if (UBSDemain9KitComponent* K = Demain9.Get())
	{
		K->OnDemain9HitBP.RemoveDynamic(this, &UBSHeroItemsComponent::HandleDemain9Hit);
		K->OnDemain9EventBP.RemoveDynamic(this, &UBSHeroItemsComponent::HandleDemain9Event);
	}
	if (UBSBrecheComponent* K = Breche.Get())
	{
		K->OnHitLanded.RemoveAll(this);
		K->OnBrecheEvent.RemoveAll(this);
	}
	if (UBSHeroCombatComponent* K = Fantassin.Get())
	{
		K->OnHitLanded.RemoveAll(this);
		K->OnCombatEvent.RemoveAll(this);
	}
}

void UBSHeroItemsComponent::SetHook(bool bOn)
{
	IBSHeroHurtHook* H = Hook.Get();
	if (!H)
	{
		return;
	}
	const auto Set = [H, bOn](auto& Hurtable)
	{
		if (bOn) { Hurtable.AddHurtHook(H, 0); }
		else { Hurtable.RemoveHurtHook(H); }
	};
	if (UBSSevereKitComponent* K = Severe.Get()) { Set(K->MutableKit().GetBody()); }
	if (UBSDemain9KitComponent* K = Demain9.Get()) { Set(K->MutableKit().GetBody()); }
	if (UBSBrecheComponent* K = Breche.Get()) { Set(K->MutableKit().GetBody()); }
	if (UBSHeroCombatComponent* K = Fantassin.Get()) { Set(K->MutableCombat()); }
}

void UBSHeroItemsComponent::EndPlay(const EEndPlayReason::Type EndPlayReason)
{
	SetHook(false);
	Unbind();
	Super::EndPlay(EndPlayReason);
}

void UBSHeroItemsComponent::RestoreBreath(int32 KillsLeft, int32 DebtsUsed)
{
	if (!Effects.IsValid())
	{
		return;
	}
	FBSItemEffectsState Kept = Effects->SaveState();
	Kept.BreathKillsLeft = FMath::Max(KillsLeft, 0);
	Kept.DebtsUsed = FMath::Max(DebtsUsed, 0);
	Effects->LoadState(Kept);
}

void UBSHeroItemsComponent::SetDuelBreath(bool bAllowed, float RechargeS)
{
	if (Effects.IsValid()) { Effects->SetDuelBreath(bAllowed, FMath::RoundToInt(RechargeS * 60.f)); }
}

void UBSHeroItemsComponent::FollowToldDeaths()
{
	if (Hook.IsValid()) { Hook->bToldDeaths = true; }
}

void UBSHeroItemsComponent::Breathe()
{
	if (IsReady() && HeroHealth() > 0.f) { Effects->Breathe(); }
}

void UBSHeroItemsComponent::HearKill(AActor& Victim, bool bByItem)
{
	if (!IsReady()) { return; }
	const uint64 Key = static_cast<uint64>(Victim.GetUniqueID());
	Known.Add(Key, &Victim);
	FVector Feet;
	float Radius = 0.f;
	float Height = 0.f;
	BSHeroItemsDetail::ItemTargetShape(Victim, Feet, Radius, Height);
	// Le réseau ne dit pas quel effet a tué : aucun n'en entraîne un autre
	Feed->NoteKill(Key, Feet, bByItem ? FString(TEXT("kill_burst")) : FString());
}

void UBSHeroItemsComponent::AddSpecial(const FString& Special)
{
	if (!Special.IsEmpty()) { Specials.Add(Special); }
}

// --- Tick -----------------------------------------------------------------------------------------------------------------

FBSItemFeedFrame UBSHeroItemsComponent::ReadFrame() const
{
	FBSItemFeedFrame F;
	F.Feet = HeroFeet();
	F.AttackDir = HeroAttackDir();
	F.bDead = HeroHealth() <= 0.f;
	if (const UBSSevereKitComponent* K = Severe.Get())
	{
		F.bDashing = K->GetKit().GetBody().IsDashing();
		F.bLunging = K->GetKit().IsLunging();
		F.SkillLeft = K->GetKit().GetBody().SkillCooldownLeft();
	}
	else if (const UBSDemain9KitComponent* D = Demain9.Get())
	{
		F.bDashing = D->GetKit().GetBody().IsDashing();
		F.bLunging = D->GetKit().IsLunging();
		F.SkillLeft = D->GetKit().GetBody().SkillCooldownLeft();
	}
	else if (const UBSBrecheComponent* B = Breche.Get())
	{
		F.bDashing = B->GetKit().GetBody().IsDashing();
		F.SkillLeft = B->GetKit().GetBody().SkillCooldownLeft();
	}
	else if (const UBSHeroCombatComponent* H = Fantassin.Get())
	{
		F.bDashing = H->GetCombat().IsDashing();
		F.bLunging = H->GetCombat().IsLunging();
		F.SkillLeft = H->GetKit().CooldownLeft();
	}
	return F;
}

void UBSHeroItemsComponent::TickComponent(float DeltaTime, ELevelTick TickType, FActorComponentTickFunction* ThisTickFunction)
{
	Super::TickComponent(DeltaTime, TickType, ThisTickFunction);
	if (!IsReady() || !Body.IsValid())
	{
		return;
	}
	Clock += static_cast<double>(DeltaTime) * 60.0;
	const FBSItemFeedFrame Frame = ReadFrame();
	if (Frame.bDashing && !bWasDashing) { DashStartTick = ItemTick(); }
	bWasDashing = Frame.bDashing;
	// Ripostes d'objets nées d'un coup reçu depuis la dernière image
	const TArray<FLateHit> Late = LateHits;
	LateHits.Reset();
	for (const FLateHit& L : Late) { ApplyHit(L.Id, L.Hit); }
	Feed->Advance(Frame);
	ShowHeldEffects();
}

// --- Le kit parle --------------------------------------------------------------------------------------------------------

void UBSHeroItemsComponent::NoteHit(AActor* Struck, const FString& Tag, int32 Final, bool bKilled, int32 Blow)
{
	if (!Struck || !IsReady())
	{
		return;
	}
	const uint64 Key = static_cast<uint64>(Struck->GetUniqueID());
	Known.Add(Key, Struck);
	FVector Feet;
	float Radius = 0.f;
	float Height = 0.f;
	BSHeroItemsDetail::ItemTargetShape(*Struck, Feet, Radius, Height);
	Feed->NoteHit(Key, Feet, Tag, Final, bKilled, Blow);
}

void UBSHeroItemsComponent::NoteFinisherAhead(bool bAddToHits)
{
	if (IsReady()) { Feed->NoteFinisher(HeroFeet() + HeroAttackDir() * BSHeroItemsDetail::FinisherAhead, bAddToHits); }
}

void UBSHeroItemsComponent::HandleSevereHit(const FBSRosterHitInfo& Hit)
{
	NoteHit(Hit.Target, Hit.Tag.ToString(), Hit.FinalDamage, Hit.bKilled, Hit.Blow);
}

void UBSHeroItemsComponent::HandleSevereEvent(const FBSSevereEventInfo& Info)
{
	if (Info.Kind != EBSSevereEventKind::CrescentSplit || !IsReady())
	{
		return;
	}
	// Au sol, sous les croissants qui s'écartent (`roster_kit.gd > _crescent_split`)
	const FVector At = Info.Location / BSHeroItemsDetail::ItemsCm;
	const FVector Ground = ClipPath(At, At - FVector(0.0, 0.0, 6.0));
	Feed->NoteFinisher(Ground, false);
}

void UBSHeroItemsComponent::HandleDemain9Hit(const FBSDemain9HitInfo& Hit)
{
	NoteHit(Hit.Target, Hit.Tag.ToString(), Hit.FinalDamage, Hit.bKilled, Hit.Blow);
}

void UBSHeroItemsComponent::HandleDemain9Event(const FBSDemain9EventInfo& Info)
{
	if (!IsReady())
	{
		return;
	}
	if (Info.Kind == EBSDemain9EventKind::SwingActive && Info.bFinisher && Info.IsFirstActive() && !Info.bDisc) { NoteFinisherAhead(true); }
	else if (Info.Kind == EBSDemain9EventKind::Return) { Feed->NoteSkillRecast(); }
}

void UBSHeroItemsComponent::HandleBrecheHit(const FBSBrecheHitInfo& Hit)
{
	NoteHit(Hit.Target, Hit.Tag.ToString(), Hit.FinalDamage, Hit.bKilled, Hit.Blow);
}

void UBSHeroItemsComponent::HandleBrecheEvent(const FBSBrecheEventInfo& Info)
{
	if (Info.Kind == EBSBrecheEventKind::SwingStart)
	{
		bRempartFinisher = Info.Step == 2;
	}
	else if (Info.Kind == EBSBrecheEventKind::SkillThrow && Info.Step == 0)
	{
		if (IsReady()) { Feed->NoteSkillRecast(); } // relancé à la main : compte comme une compétence (`hero_skill.gd`), pas en fin de garde
	}
	else if (Info.Kind == EBSBrecheEventKind::AttackCancelled)
	{
		bRempartFinisher = false;
	}
	else if (Info.Kind == EBSBrecheEventKind::RempartLaunch && bRempartFinisher && !Info.bFlag)
	{
		bRempartFinisher = false; // deux remparts, une seule explosion
		NoteFinisherAhead(false);
	}
}

void UBSHeroItemsComponent::HandleFantassinHit(AActor* Struck, const FBSHitPacket& Packet, int32 FinalDamage)
{
	NoteHit(Struck, BSHeroTags::Name(Packet.Tag), FinalDamage, !BSHeroItemsDetail::IsStanding(Struck), Packet.Blow);
}

void UBSHeroItemsComponent::HandleFantassinEvent(const FBSCombatEventData& Event)
{
	if (Event.Type == EBSCombatEvent::SwingActive && Event.bFinisher && Event.IsFirstActive() && (Event.bMoulinet || !Event.bDisc)) { NoteFinisherAhead(true); }
}

// --- Le héros (IBSItemEffectHost) ----------------------------------------------------------------------------------------

FVector UBSHeroItemsComponent::HeroFeet() const
{
	const ACharacter* Hero = Body.Get();
	if (!Hero)
	{
		return FVector::ZeroVector;
	}
	return (Hero->GetActorLocation() - FVector(0.0, 0.0, Hero->GetCapsuleComponent()->GetScaledCapsuleHalfHeight())) / BSHeroItemsDetail::ItemsCm;
}

FVector UBSHeroItemsComponent::HeroAttackDir() const
{
	FVector D = FVector::ZeroVector;
	if (const UBSSevereKitComponent* S = Severe.Get()) { D = S->GetKit().AttackDir(); }
	else if (const UBSDemain9KitComponent* N = Demain9.Get()) { D = N->GetKit().AttackDir(); }
	else if (const UBSBrecheComponent* B = Breche.Get()) { D = B->GetKit().AttackDir(); }
	else if (const UBSHeroCombatComponent* F = Fantassin.Get()) { D = F->GetCombat().AttackDir(); }
	D = D.GetSafeNormal2D();
	const ACharacter* Hero = Body.Get();
	return D.IsNearlyZero() && Hero ? Hero->GetActorForwardVector().GetSafeNormal2D() : D;
}

FVector UBSHeroItemsComponent::HeroAimDir() const
{
	bool bAttacking = false;
	if (const UBSSevereKitComponent* S = Severe.Get()) { bAttacking = S->IsAttacking() || S->IsLunging(); }
	else if (const UBSDemain9KitComponent* N = Demain9.Get()) { bAttacking = N->IsAttacking() || N->IsLunging(); }
	else if (const UBSBrecheComponent* B = Breche.Get()) { bAttacking = B->IsAttacking(); }
	else if (const UBSHeroCombatComponent* F = Fantassin.Get()) { bAttacking = F->IsAttacking() || F->IsLunging(); }
	const ACharacter* Hero = Body.Get();
	return bAttacking || !Hero ? HeroAttackDir() : Hero->GetActorForwardVector().GetSafeNormal2D();
}

float UBSHeroItemsComponent::HeroHealth() const
{
	if (const UBSSevereKitComponent* S = Severe.Get()) { return S->GetKit().GetBody().GetHealth(); }
	if (const UBSDemain9KitComponent* N = Demain9.Get()) { return N->GetKit().GetBody().GetHealth(); }
	if (const UBSBrecheComponent* B = Breche.Get()) { return B->GetKit().GetBody().GetHealth(); }
	const UBSHeroCombatComponent* F = Fantassin.Get();
	return F ? F->GetCombat().GetHealth() : 0.f;
}

float UBSHeroItemsComponent::HeroMaxHealth() const
{
	if (const UBSSevereKitComponent* S = Severe.Get()) { return S->GetKit().GetBody().GetMaxHealth(); }
	if (const UBSDemain9KitComponent* N = Demain9.Get()) { return N->GetKit().GetBody().GetMaxHealth(); }
	if (const UBSBrecheComponent* B = Breche.Get()) { return B->GetKit().GetBody().GetMaxHealth(); }
	const UBSHeroCombatComponent* F = Fantassin.Get();
	return F ? F->GetCombat().GetMaxHealth() : 0.f;
}

float UBSHeroItemsComponent::HeroArmor() const
{
	if (const UBSSevereKitComponent* S = Severe.Get()) { return S->GetKit().GetBody().GetArmor(); }
	if (const UBSDemain9KitComponent* N = Demain9.Get()) { return N->GetKit().GetBody().GetArmor(); }
	if (const UBSBrecheComponent* B = Breche.Get()) { return B->GetKit().GetBody().GetArmor(); }
	const UBSHeroCombatComponent* F = Fantassin.Get();
	return F ? F->GetCombat().GetConfig().Armor : 0.f;
}

int32 UBSHeroItemsComponent::ItemWave() const
{
	if (!Match.IsValid() && GetWorld())
	{
		for (TActorIterator<ABSMatchDirector> It(GetWorld()); It; ++It) { Match = *It; break; }
	}
	const ABSMatchDirector* D = Match.Get();
	return D && D->IsRunning() ? D->GetRun().GetFlow().GetWave() : 0;
}

float UBSHeroItemsComponent::DamageStat() const
{
	// Sans le bonus d'esquive lue : il paie le prochain coup du joueur, pas ceux de ses objets
	if (const UBSSevereKitComponent* S = Severe.Get()) { return S->GetKit().DamageStat() / S->GetKit().GetBody().EmpoweredDamageFactor(); }
	if (const UBSDemain9KitComponent* N = Demain9.Get()) { return N->GetKit().Stats.GetOr(TEXT("damage_mult"), 1.f); }
	if (const UBSBrecheComponent* K = Breche.Get()) { return K->GetKit().DamageStat() / K->GetKit().GetBody().EmpoweredDamageFactor(); }
	const UBSHeroCombatComponent* F = Fantassin.Get();
	return F ? F->GetCombat().GetConfig().DamageMult : 1.f;
}

float UBSHeroItemsComponent::HealHero(float Amount)
{
	if (UBSSevereKitComponent* S = Severe.Get()) { return S->MutableKit().GetBody().Heal(Amount); }
	if (UBSDemain9KitComponent* N = Demain9.Get()) { return N->MutableKit().GetBody().Heal(Amount); }
	if (UBSBrecheComponent* B = Breche.Get()) { return B->MutableKit().GetBody().Heal(Amount); }
	UBSHeroCombatComponent* F = Fantassin.Get();
	return F ? F->MutableCombat().Heal(Amount) : 0.f;
}

void UBSHeroItemsComponent::SurviveAtOneHealth(float InvulnSeconds)
{
	if (UBSSevereKitComponent* S = Severe.Get()) { S->MutableKit().GetBody().SurviveLethalHit(1.f, InvulnSeconds); }
	else if (UBSDemain9KitComponent* N = Demain9.Get()) { N->MutableKit().GetBody().SurviveLethalHit(1.f, InvulnSeconds); }
	else if (UBSBrecheComponent* B = Breche.Get()) { B->MutableKit().GetBody().SurviveLethalHit(1.f, InvulnSeconds); }
	else if (UBSHeroCombatComponent* F = Fantassin.Get()) { F->MutableCombat().SurviveLethalHit(1.f, InvulnSeconds); }
}

void UBSHeroItemsComponent::CutSkillCooldown(float Seconds)
{
	if (UBSSevereKitComponent* S = Severe.Get()) { S->MutableKit().GetBody().CutSkillCooldown(Seconds, S->GetKit().GetConfig().CooldownCutFloor); }
	else if (UBSDemain9KitComponent* N = Demain9.Get()) { N->MutableKit().GetBody().CutSkillCooldown(Seconds, N->GetKit().GetConfig().CooldownCutFloor); }
	else if (UBSBrecheComponent* B = Breche.Get()) { B->MutableKit().GetBody().CutSkillCooldown(Seconds); }
	else if (UBSHeroCombatComponent* F = Fantassin.Get()) { F->MutableKit().CutCooldown(Seconds); }
}

FBSDashModel* UBSHeroItemsComponent::DashOfHero() const
{
	if (UBSSevereKitComponent* S = Severe.Get()) { return &S->MutableKit().GetBody().GetDash(); }
	if (UBSDemain9KitComponent* N = Demain9.Get()) { return &N->MutableKit().GetBody().GetDash(); }
	if (UBSBrecheComponent* B = Breche.Get()) { return &B->MutableKit().GetBody().GetDash(); }
	UBSHeroCombatComponent* F = Fantassin.Get();
	return F ? &F->MutableCombat().GetDash() : nullptr;
}

void UBSHeroItemsComponent::CutDashCooldown(float Seconds)
{
	if (FBSDashModel* Dash = DashOfHero())
	{
		Dash->CooldownTicksLeft = BSItemFeedRules::DashTicksAfterCut(Dash->CooldownTicksLeft, Seconds, Dash->DurationTicks, DashExtraS,
			ItemTick() - DashStartTick);
	}
}

void UBSHeroItemsComponent::ResetDashCooldown()
{
	// Rendu entier, mais jamais avant la fin du dash en cours : le plancher des coupes vaut aussi pour lui
	if (const FBSDashModel* Dash = DashOfHero()) { CutDashCooldown(static_cast<float>(Dash->CooldownTicksLeft) / 60.f); }
}

void UBSHeroItemsComponent::ShowItemCue(const FBSItemCue& Cue)
{
	const FBSItemCueGate::FAnswer Shown = CueGate.Ask(Cue, Clock / 60.0);
	const FVector At = Cue.From * BSHeroItemsDetail::ItemsCm;
	ABSVfxWorld* Vfx = ABSVfxWorld::FindFor(*GetOwner()); // un allié a les siens, en retrait
	const UWorld* World = GetWorld();
	if (Shown.bSound && World)
	{
		const FString Sound = Cue.Sound.IsEmpty() && Vfx ? BSItemCueFx::SoundOf(Vfx->GetConfig(), Cue) : Cue.Sound;
		UBSAudioSubsystem* Audio = World->GetSubsystem<UBSAudioSubsystem>();
		const UBSMatchHeroRig* Rig = UBSMatchHeroRig::Of(GetOwner());
		const UBSAudioSubsystem::FAside Low(this, Rig ? Rig->GetAsideDb() : 0.f);
		if (Audio && !Sound.IsEmpty()) { Audio->PlayEvent(Sound, At); }
	}
	if (!Vfx)
	{
		return;
	}
	// À quatre héros, la secousse ne vient que de ses propres objets ; ceux des autres se voient, en retrait
	const APawn* Holder = Cast<APawn>(GetOwner());
	const bool bMine = Holder && Holder->IsPlayerControlled() && Holder->IsLocallyControlled();
	if (bMine && Cue.Shake > 0.f) { Vfx->OnFeltShake.Broadcast(Cue.Shake, HeroAimDir(), 0.f); }
	if (UBSBuildFormComponent::Cue(GetOwner(), Cue)) { return; } // le geste d'une transformation a sa propre image
	if (Shown.Density > 0.f)
	{
		constexpr float CueSeconds = 0.5f;
		Vfx->Play(At, CueSeconds, [&](FBSVfxSim& Sim, const FBSVfxConfig& Config) { BSItemCueFx::Play(Sim, Config, Cue, Shown.Density); }, !bMine ? 4 : BSItemCueFx::IsVital(Cue) ? 1 : 3);
	}
}

void UBSHeroItemsComponent::ShowHeldEffects()
{
	// Un état qui dure se voit tant qu'il dure : bouclier, charges, frappe armée, riposte du Second souffle
	const FBSItemEffectsState& State = Effects->GetState();
	const int32 Now = ItemTick();
	ABSVfxWorld* Vfx = ABSVfxWorld::FindFor(*GetOwner());
	if (!Vfx || Now < NextHeldTick || HeroHealth() <= 0.f)
	{
		return;
	}
	NextHeldTick = Now + FMath::Max(FMath::RoundToInt(Vfx->GetConfig().Items.N(TEXT("held.every_s")) * 60.f), 6);
	const FVector Feet = HeroFeet() * BSHeroItemsDetail::ItemsCm;
	const float Phase = static_cast<float>(FMath::Fmod(Clock / 60.0, 1000.0));
	constexpr float HeldSeconds = 0.6f;
	const APawn* Holder = Cast<APawn>(GetOwner());
	const bool bMine = Holder && Holder->IsPlayerControlled() && Holder->IsLocallyControlled();
	Vfx->Play(Feet, HeldSeconds, [&](FBSVfxSim& Sim, const FBSVfxConfig& Config)
	{
		if (State.Ward > 0.f && Now < State.WardEndTick) { BSVfxRecipes::ItemHeldShield(Sim, Config, Feet, Phase, BSItemCueFx::ColorOf(Config, TEXT("skill_ward"), FString())); }
		if (State.EmpowerCharges > 0) { BSVfxRecipes::ItemHeldCharges(Sim, Config, Feet, Phase, State.EmpowerCharges, BSItemCueFx::ColorOf(Config, TEXT("skill_empower"), FString())); }
		if (State.bStrikeArmed) { BSVfxRecipes::ItemHeldCharges(Sim, Config, Feet, Phase + 0.5f, 1, BSItemCueFx::ColorOf(Config, TEXT("dash_strike"), FString())); }
		if (Now < State.RiposteEndTick) { BSVfxRecipes::ItemHeldRiposte(Sim, Config, Feet, Phase, BSItemCueFx::ColorOf(Config, TEXT("last_breath"), FString())); }
	}, bMine ? 1 : 4); // l'état du joueur ne cède jamais à la foule ; celui d'un allié passe après
}

// --- Le monde (IBSHeroWorld) ---------------------------------------------------------------------------------------------

AActor* UBSHeroItemsComponent::ActorOf(uint64 Id) const
{
	if (const TWeakObjectPtr<AActor>* Found = Known.Find(Id))
	{
		if (AActor* Alive = Found->Get()) { return Alive; }
		Known.Remove(Id); // le moteur redonne les identifiants des acteurs détruits
	}
	// Agresseur que ni le kit ni un objet n'a encore touché : cherché une fois, puis retenu
	for (TActorIterator<ACharacter> It(GetWorld()); It; ++It)
	{
		if (static_cast<uint64>(It->GetUniqueID()) == Id)
		{
			Known.Add(Id, *It);
			return *It;
		}
	}
	return nullptr;
}

template <typename TTest>
void UBSHeroItemsComponent::Collect(const FVector& Ref, float Radius, TTest Test, TArray<uint64>& Out) const
{
	Out.Reset();
	const UWorld* World = GetWorld();
	const AActor* Hero = GetOwner();
	if (!World || !Hero || Radius <= 0.f)
	{
		return;
	}
	TArray<FOverlapResult> Overlaps;
	const FCollisionQueryParams Params(SCENE_QUERY_STAT(BSHeroItems), false, Hero);
	// Par type d'objet et non par canal : un boss qui charge ignore le canal Pawn, il doit rester touchable
	FCollisionObjectQueryParams Types(ECC_Pawn);
	Types.AddObjectTypesToQuery(ECC_WorldDynamic);
	World->OverlapMultiByObjectType(Overlaps, Ref * BSHeroItemsDetail::ItemsCm, FQuat::Identity, Types,
		FCollisionShape::MakeSphere((Radius + BSHeroItemsDetail::GatherMargin) * static_cast<float>(BSHeroItemsDetail::ItemsCm)), Params);
	TSet<const AActor*> Seen;
	TArray<FTarget> Found;
	static const FName ProjectileTag(TEXT("EnemyProjectile"));
	for (const FOverlapResult& Overlap : Overlaps)
	{
		AActor* A = Overlap.GetActor();
		if (!IsValid(A) || A == Hero || Seen.Contains(A))
		{
			continue;
		}
		Seen.Add(A);
		const IBSHittable* Hittable = Cast<IBSHittable>(A);
		if (!Hittable || !Hittable->CanReceiveHitFrom(*Hero) || A->ActorHasTag(ProjectileTag))
		{
			continue;
		}
		FTarget T;
		T.Key = static_cast<uint64>(A->GetUniqueID());
		BSHeroItemsDetail::ItemTargetShape(*A, T.Feet, T.Radius, T.Height);
		if (Test(T))
		{
			Known.Add(T.Key, A);
			Found.Add(T);
		}
	}
	// Contrat de IBSHeroWorld : distance croissante, puis identifiant (parties déterministes)
	Found.Sort([&Ref](const FTarget& A, const FTarget& B)
	{
		const double DistA = (A.Feet - Ref).SizeSquared();
		const double DistB = (B.Feet - Ref).SizeSquared();
		return DistA != DistB ? DistA < DistB : A.Key < B.Key;
	});
	for (const FTarget& T : Found) { Out.Add(T.Key); }
}

void UBSHeroItemsComponent::QueryDisc(const FVector& CenterFeet, float Radius, TArray<uint64>& Out) const
{
	Collect(CenterFeet, Radius, [&](const FTarget& T)
	{
		return BSHitGeometry::DiscHits(CenterFeet, Radius, BSHeroItemsDetail::DiscHeight, T.Feet, T.Radius, T.Height);
	}, Out);
}

void UBSHeroItemsComponent::QuerySweep(const FVector& From, const FVector& To, float Radius, TArray<uint64>& Out) const
{
	Collect(From, static_cast<float>((To - From).Size()) + Radius, [&](const FTarget& T)
	{
		return BSHitGeometry::SweepHits(From, To, Radius, T.Feet, T.Radius, T.Height);
	}, Out);
}

void UBSHeroItemsComponent::QueryBox(const FVector& OriginFeet, const FVector& Dir, float Length, float HalfWidth, TArray<uint64>& Out) const
{
	const FVector Forward = Dir.GetSafeNormal2D();
	Collect(OriginFeet, Length + HalfWidth, [&](const FTarget& T)
	{
		const FVector Rel = T.Feet - OriginFeet;
		const double Along = Rel.X * Forward.X + Rel.Y * Forward.Y;
		const double Across = FMath::Abs(Rel.Y * Forward.X - Rel.X * Forward.Y);
		return Along >= -T.Radius && Along <= Length + T.Radius && Across <= HalfWidth + T.Radius
			&& BSHitGeometry::InVerticalBand(OriginFeet, BSHeroItemsDetail::BandMinZ, BSHeroItemsDetail::BandMaxZ, T.Feet, T.Height);
	}, Out);
}

FVector UBSHeroItemsComponent::ClipPath(const FVector& From, const FVector& To) const
{
	const UWorld* World = GetWorld();
	if (!World)
	{
		return To;
	}
	TArray<FHitResult> Walls;
	const FCollisionQueryParams Params(SCENE_QUERY_STAT(BSHeroItemsWall), false, GetOwner());
	World->LineTraceMultiByObjectType(Walls, From * BSHeroItemsDetail::ItemsCm, To * BSHeroItemsDetail::ItemsCm,
		FCollisionObjectQueryParams(ECC_WorldStatic), Params);
	const FHitResult* First = nullptr;
	for (const FHitResult& Wall : Walls)
	{
		if (!Wall.bStartPenetrating && (First == nullptr || Wall.Time < First->Time)) { First = &Wall; }
	}
	return First ? FVector(First->ImpactPoint) / BSHeroItemsDetail::ItemsCm - (To - From).GetSafeNormal() * BSHeroItemsDetail::WallGap : To;
}

bool UBSHeroItemsComponent::TargetFeet(uint64 Id, FVector& OutFeet) const
{
	const AActor* A = ActorOf(Id);
	if (!A)
	{
		return false;
	}
	float Radius = 0.f;
	float Height = 0.f;
	BSHeroItemsDetail::ItemTargetShape(*A, OutFeet, Radius, Height);
	return true;
}

bool UBSHeroItemsComponent::TargetCenter(uint64 Id, FVector& OutCenter) const
{
	const AActor* A = ActorOf(Id);
	if (!A)
	{
		return false;
	}
	float Radius = 0.f;
	float Height = 0.f;
	BSHeroItemsDetail::ItemTargetShape(*A, OutCenter, Radius, Height);
	OutCenter.Z += 0.5 * Height;
	return true;
}

bool UBSHeroItemsComponent::IsAlive(uint64 Id) const
{
	const AActor* A = ActorOf(Id);
	return A && BSHeroItemsDetail::IsStanding(A);
}

bool UBSHeroItemsComponent::IsBehindCover(const AActor& Struck, const FVector& StruckFeet, const FBSKitHit& Hit) const
{
	if (!Cover.bEnabled || Cover.ExemptTags.Contains(Hit.Tag)
		|| (StruckFeet - Hit.From).SizeSquared2D() < static_cast<double>(Cover.MinDistance) * Cover.MinDistance)
	{
		return false;
	}
	const float TopLift = Struck.ActorHasTag(TEXT("Boss")) ? Cover.BossTargetLift : Cover.TargetLift;
	return !HasClearLine(Hit.From + FVector(0.0, 0.0, Cover.OriginLift), StruckFeet + FVector(0.0, 0.0, TopLift));
}

FBSKitHitResult UBSHeroItemsComponent::ApplyHit(uint64 Id, const FBSKitHit& Hit)
{
	FBSKitHitResult Result;
	AActor* A = ActorOf(Id);
	IBSHittable* Hittable = Cast<IBSHittable>(A);
	FVector Feet;
	if (!Hittable || !Hittable->CanReceiveHitFrom(*GetOwner()) || !TargetFeet(Id, Feet) || (Hit.bArea && IsBehindCover(*A, Feet, Hit)))
	{
		return Result;
	}
	if (HurtDepth > 0)
	{
		FLateHit L;
		L.Id = Id;
		L.Hit = Hit;
		LateHits.Add(L);
		Result.Final = 1; // il portera à l'image suivante
		return Result;
	}
	const FBSHitPacket Packet = BSKitHitPacket::Make(Hit, Feet, false, 1.f, DamageStat(), ChainFree, ChainSoftCap, GetOwner());
	Result.Final = Hittable->ReceiveHeroHit(Packet);
	if (Result.Final <= 0)
	{
		return Result;
	}
	Result.bKilled = !BSHeroItemsDetail::IsStanding(A);
	if (Hit.StunSeconds > 0.f && !Result.bKilled) { Stun(Id, Hit.StunSeconds); }
	Feed->NoteHit(Id, Feet, Hit.Tag, Result.Final, Result.bKilled);
	if (UBSSevereKitComponent* S = Severe.Get()) { S->MutableKit().CreditItemHit(Hit.Tag, Result.bKilled); }
	else if (UBSDemain9KitComponent* N = Demain9.Get()) { N->MutableKit().CreditItemHit(Hit, Result, Id, *this); }
	else if (UBSBrecheComponent* K = Breche.Get()) { K->MutableKit().CreditItemHit(Hit.Tag, Result.bKilled); }
	else if (UBSHeroCombatComponent* F = Fantassin.Get()) { F->CreditItemHit(Hit.Tag, Result.bKilled); }
	FBSItemHitInfo Info;
	Info.Target = A;
	Info.Damage = Result.Final;
	Info.bKilled = Result.bKilled;
	Info.bArea = Hit.bArea;
	Info.Tag = Packet.TagName;
	Info.DamageType = Packet.DamageType;
	Info.Direction = Packet.Direction;
	OnItemHit.Broadcast(Info);
	return Result;
}

int32 UBSHeroItemsComponent::StrikeOne(AActor& Struck, float Damage, const FString& Tag, const FVector& FromFeetM)
{
	if (!IsReady() || Damage <= 0.f) { return 0; }
	const uint64 Id = static_cast<uint64>(Struck.GetUniqueID());
	Known.Add(Id, &Struck);
	FBSKitHit Hit;
	Hit.Damage = Damage / FMath::Max(DamageStat(), 0.01f);
	Hit.From = FromFeetM;
	Hit.Tag = Tag;
	Hit.bArea = true; // arrêté par un mur, comme toute onde
	return ApplyHit(Id, Hit).Final;
}

void UBSHeroItemsComponent::Stun(uint64 Id, float Seconds)
{
	if (ABSEnemyBase* Enemy = Cast<ABSEnemyBase>(ActorOf(Id))) { Enemy->StunFromItem(Seconds); }
}
