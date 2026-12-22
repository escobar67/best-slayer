#pragma once

#include "CoreMinimal.h"
#include "Hero/Common/BSHeroStats.h"
#include "Progression/BSItemCatalog.h"

class FBSFlatJson;

/**
 * Outils au-dessus de FBSHeroStats (Hero/Common/), portés de `stat_block.gd` (décomposition, durées en ticks),
 * `stat_catalog.gd` et `stat_formulas.gd`. Le calcul d'une stat reste à un seul endroit : FBSStatValue.
 */

/** Détail d'une stat pour l'interface. */
struct BESTSLAYER_API FBSStatBreakdown
{
	float Base = 0.f;
	float Value = 0.f;
	/** Un bonus de plus n'apporterait rien. */
	bool bAtCap = false;
	/** Une réduction de plus n'apporterait rien. */
	bool bAtFloor = false;
	/** Ce que les rendements décroissants retirent à la somme des bonus (≤ 0). */
	float SoftCapDelta = 0.f;
	TArray<FBSStatValue::FMod> Mods;
};

/** Une stat qui change si le joueur prend une carte. */
struct BESTSLAYER_API FBSStatDelta
{
	FString Stat;
	float Before = 0.f;
	float After = 0.f;
};

/** PV après un changement de PV max. */
struct BESTSLAYER_API FBSHealthChange
{
	float Current = 0.f;
	float Max = 0.f;
};

namespace BSStatTools
{
	/** Stat visée par une clé d'objet (`item_stat_map`) ; la clé elle-même si elle n'y est pas. */
	BESTSLAYER_API FString TargetStat(const FBSFlatJson& StatsJson, const FString& ItemKey);
	BESTSLAYER_API FBSStatBreakdown Breakdown(const FBSStatValue& Stat);
	/** Pose les stats d'un objet sous Source ; renvoie le nombre posé (clés inconnues dans OutUnknown). */
	BESTSLAYER_API int32 ApplyItem(FBSHeroStats& Stats, const FBSFlatJson& StatsJson, const FBSItemDef& Item, const FString& Source,
		TArray<FString>* OutUnknown = nullptr);
	/** Aperçu « avant → après » d'une carte, sans toucher au héros. Les stats inchangées (déjà au plafond) sont omises. */
	BESTSLAYER_API TArray<FBSStatDelta> Preview(const FBSHeroStats& Stats, const FBSFlatJson& StatsJson, const FBSItemDef& Item);

	/** F3 : part des dégâts retirée par l'armure, au plus 60 %. */
	BESTSLAYER_API float ArmorReduction(float Armor);
	/** F3 : PV effectifs. */
	BESTSLAYER_API float EffectiveHealth(float Health, float Armor);
	/** F4 : dégâts moyens, critiques compris. */
	BESTSLAYER_API float ExpectedDamage(float Damage, float CritChance, float CritDamage);
	/** F5 : un gain de PV max soigne d'autant ; une perte ne tue jamais (1 PV au moins). */
	BESTSLAYER_API FBSHealthChange ApplyMaxHealthChange(float Current, float OldMax, float NewMax);
}

/**
 * Modificateurs temporaires, comptés en ticks de simulation (60 par seconde). Chacun a sa source propre
 * (« <source>#<n> ») : deux bonus de la même source expirent chacun à son heure, comme dans Godot.
 */
class BESTSLAYER_API FBSTimedModifiers
{
public:
	/** Ticks ≤ 0 : refusé (un bonus permanent passe par FBSHeroStats::AddModifier). */
	bool Add(FBSHeroStats& Stats, const FString& Stat, EBSStatLayer Layer, float Value, const FString& Source, int32 Ticks);
	/** Une fois par tick ; renvoie le nombre de bonus expirés. */
	int32 Tick(FBSHeroStats& Stats);
	/** Retire tous les bonus temporaires de Source. */
	void RemoveSource(FBSHeroStats& Stats, const FString& Source);
	/** Ticks restants du plus long bonus de Source (0 : aucun). */
	int32 TicksLeft(const FString& Source) const;
	int32 Num() const { return Entries.Num(); }

private:
	struct FEntry { FString Source; FString Key; int32 Left = 0; };
	TArray<FEntry> Entries;
	int32 NextId = 1;
};
