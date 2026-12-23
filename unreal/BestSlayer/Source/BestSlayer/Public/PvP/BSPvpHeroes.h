#pragma once

#include "Combat/BSHittable.h"
#include "Components/ActorComponent.h"
#include "CoreMinimal.h"
#include "Match/BSMatchHeroes.h"
#include "PvP/BSDebordementRules.h"
#include "PvP/BSPvpDuel.h"
#include "BSPvpHeroes.generated.h"

DECLARE_DELEGATE_RetVal_TwoParams(FBSPvpDuelOutcome, FBSOnPvpDuel, int32 /*Victime*/, const FBSPvpDuelHit&);

/**
 * Ce qu'un héros du Débordement porte en plus de son kit : son emplacement, son équipe, et le chemin d'un coup de héros
 * adverse (portage de `pvp_hero_combat.gd`). Le directeur juge le coup (OnDuel) ; le kit de la victime le subit ensuite
 * comme un coup d'ennemi : esquive, garde et armure restent les siennes.
 */
UCLASS()
class BESTSLAYER_API UBSPvpHeroTag : public UActorComponent
{
	GENERATED_BODY()

public:
	/** Celui d'un acteur ; nullptr s'il n'est pas un héros du Débordement. */
	static UBSPvpHeroTag* Of(const AActor* Actor);

	int32 Slot = 0;
	EBSPvpTeam Team = EBSPvpTeam::Rouge;
	bool bBot = false;
	/** Brèches ouvertes et adversaire proche : le directeur le tient à jour. */
	bool bDuelNear = false;
	FBSOnPvpDuel OnDuel;
	/** Dégâts d'un coup de l'emplacement donné aux règles du duel (bonus rabotés, critique plafonné) ; vide : ceux du paquet. */
	TFunction<float(const FBSHitPacket& Packet, int32 AttackerSlot, bool bUltimate)> Weigh;

	/** Coup d'un autre héros ; rend les dégâts à afficher (0 : même équipe, Brèches fermées, esquivé ou plafonné). */
	int32 Take(const FBSHitPacket& Packet);
	bool CanBeHit() const;
	/** Emplacement du dernier héros adverse qui l'a blessé il y a moins de WindowS ; 0 : personne. */
	int32 LastFoe(float WindowS) const;
	/** Nouvelle vie : le passé est oublié. */
	void Forget();

private:
	/** Fraction de PV pas encore retirée : les kits comptent en entiers. */
	float Residue = 0.f;
	int32 FoeSlot = 0;
	double FoeAt = -1000.0;
	double CappedAt = -1000.0;

	/** Vrai si le kit ignorerait tout coup à cet instant (dash, protection). */
	bool IsUntouchable() const;
};

UCLASS()
class BESTSLAYER_API ABSPvpFantassin : public ABSMatchFantassin, public IBSHittable
{
	GENERATED_BODY()
public:
	ABSPvpFantassin();
	virtual int32 ReceiveHeroHit(const FBSHitPacket& Packet) override { return Badge->Take(Packet); }
	virtual bool CanReceiveHeroHit() const override { return Badge->CanBeHit(); }
	UPROPERTY(VisibleAnywhere, Category = "Best Slayer|PvP") TObjectPtr<UBSPvpHeroTag> Badge;
};

UCLASS()
class BESTSLAYER_API ABSPvpSevere : public ABSMatchSevere, public IBSHittable
{
	GENERATED_BODY()
public:
	ABSPvpSevere();
	virtual int32 ReceiveHeroHit(const FBSHitPacket& Packet) override { return Badge->Take(Packet); }
	virtual bool CanReceiveHeroHit() const override { return Badge->CanBeHit(); }
	UPROPERTY(VisibleAnywhere, Category = "Best Slayer|PvP") TObjectPtr<UBSPvpHeroTag> Badge;
};

UCLASS()
class BESTSLAYER_API ABSPvpDemain9 : public ABSMatchDemain9, public IBSHittable
{
	GENERATED_BODY()
public:
	ABSPvpDemain9();
	virtual int32 ReceiveHeroHit(const FBSHitPacket& Packet) override { return Badge->Take(Packet); }
	virtual bool CanReceiveHeroHit() const override { return Badge->CanBeHit(); }
	UPROPERTY(VisibleAnywhere, Category = "Best Slayer|PvP") TObjectPtr<UBSPvpHeroTag> Badge;
};

UCLASS()
class BESTSLAYER_API ABSPvpBreche : public ABSMatchBreche, public IBSHittable
{
	GENERATED_BODY()
public:
	ABSPvpBreche();
	virtual int32 ReceiveHeroHit(const FBSHitPacket& Packet) override { return Badge->Take(Packet); }
	virtual bool CanReceiveHeroHit() const override { return Badge->CanBeHit(); }
	UPROPERTY(VisibleAnywhere, Category = "Best Slayer|PvP") TObjectPtr<UBSPvpHeroTag> Badge;
};

namespace BSPvpHeroes
{
	/** Classe PvP d'un héros du jeu ; nullptr si l'identifiant est inconnu. */
	BESTSLAYER_API UClass* ClassFor(const FString& HeroId);
}
