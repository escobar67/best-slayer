#pragma once

#include "CoreMinimal.h"

class FBSFlatJson;

/**
 * Catalogue des objets et des augments de kit, lu dans `loot_items.json` (GDD Objets & raretés), porté de
 * `src/gameplay/progression/item_database.gd`. Logique pure : ajouter ou équilibrer un objet se fait dans le JSON.
 */

/** Une stat d'objet, dans l'ordre du JSON (la clé passe par `stats.json > item_stat_map`). */
struct BESTSLAYER_API FBSItemStat
{
	FString Key;
	/** En double, corrigée du passage en float (BSProgressionNum::Exact) : 0,1 vaut 0,1 comme dans Godot. */
	double Value = 0.0;
};

/** Un objet du catalogue, ou un Unique généré en partie (id « unique:<emplacement>:<n> »). */
struct BESTSLAYER_API FBSItemDef
{
	FString Id;
	FString Name;
	/** `commun`, `rare`, `super_rare`, `epique`, `legendaire`, `unique`. */
	FString Rarity;
	FString Description;
	TArray<FBSItemStat> Stats;
	/** Famille (`puissance`, `cadence`…) ; vide sans famille. */
	FString Family;
	/** Seconde famille d'une carte croisée ; vide sur une carte simple. */
	FString With;
	/** Illustration propre (chemin relatif à assets/ui) ; vide : assets/ui/cards/card_art.json décide. */
	FString Emblem;
	/** Effet spécial (`twin_boomerang`…) ; vide sans effet. */
	FString Special;
	/** Exemplaires au plus par joueur ; 0 = sans limite. */
	int32 MaxStacks = 0;
	/** Héros auquel l'objet est réservé ; vide = tous. */
	FString Hero;
	/** Pièce du kit modifiée (`attack`, `skill`, `ultimate`, `passive`) ; vide hors augment. */
	FString Kit;
	/** Budget tiré pour un Unique (0 sinon). */
	int32 Budget = 0;

	bool IsValid() const { return !Id.IsEmpty(); }
	/** Augment de kit : réservé à un héros ET déclare la pièce modifiée. */
	bool IsKitItem() const { return !Hero.IsEmpty() && !Kit.IsEmpty(); }
	/** Carte croisée : proposée quand le joueur possède déjà les deux familles, et comptée dans les deux. */
	bool IsBlend() const { return !Family.IsEmpty() && !With.IsEmpty(); }
	bool InFamily(const FString& Wanted) const { return !Wanted.IsEmpty() && (Family == Wanted || With == Wanted); }
	bool IsUnique() const { return Rarity == TEXT("unique"); }
	bool HasStat(const FString& Key) const;
	/** 0 (commun) à 5 (unique) ; −1 si la rareté est inconnue. */
	int32 RarityRank() const;
};

/** Objets possédés : {id, exemplaires}, dans l'ordre de la première prise. */
struct BESTSLAYER_API FBSInventory
{
	struct FEntry { FString Id; int32 Count = 0; };
	TArray<FEntry> Entries;

	int32 Count(const FString& Id) const;
	/** Ajoute N exemplaires et renvoie le nouveau total. */
	int32 Add(const FString& Id, int32 N = 1);
	/** Uniques possédés (ids « unique:… »). */
	int32 UniquesOwned() const;
	void Reset() { Entries.Reset(); }
};

struct BESTSLAYER_API FBSRarityDef
{
	FString Id;
	FString Label;
	FString Color;
	double Weight = 0.0;
};

/** Affinités d'un héros : poids d'une famille dans le tirage (GDD R13, F6). */
struct BESTSLAYER_API FBSHeroAffinity
{
	struct FEntry { FString Family; double Weight = 1.0; };
	FString Hero;
	TArray<FEntry> Families;

	/** Poids borné à [0,25 ; 3] ; 1 sans famille ou famille absente. */
	double WeightOf(const FString& Family) const;
	/** Poids d'un objet ; une carte croisée prend la moyenne de ses deux familles. */
	double WeightOf(const FBSItemDef& Item) const;
};

/** Couple clé → texte (libellés, restrictions de héros). */
struct BESTSLAYER_API FBSTextPair
{
	FString Key;
	FString Value;
};

class BESTSLAYER_API FBSItemCatalog
{
public:
	static constexpr int32 RarityCount = 6;
	/** Identifiant d'une rareté par rang ; vide hors bornes. */
	static FString RarityId(int32 Rank);
	static int32 RarityRank(const FString& Id);

	/** Remplit le catalogue depuis `loot_items.json` aplati ; faux si une donnée obligatoire manque (OutErrors). */
	bool Load(const FBSFlatJson& LootItems, TArray<FString>& OutErrors);

	TArray<FBSItemDef> Items;
	/** Cartes du Débordement (FBSPvpCards) : trouvées par Find, jamais tirées par les offres du solo. */
	TArray<FBSItemDef> DuelItems;
	/** Toujours RarityCount entrées, de commun à unique. */
	TArray<FBSRarityDef> Rarities;
	TArray<FBSHeroAffinity> Affinities;
	/** Effet spécial → seul héros qui peut l'avoir. */
	TArray<FBSTextPair> SpecialHeroes;
	TArray<FBSTextPair> StatLabels;
	TArray<FBSTextPair> SpecialLabels;
	TArray<FBSTextPair> FamilyLabels;
	/** `special_params.<effet>.<clé>`, avec leurs clés à points « effet.clé ». */
	TArray<FBSItemStat> SpecialParams;
	/** Objet qui complète une offre trop courte. */
	FString FallbackItem;
	/** Uniques au plus par joueur et par partie ; 0 = sans limite. */
	int32 UniqueMaxPerMatch = 0;

	const FBSItemDef* Find(const FString& Id) const;
	const FBSHeroAffinity* FindAffinity(const FString& HeroId) const;
	double SpecialParam(const FString& Special, const FString& Key, double Default) const;

	/** L'effet est permis à ce héros (`special_heroes`). */
	bool AllowsEffect(const FString& Effect, const FString& HeroId) const;
	/** Objets proposables à ce héros : les siens et ceux de tous, sans les effets réservés à un autre. */
	TArray<FBSItemDef> ItemsForHero(const FString& HeroId) const;

	/** Texte d'effets d'un Unique, une ligne par effet (« +15 % dégâts », « ×1,2 vitesse d'attaque »). */
	FString Describe(const TArray<FBSItemStat>& Stats, const FString& Special) const;

	/** Valeur d'une table clé → texte, Default si absente. */
	static FString TextOf(const TArray<FBSTextPair>& Table, const FString& Key, const FString& Default);
};
