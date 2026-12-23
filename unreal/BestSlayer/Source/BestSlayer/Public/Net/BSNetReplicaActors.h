#pragma once

#include "CoreMinimal.h"
#include "Enemies/Elites/BSEliteEnemies.h"
#include "Match/BSMatchBosses.h"
#include "Bosses/BSRecycleurProps.h"
#include "BSNetReplicaActors.generated.h"

class UBSNetDangerView;

/*
 * Répliques de l'invité : les acteurs du jeu, avec leur modèle, leurs animations et leurs sons, mais sans cerveau. Leur
 * phase, leurs PV, leur place et leur mort viennent de l'hôte ; un coup donné ici ne leur retire rien (l'hôte juge). Elles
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
	virtual void FollowPhase(EBSEnemyPhase Wanted) = 0;
	virtual void FollowHealth(float Ratio) = 0;
	/** Mort décidée par l'hôte. bFuse : sa propre explosion ; bByHero : un héros l'a tué. */
	virtual void ShowDeath(bool bFuse, bool bByHero) = 0;

	/** Acteur de ce type (faucheur, tireur, tank, petard) ; nullptr s'il n'est pas porté. */
	static UClass* ClassFor(const FString& EnemyId);
	static FBSNetFoe* Of(AActor* Actor);

protected:
	bool bElite = false;
	float WantedMax = 0.f;
	FVector RestScale = FVector(1.0, 1.0, 1.0);
	/** Prochain tic de mèche (s) et nombre de tics joués. */
	float BeepLeft = 0.f;
	int32 Beeps = 0;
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
	UBSNetDangerView* Dangers = nullptr;

	static UClass* ClassFor(const FString& BossId);
	static FBSNetReplicaBoss* Of(AActor* Actor);

protected:
	float WantedMax = 0.f;
	float StateS = 0.f;
	float WindupLength = 0.5f;
};

/** Faucheur : il gonfle, puis bondit. */
UCLASS(NotBlueprintable)
class BESTSLAYER_API ABSNetFaucheur : public ABSEliteFaucheur, public FBSNetFoe
{
	GENERATED_BODY()
	friend struct FBSNetFoeRun;
public:
	virtual void Tick(float DeltaSeconds) override;
	virtual int32 ReceiveHeroHit(const FBSHitPacket& Packet) override { return 0; }
	virtual ABSEnemyBase& Body() override { return *this; }
	virtual void Prepare(bool bInElite, const FString& Affix, const FString& Affix2, float InMaxHealth, float InScale) override;
	virtual void FollowPhase(EBSEnemyPhase Wanted) override;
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
	virtual int32 ReceiveHeroHit(const FBSHitPacket& Packet) override { return 0; }
	virtual ABSEnemyBase& Body() override { return *this; }
	virtual void Prepare(bool bInElite, const FString& Affix, const FString& Affix2, float InMaxHealth, float InScale) override;
	virtual void FollowPhase(EBSEnemyPhase Wanted) override;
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
	virtual int32 ReceiveHeroHit(const FBSHitPacket& Packet) override { return 0; }
	virtual ABSEnemyBase& Body() override { return *this; }
	virtual void Prepare(bool bInElite, const FString& Affix, const FString& Affix2, float InMaxHealth, float InScale) override;
	virtual void FollowPhase(EBSEnemyPhase Wanted) override;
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
	virtual int32 ReceiveHeroHit(const FBSHitPacket& Packet) override { return 0; }
	virtual ABSEnemyBase& Body() override { return *this; }
	virtual void Prepare(bool bInElite, const FString& Affix, const FString& Affix2, float InMaxHealth, float InScale) override;
	virtual void FollowPhase(EBSEnemyPhase Wanted) override;
	virtual void FollowHealth(float Ratio) override;
	virtual void ShowDeath(bool bFuse, bool bByHero) override;

protected:
	virtual void BeginPlay() override;
	virtual void SetupFromData(const FBSEnemyData& InData) override;
	virtual void OnPhaseEntered(EBSEnemyPhase NewPhase) override {}
	virtual void OnDeath(bool bByDamage) override;
};

UCLASS(NotBlueprintable)
class BESTSLAYER_API ABSNetContremaitre : public ABSMatchContremaitre, public FBSNetReplicaBoss
{
	GENERATED_BODY()
	friend struct FBSNetBossRun;
public:
	virtual void Tick(float DeltaSeconds) override;
	virtual int32 ReceiveHeroHit(const FBSHitPacket& Packet) override { return 0; }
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
	virtual int32 ReceiveHeroHit(const FBSHitPacket& Packet) override { return 0; }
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
	virtual int32 ReceiveHeroHit(const FBSHitPacket& Packet) override { return 0; }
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
	virtual int32 ReceiveHeroHit(const FBSHitPacket& Packet) override { return 0; }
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
