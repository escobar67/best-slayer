#pragma once

#include "CoreMinimal.h"
#include "Hub/BSForgeSheetModel.h"
#include "PvP/BSPvpCanvas.h"

/** Commandes de la bande de la forge ; toutes les autres touches vont au héros. */
enum class EBSPvpForgeKey : uint8 { Prev, Next, PrevPage, NextPage, HoldDown, HoldUp, HoldUpClose, PickFirst, PickSecond, PickThird };

/**
 * Forge du Débordement : un étal étroit contre le bord droit, sans voile, sans pause ni souris. Le héros, sa visée et le sol
 * autour de lui restent visibles, et il continue de bouger et de frapper. Trois pages au plus (arme, mutations, enchantement
 * de l'objet le plus rare), trois cartes au plus par page, l'une sous l'autre ; celle qu'on choisit s'ouvre sur sa description.
 * Molette ou haut et bas pour choisir, gauche et droite pour changer de page. La touche Interagir
 * tenue forge ; brève, elle ferme au clavier (comme en solo) et passe à la carte suivante à la manette, sans quitter les sticks.
 * Rien d'autre n'achète : un chiffre ne fait que choisir sa carte.
 * Elle ne décide rien : TakeAsk dit au HUD quoi demander à FBSPvpForge.
 */
class BESTSLAYER_API FBSPvpForgeBand
{
public:
	struct FPage
	{
		/** « Arme », « Mutations » ou « Enchantement ». */
		FString Title;
		/** Objet à enchanter ; vide pour les deux premières pages. */
		FString ItemId;
		FString ItemName;
		TArray<FBSForgeSheetRow> Rows;
		/** Enchantement tout juste posé : la page reste le temps de l'éclat, puis s'en va. */
		bool bLeaving = false;
		bool CanBuy() const;
	};

	/** InTexts doit vivre autant que la bande. AgainS : verrou après une ouverture ou un achat. */
	FBSPvpForgeBand(const FBSMenuTexts& InTexts, float InAgainS);
	/** Verrou après un achat, lu dans pvp_forge.json. */
	void SetAgain(float Seconds) { AgainS = Seconds; }
	void SetComfort(bool bInReduceMotion) { bReduceMotion = bInReduceMotion; }

	/** S'ouvre là où le joueur en était si quelque chose s'y paie, sinon sur la première page payable. */
	void Open(const FBSForgeSheet& Sheet);
	/** Mêmes page et carte, valeurs neuves (achat fait, or ramassé). */
	void Refresh(const FBSForgeSheet& Sheet);
	void Close();
	bool IsOpen() const { return bOpen; }

	void Press(EBSPvpForgeKey Key);
	void Tick(float Dt);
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
	/** Place la plus grande que la bande puisse prendre. */
	static FBSMenuRect Bounds(float W);

	/** Touche affichée (réglages du joueur) ; vide : celle de départ. */
	FString BuyKey;
	/** Touches restées à la forge ; fausses quand le joueur les a réglées sur son héros : l'aide ne les montre plus. */
	bool bPageKeys = true;
	bool bPickKeys[3] = {true, true, true};

private:
	void Build(const FBSForgeSheet& Sheet);
	void Move(int32 Step);
	void Cycle();
	void Buy();
	void Turn(int32 Step);
	void Land(int32 OldPage, int32 OldRow);
	void DropLeaving();
	int32 Payable() const;
	const FBSForgeSheetRow* Current() const;
	/** Ce que la carte choisie montre en s'ouvrant, et la hauteur qu'il faut. */
	struct FDetail
	{
		TArray<FString> Lines;
		FString Why;
		bool bValue = false;
		float High = 0.f;
	};
	FDetail DetailOf(IBSPvpCanvas& C, const FBSForgeSheetRow& Now) const;
	void DrawHead(IBSPvpCanvas& C, const FBSPvpPalette& Pal, const FBSMenuRect& R) const;
	void DrawTabs(IBSPvpCanvas& C, const FBSPvpPalette& Pal, const FBSMenuRect& Bar) const;
	void DrawCard(IBSPvpCanvas& C, const FBSPvpPalette& Pal, int32 Index, const FBSMenuRect& R, const FDetail& More, bool bPad) const;
	void DrawDetail(IBSPvpCanvas& C, const FBSPvpPalette& Pal, const FBSForgeSheetRow& Now, const FBSMenuRect& R, const FDetail& More, float A) const;
	void DrawHelp(IBSPvpCanvas& C, const FBSPvpPalette& Pal, const FBSMenuPoint& At, bool bPad) const;
	/** Ce qui empêche cet achat, en vouvoyant ; vide s'il est possible ou déjà fait. */
	FString WhyNot(const FBSForgeSheetRow& R) const;

	const FBSMenuTexts* Texts;
	float AgainS = 0.3f;
	TArray<FPage> Pages;
	/** Objet suivant à enchanter, le temps que l'enchantement posé se montre. */
	FPage After;
	/** Objet de la page d'enchantement. */
	FString OnItem;
	TArray<FBSForgeCost> Purse;
	int32 WeaponRank = 0;
	int32 WeaponMax = 0;
	int32 Page = 0;
	int32 Row = 0;
	/** Où le joueur en était à la dernière fermeture. */
	FString KeptTitle;
	FString KeptItem;
	int32 KeptRow = 0;
	bool bOpen = false;
	bool bReduceMotion = false;
	FString Ask;
	TArray<FString> Sounds;
	float LockS = 0.f;
	/** Touche unique de la manette : temps tenu ; −1 : relâchée. */
	float HeldS = -1.f;
	/** Durée vraie de l'appui, verrou compris : un appui long sous le verrou n'est pas un appui bref. */
	float PressedS = 0.f;
	float Shown = 0.f;
	float SinceCards = 0.f;
	float Lift[3] = {0.f, 0.f, 0.f};
	/** Éclat de la carte achetée, secousse de la carte refusée. */
	float BoughtLeft = 0.f;
	int32 BoughtRow = 0;
	float DeniedLeft = 0.f;
};
