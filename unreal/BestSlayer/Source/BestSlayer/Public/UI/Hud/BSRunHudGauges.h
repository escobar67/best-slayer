#pragma once

#include "CoreMinimal.h"
#include "UI/Hud/BSRunHudBoard.h"
#include "UI/Menus/BSMenuCanvas.h"

/**
 * Vie du héros (bas gauche) et capacités (bas droite), SANS moteur : même dessin en jeu et dans les aperçus du cloud.
 * UBSMatchHudWidget remplit les vues. Positions de hud.json > forged_hud.
 */

struct FBSRunHudVitals
{
	/** Parts de la barre : vie, puis bord de la traînée. */
	float Share = 1.f;
	float Trail = 1.f;
	int32 Current = 0;
	int32 Max = 0;
	/** Vert, ivoire ou rouge selon la vie ; déjà adaptée au mode daltonien. */
	FBSMenuColor Fill;
	/** Éclat d'un coup ou d'un soin (1 → 0). */
	float Flash = 0.f;
	/** Vie sous le seuil bas. */
	bool bLow = false;
	/** Vies de réserve ; Lives nul : la partie n'en donne pas. */
	int32 Lives = 0;
	int32 LivesLeft = 0;
};

struct FBSRunHudSlot
{
	/** Icône relative à assets/ui ; Name la remplace si elle manque. */
	FString Icon;
	FString Name;
	FString Key;
	bool bShown = false;
	/** Jauge à remplir (ultime) plutôt que recharge. */
	bool bGauge = false;
	/** 1 : prêt. */
	float Ready = 1.f;
	/** Secondes de recharge ; négatif : cachées. */
	float Seconds = -1.f;
	/** Éclat quand la capacité redevient prête (1 → 0). */
	float Flash = 0.f;
	/** Second appui possible : ce qu'il fait, temps qui reste et sa part (négative : sans limite de temps). Vide : aucun. */
	FString Again;
	float AgainS = 0.f;
	float AgainShare = 0.f;
};

/** Croissants de Sévère : ce que fera le prochain clic. */
struct FBSRunHudCrescents
{
	int32 Total = 0;
	int32 Ready = 0;
	/** 0 ou 1 : lance ; 2 : finisher ; −1 : retour en cours. */
	int32 Next = 0;
};

struct FBSRunHudGaugeLayout
{
	float Left = 58.f;
	float BarTop = 960.f;
	float BarW = 415.f;
	float SlotPx = 82.f;
	float SlotRight = 70.f;
	float SlotBottom = 24.f;
	bool bReduceMotion = false;
	bool bPhotosensitive = false;
};

namespace BSRunHudGauges
{
	/** « Croissants à lancer 1 / 2 », « Croissants déployés · Finisher prêt », « Croissants en retour ». */
	BESTSLAYER_API FString CrescentLine(const FBSRunHudCrescents& V);
	/** Couleur du chiffre de vie et de sa plaque : toujours lisibles, quelle que soit la barre dessous. */
	inline constexpr FBSMenuColor NumberInk{0.96f, 0.95f, 0.92f, 1.f};
	inline constexpr FBSMenuColor NumberPlate{0.027f, 0.035f, 0.051f, 1.f};
	BESTSLAYER_API void PaintVitals(IBSMenuCanvas& C, const FBSRunHudGaugeLayout& L, const FBSRunHudVitals& V, float Alpha, float Zoom);
	BESTSLAYER_API void PaintSlots(IBSMenuCanvas& C, const FBSRunHudGaugeLayout& L, const TArray<FBSRunHudSlot>& Slots, const FBSRunHudCrescents& Crescents, float Alpha, float Zoom);
}
