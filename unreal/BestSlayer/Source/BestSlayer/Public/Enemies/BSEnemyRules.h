#pragma once

#include "CoreMinimal.h"
#include "BSEnemyRules.generated.h"

/**
 * Phases communes des ennemis (GDD IA ennemie, « States and Transitions », repris de enemy_phases.gd).
 * Apparition → Déplacement → Préparation → Active → Récupération → Déplacement…, Étourdi et Mort depuis toute phase vivante.
 */
UENUM(BlueprintType)
enum class EBSEnemyPhase : uint8
{
	Spawn,
	Move,
	Windup,
	Active,
	Recover,
	Stunned,
	Dead
};

/** Règles pures des ennemis (logique sans acteur, testée) : mêmes formules que le jeu Godot. */
namespace BSEnemyRules
{
	constexpr int32 TicksPerSecond = 60;

	/** Vrai si la transition From → To est permise (table de enemy_phases.gd). */
	BESTSLAYER_API bool CanTransition(EBSEnemyPhase From, EBSEnemyPhase To);

	/** Phase où l'ennemi agit de lui-même (ni apparition, ni étourdi, ni mort). */
	BESTSLAYER_API bool IsActing(EBSEnemyPhase Phase);

	/** R11 : tick de décision tous les Interval ticks, comptés depuis l'apparition (répartit les ennemis). */
	BESTSLAYER_API bool IsDecisionTick(int32 TicksAlive, int32 Interval);

	/**
	 * F2 : durée de préparation (s), arrondie au tick : max(base × affixe × (1 + U), plancher MinTelegraph).
	 * U est déjà tiré dans [−jitter ; +jitter] par le flux déterministe de l'IA.
	 */
	BESTSLAYER_API float PrepDuration(float Base, float AffixMult, float U, float MinTelegraph);

	/** R7 : le coup annule la préparation si K × (1 − kr) ≥ seuil (ni Élite, ni préparation non interruptible). */
	BESTSLAYER_API bool Interrupts(bool bInWindup, float Knockback, float KnockbackResist, bool bElite, bool bInterruptible, float Threshold);

	/**
	 * F4 : bouclier du Tank. Multiplicateur du dégât : (1 − Reduction) si le coup vient de face (angle au sol entre l'avant
	 * et la direction vers la source ≤ HalfAngleDeg), hors dégât de zone et bouclier levé ; sinon 1.
	 */
	BESTSLAYER_API float ShieldMultiplier(const FVector& Forward, const FVector& ToSource, bool bIsArea, bool bLowered, float HalfAngleDeg, float Reduction);

	/** Le Pétard explose à sa mort seulement s'il est tué pendant sa mèche. */
	BESTSLAYER_API bool PetardExplodesOnDeath(bool bFuseLit, bool bKilledByDamage);
}
