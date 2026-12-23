#pragma once

#include "Bosses/Astrarique/BSPlayAstrarique.h"
#include "Bosses/BSCrapaud.h"
#include "Bosses/BSCrapaudEgg.h"
#include "Bosses/BSRecycleur.h"
#include "CoreMinimal.h"
#include "Game/BSPlayActors.h"
#include "BSMatchBosses.generated.h"

class UBSDangerZoneDecals;
class UBSMatchBody;
class UBSMatchCrapaudFx;
class UBSModelPresenter;
class UStaticMeshComponent;

/*
 * Les boss d'une partie, habillés : modèle ou silhouette de repli, zones de danger au sol, et les PV du créneau de
 * mi-parcours (UBSMatchBody::WantedHealth). Leur comportement reste celui des classes parentes.
 */

UCLASS()
class BESTSLAYER_API ABSMatchContremaitre : public ABSPlayContremaitre
{
	GENERATED_BODY()
public:
	ABSMatchContremaitre();
	UPROPERTY(VisibleAnywhere, Category = "Best Slayer|Présentation") TObjectPtr<UBSMatchBody> Stand;

protected:
	virtual void BeginPlay() override;
};

UCLASS()
class BESTSLAYER_API ABSMatchCrapaud : public ABSCrapaud
{
	GENERATED_BODY()
public:
	ABSMatchCrapaud();
	UPROPERTY(VisibleAnywhere, Category = "Best Slayer|Présentation") TObjectPtr<UBSModelPresenter> Model;
	UPROPERTY(VisibleAnywhere, Category = "Best Slayer|Présentation") TObjectPtr<UBSDangerZoneDecals> ZoneDecals;
	UPROPERTY(VisibleAnywhere, Category = "Best Slayer|Présentation") TObjectPtr<UBSMatchBody> Stand;
	UPROPERTY(VisibleAnywhere, Category = "Best Slayer|Présentation") TObjectPtr<UBSMatchCrapaudFx> Acid;

protected:
	virtual void BeginPlay() override;
};

UCLASS()
class BESTSLAYER_API ABSMatchRecycleur : public ABSGrandRecycleur
{
	GENERATED_BODY()
public:
	ABSMatchRecycleur();
	UPROPERTY(VisibleAnywhere, Category = "Best Slayer|Présentation") TObjectPtr<UBSModelPresenter> Model;
	UPROPERTY(VisibleAnywhere, Category = "Best Slayer|Présentation") TObjectPtr<UBSDangerZoneDecals> ZoneDecals;
	UPROPERTY(VisibleAnywhere, Category = "Best Slayer|Présentation") TObjectPtr<UBSMatchBody> Stand;

protected:
	virtual void BeginPlay() override;
};

UCLASS()
class BESTSLAYER_API ABSMatchAstrarique : public ABSPlayAstrarique
{
	GENERATED_BODY()
public:
	ABSMatchAstrarique();
	UPROPERTY(VisibleAnywhere, Category = "Best Slayer|Présentation") TObjectPtr<UBSMatchBody> Stand;

protected:
	virtual void BeginPlay() override;
	virtual void OnShattered() override;
};

/** Œuf de la Couvée visible : le modèle du jeu, qui gigote de plus en plus ; son cœur vert acide s'allume avant d'éclore. */
UCLASS()
class BESTSLAYER_API ABSMatchEgg : public ABSCrapaudEgg
{
	GENERATED_BODY()
public:
	virtual void Tick(float DeltaSeconds) override;

protected:
	virtual void BeginPlay() override;

private:
	UPROPERTY(Transient) TObjectPtr<UStaticMeshComponent> Hull;
	UPROPERTY(Transient) TObjectPtr<UStaticMeshComponent> Yolk;
	/** Vrai si Hull porte le modèle du jeu ; faux : sphère de repli. */
	bool bModel = false;
};

namespace BSMatchBosses
{
	/** Classe d'un boss du jeu ; nullptr s'il n'est pas porté dans cette version. */
	BESTSLAYER_API UClass* ClassFor(const FString& BossId);
}
