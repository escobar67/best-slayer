#pragma once

// Dessins partagés par le tutoriel et l'Entraînement, SANS moteur : viseur, noms dans le monde, touches, héros en bref.

#include "CoreMinimal.h"
#include "Hero/Common/BSFlatJson.h"
#include "Tutorial/BSTutorialModel.h"
#include "UI/BSHudModels.h"
#include "UI/Hud/BSRunHudCaptions.h"
#include "UI/Hud/BSRunHudFocus.h"
#include "UI/Hud/BSRunHudGauges.h"
#include "UI/Menus/BSMenuDraw.h"
#include "UI/Menus/BSMenuHub.h"

/** Viseur fixe au centre (hud.json > aim_cursor). */
struct FBSTrainingAim
{
	bool bOn = true;
	FBSMenuColor Color{0.96f, 0.93f, 0.86f, 1.f};
	float Size = 1.3f;
	float Alpha = 0.7f;
	float Dot = 1.5f;
	float Tick = 6.f;
	float Gap = 4.f;
	float Wide = 1.5f;
	float Outline = 0.75f;
	float OutlineAlpha = 0.45f;
	float Spread = 7.f;
	/** Place du viseur sous le centre (part de la demi-hauteur) quand un boss lève les bras. */
	float Drop = 0.f;
	void Read(const FBSFlatJson& Hud);
};

/** Ce que l'écran montre du héros, relevé à chaque image. */
struct FBSTrainingHero
{
	FString Id;
	FString Name;
	FBSMenuColor Color;
	int32 Level = 0;
	float Health = 0.f;
	float MaxHealth = 0.f;
	/** Part de recharge restante (1 : vient de partir, 0 : prêt) ; négatif : capacité absente. */
	float Dash = 0.f;
	float Skill = 0.f;
	/** Jauge d'ultime (0..1) ; négatif : absent. */
	float Ultimate = 0.f;
	/** Écart du viseur pendant l'attaque (0..1). */
	float Spread = 0.f;
	/** Rythme et chaleur, second appui et croissants : ce que montre le HUD de partie. */
	FBSRunHudBeat Beat;
	FString Again;
	float AgainS = 0.f;
	float AgainShare = 0.f;
	FBSRunHudCrescents Crescents;
	/** Pince posée sur la cible verrouillée. */
	FBSLockSpot Lock;
};

/** Affichage par-dessus le jeu, sans focus : le widget lui donne le temps et le dessine. */
class BESTSLAYER_API IBSTrainingOverlay
{
public:
	virtual ~IBSTrainingOverlay() = default;
	FBSMenuEnv Env;
	FBSTrainingAim Aim;
	FBSTrainingHero Hero;
	/** Option « Opacité du HUD » du joueur ; les alertes de danger ne s'effacent pas avec elle. */
	float Opacity = 1.f;
	/** Option « Taille du HUD » du joueur (0,8 à 1,3). */
	float Scale = 1.f;
	float Time = 0.f;
	/** Le même HUD qu'en partie : vie, viseur, sons écrits. */
	FBSHealthBarModel Life;
	FBSRunHudFocus Focus;
	FBSRunHudCaptions Captions;
	bool bCaptions = false;
	/** Oreille du joueur, pour dire d'où vient un son. */
	FVector Ear = FVector::ZeroVector;
	float EarYaw = 0.f;
	/** Éclat d'une capacité revenue (1 → 0), dans l'ordre des plaques. */
	float ReadyFlash[FBSRunHudFocus::Skills] = {0.f, 0.f, 0.f};
	void Tick(float Dt);
	virtual void Paint(IBSMenuCanvas& C) const = 0;

protected:
	virtual void OnTick(float) {}

private:
	float WasReady[FBSRunHudFocus::Skills] = {1.f, 1.f, 1.f};
};

/**
 * Surface agrandie (option « Taille du HUD ») : l'écran paraît plus étroit d'autant, et le dessin reste accroché à
 * la hauteur InHook (0 : haut, Height : bas). Tout ce qui se centre sur Width() reste centré.
 */
class BESTSLAYER_API FBSTrainingScaled : public IBSMenuCanvas
{
public:
	FBSTrainingScaled(IBSMenuCanvas& InOut, float InScale, float InHook) : Out(InOut), K(InScale), Hook(InHook) {}
	virtual float Width() const override { return Out.Width() / K; }
	virtual float Reduction() const override { return Out.Reduction() * K; }
	virtual float TextWidth(const FString& Text, const FBSMenuTextStyle& Style) const override
	{
		const bool bWas = Out.bExactText;
		Out.bExactText = bWas || bExactText;
		const float W = Out.TextWidth(Text, Style.At(TextPx(Style.Px))) / K;
		Out.bExactText = bWas;
		return W;
	}
	virtual FBSMenuPoint ImageSize(const FString& Path) const override { return Out.ImageSize(Path); }

protected:
	virtual void DrawBox(const FBSMenuRect& R, const FBSMenuColor& C) override { Out.Box(Big(R), C); }
	virtual void DrawGradient(const FBSMenuRect& R, bool bAlongX, const TArray<FBSMenuStop>& Stops) override { Out.Gradient(Big(R), bAlongX, Stops); }
	virtual void DrawImage(const FString& Path, const FBSMenuRect& R, const FBSMenuRect& Uv, const FBSMenuColor& Tint) override { Out.Image(Path, Big(R), Uv, Tint); }
	virtual void DrawTextLine(float X, float BaselineY, const FString& Text, const FBSMenuTextStyle& Style, float TextScale) override;
	virtual void DrawGlow(const FBSMenuRect& R, float Spread, const FBSMenuColor& C) override { Out.Glow(Big(R), Spread * K, C); }
	virtual void DrawPoly(const TArray<FBSMenuPoint>& Points, const FBSMenuColor& C) override { Out.Poly(Big(Points), C); }
	virtual void DrawStroke(const TArray<FBSMenuPoint>& Points, float T, const FBSMenuColor& C) override { Out.Stroke(Big(Points), T * K, C); }
	virtual void DrawMesh(const FBSMenuMeshRef& M, const FBSMenuPlace& At, float Alpha) override { Out.Mesh(M, {At.K * K, At.X * K, DownY(At.Y)}, Alpha); }

private:
	IBSMenuCanvas& Out;
	float K;
	float Hook;
	/** HUD réduit : le texte s'arrête à 20 px, sous quoi il ne se lit plus du canapé ; la lettre d'une touche suit la touche. */
	float TextPx(float Px) const { return bExactText ? Px * K : FMath::Max(Px * K, FMath::Min(Px, 20.f)); }
	float DownY(float Y) const { return Hook + (Y - Hook) * K; }
	TArray<FBSMenuPoint> Big(const TArray<FBSMenuPoint>& Points) const
	{
		TArray<FBSMenuPoint> Moved;
		for (const FBSMenuPoint& P : Points) { Moved.Add(FBSMenuPoint{P.X * K, DownY(P.Y)}); }
		return Moved;
	}
	FBSMenuRect Big(const FBSMenuRect& R) const { return FBSMenuRect{R.X * K, DownY(R.Y), R.W * K, R.H * K}; }
};

/** Surface plus étroite que l'écran : ce qui se centre sur Width() se centre dans la place qu'un panneau laisse. */
class BESTSLAYER_API FBSTrainingRoom final : public FBSTrainingScaled
{
public:
	FBSTrainingRoom(IBSMenuCanvas& InOut, float InRoom) : FBSTrainingScaled(InOut, 1.f, 0.f), Room(InRoom) {}
	virtual float Width() const override { return Room; }

private:
	float Room;
};

namespace BSTrainingDraw
{
	BESTSLAYER_API void Crosshair(IBSMenuCanvas& C, const FBSTrainingAim& Aim, float Spread);
	/** Noms posés dans le monde ; la station à portée montre sa touche. Même rendu que le hub, touche « X » à la manette. */
	BESTSLAYER_API void Labels(IBSMenuCanvas& C, const TArray<FBSMenuHubLabel>& List, bool bPad, float MarginPx, float Zoom = 1.f);
	/** Suite de pastilles de touches ; renvoie le bord droit. */
	BESTSLAYER_API float Keys(IBSMenuCanvas& C, float X, float BaselineY, const TArray<FString>& Names);
	BESTSLAYER_API float KeysWidth(const IBSMenuCanvas& C, const TArray<FString>& Names);
	/** Texte centré (sur Mid, sinon sur l'écran) dans un voile sombre qui s'éteint aux deux bouts, filet teinté dessous. */
	BESTSLAYER_API void Ribbon(IBSMenuCanvas& C, float BaselineY, const FString& Text, const FBSMenuTextStyle& Style, const FBSMenuColor& Tint, float Mid = -1.f);
	/** Autour du viseur : rythme, esquive, capacité revenue. Zoom : option « Taille du HUD ». */
	BESTSLAYER_API void Around(IBSMenuCanvas& C, const IBSTrainingOverlay& View, float Zoom);
	/**
	 * Lame, capacités et sons écrits de la partie (BSRunHudGauges), à la même place. LowTint : rouge vu par ce joueur ; Wanted et
	 * WantedWord : action demandée par la leçon et son nom, écrit à côté de sa plaque ; bShield : le héros ne perd pas de vie.
	 */
	BESTSLAYER_API void Vitals(IBSMenuCanvas& C, const IBSTrainingOverlay& View, float Zoom, const FBSMenuColor& LowTint, bool bShield = false,
		const FString& Wanted = FString(), const FString& WantedWord = FString());
	/** Place du bloc du héros sur une surface large de W. */
	BESTSLAYER_API FBSMenuRect HeroRoom(float W, float Zoom);
	/** Image d'assets/ui d'une pièce du kit (« skill », « ultimate », « dash »). */
	BESTSLAYER_API FString KitIcon(const FString& HeroId, const FString& Piece);
	/** Voile et panneau titré ; K : avancée de l'entrée (0..1). */
	BESTSLAYER_API void Shell(IBSMenuCanvas& C, const FBSMenuRect& R, float K, const FString& Title, const FBSMenuColor& Accent, EBSMatter Kind = EBSMatter::Iron);
}
