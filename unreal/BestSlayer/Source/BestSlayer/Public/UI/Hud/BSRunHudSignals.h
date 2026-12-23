#pragma once

#include "CoreMinimal.h"
#include "Hero/Common/BSFlatJson.h"
#include "UI/Menus/BSMenuCanvas.h"

/**
 * Signaux de coop à l'écran (hud_signals.gd > _process et _draw), SANS moteur ni réseau : l'appelant choisit la cible,
 * tient la liste et donne chaque point vu de la caméra ; ce code place les marques et les dessine. Rien au sol : ces
 * formes sont réservées aux attaques ennemies.
 */
enum class EBSRunHudSignal : uint8
{
	/** « Attaquez-le » : croc pointé vers le bas, cadre de quatre équerres autour du corps. */
	Enemy,
	/** Autel, marchand, portail, stèle, butin : losange évidé. */
	Object,
	/** « Par ici » : fanion planté sur le point visé. */
	Rally
};

/** Réglages de dessin (hud.json > team_signal), en pixels d'une image de 720 px de haut comme dans les données. */
struct BESTSLAYER_API FBSRunHudSignalTuning
{
	float LifetimeS = 5.f;
	float FadeS = 0.6f;
	float GlyphPx = 19.f;
	float BracketAspect = 0.8f;
	float Pop = 1.f;
	float PopS = 0.35f;
	float ShowDistanceFromM = 8.f;
	float DistanceFontPx = 17.f;
	float EdgeRadiusPx = 24.f;
	float EdgeInsetPx = 60.f;

	void Load(const FBSFlatJson& Hud);
	/** Opacité à cet âge : pleine, puis fondu sur les dernières secondes ; 0 : à retirer. */
	float AlphaAt(float AgeS) const;
};

/** Un signal posé, vu de la caméra. */
struct FBSRunHudSignalMark
{
	/** Joueur qui l'a posé (1 à 4). */
	int32 Slot = 1;
	/** Signal posé par le joueur de cet écran : « Toi » au lieu de « J2 ». */
	bool bMine = false;
	EBSRunHudSignal Kind = EBSRunHudSignal::Rally;
	float AgeS = 0.f;
	/** Distance affichée (m). */
	float DistM = 0.f;
	/** Repère de la caméra (X devant, Y droite, Z haut ; cm) : point au-dessus de la cible, et pied de la cible. */
	FVector Anchor = FVector::ZeroVector;
	FVector Feet = FVector::ZeroVector;
};

/** Caméra de jeu : tangente du demi-angle horizontal, et tangage (degrés, positif vers le haut). */
struct FBSRunHudSignalEye
{
	float TanHalf = 1.f;
	float PitchDeg = 0.f;
};

/** Marque placée (pixels de la base 1080). */
struct FBSRunHudSignalSpot
{
	/** Indice dans la liste reçue. */
	int32 Mark = 0;
	FBSMenuPoint At;
	/** Pied de la cible à l'écran ; bFeet faux : hors de vue. */
	FBSMenuPoint Feet;
	bool bFeet = false;
	/** Hors de l'image : pastille au bord, Way pointe vers la cible. */
	bool bOff = false;
	FBSMenuPoint Way;
};

namespace BSRunHudSignals
{
	/**
	 * Place les signaux encore visibles. Hors de l'image, la direction est celle du sol vue de la caméra (devant = haut),
	 * sur une ellipse un cran à l'intérieur de celle des portes ; deux marques ne se recouvrent jamais.
	 */
	BESTSLAYER_API TArray<FBSRunHudSignalSpot> Place(const TArray<FBSRunHudSignalMark>& Marks, const FBSRunHudSignalTuning& Tuning, const FBSRunHudSignalEye& Eye, float Width);
	/** Colors : couleur de J1 à J4 (FBSMenuCatalog::PlayerColors). */
	BESTSLAYER_API void Paint(IBSMenuCanvas& C, const TArray<FBSRunHudSignalMark>& Marks, const FBSRunHudSignalTuning& Tuning,
		const TArray<FBSMenuColor>& Colors, const FBSRunHudSignalEye& Eye, float Alpha, bool bReduceMotion);
	/** « J2 · 14 m », ou « J2 » tout près. */
	BESTSLAYER_API FString Caption(const FBSRunHudSignalMark& Mark, const FBSRunHudSignalTuning& Tuning);
}
