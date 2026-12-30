#pragma once

#include "CoreMinimal.h"
#include "Items/BSEnchantments.h"
#include "Items/BSHeroInventory.h"
#include "Items/BSItemStatMap.h"
#include "Progression/BSGameRng.h"
#include "Progression/BSWallet.h"

class FBSFlatJson;

/**
 * Forge de Vulcain (GDD Monnaies & matériaux n° 20 « Forge de l'arme », Artisanat d'objets n° 19), portée de
 * `src/gameplay/match/run_forge.gd` et de la partie forge de `match_server.gd`. Logique pure, une instance par joueur.
 *
 * Trois services : les voies de l'arme du héros (« track:<voie> », or et ferrite, un rang par achat), les mutations
 * communes (« tranchant », « resonance », or et os) et le renfort d'un pouvoir détenu (sève).
 *
 * Propres à Unreal, éteints tant que `forge.json` n'a pas leurs clés, et jamais au Débordement (SetBasic) :
 *  - des mutations par héros, deux à choisir parmi trois paires qui s'excluent ;
 *  - « reroll » : une relance de cartes contre de l'or, sans limite, une fois l'arme au bout ;
 *  - « debt » : la Dette de la Faille, une mort évitée contre de la Poussière et une part des PV max ;
 *  - « burn:<objet> » : le Brasier brûle un objet commun ou rare contre de la Cendre et en libère la braise.
 */

/** Une voie d'amélioration de l'arme d'un héros. */
struct BESTSLAYER_API FBSForgeTrack
{
	FString Id;
	FString Label;
	FString Desc;
	/** Stats gagnées à chaque rang. */
	TArray<FBSItemStat> Stats;
	int32 MaxRank = 0;

	FString Action() const { return FString(TEXT("track:")) + Id; }
};

struct BESTSLAYER_API FBSForgeHero
{
	FString HeroId;
	FString Weapon;
	TArray<FBSForgeTrack> Tracks;
};

struct BESTSLAYER_API FBSForgeMutation
{
	FString Id;
	FString Label;
	TArray<FBSItemStat> Stats;
	FString Desc;
	/** Héros qui peut la prendre ; vide : tous. */
	FString Hero;
	/** Les mutations d'une même paire s'excluent ; vide : aucune exclusion. */
	FString Pair;
	/** Geste donné au héros ; vide sans geste. */
	FString Special;
	/** Contrepartie posée par Stats, en clair (« −10 % de PV max ») ; vide : aucune. */
	FString Toll;
};

/** Réglages lus dans `forge.json`. */
struct BESTSLAYER_API FBSForgeConfig
{
	int32 MaxRank = 0;
	double GoldBase = 0.0;
	double GoldGrowth = 1.0;
	/** Derniers rangs plus chers : à partir du rang LateFrom, or × LateMult (0 : jamais). */
	int32 LateFrom = 0;
	double LateMult = 1.0;
	/** Voie achevée : ce que donne le dernier rang de chaque voie, et la phrase qui le promet. Vide : rien (Godot). */
	TArray<FBSItemStat> MasteryStats;
	FString MasteryLine;
	int32 MutationGold = 0;
	/** Or de la 1re, de la 2e… mutation ; vide : MutationGold pour toutes. */
	TArray<int32> MutationGolds;
	int32 MutationBones = 0;
	/** Rang d'arme demandé par la 1re, la 2e… mutation. */
	TArray<int32> MutationRanks;
	/** Mutations au plus par partie ; 0 = sans limite. */
	int32 MutationMax = 0;
	TArray<FBSForgeMutation> Mutations;
	/** Relance : or du premier achat (0 = service absent) et croissance. */
	double RerollGold = 0.0;
	double RerollGrowth = 1.0;
	/** Rang d'arme qui ouvre la relance ; 0 : l'arme au bout. */
	int32 RerollRank = 0;
	/** Dette de la Faille : Poussière de la 1re, de la 2e… (vide = service absent), PV max gardés à chaque fois. */
	TArray<int32> DebtDust;
	double DebtHealth = 1.0;
	FString DebtSpecial;
	/** Deuxième dette : un geste contre d'autres PV max, au prix de la première ; on n'en signe qu'une des deux. Vide : absente. */
	FString PactSpecial;
	FString PactLabel;
	FString PactDesc;
	TArray<FBSItemStat> PactStats;
	/** PV max gardés par la deuxième dette, lus dans PactStats. */
	double PactHealth() const;
	/** Brasier : Cendre du 1er, du 2e… (la dernière reste ; vide = service absent), raretés qui brûlent, braise par famille. */
	TArray<int32> BurnAsh;
	TArray<FString> BurnRarities;
	TArray<FBSTextPair> Embers;
	TArray<FBSTextPair> EmberNames;
	TArray<FBSTextPair> EmberTexts;
	TArray<FBSForgeHero> Heroes;
	FBSEnchantments Enchants;

	bool Load(const FBSFlatJson& ForgeJson, TArray<FString>& OutErrors);

	const FBSForgeHero* FindHero(const FString& HeroId) const;
	const FBSForgeTrack* FindTrack(const FString& HeroId, const FString& TrackId) const;
	const FBSForgeMutation* FindMutation(const FString& Id) const;
	/** Le héros a ses propres mutations. */
	bool HasOwnMutations(const FString& HeroId) const;
	/** Prix du rang Rank → Rank + 1 : or = ceil(base × croissance ^ Rank), ferrite = Rank + 1. */
	TArray<FBSResourceAmount> RankCost(int32 Rank) const;
	/** Rang demandé quand OwnedMutations mutations sont déjà actives. */
	int32 MutationRankFor(int32 OwnedMutations) const;
	int32 RerollRankNeeded() const { return RerollRank > 0 ? RerollRank : MaxRank; }
};

/** Pourquoi un service est refusé (clés `forge.*` de Godot). */
enum class EBSForgeRefusal : uint8
{
	None,
	/** Hors préparation et pause, héros mort, partie finie… */
	Unavailable,
	Unknown,
	MaxRank,
	TrackMax,
	MutationActive,
	RankRequired,
	Cost,
	/** Stat déjà à son plafond ou à son plancher : la forge ne vend rien d'inutile. */
	NoEffect,
	EnchantNotOwned,
	Enchanted,
	EnchantNotOffered,
	/** L'autre mutation de la paire est prise. */
	PathClosed,
	MutationMax,
	/** La relance s'ouvre quand l'arme est au bout. */
	WeaponUnfinished,
	DebtMax,
	/** Trop rare, sans famille, ou unique. */
	NotBurnable,
	Burned,
	Count
};

/** État de la partie au moment d'ouvrir la forge (match_server.gd > can_use_forge). */
struct BESTSLAYER_API FBSForgeAccess
{
	bool bForgeInMatch = true;
	bool bAuthority = true;
	bool bMatchOver = false;
	/** Préparation ou pause entre deux vagues. */
	bool bBetweenWaves = true;
	bool bHeroAlive = true;
	bool bSolo = true;
	/** Une offre de cartes est ouverte : bloque la forge en solo seulement (en coop rien ne s'arrête). */
	bool bOfferOpen = false;

	bool IsOpen() const
	{
		return bForgeInMatch && bAuthority && !bMatchOver && bBetweenWaves && bHeroAlive && !(bSolo && bOfferOpen);
	}
};

/** Un pouvoir détenu, tel que l'onglet des renforts le montre. */
struct BESTSLAYER_API FBSForgeItemRow
{
	FString Id;
	FString Name;
	FString Rarity;
	int32 Count = 0;
	/** Bonus déjà posé ; vides sinon. */
	FString EnchantId;
	FString EnchantLabel;
};

/** Ce que la forge a changé au héros, pour sa fiche. */
struct BESTSLAYER_API FBSForgeNote
{
	FString Name;
	FString Effect;
	/** Ce que l'achat coûte jusqu'à la fin (« −7 % de PV max ») ; vide : rien. */
	FString Toll;
	/** « Mutation », « Braise » ou « Dette ». */
	FString Kind;
	/** Image, relative à assets/ui. */
	FString Art;
	/** L'effet, puis son prix. */
	FString Told() const;
};

/** Forge en cours de partie, pour la suspension (le portefeuille a son propre instantané). */
struct BESTSLAYER_API FBSForgeSnapshot
{
	struct FTrack { FString Id; int32 Rank = 0; };
	struct FEnchant { FString ItemId; FString EnchantId; FString Rarity; };
	struct FOffer { FString ItemId; TArray<FString> Choices; };
	TArray<FTrack> Tracks;
	TArray<FString> Mutations;
	TArray<FEnchant> Enchants;
	TArray<FOffer> Offers;
	/** Relances achetées, dettes prises, objets brûlés dans l'ordre. */
	int32 Rerolls = 0;
	int32 Debts = 0;
	/** Dettes déjà consommées : tenu par les effets du héros, ajouté ici pour le voyage vers un invité seulement. */
	int32 DebtsSpent = 0;
	TArray<FString> Burned;
	/** Effets donnés, dans l'ordre des achats (Specials). */
	TArray<FString> Gifts;
};

class BESTSLAYER_API FBSWeaponForge
{
public:
	/** Réglages, table de stats et portefeuille doivent vivre plus longtemps que la forge. */
	FBSWeaponForge(const FBSForgeConfig& InConfig, const FBSItemStatMap& InStatMap, FBSWallet& InWallet)
		: Config(&InConfig), StatMap(&InStatMap), Wallet(&InWallet) {}

	// --- Arme : voies et mutations --------------------------------------------------------------------------------
	/** Rang de l'arme : somme des rangs des voies. */
	int32 WeaponRank() const;
	int32 TrackRank(const FString& TrackId) const;
	/** Stats du prochain rang de la voie, bonus de voie achevée compris si c'est le dernier. */
	TArray<FBSItemStat> NextRankStats(const FBSForgeTrack& Track) const;
	const TArray<FString>& Mutations() const { return State.Mutations; }
	/** Prix de l'action : prochain rang d'arme pour une voie, prix fixe pour une mutation. */
	TArray<FBSResourceAmount> CostOf(const FString& Action) const;
	/** Refus éventuel, prix compris ; la fenêtre d'ouverture et l'effet nul se vérifient dans Buy. */
	EBSForgeRefusal Refusal(const FString& Action, const FString& HeroId) const;
	/** Faux si l'achat ne changerait aucune stat du héros (toutes déjà bornées). */
	bool ChangesSomething(const FString& Action, const FString& HeroId, const FBSHeroStats& Stats) const;
	/** Refus complet : ouverture, règles, prix, effet nul. None = le bouton est actif. */
	EBSForgeRefusal BuyRefusal(const FString& Action, const FBSForgeAccess& Access, const FString& HeroId, const FBSHeroStats& Stats) const;
	/**
	 * Vérifie, paie, monte le rang et pose les stats. None = acheté : l'appelant met alors à jour les PV
	 * (FBSItemStatMap::HealthAfterMaxChange, PV max lus avant et après) et les croissants de Sévère. Idem BuyEnchant.
	 */
	EBSForgeRefusal Buy(const FString& Action, const FBSForgeAccess& Access, const FString& HeroId, FBSHeroStats& Stats);

	// --- Renfort d'un pouvoir -------------------------------------------------------------------------------------
	/** Pouvoirs détenus, un par identifiant, dans l'ordre de prise. */
	TArray<FBSForgeItemRow> EnchantRows(const FBSHeroInventory& Items) const;
	/**
	 * Propositions pour un pouvoir : tirées une seule fois dans Rng (« craft:<emplacement> »), puis gardées, pour que
	 * rouvrir l'écran ne relance pas. Vide si le pouvoir a déjà son bonus, n'est pas détenu, ou sans flux.
	 */
	TArray<FString> EnchantChoices(const FString& ItemId, const FBSHeroInventory& Items, FBSGameRng* Rng);
	EBSForgeRefusal EnchantRefusal(const FString& ItemId, const FString& EnchantId, const FBSForgeAccess& Access,
		const FBSHeroInventory& Items) const;
	/** Refus complet : règles, prix, et effet nul (stat déjà bornée). None = le bouton est actif. */
	EBSForgeRefusal EnchantBuyRefusal(const FString& ItemId, const FString& EnchantId, const FBSForgeAccess& Access,
		const FBSHeroInventory& Items, const FBSHeroStats& Stats) const;
	/** Vérifie, paie et pose le bonus sous « enchant:<objet> ». None = posé. */
	EBSForgeRefusal BuyEnchant(const FString& ItemId, const FString& EnchantId, const FBSForgeAccess& Access,
		const FBSHeroInventory& Items, FBSHeroStats& Stats);
	const FBSForgeSnapshot::FEnchant* FindEnchant(const FString& ItemId) const;

	// --- Brasier ----------------------------------------------------------------------------------------------------
	/** Catalogue lu pour savoir ce qu'un objet brûlé donnait ; sans lui, rien ne brûle. */
	void SetCatalog(const FBSItemCatalog* InCatalog) { Catalog = InCatalog; }
	/** Débordement : les services d'origine seulement. */
	void SetBasic(bool bOn) { bBasic = bOn; }
	bool IsBasic() const { return bBasic; }
	bool IsBurned(const FString& ItemId) const { return State.Burned.Contains(ItemId); }
	/** Geste que libère cet objet ; vide s'il ne brûle pas (rareté, famille, unique, chiffres altérés). */
	FString EmberOf(const FBSItemDef& Item) const;
	TArray<FBSResourceAmount> BurnCost() const;
	EBSForgeRefusal BurnRefusal(const FString& ItemId, const FBSForgeAccess& Access, const FBSHeroInventory& Items) const;
	/** Vérifie, paie, retire un exemplaire des stats et garde la braise. None = brûlé. */
	EBSForgeRefusal Burn(const FString& ItemId, const FBSForgeAccess& Access, const FBSHeroInventory& Items, FBSHeroStats& Stats);
	/** Mutations proposées à ce héros : les siennes, sinon les communes. */
	TArray<const FBSForgeMutation*> MutationsFor(const FString& HeroId) const;
	/**
	 * Effets que la forge donne au héros, dans un ordre qui ne fait que s'allonger : « geste » s'ajoute, « -effet » se
	 * retire (objet brûlé). UBSMatchHeroRig::FollowForge les pose une fois chacun.
	 */
	const TArray<FString>& Specials() const { return State.Gifts; }
	/** La deuxième dette est signée : elle vit dans les effets donnés, donc dans la sauvegarde et sur le réseau sans rien ajouter. */
	bool HasPact() const { return !Config->PactSpecial.IsEmpty() && State.Gifts.Contains(Config->PactSpecial); }

	// --- Commun ---------------------------------------------------------------------------------------------------
	/**
	 * Pose la forge sur les stats du héros (« forge:arme » est remplacée à chaque appel). Un bonus déjà posé n'est
	 * jamais retiré puis reposé : un bonus de PV max rendrait des PV à chaque achat.
	 */
	void Apply(FBSHeroStats& Stats, const FString& HeroId) const;
	/** Phrase montrée au joueur pour ce refus. */
	FString RefusalText(EBSForgeRefusal Reason, const TArray<FBSResourceAmount>& Cost) const;

	/** Mutations tenues, braises puis dettes signées ; DebtsSpent : celles qui ont déjà effacé un coup mortel. */
	TArray<FBSForgeNote> Notes(int32 DebtsSpent = 0) const;
	const FBSForgeSnapshot& Snapshot() const { return State; }
	/** Reprend un instantané : rangs bornés, mutations et bonus inconnus des données actuelles ignorés.
	 * Ne touche pas aux stats : appeler Apply ensuite. */
	void Restore(const FBSForgeSnapshot& Data);

	const FBSForgeConfig& GetConfig() const { return *Config; }

	/** Source unique des voies et des mutations. */
	static FString Source() { return TEXT("forge:arme"); }

private:
	/** « track:<voie> » → voie ; vide pour une mutation. */
	static bool IsTrack(const FString& Action, FString& OutTrackId);
	/** Vrai si ces stats changeraient au moins une valeur du héros. */
	bool Moves(const TArray<FBSItemStat>& ItemStats, const FBSHeroStats& Stats) const;
	const TArray<FBSItemStat>* StatsOf(const FString& Action, const FString& HeroId) const;
	const FBSForgeSnapshot::FOffer* FindOffer(const FString& ItemId) const;
	bool Offers(const FBSForgeMutation& Mutation, const FString& HeroId) const;

	const FBSForgeConfig* Config;
	const FBSItemStatMap* StatMap;
	FBSWallet* Wallet;
	const FBSItemCatalog* Catalog = nullptr;
	bool bBasic = false;
	FBSForgeSnapshot State;
};
