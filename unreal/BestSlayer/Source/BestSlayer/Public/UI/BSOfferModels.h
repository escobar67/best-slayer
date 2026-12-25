#pragma once

#include "CoreMinimal.h"
#include "UI/BSHudModels.h"

/**
 * Cartes d'amélioration (GDD Écran d'amélioration R1, R2, R3, R7, R9) : logique pure, testée dans le cloud.
 * Portée de `src/ui/levelup_model.gd` et du verrou anti-clic de `src/ui/hud_model.gd > offer_unlocked`.
 * Le TIRAGE des objets n'est pas ici (autorité du serveur de partie, pas encore porté) : l'écran reçoit des cartes
 * toutes faites et rend l'indice choisi.
 */

/** Raretés dans l'ordre croissant (`loot_items.json > rarities`). */
enum class EBSRarity : uint8 { Commun, Rare, SuperRare, Epique, Legendaire, Unique };

/** Étiquettes d'une carte (`levelup_model.gd > TAG_RULES` puis pièces de kit). */
enum class EBSCardTag : uint8
{
	Fire, Lightning, Rift, Skill, Defense, Crit, Mobility, Attack, Loot,
	KitAttack, KitSkill, KitUltimate, KitPassive
};

/** Une carte telle que l'écran l'affiche. Textes déjà en français (ceux de `loot_items.json`). */
struct BESTSLAYER_API FBSOfferCard
{
	FString Id;
	FString Name;
	EBSRarity Rarity = EBSRarity::Commun;
	/** Une ligne par effet (`description` coupée aux retours à la ligne ; un Unique liste tous ses effets). */
	TArray<FString> EffectLines;
	/** Mots des clés de stats et de l'effet spécial, en minuscules, coupés aux « _ » (rempli par le chargeur). */
	TArray<FString> Tokens;
	/** Augment de kit : pièce modifiée (`attack`, `skill`, `ultimate`, `passive`) ; vide sinon. */
	FString KitPiece;
	bool bHeroAugment = false;
	/** Exemplaires déjà possédés (0 : aucun). */
	int32 Owned = 0;
	/** Offre reprise à « Ton bourreau » ; bYours : la carte qu'il avait volée. */
	bool bPayback = false;
	bool bYours = false;
};

namespace BSOfferMath
{
	/** `commun` … `unique` ; inconnu → Commun. */
	BESTSLAYER_API EBSRarity RarityFromId(const FString& Id);
	BESTSLAYER_API int32 RarityRank(EBSRarity R);
	/** Meilleure rareté de l'offre (éclat sonore et lumière d'ouverture). */
	BESTSLAYER_API EBSRarity BestRarity(const TArray<FBSOfferCard>& Cards);
	/** Étiquettes (au plus MaxTags), dans l'ordre des règles ; un augment de kit nomme sa pièce et rien d'autre. */
	BESTSLAYER_API TArray<EBSCardTag> TagsFor(const FBSOfferCard& Card, int32 MaxTags = 3);
	/**
	 * Verrou anti-clic (`hud_model.gd > offer_unlocked`) : fermé au moins MinS après l'ouverture, PUIS tant que le
	 * joueur clique encore (il faut QuietS sans appui), jamais plus de MaxS au total.
	 */
	BESTSLAYER_API bool OfferUnlocked(float SinceOpen, float SinceLastPress, float MinS, float QuietS, float MaxS);
}

/** Stick droit dans la bande de cartes (`levelup_model.gd > stick_step`) : un geste = une carte, puis répétition. */
struct BESTSLAYER_API FBSStickStepper
{
	int32 Dir = 0;
	float HeldS = 0.f;
	float NextS = 0.f;
	/** Value : −1 gauche … +1 droite ; renvoie −1, 0 ou +1. */
	int32 Step(float Value, float Dt, const FBSHudTuning& T);
};

/** Genre d'une offre en attente : montée de niveau ou récompense de boss (qui passe devant). */
enum class EBSOfferKind : uint8 { Level, Boss };

/**
 * File des offres et sélection (R7, R9). Ouvrir, recevoir les cartes, choisir, fermer ; titre « NIVEAU 7 !  (1/2) ».
 * Les durées viennent du widget (secondes réelles : le jeu est en pause pendant l'offre en solo).
 */
class BESTSLAYER_API FBSOfferQueue
{
public:
	void Configure(const FBSHudTuning& InTuning) { Tuning = InTuning; }

	/** Ajoute une offre ; les récompenses de boss passent devant les montées de niveau. */
	void Enqueue(EBSOfferKind Kind, int32 Level = 0);
	int32 PendingCount() const { return Queue.Num(); }
	bool IsOpen() const { return bOpen; }
	/** Ouvre la suivante ; faux si la file est vide. */
	bool OpenNext();
	/** L'offre ouverte est en fait celle-ci : le titre suit, la file ne bouge pas. */
	void Retitle(EBSOfferKind Kind, int32 Level)
	{
		if (!bOpen) { return; }
		Current.Kind = Kind;
		Current.Level = Level;
	}
	/** Cartes reçues pour l'offre ouverte (la sélection reste dans les bornes). */
	void SetCards(const TArray<FBSOfferCard>& InCards);
	/** Abandonne l'offre ouverte ; les suivantes restent dans la file. */
	void Skip();
	bool HasCards() const { return bOpen && Cards.Num() > 0; }
	const TArray<FBSOfferCard>& GetCards() const { return Cards; }
	EBSOfferKind CurrentKind() const { return Current.Kind; }
	int32 CurrentLevel() const { return Current.Level; }
	/** Rang 1-based dans la série en cours et taille de la série (« (1/2) » seulement si Total > 1). */
	int32 BatchIndex() const { return BatchDone + 1; }
	int32 BatchTotal() const { return BatchTotalCount; }

	/** Temps réel écoulé, pour le verrou et l'apparition des cartes. Le déverrouillage, une fois atteint, est acquis. */
	void Tick(float Dt);
	/**
	 * Un appui (clic, touche, flèche, stick) pendant le verrou : relance le délai de calme. Sans effet une fois
	 * déverrouillé (levelup_ui.gd : tout appui verrouillé est absorbé, rien d'autre).
	 */
	void NotePress();
	/** Vrai dès que le verrou s'est ouvert pour ces cartes (définitif jusqu'au choix, `_is_unlocked` de Godot). */
	bool IsUnlocked() const { return bUnlocked; }
	/** Avancement 0..1 vers le déverrouillage (jauge sous les cartes). */
	float LockProgress() const;
	/** Le joueur a appuyé pendant le verrou : l'aide « Arrête de cliquer » n'est montrée qu'à lui. */
	bool PressedWhileLocked() const { return bPressedLocked; }
	/** Temps depuis l'arrivée des cartes (apparition, verrou). */
	float SinceOpen() const { return OpenAge; }
	/** Temps depuis l'ouverture de l'offre, cartes reçues ou non (délai de secours sans cartes). */
	float SinceOpened() const { return OpenedFor; }

	int32 Selected() const { return Sel; }
	/** −1 gauche, +1 droite, bornée aux cartes présentes (pas de bouclage). */
	int32 MoveSelection(int32 Step);
	void SetSelected(int32 Index);

	/**
	 * Choix d'une carte (clic, touche 1/2/3, validation). Refusé tant que le verrou est fermé ou sans cartes.
	 * Renvoie l'indice choisi, −1 si refusé. Ferme l'offre : appeler OpenNext pour la suivante.
	 */
	int32 Choose(int32 Index);
	/** Fin de partie pendant une offre : tout est abandonné. */
	void Clear();

	/** Durée moyenne des décisions (s), 0 si aucune (cible du GDD : 2 – 5 s). */
	float AverageDecisionSeconds() const;

private:
	struct FEntry { EBSOfferKind Kind = EBSOfferKind::Level; int32 Level = 0; };
	FBSHudTuning Tuning;
	TArray<FEntry> Queue;
	FEntry Current;
	bool bOpen = false;
	TArray<FBSOfferCard> Cards;
	int32 Sel = 0;
	int32 BatchDone = 0;
	int32 BatchTotalCount = 0;
	float OpenAge = 0.f;
	float OpenedFor = 0.f;
	float SinceLastPress = 1.0e9f;
	bool bUnlocked = false;
	bool bPressedLocked = false;
	TArray<float> Decisions;
};
