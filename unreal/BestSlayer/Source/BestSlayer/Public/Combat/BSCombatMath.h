#pragma once

#include "CoreMinimal.h"

/**
 * Calculs purs du combat (GDD Combat & dégâts, F1 à F9), portés de `src/gameplay/combat/combat_math.gd`.
 * Aucun objet Unreal, aucun hasard : le critique est tiré par l'appelant et passé en paramètre.
 * Les constantes sont celles du GDD Combat (codées en dur aussi côté Godot, `combat_math.gd`).
 */
namespace BSCombatMath
{
	/** Étourdissement d'un ennemi interrompu (ticks). */
	constexpr int32 StunTicks = 15;
	/** Décélération du recul (m/s²) : F5. */
	constexpr float KnockbackDecel = 30.f;
	/** Recul (m/s) à partir duquel une préparation ennemie est interrompue : F7. */
	constexpr float InterruptThreshold = 10.f;
	constexpr float MinAttackSpeed = 0.3f;
	constexpr float ArmorK = 100.f;
	constexpr float ArmorMax = 0.6f;
	/** Part du recul encaissée au plus par la résistance au recul. */
	constexpr float KnockbackResistMax = 0.8f;

	/** F1 : dégât final arrondi (au moins 1) ; 0 si la base est 0. Calcul en double, comme Godot (float 64 bits) : en 32 bits,
	 *  12,5 × 1,8 donnait 22,4999 → 22 au lieu de 23 (cas Godot de BSCombatGolden). */
	BESTSLAYER_API int32 ResolveDamage(double Base, double DamageStat, bool bCrit, double CritDamage, double Resistance, double Armor, bool bPhysical);

	/** F1 sans arrondi ni minimum. */
	BESTSLAYER_API float ResolveDamageExact(double Base, double DamageStat, bool bCrit, double CritDamage, double Resistance, double Armor, bool bPhysical);

	/** F3 : durée d'une phase d'attaque en ticks = max(1, arrondi(base / vitesse d'attaque)), vitesse ≥ 0,3. */
	BESTSLAYER_API int32 PhaseTicks(int32 BaseTicks, float AttackSpeed);

	/** F3 appliquée aux trois phases [préparation, active, récupération]. */
	BESTSLAYER_API TArray<int32> ScaledPhases(const TArray<int32>& Base, float AttackSpeed);

	/** Vitesse de recul réellement subie (m/s) après la résistance (bornée à 0,8). */
	BESTSLAYER_API float EffectiveKnockback(float Knockback, float Resist);

	/** F5 : distance parcourue par le recul (m). */
	BESTSLAYER_API float KnockbackDistance(float Knockback, float Resist);

	/** F7 : la préparation d'un ennemi est interrompue (jamais pour un Élite). */
	BESTSLAYER_API bool Interrupts(float Knockback, float Resist, bool bElite);

	/** F9 : la fin d'une micro-pause ne raccourcit jamais une pause en cours. */
	BESTSLAYER_API int32 HitstopEnd(int32 CurrentEndTick, int32 NowTick, int32 DurationTicks);
}
