#pragma once

#include "CoreMinimal.h"
#include "Hero/Common/BSFlatJson.h"
#include "Progression/BSDropTables.h"
#include "Progression/BSGameRng.h"
#include "Progression/BSItemCatalog.h"
#include "Progression/BSLootOffer.h"
#include "Progression/BSMutators.h"
#include "Progression/BSOfferLedger.h"
#include "Progression/BSPvpCards.h"
#include "Progression/BSStatTools.h"
#include "Progression/BSWallet.h"
#include "Progression/BSXpCurve.h"
#include "UI/BSOfferModels.h"

#include <functional>

struct FBSRunSave;

/** Toutes les données de la progression, lues une fois dans `assets/data/`. */
struct BESTSLAYER_API FBSProgressionData
{
	FBSItemCatalog Items;
	FBSOfferTuning Offers;
	FBSXpCurve Xp;
	FBSWalletConfig Wallet;
	FBSDropTables Drops;
	FBSMutatorCatalog Mutators;
	/** Cartes du Débordement ; éteintes tant que LoadDuel ne les a pas lues. */
	FBSPvpCards Duel;
	/** `stats.json` aplati : catalogue des stats et `item_stat_map`. */
	FBSFlatJson Stats;
	/** `arena_waves.json > coop_scale_per_player`. */
	double CoopScalePerPlayer = 0.6;

	/** Faux (erreurs nommées) si un fichier est incomplet. */
	bool Load(const FBSFlatJson& LootItems, const FBSFlatJson& Progression, const FBSFlatJson& Currencies,
		const FBSFlatJson& MutatorsJson, const FBSFlatJson& StatsJson, TArray<FString>& OutErrors);
	/** `pvp_items.json`, après Load : ses cartes se retrouvent aussi par Items.Find. */
	bool LoadDuel(const IBSPvpNumbers& PvpItems, TArray<FString>& OutErrors);
};

/** Progression d'un joueur dans la partie. */
struct BESTSLAYER_API FBSPlayerProgress
{
	int32 Slot = 1;
	FString HeroId;
	int32 Level = 1;
	int32 Xp = 0;
	bool bAlive = true;
	FBSInventory Inventory;
	/** Objets pris, dans l'ordre (transformations, reprise). */
	TArray<FBSItemDef> Picked;
	/** Effets spéciaux et leur nombre d'exemplaires. */
	FBSInventory Specials;
	FBSWallet Wallet;
	/** Offres complètes de suite sans carte rare. */
	int32 PityMisses = 0;
	/** Débordement : offres de suite sans carte spéciale libre. */
	int32 SpecialMisses = 0;
	/** Carte promise par le Foyer, due à sa première offre qui peut la porter ; vide : rien n'est dû. */
	FString Promised;
	/** Stats du héros, tenues par son kit ; nullptr tant qu'il n'est pas branché (AttachStats). */
	FBSHeroStats* Stats = nullptr;
};

/** Résultat d'un gain de ressources. */
struct BESTSLAYER_API FBSGrantResult
{
	bool bOk = false;
	TArray<FBSResourceAmount> Surplus;
	/** XP rendue pour le surplus au plafond. */
	int32 Xp = 0;
};

/** Ce que la partie écoute (HUD, sons, objets, réseau). Tous facultatifs. */
struct BESTSLAYER_API FBSProgressionEvents
{
	std::function<void(int32 Slot, int32 Level)> LeveledUp;
	std::function<void(int32 Slot)> XpChanged;
	/** Objet pris, ses stats déjà posées : à Items/ d'ajouter effets et transformations. */
	std::function<void(int32 Slot, const FBSItemDef& Item)> ItemTaken;
	std::function<void(int32 Slot, const TArray<FBSResourceAmount>& Gains, int32 OverflowXp)> ResourceGained;
	std::function<void(int32 Slot)> WalletChanged;
};

/**
 * Progression d'une partie, côté autorité : XP et niveaux, offres, relances, objets, portefeuille, butin, mutateurs.
 * Portée des parties « offres » et « économie » de `match_server.gd`, de `hero_progress.gd` et de `hero_items.gd`.
 * Logique pure : le moteur (UBSProgressionSubsystem) et le déroulé de la partie (Match/) l'appellent.
 *
 * Exemple :
 *   FBSRunProgression Run(Data);
 *   Run.Begin(Seed, TEXT("tranche"));
 *   Run.AddPlayer(1, TEXT("severe"));
 *   Run.AddXp(1, 4);                          // niveau 2 → Events.LeveledUp
 *   const int32 Offer = Run.OpenOffer(1, false, 2);
 *   Run.Choose(1, Offer, 0);
 */
class BESTSLAYER_API FBSRunProgression
{
public:
	explicit FBSRunProgression(const FBSProgressionData& InData) : Data(&InData) {}
	/** Les données doivent vivre plus longtemps que la partie. */
	explicit FBSRunProgression(FBSProgressionData&&) = delete;

	/** Foyer du joueur : cartes et mutateurs pas encore ouverts, retirés des tirages. À poser avant Begin ; vide : tout sort. */
	void SetLocked(const TArray<FString>& Cards, const TArray<FString>& InMutators) { LockedCards = Cards; LockedMutators = InMutators; }
	/** Nouvelle partie : tout est remis à zéro. Mode : clé de `count_by_mode` (« complete », « tranche »…) pour les mutateurs. */
	void Begin(uint64 Seed, const FString& Mode);
	/** Fin de partie : offres annulées, ressources expirées ; plus aucune demande n'est acceptée. */
	void End();
	bool IsRunning() const { return bRunning; }

	FBSProgressionEvents Events;
	/** Fabrique d'Uniques (Items/). Vide : aucun Unique n'est proposé. */
	FBSUniqueMaker MakeUnique;
	FBSRngStreams Rng;

	const FBSProgressionData& GetData() const { return *Data; }
	const FBSMutatorSet& Mutators() const { return ActiveMutators; }
	/** Remplace les mutateurs tirés (reprise, essai) et les repose sur les héros branchés. */
	void SetMutators(const TArray<FString>& Ids);
	/**
	 * Ajoute les épreuves choisies par le joueur. Le tirage de la partie est refait avec la même graine, sans ce qui pèse au même
	 * endroit qu'elles : jamais « deux fois plus fragile » par malchance. Mode vide : les mutateurs en place ne sont pas retirés.
	 */
	void AddTrials(const TArray<FString>& Trials, uint64 Seed, const FString& Mode);

	/** Le Foyer doit cette carte au joueur : sa première offre la contient, sans rien changer aux tirages. Vide : rien. */
	void Promise(int32 Slot, const FString& ItemId);

	/** Inscrit un joueur (emplacement 1 à 10) ; faux si l'emplacement est pris ou invalide. */
	bool AddPlayer(int32 Slot, const FString& HeroId);
	/** Le joueur quitte : ses offres sont annulées. */
	void RemovePlayer(int32 Slot);
	const FBSPlayerProgress* Player(int32 Slot) const;
	int32 PlayerCount() const { return Players.Num(); }
	/** Joueurs entre qui le butin et l'XP des ennemis se partagent : ceux de la vague en cours, un coupé ne compte plus ; en Débordement, une équipe. */
	void ShareLootBy(int32 Heroes) { LootShare = Heroes; }
	int32 LootHeroes() const { return LootShare > 0 ? FMath::Min(LootShare, Players.Num()) : Players.Num(); }
	void SetAlive(int32 Slot, bool bAlive);
	/**
	 * Branche les stats du héros et y repose tout ce que le joueur a gagné (mutateurs, niveaux, objets) : à rappeler
	 * après une réapparition qui recrée le héros. nullptr débranche (à faire avant de détruire le héros).
	 */
	void AttachStats(int32 Slot, FBSHeroStats* Stats);
	/** Rend aux héros branchés leurs stats d'avant la partie, puis les débranche (relance avec les mêmes héros). */
	void StripStats();

	/** XP pour ce joueur (rien s'il est mort) ; renvoie les niveaux gagnés. */
	int32 AddXp(int32 Slot, int32 Amount);
	int32 XpNeeded(int32 Slot) const;
	/** Rayon de ramassage du joueur en mètres (réglage + stat « pickup_radius_add »). */
	float PickupRadiusM(int32 Slot) const;

	/**
	 * Tire une offre et l'enregistre ; renvoie son identifiant, −1 si refus. Solo : à l'ouverture de l'écran. Coop : tout
	 * de suite au niveau gagné, pour que les cartes ne dépendent pas du moment où le joueur les regarde.
	 * MinRarity : rareté minimale des cartes (« rare », « epique »…) ; vide, une récompense (bBoss) est épique ou mieux.
	 * Card : carte qui doit s'y trouver, sauf si le joueur en a déjà le maximum ; la promesse de la Veilleuse attend alors la suivante.
	 */
	int32 OpenOffer(int32 Slot, bool bBoss, int32 Level = 0, const FString& MinRarity = FString(), const FString& Card = FString());
	/** Avant l'affichage d'une offre en réserve : remplace les cartes devenues invalides (objet au maximum). */
	void RefreshOffer(int32 Slot, int32 OfferId);
	/** Le joueur prend la carte Index : stats posées, inventaire à jour, Events.ItemTaken. */
	FBSOfferAnswer Choose(int32 Slot, int32 OfferId, int32 Index);
	/** Relance : nouvelles cartes, une relance en moins. */
	EBSOfferRefusal Reroll(int32 Slot, int32 OfferId);
	int32 RerollsLeft(int32 Slot, bool bLevelOffer = true) const { return Rerolls.Remaining(Slot, bLevelOffer); }
	FBSRerollState& RerollState() { return Rerolls; }
	const FBSOfferLedger& Offers() const { return Ledger; }
	/** Cartes prêtes pour l'écran d'amélioration. */
	TArray<FBSOfferCard> Cards(int32 OfferId) const;
	/** « avant → après » de chaque stat qu'une carte change. */
	TArray<FBSStatDelta> PreviewCard(int32 Slot, const FBSItemDef& Item) const;
	/**
	 * Étal d'un marchand : Count objets proposables à ce joueur, de rareté MinRarity au moins, sans Unique
	 * (`event_director.gd > _roll_stock`). Stream : flux « events » en solo, « merchant:<emplacement> » en coop.
	 */
	TArray<FBSItemDef> RollStock(int32 Slot, FBSGameRng& Stream, int32 Count, const FString& MinRarity) const;
	/** Donne un objet sans offre (Marchand, coffre). */
	bool GiveItem(int32 Slot, const FBSItemDef& Item);

	/** Partie suspendue : niveau, objets, portefeuille, relances, mutateurs et flux de ce joueur. */
	void FillSave(int32 Slot, FBSRunSave& Out) const;
	/**
	 * Reprise, juste après Begin et AddPlayer : rejoue les objets dans l'ordre (Events.ItemTaken compris) sans rouvrir
	 * d'offre de niveau. Faux si le joueur est inconnu.
	 */
	bool Resume(int32 Slot, const FBSRunSave& Save);

	/** Crédite ; le surplus au plafond devient de l'XP. */
	FBSGrantResult Grant(int32 Slot, const TArray<FBSResourceAmount>& Gains);
	bool Spend(int32 Slot, const TArray<FBSResourceAmount>& Costs, FString* OutReason = nullptr);
	/** Butin d'une source pour ce joueur, sans le créditer (flux « drops » du joueur). */
	TArray<FBSResourceAmount> RollDrops(int32 Slot, const FString& Source, int32 Wave, const FString& Affix = FString());

private:
	FBSPlayerProgress* FindPlayer(int32 Slot);
	EBSOfferRefusal OfferRefusal(int32 Slot, int32 OfferId) const;
	TArray<FBSItemDef> Roll(FBSPlayerProgress& P, bool bBoss, const FString& MinRarity, bool bReroll, int32 Count, bool bPayback = false);
	/** Offre de niveau du Débordement : attaque, défense, spéciale. */
	TArray<FBSItemDef> RollDuel(FBSPlayerProgress& P, bool bReroll, bool bFull);
	void Take(FBSPlayerProgress& P, const FBSItemDef& Item);
	void ApplyLevelBonus(FBSPlayerProgress& P, int32 Level) const;

	const FBSProgressionData* Data;
	TArray<FBSPlayerProgress> Players;
	FBSOfferLedger Ledger;
	FBSRerollState Rerolls;
	FBSMutatorSet ActiveMutators;
	/** Met Card dans l'offre, sans deux cartes d'une même famille. */
	static void PutCard(TArray<FBSItemDef>& Cards, const FBSItemDef& Card, const FBSInventory& Owned);
	void KeepPromise(FBSPlayerProgress& P, TArray<FBSItemDef>& Cards, const FString& MinRarity) const;
	TArray<FString> LockedCards;
	TArray<FString> LockedMutators;
	bool bRunning = false;
	bool bDuelCards = false;
	/** 0 : tous les joueurs inscrits. */
	int32 LootShare = 0;
};
