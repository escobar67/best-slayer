#pragma once

#include "CoreMinimal.h"
#include "UI/Menus/BSMenuCanvas.h"
#include "UI/Menus/BSMenuTexts.h"

/**
 * HUD de progression d'une partie, SANS moteur : niveau et XP, ressources, objets portés, offres en réserve, objets
 * ramassés, coéquipiers et barres de vie des ennemis. Dessiné sur IBSMenuCanvas, donc testé et regardé au
 * cloud ; UBSRunHudWidget remplit la vue et l'affiche.
 */

/** Dessine sur un autre canevas, agrandi ou réduit autour d'un point (taille du HUD choisie par le joueur). */
class BESTSLAYER_API FBSRunHudZoom final : public IBSMenuCanvas
{
public:
	/** (InX, InY) : point de l'écran où tombe (0, 0) du dessin. */
	FBSRunHudZoom(IBSMenuCanvas& InInner, float InScale, float InX, float InY) : Inner(InInner), K(InScale), X0(InX), Y0(InY) {}
	virtual float Width() const override { return Inner.Width() / K; }
	virtual float Reduction() const override { return Inner.Reduction() * K; }
	virtual float TextWidth(const FString& InText, const FBSMenuTextStyle& Style) const override
	{
		const FExact Same(*this);
		return Inner.TextWidth(InText, Scaled(Style)) / K;
	}
	virtual FBSMenuPoint ImageSize(const FString& Path) const override { return Inner.ImageSize(Path); }

protected:
	virtual void DrawBox(const FBSMenuRect& R, const FBSMenuColor& C) override { Inner.Box(Placed(R), C); }
	virtual void DrawGradient(const FBSMenuRect& R, bool bAlongX, const TArray<FBSMenuStop>& Stops) override { Inner.Gradient(Placed(R), bAlongX, Stops); }
	virtual void DrawImage(const FString& Path, const FBSMenuRect& R, const FBSMenuRect& Uv, const FBSMenuColor& Tint) override { Inner.Image(Path, Placed(R), Uv, Tint); }
	virtual void DrawTextLine(float X, float BaselineY, const FString& InText, const FBSMenuTextStyle& Style, float Grow) override
	{
		const FExact Same(*this);
		Inner.Text(X0 + X * K, Y0 + BaselineY * K, InText, Scaled(Style), Grow);
	}
	virtual void DrawGlow(const FBSMenuRect& R, float Spread, const FBSMenuColor& C) override { Inner.Glow(Placed(R), Spread * K, C); }
	virtual void DrawPoly(const TArray<FBSMenuPoint>& Points, const FBSMenuColor& C) override { Inner.Poly(Placed(Points), C); }
	virtual void DrawStroke(const TArray<FBSMenuPoint>& Points, float T, const FBSMenuColor& C) override { Inner.Stroke(Placed(Points), T * K, C); }
	virtual void DrawMesh(const FBSMenuMeshRef& M, const FBSMenuPlace& At, float Alpha) override { Inner.Mesh(M, {At.K * K, X0 + At.X * K, Y0 + At.Y * K}, Alpha); }

private:
	/** Lettre gravée sur une touche : la surface d'en dessous garde aussi sa taille. */
	struct FExact
	{
		explicit FExact(const FBSRunHudZoom& Z) : Under(Z.Inner), bWas(Z.Inner.bExactText) { Under.bExactText = bWas || Z.bExactText; }
		~FExact() { Under.bExactText = bWas; }
		IBSMenuCanvas& Under;
		bool bWas;
	};
	TArray<FBSMenuPoint> Placed(const TArray<FBSMenuPoint>& Points) const
	{
		TArray<FBSMenuPoint> Out;
		for (const FBSMenuPoint& P : Points) { Out.Add(FBSMenuPoint{X0 + P.X * K, Y0 + P.Y * K}); }
		return Out;
	}
	FBSMenuRect Placed(const FBSMenuRect& R) const { return FBSMenuRect{X0 + R.X * K, Y0 + R.Y * K, R.W * K, R.H * K}; }
	FBSMenuTextStyle Scaled(const FBSMenuTextStyle& Style) const
	{
		FBSMenuTextStyle Out = Style;
		// HUD réduit : les textes ne passent pas sous le plancher de lisibilité, sauf ceux déjà plus petits
		Out.Px = bExactText ? Style.Px * K : FMath::Max(Style.Px * K, FMath::Min(Style.Px, 20.f));
		Out.Shadow *= K;
		return Out;
	}
	IBSMenuCanvas& Inner;
	float K;
	float X0;
	float Y0;
};

/** Une ressource du portefeuille. */
struct FBSRunHudResource
{
	FString Id;
	/** Image relative à assets/ui. */
	FString Icon;
	FString Label;
	int32 Count = 0;
	/** Plafond du portefeuille et à quoi elle sert (fiche seulement). */
	int32 Cap = 0;
	FString Usage;
	FBSMenuColor Color;
};

/** Une ligne de l'aide des touches : « Dash », « Maj ». */
struct FBSRunHudKeyRow
{
	FString Label;
	TArray<FString> Keys;
};

/** Un objet ou un augment porté. */
struct FBSRunHudItem
{
	FString Id;
	FString Name;
	FString Rarity;
	FString Description;
	FString Emblem;
	int32 Count = 1;
	/** Exemplaires passés au Brasier : la carte reste au compte, sans ses bonus. */
	int32 Burned = 0;
	bool bAugment = false;
	bool IsAsh() const { return Burned > 0 && Burned >= Count; }
};

enum class EBSRunHudAlly : uint8 { Up, Down, Reviving, Away };

/** Un coéquipier (hud.gd > panneau des alliés). */
struct FBSRunHudAlly
{
	int32 Slot = 0;
	/** Nom choisi par le joueur ; vide : « J2 · Sévère ». */
	FString Name;
	FString Hero;
	FString Art;
	FBSMenuRect FaceUv{0.f, 0.f, 1.f, 1.f};
	FBSMenuColor Ground;
	FBSMenuColor Color;
	int32 Level = 1;
	float Health = 1.f;
	int32 Offers = 0;
	EBSRunHudAlly State = EBSRunHudAlly::Up;
	/** Secondes avant le retour (≤ 0 : seul un allié peut le relever), ou part de la réanimation. */
	float Seconds = 0.f;
	float Revive = 0.f;
};

/** Barre de vie d'un ennemi, déjà projetée à l'écran (pixels de la base 1080p). */
struct FBSRunHudFoe
{
	/** Identité stable de l'ennemi, pour sa traînée. */
	uint32 Key = 0;
	float X = 0.f;
	float Y = 0.f;
	float Health = 1.f;
	/** Échelle due à la distance (1 = au contact). */
	float Near = 1.f;
	bool bElite = false;
	/** Affixes d'une Élite (« RAPIDE · BLINDÉ ») et leur couleur. */
	FString Title;
	FBSMenuColor Tint;
};

/** Ce que la partie montre maintenant. */
struct FBSRunHudView
{
	int32 Level = 1;
	float XpShare = 0.f;
	TArray<FBSRunHudResource> Resources;
	TArray<FBSRunHudItem> Items;
	/** Dettes de la Faille : signées, et celles qui effaceront encore un coup mortel. */
	int32 Debts = 0;
	int32 DebtsLeft = 0;
	/** Offres en réserve et touche pour les ouvrir. */
	int32 Offers = 0;
	FString OfferKey;
	/** Parmi elles, récompenses de boss ; et relances qu'il reste au joueur (−1 : inconnu). */
	int32 BossOffers = 0;
	int32 Rerolls = -1;
	/** Aide des touches, d'après les réglages du joueur ; montrée tant que ShowKeys court. */
	TArray<FBSRunHudKeyRow> Keys;
	TArray<FBSRunHudAlly> Allies;
	TArray<FBSRunHudFoe> Foes;
	/** Héros à l'écran (base 1080) ; largeur nulle : à terre ou hors champ. */
	FBSMenuRect Hero;
	/** Rien ne se superpose au bas gauche : étal du marchand ouvert, héros à terre… */
	bool bQuiet = false;
	/** Des ennemis sont en vie : la rangée d'objets s'efface, elle revient au calme ou à chaque gain. */
	bool bFight = false;
	bool bReduceMotion = false;
	bool bPhotosensitive = false;
};

/** Réglages lus dans hud.json et progression.json. */
struct FBSRunHudTuning
{
	int32 FeedMax = 3;
	float FeedLifeS = 3.f;
	float FeedFadeS = 0.5f;
	float OverflowS = 2.f;
	int32 InsistFrom = 3;
	float InsistEveryS = 10.f;
	/** Bas gauche : marge et largeur de la barre de vie, haut de la barre depuis le bas. */
	float Left = 58.f;
	float BarW = 415.f;
	float BarTop = 960.f;
	/** Demi-largeur gardée au milieu de l'écran, pour le héros ; la rangée d'objets s'arrête avant. */
	float HeroHalfW = 300.f;
	/** Objets portés : secondes à l'écran après un gain ou le dernier ennemi, puis en combat ils s'effacent. */
	float ItemsHoldS = 4.f;
	float ItemsFadeS = 0.35f;
	/** feedback.json > hero_readability.bars : barres d'ennemis qui couvrent le héros. */
	float HeroMarginPx = 24.f;
	float FoeFaded = 0.1f;
	float FoeFadePerS = 8.f;
};

/** État animé du HUD de progression. */
class BESTSLAYER_API FBSRunHudBoard
{
public:
	void Configure(const FBSRunHudTuning& InTuning, const FBSMenuTexts& InTexts);
	/** Nouvelle partie : rien ne s'anime depuis l'ancienne. */
	void Restart();
	/** Dt : temps de jeu (nul en pause). */
	void Update(const FBSRunHudView& InView, float Dt);
	void PushItem(const FBSRunHudItem& Item);
	/** Plafond de ressource atteint : le surplus devient de l'XP. */
	void PushOverflow(int32 Xp);
	/** Alpha : opacité du HUD ; Zoom : taille choisie par le joueur. */
	void Paint(IBSMenuCanvas& C, float Alpha, float Zoom) const;
	/** Part montrée du niveau, des ressources et des objets quand rien ne se passe ; un gain les ramène. Les offres restent. */
	/** InStill : part gardée pendant un coup de boss (FBSHudReading::Still), même pour ce qui vient de changer. */
	void SetCalm(float Share, float InStill) { Calm = Share; Still = InStill; }
	/** Barres des ennemis, sous le reste du HUD ; elles gardent leur taille. */
	void PaintFoes(IBSMenuCanvas& C, float Alpha) const;

	/** Niveau et part d'XP affichés (la barre rattrape la vraie valeur). */
	int32 ShownLevel() const { return FMath::FloorToInt(Shown + 1.0e-4f); }
	float ShownXp() const { return FMath::Clamp(Shown - static_cast<float>(ShownLevel()), 0.f, 1.f); }
	/** Aide des touches des premières parties (hud.json > controls_hint) : S secondes de jeu, puis un fondu. */
	void ShowKeys(float S, float FadeS, float Top);
	/** Opacité de l'aide des touches. */
	float KeysShown() const { return FMath::Clamp(KeysLeft / FMath::Max(KeysFadeS, 0.01f), 0.f, 1.f); }
	int32 FeedCount() const { return Feed.Num(); }
	/** Place des objets ramassés à l'écran (base 1080), pour que rien ne s'y pose ; largeur nulle : aucun. */
	FBSMenuRect FeedBox(float ScreenW, float Zoom) const;
	/** Opacité de la barre d'un ennemi : elle s'efface quand elle couvre le héros. */
	float FoeVeil(uint32 Key) const;
	/** Opacité de la rangée d'objets portés. */
	float ItemsShown() const { return ItemsAlpha; }

private:
	struct FFeed { FBSRunHudItem Item; float Age = 0.f; };
	struct FCounter { FString Id; int32 Count = 0; float Since = 100.f; };
	struct FTrail { uint32 Key = 0; float Shown = 1.f; float Hold = 0.f; float Since = 100.f; float Last = 1.f; float Veil = 1.f; bool bSeen = false; };

	void PaintProgress(IBSMenuCanvas& C) const;
	void PaintItems(IBSMenuCanvas& C) const;
	void PaintOffer(IBSMenuCanvas& C, float X, float BaselineY) const;
	void PaintFeed(IBSMenuCanvas& C) const;
	/** Coéquipiers ; renvoie le bas de leur pile. */
	float PaintAllies(IBSMenuCanvas& C) const;
	void PaintKeys(IBSMenuCanvas& C, float Y) const;
	float SinceCount(const FString& Id) const;

	FBSRunHudTuning Tuning;
	FBSMenuTexts Texts;
	FBSRunHudView View;
	bool bStarted = false;
	/** Niveau + part d'XP affichés, en un seul nombre qui ne fait que monter. */
	float Shown = 1.f;
	float SinceLevel = 100.f;
	float Calm = 1.f;
	float Still = 1.f;
	float ShownShare() const;
	float Clock = 0.f;
	float SinceOffers = 100.f;
	float OverflowAge = 100.f;
	float ItemsHold = 0.f;
	float ItemsAlpha = 1.f;
	int32 OverflowXp = 0;
	float KeysLeft = 0.f;
	float KeysFadeS = 0.6f;
	float KeysTop = 96.f;
	TArray<FFeed> Feed;
	TArray<FCounter> Counters;
	TArray<FCounter> ItemCounts;
	TArray<FTrail> Trails;
};
