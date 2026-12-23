#include "Net/BSNetReplicaActors.h"

#include "Audio/BSAudioSubsystem.h"
#include "Components/CapsuleComponent.h"
#include "Components/PointLightComponent.h"
#include "Components/SkeletalMeshComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Components/TextRenderComponent.h"
#include "Data/BSGameDataSubsystem.h"
#include "Enemies/BSEnemyBrains.h"
#include "Enemies/Elites/BSEliteComponent.h"
#include "Engine/GameInstance.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "Net/BSNetBossDangers.h"
#include "Vfx/BSVfxWorld.h"

namespace BSNetReplicaImpl
{
	constexpr float TicksPerSecond = 60.f;
	/** La surbrillance d'un boss est pleine au quart de sa préparation (boss_base.gd). */
	constexpr float BossGlowRamp = 4.f;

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

	template <typename TFoe>
	bool HasFuse(const TFoe&) { return false; }
	bool HasFuse(const ABSNetPetard&) { return true; }

	/** Le corps d'un ennemi passe d'une phase à l'autre : ce que son acteur joue sur ce passage. */
	template <typename TFoe>
	void OnStep(TFoe&, EBSEnemyPhase, EBSEnemyPhase) {}
	void OnStep(ABSNetTank& Tank, EBSEnemyPhase Before, EBSEnemyPhase After)
	{
		// Le coup de bouclier tombe à la fin de la préparation ; un instantané perdu peut sauter la phase active
		if (Before == EBSEnemyPhase::Windup && (After == EBSEnemyPhase::Active || After == EBSEnemyPhase::Recover))
		{
			ABSVfxWorld::TankSlam(&Tank, Tank.SlamReachCm(), Tank.GetSlamHalfAngleDeg());
			UBSAudioSubsystem::Cue(&Tank, TEXT("tank.slam"), Tank.GetActorLocation(), Tank.EnemyId.ToString());
		}
	}

	template <typename TFoe>
	void OnEnd(TFoe&, bool) {}
	void OnEnd(ABSNetPetard& Petard, bool bExplodes)
	{
		if (bExplodes)
		{
			ABSVfxWorld::PetardExplode(&Petard, Petard.GetActorLocation(), Petard.GetBlastRadiusCm());
			UBSAudioSubsystem::Cue(&Petard, TEXT("petard.explode"), Petard.GetActorLocation(), Petard.EnemyId.ToString());
		}
	}
}

/** Corps commun des quatre ennemis : amie de chacun, elle lit leurs membres protégés sans les écrire quatre fois. */
struct FBSNetFoeRun
{
	template <typename TActor>
	static void Prepare(TActor& Foe, bool bInElite, const FString& Affix, const FString& Affix2, float InMaxHealth, float InScale)
	{
		Foe.bElite = bInElite;
		Foe.WantedMax = InMaxHealth;
		Foe.HealthScale = InScale;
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
		Foe.PhaseTime += DeltaSeconds;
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
			UBSAudioSubsystem::Cue(&Foe, TEXT("enemy.fuse_tick"), Foe.GetActorLocation(), Foe.EnemyId.ToString());
		}
	}

	template <typename TActor>
	static void FollowPhase(TActor& Foe, EBSEnemyPhase Wanted)
	{
		if (Foe.IsDead() || Wanted == Foe.Phase || Wanted == EBSEnemyPhase::Dead) { return; }
		const EBSEnemyPhase Before = Foe.Phase;
		Foe.Phase = Wanted;
		Foe.PhaseTime = 0.f;
		if (Wanted == EBSEnemyPhase::Windup)
		{
			Foe.WindupDuration = BSNetReplicaImpl::WindupOf(Foe.Brain);
			Foe.BeepLeft = 0.f;
			Foe.Beeps = 0;
			Foe.BP_OnWindupStart(Foe.WindupDuration, Foe.TelegraphColor);
		}
		else
		{
			if (Wanted != EBSEnemyPhase::Active) { Foe.SetTelegraph(0.f); }
			if (Foe.WindupSwell > 0.f) { Foe.GetMesh()->SetRelativeScale3D(Foe.RestScale); }
		}
		BSNetReplicaImpl::OnStep(Foe, Before, Wanted);
		Foe.OnPhaseChanged.Broadcast(&Foe, Wanted);
	}

	template <typename TActor>
	static void FollowHealth(TActor& Foe, float Ratio)
	{
		if (!Foe.IsDead()) { Foe.Health = FMath::Max(Foe.MaxHealth * FMath::Clamp(Ratio, 0.f, 1.f), 0.01f); }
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
void ABSNetFaucheur::FollowPhase(EBSEnemyPhase Wanted) { FBSNetFoeRun::FollowPhase(*this, Wanted); }
void ABSNetFaucheur::FollowHealth(float Ratio) { FBSNetFoeRun::FollowHealth(*this, Ratio); }
void ABSNetFaucheur::ShowDeath(bool bFuse, bool bByHero) { FBSNetFoeRun::ShowDeath(*this, bFuse, bByHero); }
void ABSNetFaucheur::OnDeath(bool bByDamage) { FBSNetFoeRun::OnDeath(*this, bByDamage); }

void ABSNetTireur::Prepare(bool bInElite, const FString& Affix, const FString& Affix2, float InMaxHealth, float InScale) { FBSNetFoeRun::Prepare(*this, bInElite, Affix, Affix2, InMaxHealth, InScale); }
void ABSNetTireur::SetupFromData(const FBSEnemyData& InData) { FBSNetFoeRun::SetupFromData<ABSNetTireur, ABSEliteTireur, ABSPlayTireur>(*this, InData); }
void ABSNetTireur::BeginPlay() { FBSNetFoeRun::BeginPlay<ABSNetTireur, ABSEliteTireur>(*this); }
void ABSNetTireur::Tick(float DeltaSeconds) { FBSNetFoeRun::Tick(*this, DeltaSeconds); }
void ABSNetTireur::FollowPhase(EBSEnemyPhase Wanted) { FBSNetFoeRun::FollowPhase(*this, Wanted); }
void ABSNetTireur::FollowHealth(float Ratio) { FBSNetFoeRun::FollowHealth(*this, Ratio); }
void ABSNetTireur::ShowDeath(bool bFuse, bool bByHero) { FBSNetFoeRun::ShowDeath(*this, bFuse, bByHero); }
void ABSNetTireur::OnDeath(bool bByDamage) { FBSNetFoeRun::OnDeath(*this, bByDamage); }

void ABSNetTank::Prepare(bool bInElite, const FString& Affix, const FString& Affix2, float InMaxHealth, float InScale) { FBSNetFoeRun::Prepare(*this, bInElite, Affix, Affix2, InMaxHealth, InScale); }
void ABSNetTank::SetupFromData(const FBSEnemyData& InData) { FBSNetFoeRun::SetupFromData<ABSNetTank, ABSEliteTank, ABSPlayTank>(*this, InData); }
void ABSNetTank::BeginPlay() { FBSNetFoeRun::BeginPlay<ABSNetTank, ABSEliteTank>(*this); }
void ABSNetTank::Tick(float DeltaSeconds) { FBSNetFoeRun::Tick(*this, DeltaSeconds); }
void ABSNetTank::FollowPhase(EBSEnemyPhase Wanted) { FBSNetFoeRun::FollowPhase(*this, Wanted); }
void ABSNetTank::FollowHealth(float Ratio) { FBSNetFoeRun::FollowHealth(*this, Ratio); }
void ABSNetTank::ShowDeath(bool bFuse, bool bByHero) { FBSNetFoeRun::ShowDeath(*this, bFuse, bByHero); }
void ABSNetTank::OnDeath(bool bByDamage) { FBSNetFoeRun::OnDeath(*this, bByDamage); }

void ABSNetPetard::Prepare(bool bInElite, const FString& Affix, const FString& Affix2, float InMaxHealth, float InScale) { FBSNetFoeRun::Prepare(*this, bInElite, Affix, Affix2, InMaxHealth, InScale); }
void ABSNetPetard::SetupFromData(const FBSEnemyData& InData) { FBSNetFoeRun::SetupFromData<ABSNetPetard, ABSElitePetard, ABSPlayPetard>(*this, InData); }
void ABSNetPetard::BeginPlay() { FBSNetFoeRun::BeginPlay<ABSNetPetard, ABSElitePetard>(*this); }
void ABSNetPetard::Tick(float DeltaSeconds) { FBSNetFoeRun::Tick(*this, DeltaSeconds); }
void ABSNetPetard::FollowPhase(EBSEnemyPhase Wanted) { FBSNetFoeRun::FollowPhase(*this, Wanted); }
void ABSNetPetard::FollowHealth(float Ratio) { FBSNetFoeRun::FollowHealth(*this, Ratio); }
void ABSNetPetard::ShowDeath(bool bFuse, bool bByHero) { FBSNetFoeRun::ShowDeath(*this, bFuse, bByHero); }
void ABSNetPetard::OnDeath(bool bByDamage) { FBSNetFoeRun::OnDeath(*this, bByDamage); }

UClass* FBSNetFoe::ClassFor(const FString& EnemyId)
{
	if (EnemyId == TEXT("faucheur")) { return ABSNetFaucheur::StaticClass(); }
	if (EnemyId == TEXT("tireur")) { return ABSNetTireur::StaticClass(); }
	if (EnemyId == TEXT("tank")) { return ABSNetTank::StaticClass(); }
	if (EnemyId == TEXT("petard")) { return ABSNetPetard::StaticClass(); }
	return nullptr;
}

FBSNetFoe* FBSNetFoe::Of(AActor* Actor)
{
	if (ABSNetFaucheur* A = Cast<ABSNetFaucheur>(Actor)) { return A; }
	if (ABSNetTireur* B = Cast<ABSNetTireur>(Actor)) { return B; }
	if (ABSNetTank* C = Cast<ABSNetTank>(Actor)) { return C; }
	if (ABSNetPetard* D = Cast<ABSNetPetard>(Actor)) { return D; }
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
			Actor.SetGlow(FMath::Min(Actor.WindupAmount * BSNetReplicaImpl::BossGlowRamp, 1.f));
		}
	}

	template <typename TActor>
	static void FollowState(TActor& Actor, EBSBossState Wanted, FName Attack, float WindupS)
	{
		if (Actor.IsDead() || Wanted == EBSBossState::Dead || (Wanted == Actor.State && Attack == Actor.CurrentAttack)) { return; }
		const EBSBossState Before = Actor.State;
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
void ABSNetContremaitre::FollowBossPhase(int32 Wanted) { FBSNetBossRun::FollowBossPhase(*this, Wanted); }
void ABSNetContremaitre::FollowHealth(float Ratio) { FBSNetBossRun::FollowHealth(*this, Ratio); }
void ABSNetContremaitre::ShowDeath() { FBSNetBossRun::ShowDeath(*this); }

void ABSNetCrapaud::PrepareBoss(float InMaxHealth, bool bFinal) { FBSNetBossRun::PrepareBoss(*this, InMaxHealth, bFinal); }
void ABSNetCrapaud::BeginPlay() { FBSNetBossRun::BeginPlay<ABSNetCrapaud, ABSMatchCrapaud>(*this); }
void ABSNetCrapaud::Tick(float DeltaSeconds) { FBSNetBossRun::Tick<ABSNetCrapaud, ABSMatchCrapaud>(*this, DeltaSeconds); }
void ABSNetCrapaud::FollowState(EBSBossState Wanted, FName Attack, float WindupS) { FBSNetBossRun::FollowState(*this, Wanted, Attack, WindupS); }
void ABSNetCrapaud::FollowBossPhase(int32 Wanted) { FBSNetBossRun::FollowBossPhase(*this, Wanted); }
void ABSNetCrapaud::FollowHealth(float Ratio) { FBSNetBossRun::FollowHealth(*this, Ratio); }
void ABSNetCrapaud::ShowDeath() { FBSNetBossRun::ShowDeath(*this); }

void ABSNetRecycleur::PrepareBoss(float InMaxHealth, bool bFinal) { FBSNetBossRun::PrepareBoss(*this, InMaxHealth, bFinal); }
void ABSNetRecycleur::BeginPlay() { FBSNetBossRun::BeginPlay<ABSNetRecycleur, ABSMatchRecycleur>(*this); }
void ABSNetRecycleur::Tick(float DeltaSeconds) { FBSNetBossRun::Tick<ABSNetRecycleur, ABSMatchRecycleur>(*this, DeltaSeconds); }
void ABSNetRecycleur::FollowState(EBSBossState Wanted, FName Attack, float WindupS) { FBSNetBossRun::FollowState(*this, Wanted, Attack, WindupS); }
void ABSNetRecycleur::FollowBossPhase(int32 Wanted) { FBSNetBossRun::FollowBossPhase(*this, Wanted); }
void ABSNetRecycleur::FollowHealth(float Ratio) { FBSNetBossRun::FollowHealth(*this, Ratio); }
void ABSNetRecycleur::ShowDeath() { FBSNetBossRun::ShowDeath(*this); }

void ABSNetAstrarique::PrepareBoss(float InMaxHealth, bool bFinal) { FBSNetBossRun::PrepareBoss(*this, InMaxHealth, bFinal); }
void ABSNetAstrarique::BeginPlay() { FBSNetBossRun::BeginPlay<ABSNetAstrarique, ABSMatchAstrarique>(*this); }
void ABSNetAstrarique::Tick(float DeltaSeconds) { FBSNetBossRun::Tick<ABSNetAstrarique, ABSMatchAstrarique>(*this, DeltaSeconds); }
void ABSNetAstrarique::FollowState(EBSBossState Wanted, FName Attack, float WindupS) { FBSNetBossRun::FollowState(*this, Wanted, Attack, WindupS); }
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
}
