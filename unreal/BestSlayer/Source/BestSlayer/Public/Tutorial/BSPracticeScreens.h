#pragma once

// Écrans du mode Entraînement, SANS moteur (practice_panel.gd) : panneau F1 posé à droite, qui laisse voir le combat, et
// affichage permanent du héros et du boss.

#include "CoreMinimal.h"
#include "Tutorial/BSPracticeRules.h"
#include "Tutorial/BSTrainingDanger.h"
#include "Tutorial/BSTrainingDraw.h"
#include "UI/Menus/BSMenuCatalog.h"

struct FBSPracticeBoss
{
	FString Id;
	FString Name;
};

/** Affichage permanent : héros, boss, dégâts par seconde. */
class BESTSLAYER_API FBSPracticeOverlay : public IBSTrainingOverlay
{
public:
	explicit FBSPracticeOverlay(const FBSMenuCatalog& InCatalog) : Catalog(InCatalog) {}
	/** Panneau ouvert : le rappel de la touche et les DPS s'effacent, il les montre lui-même. */
	bool bPanel = false;
	bool bShield = false;
	int32 Dps = 0;
	/** Boss en vie : nom vide s'il n'y en a pas. */
	FString Boss;
	float BossRatio = 0.f;
	int32 BossPhase = 1;
	/** Héros à terre, avant sa relance. */
	bool bDown = false;
	/** Coups reçus, dangers hors de l'image et entrée du boss. */
	FBSTrainingDanger Danger;
	virtual void Paint(IBSMenuCanvas& C) const override;

protected:
	virtual void OnTick(float Dt) override;

private:
	const FBSMenuCatalog& Catalog;
	/** Vie du boss qui rejoint la vraie : la perte se voit. */
	float BossTrail = 0.f;
};

/**
 * Panneau. Événements : « summon » (Arg : boss), « clear », « level », « cheats » (l'état est dans GetCheats), « close ».
 * Le jeu continue derrière lui.
 */
class BESTSLAYER_API FBSPracticePanel : public FBSMenuScreen
{
public:
	FBSPracticePanel(const FBSMenuCatalog& InCatalog, const TArray<FBSPracticeBoss>& InBosses, const FBSPracticeCheats& InCheats)
		: FBSMenuScreen(InCatalog.Texts), Catalog(InCatalog), Bosses(InBosses), Cheats(InCheats) {}
	const FBSPracticeCheats& GetCheats() const { return Cheats; }
	int32 Dps = 0;
	int32 Level = 0;
	/** « Boss invoqué : … » ; vide : rien. */
	void SetNotice(const FString& Text) { Notice = Text; NoticeAge = 0.f; }

protected:
	virtual void Rebuild() override;
	virtual void OnTick(float Dt) override { NoticeAge += Dt; }
	virtual void OnAccept(const FBSMenuItem& Item) override;
	virtual void OnAdjust(const FBSMenuItem& Item, int32 Step) override;
	virtual void OnBack() override { Sound(EBSMenuSound::Back); Emit(TEXT("close")); }
	virtual void OnPaint(IBSMenuCanvas& C) const override;

private:
	const FBSMenuCatalog& Catalog;
	TArray<FBSPracticeBoss> Bosses;
	FBSPracticeCheats Cheats;
	FString Notice;
	float NoticeAge = 99.f;
	FBSMenuRect Plate() const { return FBSMenuRect{Width - 48.f - 470.f, 40.f, 470.f, 960.f}; }
	bool Change(const FString& Id, int32 Step);
};
