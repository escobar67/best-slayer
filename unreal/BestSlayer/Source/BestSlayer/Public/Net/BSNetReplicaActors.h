#pragma once

#include "CoreMinimal.h"
#include "Enemies/BSEnemyFx.h"
#include "Enemies/BSEnemySpecialBrains.h"
#include "Enemies/Elites/BSEliteEnemies.h"
#include "Match/BSMatchBosses.h"
#include "Bosses/BSRecycleurProps.h"
#include "Net/BSNetBossFx.h"
#include "BSNetReplicaActors.generated.h"

class UBSNetDangerView;

/*
 * Répliques de l'invité : les acteurs du jeu, avec leur modèle, leurs animations et leurs sons, mais sans cerveau. Leur
 * phase, leurs PV, leur place et leur mort viennent de l'hôte ; un coup donné ici ne leur retire rien (l'hôte juge). Pendant
 * le tick prédit du joueur, elles répondent quand même « touché » à ses gestes (FBSNetForeseen) : le coup se sent tout de
 * suite. Elles
 * restent des ABSEnemyBase et ABSBossBase : la visée, le HUD, les effets et la musique les reconnaissent sans rien savoir
 * du réseau.
 */

/** Ennemi répliqué. */
class BESTSLAYER_API FBSNetFoe
{
public:
	virtual ~FBSNetFoe() = default;
	virtual ABSEnemyBase& Body() = 0;
	/** Avant FinishSpawning : Élite et affixes, PV max et montée de la vague chez l'hôte. */
	virtual void Prepare(bool bInElite, const FString& Affix, const FString& Affix2, float InMaxHealth, float InScale) = 0;
	/** bLate : deuxième attaque en cours (BSLateAttack.h). */
	virtual void FollowPhase(EBSEnemyPhase Wanted, bool bLate) = 0;
	virtual void FollowPlates(int32 Lost) = 0;
	virtual void FollowFlinch(bool bNow) = 0;
	virtual void FollowHealth(float Ratio) = 0;
	/** Mort décidée par l'hôte. bFuse : sa propre explosion ; bByHero : un héros l'a tué. */
	virtual void ShowDeath(bool bFuse, bool bByHero) = 0;
	/** Fissure annoncée par l'hôte ; seul le Fissureur en ouvre. */
	virtual void ShowFissure(const FBSNetFissure& Crack) {}
	bool IsElite() const { return bElite; }

	/** Acteur de ce type (les sept ennemis du jeu) ; nullptr s'il est inconnu. */
	static UClass* ClassFor(const FString& EnemyId);
	static FBSNetFoe* Of(AActor* Actor);

protected:
	bool bElite = false;
	float WantedMax = 0.f;
	FVector RestScale = FVector(1.0, 1.0, 1.0);
	/** Prochain tic de mèche (s) et nombre de tics joués. */
	float BeepLeft = 0.f;
	int32 Beeps = 0;
	/** Temps vécu ici (s) : les annonces animées le lisent par AIClock. */
	float AliveS = 0.f;
};

/** Boss répliqué. */
class BESTSLAYER_API FBSNetReplicaBoss
{
public:
	virtual ~FBSNetReplicaBoss() = default;
	virtual ABSBossBase& Body() = 0;
	virtual void PrepareBoss(float InMaxHealth, bool bFinal) = 0;
	/** État et attaque en cours ; WindupS ≤ 0 : durée lue dans bosses.json. */
	virtual void FollowState(EBSBossState Wanted, FName Attack, float WindupS) = 0;
	virtual void FollowBossPhase(int32 Wanted) = 0;
	virtual void FollowHealth(float Ratio) = 0;
	virtual void ShowDeath() = 0;
	/** Déséquilibre reçu de l'hôte, de 0 à 1. */
	virtual void FollowStagger(float Share) = 0;
	float GetStaggerShare() const { return StaggerShare; }
	UBSNetDangerView* Dangers = nullptr;

	static UClass* ClassFor(const FString& BossId);
	static FBSNetReplicaBoss* Of(AActor* Actor);

protected:
	float WantedMax = 0.f;
	float StateS = 0.f;
	float WindupLength = 0.5f;
	/** Coup annoncé en pleine action (pilon après le grappin) : durée de l'annonce, 0 = aucune. */
	float FollowUpS = 0.f;
	float StaggerShare = 0.f;
};

/** Faucheur : il gonfle, puis bondit. */
UCLASS(NotBlueprintable)
class BESTSLAYER_API ABSNetFaucheur : public ABSEliteFaucheur, public FBSNetFoe
{
	GENERATED_BODY()
	friend struct FBSNetFoeRun;
public:
	void EnterPhase(EBSEnemyPhase Before, EBSEnemyPhase After) { FollowLunge(After); }
	virtual void Tick(float DeltaSeconds) override;
	virtual int32 ReceiveHeroHit(const FBSHitPacket& Packet) override;
	virtual bool CanBeStunned() const override { return false; } // l'hôte seul étourdit et interrompt
	virtual bool IsWindupInterruptible() const override { return false; }
	virtual ABSEnemyBase& Body() override { return *this; }
	virtual void Prepare(bool bInElite, const FString& Affix, const FString& Affix2, float InMaxHealth, float InScale) override;
	virtual void FollowPhase(EBSEnemyPhase Wanted, bool bLate) override;
	virtual void FollowPlates(int32 Lost) override;
	virtual void FollowFlinch(bool bNow) override;
	virtual void FollowHealth(float Ratio) override;
	virtual void ShowDeath(bool bFuse, bool bByHero) override;

protected:
	virtual void BeginPlay() override;
	virtual void SetupFromData(const FBSEnemyData& InData) override;
	virtual void OnPhaseEntered(EBSEnemyPhase NewPhase) override {}
	virtual void OnDeath(bool bByDamage) override;
};

/** Tireur : l'orbe arrive de l'hôte comme objet à part. */
UCLASS(NotBlueprintable)
class BESTSLAYER_API ABSNetTireur : public ABSEliteTireur, public FBSNetFoe
{
	GENERATED_BODY()
	friend struct FBSNetFoeRun;
public:
	virtual void Tick(float DeltaSeconds) override;
	virtual int32 ReceiveHeroHit(const FBSHitPacket& Packet) override;
	virtual bool CanBeStunned() const override { return false; } // l'hôte seul étourdit et interrompt
	virtual bool IsWindupInterruptible() const override { return false; }
	virtual ABSEnemyBase& Body() override { return *this; }
	virtual void Prepare(bool bInElite, const FString& Affix, const FString& Affix2, float InMaxHealth, float InScale) override;
	virtual void FollowPhase(EBSEnemyPhase Wanted, bool bLate) override;
	virtual void FollowPlates(int32 Lost) override;
	virtual void FollowFlinch(bool bNow) override;
	virtual void FollowHealth(float Ratio) override;
	virtual void ShowDeath(bool bFuse, bool bByHero) override;

protected:
	virtual void BeginPlay() override;
	virtual void SetupFromData(const FBSEnemyData& InData) override;
	virtual void OnPhaseEntered(EBSEnemyPhase NewPhase) override {}
	virtual void OnDeath(bool bByDamage) override;
};

/** Tank : le coup de bouclier se joue quand l'hôte le donne. */
UCLASS(NotBlueprintable)
class BESTSLAYER_API ABSNetTank : public ABSEliteTank, public FBSNetFoe
{
	GENERATED_BODY()
	friend struct FBSNetFoeRun;
public:
	virtual void Tick(float DeltaSeconds) override;
	virtual int32 ReceiveHeroHit(const FBSHitPacket& Packet) override;
	virtual bool CanBeStunned() const override { return false; } // l'hôte seul étourdit et interrompt
	virtual bool IsWindupInterruptible() const override { return false; }
	virtual ABSEnemyBase& Body() override { return *this; }
	/** Ce que son acteur joue en changeant de phase : cône au sol, puis coup de bouclier. */
	void EnterPhase(EBSEnemyPhase Before, EBSEnemyPhase After);
	virtual void Prepare(bool bInElite, const FString& Affix, const FString& Affix2, float InMaxHealth, float InScale) override;
	virtual void FollowPhase(EBSEnemyPhase Wanted, bool bLate) override;
	virtual void FollowPlates(int32 Lost) override;
	virtual void FollowFlinch(bool bNow) override;
	virtual void FollowHealth(float Ratio) override;
	virtual void ShowDeath(bool bFuse, bool bByHero) override;

protected:
	virtual void BeginPlay() override;
	virtual void SetupFromData(const FBSEnemyData& InData) override;
	virtual void OnPhaseEntered(EBSEnemyPhase NewPhase) override {}
	virtual void OnDeath(bool bByDamage) override;
};

/** Pétard : mèche rejouée ici, explosion décidée par l'hôte. */
UCLASS(NotBlueprintable)
class BESTSLAYER_API ABSNetPetard : public ABSElitePetard, public FBSNetFoe
{
	GENERATED_BODY()
	friend struct FBSNetFoeRun;
public:
	virtual void Tick(float DeltaSeconds) override;
	virtual int32 ReceiveHeroHit(const FBSHitPacket& Packet) override;
	virtual bool CanBeStunned() const override { return false; } // l'hôte seul étourdit et interrompt
	virtual bool IsWindupInterruptible() const override { return false; }
	virtual ABSEnemyBase& Body() override { return *this; }
	virtual void Prepare(bool bInElite, const FString& Affix, const FString& Affix2, float InMaxHealth, float InScale) override;
	virtual void FollowPhase(EBSEnemyPhase Wanted, bool bLate) override;
	virtual void FollowPlates(int32 Lost) override;
	virtual void FollowFlinch(bool bNow) override;
	virtual void FollowHealth(float Ratio) override;
	/** Quatre mèches : la croix brûle, sans blesser. */
	void ShowCross() { ShowLateRelease(); }
	virtual void ShowDeath(bool bFuse, bool bByHero) override;

protected:
	virtual void BeginPlay() override;
	virtual void SetupFromData(const FBSEnemyData& InData) override;
	virtual void OnPhaseEntered(EBSEnemyPhase NewPhase) override {}
	virtual void OnDeath(bool bByDamage) override;
};

/** Fissureur : il plonge et ressort comme chez l'hôte, qui dit où s'ouvre chaque fissure. */
UCLASS(NotBlueprintable)
class BESTSLAYER_API ABSNetFissureur : public ABSEliteFissureur, public FBSNetFoe
{
	GENERATED_BODY()
	friend struct FBSNetFoeRun;
public:
	virtual void Tick(float DeltaSeconds) override;
	virtual int32 ReceiveHeroHit(const FBSHitPacket& Packet) override;
	virtual bool CanBeStunned() const override { return false; } // l'hôte seul étourdit et interrompt
	virtual bool IsWindupInterruptible() const override { return false; }
	virtual ABSEnemyBase& Body() override { return *this; }
	void EnterPhase(EBSEnemyPhase Before, EBSEnemyPhase After);
	void StepShow(float Dt);
	virtual void Prepare(bool bInElite, const FString& Affix, const FString& Affix2, float InMaxHealth, float InScale) override;
	virtual void FollowPhase(EBSEnemyPhase Wanted, bool bLate) override;
	virtual void FollowPlates(int32 Lost) override;
	virtual void FollowFlinch(bool bNow) override;
	virtual void FollowHealth(float Ratio) override;
	virtual void ShowDeath(bool bFuse, bool bByHero) override;
	virtual void ShowFissure(const FBSNetFissure& Crack) override;

protected:
	virtual void BeginPlay() override;
	virtual void SetupFromData(const FBSEnemyData& InData) override;
	virtual void OnEmerged() override {} // la flaque d'une Élite vient de l'hôte
	virtual void OnDeath(bool bByDamage) override;

private:
	static constexpr int32 MaxCracks = 16;
};

/** Soigneur : les filaments vont aux plus blessés, choisis par la règle du jeu sur les PV reçus. */
UCLASS(NotBlueprintable)
class BESTSLAYER_API ABSNetSoigneur : public ABSEliteSoigneur, public FBSNetFoe
{
	GENERATED_BODY()
	friend struct FBSNetFoeRun;
public:
	virtual void Tick(float DeltaSeconds) override;
	virtual int32 ReceiveHeroHit(const FBSHitPacket& Packet) override;
	virtual bool CanBeStunned() const override { return false; } // l'hôte seul étourdit et interrompt
	virtual bool IsWindupInterruptible() const override { return false; }
	virtual ABSEnemyBase& Body() override { return *this; }
	void EnterPhase(EBSEnemyPhase Before, EBSEnemyPhase After);
	void StepShow(float Dt);
	virtual void Prepare(bool bInElite, const FString& Affix, const FString& Affix2, float InMaxHealth, float InScale) override;
	virtual void FollowPhase(EBSEnemyPhase Wanted, bool bLate) override;
	virtual void FollowPlates(int32 Lost) override;
	virtual void FollowFlinch(bool bNow) override;
	virtual void FollowHealth(float Ratio) override;
	virtual void ShowDeath(bool bFuse, bool bByHero) override;

protected:
	virtual void BeginPlay() override;
	virtual void SetupFromData(const FBSEnemyData& InData) override;
	virtual void OnPulse() override {}
	virtual void OnDeath(bool bByDamage) override;
	virtual void DrawOmen(const FVector& Camera, float EnergyRef, FBSVfxMesh& Glow, FBSVfxMesh& Dust) const override;

private:
	TArray<TWeakObjectPtr<ABSEnemyBase>> Tended;
	FLinearColor TendColor = FLinearColor(0.8f, 1.f, 0.92f);
	float TendK = 0.f;
};

/** Volant : la ligne vise le héros vers lequel il est tourné, le piqué suit la trajectoire reçue. */
UCLASS(NotBlueprintable)
class BESTSLAYER_API ABSNetVolant : public ABSEliteVolant, public FBSNetFoe
{
	GENERATED_BODY()
	friend struct FBSNetFoeRun;
public:
	virtual void Tick(float DeltaSeconds) override;
	virtual int32 ReceiveHeroHit(const FBSHitPacket& Packet) override;
	virtual bool CanBeStunned() const override { return false; } // l'hôte seul étourdit et interrompt
	virtual bool IsWindupInterruptible() const override { return false; }
	virtual ABSEnemyBase& Body() override { return *this; }
	void EnterPhase(EBSEnemyPhase Before, EBSEnemyPhase After);
	void StepShow(float Dt);
	virtual void Prepare(bool bInElite, const FString& Affix, const FString& Affix2, float InMaxHealth, float InScale) override;
	virtual void FollowPhase(EBSEnemyPhase Wanted, bool bLate) override;
	virtual void FollowPlates(int32 Lost) override;
	virtual void FollowFlinch(bool bNow) override;
	virtual void FollowHealth(float Ratio) override;
	virtual void ShowDeath(bool bFuse, bool bByHero) override;

protected:
	virtual void BeginPlay() override;
	virtual void SetupFromData(const FBSEnemyData& InData) override;
	virtual void OnPhaseEntered(EBSEnemyPhase NewPhase) override {}
	virtual void OnDiveLanded() override {}
	virtual void OnDeath(bool bByDamage) override;
	virtual void DrawOmen(const FVector& Camera, float EnergyRef, FBSVfxMesh& Glow, FBSVfxMesh& Dust) const override;

private:
	FVector Middle() const;
	/** Pieds du héros visé : dans l'axe du regard, à portée de piqué. */
	FVector PickAim() const;
	BSEnemyFx::FDiveLook DiveLook;
	FVector AimFeet = FVector::ZeroVector;
	FVector DiveStartAt = FVector::ZeroVector;
	float LineHeightCm = 100.f;
	float FadeS = 0.35f;
	float Trail = 0.f;
	/** Fin de piqué reçue : temps laissé au corps, montré en retard, pour toucher le sol (s) ; < 0 : rien en attente. */
	float LandIn = -1.f;
	void Land();
};

/** Arpenteur : l'entaille arrive avec son annonce, posée où l'hôte l'a mesurée. */
UCLASS(NotBlueprintable)
class BESTSLAYER_API ABSNetArpenteur : public ABSEliteArpenteur, public FBSNetFoe
{
	GENERATED_BODY()
	friend struct FBSNetFoeRun;
public:
	virtual void Tick(float DeltaSeconds) override;
	virtual int32 ReceiveHeroHit(const FBSHitPacket& Packet) override;
	virtual bool CanBeStunned() const override { return false; } // l'hôte seul étourdit et interrompt
	virtual bool IsWindupInterruptible() const override { return false; }
	virtual ABSEnemyBase& Body() override { return *this; }
	void EnterPhase(EBSEnemyPhase Before, EBSEnemyPhase After) { FollowStep(Before, After); }
	virtual void Prepare(bool bInElite, const FString& Affix, const FString& Affix2, float InMaxHealth, float InScale) override;
	virtual void FollowPhase(EBSEnemyPhase Wanted, bool bLate) override;
	virtual void FollowPlates(int32 Lost) override;
	virtual void FollowFlinch(bool bNow) override;
	virtual void FollowHealth(float Ratio) override;
	virtual void ShowDeath(bool bFuse, bool bByHero) override;

protected:
	virtual void BeginPlay() override;
	virtual void SetupFromData(const FBSEnemyData& InData) override;
	virtual void OnPhaseEntered(EBSEnemyPhase NewPhase) override {}
	virtual void OnDeath(bool bByDamage) override;
};

/** Bourdon : la jauge vient de l'hôte ; le silence se compte ici, pour que les chiffres devinés soient justes. */
UCLASS(NotBlueprintable)
class BESTSLAYER_API ABSNetBourdon : public ABSEliteBourdon, public FBSNetFoe
{
	GENERATED_BODY()
	friend struct FBSNetFoeRun;
public:
	virtual void Tick(float DeltaSeconds) override;
	virtual int32 ReceiveHeroHit(const FBSHitPacket& Packet) override;
	virtual bool CanBeStunned() const override { return false; } // l'hôte seul étourdit et interrompt
	virtual bool IsWindupInterruptible() const override { return false; }
	virtual ABSEnemyBase& Body() override { return *this; }
	void EnterPhase(EBSEnemyPhase Before, EBSEnemyPhase After);
	void StepShow(float Dt);
	virtual void FollowAttack(EBSBestiaryAttack Kind, const FVector& From, const FVector& Span, float WarnS) override;
	virtual void Prepare(bool bInElite, const FString& Affix, const FString& Affix2, float InMaxHealth, float InScale) override;
	virtual void FollowPhase(EBSEnemyPhase Wanted, bool bLate) override;
	virtual void FollowPlates(int32 Lost) override;
	virtual void FollowFlinch(bool bNow) override;
	virtual void FollowHealth(float Ratio) override;
	virtual void ShowDeath(bool bFuse, bool bByHero) override;

protected:
	virtual void BeginPlay() override;
	virtual void SetupFromData(const FBSEnemyData& InData) override;
	virtual void OnPhaseEntered(EBSEnemyPhase NewPhase) override {}
	virtual void OnDeath(bool bByDamage) override;
};

/** Glaneur : sa charge vient de l'hôte ; lui ne ramasse rien. */
UCLASS(NotBlueprintable)
class BESTSLAYER_API ABSNetGlaneur : public ABSEliteGlaneur, public FBSNetFoe
{
	GENERATED_BODY()
	friend struct FBSNetFoeRun;
public:
	virtual void Tick(float DeltaSeconds) override;
	virtual int32 ReceiveHeroHit(const FBSHitPacket& Packet) override;
	virtual bool CanBeStunned() const override { return false; } // l'hôte seul étourdit et interrompt
	virtual bool IsWindupInterruptible() const override { return false; }
	virtual ABSEnemyBase& Body() override { return *this; }
	void EnterPhase(EBSEnemyPhase Before, EBSEnemyPhase After) { FollowStep(Before, After); }
	void StepShow(float Dt) { StepFlying(Dt); }
	virtual void Prepare(bool bInElite, const FString& Affix, const FString& Affix2, float InMaxHealth, float InScale) override;
	virtual void FollowPhase(EBSEnemyPhase Wanted, bool bLate) override;
	virtual void FollowPlates(int32 Lost) override;
	virtual void FollowFlinch(bool bNow) override;
	virtual void FollowHealth(float Ratio) override;
	virtual void ShowDeath(bool bFuse, bool bByHero) override;

protected:
	virtual void BeginPlay() override;
	virtual void SetupFromData(const FBSEnemyData& InData) override;
	virtual void OnPhaseEntered(EBSEnemyPhase NewPhase) override {}
	virtual void OnDeath(bool bByDamage) override;
	virtual void HearDeath(const FBSEnemyCue& Cue) override {}
};

UCLASS(NotBlueprintable)
class BESTSLAYER_API ABSNetContremaitre : public ABSMatchContremaitre, public FBSNetReplicaBoss
{
	GENERATED_BODY()
	friend struct FBSNetBossRun;
public:
	virtual void Tick(float DeltaSeconds) override;
	virtual int32 ReceiveHeroHit(const FBSHitPacket& Packet) override;
	virtual void FollowStagger(float Share) override;
	virtual ABSBossBase& Body() override { return *this; }
	virtual void PrepareBoss(float InMaxHealth, bool bFinal) override;
	virtual void FollowState(EBSBossState Wanted, FName Attack, float WindupS) override;
	virtual void FollowBossPhase(int32 Wanted) override;
	virtual void FollowHealth(float Ratio) override;
	virtual void ShowDeath() override;

protected:
	virtual void BeginPlay() override;
};

UCLASS(NotBlueprintable)
class BESTSLAYER_API ABSNetCrapaud : public ABSMatchCrapaud, public FBSNetReplicaBoss
{
	GENERATED_BODY()
	friend struct FBSNetBossRun;
public:
	virtual void Tick(float DeltaSeconds) override;
	virtual int32 ReceiveHeroHit(const FBSHitPacket& Packet) override;
	virtual void FollowStagger(float Share) override;
	virtual ABSBossBase& Body() override { return *this; }
	virtual void PrepareBoss(float InMaxHealth, bool bFinal) override;
	virtual void FollowState(EBSBossState Wanted, FName Attack, float WindupS) override;
	virtual void FollowBossPhase(int32 Wanted) override;
	virtual void FollowHealth(float Ratio) override;
	virtual void ShowDeath() override;

protected:
	virtual void BeginPlay() override;
};

UCLASS(NotBlueprintable)
class BESTSLAYER_API ABSNetRecycleur : public ABSMatchRecycleur, public FBSNetReplicaBoss
{
	GENERATED_BODY()
	friend struct FBSNetBossRun;
public:
	virtual void Tick(float DeltaSeconds) override;
	virtual int32 ReceiveHeroHit(const FBSHitPacket& Packet) override;
	virtual void FollowStagger(float Share) override;
	virtual ABSBossBase& Body() override { return *this; }
	virtual void PrepareBoss(float InMaxHealth, bool bFinal) override;
	virtual void FollowState(EBSBossState Wanted, FName Attack, float WindupS) override;
	virtual void FollowBossPhase(int32 Wanted) override;
	virtual void FollowHealth(float Ratio) override;
	virtual void ShowDeath() override;

protected:
	virtual void BeginPlay() override;
};

UCLASS(NotBlueprintable)
class BESTSLAYER_API ABSNetAstrarique : public ABSMatchAstrarique, public FBSNetReplicaBoss
{
	GENERATED_BODY()
	friend struct FBSNetBossRun;
public:
	virtual void Tick(float DeltaSeconds) override;
	virtual int32 ReceiveHeroHit(const FBSHitPacket& Packet) override;
	virtual void FollowStagger(float Share) override;
	virtual ABSBossBase& Body() override { return *this; }
	virtual void PrepareBoss(float InMaxHealth, bool bFinal) override;
	virtual void FollowState(EBSBossState Wanted, FName Attack, float WindupS) override;
	virtual void FollowBossPhase(int32 Wanted) override;
	virtual void FollowHealth(float Ratio) override;
	virtual void ShowDeath() override;

protected:
	virtual void BeginPlay() override;
};

/** Orbe d'un Tireur : suit la trajectoire annoncée, ne touche personne, se laisse frapper sans décider du renvoi. */
UCLASS(NotBlueprintable)
class BESTSLAYER_API ABSNetOrb : public ABSPlayOrb
{
	GENERATED_BODY()
public:
	/** Avant FinishSpawning. Speed en cm/s. */
	void PrepareOrb(const FVector& Dir, float Speed, float RadiusCm, bool bReturned);
	/** Avance l'orbe de Seconds. */
	void Advance(float Seconds);
	virtual void Tick(float DeltaSeconds) override;
	virtual int32 ReceiveHeroHit(const FBSHitPacket& Packet) override { return 0; }

protected:
	virtual void BeginPlay() override;

private:
	bool bGold = false;
};

UCLASS(NotBlueprintable)
class BESTSLAYER_API ABSNetEgg : public ABSMatchEgg
{
	GENERATED_BODY()
public:
	virtual int32 ReceiveHeroHit(const FBSHitPacket& Packet) override { return 0; }
};

UCLASS(NotBlueprintable)
class BESTSLAYER_API ABSNetCube : public ABSRecycleurCube
{
	GENERATED_BODY()
public:
	virtual int32 ReceiveHeroHit(const FBSHitPacket& Packet) override { return 0; }
};
