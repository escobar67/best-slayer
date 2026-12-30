#pragma once

#include "CoreMinimal.h"

/**
 * Monde vu par la logique pure d'un héros du roster (Sévère, Demain-9, Brèche) : interface injectée, sans aucun objet
 * Unreal. Le composant Unreal du héros l'implémente avec de vraies requêtes de collision ; les tests cloud avec un faux
 * monde (cibles = cylindres). Mètres, Z en haut, lacet Unreal (angle positif = à droite).
 *
 * Portage de `src/gameplay/combat/hit_query.gd` (disc, sweep, wedge, box), de `Combat.hit` (le coup) et des
 * `_clip_path` / `_floor_point` des kits (`roster_kit.gd`). Les cibles sont des identifiants opaques (uint64).
 *
 * Déterminisme : les requêtes rendent leurs cibles triées par distance croissante au centre (ou au départ du trajet),
 * puis par identifiant ; la logique ne dépend jamais de l'ordre interne du moteur.
 */

/** Un coup porté par le héros (Godot `damage_packet.gd`). */
struct BESTSLAYER_API FBSKitHit
{
	/** Dégâts de base, multiplicateurs du héros déjà compris (skill_damage_mult pour une compétence). */
	float Damage = 0.f;
	/** Recul (m/s) loin de From. */
	float Knockback = 0.f;
	/** Origine du coup (m) : le recul part de là. */
	FVector From = FVector(0, 0, 0);
	/** Étiquette libre du coup (Godot `tag` : « couronne », « braise », « retour », « pique »…). */
	FString Tag;
	/** Type de dégâts (Godot `type` : « physique », « feu », « foudre », « faille »). */
	FString DamageType = TEXT("physique");
	/** Coup de zone (Godot `area` : ignoré par le bouclier du Tank). */
	bool bArea = false;
	/** Dégâts de compétence ou d'ultime (et non du combo) : la jauge d'ultime ne compte pas l'ultime (étiquettes). */
	bool bSkill = false;
	/** Le composant tire le critique (flux du héros) ; faux pour les zones, projectiles d'augments et ondes. */
	bool bCanCrit = false;
	/** Coup du combo de base, au rythme de la vitesse d'attaque (Godot `cadenced`). */
	bool bCadenced = false;
	/** Étourdissement infligé (s), 0 = aucun (Godot `stun` des impacts de Brèche). */
	float StunSeconds = 0.f;
	/**
	 * Part « compétence » de la chaîne des multiplicateurs (Godot `chain_extra` : skill_damage_mult pour une compétence,
	 * 1 sinon). Le composant compresse dégâts × critique × ChainExtra au-dessus de `stats.json > damage_chain`
	 * (FBSStatValue::ChainFactor) avant de passer le paquet à la cible.
	 */
	float ChainExtra = 1.f;
	/**
	 * Numéro de la frappe, donné par le kit : le même pour tous les ennemis qu'elle touche, au contact ou en vol ; positif
	 * pour un coup du combo, négatif pour une ruée, 0 pour tout le reste. Les effets « tous les N coups » comptent ces numéros.
	 */
	int32 Blow = 0;
};

/** Ce que le coup a produit chez la cible (dégâts finaux, critique pour le palier d'impact, mort pour gain_kill). */
struct BESTSLAYER_API FBSKitHitResult
{
	/** Dégâts finaux (0 = ignoré : morte, invulnérable, alliée). */
	int32 Final = 0;
	bool bCrit = false;
	/** La cible est morte de ce coup. */
	bool bKilled = false;
	/** Le coup a interrompu une préparation de la cible (gain « interrupt » de la jauge, Combat.events().interrupted). */
	bool bInterrupted = false;
};

class BESTSLAYER_API IBSHeroWorld
{
public:
	virtual ~IBSHeroWorld() = default;

	/** Trajet de From vers To arrêté au premier mur (To si le chemin est libre). */
	virtual FVector ClipPath(const FVector& From, const FVector& To) const = 0;
	/** Point du sol sous P (P si aucun sol trouvé). */
	virtual FVector FloorPoint(const FVector& P) const = 0;
	/** Même chose jusqu'à Depth mètres plus bas (visée au sol depuis une hauteur). Par défaut : FloorPoint. */
	virtual FVector FloorPointWithin(const FVector& P, float Depth) const { return FloorPoint(P); }

	/** Ennemis dans le cylindre de rayon Radius posé sur CenterFeet (hauteur de `hit_query.gd > disc`, 2,4 m). */
	virtual void QueryDisc(const FVector& CenterFeet, float Radius, TArray<uint64>& Out) const = 0;
	/** Ennemis touchés par une capsule balayée de From à To (rayon Radius) : rien ne passe entre deux ticks. */
	virtual void QuerySweep(const FVector& From, const FVector& To, float Radius, TArray<uint64>& Out) const = 0;
	/** Ennemis dans le secteur devant OriginFeet (axe Dir à plat, portée Reach, demi-angle), bande de −0,4 à 2,2 m. */
	virtual void QueryWedge(const FVector& OriginFeet, const FVector& Dir, float Reach, float HalfAngleDeg, TArray<uint64>& Out) const = 0;
	/**
	 * Secteur incliné vers le viseur (Godot `wedge(..., pitch, pivot_height)` des coups au corps à corps) : PitchDeg positif
	 * = vers le haut, autour du pivot à PivotHeight au-dessus des pieds. Par défaut, le secteur à plat ; le composant la
	 * surcharge avec BSHitGeometry::PitchedWedgeHits.
	 */
	virtual void QueryWedgePitched(const FVector& OriginFeet, const FVector& Dir, float Reach, float HalfAngleDeg, float PitchDeg,
		float PivotHeight, TArray<uint64>& Out) const
	{
		QueryWedge(OriginFeet, Dir, Reach, HalfAngleDeg, Out);
	}
	/** Ennemis dans la boîte qui part de OriginFeet le long de Dir (à plat) sur Length, demi-largeur HalfWidth. */
	virtual void QueryBox(const FVector& OriginFeet, const FVector& Dir, float Length, float HalfWidth, TArray<uint64>& Out) const = 0;

	/** Pieds de la cible (m) ; faux si elle n'existe plus. */
	virtual bool TargetFeet(uint64 Id, FVector& OutFeet) const = 0;
	/** Centre du corps de la cible (m) : choix de cibles en distance 3D, visée des tirs à tête chercheuse. */
	virtual bool TargetCenter(uint64 Id, FVector& OutCenter) const = 0;
	/** Faux si la cible est morte ou a disparu. */
	virtual bool IsAlive(uint64 Id) const = 0;
	/** La cible est un héros adverse (Débordement). */
	virtual bool IsHero(uint64 Id) const { return false; }
	/** La cible prépare une attaque (télégraphe en cours : Contre-temps de Demain-9). */
	virtual bool IsWindingUp(uint64 Id) const = 0;
	/**
	 * Interrompt la préparation de la cible (Godot `enemy_base.interrupt_windup`) : faux si elle ne préparait rien, si
	 * c'est une élite, si elle n'a pas de squelette ou n'est pas interruptible. Vrai = gain « interrupt » de la jauge.
	 */
	virtual bool InterruptWindup(uint64 Id) = 0;

	/** Applique un coup ; la cible le résout elle-même (armure, résistance, recul, interruption). */
	virtual FBSKitHitResult ApplyHit(uint64 Id, const FBSKitHit& Hit) = 0;
	/** Étourdit la cible Seconds secondes (Godot `stun`). */
	virtual void Stun(uint64 Id, float Seconds) = 0;
	/** Attire la cible vers Center (m) à Strength m/s (Citadelle de Brèche). */
	virtual void PullToward(uint64 Id, const FVector& Center, float Strength) = 0;

	/** Orbes ennemies (étiquette « EnemyProjectile ») croisées par la capsule From → To. */
	virtual void QueryProjectiles(const FVector& From, const FVector& To, float Radius, TArray<uint64>& Out) const = 0;
	/** Orbes ennemies dans un secteur (renvoi par un coup d'épée, `hero_attack.gd > deal_hits`). Par défaut : aucune. */
	virtual void QueryProjectilesWedge(const FVector& OriginFeet, const FVector& Dir, float Reach, float HalfAngleDeg,
		TArray<uint64>& Out) const
	{
	}
	/** Renvoie l'orbe Id dans la direction Dir (à elle de devenir un tir du héros) ; faux si elle n'est plus là. */
	virtual bool ReflectProjectile(uint64 Id, const FVector& Dir) = 0;
	/** Détruit les orbes ennemies dans la boîte (Bastion de Brèche) ; renvoie le nombre détruit. */
	virtual int32 BlockProjectilesInBox(const FVector& OriginFeet, const FVector& Dir, float Width, float HalfThickness) = 0;

	/**
	 * Déplace le héros de Delta (m) avec collisions (Godot `move_and_collide`) ; renvoie le point atteint. Sert aux
	 * déplacements imposés par un kit : Aller-retour, retour à l'ancre, pas de l'ultime de Demain-9.
	 */
	virtual FVector MoveHero(const FVector& Delta) = 0;

	/**
	 * Tirage pseudo-aléatoire dans [0 ; 1[ du flux du héros (critiques, choix au hasard). Le composant le tire d'un flux
	 * graine par partie ; les tests cloud d'une suite fixe : les parties restent déterministes.
	 */
	virtual float RandomUnit() = 0;

	/** Vrai si rien ne coupe la ligne de A à B (Godot : `_clip_path(a, b) == b`). */
	bool HasClearLine(const FVector& A, const FVector& B) const
	{
		const FVector C = ClipPath(A, B);
		return (C - B).SizeSquared() < 1e-6;
	}
};
