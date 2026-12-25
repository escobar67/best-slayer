#pragma once

// Ce que l'écran du Forgeron affiche, SANS moteur : valeurs « avant → après » d'une stat (hud_model.gd), lignes de la liste
// et objet montré (forge_shop_model.gd). Ne décide aucune règle : FBSWeaponForge reste seul juge des achats.

#include "CoreMinimal.h"
#include "Hero/Common/BSFlatJson.h"
#include "Items/BSItemsData.h"

class FBSMenuTexts;

/** Une valeur prête à lire, en morceaux : l'écran compare les nombres, jamais des textes. */
struct BESTSLAYER_API FBSForgeShown
{
	/** « 3,08 m », « ×1,25 », « 18 ». */
	FString Text;
	/** Précision entre parenthèses (armure : « −15 % » et « dégâts physiques »). */
	FString DetailHead;
	FString DetailTail;
	/** Nombre affiché (arrondi compris) et son unité, pour l'écart. */
	double Number = 0.0;
	FString Unit;
	/** Faux pour un multiplicateur « ×1,25 » : un écart « +0,25 » n'y dirait rien. */
	bool bHasDelta = false;
	/** Multiplicateur : l'écart se lit en part du gain. */
	bool bMult = false;
};

/** Effet d'un achat sur une stat. */
struct BESTSLAYER_API FBSForgeStatLine
{
	FString Label;
	FString Before;
	FString After;
	/** « +0,28 m » ; vide si les deux valeurs ne se comparent pas. */
	FString Delta;
	/** « −15 % → −21 % dégâts physiques » ; vide sans détail. */
	FString Detail;
	/** Détail de la valeur actuelle seule (amélioration déjà acquise). */
	FString DetailBefore;
	bool bValid = false;
};

/** Mesures du héros : « ×1,10 de portée » s'affiche « 3,08 m » (hud_model.gd > stat_context). */
class BESTSLAYER_API FBSForgeStatScales
{
public:
	/** HeroJson : `heroes/<id>.json` aplati ; PickupRadiusM : `progression.json > pickup_radius`. */
	void Load(const FBSFlatJson& HeroJson, float PickupRadiusM);

	struct FScale
	{
		FString Stat;
		double Mul = 1.0;
		double Add = 0.0;
		/** Format de remplacement (« m », « s », « int »…). */
		FString Format;
		double Floor = -1.0e30;
	};
	const FScale* Find(const FString& Stat) const;

private:
	TArray<FScale> Scales;
	void Put(const TCHAR* Stat, double Mul, double Add, const TCHAR* Format, double Floor = -1.0e30);
};

namespace BSForgeSheetModel
{
	/** Nombre à la française, au plus Decimals décimales et sans zéro inutile : 32 → « 32 », 7,8 → « 7,8 ». */
	BESTSLAYER_API FString Digits(double Value, int32 Decimals = 2);
	/** Valeur d'une stat dans ce format : mult, pct, int, num, armor, ou une unité (m, m/s, s, PV, pts). */
	BESTSLAYER_API FBSForgeShown Show(const FString& Format, double Value);
	BESTSLAYER_API FString Delta(const FBSForgeShown& Before, const FBSForgeShown& After);
	/**
	 * Effet de ces stats d'objet sur le héros, sur une copie : la première stat de la table qui change, ou à défaut la
	 * première visée. Times −1 : ce que le héros perd si l'objet part. bValid faux si aucune n'est connue du héros. Text traduit les clés « sheet.* ».
	 */
	BESTSLAYER_API FBSForgeStatLine Preview(const FBSItemStatMap& StatMap, const FBSHeroStats& Stats, const TArray<FBSItemStat>& ItemStats,
		const FBSForgeStatScales& Scales, const FBSMenuTexts& Texts, int32 Times = 1);

	/** Emblème d'un objet (chemin d'assets/ui) d'après `cards/card_art.json` : Unique, objet, pièce du kit, famille, repli. */
	BESTSLAYER_API FString ItemEmblem(const FBSFlatJson& CardArt, const FBSItemDef& Item);
}

/** Une ressource du prix ou de la bourse. */
struct BESTSLAYER_API FBSForgeCost
{
	FString Id;
	/** Chemin d'assets/ui. */
	FString Icon;
	int32 Need = 0;
	int32 Held = 0;
	bool IsMissing() const { return Held < Need; }
};

enum class EBSForgeRowKind : uint8
{
	Track,
	Mutation,
	/** Mutations encore fermées : une seule ligne. */
	Locked,
	Enchant,
	/** Dette de la Faille, relance de cartes (onglet de l'arme), objet à brûler (onglet des objets). */
	Debt,
	Reroll,
	Burn
};

struct BESTSLAYER_API FBSForgeSheetRow
{
	EBSForgeRowKind Kind = EBSForgeRowKind::Track;
	/** Demande à la forge : « track:<voie> », mutation ou bonus. Vide si la ligne est verrouillée. */
	FString Action;
	FString Id;
	/** Mutations d'un héros : celles d'une même paire s'excluent. */
	FString Pair;
	FString Label;
	FString Desc;
	/** Ce que ça coûte en plus du prix, dit dans la fiche. */
	FString Note;
	/** Mutation : sa contrepartie, courte ; vide sans contrepartie. */
	FString Toll;
	/** Dette : ce qu'elle donne, en trois mots, devant les PV max qu'elle prend. */
	FString Lead;
	/** Illustration (chemin d'assets/ui). */
	FString Art;
	FBSForgeStatLine Line;
	int32 Rank = 0;
	int32 Max = 0;
	/** Rang d'arme demandé (Locked). */
	int32 Required = 0;
	/** Voie maîtrisée, mutation active ou bonus posé. */
	bool bDone = false;
	TArray<FBSForgeCost> Cost;
	/** Phrase du refus ; vide si l'achat est possible. */
	FString Refusal;
	/** Fermée par une règle (arme au rang maximal, rang d'arme demandé) : gagner des matériaux n'y changerait rien. */
	bool bBarred = false;
	bool CanBuy() const { return !Action.IsEmpty() && !bDone && Refusal.IsEmpty(); }
};

/** Un objet détenu et ses bonus proposés (ou celui déjà posé). */
struct BESTSLAYER_API FBSForgeSheetItem
{
	FString Id;
	FString Name;
	FString RarityLabel;
	/** Place dans l'ordre des raretés, la plus commune à 0. */
	int32 RarityRank = 0;
	/** Couleur de rareté « #rrggbb ». */
	FString RarityColor;
	FString Emblem;
	int32 Count = 0;
	bool bEnchanted = false;
	TArray<FBSForgeSheetRow> Rows;
};

/** Tout ce que l'écran affiche. */
struct BESTSLAYER_API FBSForgeSheet
{
	FString HeroId;
	FString Weapon;
	int32 WeaponRank = 0;
	int32 WeaponMax = 0;
	TArray<FBSForgeSheetRow> Rows;
	/** Mutations propres au héros, par paires ; vide : l'onglet n'existe pas. */
	TArray<FBSForgeSheetRow> Mutations;
	int32 MutationsHeld = 0;
	int32 MutationMax = 0;
	/** Une mutation se paie tout de suite. */
	bool MutationReady() const
	{
		for (const FBSForgeSheetRow& Row : Mutations)
		{
			if (Row.CanBuy()) { return true; }
		}
		return false;
	}
	TArray<FBSForgeSheetItem> Items;
	/** Bourse, dans l'ordre d'affichage (Need = 0). */
	TArray<FBSForgeCost> Purse;
	int32 Sap = 0;

	/** Ligne à montrer : celle d'Action si elle existe encore, sinon la première encore ouverte, sinon la première. */
	static int32 Pick(const TArray<FBSForgeSheetRow>& List, const FString& Action);
	/** Objet à montrer : Id s'il est encore là, sinon le premier pas encore renforcé, sinon le premier ; −1 sans objet. */
	int32 PickItem(const FString& Id) const;
	/** Clé de la phrase de l'onglet Objets. */
	FString ItemsHint() const;
};
