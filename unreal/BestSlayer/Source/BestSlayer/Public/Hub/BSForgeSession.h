#pragma once

// Forge d'un joueur pendant une partie, SANS moteur : objets et transformations tenus à jour, écran préparé, achats payés
// sur la bourse de la partie. Porté de la partie « forge » de match_server.gd et de hero_items.gd. Le moteur
// (UBSForgeSubsystem) donne l'état de la partie et répercute le résultat sur le héros.

#include "CoreMinimal.h"
#include "Hub/BSForgeSheetModel.h"
#include "Items/BSHeroInventory.h"
#include "Items/BSWeaponForge.h"
#include "UI/Menus/BSMenuTexts.h"

/** Données de la forge, lues une fois ; à garder au moins aussi longtemps que la session. */
struct BESTSLAYER_API FBSForgeData
{
	FBSItemsData Items;
	FBSWalletConfig Wallet;
	FBSFlatJson CardArt;
	FBSMenuTexts Texts;
};

/** Bourse sur laquelle une session de forge encaisse. */
class BESTSLAYER_API IBSForgeTill
{
public:
	virtual ~IBSForgeTill() = default;
	virtual const FBSWallet& Held() const = 0;
	/** Retire ce prix ; faux : rien n'est retiré, et l'achat n'a pas lieu. */
	virtual bool Pay(const TArray<FBSResourceAmount>& Price) = 0;
	/** Rend un prix payé. */
	virtual void GiveBack(const TArray<FBSResourceAmount>& Price) = 0;
	/** La relance achetée arrive au joueur. */
	virtual void GrantReroll() {}
};

/** Réponse à une demande d'achat. */
struct BESTSLAYER_API FBSForgeAnswer
{
	bool bOk = false;
	EBSForgeRefusal Reason = EBSForgeRefusal::Unknown;
	/** Phrase du pied d'écran : confirmation ou motif du refus. */
	FString Text;
	/** Déjà retiré de la bourse (vide si refus). */
	TArray<FBSResourceAmount> Paid;
	/** Refusé après paiement, donc remboursé : ne doit jamais arriver, à signaler. */
	bool bGivenBack = false;
};

class BESTSLAYER_API FBSForgeSession
{
public:
	/** Data doit vivre plus longtemps que la session. HeroJson : `heroes/<id>.json` aplati. */
	FBSForgeSession(const FBSForgeData& InData, const FString& InHeroId, const FBSFlatJson& HeroJson, float PickupRadiusM);
	FBSForgeSession(const FBSForgeSession&) = delete;
	FBSForgeSession& operator=(const FBSForgeSession&) = delete;

	/**
	 * Objet pris : la forge le connaît, pour l'enchanter. Ses stats et celles des transformations sont déjà posées par la partie
	 * (progression, puis FBSMatchLoot) : rien n'est posé ici, sinon tout compterait deux fois.
	 */
	void NoteItem(const FBSItemDef& Item);
	/** Objets pris depuis le dernier appel, d'après la liste complète du joueur : ne pas mélanger avec NoteItem. */
	void NoteAll(const TArray<FBSItemDef>& Picked);
	/** Stats recréées (réapparition) : repose transformations et forge sans rien racheter. */
	void Reattach(FBSHeroStats& Stats);
	/** Partie reprise : rangs, mutations, renforts et tirages retrouvés, puis posés une seule fois sur le héros. Rien n'est racheté. */
	void Restore(const FBSForgeSnapshot& Saved, FBSHeroStats& Stats);

	/** Illustrations de tous les bonus, pour les lire avant l'ouverture. */
	static TArray<FString> EnchantArtFiles();

	/** Écran à montrer. Craft : flux « craft:<emplacement> », tiré une fois par objet puis gardé ; nul : aucun tirage. */
	FBSForgeSheet Build(const FBSForgeAccess& Access, const FBSHeroStats& Stats, const FBSWallet& Purse, FBSGameRng* Craft);
	/**
	 * Achat demandé en un seul texte : « track:<voie> », mutation, « reroll », « debt », « burn:<objet> », ou
	 * « <objet>|<bonus> » pour un renfort. Vérifie, encaisse sur
	 * Till, puis seulement pose le rang, la mutation ou le renfort : un paiement refusé laisse rang, stats et bourse intacts.
	 */
	FBSForgeAnswer Ask(const FString& Request, const FBSForgeAccess& Access, FBSHeroStats& Stats, IBSForgeTill& Till);
	/** Débordement : les services d'origine seulement (ni mutations de héros, ni Brasier, ni dette, ni relance). */
	void SetBasic(bool bOn) { Forge.SetBasic(bOn); }
	/** « burn:<objet> » → l'objet ; faux pour toute autre demande. */
	static bool ReadBurn(const FString& Request, FString& OutItem);
	/** Coupe « <objet>|<bonus> » ; faux si la demande n'est pas un renfort bien formé. */
	static bool ReadEnchant(const FString& Request, FString& OutItem, FString& OutBonus);
	/** Réponse d'un hôte à cette même demande, en clair. Paid reste vide : c'est lui qui a payé. */
	FBSForgeAnswer Told(const FString& Request, EBSForgeRefusal Reason) const;

	/** Un service au moins est payable avec cette bourse : l'avis entre les vagues le dit. */
	bool CanAffordSomething(const FBSForgeAccess& Access, const FBSHeroStats& Stats, const FBSWallet& Purse);

	const FBSWeaponForge& GetForge() const { return Forge; }
	const FBSHeroInventory& GetItems() const { return Items; }
	const FString& GetHeroId() const { return HeroId; }
	const FBSForgeData& GetData() const { return Data; }

private:
	const FBSForgeData& Data;
	FString HeroId;
	FBSForgeStatScales Scales;
	FBSHeroInventory Items;
	/** Copie de la bourse de la partie, remise à jour avant chaque lecture : la partie reste seule à dépenser la vraie. */
	FBSWallet Mirror;
	FBSWeaponForge Forge;
	int32 Noted = 0;

	TArray<FBSResourceAmount> PriceOf(const FString& Request) const;
	TArray<FBSForgeCost> CostRows(const TArray<FBSResourceAmount>& Cost) const;
	FString RefusalOf(EBSForgeRefusal Reason, const TArray<FBSResourceAmount>& Cost) const;
	FString EnchantRefusalOf(const FString& ItemId, const FString& EnchantId, const FBSForgeAccess& Access, const FBSHeroStats& Stats) const;
};
