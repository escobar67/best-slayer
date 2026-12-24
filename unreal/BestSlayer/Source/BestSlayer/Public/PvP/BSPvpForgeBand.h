#pragma once

#include "CoreMinimal.h"
#include "Hub/BSForgeSheetModel.h"
#include "PvP/BSPvpCanvas.h"
#include "UI/BSOfferModels.h"

/** Commandes de la bande de la forge ; toutes les autres touches vont au héros. */
enum class EBSPvpForgeKey : uint8 { Prev, Next, Buy, BuyFirst, BuySecond, BuyThird };

/**
 * Forge du Débordement, dans la même bande que les cartes (FBSPvpOfferBand) : en bas de l'écran, sans voile, sans pause ni
 * souris. Le duel, les Fanals et la vie restent visibles, le héros continue de bouger et de frapper. Une page par sujet
 * (arme, mutations, puis chaque objet à renforcer), trois cartes au plus par page ; la molette passe d'une page à l'autre.
 * Elle ne décide rien : TakeAsk dit au HUD quoi demander à FBSPvpForge.
 */
class BESTSLAYER_API FBSPvpForgeBand
{
public:
	struct FPage
	{
		/** « Arme », « Mutations » ou le nom de l'objet. */
		FString Title;
		/** Objet à renforcer ; vide pour les deux premières pages. */
		FString ItemId;
		TArray<FBSForgeSheetRow> Rows;
		bool CanBuy() const;
	};

	/** InTexts doit vivre autant que la bande. AgainS : verrou après une ouverture ou un achat. */
	FBSPvpForgeBand(const FBSHudTuning& InTuning, const FBSMenuTexts& InTexts, float InAgainS);
	void SetComfort(bool bInReduceMotion) { bReduceMotion = bInReduceMotion; }

	/** S'ouvre sur ce qui se paie tout de suite. */
	void Open(const FBSForgeSheet& Sheet);
	/** Mêmes page et carte, valeurs neuves (achat fait, or ramassé). */
	void Refresh(const FBSForgeSheet& Sheet);
	void Close() { bOpen = false; Ask = FString(); }
	bool IsOpen() const { return bOpen; }

	void Press(EBSPvpForgeKey Key);
	/** Stick : position horizontale du stick droit. bBlocked : une question passe devant. */
	void Tick(float Dt, float Stick, bool bBlocked);
	/** Demande née depuis le dernier appel, au format de FBSForgeSession::Ask ; vide sinon. */
	FString TakeAsk();
	/** L'achat demandé est fait : la carte frappée s'éclaire. */
	void NoteBought();
	/** Refusé : la carte dit pourquoi. */
	void NoteDenied();
	/** Sons à jouer depuis le dernier appel. */
	TArray<FString> TakeSounds();

	int32 PageIndex() const { return Page; }
	int32 Selected() const { return Row; }
	const TArray<FPage>& GetPages() const { return Pages; }
	/** Illustrations de la bande, à lire avant de l'ouvrir. */
	static TArray<FString> ArtOf(const FBSForgeSheet& Sheet);

	void Draw(IBSPvpCanvas& C, const FBSPvpPalette& Pal, bool bPad) const;
	/** Place de la bande, colonnes comprises. */
	static FBSMenuRect Bounds(float W);
	static FBSMenuRect CardRect(float W, int32 Index, int32 Count);

	/** Touche affichée (réglages du joueur) ; vide : celle de départ. */
	FString BuyKey;

private:
	void Build(const FBSForgeSheet& Sheet);
	void Move(int32 Step);
	const FBSForgeSheetRow* Current() const;
	void DrawTabs(IBSPvpCanvas& C, const FBSPvpPalette& Pal) const;
	void DrawCard(IBSPvpCanvas& C, const FBSPvpPalette& Pal, int32 Index, bool bPad) const;
	void DrawHelp(IBSPvpCanvas& C, const FBSPvpPalette& Pal, bool bPad) const;
	void DrawDetail(IBSPvpCanvas& C, const FBSPvpPalette& Pal) const;
	/** Ce qui empêche cet achat, en vouvoyant ; vide s'il est possible ou déjà fait. */
	FString WhyNot(const FBSForgeSheetRow& R) const;

	const FBSMenuTexts* Texts;
	FBSHudTuning Tuning;
	float AgainS = 0.3f;
	FBSStickStepper Stepper;
	TArray<FPage> Pages;
	TArray<FBSForgeCost> Purse;
	int32 WeaponRank = 0;
	int32 WeaponMax = 0;
	int32 Page = 0;
	int32 Row = 0;
	bool bOpen = false;
	bool bReduceMotion = false;
	FString Ask;
	TArray<FString> Sounds;
	float LockS = 0.f;
	float Shown = 0.f;
	float SinceCards = 0.f;
	float Lift[3] = {0.f, 0.f, 0.f};
	/** Éclat de la carte achetée, secousse de la carte refusée. */
	float BoughtLeft = 0.f;
	int32 BoughtRow = 0;
	float DeniedLeft = 0.f;
};
