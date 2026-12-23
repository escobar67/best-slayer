#pragma once

#include "CoreMinimal.h"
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
	int32 Count = 1;
	/** Augment du kit (liste) plutôt qu'objet (emplacement). */
	bool bAugment = false;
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
	float DamageMult = 1.f;
	float SpeedMult = 1.f;
	float CooldownMult = 1.f;
	int32 Kills = -1;
	int64 Gold = -1;
	int64 Taken = -1;
	int64 Dealt = -1;
	TArray<FBSMenuPicked> Picked;
	/** Suspendre : absent, plus tard (fin de vague) ou possible. */
	bool bSuspendExists = false;
	bool bSuspendNow = false;
	bool bHub = true;
	/** Tutoriel ou entraînement : ni abandon ni défaite comptée. */
	bool bTraining = false;
};

namespace BSMenuRarity
{
	BESTSLAYER_API FBSMenuColor Color(const FString& Rarity);
	/** « Super rare », avec l'accent et la casse du jeu. */
	BESTSLAYER_API FString Name(const FString& Rarity);
	/** 0 : la plus haute (unique). */
	BESTSLAYER_API int32 Order(const FString& Rarity);
}

/** Pause (pause_menu.gd, pause_sheet.gd). Événements : « resume », « suspend », « home », « hub », « quit », « abandon », « options ». */
class BESTSLAYER_API FBSMenuPause : public FBSMenuScreen
{
public:
	FBSMenuPause(const FBSMenuCatalog& InCatalog, const FBSMenuRun& InRun) : FBSMenuScreen(InCatalog.Texts), Catalog(InCatalog), Run(InRun) {}
	bool ShowsCombos() const { return bCombos; }

protected:
	virtual void Rebuild() override;
	virtual void OnAccept(const FBSMenuItem& Item) override;
	virtual void OnBack() override;
	virtual bool OnInput(EBSMenuInput In) override;
	virtual void OnPaint(IBSMenuCanvas& C) const override;

private:
	const FBSMenuCatalog& Catalog;
	FBSMenuRun Run;
	bool bCombos = false;
	float SheetX() const { return FMath::Max(FMath::Max(Width * 0.4f, 690.f), Width - 96.f - 1080.f); }
	void PaintSheet(IBSMenuCanvas& C, const FBSMenuHero& H, float X, float W) const;
	void PaintCombos(IBSMenuCanvas& C, const FBSMenuHero& H, float X, float W) const;
	void PaintRun(IBSMenuCanvas& C) const;
};
