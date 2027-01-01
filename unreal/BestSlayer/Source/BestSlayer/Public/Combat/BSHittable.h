#pragma once

#include "CoreMinimal.h"
#include "Combat/BSHeroCombat.h"
#include "UObject/Interface.h"
#include "BSHittable.generated.h"

class AActor;

/**
 * Paquet d'un coup du héros (GDD Combat F1), porté de `damage_packet.gd`. La cible le résout elle-même
 * (armure, résistance, recul, interruption) avec BSCombatMath : c'est elle qui a l'autorité sur ses PV.
 */
struct BESTSLAYER_API FBSHitPacket
{
	/** Dégâts de base du coup (fiche du héros). */
	float BaseDamage = 0.f;
	/** Recul (m/s) avant la résistance de la cible. */
	float Knockback = 0.f;
	/** Point d'où part le coup (m) et direction du recul (à plat). */
	FVector From = FVector::ZeroVector;
	FVector Direction = FVector(1, 0, 0);
	EBSHitTag Tag = EBSHitTag::Combo;
	/** Critique ; la cible peut le retirer en résolvant le coup (duel du PvP, `combat.gd > hit`) : à relire après ReceiveHeroHit. */
	mutable bool bCrit = false;
	float CritDamage = 2.f;
	/** Multiplicateur de dégâts du héros (stats.json > damage_mult). */
	float DamageStat = 1.f;
	/** Coup de zone (onde de la plongée). */
	bool bArea = false;
	/** Première cible d'un coup renforcé par une esquive lue ; posé à l'annonce du coup, la cible ne le lit pas. */
	bool bEmpowered = false;
	/** Dégât physique (l'armure compte). */
	bool bPhysical = true;
	/**
	 * Étiquette libre du coup, propre au héros (Godot `damage_packet.gd > tag` : « couronne », « braise », « retour »,
	 * « pique », « echo »…). Vide par défaut : le Fantassin s'en tient à Tag.
	 */
	FName TagName;
	/**
	 * Type de dégâts comme dans les JSON du jeu (Godot `damage_packet.gd > type` : « physique », « feu », « foudre »,
	 * « faille »…), pour le code couleur de la présentation. Vide = non précisé (physique, comme avant).
	 */
	FName DamageType;
	/** Numéro de la frappe (FBSKitHit::Blow). La cible ne le lit pas. */
	int32 Blow = 0;
	TWeakObjectPtr<AActor> Source;
};

UINTERFACE(MinimalAPI, meta = (CannotImplementInterfaceInBlueprint))
class UBSHittable : public UInterface
{
	GENERATED_BODY()
};

/**
 * Ce que le héros peut frapper (ennemis, boss). À implémenter en C++ par chaque ennemi.
 * Sans cette interface, un acteur portant l'étiquette d'ennemi du composant reçoit les dégâts par TakeDamage
 * et le recul par LaunchCharacter (repli de la partie courte, sans armure).
 */
class BESTSLAYER_API IBSHittable
{
	GENERATED_BODY()

public:
	/** Applique le coup ; renvoie les dégâts finaux (0 = ignoré : mort, invulnérable, allié). */
	virtual int32 ReceiveHeroHit(const FBSHitPacket& Packet) = 0;

	/** Faux si la cible ne peut pas être touchée maintenant (mort, apparition). */
	virtual bool CanReceiveHeroHit() const { return true; }

	/** Même question pour un héros donné : en PvP, ni son équipe ni son propre Fanal ne sont des cibles. */
	virtual bool CanReceiveHitFrom(const AActor& Attacker) const { return CanReceiveHeroHit(); }

	/**
	 * Cible plus large qu'une capsule (Fanal du PvP) : point de sa surface face à From (cm), où poser l'impact.
	 * Faux, sans toucher à OutAt : la présentation le déduit de la capsule.
	 */
	virtual bool GetStrikePoint(const FVector& From, FVector& OutAt) const { return false; }

	/** Vrai pour une construction : l'impact donne de la pierre, jamais du sang. */
	virtual bool IsStone() const { return false; }
};
