#pragma once

// Hub « Parvis des Astres », SANS moteur : stations, étiquettes à l'écran, mannequin, atelier de combos, panneaux
// (hub.gd, hub_station.gd, training_dummy.gd). Positions du plan de Godot (x à droite, z vers le sud), en mètres.

#include "CoreMinimal.h"
#include "UI/Menus/BSMenuHome.h"

struct FBSMenuStation
{
	/** « arena_door », « wardrobe », « records », « foyer », « combos ». */
	FString Id;
	FString Title;
	float X = 0.f;
	float Z = 0.f;
	/** Lumière douce de la station. */
	FBSMenuColor Color;
};

/** Étiquette projetée à l'écran (pixels de la base 1080p). */
struct FBSMenuHubLabel
{
	FString Text;
	/** Seconde ligne (mannequin : dernier coup, DPS). */
	FString Sub;
	FBSMenuPoint Anchor;
	/** Faux : derrière la caméra. */
	bool bInFront = false;
	/** Hors du cadre : ne peut pas être la station où l'on va, même si c'est la plus proche. */
	bool bOffScreen = false;
	/** Station à portée : la touche s'affiche devant le nom. */
	bool bInside = false;
	/** Éloignement du héros (m) : une station lointaine s'efface un peu. */
	float Distance = 0.f;
	/** Profondeur devant la caméra (m), qui dit sa taille à l'écran ; 0 : inconnue, l'éloignement la remplace. */
	float Depth = 0.f;
	/** Le mannequin, et non une station. */
	bool bTarget = false;
	FBSMenuColor Tint;
};

/** Mannequin : dernier coup et dégâts par seconde sur une fenêtre glissante. */
class BESTSLAYER_API FBSMenuDummyMeter
{
public:
	static constexpr float WindowS = 5.f;
	void Hit(float Now, int32 Damage, const FString& MoveName);
	/** Oublie les coups sortis de la fenêtre. */
	void Tick(float Now);
	float Dps(float Now) const;
	int32 GetLast() const { return Last; }
	const FString& GetLastMove() const { return LastMove; }
	/** « Dernier coup : 42  ·  Finisher  ·  DPS 118 ». */
	FString Line(float Now) const;

private:
	struct FHit
	{
		float At = 0.f;
		int32 Damage = 0;
	};
	TArray<FHit> Hits;
	int32 Last = 0;
	FString LastMove;
};

/** Atelier de combos : les enchaînements du héros à réussir une fois sur le mannequin. */
class BESTSLAYER_API FBSMenuWorkshop
{
public:
	struct FGoal
	{
		/** Étiquettes de coup qui valident l'objectif, séparées par « | ». */
		FString Tags;
		FString TextKey;
		bool bDone = false;
		/** Moment de la réussite, pour l'éclat de la ligne. */
		float DoneAt = -10.f;
	};
	bool IsOpen() const { return bOpen; }
	/** Known non vide : seuls les objectifs dont le jeu sait reconnaître le coup sont proposés. */
	void Start(const FString& HeroId, const TArray<FString>& Known = TArray<FString>());
	void Stop() { bOpen = false; }
	/** Terminé, l'atelier se range seul après ce délai. */
	static constexpr float DoneS = 5.f;
	void Tick(float Now);
	/** Vrai si ce coup vient de valider un objectif. */
	bool Hit(const FString& Tag, float Now);
	int32 NumDone() const;
	bool IsComplete() const { return Goals.Num() > 0 && NumDone() == Goals.Num(); }
	const TArray<FGoal>& GetGoals() const { return Goals; }

private:
	bool bOpen = false;
	TArray<FGoal> Goals;
};

namespace BSMenuHub
{
	/** Rayon d'interaction des stations et hauteur de leur nom (m). */
	inline constexpr float Radius = 2.2f;
	inline constexpr float LabelHeight = 2.2f;
	inline constexpr float DummyLabelHeight = 2.6f;
	inline constexpr float LabelGapPx = 10.f;
	/** Plus près que cela du mannequin, le héros s'entraîne : aucun nom de station ne passe devant sa cible (m). */
	inline constexpr float TargetNearM = 6.f;
	/** Une autre station que la plus proche n'est nommée que de loin (m). */
	inline constexpr float FarNameM = 9.f;
	/** Demi-corps du mannequin vu à 1 m (px du canevas), et distance de côté sur laquelle un nom de station monte par-dessus lui. */
	inline constexpr float BodyPxAtOneM = 820.f;
	inline constexpr float LiftEasePx = 220.f;
	inline constexpr float DummyX = -9.f;
	inline constexpr float DummyZ = -5.f;
	inline constexpr float SpawnX = 0.f;
	inline constexpr float SpawnZ = 6.f;

	BESTSLAYER_API TArray<FBSMenuStation> Stations(const FBSMenuCatalog& Catalog, const FString& HeroId);
	/** Sous le nom du Foyer, de près : ce qui s'y rallume bientôt. */
	BESTSLAYER_API FString HearthLine(const FBSMenuHearth& State);
	/** Vulcain sur la dernière partie : « won », « lost » ou « abandoned », sa durée et ses éliminations ; Turn fait tourner les phrases. */
	BESTSLAYER_API FString SmithLine(const FString& Result, float Seconds, int32 Kills, int32 Turn);
	/** Station la plus proche à portée, −1 sinon. */
	BESTSLAYER_API int32 Nearest(const TArray<FBSMenuStation>& List, float X, float Z);
	/** Centre ramené dans l'écran, à Margin px des bords ; plus large que la zone utile : centré. */
	BESTSLAYER_API FBSMenuPoint ClampCenter(const FBSMenuPoint& Center, const FBSMenuPoint& Half, float ScreenW, float ScreenH, float Margin);
	/** De combien monter R pour qu'il ne touche aucun des autres rectangles (écart Gap). */
	BESTSLAYER_API float LiftToClear(const FBSMenuRect& R, const TArray<FBSMenuRect>& Others, float Gap);
	/** De combien monter le nom d'une station (rectangle R) pour passer au-dessus du mannequin et de son nom (Name). Continu : zéro loin de lui. */
	BESTSLAYER_API float LiftOverTarget(const FBSMenuRect& R, const FBSMenuRect& Name, const FBSMenuHubLabel& Target);
	/**
	 * Noms à montrer, dans l'ordre où les poser (rangs dans Labels) : aucun pendant l'atelier ; près du mannequin, lui puis la
	 * station où l'on va ; dans une station, elle seule ; sinon la plus proche d'abord, puis les lointaines.
	 */
	BESTSLAYER_API TArray<int32> NamesToShow(const TArray<FBSMenuHubLabel>& Labels, bool bTraining);
	/** Objectif de l'atelier avec les touches du joueur : « (clic maintenu) » devient « (RT maintenu) » à la manette. */
	BESTSLAYER_API FString GoalText(const FString& Text, const FString& Attack, const FString& Jump);
	/** Nom français d'un coup d'après son étiquette (training_dummy.gd > _move_name) ; vide si inconnu. */
	BESTSLAYER_API FString MoveName(const FBSMenuTexts& Texts, const FString& Tag);
}

/** Affichage du hub par-dessus le jeu : noms des stations, mannequin, aide de départ, atelier. Aucun focus. */
class BESTSLAYER_API FBSMenuHubOverlay
{
public:
	explicit FBSMenuHubOverlay(const FBSMenuCatalog& InCatalog) : Catalog(InCatalog) {}
	/** Stations et mannequin ; BSMenuHub::NamesToShow choisit ceux que l'on voit. */
	TArray<FBSMenuHubLabel> Labels;
	FBSMenuWorkshop Workshop;
	FBSMenuEnv Env;
	/** Touche du joueur pour entrer dans une station. */
	FString InteractKey = TEXT("F");
	/** Touches citées par les objectifs de l'atelier ; vides : « clic » et « saut » restent écrits. */
	FString AttackKey;
	FString JumpKey;
	float Time = 0.f;
	/** Consigne brève au centre bas (« ONDE D'ENTRAÎNEMENT · [clic droit]… »). */
	void ShowCue(const FString& Text, const FBSMenuColor& Tint, float Seconds);
	/** Phrase de la Veilleuse, à côté de sa flamme : dite une fois, à l'arrivée. */
	void Say(const FString& Text, const FBSMenuColor& Flame, float Seconds, float Delay = 0.f);
	/** Au retour de partie, ce qu'elle a rallumé : une grande brique tombe, se fend et montre ce qu'elle gardait (KindleS secondes). */
	void Kindle(const FBSMenuHearthGain& Gain);
	static constexpr float KindleS = 5.5f;
	/** Ce que dit la vasque ou le socle voisin ; vide : le héros s'est éloigné. La Veilleuse passe d'abord. */
	void SetSight(const FString& Text, const FBSMenuColor& Tint);
	/** Après elle, Vulcain, qui veille sur les armes, dit un mot de l'arme et de la dernière partie. Vide : il se tait. */
	void Reply(const FString& Text) { ReplyText = Text; }
	static constexpr float ReplyS = 7.f;
	static constexpr float ReplyGapS = 0.8f;
	bool IsReplying() const { return ReplyShare() > 0.f; }
	bool IsSaying() const { return Time >= SaidAt && Time - SaidAt < SaidS; }
	/** La consigne s'efface tout de suite. */
	void EndCue() { CueS = FMath::Min(CueS, Time - CueAt); }
	/** Fait paraître et s'effacer les noms en douceur ; à appeler à chaque image une fois Labels rempli. */
	void Settle(float Dt);
	void Paint(IBSMenuCanvas& C) const;

private:
	const FBSMenuCatalog& Catalog;
	FString CueText;
	FBSMenuColor CueTint;
	float CueAt = -10.f;
	float CueS = 0.f;
	FString SaidText;
	FString ReplyText;
	float ReplyShare() const;
	FBSMenuColor SaidTint;
	void PaintKindle(IBSMenuCanvas& C) const;
	FBSMenuHearthGain Kindled;
	float KindledAt = -100.f;
	float SaidAt = -100.f;
	float SaidS = 0.f;
	FString SightText;
	FBSMenuColor SightTint;
	bool bSight = false;
	float SightShare = 0.f;
	void PaintSmith(IBSMenuCanvas& C, float Seen) const;
	void PaintVoice(IBSMenuCanvas& C, const FString& Text, const FBSMenuColor& Tint, float Seen) const;
	/** Présence de chaque nom (0 à 1), par texte ; vide tant que Settle n'a pas servi. */
	struct FPresence { FString Text; float Share = 0.f; };
	TArray<FPresence> Presences;
	/** Noms qui en toucheraient un autre à la dernière image : ils s'effacent en douceur au lieu de sauter. */
	mutable TArray<FString> Crowded;
	float Share(const FBSMenuHubLabel& Label, bool bWanted) const;
	/** Dégâts mesurés, à lire dans l'atelier quand le mannequin n'a plus d'étiquette. */
	FString TargetLine() const;
	FBSMenuRect WorkshopRect(const IBSMenuCanvas& C) const;
	void PaintWorkshop(IBSMenuCanvas& C) const;
};

/**
 * Tableau des records, en deux onglets : progression (maîtrise, titre, objectifs en cours, dernières parties) et statistiques
 * (totaux, tableau par héros). Événements : « replay_run » et « copy_seed » (Arg : rang de la ligne), « next_title », « close ».
 */
class BESTSLAYER_API FBSMenuRecords : public FBSMenuScreen
{
public:
	/** Lignes de l'historique affichées. */
	static constexpr int32 MaxRuns = 5;
	/** « Copié » s'affiche ce temps, puis redevient « Copier ». */
	static constexpr float CopiedS = 1.5f;
	FBSMenuRecords(const FBSMenuCatalog& InCatalog, const FBSMenuProfile& InProfile) : FBSMenuScreen(InCatalog.Texts), Catalog(InCatalog), Profile(InProfile) {}
	/** Profil changé pendant que l'écran est ouvert (titre porté) : focus et onglet restent. */
	void SetProfile(const FBSMenuProfile& Fresh) { Profile = Fresh; Rebuild(); }
	int32 GetTab() const { return Tab; }

protected:
	virtual void Rebuild() override;
	virtual bool OnInput(EBSMenuInput In) override;
	virtual void OnTick(float Dt) override;
	virtual void OnAccept(const FBSMenuItem& Item) override;
	virtual void OnBack() override { Sound(EBSMenuSound::Back); Emit(TEXT("close")); }
	virtual void OnPaint(IBSMenuCanvas& C) const override;

private:
	const FBSMenuCatalog& Catalog;
	FBSMenuProfile Profile;
	/** 0 : progression ; 1 : statistiques. */
	int32 Tab = 0;
	void SetTab(int32 Next);
	void PaintProgress(IBSMenuCanvas& C, const FBSMenuRect& R) const;
	void PaintFigures(IBSMenuCanvas& C, const FBSMenuRect& R) const;
	/** Ligne dont la graine vient d'être copiée. */
	int32 Copied = -1;
	float CopiedAt = 0.f;
	/** Graine de la ligne ; vide si elle est inconnue. */
	FString SeedOf(int32 Row) const { return Profile.RecentRuns.IsValidIndex(Row) ? Profile.RecentRuns[Row].SeedText : FString(); }
};

/** Guide de combat du héros. Événements : « workshop » (atelier sur le mannequin), « close ». */
class BESTSLAYER_API FBSMenuGuide : public FBSMenuScreen
{
public:
	FBSMenuGuide(const FBSMenuCatalog& InCatalog, const FString& InHero, bool bInTraining = false)
		: FBSMenuScreen(InCatalog.Texts), Catalog(InCatalog), Hero(InHero), bTraining(bInTraining) {}

protected:
	virtual void Rebuild() override;
	virtual void OnAccept(const FBSMenuItem& Item) override;
	virtual void OnBack() override { Sound(EBSMenuSound::Back); Emit(TEXT("close")); }
	virtual void OnPaint(IBSMenuCanvas& C) const override;

private:
	const FBSMenuCatalog& Catalog;
	FString Hero;
	/** L'atelier tourne déjà : le bouton l'arrête. */
	bool bTraining = false;
};
