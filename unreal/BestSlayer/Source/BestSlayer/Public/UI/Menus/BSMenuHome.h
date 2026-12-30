#pragma once

#include "CoreMinimal.h"
#include "UI/Menus/BSMenuBench.h"
#include "UI/Menus/BSMenuCatalog.h"
#include "UI/Menus/BSMenuHearth.h"
#include "UI/Menus/BSMenuPage.h"

/** Partie demandée au lancement. */
struct FBSMenuLaunch
{
	FString Hero;
	FString Map;
	FString Mode;
	FString Difficulty;
	/** Texte tapé dans le champ de graine. */
	FString SeedText;
	/** Graine lue (0 : au hasard). */
	int64 Seed = 0;
	/** Épreuves du Banc d'épreuve choisies (mutateurs `epreuve`), en solo seulement. */
	TArray<FString> Trials;
};

/** Ligne du tableau par héros (Records). */
struct FBSMenuHeroRecord
{
	FString Name;
	int32 Games = 0;
	int32 Victories = 0;
	/** Partie complète, en secondes ; 0 : aucune victoire. */
	float BestTime = 0.f;
	/** Vitesse de jeu de ce record : sous 1, il porte sa marque. */
	float BestPace = 1.f;
	int32 BestLevel = 0;
	/** Record de la partie courte, tenu à part. */
	float ShortTime = 0.f;
	float ShortPace = 1.f;
};

/** Ce que l'accueil sait du joueur (profil, dernière partie choisie). */
struct FBSMenuProfile
{
	int32 Games = 0;
	int32 Victories = 0;
	int32 Defeats = 0;
	int32 Abandons = 0;
	int32 Kills = 0;
	int32 BestLevel = 0;
	/** Partie complète, en secondes ; 0 : aucun record. */
	float BestTime = 0.f;
	/** Vitesse de jeu de ce record : sous 1, il porte sa marque. */
	float BestPace = 1.f;
	/** Record de la partie courte, tenu à part. */
	float ShortTime = 0.f;
	float ShortPace = 1.f;
	int32 Pm = 0;
	int64 Damage = 0;
	/** Temps de jeu (s). */
	double Played = 0.0;
	/** Héros joués, du plus au moins joué. */
	TArray<FBSMenuHeroRecord> Heroes;
	/** Objectifs de maîtrise en cours : les seuls qui rapportent. */
	TArray<FBSMenuObjective> Objectives;
	/** Titre porté (vide : aucun), et s'il y en a au moins un à porter. */
	FString Title;
	bool bHasTitles = false;
	/** « titre « Recrue de la Cour » », le plus récent d'abord. */
	TArray<FString> Unlocks;
	/** Derniers résultats, le plus récent d'abord (« Victoire  ·  Fantassin  ·  12:04 »). */
	TArray<FString> Recent;
	/** Date et niveau de chaque ligne de Recent (« 23/12/2026  ·  niv. 14 »). */
	TArray<FString> RecentInfo;
	/** Partie de chaque ligne de Recent, pour la rejouer à l'identique ; SeedText vide : graine inconnue (ancienne ligne). */
	TArray<FBSMenuLaunch> RecentRuns;
	/** Dernière partie, pour ce que Vulcain en dit au hub : « won », « lost » ou « abandoned », durée, éliminations. Vide : aucune. */
	FString LastResult;
	float LastSeconds = 0.f;
	int32 LastKills = 0;
	/** Partie suspendue à reprendre (vide : aucune). */
	FString Suspended;
	/** Son arène et sa difficulté, en identifiants. */
	FString SuspendedMap;
	FString SuspendedDifficulty;
	/** Pourquoi elle n'est plus jouable (jeu mis à jour, fichier abîmé) ; vide : jouable. */
	FString SuspendedWhy;
	bool CanResume() const { return !Suspended.IsEmpty() && SuspendedWhy.IsEmpty(); }
	/** Aucune partie finie : l'accueil propose de sous-titrer les sons, sans attendre qu'on trouve l'option. */
	bool bOfferCaptions = false;
	bool bCaptions = false;
	FBSMenuLaunch Last;
	FBSMenuHearth Hearth;
	/** Partie de groupe en préparation : tout le contenu est ouvert, le Banc d'épreuve attend une partie solo. */
	bool bTeam = false;
};

enum class EBSMenuHomePhase : uint8 { Main, Hero, Setup, Bench };

/**
 * Accueil (main_menu.gd) : entrées principales, puis choix du héros en pied, puis réglages de la partie.
 * Événements : « launch » (lire GetLaunch), « resume », « versus » (salon du Débordement), « tutorial », « hub », « court », « credits », « practice »,
 * « options », « bug », « quit », « captions » (Arg « 1 » ou « 0 ») ; au vestiaire du hub, « wear_hero » (Arg : le héros à porter).
 */
class BESTSLAYER_API FBSMenuHome : public FBSMenuScreen
{
public:
	FBSMenuHome(const FBSMenuCatalog& InCatalog, const FBSMenuProfile& InProfile, EBSMenuHomePhase Start = EBSMenuHomePhase::Main);

	/** Vestiaire du hub : « Choisir » habille le joueur sur place au lieu de préparer une partie. */
	bool bWardrobe = false;
	/** « Rejouer » d'une partie passée : héros, arène et mode viennent du profil, la graine d'ici. */
	void PresetSeed(const FString& Code) { Launch.SeedText = Code; }
	/** Entrée qui reçoit le focus à l'ouverture : celle par où le joueur était parti. À appeler avant Resize ; inconnue, elle est ignorée. */
	void StartOn(const FString& Id) { StartId = Id; }
	/** Même profil, relu dans une autre langue : les choix en cours restent. */
	void Reread(const FBSMenuProfile& Fresh)
	{
		const bool bTeam = Profile.bTeam;
		Profile = Fresh;
		Profile.bTeam = bTeam;
	}

	/** Sous-titres changés ailleurs (options) : la proposition suit. */
	void SetCaptions(bool bOn);

	EBSMenuHomePhase GetPhase() const { return Phase; }
	const FBSMenuLaunch& GetLaunch() const { return Launch; }
	const FBSMenuHero& CurrentHero() const { return Catalog.Heroes[HeroIndex]; }
	virtual void Typed(const FString& Text) override;
	virtual bool IsTyping() const override { return bTyping; }

protected:
	virtual void Rebuild() override;
	virtual void OnTick(float Dt) override;
	virtual void OnAccept(const FBSMenuItem& Item) override;
	virtual void OnBack() override;
	virtual void OnFocus(const FBSMenuItem& Item) override;
	virtual bool OnInput(EBSMenuInput In) override;
	virtual void OnConfirmed(const FBSMenuEvent& E) override;
	virtual void OnPaint(IBSMenuCanvas& C) const override;
	virtual bool AcceptsInput() const override { return LaunchT < 0.f; }

private:
	const FBSMenuCatalog& Catalog;
	FBSMenuProfile Profile;
	FBSMenuLaunch Launch;
	EBSMenuHomePhase Phase = EBSMenuHomePhase::Main;
	/** Phase d'ouverture : « Hub > Porte de l'Arène » ouvre directement le choix du héros, Retour ferme alors l'écran. */
	EBSMenuHomePhase FirstPhase = EBSMenuHomePhase::Main;
	float PhaseT = 0.f;
	/** 0 : héros au centre (choix) ; 1 : héros à gauche (réglages). */
	float Slide = 0.f;
	FString StartId;
	int32 HeroIndex = 0;
	int32 LastHeroIndex = -1;
	float HeroT = 1.f;
	bool bCombos = false;
	bool bTyping = false;
	bool bSeedOk = true;
	bool bIntroSkipped = false;
	/** ≥ 0 : fondu au noir avant l'événement « launch ». */
	float LaunchT = -1.f;

	void Go(EBSMenuHomePhase Next);
	void ShowHero(int32 Index);
	void StartLaunch();
	void EndTyping();
	void BuildMain(TArray<FBSMenuItem>& Out) const;
	void BuildHero(TArray<FBSMenuItem>& Out) const;
	void BuildSetup(TArray<FBSMenuItem>& Out) const;
	void PaintMain(IBSMenuCanvas& C) const;
	void PaintHero(IBSMenuCanvas& C) const;
	void PaintSetup(IBSMenuCanvas& C) const;
	void PaintBench(IBSMenuCanvas& C) const;
	FBSMenuBench Bench() const;
	/** Une épreuve sans effet avec la difficulté choisie se décoche. */
	void DropIdleTrials();
	bool CanBench() const { return Profile.Hearth.bOn && Profile.Hearth.bWon && !Profile.bTeam && Catalog.Trials.Num() > 0; }
	/** Pourquoi cette arène ne s'ouvre pas ; vide : elle s'ouvre. */
	FString WhyClosed(const FBSMenuChoice& Map) const;
	void PaintArt(IBSMenuCanvas& C) const;
	void PaintHints(IBSMenuCanvas& C) const;
	float EntryAlpha(int32 Index) const;
};

/** Crédits et licences (credits_screen.gd) : liste défilante. Événement : « close ». */
class BESTSLAYER_API FBSMenuCredits : public FBSMenuScreen
{
public:
	explicit FBSMenuCredits(const FBSMenuCatalog& InCatalog) : FBSMenuScreen(InCatalog.Texts), Catalog(InCatalog) {}
	float GetScroll() const { return Scroll; }
	bool ShowsLicenses() const { return bLicenses; }

protected:
	virtual void Rebuild() override;
	virtual void OnTick(float Dt) override;
	virtual void OnAccept(const FBSMenuItem& Item) override;
	virtual void OnBack() override { Sound(EBSMenuSound::Back); Emit(TEXT("close")); }
	virtual bool OnInput(EBSMenuInput In) override;
	virtual void OnWheel(float Delta) override;
	virtual void OnPaint(IBSMenuCanvas& C) const override;

private:
	const FBSMenuCatalog& Catalog;
	float Scroll = 0.f;
	float Target = 0.f;
	/** Hauteur du contenu, mesurée au dessin (dépend de la police). */
	mutable float ContentHeight = 0.f;
	/** Où commencent les licences entières, défilement nul. */
	mutable float LicensesAt = 0.f;
	bool bLicenses = false;
	/** Les licences viennent de s'ouvrir : y descendre dès que leur place est mesurée. */
	bool bGoToLicenses = false;
	void ScrollBy(float Px);
};
