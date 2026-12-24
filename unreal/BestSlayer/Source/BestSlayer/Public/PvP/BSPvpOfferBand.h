#pragma once

#include "CoreMinimal.h"
#include "PvP/BSPvpCanvas.h"
#include "UI/BSOfferModels.h"
#include "UI/Hud/BSRunOfferBoard.h"

class IBSPvpNumbers;

/** Offre montrée dans la bande : cartes tirées par la partie, dans l'ordre de la réserve. */
struct BESTSLAYER_API FBSPvpBandOffer
{
	int32 Id = -1;
	bool bBoss = false;
	int32 Level = 0;
	/** Relances restantes pour cette offre. */
	int32 Rerolls = 0;
	TArray<FBSOfferCard> Cards;
	/** Même ordre que Cards. */
	TArray<FBSRunOfferExtra> Extras;
};

/** Commandes de la bande ; toutes les autres touches vont au héros. */
enum class EBSPvpBandKey : uint8 { Prev, Next, Take, TakeFirst, TakeSecond, TakeThird, RerollDown, RerollUp };

/** Réglages (`progression.json > offer_band` et le verrou de FBSHudTuning). */
struct BESTSLAYER_API FBSPvpBandConfig
{
	FBSHudTuning Tuning;
	float RerollHoldS = 0.5f;
	float DeniedS = 0.8f;
	/** Délai entre la chute du héros et l'ouverture de sa réserve : la chute se voit d'abord. */
	float DownOpenS = 0.8f;
	static FBSPvpBandConfig Load(const IBSPvpNumbers& Progression, const FBSHudTuning& InTuning);
};

/**
 * Bande de cartes du multijoueur (levelup_ui.gd, mode « bande » ; GDD multijoueur-pve.md, Améliorations, règles 4 à 15),
 * sans moteur : en bas de l'écran, sans voile, sans pause ni souris, le héros continue de bouger et de frapper. La fermer
 * remet l'offre en réserve avec les mêmes cartes. Elle ne décide rien : TakeAsk dit au HUD quoi demander à la partie.
 */
class BESTSLAYER_API FBSPvpOfferBand
{
public:
	struct FAsk
	{
		/** Carte prise ; −1 : aucune. */
		int32 Take = -1;
		bool bReroll = false;
	};

	/** InTexts doit vivre autant que la bande. */
	FBSPvpOfferBand(const FBSPvpBandConfig& InCfg, const FBSMenuTexts& InTexts);
	void SetComfort(bool bInReduceMotion) { bReduceMotion = bInReduceMotion; }

	/** Montre une offre ; bContinuing : à la suite d'un choix, sans refaire l'entrée. */
	void Open(const FBSPvpBandOffer& InOffer, bool bContinuing);
	/** Nouvelles cartes de l'offre montrée (relance acceptée). */
	void Replace(const FBSPvpBandOffer& InOffer);
	/** Plus de relance ou demande refusée. */
	void DenyReroll();
	void Close();
	bool IsOpen() const { return Queue.IsOpen(); }
	const FBSPvpBandOffer& GetOffer() const { return Offer; }
	/** Offres qui suivent celle-ci. */
	void SetWaiting(int32 InWaiting) { Waiting = InWaiting; }

	void Press(EBSPvpBandKey Key);
	/** Stick : position horizontale du stick droit. bBlocked : une question passe devant, rien ne se déclenche derrière. */
	void Tick(float Dt, float Stick, bool bBlocked);
	/** Demande née depuis le dernier appel. */
	FAsk TakeAsk();
	/** Sons à jouer depuis le dernier appel (clés d'audio.json). */
	TArray<FString> TakeSounds();
	int32 Selected() const { return Queue.Selected(); }
	bool IsUnlocked() const { return Queue.IsUnlocked(); }

	void Draw(IBSPvpCanvas& C, const FBSPvpPalette& Pal, bool bPad) const;
	/** Place de la bande, colonnes comprises (sans le détail qui la dépasse vers le haut). */
	static FBSMenuRect Bounds(float W);
	static FBSMenuRect CardRect(float W, int32 Index, int32 Count);

	/** Touches affichées (réglages du joueur) ; vides : celles de départ. */
	FString TakeKey, RerollKey;
	/** 1, 2, 3 prennent leur carte ; faux si le joueur a réglé ce chiffre sur son héros. */
	bool bPickKeys[3] = {true, true, true};

	const FBSPvpBandConfig Cfg;

private:
	const FBSMenuTexts* Texts;
	void Move(int32 Step);
	void DrawCard(IBSPvpCanvas& C, const FBSPvpPalette& Pal, int32 Index, bool bPad) const;
	void DrawHelp(IBSPvpCanvas& C, const FBSPvpPalette& Pal, bool bPad) const;
	void DrawDetail(IBSPvpCanvas& C, const FBSPvpPalette& Pal) const;

	FBSOfferQueue Queue;
	FBSStickStepper Stepper;
	FBSPvpBandOffer Offer;
	FAsk Ask;
	TArray<FString> Sounds;
	int32 Waiting = 0;
	/** Lévitation lissée des cartes (0 à 1). */
	float Lift[3] = {0.f, 0.f, 0.f};
	/** Maintien de la relance ; négatif : touche relâchée. */
	float HoldS = -1.f;
	float DeniedLeft = 0.f;
	float Shown = 0.f;
	float SinceCards = 0.f;
	bool bReduceMotion = false;
};
