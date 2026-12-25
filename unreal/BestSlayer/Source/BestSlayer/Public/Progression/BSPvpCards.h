#pragma once

#include "CoreMinimal.h"
#include "Progression/BSItemCatalog.h"

class FBSGameRng;
class IBSPvpNumbers;

/** Ce que l'offre de duel doit savoir du joueur. */
struct BESTSLAYER_API FBSPvpOfferRequest
{
	/** Héros de la plus grande équipe : certaines cartes demandent un allié. */
	int32 TeamSize = 1;
	int32 PityMisses = 0;
	int32 PityAfter = 0;
	/** Offres de suite où aucune carte spéciale n'était disponible. */
	int32 SpecialMisses = 0;
	/** Augments de kit proposables à ce héros, déjà triés de ceux qui n'apportent plus rien. */
	TArray<FBSItemDef> KitItems;
	double KitChance = 0.0;
};

/**
 * Cartes du Débordement (`pvp_items.json`, porté de `src/gameplay/items/pvp_items.gd`) : une offre de niveau = une carte
 * d'attaque, une de défense, une spéciale. Les stats cumulées ont un plafond : au-delà, la carte ne sort plus et la prise est
 * rognée au reste. Logique pure : le hasard vient du flux donné, dans le même ordre que Godot.
 *
 * Une carte d'ici a un id qui finit par « _pvp » ; une spéciale porte son nom de données dans `Special`.
 */
class BESTSLAYER_API FBSPvpCards
{
public:
	/** Faux et OutErrors rempli si le catalogue ne permet pas une offre entière. */
	bool Load(const IBSPvpNumbers& Json, TArray<FString>& OutErrors);

	/** Cartes au lieu des offres du solo (clé `actif` des réglages d'Unreal). */
	bool bOn = false;

	const FBSItemDef* Find(const FString& Id) const;
	static bool IsPvpId(const FString& ItemId) { return ItemId.EndsWith(TEXT("_pvp")); }
	/** Ce que lit l'adversaire quand le joueur prend cette carte ; vide si la carte n'est pas spéciale. */
	FString AnswerTo(const FString& Special) const;
	/** Nom affiché d'une carte spéciale. */
	FString NameOf(const FString& Special) const;
	/** Son image (chemin sous ui/) ; vide si la carte n'est pas spéciale. */
	FString EmblemOf(const FString& Special) const;

	/** Offre entière ; bOutSpecial faux : aucune spéciale n'était libre, une carte de base la remplace. */
	TArray<FBSItemDef> Roll(FBSGameRng& Rng, const FBSInventory& Owned, const TArray<FBSItemDef>& Picked, const FBSPvpOfferRequest& Ask, bool& bOutSpecial) const;
	/** Carte rognée au reste de ses plafonds. Exemple : +30 % de dégâts avec 75 % déjà pris, plafond 90 % → +15 %. */
	FBSItemDef Clamp(const FBSItemDef& Item, const TArray<FBSItemDef>& Picked) const;
	/** Reste avant le plafond de Stat ; négatif : stat sans plafond. */
	double RoomFor(const FString& Stat, const TArray<FBSItemDef>& Picked) const;

	struct FBase
	{
		FBSItemDef Item;
		bool bAttack = true;
	};
	struct FSpecial
	{
		FBSItemDef Item;
		FString Answer;
		int32 NeedsTeam = 1;
	};
	const TArray<FBase>& GetBase() const { return Base; }
	const TArray<FSpecial>& GetSpecials() const { return Specials; }

private:
	enum class EPlace : uint8 { Attack, Defense, Any };
	bool IsBase(const FString& Id) const;
	TArray<const FBSItemDef*> Pool(EPlace Place, const TArray<FBSItemDef>& Picked, const TArray<FString>& Taken, int32 MinRank) const;
	/** Rareté pondérée parmi celles de From (ou la plus proche de ForceRank), puis carte au hasard. Nul sans tirage si From est vide. */
	const FBSItemDef* Draw(FBSGameRng& Rng, const TArray<const FBSItemDef*>& From, int32 ForceRank = -1) const;
	int32 DrawRank(FBSGameRng& Rng) const;

	/** Triées par id, comme Godot les tire. */
	TArray<FBase> Base;
	TArray<FSpecial> Specials;
	TArray<FBSItemStat> Caps;
	int32 Weights[3] = {50, 35, 15};
	int32 FallbackAfter = 2;
	int32 KitMaxRank = 2;
	int32 SpecialPlace = 2;
};
