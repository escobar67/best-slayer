#pragma once

#include "CoreMinimal.h"

class FBSFlatJson;

/**
 * Stats d'un héros par nom, portées de `src/gameplay/stats/stat_block.gd` (ADR-0008, GDD Stats & modificateurs F1, F2,
 * Multijoueur PVE F12). Logique pure : le catalogue vient de `stats.json > stats` (base, min, max, kind, soft_cap,
 * mult_soft_cap, mult_free_until), les objets passent par `stats.json > item_stat_map` (clé d'objet → stat et couche).
 *
 * Valeur (kind « normal ») : clamp((base + Σflat) × max(0, 1 + soft(Σadd, soft_cap)) × compress(Πmult), min, max).
 * Recharges : « cooldown » = base × clamp((1 + Σadd) × Πmult, 0,3 ; 2) ; « haste » = base × clamp(Πmult × h(Σadd), 0,3 ; 2).
 * Les sommes sont triées avant d'être faites : le résultat ne dépend pas de l'ordre d'ajout (comme Godot).
 */
enum class EBSStatLayer : uint8 { Flat, Add, Mult };

/** Une entrée du catalogue `stats.json > stats`. */
struct BESTSLAYER_API FBSStatDef
{
	FString Name;
	float Base = 0.f;
	float Min = -1e30f;
	float Max = 1e30f;
	/** « normal », « cooldown » ou « haste ». */
	FString Kind = TEXT("normal");
	float SoftCap = 0.f;
	float MultSoftCap = 0.f;
	float MultFreeUntil = 2.f;
};

/** Une stat et ses modificateurs. */
struct BESTSLAYER_API FBSStatValue
{
	struct FMod
	{
		EBSStatLayer Layer = EBSStatLayer::Add;
		float Value = 0.f;
		FString Source;
	};

	FBSStatDef Def;
	TArray<FMod> Mods;

	/** Valeur finale (bornée sauf pour les recharges, comme Godot). */
	float Get() const;
	/** Valeur avant les bornes. */
	float Raw() const;

	/** F12 : S / (1 + S / K) pour S > 0 et K > 0, sinon S. */
	static float SoftCapped(float SumAdd, float K);
	/** Couche mult : free + e / (1 + e / K) au-delà de free. */
	static float MultCompressed(float Prod, float K, float Free);
	/** Hâte : 1 / (1 − S) si S < 0, sinon 1 + S. */
	static float HasteFactor(float SumAdd);
	/**
	 * F1 bis (`combat_math.gd > chain_factor`) : facteur appliqué aux dégâts quand la chaîne dégâts × critique × compétence
	 * dépasse `damage_chain.free_until` : (free + e / (1 + e / K)) / chaîne, 1 en dessous.
	 */
	static float ChainFactor(float Chain, float Free, float K);
};

/** Stats d'un héros, par nom. */
class BESTSLAYER_API FBSHeroStats
{
public:
	static constexpr float CooldownMin = 0.3f;
	static constexpr float CooldownMax = 2.f;

	/** Catalogue lu dans `stats.json` aplati (FBSFlatJson) : toutes les entrées « stats.<nom>.base ». */
	void LoadCatalog(const FBSFlatJson& StatsJson);
	/** Ajoute ou remplace une entrée du catalogue (tests, héros sans fichier). */
	void Define(const FBSStatDef& Def);

	bool Has(const FString& Name) const { return Find(Name) != nullptr; }
	/** Valeur finale ; 0 si la stat n'existe pas. */
	float Get(const FString& Name) const;
	/** Valeur finale, Default si la stat n'existe pas. */
	float GetOr(const FString& Name, float Default) const;
	/** Entier arrondi (stats de compte : crescent_count_add, ember_count_add…). */
	int32 GetInt(const FString& Name) const { return FMath::RoundToInt(Get(Name)); }

	/** AddModifier accepterait-il ce modificateur ? La méta-progression (« meta: ») n'en fournit jamais (stat_block.gd). */
	bool CanModify(const FString& Name, const FString& Source) const { return Has(Name) && !Source.StartsWith(TEXT("meta:")); }
	/** Ajoute un modificateur ; faux si la stat est inconnue. */
	bool AddModifier(const FString& Name, EBSStatLayer Layer, float Value, const FString& Source);
	/** Retire tous les modificateurs d'une source (objet retiré, effet fini). */
	void RemoveSource(const FString& Source);

	/**
	 * Applique les stats d'un objet (`loot_items.json > items[i].stats`, clé → valeur) en suivant
	 * `stats.json > item_stat_map` (clé d'objet → stat, couche). Clé absente de la carte : couche « add » sur la stat
	 * du même nom si elle existe. Renvoie le nombre de modificateurs posés ; les clés inconnues vont dans OutUnknown.
	 */
	int32 ApplyItem(const FBSFlatJson& StatsJson, const TArray<FString>& Keys, const TArray<float>& Values,
		const FString& Source, TArray<FString>* OutUnknown = nullptr);

	const FBSStatValue* Find(const FString& Name) const;
	FBSStatValue* Find(const FString& Name);
	const TArray<FBSStatValue>& All() const { return Stats; }

	static bool ParseLayer(const FString& Text, EBSStatLayer& Out);

private:
	TArray<FBSStatValue> Stats;
};
