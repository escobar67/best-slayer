#pragma once

#include "CoreMinimal.h"
#include "Hero/Common/BSHeroStats.h"
#include "Progression/BSItemCatalog.h"

/**
 * Pont entre les clés de stats d'objet (« damage_mult », « max_health_x »…) et les stats du héros, porté de
 * `src/gameplay/stats/stat_catalog.gd` (`stats.json > item_stat_map`, ADR-0008). Tout ce que Items/ pose sur un héros
 * passe par ici : objets, transformations, forge, enchantements.
 */
struct BESTSLAYER_API FBSItemStatTarget
{
	FString Key;
	FString Stat;
	EBSStatLayer Layer = EBSStatLayer::Add;
};

class BESTSLAYER_API FBSItemStatMap
{
public:
	/** Lit `item_stat_map` ; faux si la section manque ou si une couche est inconnue. */
	bool Load(const FBSFlatJson& StatsJson, TArray<FString>& OutErrors);

	const FBSItemStatTarget* Find(const FString& Key) const;
	/** Stat visée par la clé ; la clé elle-même si elle est inconnue (comme Godot). */
	FString StatOf(const FString& Key) const;

	/**
	 * Pose Times fois les stats d'un objet sous Source : valeur × Times (couches flat et add), valeur ^ Times (mult).
	 * Renvoie le nombre de modificateurs posés ; les clés inconnues sont ignorées et notées dans OutUnknown.
	 */
	int32 Apply(FBSHeroStats& Stats, const TArray<FBSItemStat>& ItemStats, const FString& Source, int32 Times = 1,
		TArray<FString>* OutUnknown = nullptr) const;
	/** Vrai si Source a déjà posé un modificateur sur l'une des stats de l'objet. */
	bool HasSource(const FBSHeroStats& Stats, const TArray<FBSItemStat>& ItemStats, const FString& Source) const;

	/** Stats F5 : PV après un changement de PV max. Le max qui monte rend la différence ; jamais sous 1. */
	static float HealthAfterMaxChange(float Current, float OldMax, float NewMax);

private:
	TArray<FBSItemStatTarget> Targets;
};
