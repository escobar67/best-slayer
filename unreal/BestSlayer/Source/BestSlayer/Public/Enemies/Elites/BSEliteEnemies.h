#pragma once

#include "CoreMinimal.h"
#include "Game/BSPlayActors.h"
#include "BSEliteEnemies.generated.h"

class UBSEliteComponent;

/*
 * Les dix ennemis en version Élite (GDD IA ennemie R8, F3). Même cerveau, mêmes attaques et même modèle que l'ennemi de
 * base ; UBSEliteComponent change les valeurs, la taille et ajoute l'affixe. Préparation jamais interruptible (R7).
 * Choisir la classe par BSWaveWorld::ClassFor ; poser l'affixe avant FinishSpawning (BSWaveWorld::SpawnOrder le fait).
 */

UCLASS()
class BESTSLAYER_API ABSEliteFaucheur : public ABSPlayFaucheur
{
	GENERATED_BODY()
public:
	ABSEliteFaucheur();
	virtual TArray<FBSAttackZone> DangerZones() const override;
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Best Slayer|Élite") TObjectPtr<UBSEliteComponent> Elite;

protected:
	virtual void SetupFromData(const FBSEnemyData& InData) override;
	virtual bool IsWindupInterruptible() const override { return false; }
	virtual void OnPhaseEntered(EBSEnemyPhase NewPhase) override;
	virtual void OnDeath(bool bByDamage) override;
	virtual void DrawOmen(const FVector& Camera, float EnergyRef, FBSVfxMesh& Glow, FBSVfxMesh& Dust) const override;
	/** Bande au sol de son bond : lui seul en a une, sa portée (5 m) ne se devine pas. Aussi chez les invités. */
	void FollowLunge(EBSEnemyPhase NewPhase);

private:
	bool IsLunging() const;
	FBSAttackZone LungeZone() const;
	/** Départ et axe du bond, figés quand il part. */
	FVector LungeFrom = FVector::ZeroVector;
	FVector LungeAlong = FVector::ForwardVector;
	mutable FBSFloorPatch LungeFloor;
};

UCLASS()
class BESTSLAYER_API ABSEliteTireur : public ABSPlayTireur
{
	GENERATED_BODY()
public:
	ABSEliteTireur();
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Best Slayer|Élite") TObjectPtr<UBSEliteComponent> Elite;

protected:
	virtual void SetupFromData(const FBSEnemyData& InData) override;
	virtual bool IsWindupInterruptible() const override { return false; }
	virtual void PerformAction(const FBSEnemyIntent& Intent) override;
	virtual void OnDeath(bool bByDamage) override;
};

UCLASS()
class BESTSLAYER_API ABSEliteTank : public ABSPlayTank
{
	GENERATED_BODY()
public:
	ABSEliteTank();
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Best Slayer|Élite") TObjectPtr<UBSEliteComponent> Elite;

protected:
	virtual void SetupFromData(const FBSEnemyData& InData) override;
	virtual bool IsWindupInterruptible() const override { return false; }
	virtual void PerformAction(const FBSEnemyIntent& Intent) override;
	virtual void OnDeath(bool bByDamage) override;
};

/** Le Pétard n'a pas de flaque : son attaque est sa mort (petard.gd n'appelle pas on_attack_performed). */
UCLASS()
class BESTSLAYER_API ABSElitePetard : public ABSPlayPetard
{
	GENERATED_BODY()
public:
	ABSElitePetard();
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Best Slayer|Élite") TObjectPtr<UBSEliteComponent> Elite;

protected:
	virtual void SetupFromData(const FBSEnemyData& InData) override;
	virtual void OnDeath(bool bByDamage) override;
};

/** Sous terre, son étiquette disparaît avec lui. */
UCLASS()
class BESTSLAYER_API ABSEliteFissureur : public ABSPlayFissureur
{
	GENERATED_BODY()
public:
	ABSEliteFissureur();
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Best Slayer|Élite") TObjectPtr<UBSEliteComponent> Elite;

protected:
	virtual void SetupFromData(const FBSEnemyData& InData) override;
	virtual bool IsWindupInterruptible() const override { return false; }
	virtual void OnEmerged() override;
	virtual void OnBuried(bool bBuried) override;
	virtual void OnDeath(bool bByDamage) override;
};

/** Il ne se soigne pas lui-même : sa flaque part de ses pieds à chaque impulsion. */
UCLASS()
class BESTSLAYER_API ABSEliteSoigneur : public ABSPlaySoigneur
{
	GENERATED_BODY()
public:
	ABSEliteSoigneur();
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Best Slayer|Élite") TObjectPtr<UBSEliteComponent> Elite;

protected:
	virtual void SetupFromData(const FBSEnemyData& InData) override;
	virtual bool IsWindupInterruptible() const override { return false; }
	virtual void OnPulse() override;
	virtual void OnDeath(bool bByDamage) override;
};

/** Sa flaque naît là où il s'écrase. */
UCLASS()
class BESTSLAYER_API ABSEliteVolant : public ABSPlayVolant
{
	GENERATED_BODY()
public:
	ABSEliteVolant();
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Best Slayer|Élite") TObjectPtr<UBSEliteComponent> Elite;

protected:
	virtual void SetupFromData(const FBSEnemyData& InData) override;
	virtual bool IsWindupInterruptible() const override { return false; }
	virtual void OnDiveLanded() override;
	virtual void OnDeath(bool bByDamage) override;
};

/** Deuxième entaille en travers de la première ; sa flaque naît au milieu du tracé. */
UCLASS()
class BESTSLAYER_API ABSEliteArpenteur : public ABSPlayArpenteur
{
	GENERATED_BODY()
public:
	ABSEliteArpenteur();
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Best Slayer|Élite") TObjectPtr<UBSEliteComponent> Elite;

protected:
	virtual void SetupFromData(const FBSEnemyData& InData) override;
	virtual bool IsWindupInterruptible() const override { return false; }
	virtual void OnStruckOut(const FVector& At) override;
	virtual void OnDeath(bool bByDamage) override;
};

/** Il encaisse plus avant de déborder. */
UCLASS()
class BESTSLAYER_API ABSEliteBourdon : public ABSPlayBourdon
{
	GENERATED_BODY()
public:
	ABSEliteBourdon();
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Best Slayer|Élite") TObjectPtr<UBSEliteComponent> Elite;

protected:
	virtual void SetupFromData(const FBSEnemyData& InData) override;
	virtual bool IsWindupInterruptible() const override { return false; }
	virtual void OnStruckOut(const FVector& At) override;
	virtual void OnDeath(bool bByDamage) override;
};

/** Plus large, plus loin. */
UCLASS()
class BESTSLAYER_API ABSEliteGlaneur : public ABSPlayGlaneur
{
	GENERATED_BODY()
public:
	ABSEliteGlaneur();
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Best Slayer|Élite") TObjectPtr<UBSEliteComponent> Elite;

protected:
	virtual void SetupFromData(const FBSEnemyData& InData) override;
	virtual bool IsWindupInterruptible() const override { return false; }
	virtual void OnStruckOut(const FVector& At) override;
	virtual void OnDeath(bool bByDamage) override;
};
