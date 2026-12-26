#pragma once

#include "CoreMinimal.h"
#include "Core/BSLangue.h"
#include "UI/Menus/BSMenuCatalog.h"
#include "UI/Menus/BSMenuPage.h"

/** Objet ou augment affiché dans la fiche de pause et l'écran de fin. */
struct FBSMenuPicked
{
	FString Id;
	FString Name;
	/** « commun », « rare », « super_rare », « epique », « legendaire », « unique ». */
	FString Rarity;
	FString Description;
	/** Effet spécial (étiquette de dégâts « item:<effet> ») et pièce du kit renforcée. */
	FString Special;
	FString Kit;
	/** Emblème (chemin relatif à assets/ui) ; vide : emblème par défaut. */
	FString Emblem;
	/** Fond peint derrière l'emblème et mots de l'effet (étiquettes) : le tutoriel les montre comme en partie. */
	FString Ground;
	TArray<FString> Tokens;
	int32 Count = 1;
	/** Augment du kit (liste) plutôt qu'objet (emplacement). */
	bool bAugment = false;
	/** Exemplaires brûlés au Brasier : leurs bonus sont partis, leur braise est dans la liste des notes. */
	int32 Burned = 0;
	/** Il n'en reste aucun d'actif. */
	bool IsAsh() const { return Burned > 0 && Burned >= Count; }
	/** L'effet, précédé de ce que le Brasier en a pris ; mêmes mots que la fiche du héros. */
	FString Told() const { return IsAsh() ? BS_TR("Brûlée : ne fait plus effet") : Burned > 0 ? BurnedOf(Burned, Count) + TEXT(" ") + Description : Description; }
	/** « 1 sur 3 brûlée. » */
	static FString BurnedOf(int32 Lost, int32 Owned) { return Lost > 1 ? BS_SAY("%d sur %d brûlées.", Lost, Owned) : BS_SAY("%d sur %d brûlée.", Lost, Owned); }
};

/** Une stat mise en avant, écrite comme dans la fiche du héros. Sign : 1 aide le héros, −1 le gêne, 0 inchangée. */
struct FBSMenuStat
{
	FString Label;
	FString Value;
	int32 Sign = 0;
};

/** Transformation gagnée ou mutateur de la partie : nom et effet. */
struct FBSMenuNote
{
	FString Name;
	FString Effect;
	FBSMenuColor Color;
	/** Image peinte, relative à assets/ui ; vide : une barre de couleur. */
	FString Emblem = FString();
	/** Forge : ce que c'est (« Mutation »), et ce que ça coûte jusqu'à la fin de la partie. */
	FString Kind = FString();
	FString Toll = FString();
};

/** État de la partie au moment de la pause. Une valeur négative n'est pas connue du jeu : elle ne s'affiche pas. */
struct FBSMenuRun
{
	FString Hero;
	int32 Level = 0;
	int32 Wave = 0;
	int32 FinalWave = 0;
	float Time = 0.f;
	float Health = 0.f;
	float MaxHealth = 0.f;
	/** Trois au plus ; vide : la vie prend tout le bandeau. */
	TArray<FBSMenuStat> Headline;
	TArray<FBSMenuNote> Forms;
	/** Mutations, braises et dettes de la forge : à lire, rien ne s'y achète. */
	TArray<FBSMenuNote> Forge;
	TArray<FBSMenuNote> Mutators;
	int32 Kills = -1;
	int64 Gold = -1;
	int64 Taken = -1;
	int64 Dealt = -1;
	TArray<FBSMenuPicked> Picked;
	/** Suspendre : absent, plus tard (fin de vague) ou possible. */
	bool bSuspendExists = false;
	bool bSuspendNow = false;
	/** Pourquoi c'est refusé, sous la ligne. */
	FString SuspendWhy;
	/** Ce que la reprise ne rendra pas (marchand, Faille) : confirmé avant de suspendre. */
	FString SuspendLoss;
	bool bHub = true;
	/** Tutoriel ou entraînement : ni abandon ni défaite comptée. */
	bool bTraining = false;
	/** Partie en ligne : elle continue pendant ce menu. bHost : ce joueur l'héberge, son départ l'arrête pour tous. */
	bool bOnline = false;
	bool bHost = false;
	/** Pause que le joueur n'a pas demandée : pourquoi (fenêtre quittée, manette coupée). */
	FString Away;
	/** Touches du joueur pour les commandes des combos : clavier et souris, puis manette. */
	FString AttackKey[2] = {FString(TEXT("Clic G")), FString(TEXT("RT"))};
	FString JumpKey[2] = {FString(TEXT("Espace")), FString(TEXT("A"))};
};

namespace BSMenuRarity
{
	BESTSLAYER_API FBSMenuColor Color(const FString& Rarity);
	/** « Super rare », avec l'accent et la casse du jeu. */
	BESTSLAYER_API FString Name(const FString& Rarity);
	/** 0 : la plus haute (unique). */
	BESTSLAYER_API int32 Order(const FString& Rarity);
}

/**
 * Pause (pause_menu.gd, pause_sheet.gd). Événements : « resume », « suspend », « home », « hub », « quit », « abandon », « options ».
 * En ligne, « online.leave » part une fois juste avant « home » ou « quit », et la partie ne se suspend pas.
 */
class BESTSLAYER_API FBSMenuPause : public FBSMenuScreen
{
public:
	FBSMenuPause(const FBSMenuCatalog& InCatalog, const FBSMenuRun& InRun);
	bool ShowsCombos() const { return bCombos; }
	/** Longue partie : tout passe en cases à parcourir, l'effet de la case choisie s'écrit en entier dessous. */
	bool IsDense() const { return bDense; }
	int32 ChosenTile() const { return Chosen; }
	FString ChosenName() const { return Tiles.IsValidIndex(Chosen) ? Tiles[Chosen].Name : FString(); }
	FString ChosenEffect() const { return Tiles.IsValidIndex(Chosen) ? Tiles[Chosen].Effect : FString(); }

protected:
	virtual void Rebuild() override;
	virtual void OnAccept(const FBSMenuItem& Item) override;
	virtual void OnConfirmed(const FBSMenuEvent& E) override;
	virtual void OnBack() override;
	virtual bool OnInput(EBSMenuInput In) override;
	virtual void OnFocus(const FBSMenuItem& Item) override;
	virtual void OnWheel(float Delta) override;
	virtual EBSMatter Stuff() const override;
	virtual void OnPaint(IBSMenuCanvas& C) const override;

private:
	const FBSMenuCatalog& Catalog;
	FBSMenuRun Run;
	/** Ligne au-dessus des sorties qui perdent la partie ; 0 : absente. */
	float LossY = 0.f;
	/** Haut du bloc « Cette partie », toujours sous la dernière entrée du menu. */
	float RunY = 640.f;
	bool bCombos = false;
	/** « Quitter… » ouvert : les sorties remplacent le menu. */
	bool bLeaving = false;

	/** Une case de la liste dense. */
	struct FTile
	{
		FString Name;
		FString Effect;
		FString Emblem;
		FString Kind;
		FString Toll;
		FBSMenuColor Tint;
		int32 Count = 1;
		int32 Row = 0;
		int32 Column = 0;
	};
	struct FHead
	{
		FString Title;
		int32 Row = 0;
	};
	TArray<FTile> Tiles;
	TArray<FHead> Heads;
	bool bDense = false;
	int32 Chosen = 0;
	/** Première rangée visible de la liste dense. */
	int32 TopRow = 0;
	int32 RowTotal = 0;
	/** Colonnes de la dernière mise en page : si elles changent, la case choisie revient à l'écran. */
	int32 LaidWide = 0;
	/** Les combos ont été ouverts depuis la liste : on y revient en les fermant. */
	bool bFromList = false;
	/** Dernière entrée du menu quittée pour la liste : « gauche » y revient. */
	FString MenuFocus;

	float SheetW() const { return FMath::Min(Width - 96.f - SheetX(), 1080.f); }
	int32 Columns() const { return SheetW() < 900.f ? 2 : 3; }
	void BuildTiles();
	bool FitsOpen() const;
	int32 TotalOf(bool bAugment) const;
	FBSMenuRect TileRect(int32 Index) const;
	bool TileVisible(int32 Index) const;
	int32 TileOf(const FString& Id) const;
	void Reveal(int32 Index);
	void Choose(int32 Index);
	void SetCombos(bool bOpen);
	void SetLeaving(bool bOpen);
	bool MoveInList(EBSMenuInput In);
	void PaintRoll(IBSMenuCanvas& C, float K) const;
	void PaintPocket(IBSMenuCanvas& C, const FBSMenuRect& R, bool bEmpty = false) const;
	void PaintNotes(IBSMenuCanvas& C, float X, float Y, float W) const;
	void PaintDense(IBSMenuCanvas& C, float X, float W) const;
	float SheetX() const { return FMath::Clamp(Width * 0.365f, 630.f, 700.f); }
	/** Bas du contenu de la fiche : la trousse s'arrête dessous. */
	float SheetBottom() const;
	void PaintSheet(IBSMenuCanvas& C, const FBSMenuHero& H, float X, float W) const;
	void PaintCombos(IBSMenuCanvas& C, const FBSMenuHero& H, float X, float W) const;
	void PaintRun(IBSMenuCanvas& C) const;
};
