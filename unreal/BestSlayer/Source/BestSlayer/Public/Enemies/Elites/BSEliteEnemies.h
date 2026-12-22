#pragma once

#include "CoreMinimal.h"
#include "Game/BSPlayActors.h"
#include "BSEliteEnemies.generated.h"

class UBSEliteComponent;

/*
 * Les quatre ennemis en version Élite (GDD IA ennemie R8, F3). Même cerveau, mêmes attaques et même modèle que l'ennemi de
 * base ; UBSEliteComponent change les valeurs, la taille et ajoute l'affixe. Préparation jamais interruptible (R7).
 * Choisir la classe par BSWaveWorld::ClassFor ; poser l'affixe avant FinishSpawning (BSWaveWorld::SpawnOrder le fait).
 */

UCLASS()
class BESTSLAYER_API ABSEliteFaucheur : public ABSPlayFaucheur
{
	GENERATED_BODY()
public:
	ABSEliteFaucheur();
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Best Slayer|Élite") TObjectPtr<UBSEliteComponent> Elite;

protected:
	virtual void SetupFromData(const FBSEnemyData& InData) override;
	virtual bool IsWindupInterruptible() const override { return false; }
	virtual void OnPhaseEntered(EBSEnemyPhase NewPhase) override;
	virtual void OnDeath(bool bByDamage) override;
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
