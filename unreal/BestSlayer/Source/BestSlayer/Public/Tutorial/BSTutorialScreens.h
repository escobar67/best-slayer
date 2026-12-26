#pragma once

// Écrans du tutoriel, SANS moteur (tutorial.gd) : consigne en cours, touches, noms des stations, et les quatre panneaux
// (forge, Faille, cartes, vestiaire). Mêmes primitives que les menus : dessinés par Slate dans le jeu, par les aperçus au cloud.

#include "CoreMinimal.h"
#include "Tutorial/BSTrainingDanger.h"
#include "Tutorial/BSTrainingDraw.h"
#include "Tutorial/BSTutorialModel.h"
#include "UI/Hud/BSRunOfferBoard.h"
#include "UI/Menus/BSMenuCatalog.h"

/** Repère de l'étape en cours, projeté à l'écran. */
struct FBSTutorialGuide
{
	bool bOn = false;
	FBSMenuPoint Anchor;
	/** Faux : derrière la caméra ; Anchor.X dit alors de quel côté se tourner. */
	bool bInFront = false;
	/** Distance du héros (m). */
	float Distance = 0.f;
};

/** Affichage du tutoriel par-dessus le jeu. */
class BESTSLAYER_API FBSTutorialOverlay : public IBSTrainingOverlay
{
public:
	/** Durées (s) : reproche « touché », bannière de fin. */
	static constexpr float CueS = 3.f;
	static constexpr float BannerS = 3.6f;
	static constexpr float ComboS = 1.3f;

	FBSTutorialOverlay(const FBSMenuCatalog& InCatalog, const FBSTutorialConfig& InConfig, const FBSTutorialModel& InModel)
		: Catalog(InCatalog), Config(InConfig), Model(InModel) {}
	/** Stations d'abord, mannequins ensuite (ils s'écartent des noms déjà posés). */
	TArray<FBSMenuHubLabel> Labels;
	FBSTutorialGuide Guide;
	/** Une action vient d'être réussie : elle reste cochée un instant ; la dernière lance la bannière. */
	void NoteDone(const FString& GoalId);
	/** Coup reçu dans la zone rouge ; TurnDeg : côté d'où il vient (0 devant, 90 à droite). */
	void NoteHit(float TurnDeg = 0.f) { HitAge = 0.f; Danger.NoteHurt(TurnDeg); }
	/** Bord rouge du coup reçu, le même qu'à l'Entraînement. */
	FBSTrainingDanger Danger;
	/** Une technique du héros vient de se jouer (charge prête, percée touchée…) : elle est nommée un instant. */
	void NoteCombo(const FString& Text) { Combo = Text; ComboAge = 0.f; }
	/** Leçon finie et bannière effacée : l'écran de fin peut venir. */
	bool IsBannerOver() const { return Model.IsComplete() && BannerAge >= BannerS; }
	bool IsFlashing() const { return FlashAge < FBSTutorialModel::DoneFlashS && !FlashId.IsEmpty(); }
	virtual void Paint(IBSMenuCanvas& C) const override;

protected:
	virtual void OnTick(float Dt) override;

	/** Place laissée à gauche du bloc du héros, sur une surface déjà agrandie de Zoom. */
	static float KeysRoom(float ScreenW, float Zoom);
private:
	const FBSMenuCatalog& Catalog;
	const FBSTutorialConfig& Config;
	const FBSTutorialModel& Model;
	FString FlashId;
	float FlashAge = 99.f;
	float HitAge = 99.f;
	float BannerAge = 99.f;
	FString Combo;
	float ComboAge = 99.f;
	void PaintPlate(IBSMenuCanvas& C) const;
	FBSMenuColor LessonTint(const FString& GoalId) const;
	/** Rend la ligne de base libre au-dessus du bandeau des touches. */
	float PaintKeys(IBSMenuCanvas& C) const;
	/** Capacité demandée par l'étape en cours (« dash », « skill », « ultimate ») ; vide : aucune. */
	FString WantedPiece() const;
	void PaintGuide(IBSMenuCanvas& C) const;
};

/** Panneau d'explication : la forge ou la Faille. Événement : « close ». */
class BESTSLAYER_API FBSTutorialInfo : public FBSMenuScreen
{
public:
	enum class ETopic : uint8 { Forge, Rift };
	FBSTutorialInfo(const FBSMenuCatalog& InCatalog, ETopic InTopic, const TArray<FString>& InLines, const FString& InHero)
		: FBSMenuScreen(InCatalog.Texts), Topic(InTopic), Lines(InLines), Hero(InHero) {}

protected:
	virtual void Rebuild() override;
	virtual void OnAccept(const FBSMenuItem&) override { OnBack(); }
	virtual void OnBack() override { Sound(EBSMenuSound::Back); Emit(TEXT("close")); }
	virtual void OnPaint(IBSMenuCanvas& C) const override;

private:
	ETopic Topic;
	TArray<FString> Lines;
	FString Hero;
	FBSMenuRect Frame() const;
	void PaintSign(IBSMenuCanvas& C, const FString& Line, const FBSMenuRect& R) const;
};

/** Fin de la leçon : rappel de ce qui est appris, puis où aller. Événements : « home », « wardrobe », « close » (rester). */
class BESTSLAYER_API FBSTutorialEnd : public FBSMenuScreen
{
public:
	/** Le joueur frappait peut-être encore : l'écran n'écoute qu'après ce délai (s). */
	static constexpr float DeafS = 0.5f;
	FBSTutorialEnd(const FBSMenuCatalog& InCatalog, const FBSTutorialModel& InModel, const FString& InHero, const FBSMenuColor& InDanger)
		: FBSMenuScreen(InCatalog.Texts), Catalog(InCatalog), Model(InModel), Hero(InHero), DangerTint(InDanger) {}

protected:
	virtual void Rebuild() override;
	virtual bool AcceptsInput() const override { return Time >= DeafS; }
	virtual void OnAccept(const FBSMenuItem& Item) override;
	virtual void OnBack() override { Sound(EBSMenuSound::Back); Emit(TEXT("close")); }
	virtual void OnPaint(IBSMenuCanvas& C) const override;

private:
	const FBSMenuCatalog& Catalog;
	const FBSTutorialModel& Model;
	FString Hero;
	FBSMenuColor DangerTint;
	FBSMenuRect Frame() const;
};

/** Autel : trois vraies cartes, une seule à prendre, sans rien donner. Événements : « card » (Arg : objet), puis « close ». */
class BESTSLAYER_API FBSTutorialCards : public FBSMenuScreen
{
public:
	/** Temps laissé à la carte prise avant de refermer (s). */
	static constexpr float LeaveS = 0.7f;
	FBSTutorialCards(const FBSMenuCatalog& InCatalog, const TArray<FString>& InLines, const TArray<FBSMenuPicked>& InCards, bool bInReserve = true)
		: FBSMenuScreen(InCatalog.Texts), Lines(InLines), Cards(InCards), bReserve(bInReserve) {}
	const FString& GetChosen() const { return Chosen; }

protected:
	virtual void Rebuild() override;
	virtual void OnTick(float Dt) override;
	virtual void OnAccept(const FBSMenuItem& Item) override;
	virtual void OnBack() override;
	virtual bool AcceptsInput() const override { return Chosen.IsEmpty(); }
	virtual void OnPaint(IBSMenuCanvas& C) const override;

private:
	TArray<FString> Lines;
	TArray<FBSMenuPicked> Cards;
	/** Réglage du joueur : les niveaux attendent sa touche au lieu de couper le combat. */
	bool bReserve = true;
	FString Chosen;
	float ChosenAge = 0.f;
	bool bClosed = false;
	/** Ces cartes, comme l'écran d'une vraie partie les reçoit. */
	FBSRunOfferView View() const;
};

/** Vestiaire : changer de héros recommence la liste. Événements : « hero » (Arg : identifiant), « close ». */
class BESTSLAYER_API FBSTutorialWardrobe : public FBSMenuScreen
{
public:
	FBSTutorialWardrobe(const FBSMenuCatalog& InCatalog, const FString& InHero) : FBSMenuScreen(InCatalog.Texts), Catalog(InCatalog), Current(InHero) {}

protected:
	virtual void Rebuild() override;
	virtual void OnAccept(const FBSMenuItem& Item) override;
	virtual void OnBack() override { Sound(EBSMenuSound::Back); Emit(TEXT("close")); }
	virtual void OnFocus(const FBSMenuItem&) override { Sound(EBSMenuSound::HeroFocus); }
	virtual void OnPaint(IBSMenuCanvas& C) const override;

private:
	const FBSMenuCatalog& Catalog;
	FString Current;
};
