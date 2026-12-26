#pragma once

#include "Combat/BSHittable.h"
#include "Components/ActorComponent.h"
#include "CoreMinimal.h"
#include "Hero/Common/BSHeroHurtHooks.h"
#include "Match/BSMatchHeroes.h"
#include "PvP/BSDebordementRules.h"
#include "PvP/BSPvpDuel.h"
#include "PvP/BSPvpDuelGuard.h"
#include "BSPvpHeroes.generated.h"

DECLARE_DELEGATE_RetVal_TwoParams(FBSPvpDuelOutcome, FBSOnPvpDuel, int32 /*Victime*/, const FBSPvpDuelHit&);

class ABSEnemyBase;
class ABSMatchMarker;

/**
 * Ce qu'un héros du Débordement porte en plus de son kit : son emplacement, son équipe, et le chemin d'un coup de héros
 * adverse (portage de `pvp_hero_combat.gd`). Le directeur juge le coup (OnDuel) ; le kit de la victime le subit ensuite
 * tel quel. Ses protections face aux héros (FBSPvpDuelGuard) ne sont pas celles de son kit, réservées aux monstres.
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
	/** Brèches ouvertes : les coups entre héros comptent, à toute portée. Le directeur le tient à jour. */
	bool bDuelOpen = false;
	/** Le coup en cours est celui d'un joueur distant, jugé dans la Brèche qu'il voyait (FBSNetHostWorld::PlayPast). */
	bool bSeenOpen = false;
	FBSOnPvpDuel OnDuel;
	/** Dégâts d'un coup de l'emplacement donné aux règles du duel (bonus rabotés, critique plafonné, coup renforcé par une esquive lue) ; vide : ceux du paquet. */
	TFunction<float(const FBSHitPacket& Packet, int32 AttackerSlot, bool bUltimate, bool bEmpowered)> Weigh;

	/** PV max que ce héros doit à ses objets (BSPvpDuel::ItemHealth) ; vide : aucun. */
	TFunction<float()> ItemHealth;

	/** Partie menée ailleurs : ce que vaut un coup ici (0 : rien de montré), sans dégâts ; l'hôte juge. Vide : partie jouée ici. */
	TFunction<int32(const FBSHitPacket&)> Mirror;
	/** Règles du duel, posées par le directeur. */
	FBSPvpCombatConfig Rules;
	/** Éclats de la protection au retour : ils s'éteignent avec elle. */
	TWeakObjectPtr<ABSMatchMarker> GuardMark;
	/** Un pas de partie : protections, jauge, recharge du dash et soins de ce mode. */
	void Watch(int32 InTick);

	/** Coup d'un autre héros ; rend les dégâts à afficher (0 : même équipe, Brèches fermées, esquivé ou plafonné). */
	int32 Take(const FBSHitPacket& Packet);
	bool CanBeHit() const;
	/** Vrai si Attacker est un héros de l'autre équipe et qu'un coup peut compter. */
	bool CanBeHitBy(const AActor& Attacker) const;
	/** Emplacement du héros adverse dont le coup l'a mis à terre ; 0 : monstre, boss ou chute. */
	int32 KilledBy() const { return Credit.Slot; }
	/** Coup de grâce d'un objet de duel, porté par l'emplacement donné. Vrai si le héros tombe ; faux s'il esquive, revient ou garde un souffle. */
	bool Finish(int32 BySlot, AActor& By);
	/** Onde d'un objet de duel : ouvre la garde, coupe le geste, repousse, retire Damage PV sans tuer. Control rend l'étourdissement permis. Faux s'il l'esquive. */
	bool Break(int32 BySlot, AActor& By, const FVector& From, float SpeedMS, float Damage, TFunctionRef<int32(int32)> Control);
	/** Nouvelle vie : le passé est oublié, il est protégé jusqu'à sa première attaque. */
	void Forget();
	/** Il tombe : une part de sa jauge d'ultime est perdue. */
	void Fall();

private:
	/** Gerbe grise, à cadence bornée : le coup a touché, mais n'a rien pris. */
	void ShowDenied(const FVector& FromCm);

	/** Fraction de PV pas encore retirée : les kits comptent en entiers. */
	float Residue = 0.f;
	/** Dégâts bruts qui l'accompagnent : la garde de Brèche en remplit son rempart. */
	float ResidueBase = 0.f;
	FBSPvpDuelGuard Guard;
	int32 Tick = 0;
	FBSPvpKoCredit Credit;
	double CappedAt = -1000.0;
};

UCLASS()
class BESTSLAYER_API ABSPvpFantassin : public ABSMatchFantassin, public IBSHittable
{
	GENERATED_BODY()
public:
	ABSPvpFantassin();
	virtual int32 ReceiveHeroHit(const FBSHitPacket& Packet) override { return Badge->Take(Packet); }
	virtual bool CanReceiveHeroHit() const override { return Badge->CanBeHit(); }
	virtual bool CanReceiveHitFrom(const AActor& Attacker) const override { return Badge->CanBeHitBy(Attacker); }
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
	virtual bool CanReceiveHitFrom(const AActor& Attacker) const override { return Badge->CanBeHitBy(Attacker); }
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
	virtual bool CanReceiveHitFrom(const AActor& Attacker) const override { return Badge->CanBeHitBy(Attacker); }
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
	virtual bool CanReceiveHitFrom(const AActor& Attacker) const override { return Badge->CanBeHitBy(Attacker); }
	UPROPERTY(VisibleAnywhere, Category = "Best Slayer|PvP") TObjectPtr<UBSPvpHeroTag> Badge;
};

namespace BSPvpHeroes
{
	/** Classe PvP d'un héros du jeu ; nullptr si l'identifiant est inconnu. */
	BESTSLAYER_API UClass* ClassFor(const FString& HeroId);
	/** L'explosion d'un envoi épargne l'équipe qui l'a payé (GDD D5). */
	BESTSLAYER_API void SpareSender(ABSEnemyBase& Enemy, EBSPvpTeam Sender);
	/** Branche ou retire un modificateur de coups reçus sur le corps d'un héros, quel que soit son kit. */
	BESTSLAYER_API void Hook(const AActor& Hero, IBSHeroHurtHook& Hook, int32 Order, bool bOn);
	/** Ouvre la garde et le bélier de Brèche ; sans effet sur les autres. */
	BESTSLAYER_API void BreakGuard(const AActor& Hero);
}
