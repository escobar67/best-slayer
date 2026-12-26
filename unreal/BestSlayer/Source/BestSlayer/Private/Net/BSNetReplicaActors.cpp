#include "Net/BSNetReplicaActors.h"

#include "Audio/BSAudioSubsystem.h"
#include "Bosses/BSBossHitTag.h"
#include "Combat/BSCombatMath.h"
#include "Combat/BSHittable.h"
#include "Components/CapsuleComponent.h"
#include "Components/PointLightComponent.h"
#include "Components/SkeletalMeshComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Components/TextRenderComponent.h"
#include "Data/BSGameDataSubsystem.h"
#include "Enemies/BSEnemyBrains.h"
#include "Enemies/BSEnemyCues.h"
#include "Enemies/Elites/BSEliteComponent.h"
#include "Engine/GameInstance.h"
#include "EngineUtils.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "Net/BSNetBossDangers.h"
#include "Net/BSNetEvents.h"
#include "Net/BSNetForeseen.h"
#include "Net/BSNetSpace.h"
#include "Vfx/BSAaaWorld.h"
#include "Vfx/BSVfxDanger.h"
#include "Vfx/BSVfxWorld.h"

namespace BSNetReplicaImpl
{
	constexpr float TicksPerSecond = 60.f;
	/** La surbrillance d'un boss est pleine au quart de sa préparation (boss_base.gd). */
	constexpr float BossGlowRamp = 4.f;

	/** Cadence de la terre soulevée, extinction du soin (BSEnemySpecials.cpp) et cosinus du cône où un Volant vise. */
	constexpr float HealFadeS = 0.35f;
	constexpr double AimCone = 0.7;
	/** Volant : attente du corps au bout d'un piqué (s), et vitesse (cm/s) sous laquelle il a touché le sol. */
	constexpr float LandWaitS = 0.2f;
	constexpr double LandedSpeedCm = 100.0;

	FLinearColor ColorOf(const FBSEnemyData& D, const TCHAR* Key, const FLinearColor& Default)
	{
		const FLinearColor* Found = D.Colors.Find(FName(Key));
		return Found ? *Found : Default;
	}

	/** Le corps ne marche plus seul : sa place vient de l'hôte. Le composant garde sa vitesse, que l'animation lit. */
	void HoldStill(ACharacter& Body)
	{
		UCharacterMovementComponent* Move = Body.GetCharacterMovement();
		Move->StopMovementImmediately();
		Move->SetComponentTickEnabled(false);
	}

	float WindupOf(const FBSFaucheurBrain& Brain) { return Brain.T.Windup; }
	float WindupOf(const FBSTireurBrain& Brain) { return Brain.T.Windup; }
	float WindupOf(const FBSTankBrain& Brain) { return Brain.T.Windup; }
	float WindupOf(const FBSPetardBrain& Brain) { return Brain.T.Fuse; }

	float WindupOf(const FBSFissureurBrain& Brain) { return Brain.T.Burrow; }
	float WindupOf(const FBSSoigneurBrain& Brain) { return Brain.T.Windup; }
	float WindupOf(const FBSVolantBrain& Brain) { return Brain.T.Windup; }
	/** Bestiaire : durée reçue avec le coup ; s'il n'est pas encore là, FollowAttack la corrige. */
	float WindupOf(const FBSBestiaryBrain& Brain) { return Brain.IsBusy() ? Brain.Current().Windup : 0.8f; }

	template <typename TFoe>
	bool HasFuse(const TFoe&) { return false; }
	bool HasFuse(const ABSNetPetard&) { return true; }

	/** Le corps d'un ennemi passe d'une phase à l'autre : ce que son acteur joue sur ce passage. */
	template <typename TFoe>
	void OnStep(TFoe&, EBSEnemyPhase, EBSEnemyPhase) {}
	void OnStep(ABSNetFaucheur& Foe, EBSEnemyPhase Before, EBSEnemyPhase After) { Foe.EnterPhase(Before, After); }
	void OnStep(ABSNetTank& Foe, EBSEnemyPhase Before, EBSEnemyPhase After) { Foe.EnterPhase(Before, After); }
	void OnStep(ABSNetFissureur& Foe, EBSEnemyPhase Before, EBSEnemyPhase After) { Foe.EnterPhase(Before, After); }
	void OnStep(ABSNetSoigneur& Foe, EBSEnemyPhase Before, EBSEnemyPhase After) { Foe.EnterPhase(Before, After); }
	void OnStep(ABSNetVolant& Foe, EBSEnemyPhase Before, EBSEnemyPhase After) { Foe.EnterPhase(Before, After); }
	void OnStep(ABSNetArpenteur& Foe, EBSEnemyPhase Before, EBSEnemyPhase After) { Foe.EnterPhase(Before, After); }
	void OnStep(ABSNetBourdon& Foe, EBSEnemyPhase Before, EBSEnemyPhase After) { Foe.EnterPhase(Before, After); }
	void OnStep(ABSNetGlaneur& Foe, EBSEnemyPhase Before, EBSEnemyPhase After) { Foe.EnterPhase(Before, After); }

	/** Ce qu'un ennemi montre à chaque image. */
	template <typename TFoe>
	void OnFrame(TFoe&, float) {}
	void OnFrame(ABSNetFissureur& Foe, float Dt) { Foe.StepShow(Dt); }
	void OnFrame(ABSNetSoigneur& Foe, float Dt) { Foe.StepShow(Dt); }
	void OnFrame(ABSNetVolant& Foe, float Dt) { Foe.StepShow(Dt); }
	void OnFrame(ABSNetBourdon& Foe, float Dt) { Foe.StepShow(Dt); }
	void OnFrame(ABSNetGlaneur& Foe, float Dt) { Foe.StepShow(Dt); }

	template <typename TFoe>
	void OnEnd(TFoe&, bool) {}
	void OnEnd(ABSNetPetard& Petard, bool bExplodes)
	{
		if (bExplodes && Petard.IsLateAttacking())
		{
			Petard.ShowCross();
		}
		else if (bExplodes)
		{
			ABSVfxWorld::PetardExplode(&Petard, Petard.GetActorLocation(), Petard.GetBlastRadiusCm());
			UBSAudioSubsystem::Cue(&Petard, TEXT("petard.explode"), Petard.GetActorLocation(), Petard.EnemyId.ToString());
		}
	}
}

namespace BSNetReplicaImpl
{
	/** Note le coup montré ; faux si ce geste ne se devine pas (écho, objet, ultime, autre joueur). */
	bool Foresee(const AActor& Struck, const FBSHitPacket& Packet)
	{
		FBSNetForeseen* Book = FBSNetForeseen::Current();
		const FString Tag = Packet.TagName.IsNone() ? FString(BSHeroTags::Name(Packet.Tag)) : Packet.TagName.ToString();
		if (!Book || !FBSNetForeseen::IsGesture(Tag)) { return false; }
		Book->Note(Struck.GetUniqueID(), BSNetEvents::HitTags()[BSNetEvents::HitTagOf(Tag, false)]);
		return true;
	}
}

/** Corps commun des dix ennemis : amie de chacun, elle lit leurs membres protégés sans les écrire dix fois. */
struct FBSNetFoeRun
{
	template <typename TActor>
	static void Prepare(TActor& Foe, bool bInElite, const FString& Affix, const FString& Affix2, float InMaxHealth, float InScale)
	{
		Foe.bElite = bInElite;
		Foe.WantedMax = InMaxHealth;
		Foe.HealthScale = InScale;
		Foe.Elite->bStaysPlain = !bInElite;
		Foe.Elite->Affix = Affix;
		Foe.Elite->Affix2 = Affix2;
	}

	template <typename TActor, typename TElited, typename TPlain>
	static void SetupFromData(TActor& Foe, const FBSEnemyData& InData)
	{
		if (Foe.bElite) { Foe.TElited::SetupFromData(InData); }
		else { Foe.TPlain::SetupFromData(InData); }
	}

	template <typename TActor, typename TElited>
	static void BeginPlay(TActor& Foe)
	{
		Foe.TElited::BeginPlay();
		if (Foe.WantedMax > 0.f) { Foe.Health = Foe.MaxHealth = Foe.WantedMax; }
		Foe.RestScale = Foe.GetMesh()->GetRelativeScale3D();
		BSNetReplicaImpl::HoldStill(Foe);
	}

	template <typename TActor>
	static void Tick(TActor& Foe, float DeltaSeconds)
	{
		Foe.ACharacter::Tick(DeltaSeconds);
		if (Foe.HasLeft()) { Foe.StepGone(DeltaSeconds); }
		if (Foe.IsDead()) { return; }
		Foe.PhaseTime += DeltaSeconds;
		Foe.AliveS += DeltaSeconds;
		Foe.TicksAlive = FMath::FloorToInt(Foe.AliveS * BSNetReplicaImpl::TicksPerSecond);
		BSNetReplicaImpl::OnFrame(Foe, DeltaSeconds);
		Foe.StepShown(DeltaSeconds);
		if (Foe.Phase != EBSEnemyPhase::Windup) { return; }
		const float Share = FMath::Clamp(Foe.PhaseTime / FMath::Max(Foe.WindupDuration, 0.01f), 0.f, 1.f);
		if (Foe.WindupSwell > 0.f) { Foe.GetMesh()->SetRelativeScale3D(Foe.RestScale * (1.f + Foe.WindupSwell * Share)); }
		if (!BSNetReplicaImpl::HasFuse(Foe)) { Foe.SetTelegraph(Share); return; }
		Foe.SetTelegraph(FMath::Sin(Foe.PhaseTime * (10.f + 40.f * Share)) > 0.f ? 1.f : 0.125f);
		Foe.BeepLeft -= DeltaSeconds;
		if (Foe.BeepLeft <= 0.f && Share < 1.f)
		{
			Foe.BeepLeft = FBSPetardBrain::BeepInterval(Share);
			++Foe.Beeps;
			UBSAudioSubsystem::Cue(&Foe, FBSAudioRules::FuseCue(Share), Foe.GetActorLocation(), Foe.EnemyId.ToString());
		}
	}

	template <typename TActor>
	static void FollowPhase(TActor& Foe, EBSEnemyPhase Wanted, bool bLate)
	{
		if (Foe.IsDead() || Wanted == Foe.Phase || Wanted == EBSEnemyPhase::Dead) { return; }
		const EBSEnemyPhase Before = Foe.Phase;
		const float WoundUpS = Foe.PhaseTime;
		Foe.Phase = Wanted;
		Foe.PhaseTime = 0.f;
		if (Wanted == EBSEnemyPhase::Windup)
		{
			Foe.WindupDuration = bLate ? Foe.Late.T.Windup : BSNetReplicaImpl::WindupOf(Foe.Brain);
			Foe.BeepLeft = 0.f;
			Foe.Beeps = 0;
			Foe.BP_OnWindupStart(Foe.WindupDuration, Foe.TelegraphColor);
		}
		else
		{
			if (Wanted != EBSEnemyPhase::Active) { Foe.SetTelegraph(0.f); }
			if (Foe.WindupSwell > 0.f) { Foe.GetMesh()->SetRelativeScale3D(Foe.RestScale); }
		}
		if (bLate)
		{
			// Le coup part à la fin de la préparation ; un instantané perdu peut sauter la phase active
			const bool bFired = Before == EBSEnemyPhase::Windup && (Wanted == EBSEnemyPhase::Active || (Wanted == EBSEnemyPhase::Recover && WoundUpS >= Foe.WindupDuration * 0.9f));
			Foe.SetLateNow(true);
			if (bFired && Foe.LateKind != EBSLateKind::FourFuses) { Foe.ShowLateRelease(); }
		}
		else
		{
			Foe.SetLateNow(false);
			BSNetReplicaImpl::OnStep(Foe, Before, Wanted);
		}
		Foe.OnPhaseChanged.Broadcast(&Foe, Wanted);
	}

	template <typename TActor>
	static void FollowHealth(TActor& Foe, float Ratio)
	{
		if (!Foe.IsDead()) { Foe.Health = FMath::Max(Foe.MaxHealth * FMath::Clamp(Ratio, 0.f, 1.f), 0.01f); }
	}

	/** Même calcul que chez l'hôte (F1, bouclier), sans rien retirer : la réponse sert à l'enchaînement et aux effets. */
	template <typename TActor>
	static int32 Feel(TActor& Foe, const FBSHitPacket& Packet)
	{
		if (!Foe.CanReceiveHeroHit() || !BSNetReplicaImpl::Foresee(Foe, Packet)) { return 0; }
		const FVector From = Packet.From * BSUnits::CmPerMeter;
		const float Share = Foe.IncomingMultiplier(From, Packet.bArea); // le Tank pare ici aussi : bouclier vu et entendu
		const int32 Guess = FMath::Max(1, FMath::RoundToInt(Share * static_cast<float>(BSCombatMath::ResolveDamage(Packet.BaseDamage, Packet.DamageStat,
			Packet.bCrit, Packet.CritDamage, Foe.Data.GetResistance(Packet.DamageType), Foe.Data.Armor, Packet.bPhysical))));
		ABSAaaWorld::EnemyHit(&Foe, From, static_cast<float>(Guess), Share < 1.f);
		return Guess;
	}

	template <typename TActor>
	static void ShowDeath(TActor& Foe, bool bFuse, bool bByHero)
	{
		if (Foe.IsDead()) { return; }
		BSNetReplicaImpl::OnEnd(Foe, bFuse || Foe.Phase == EBSEnemyPhase::Windup);
		Foe.Health = 0.f;
		Foe.Die(true, bByHero);
	}

	template <typename TActor>
	static void OnDeath(TActor& Foe, bool bByDamage)
	{
		if (UTextRenderComponent* Label = Foe.template FindComponentByClass<UTextRenderComponent>()) { Label->SetVisibility(false); }
	}
};

void ABSNetFaucheur::Prepare(bool bInElite, const FString& Affix, const FString& Affix2, float InMaxHealth, float InScale) { FBSNetFoeRun::Prepare(*this, bInElite, Affix, Affix2, InMaxHealth, InScale); }
void ABSNetFaucheur::SetupFromData(const FBSEnemyData& InData) { FBSNetFoeRun::SetupFromData<ABSNetFaucheur, ABSEliteFaucheur, ABSPlayFaucheur>(*this, InData); }
void ABSNetFaucheur::BeginPlay() { FBSNetFoeRun::BeginPlay<ABSNetFaucheur, ABSEliteFaucheur>(*this); }
void ABSNetFaucheur::Tick(float DeltaSeconds) { FBSNetFoeRun::Tick(*this, DeltaSeconds); }
int32 ABSNetFaucheur::ReceiveHeroHit(const FBSHitPacket& Packet) { return FBSNetFoeRun::Feel(*this, Packet); }
void ABSNetFaucheur::FollowPhase(EBSEnemyPhase Wanted, bool bLate) { FBSNetFoeRun::FollowPhase(*this, Wanted, bLate); }
void ABSNetFaucheur::FollowPlates(int32 Lost) { ShowPlates(Lost); }
void ABSNetFaucheur::FollowFlinch(bool bNow) { bShownFlinch = bNow; }
void ABSNetFaucheur::FollowHealth(float Ratio) { FBSNetFoeRun::FollowHealth(*this, Ratio); }
void ABSNetFaucheur::ShowDeath(bool bFuse, bool bByHero) { FBSNetFoeRun::ShowDeath(*this, bFuse, bByHero); }
void ABSNetFaucheur::OnDeath(bool bByDamage) { FBSNetFoeRun::OnDeath(*this, bByDamage); }

void ABSNetTireur::Prepare(bool bInElite, const FString& Affix, const FString& Affix2, float InMaxHealth, float InScale) { FBSNetFoeRun::Prepare(*this, bInElite, Affix, Affix2, InMaxHealth, InScale); }
void ABSNetTireur::SetupFromData(const FBSEnemyData& InData) { FBSNetFoeRun::SetupFromData<ABSNetTireur, ABSEliteTireur, ABSPlayTireur>(*this, InData); }
void ABSNetTireur::BeginPlay() { FBSNetFoeRun::BeginPlay<ABSNetTireur, ABSEliteTireur>(*this); }
void ABSNetTireur::Tick(float DeltaSeconds) { FBSNetFoeRun::Tick(*this, DeltaSeconds); }
int32 ABSNetTireur::ReceiveHeroHit(const FBSHitPacket& Packet) { return FBSNetFoeRun::Feel(*this, Packet); }
void ABSNetTireur::FollowPhase(EBSEnemyPhase Wanted, bool bLate) { FBSNetFoeRun::FollowPhase(*this, Wanted, bLate); }
void ABSNetTireur::FollowPlates(int32 Lost) { ShowPlates(Lost); }
void ABSNetTireur::FollowFlinch(bool bNow) { bShownFlinch = bNow; }
void ABSNetTireur::FollowHealth(float Ratio) { FBSNetFoeRun::FollowHealth(*this, Ratio); }
void ABSNetTireur::ShowDeath(bool bFuse, bool bByHero) { FBSNetFoeRun::ShowDeath(*this, bFuse, bByHero); }
void ABSNetTireur::OnDeath(bool bByDamage) { FBSNetFoeRun::OnDeath(*this, bByDamage); }

void ABSNetTank::Prepare(bool bInElite, const FString& Affix, const FString& Affix2, float InMaxHealth, float InScale) { FBSNetFoeRun::Prepare(*this, bInElite, Affix, Affix2, InMaxHealth, InScale); }
void ABSNetTank::SetupFromData(const FBSEnemyData& InData) { FBSNetFoeRun::SetupFromData<ABSNetTank, ABSEliteTank, ABSPlayTank>(*this, InData); }
void ABSNetTank::BeginPlay() { FBSNetFoeRun::BeginPlay<ABSNetTank, ABSEliteTank>(*this); }
void ABSNetTank::Tick(float DeltaSeconds) { FBSNetFoeRun::Tick(*this, DeltaSeconds); }
int32 ABSNetTank::ReceiveHeroHit(const FBSHitPacket& Packet) { return FBSNetFoeRun::Feel(*this, Packet); }
void ABSNetTank::FollowPhase(EBSEnemyPhase Wanted, bool bLate) { FBSNetFoeRun::FollowPhase(*this, Wanted, bLate); }
void ABSNetTank::FollowPlates(int32 Lost) { ShowPlates(Lost); }
void ABSNetTank::FollowFlinch(bool bNow) { bShownFlinch = bNow; }
void ABSNetTank::FollowHealth(float Ratio) { FBSNetFoeRun::FollowHealth(*this, Ratio); }
void ABSNetTank::ShowDeath(bool bFuse, bool bByHero) { FBSNetFoeRun::ShowDeath(*this, bFuse, bByHero); }
void ABSNetTank::OnDeath(bool bByDamage) { FBSNetFoeRun::OnDeath(*this, bByDamage); }

void ABSNetPetard::Prepare(bool bInElite, const FString& Affix, const FString& Affix2, float InMaxHealth, float InScale) { FBSNetFoeRun::Prepare(*this, bInElite, Affix, Affix2, InMaxHealth, InScale); }
void ABSNetPetard::SetupFromData(const FBSEnemyData& InData) { FBSNetFoeRun::SetupFromData<ABSNetPetard, ABSElitePetard, ABSPlayPetard>(*this, InData); }
void ABSNetPetard::BeginPlay() { FBSNetFoeRun::BeginPlay<ABSNetPetard, ABSElitePetard>(*this); }
void ABSNetPetard::Tick(float DeltaSeconds) { FBSNetFoeRun::Tick(*this, DeltaSeconds); }
int32 ABSNetPetard::ReceiveHeroHit(const FBSHitPacket& Packet) { return FBSNetFoeRun::Feel(*this, Packet); }
void ABSNetPetard::FollowPhase(EBSEnemyPhase Wanted, bool bLate) { FBSNetFoeRun::FollowPhase(*this, Wanted, bLate); }
void ABSNetPetard::FollowPlates(int32 Lost) { ShowPlates(Lost); }
void ABSNetPetard::FollowFlinch(bool bNow) { bShownFlinch = bNow; }
void ABSNetPetard::FollowHealth(float Ratio) { FBSNetFoeRun::FollowHealth(*this, Ratio); }
void ABSNetPetard::ShowDeath(bool bFuse, bool bByHero) { FBSNetFoeRun::ShowDeath(*this, bFuse, bByHero); }
void ABSNetPetard::OnDeath(bool bByDamage) { FBSNetFoeRun::OnDeath(*this, bByDamage); }

void ABSNetFissureur::Prepare(bool bInElite, const FString& Affix, const FString& Affix2, float InMaxHealth, float InScale) { FBSNetFoeRun::Prepare(*this, bInElite, Affix, Affix2, InMaxHealth, InScale); }
void ABSNetFissureur::SetupFromData(const FBSEnemyData& InData)
{
	FBSNetFoeRun::SetupFromData<ABSNetFissureur, ABSEliteFissureur, ABSPlayFissureur>(*this, InData);
}
void ABSNetFissureur::BeginPlay() { FBSNetFoeRun::BeginPlay<ABSNetFissureur, ABSEliteFissureur>(*this); }
void ABSNetFissureur::Tick(float DeltaSeconds) { FBSNetFoeRun::Tick(*this, DeltaSeconds); }
int32 ABSNetFissureur::ReceiveHeroHit(const FBSHitPacket& Packet) { return FBSNetFoeRun::Feel(*this, Packet); }
void ABSNetFissureur::FollowPhase(EBSEnemyPhase Wanted, bool bLate) { FBSNetFoeRun::FollowPhase(*this, Wanted, bLate); }
void ABSNetFissureur::FollowPlates(int32 Lost) { ShowPlates(Lost); }
void ABSNetFissureur::FollowFlinch(bool bNow) { bShownFlinch = bNow; }
void ABSNetFissureur::FollowHealth(float Ratio) { FBSNetFoeRun::FollowHealth(*this, Ratio); }
void ABSNetFissureur::ShowDeath(bool bFuse, bool bByHero) { FBSNetFoeRun::ShowDeath(*this, bFuse, bByHero); }
void ABSNetFissureur::OnDeath(bool bByDamage) { FBSNetFoeRun::OnDeath(*this, bByDamage); }

void ABSNetSoigneur::Prepare(bool bInElite, const FString& Affix, const FString& Affix2, float InMaxHealth, float InScale) { FBSNetFoeRun::Prepare(*this, bInElite, Affix, Affix2, InMaxHealth, InScale); }
void ABSNetSoigneur::SetupFromData(const FBSEnemyData& InData)
{
	FBSNetFoeRun::SetupFromData<ABSNetSoigneur, ABSEliteSoigneur, ABSPlaySoigneur>(*this, InData);
	TendColor = BSNetReplicaImpl::ColorOf(Data, TEXT("heal_color"), TendColor);
}
void ABSNetSoigneur::BeginPlay() { FBSNetFoeRun::BeginPlay<ABSNetSoigneur, ABSEliteSoigneur>(*this); }
void ABSNetSoigneur::Tick(float DeltaSeconds) { FBSNetFoeRun::Tick(*this, DeltaSeconds); }
int32 ABSNetSoigneur::ReceiveHeroHit(const FBSHitPacket& Packet) { return FBSNetFoeRun::Feel(*this, Packet); }
void ABSNetSoigneur::FollowPhase(EBSEnemyPhase Wanted, bool bLate) { FBSNetFoeRun::FollowPhase(*this, Wanted, bLate); }
void ABSNetSoigneur::FollowPlates(int32 Lost) { ShowPlates(Lost); }
void ABSNetSoigneur::FollowFlinch(bool bNow) { bShownFlinch = bNow; }
void ABSNetSoigneur::FollowHealth(float Ratio) { FBSNetFoeRun::FollowHealth(*this, Ratio); }
void ABSNetSoigneur::ShowDeath(bool bFuse, bool bByHero) { FBSNetFoeRun::ShowDeath(*this, bFuse, bByHero); }
void ABSNetSoigneur::OnDeath(bool bByDamage) { FBSNetFoeRun::OnDeath(*this, bByDamage); }

void ABSNetVolant::Prepare(bool bInElite, const FString& Affix, const FString& Affix2, float InMaxHealth, float InScale) { FBSNetFoeRun::Prepare(*this, bInElite, Affix, Affix2, InMaxHealth, InScale); }
void ABSNetVolant::SetupFromData(const FBSEnemyData& InData)
{
	FBSNetFoeRun::SetupFromData<ABSNetVolant, ABSEliteVolant, ABSPlayVolant>(*this, InData);
	DiveLook.LineAlpha = Data.GetNumber(TEXT("look.line_alpha"), 0.6f);
	DiveLook.LineRadius = BSUnits::Meters(Data.GetNumber(TEXT("look.line_radius"), 0.11f));
	DiveLook.TipRadius = BSUnits::Meters(Data.GetNumber(TEXT("look.line_tip_radius"), 0.03f));
	DiveLook.StreakRadius = BSUnits::Meters(Data.GetNumber(TEXT("look.streak_radius"), 0.28f));
	LineHeightCm = BSUnits::Meters(Data.GetNumber(TEXT("look.line_target_height"), 1.f));
	FadeS = FMath::Max(Data.GetNumber(TEXT("look.streak_fade"), 0.35f), 0.01f);
}
void ABSNetVolant::BeginPlay() { FBSNetFoeRun::BeginPlay<ABSNetVolant, ABSEliteVolant>(*this); }
void ABSNetVolant::Tick(float DeltaSeconds) { FBSNetFoeRun::Tick(*this, DeltaSeconds); }
int32 ABSNetVolant::ReceiveHeroHit(const FBSHitPacket& Packet) { return FBSNetFoeRun::Feel(*this, Packet); }
void ABSNetVolant::FollowPhase(EBSEnemyPhase Wanted, bool bLate) { FBSNetFoeRun::FollowPhase(*this, Wanted, bLate); }
void ABSNetVolant::FollowPlates(int32 Lost) { ShowPlates(Lost); }
void ABSNetVolant::FollowFlinch(bool bNow) { bShownFlinch = bNow; }
void ABSNetVolant::FollowHealth(float Ratio) { FBSNetFoeRun::FollowHealth(*this, Ratio); }
void ABSNetVolant::ShowDeath(bool bFuse, bool bByHero) { FBSNetFoeRun::ShowDeath(*this, bFuse, bByHero); }
void ABSNetVolant::OnDeath(bool bByDamage) { FBSNetFoeRun::OnDeath(*this, bByDamage); }

void ABSNetArpenteur::Prepare(bool bInElite, const FString& Affix, const FString& Affix2, float InMaxHealth, float InScale) { FBSNetFoeRun::Prepare(*this, bInElite, Affix, Affix2, InMaxHealth, InScale); }
void ABSNetArpenteur::SetupFromData(const FBSEnemyData& InData) { FBSNetFoeRun::SetupFromData<ABSNetArpenteur, ABSEliteArpenteur, ABSPlayArpenteur>(*this, InData); }
void ABSNetArpenteur::BeginPlay() { FBSNetFoeRun::BeginPlay<ABSNetArpenteur, ABSEliteArpenteur>(*this); }
void ABSNetArpenteur::Tick(float DeltaSeconds) { FBSNetFoeRun::Tick(*this, DeltaSeconds); }
int32 ABSNetArpenteur::ReceiveHeroHit(const FBSHitPacket& Packet) { return FBSNetFoeRun::Feel(*this, Packet); }
void ABSNetArpenteur::FollowPhase(EBSEnemyPhase Wanted, bool bLate) { FBSNetFoeRun::FollowPhase(*this, Wanted, bLate); }
void ABSNetArpenteur::FollowPlates(int32 Lost) { ShowPlates(Lost); }
void ABSNetArpenteur::FollowFlinch(bool bNow) { bShownFlinch = bNow; }
void ABSNetArpenteur::FollowHealth(float Ratio) { FBSNetFoeRun::FollowHealth(*this, Ratio); }
void ABSNetArpenteur::ShowDeath(bool bFuse, bool bByHero) { FBSNetFoeRun::ShowDeath(*this, bFuse, bByHero); }
void ABSNetArpenteur::OnDeath(bool bByDamage) { FBSNetFoeRun::OnDeath(*this, bByDamage); }

void ABSNetBourdon::Prepare(bool bInElite, const FString& Affix, const FString& Affix2, float InMaxHealth, float InScale) { FBSNetFoeRun::Prepare(*this, bInElite, Affix, Affix2, InMaxHealth, InScale); }
void ABSNetBourdon::SetupFromData(const FBSEnemyData& InData) { FBSNetFoeRun::SetupFromData<ABSNetBourdon, ABSEliteBourdon, ABSPlayBourdon>(*this, InData); }
void ABSNetBourdon::BeginPlay() { FBSNetFoeRun::BeginPlay<ABSNetBourdon, ABSEliteBourdon>(*this); }
void ABSNetBourdon::Tick(float DeltaSeconds) { FBSNetFoeRun::Tick(*this, DeltaSeconds); }
int32 ABSNetBourdon::ReceiveHeroHit(const FBSHitPacket& Packet)
{
	if (!CanReceiveHeroHit() || !FBSNetForeseen::Current() || !FBSNetForeseen::IsGesture(BSBossHitTag::Of(Packet.TagName, Packet.Tag).ToString()))
	{
		return FBSNetFoeRun::Feel(*this, Packet);
	}
	HearBlow(Packet); // même règle que l'hôte, pour un chiffre juste ; sa jauge corrige la nôtre
	const int32 Guess = FBSNetFoeRun::Feel(*this, Packet);
	EndBlow();
	return Guess;
}
void ABSNetBourdon::FollowPhase(EBSEnemyPhase Wanted, bool bLate) { FBSNetFoeRun::FollowPhase(*this, Wanted, bLate); }
void ABSNetBourdon::FollowPlates(int32 Lost) { ShowPlates(Lost); }
void ABSNetBourdon::FollowFlinch(bool bNow) { bShownFlinch = bNow; }
void ABSNetBourdon::FollowHealth(float Ratio) { FBSNetFoeRun::FollowHealth(*this, Ratio); }
void ABSNetBourdon::ShowDeath(bool bFuse, bool bByHero) { FBSNetFoeRun::ShowDeath(*this, bFuse, bByHero); }
void ABSNetBourdon::OnDeath(bool bByDamage) { FBSNetFoeRun::OnDeath(*this, bByDamage); }

void ABSNetGlaneur::Prepare(bool bInElite, const FString& Affix, const FString& Affix2, float InMaxHealth, float InScale) { FBSNetFoeRun::Prepare(*this, bInElite, Affix, Affix2, InMaxHealth, InScale); }
void ABSNetGlaneur::SetupFromData(const FBSEnemyData& InData) { FBSNetFoeRun::SetupFromData<ABSNetGlaneur, ABSEliteGlaneur, ABSPlayGlaneur>(*this, InData); }
void ABSNetGlaneur::BeginPlay() { FBSNetFoeRun::BeginPlay<ABSNetGlaneur, ABSEliteGlaneur>(*this); }
void ABSNetGlaneur::Tick(float DeltaSeconds) { FBSNetFoeRun::Tick(*this, DeltaSeconds); }
int32 ABSNetGlaneur::ReceiveHeroHit(const FBSHitPacket& Packet) { return FBSNetFoeRun::Feel(*this, Packet); }
void ABSNetGlaneur::FollowPhase(EBSEnemyPhase Wanted, bool bLate) { FBSNetFoeRun::FollowPhase(*this, Wanted, bLate); }
void ABSNetGlaneur::FollowPlates(int32 Lost) { ShowPlates(Lost); }
void ABSNetGlaneur::FollowFlinch(bool bNow) { bShownFlinch = bNow; }
void ABSNetGlaneur::FollowHealth(float Ratio) { FBSNetFoeRun::FollowHealth(*this, Ratio); }
void ABSNetGlaneur::ShowDeath(bool bFuse, bool bByHero) { FBSNetFoeRun::ShowDeath(*this, bFuse, bByHero); }
void ABSNetGlaneur::OnDeath(bool bByDamage) { FBSNetFoeRun::OnDeath(*this, bByDamage); }

// --- Gestes propres à chaque ennemi -----------------------------------------------------------------------------------

void ABSNetTank::EnterPhase(EBSEnemyPhase Before, EBSEnemyPhase After)
{
	if (After == EBSEnemyPhase::Windup)
	{
		// Le cône du jeu naît avec l'intention de frapper, pas avec la phase
		FBSEnemyIntent Raise;
		Raise.Go(EBSEnemyPhase::Windup);
		ABSEliteTank::OnIntent(Raise);
		return;
	}
	ABSEliteTank::OnPhaseEntered(After);
	// Le coup tombe à la fin de la préparation ; un instantané perdu peut sauter la phase active
	if (Before == EBSEnemyPhase::Windup && (After == EBSEnemyPhase::Active || After == EBSEnemyPhase::Recover))
	{
		ABSVfxWorld::TankSlam(this, SlamReachCm(), GetSlamHalfAngleDeg());
		UBSAudioSubsystem::Cue(this, TEXT("tank.slam"), GetActorLocation(), EnemyId.ToString());
	}
}

void ABSNetFissureur::EnterPhase(EBSEnemyPhase Before, EBSEnemyPhase After)
{
	OnPhaseEntered(After);
}

void ABSNetFissureur::ShowFissure(const FBSNetFissure& Crack)
{
	if (IsDead() || GetFissureCount() >= MaxCracks)
	{
		return;
	}
	FBSFissure Zone;
	Zone.Origin = BSNetSpace::ToCm(Crack.Origin);
	Zone.Dir = BSNetSpace::DirToUnreal(Crack.Dir).GetSafeNormal();
	Zone.LengthCm = static_cast<float>(Crack.Length * BSNetSpace::CmPerM);
	Zone.HalfWidthCm = static_cast<float>(Crack.Width * BSNetSpace::CmPerM * 0.5);
	Zone.Telegraph = Crack.WarnS;
	Zone.Rush = Brain.T.FissureRush;
	Zone.BurnTime = Brain.T.BurnTime;
	Zone.BurnTick = Brain.T.BurnTick;
	OpenFissure(Zone, FMath::Abs(Crack.Seed), true);
}

void ABSNetFissureur::StepShow(float Dt)
{
	OnStep(Dt); // corps qui s'enfonce, bosse de terre, sortie, fissures
}

void ABSNetSoigneur::EnterPhase(EBSEnemyPhase Before, EBSEnemyPhase After)
{
	OnPhaseEntered(After);
	if (After == EBSEnemyPhase::Windup)
	{
		TArray<FBSPatient> Patients;
		TArray<ABSEnemyBase*> Actors;
		for (TActorIterator<ABSEnemyBase> It(GetWorld()); It; ++It)
		{
			ABSEnemyBase* Ally = *It;
			FBSPatient P;
			P.Pos = Ally->GetFeet();
			P.Health = Ally->GetHealth();
			P.MaxHealth = Ally->GetMaxHealth();
			P.bElite = Ally->IsElite();
			P.bExcluded = Ally == this || Ally->IsDead() || Ally->IsInvulnerableNow();
			P.Index = Actors.Num();
			Patients.Add(P);
			Actors.Add(Ally);
		}
		Tended.Reset();
		for (const FBSPatient& P : BSHealRules::Select(GetFeet(), Patients, Brain.T)) { Tended.Add(Actors[P.Index]); }
		return;
	}
	// L'impulsion est brève : un instantané perdu peut la sauter
	if (After != EBSEnemyPhase::Active && !(Before == EBSEnemyPhase::Windup && After == EBSEnemyPhase::Recover))
	{
		return;
	}
	FBSEnemyIntent Pulse;
	Pulse.Action = EBSEnemyAction::Heal;
	PerformAction(Pulse); // éclat de la lanterne et son : la liste de soins du jeu est vide ici, personne n'est soigné
	if (ABSVfxWorld* Vfx = ABSVfxWorld::Find(this))
	{
		for (const TWeakObjectPtr<ABSEnemyBase>& Care : Tended)
		{
			if (!Care.IsValid() || Care->IsDead()) { continue; }
			const FVector At = Care->GetActorLocation();
			Vfx->Play(At, 1.f, [this, &At](FBSVfxSim& Sim, const FBSVfxConfig& Cfg) { BSEnemyFx::HealBurst(Sim, Cfg, At, false, TendColor); });
		}
	}
}

void ABSNetSoigneur::StepShow(float Dt)
{
	if (IsLateAttacking()) { TendK = 0.f; }
	else if (Phase == EBSEnemyPhase::Windup) { TendK = FMath::Clamp(PhaseTime / FMath::Max(WindupDuration, 0.01f), 0.02f, 1.f); }
	else if (Phase == EBSEnemyPhase::Active) { TendK = 1.f; }
	else { TendK = FMath::Max(TendK - Dt / BSNetReplicaImpl::HealFadeS, 0.f); }
	OnStep(Dt); // lanterne et colonne
}

void ABSNetSoigneur::DrawOmen(const FVector& Camera, float EnergyRef, FBSVfxMesh& Glow, FBSVfxMesh& Dust) const
{
	ABSEliteSoigneur::DrawOmen(Camera, EnergyRef, Glow, Dust);
	const BSEnemyFx::FView View{Camera, AIClock(), EnergyRef};
	const FVector Lantern = GetLantern();
	for (const TWeakObjectPtr<ABSEnemyBase>& Care : Tended)
	{
		if (Care.IsValid() && !Care->IsDead()) { BSEnemyFx::HealFilament(Glow, Lantern, Care->GetActorLocation(), TendK, View, TendColor); }
	}
}

FVector ABSNetVolant::Middle() const
{
	return GetFeet() + FVector(0.0, 0.0, Brain.T.CenterOffset * GetActorScale3D().Z);
}

FVector ABSNetVolant::PickAim() const
{
	const FVector Feet = GetFeet();
	const FVector Facing = Forward();
	FVector Best = Feet + Facing * Brain.T.DiveMaxDistance;
	double Straight = BSNetReplicaImpl::AimCone;
	for (const AActor* Hero : HeroesNear(Feet, Brain.T.DiveTriggerRange * 1.5f))
	{
		const FVector At = Hero->GetActorLocation() - FVector(0.0, 0.0, Hero->GetSimpleCollisionHalfHeight());
		const double Dot = FVector::DotProduct((At - Feet).GetSafeNormal2D(), Facing);
		if (Dot > Straight)
		{
			Straight = Dot;
			Best = At;
		}
	}
	return Best;
}

void ABSNetVolant::EnterPhase(EBSEnemyPhase Before, EBSEnemyPhase After)
{
	ABSVfxWorld* Vfx = ABSVfxWorld::Find(this);
	const FVector Dir = (AimFeet - GetFeet()).GetSafeNormal();
	if (After == EBSEnemyPhase::Windup)
	{
		AimFeet = PickAim();
		ShowOmen();
	}
	else if (After == EBSEnemyPhase::Active)
	{
		Trail = 1.f;
		DiveStartAt = Middle();
		ShowOmen();
		const FVector From = DiveStartAt;
		if (Vfx) { Vfx->Play(From, 0.7f, [&From, &Dir](FBSVfxSim& Sim, const FBSVfxConfig& Cfg) { BSEnemyFx::DiveStart(Sim, Cfg, From, Dir); }); }
		UBSAudioSubsystem::Cue(this, TEXT("volant.dive"), From, EnemyId.ToString());
	}
	else if (After == EBSEnemyPhase::Recover && Before == EBSEnemyPhase::Active)
	{
		LandIn = BSNetReplicaImpl::LandWaitS; // l'état arrive avant l'image de l'impact : l'éclat attend le corps
	}
}

void ABSNetVolant::Land()
{
	LandIn = -1.f;
	ABSVfxWorld* Vfx = ABSVfxWorld::Find(this);
	const FVector Feet = GetFeet();
	const FVector Along = Forward();
	if (Vfx) { Vfx->Play(Feet, 4.f, [this, &Feet, &Along](FBSVfxSim& Sim, const FBSVfxConfig& Cfg) { BSEnemyFx::DiveLand(Sim, Cfg, Feet, Along, BSVfxDanger::Seen(TelegraphColor)); }); }
	UBSAudioSubsystem::Cue(this, TEXT("volant.land"), Feet, EnemyId.ToString());
}

void ABSNetVolant::StepShow(float Dt)
{
	if (LandIn >= 0.f)
	{
		LandIn -= Dt;
		if (Phase != EBSEnemyPhase::Recover) { LandIn = -1.f; } // mort ou relancé entre-temps
		else if (LandIn <= 0.f || GetVelocity().Size() < BSNetReplicaImpl::LandedSpeedCm) { Land(); }
	}
	if (!IsLateAttacking() && Phase == EBSEnemyPhase::Windup && PhaseTime < WindupDuration - Brain.T.AimLock)
	{
		AimFeet = PickAim(); // la visée se fige juste avant le piqué
	}
	const bool bAttacking = !IsLateAttacking() && (Phase == EBSEnemyPhase::Windup || Phase == EBSEnemyPhase::Active);
	if (!bAttacking)
	{
		Trail = FMath::Max(Trail - Dt / FadeS, 0.f);
	}
	if (bAttacking || Trail <= 0.f)
	{
		OnStep(Dt); // hauteur du sol ; hors attaque, il retire aussi l'annonce
	}
}

void ABSNetVolant::DrawOmen(const FVector& Camera, float EnergyRef, FBSVfxMesh& Glow, FBSVfxMesh& Dust) const
{
	const BSEnemyFx::FView View{Camera, AIClock(), EnergyRef};
	if (Phase == EBSEnemyPhase::Windup && !IsLateAttacking())
	{
		const FVector End = BSVolantRules::DiveEnd(GetFeet(), AimFeet, Brain.T.DiveMaxDistance);
		BSEnemyFx::DiveLine(Glow, Middle() + Forward() * 50.f, End + FVector(0.0, 0.0, LineHeightCm),
			FMath::Clamp(PhaseTime / FMath::Max(WindupDuration, 0.01f), 0.f, 1.f), View, BSVfxDanger::Seen(TelegraphColor), DiveLook);
		DrawDiveBand(GetFeet(), AimFeet, FMath::Clamp(PhaseTime / FMath::Max(WindupDuration, 0.01f), 0.f, 1.f), View, Glow);
	}
	else if (Phase == EBSEnemyPhase::Active && !IsLateAttacking())
	{
		DrawDiveBand(DiveStartAt, AimFeet, 1.f, View, Glow);
	}
	if (Trail > 0.f)
	{
		BSEnemyFx::DiveStreak(Glow, DiveStartAt, Middle(), Trail, View, BSVfxDanger::Seen(TelegraphColor), DiveLook);
	}
}

void ABSNetBourdon::EnterPhase(EBSEnemyPhase Before, EBSEnemyPhase After)
{
	FollowStep(Before, After);
	if (After == EBSEnemyPhase::Active || After == EBSEnemyPhase::Recover)
	{
		Brain.Gauge.Release();
	}
	if (After == EBSEnemyPhase::Stunned || (After == EBSEnemyPhase::Move && Brain.Gauge.IsClosed()))
	{
		Brain.Gauge.Reopen();
	}
}

void ABSNetBourdon::FollowAttack(EBSBestiaryAttack Kind, const FVector& From, const FVector& Span, float WarnS)
{
	Super::FollowAttack(Kind, From, Span, WarnS);
	if (Kind == EBSBestiaryAttack::Overload)
	{
		Brain.Gauge.Close(); // raidie, et pas de silence à gagner pendant la note
		UBSAudioSubsystem::Cue(this, TEXT("bourdon.rise"), GetActorLocation(), EnemyId.ToString());
	}
}

void ABSNetBourdon::StepShow(float Dt)
{
	Brain.Gauge.SetDeaf(Phase == EBSEnemyPhase::Stunned);
	Brain.Gauge.Step(Brain.T, Dt);
}

UClass* FBSNetFoe::ClassFor(const FString& EnemyId)
{
	if (EnemyId == TEXT("faucheur")) { return ABSNetFaucheur::StaticClass(); }
	if (EnemyId == TEXT("tireur")) { return ABSNetTireur::StaticClass(); }
	if (EnemyId == TEXT("tank")) { return ABSNetTank::StaticClass(); }
	if (EnemyId == TEXT("petard")) { return ABSNetPetard::StaticClass(); }
	if (EnemyId == TEXT("fissureur")) { return ABSNetFissureur::StaticClass(); }
	if (EnemyId == TEXT("soigneur")) { return ABSNetSoigneur::StaticClass(); }
	if (EnemyId == TEXT("volant")) { return ABSNetVolant::StaticClass(); }
	if (EnemyId == TEXT("arpenteur")) { return ABSNetArpenteur::StaticClass(); }
	if (EnemyId == TEXT("bourdon")) { return ABSNetBourdon::StaticClass(); }
	if (EnemyId == TEXT("glaneur")) { return ABSNetGlaneur::StaticClass(); }
	return nullptr;
}

FBSNetFoe* FBSNetFoe::Of(AActor* Actor)
{
	if (ABSNetFaucheur* A = Cast<ABSNetFaucheur>(Actor)) { return A; }
	if (ABSNetTireur* B = Cast<ABSNetTireur>(Actor)) { return B; }
	if (ABSNetTank* C = Cast<ABSNetTank>(Actor)) { return C; }
	if (ABSNetPetard* D = Cast<ABSNetPetard>(Actor)) { return D; }
	if (ABSNetFissureur* E = Cast<ABSNetFissureur>(Actor)) { return E; }
	if (ABSNetSoigneur* F = Cast<ABSNetSoigneur>(Actor)) { return F; }
	if (ABSNetVolant* G = Cast<ABSNetVolant>(Actor)) { return G; }
	if (ABSNetArpenteur* H = Cast<ABSNetArpenteur>(Actor)) { return H; }
	if (ABSNetBourdon* I = Cast<ABSNetBourdon>(Actor)) { return I; }
	if (ABSNetGlaneur* J = Cast<ABSNetGlaneur>(Actor)) { return J; }
	return nullptr;
}

/** Corps commun des quatre boss, sur le même principe. */
struct FBSNetBossRun
{
	template <typename TActor>
	static void PrepareBoss(TActor& Actor, float InMaxHealth, bool bFinal)
	{
		Actor.WantedMax = InMaxHealth;
		Actor.bFinalBoss = bFinal;
	}

	template <typename TActor, typename TParent>
	static void BeginPlay(TActor& Actor)
	{
		Actor.TParent::BeginPlay();
		BSNetReplicaImpl::HoldStill(Actor);
		Actor.Dangers = NewObject<UBSNetDangerView>(&Actor);
		Actor.Dangers->RegisterComponent();
		if (Actor.WantedMax > 0.f) { Actor.Health = Actor.MaxHealth = Actor.WantedMax; }
		Actor.OnBossHealthChanged.Broadcast(Actor.Health, Actor.MaxHealth);
	}

	template <typename TActor, typename TParent>
	static void Tick(TActor& Actor, float DeltaSeconds)
	{
		if (Actor.IsDead())
		{
			Actor.TParent::Tick(DeltaSeconds); /* mort : le boss ne décide plus rien, il joue sa chute */
			return;
		}
		Actor.ACharacter::Tick(DeltaSeconds);
		Actor.StateS += DeltaSeconds;
		Actor.StateTicks = FMath::FloorToInt(Actor.StateS * BSNetReplicaImpl::TicksPerSecond);
		if (Actor.State == EBSBossState::Windup)
		{
			Actor.WindupAmount = FMath::Clamp(Actor.StateS / FMath::Max(Actor.WindupLength, 0.01f), 0.f, 1.f);
			Actor.SetGlow(FMath::Min(Actor.WindupAmount * BSNetReplicaImpl::BossGlowRamp, 1.f), Actor.WindupAmount);
		}
		else if (Actor.FollowUpS > 0.f)
		{
			const float T = FMath::Clamp(Actor.StateS / Actor.FollowUpS, 0.f, 1.f);
			Actor.SetGlow(FMath::Min(T * BSNetReplicaImpl::BossGlowRamp, 1.f), T);
		}
		Actor.LightGroundCalls();
	}

	template <typename TActor>
	static void FollowState(TActor& Actor, EBSBossState Wanted, FName Attack, float WindupS)
	{
		if (Actor.IsDead() || Wanted == EBSBossState::Dead) { return; }
		if (Wanted == Actor.State && Attack == Actor.CurrentAttack)
		{
			// Même annonce, durée enfin connue de l'hôte (contre, phase) : la jauge en cours change seulement de vitesse
			if (Wanted == EBSBossState::Windup && WindupS > 0.f) { Actor.WindupLength = WindupS; }
			return;
		}
		const EBSBossState Before = Actor.State;
		Actor.FollowUpS = Before == EBSBossState::Active && Wanted == EBSBossState::Active ? Actor.FollowUpWindupS(Actor.CurrentAttack, Attack) : 0.f;
		if (Actor.FollowUpS > 0.f && WindupS > 0.f) { Actor.FollowUpS = WindupS; }
		Actor.State = Wanted;
		Actor.StateS = 0.f;
		Actor.StateTicks = 0;
		Actor.CurrentAttack = Attack;
		if (const FBSBossAttackData* Cfg = Actor.Boss.Attacks.Find(Attack)) { Actor.AttackCfg = *Cfg; }
		if (Wanted == EBSBossState::Windup)
		{
			Actor.WindupLength = WindupS > 0.f ? WindupS
				: static_cast<float>(BSBossRules::TelegraphTicks(Actor.AttackCfg.Windup, Actor.Common.MinTelegraph)) / BSNetReplicaImpl::TicksPerSecond;
			Actor.BP_OnWindup(Attack, Actor.WindupLength);
		}
		else
		{
			Actor.WindupAmount = 0.f;
			Actor.SetGlow(0.f);
			if (Before == EBSBossState::Windup) { Actor.BP_OnRelease(Attack); }
		}
		Actor.BP_OnStateChanged(Wanted);
		if (Wanted == EBSBossState::Stunned) { Actor.OnStaggered.Broadcast(); }
	}

	template <typename TActor>
	static int32 Feel(TActor& Actor, const FBSHitPacket& Packet)
	{
		if (!Actor.CanReceiveHeroHit() || !BSNetReplicaImpl::Foresee(Actor, Packet)) { return 0; }
		return FMath::Max(1, BSCombatMath::ResolveDamage(Packet.BaseDamage, Packet.DamageStat, Packet.bCrit, Packet.CritDamage, 0.f, 0.f, Packet.bPhysical));
	}

	template <typename TActor>
	static void FollowStagger(TActor& Actor, float Share)
	{
		if (Actor.IsDead()) { return; }
		Actor.StaggerShare = Share;
		Actor.OnStaggerChanged.Broadcast(Share, 1.f);
	}

	template <typename TActor>
	static void FollowBossPhase(TActor& Actor, int32 Wanted)
	{
		if (Wanted <= Actor.Phases.Phase || Wanted > Actor.Phases.PhaseCount()) { return; }
		Actor.Phases.Phase = Wanted;
		Actor.OnBossPhaseChanged.Broadcast(Wanted);
	}

	template <typename TActor>
	static void FollowHealth(TActor& Actor, float Ratio)
	{
		if (Actor.IsDead()) { return; }
		Actor.Health = FMath::Max(Actor.MaxHealth * FMath::Clamp(Ratio, 0.f, 1.f), 0.01f);
		Actor.OnBossHealthChanged.Broadcast(Actor.Health, Actor.MaxHealth);
	}

	template <typename TActor>
	static void ShowDeath(TActor& Actor)
	{
		if (Actor.IsDead()) { return; }
		Actor.Zones.Reset();
		Actor.State = EBSBossState::Dead;
		Actor.Health = 0.f;
		Actor.GetCharacterMovement()->StopMovementImmediately();
		Actor.GetCapsuleComponent()->SetCollisionResponseToChannel(ECC_Pawn, ECR_Ignore);
		Actor.SetGlow(0.f);
		Actor.OnBossHealthChanged.Broadcast(Actor.Health, Actor.MaxHealth);
		Actor.BP_OnStateChanged(Actor.State);
		Actor.BP_OnDeath();
		Actor.OnBossDied.Broadcast();
	}
};

void ABSNetContremaitre::PrepareBoss(float InMaxHealth, bool bFinal) { FBSNetBossRun::PrepareBoss(*this, InMaxHealth, bFinal); }
void ABSNetContremaitre::BeginPlay() { FBSNetBossRun::BeginPlay<ABSNetContremaitre, ABSMatchContremaitre>(*this); }
void ABSNetContremaitre::Tick(float DeltaSeconds) { FBSNetBossRun::Tick<ABSNetContremaitre, ABSMatchContremaitre>(*this, DeltaSeconds); }
void ABSNetContremaitre::FollowState(EBSBossState Wanted, FName Attack, float WindupS) { FBSNetBossRun::FollowState(*this, Wanted, Attack, WindupS); }
int32 ABSNetContremaitre::ReceiveHeroHit(const FBSHitPacket& Packet) { return FBSNetBossRun::Feel(*this, Packet); }
void ABSNetContremaitre::FollowStagger(float Share) { FBSNetBossRun::FollowStagger(*this, Share); }
void ABSNetContremaitre::FollowBossPhase(int32 Wanted) { FBSNetBossRun::FollowBossPhase(*this, Wanted); }
void ABSNetContremaitre::FollowHealth(float Ratio) { FBSNetBossRun::FollowHealth(*this, Ratio); }
void ABSNetContremaitre::ShowDeath() { FBSNetBossRun::ShowDeath(*this); }

void ABSNetCrapaud::PrepareBoss(float InMaxHealth, bool bFinal) { FBSNetBossRun::PrepareBoss(*this, InMaxHealth, bFinal); }
void ABSNetCrapaud::BeginPlay() { FBSNetBossRun::BeginPlay<ABSNetCrapaud, ABSMatchCrapaud>(*this); }
void ABSNetCrapaud::Tick(float DeltaSeconds) { FBSNetBossRun::Tick<ABSNetCrapaud, ABSMatchCrapaud>(*this, DeltaSeconds); }
void ABSNetCrapaud::FollowState(EBSBossState Wanted, FName Attack, float WindupS) { FBSNetBossRun::FollowState(*this, Wanted, Attack, WindupS); }
int32 ABSNetCrapaud::ReceiveHeroHit(const FBSHitPacket& Packet) { return FBSNetBossRun::Feel(*this, Packet); }
void ABSNetCrapaud::FollowStagger(float Share) { FBSNetBossRun::FollowStagger(*this, Share); }
void ABSNetCrapaud::FollowBossPhase(int32 Wanted) { FBSNetBossRun::FollowBossPhase(*this, Wanted); }
void ABSNetCrapaud::FollowHealth(float Ratio) { FBSNetBossRun::FollowHealth(*this, Ratio); }
void ABSNetCrapaud::ShowDeath() { FBSNetBossRun::ShowDeath(*this); }

void ABSNetRecycleur::PrepareBoss(float InMaxHealth, bool bFinal) { FBSNetBossRun::PrepareBoss(*this, InMaxHealth, bFinal); }
void ABSNetRecycleur::BeginPlay() { FBSNetBossRun::BeginPlay<ABSNetRecycleur, ABSMatchRecycleur>(*this); }
void ABSNetRecycleur::Tick(float DeltaSeconds) { FBSNetBossRun::Tick<ABSNetRecycleur, ABSMatchRecycleur>(*this, DeltaSeconds); }
void ABSNetRecycleur::FollowState(EBSBossState Wanted, FName Attack, float WindupS) { FBSNetBossRun::FollowState(*this, Wanted, Attack, WindupS); }
int32 ABSNetRecycleur::ReceiveHeroHit(const FBSHitPacket& Packet) { return FBSNetBossRun::Feel(*this, Packet); }
void ABSNetRecycleur::FollowStagger(float Share) { FBSNetBossRun::FollowStagger(*this, Share); }
void ABSNetRecycleur::FollowBossPhase(int32 Wanted) { FBSNetBossRun::FollowBossPhase(*this, Wanted); }
void ABSNetRecycleur::FollowHealth(float Ratio) { FBSNetBossRun::FollowHealth(*this, Ratio); }
void ABSNetRecycleur::ShowDeath() { FBSNetBossRun::ShowDeath(*this); }

void ABSNetAstrarique::PrepareBoss(float InMaxHealth, bool bFinal) { FBSNetBossRun::PrepareBoss(*this, InMaxHealth, bFinal); }
void ABSNetAstrarique::BeginPlay() { FBSNetBossRun::BeginPlay<ABSNetAstrarique, ABSMatchAstrarique>(*this); }
void ABSNetAstrarique::Tick(float DeltaSeconds) { FBSNetBossRun::Tick<ABSNetAstrarique, ABSMatchAstrarique>(*this, DeltaSeconds); }
void ABSNetAstrarique::FollowState(EBSBossState Wanted, FName Attack, float WindupS) { FBSNetBossRun::FollowState(*this, Wanted, Attack, WindupS); }
int32 ABSNetAstrarique::ReceiveHeroHit(const FBSHitPacket& Packet) { return FBSNetBossRun::Feel(*this, Packet); }
void ABSNetAstrarique::FollowStagger(float Share) { FBSNetBossRun::FollowStagger(*this, Share); }
void ABSNetAstrarique::FollowBossPhase(int32 Wanted) { FBSNetBossRun::FollowBossPhase(*this, Wanted); }
void ABSNetAstrarique::FollowHealth(float Ratio) { FBSNetBossRun::FollowHealth(*this, Ratio); }
void ABSNetAstrarique::ShowDeath() { FBSNetBossRun::ShowDeath(*this); }

UClass* FBSNetReplicaBoss::ClassFor(const FString& BossId)
{
	if (BossId == TEXT("contremaitre")) { return ABSNetContremaitre::StaticClass(); }
	if (BossId == TEXT("mere_crachat")) { return ABSNetCrapaud::StaticClass(); }
	if (BossId == TEXT("grand_recycleur")) { return ABSNetRecycleur::StaticClass(); }
	if (BossId == TEXT("astrarique")) { return ABSNetAstrarique::StaticClass(); }
	return nullptr;
}

FBSNetReplicaBoss* FBSNetReplicaBoss::Of(AActor* Actor)
{
	if (ABSNetContremaitre* A = Cast<ABSNetContremaitre>(Actor)) { return A; }
	if (ABSNetCrapaud* B = Cast<ABSNetCrapaud>(Actor)) { return B; }
	if (ABSNetRecycleur* C = Cast<ABSNetRecycleur>(Actor)) { return C; }
	if (ABSNetAstrarique* D = Cast<ABSNetAstrarique>(Actor)) { return D; }
	return nullptr;
}

void ABSNetOrb::PrepareOrb(const FVector& Dir, float Speed, float RadiusCm, bool bReturned)
{
	bGold = bReturned;
	VisualRadiusCm = RadiusCm;
	FBSOrbState Shown;
	Shown.Direction = Dir;
	Shown.Speed = Speed;
	Shown.Damage = 0.f;
	Shown.bReflected = bReturned;
	Launch(Shown, TEXT("faille"), nullptr);
}

void ABSNetOrb::BeginPlay()
{
	Super::BeginPlay();
	if (!bGold)
	{
		if (GetSpeed() <= 0.f)
		{
			// Orbe de garde arrêtée : l'hôte a donné son axe, l'arrêt dure ce que disent les données
			const UBSGameDataSubsystem* Known = GetGameInstance() ? GetGameInstance()->GetSubsystem<UBSGameDataSubsystem>() : nullptr;
			const FBSEnemyData* Tireur = Known ? Known->FindEnemy(TEXT("tireur")) : nullptr;
			ShowGuard(Tireur ? Tireur->GetNumber(TEXT("late_attack.hold"), 0.9f) : 0.9f);
		}
		return;
	}
	FLinearColor Gold(1.f, 0.69f, 0.07f);
	if (const UBSGameDataSubsystem* Values = GetGameInstance() ? GetGameInstance()->GetSubsystem<UBSGameDataSubsystem>() : nullptr)
	{
		if (const FLinearColor* Known = Values->GetData().Feedback.OrbColors.Find(TEXT("reflected_color"))) { Gold = *Known; }
	}
	if (UMaterialInstanceDynamic* Skin = Cast<UMaterialInstanceDynamic>(Body->GetMaterial(0))) { Skin->SetVectorParameterValue(TEXT("Color"), Gold); }
	if (UMaterialInstanceDynamic* Heart = Cast<UMaterialInstanceDynamic>(Core->GetMaterial(0)))
	{
		Heart->SetVectorParameterValue(TEXT("Color"), FLinearColor::LerpUsingHSV(Gold, FLinearColor::White, 0.5f));
	}
	Glow->SetLightColor(Gold);
}

void ABSNetOrb::Advance(float Seconds)
{
	SetActorLocation(GetActorLocation() + GetDirection() * (GetSpeed() * Seconds));
}

void ABSNetOrb::Tick(float DeltaSeconds)
{
	AActor::Tick(DeltaSeconds); // ni pas de vol, ni touche : l'hôte dit quand elle éclate
	Advance(DeltaSeconds);
	GuardAge += DeltaSeconds;
}
