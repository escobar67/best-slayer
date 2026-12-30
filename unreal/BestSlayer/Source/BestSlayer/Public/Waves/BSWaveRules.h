#pragma once

#include "CoreMinimal.h"
#include "Data/BSGameDataTypes.h"

/**
 * Règles pures des vagues (GDD design/gdd/vagues-et-apparitions.md ; reprise de wave_composer.gd, wave_schedule.gd,
 * wave_gates.gd). Le hasard vient des flux passés en paramètre : même graine, même partie.
 */
namespace BSWaveRules
{
	/** F1 — budget de la vague W : budget_base + budget_growth × (W − 1). Exemple (12 ; 1,3) : vague 3 → 14,6. */
	BESTSLAYER_API float Budget(int32 W, const FBSWaveData& Cfg);
	/** R12 — PV des ennemis apparus à la vague W : 1 + health_growth_per_wave × (W − 1). */
	BESTSLAYER_API float HealthMultiplier(int32 W, const FBSWaveData& Cfg);
	/** F8 — dégâts des ennemis apparus à la vague W : 1 + damage_growth_per_wave × (W − 1). */
	BESTSLAYER_API float DamageMultiplier(int32 W, const FBSWaveData& Cfg);
	/** F5 — plafond d'ennemis vivants à TMin minutes de partie (montée linéaire de start à end, plafonnée). */
	BESTSLAYER_API int32 MaxAlive(float TMin, const FBSWaveData& Cfg);
	/** Places libres : plafond − vivants − annoncés, jamais négatif. */
	BESTSLAYER_API int32 SpawnRoom(int32 Cap, int32 Alive, int32 Announced);
	/** Tirage pondéré : clés triées, une seule valeur du flux. NAME_None si aucun poids positif. */
	BESTSLAYER_API FName PickWeighted(const TMap<FName, float>& Weights, FRandomStream& Rng);
	/**
	 * F2 + R3 + R4 — file d'apparition de la vague W : achat pondéré (type_weights) des types débloqués (Unlock) jusqu'au
	 * budget, sans dépasser la part max d'un type (type_max_share), puis mélange (Fisher–Yates) dans le même flux.
	 * Costs : coût de chaque type (enemies.json > cost).
	 */
	BESTSLAYER_API TArray<FName> Compose(int32 W, const FBSWaveData& Cfg, const TMap<FName, int32>& Unlock,
		const TMap<FName, float>& Costs, FRandomStream& Waves);
	/** Plus grand écart d'angle (°) entre portes voisines vues du centre ; 360 pour une seule. */
	BESTSLAYER_API float WidestGapDeg(const TArray<FVector2D>& Points, const TArray<int32>& Ids);
	/**
	 * Tire N portes (indices triés) : pas celles de la vague précédente s'il en reste assez, à min_separation m les unes
	 * des autres si possible, et à 3 portes ou plus retirées jusqu'à pick_attempts fois tant qu'elles sont toutes d'un même
	 * côté (écart > max_gap_deg). Usable : portes utilisables (loin des héros) ; vide = toutes.
	 */
	BESTSLAYER_API TArray<int32> PickGates(const TArray<FVector2D>& Points, int32 N, const TArray<int32>& Previous,
		const FBSWaveData& Cfg, FRandomStream& Rng, const TArray<int32>& Usable = TArray<int32>());
}
