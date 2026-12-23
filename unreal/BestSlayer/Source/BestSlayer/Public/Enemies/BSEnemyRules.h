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
struct FBSEnemyData;

namespace BSEnemyRules
{
	constexpr int32 TicksPerSecond = 60;

	/**
	 * Vrai quand Elapsed (temps cumulé pas à pas, 1/60 s en float) a atteint Duration. Tolérance de 1/10 000 s : sans elle,
	 * l'erreur d'arrondi du cumul fait parfois durer une phase un tick de trop (0,8 s = 49 ticks au lieu de 48).
	 */
	BESTSLAYER_API bool Reached(float Elapsed, float Duration);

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
	 * Interruption sans condition de recul (Contre-temps de Demain-9, `enemy_base.gd > interrupt_windup`) : la cible doit
	 * préparer une attaque, et n'être ni Élite, ni boss (pas de squelette), ni en préparation non interruptible.
	 */
	BESTSLAYER_API bool CanInterruptWindup(bool bWindingUp, bool bElite, bool bBoss, bool bInterruptible);

	/**
	 * F4 : bouclier du Tank. Multiplicateur du dégât : (1 − Reduction) si le coup vient de face (angle au sol entre l'avant
	 * et la direction vers la source ≤ HalfAngleDeg), hors dégât de zone et bouclier levé ; sinon 1.
	 */
	BESTSLAYER_API float ShieldMultiplier(const FVector& Forward, const FVector& ToSource, bool bIsArea, bool bLowered, float HalfAngleDeg, float Reduction);

	/**
	 * Cône au sol (coup du Tank) : la cible est à moins de Reach (cm) et dans ±HalfAngleDeg autour de l'avant.
	 * La hauteur est ignorée ; une cible exactement au centre n'est pas dans le cône (pas de direction).
	 */
	BESTSLAYER_API bool InWedge(const FVector& Forward, const FVector& ToTarget, float Reach, float HalfAngleDeg);

	/** Qui est crédité des victimes d'une explosion de Pétard (enemy_rules.gd > blast_credit). */
	enum class EBlastCredit : uint8 { None, Killer, Pusher };

	/**
	 * Tué pendant la mèche : son tueur ; sinon le dernier héros qui l'a poussé, s'il l'a fait depuis moins de Window s ;
	 * sinon personne (les victimes ne comptent pas comme tuées par un héros).
	 */
	BESTSLAYER_API EBlastCredit BlastCredit(bool bKillerValid, bool bKilledDuringFuse, bool bPusherValid, float PushedAt, float Now, float Window);

	/**
	 * Cadence d'attaque (mutator_set.gd > apply_to_enemy) : récupération et intervalle de tir × Scale. Rien d'autre ne change,
	 * ni la préparation (le télégraphe reste lisible), ni rien du tout à 1.
	 */
	BESTSLAYER_API void ScaleAttackCooldown(FBSEnemyData& Data, float Scale);

	/** Le Pétard explose à sa mort seulement s'il est tué pendant sa mèche. */
	BESTSLAYER_API bool PetardExplodesOnDeath(bool bFuseLit, bool bKilledByDamage);
}
