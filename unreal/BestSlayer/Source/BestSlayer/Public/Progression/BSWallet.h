#pragma once

#include "CoreMinimal.h"

class FBSFlatJson;

/**
 * Portefeuille de partie d'un héros (GDD Monnaies & matériaux n° 20, règles 1, 4, 6, 8), porté de
 * `src/gameplay/economy/wallet.gd`. Modèle pur : plafonds et libellés viennent de `currencies.json`. Il ne tire aucun
 * hasard ; c'est l'autorité de la partie qui valide les transactions.
 *
 * Exemple :
 *   FBSWallet W(Config);
 *   const TArray<FBSResourceAmount> Surplus = W.Earn({{TEXT("gold"), 13}});
 *   FString Why; if (!W.Spend({{TEXT("gold"), 64}}, &Why)) { ... Why = « Il manque 11 or » }
 */

/** Une quantité d'une ressource (coût, gain, solde). L'ordre de la liste est gardé. */
struct BESTSLAYER_API FBSResourceAmount
{
	FString Id;
	int32 Amount = 0;
};

/** Une ressource (`currencies.json > resources`). */
struct BESTSLAYER_API FBSResourceDef
{
	FString Id;
	FString Label;
	/** Nom court des motifs de refus (« or », « os de rouille »). */
	FString Short;
	FString Color;
	FString Icon;
	FString Usage;
	int32 Cap = 0;
	bool bRare = false;
	/** XP rendue par unité au-delà du plafond. */
	double OverflowXp = 0.0;
};

/** Réglages du butin au sol (`currencies.json > pickup`), en mètres et secondes. */
struct BESTSLAYER_API FBSPickupTuning
{
	float MergeRadius = 2.5f;
	int32 MaxOnGround = 60;
	float Scatter = 0.9f;
	float Height = 0.5f;
	float MagnetAccel = 45.f;
	float MaxSpeed = 32.f;
	float CollectDistance = 0.6f;
	float GoldSize = 0.13f;
	float GoldSizePer10 = 0.02f;
	float GoldSizeMax = 0.3f;
	float MaterialSize = 0.2f;
	float RareSize = 0.27f;
	/** Éclat d'XP : taille de base, ajout par point, plafond (m). */
	float XpSize = 0.13f;
	float XpSizePerValue = 0.012f;
	float XpSizeMax = 0.24f;
	/** Le butin apparaît une fois le corps tombé (s). Attiré avant, il jaillit à côté du corps après EarlyDelay ; celui d'un boss, après BossDelay. */
	float RevealDelay = 0.9f;
	float EarlyDelay = 0.3f;
	float BossDelay = 1.f;
	float RevealTime = 0.35f;
	/** Garde au sol des objets qui flottent, et amplitude de leur flottement (m). */
	float Hover = 0.1f;
	float Bob = 0.04f;
	/** Force de la lueur d'un objet attiré. */
	float Lit = 2.2f;
	FString SoundGold;
	FString SoundMaterial;
	FString SoundRare;

	/** Taille d'un lot : l'or grossit avec la quantité (plafonné), les matériaux ont une taille fixe. */
	float DisplaySize(const FString& Resource, bool bRare, int32 Value) const;
};

struct BESTSLAYER_API FBSWalletConfig
{
	/** Dans l'ordre d'affichage (`order`, puis les ressources qui n'y sont pas). */
	TArray<FBSResourceDef> Resources;
	/** Dotation de départ. */
	TArray<FBSResourceAmount> Start;
	FBSPickupTuning Pickup;

	const FBSResourceDef* Find(const FString& Id) const;
	bool Load(const FBSFlatJson& Currencies, TArray<FString>& OutErrors);
};

/** Opérations sur les listes {id, quantité}. */
namespace BSResources
{
	BESTSLAYER_API int32 Get(const TArray<FBSResourceAmount>& List, const FString& Id);
	/** Ajoute à l'entrée existante, ou en crée une à la fin. */
	BESTSLAYER_API void Add(TArray<FBSResourceAmount>& List, const FString& Id, int32 Amount);
}

class BESTSLAYER_API FBSWallet
{
public:
	FBSWallet() = default;
	explicit FBSWallet(const FBSWalletConfig& InConfig) : Config(InConfig) { Reset(); }

	const FBSWalletConfig& GetConfig() const { return Config; }
	bool HasResource(const FString& Id) const { return Config.Find(Id) != nullptr; }
	/** Quantité détenue (0 pour une ressource inconnue). */
	int32 Amount(const FString& Id) const { return BSResources::Get(Amounts, Id); }
	int32 Cap(const FString& Id) const;
	/** Cumul gagné pendant la partie, dotation de départ exclue. */
	int32 Earned(const FString& Id) const { return BSResources::Get(EarnedTotals, Id); }
	const TArray<FBSResourceAmount>& All() const { return Amounts; }

	/** Crédite ; renvoie le surplus au-delà du plafond (à convertir en XP). Inconnues et quantités ≤ 0 ignorées. */
	TArray<FBSResourceAmount> Earn(const TArray<FBSResourceAmount>& Gains);
	/** XP rendue pour un surplus, arrondie au supérieur. */
	int32 OverflowXp(const TArray<FBSResourceAmount>& Surplus) const;

	bool CanAfford(const TArray<FBSResourceAmount>& Costs) const { return Refusal(Costs).IsEmpty(); }
	/** Motif lisible d'un refus (« Il manque 24 or et 1 ferrite »), vide si la dépense est possible. */
	FString Refusal(const TArray<FBSResourceAmount>& Costs) const;
	/** Dépense tout ou rien ; un refus ne change rien. */
	bool Spend(const TArray<FBSResourceAmount>& Costs, FString* OutReason = nullptr);

	/** Fixe une quantité, bornée par le plafond. */
	void SetAmount(const FString& Id, int32 Value);
	/** Début de partie : dotation de départ, cumul à zéro. */
	void Reset();
	/** Fin de partie : tout expire, le cumul gagné reste lisible. */
	void Clear();

	struct FSnapshot { TArray<FBSResourceAmount> Amounts; TArray<FBSResourceAmount> Earned; };
	FSnapshot Snapshot() const;
	/** Valeurs bornées, ressources inconnues ignorées. */
	void Restore(const FSnapshot& Data);

private:
	FBSWalletConfig Config;
	TArray<FBSResourceAmount> Amounts;
	TArray<FBSResourceAmount> EarnedTotals;
};
