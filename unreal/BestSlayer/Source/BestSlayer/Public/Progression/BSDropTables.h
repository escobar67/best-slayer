#pragma once

#include "CoreMinimal.h"
#include "Progression/BSItemCatalog.h"
#include "Progression/BSWallet.h"

class FBSFlatJson;
class FBSGameRng;

/** Ce qui change un tirage de butin. */
struct BESTSLAYER_API FBSDropContext
{
	int32 Wave = 0;
	/** Affixe de l'Élite tombé (« blinde », « rapide »…). */
	FString Affix;
	double Luck = 0.0;
	/** Part d'un joueur en coop (FBSDropTables::Divisor) ; 1 en solo. */
	double Divisor = 1.0;
};

/**
 * Tables de butin (GDD Monnaies & matériaux règle 2, F1, F2 ; Multijoueur PVE F9), portées de `drop_tables.gd` et
 * `match_server.gd > drop_divisor`. Sources : normal, elite, boss, short_wave (prime de fin de vague), chest.
 * Exemple : Roll(TEXT("elite"), {5, TEXT("blinde")}, Rng) → or 15, ferrite 1, cendre 1.
 */
class BESTSLAYER_API FBSDropTables
{
public:
	bool Load(const FBSFlatJson& Currencies, TArray<FString>& OutErrors);

	/** Cette source existe dans les données. */
	bool Has(const FString& Id) const { return Find(Id) != nullptr; }
	/** F1 : or d'un ennemi, qui monte avec la vague. */
	int32 GoldFor(double Base, int32 Wave) const;
	/** F2 : chance d'un matériau, augmentée par la Chance du héros. */
	double MaterialChance(double Base, double Luck) const;
	/** La prime de fin de vague s'applique à cette vague. */
	bool IsShortWaveRewarded(int32 Wave) const;
	/** Gains d'une source ; Rng nul : aucun matériau au hasard. Source inconnue : rien. */
	TArray<FBSResourceAmount> Roll(const FString& Source, const FBSDropContext& Context, FBSGameRng* Rng) const;
	/** F9 : Amount ÷ Divisor, arrondi au hasard pour que la moyenne soit juste. */
	static int32 Divided(int32 Amount, double Divisor, FBSGameRng* Rng);
	/** Diviseur d'une source pour Heroes joueurs. ScalePerPlayer : `arena_waves.json > coop_scale_per_player`. */
	double Divisor(const FString& Source, int32 Heroes, double ScalePerPlayer) const;

private:
	struct FGroup { FString Key; TArray<FBSResourceAmount> Amounts; };
	struct FSource
	{
		FString Id;
		double GoldBase = 0.0;
		int32 GoldFlat = 0;
		TArray<FBSResourceAmount> Guaranteed;
		TArray<FGroup> ByAffix;
		TArray<FGroup> ByWave;
		/** Triées par identifiant : l'ordre du JSON ne change pas les tirages. */
		TArray<FBSItemStat> Chances;
	};
	const FSource* Find(const FString& Id) const;

	TArray<FSource> Sources;
	TArray<int32> ShortWaves;
	TArray<FString> DividedSources;
	double GoldWaveGrowth = 0.0;
	double LuckFactor = 0.0;
	bool bDivideByScale = false;
};
