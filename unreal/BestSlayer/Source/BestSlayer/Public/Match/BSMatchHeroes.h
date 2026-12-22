#pragma once

#include "CoreMinimal.h"
#include "Game/BSPlayableHero.h"
#include "Hero/Breche/BSBrecheCharacter.h"
#include "Hero/Demain9/BSDemain9Character.h"
#include "Hero/Severe/BSSevereCharacter.h"
#include "BSMatchHeroes.generated.h"

class UBSMatchBody;
class UBSMatchHeroRig;
class UBSModelPresenter;

/*
 * Les quatre héros jouables d'une partie : le personnage du kit, son volant (UBSMatchHeroRig : entrées, caméra, jauges),
 * son modèle (UBSModelPresenter, dès que presentation.json le décrit) et sa silhouette de repli (UBSMatchBody).
 */

UCLASS()
class BESTSLAYER_API ABSMatchFantassin : public ABSPlayableHero
{
	GENERATED_BODY()
public:
	ABSMatchFantassin();
	/** Protection après une réapparition (s) : aucun coup ne porte. */
	void Protect(float Seconds);
	virtual float ReceiveEnemyHit(const FBSEnemyHitPacket& Packet) override;
	UPROPERTY(VisibleAnywhere, Category = "Best Slayer|Partie") TObjectPtr<UBSMatchHeroRig> Rig;

private:
	double ProtectedUntil = -1.0;
};

UCLASS()
class BESTSLAYER_API ABSMatchSevere : public ABSSevereCharacter
{
	GENERATED_BODY()
public:
	ABSMatchSevere();
	UPROPERTY(VisibleAnywhere, Category = "Best Slayer|Partie") TObjectPtr<UBSMatchHeroRig> Rig;
	UPROPERTY(VisibleAnywhere, Category = "Best Slayer|Présentation") TObjectPtr<UBSModelPresenter> Model;
	UPROPERTY(VisibleAnywhere, Category = "Best Slayer|Présentation") TObjectPtr<UBSMatchBody> Stand;
};

UCLASS()
class BESTSLAYER_API ABSMatchDemain9 : public ABSDemain9Character
{
	GENERATED_BODY()
public:
	ABSMatchDemain9();
	UPROPERTY(VisibleAnywhere, Category = "Best Slayer|Partie") TObjectPtr<UBSMatchHeroRig> Rig;
	UPROPERTY(VisibleAnywhere, Category = "Best Slayer|Présentation") TObjectPtr<UBSModelPresenter> Model;
	UPROPERTY(VisibleAnywhere, Category = "Best Slayer|Présentation") TObjectPtr<UBSMatchBody> Stand;
};

UCLASS()
class BESTSLAYER_API ABSMatchBreche : public ABSBrecheCharacter
{
	GENERATED_BODY()
public:
	ABSMatchBreche();
	UPROPERTY(VisibleAnywhere, Category = "Best Slayer|Partie") TObjectPtr<UBSMatchHeroRig> Rig;
	UPROPERTY(VisibleAnywhere, Category = "Best Slayer|Présentation") TObjectPtr<UBSModelPresenter> Model;
	UPROPERTY(VisibleAnywhere, Category = "Best Slayer|Présentation") TObjectPtr<UBSMatchBody> Stand;
};

namespace BSMatchHeroes
{
	/** Classe d'un héros du jeu ; nullptr si l'identifiant est inconnu. */
	BESTSLAYER_API UClass* ClassFor(const FString& HeroId);
}
