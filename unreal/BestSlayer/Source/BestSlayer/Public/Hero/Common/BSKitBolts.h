#pragma once

#include "CoreMinimal.h"
#include "Hero/Common/BSHeroWorld.h"

/**
 * Petits projectiles des kits du roster (GDD Héros & compétences R8), portés de `src/gameplay/player/kit_bolts.gd` :
 * flammèches du Sceau de braise, tessons du finisher et éclats de l'Éventail de Sévère. La logique les simule
 * (déplacement, collisions, touches) ; le composant ne fait que les afficher (Id stable, position, direction).
 * Aucun hasard : mêmes ennemis et mêmes positions ⇒ mêmes cibles et mêmes touches.
 *
 * Règles (identiques à Godot) :
 *  - les projectiles avancent dans l'ordre INVERSE de leur création (Godot parcourt la liste à l'envers) ;
 *  - tête chercheuse : tant que la cible vit, la direction vise ses pieds + 0,65 m et seule elle peut être frappée ;
 *  - sinon : l'ennemi touché le plus proche (pieds, distance 3D au point de départ du pas) ;
 *  - perçant : chaque ennemi une fois, le projectile continue ;
 *  - fin : première touche (non perçant), mur, ou portée épuisée.
 */
struct BESTSLAYER_API FBSKitBolt
{
	/** Identifiant stable (affichage), unique pour l'ensemble des projectiles d'un kit. */
	uint32 Id = 0;
	FVector Pos = FVector(0, 0, 0);
	/** Direction unitaire. */
	FVector Dir = FVector(1, 0, 0);
	/** Distance restante (m). */
	float Left = 6.f;
	float Speed = 0.f;
	/** Rayon de touche (m). */
	float Radius = 0.45f;
	float Damage = 0.f;
	float Knockback = 0.f;
	/** Étiquette Godot (« flammeche », « tesson », « eventail »). */
	FString Tag;
	/** Dégâts de compétence (× skill_damage_mult) ou d'attaque. */
	bool bSkill = false;
	bool bPiercing = false;
	/** Éventail : explose au premier contact (une seule fois, `bBlasted`). */
	bool bBlastOnContact = false;
	bool bBlasted = false;
	/** Éclat enflammé par un croissant posé (combo « ignited_shards »). */
	bool bIgnited = false;
	float BlastRadius = 1.5f;
	float BlastDamage = 0.f;
	/** Cible de la tête chercheuse (0 = aucune). */
	uint64 TargetId = 0;
	/** Ennemis déjà frappés (projectile perçant). */
	TArray<uint64> Hits;
};

/** Reçoit les touches et les fins des projectiles (le kit applique dégâts, braises, explosions). */
class BESTSLAYER_API IBSKitBoltHandler
{
public:
	virtual ~IBSKitBoltHandler() = default;
	/** `on_hit(enemy, bolt, origin)` : Origin = position du projectile au début du pas. */
	virtual void OnBoltHit(FBSKitBolt& Bolt, uint64 Enemy, const FVector& Origin) = 0;
	/** `on_end(bolt, position, struck)` : Struck = 0 sans cible (mur, portée). */
	virtual void OnBoltEnd(FBSKitBolt& Bolt, const FVector& Position, uint64 Struck) = 0;
};

class BESTSLAYER_API FBSKitBolts
{
public:
	/** Lance un projectile (copie de Proto) depuis Origin vers Direction ; renvoie son Id. */
	uint32 Spawn(const FVector& Origin, const FVector& Direction, const FBSKitBolt& Proto);
	/** Avance tous les projectiles de Dt secondes (ordre inverse, comme Godot). */
	void Tick(float Dt, IBSHeroWorld& World, IBSKitBoltHandler& Handler);
	/** Projectiles en vol (modifiables : les combos du kit changent leurs dégâts). */
	TArray<FBSKitBolt>& Active() { return Bolts; }
	const TArray<FBSKitBolt>& Active() const { return Bolts; }
	int32 Num() const { return Bolts.Num(); }
	void Clear() { Bolts.Reset(); }

	/**
	 * Cibles des flammèches (`ember_targets`) : Count ennemis vivants, d'abord ceux hors du sceau (du plus proche au plus
	 * loin de son centre, à plat), puis ceux dedans ; égalité : X Godot puis Z Godot (= Y puis −X Unreal). S'il y a
	 * moins d'ennemis que de flammèches, on recommence au premier.
	 */
	static void EmberTargets(const IBSHeroWorld& World, const TArray<uint64>& Enemies, const FVector& Zone, float ZoneRadius,
		int32 Count, TArray<uint64>& Out);
	/** Ouverture totale d'un éventail (degrés) : StepDeg × (Count − 1), au plus MaxDeg. */
	static float FanSpread(int32 Count, float StepDeg, float MaxDeg);
	/** Directions d'un éventail de Count projectiles centré sur Forward (à plat), ouvert de SpreadDeg au total. */
	static void Fan(const FVector& Forward, int32 Count, float SpreadDeg, TArray<FVector>& Out);

private:
	TArray<FBSKitBolt> Bolts;
	uint32 NextId = 1;
};
