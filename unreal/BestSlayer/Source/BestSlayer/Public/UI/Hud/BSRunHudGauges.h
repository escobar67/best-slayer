#pragma once

#include "CoreMinimal.h"
#include "UI/Hud/BSRunHudBoard.h"
#include "UI/Menus/BSMenuCanvas.h"

/**
 * Vie, chaleur de l'arme et capacités du héros, SANS moteur : même dessin en jeu et dans les aperçus du cloud.
 *
 * Tout tient dans un bloc collé au milieu de l'écran, du côté que la caméra à l'épaule laisse vide : une lame qui
 * s'ébrèche avec la vie, trois plaques dessous. Les places se comptent depuis le centre, donc rien ne s'éloigne du regard en 21:9.
 */

class FBSHealthBarModel;

struct BESTSLAYER_API FBSRunHudVitals
{
	/** Parts de la barre : vie, puis bord de la traînée. */
	float Share = 1.f;
	float Trail = 1.f;
	int32 Current = 0;
	int32 Max = 0;
	/** Acier, ivoire ou rouge selon la vie (jamais de vert : c'est la couleur des tirs) ; déjà adaptée au mode daltonien. */
	FBSMenuColor Fill;
	/** Éclat d'un coup ou d'un soin (1 → 0). */
	float Flash = 0.f;
	/** Vie sous le seuil bas. */
	bool bLow = false;
	/** Vies de réserve ; Lives nul : la partie n'en donne pas. */
	int32 Lives = 0;
	int32 LivesLeft = 0;
	/** Chaleur de l'arme (Frappe au rebond), en crans ; HeatMax nul : la règle est éteinte. */
	int32 Heat = 0;
	int32 HeatMax = 0;
	/** Éclat de métal que le dernier coup a fait sauter : part perdue et âge (s). */
	float ShardFrom = 0.f;
	float ShardTo = 0.f;
	float ShardAge = 1.0e9f;
	/** Braise au bord de la cassure, vie basse (0..1). */
	float Ember = 0.f;

	/** Ce que montre la lame pour cette vie ; Mid et Low : ivoire et rouge vus par ce joueur. */
	static FBSRunHudVitals From(const FBSHealthBarModel& Life, const FBSMenuColor& Mid, const FBSMenuColor& Low);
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
	/** La leçon attend cette touche : les autres plaques baissent. */
	bool bLesson = false;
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
	/** Bas gauche : niveau, ressources et objets (FBSRunHudBoard). */
	float Left = 58.f;
	float BarTop = 960.f;
	float BarW = 415.f;
	/** Bloc du héros : écart au centre de l'écran, ligne de la lame, longueur, côté d'une plaque et écart entre deux. */
	float Side = 60.f;
	float BladeY = 892.f;
	float BladeW = 400.f;
	float SlotPx = 62.f;
	float SlotGap = 22.f;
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
	/** Vie au-dessus de 60 % : l'acier de la lame, sans couleur. */
	inline constexpr FBSMenuColor Whole{0.80f, 0.84f, 0.85f, 1.f};
	/** Place du bloc entier à l'écran (base 1080) : les sous-titres, les repères et les essais s'en servent. */
	BESTSLAYER_API FBSMenuRect Room(float ScreenW, const FBSRunHudGaugeLayout& L, float Zoom);
	BESTSLAYER_API void PaintVitals(IBSMenuCanvas& C, const FBSRunHudGaugeLayout& L, const FBSRunHudVitals& V, float Alpha, float Zoom);
	BESTSLAYER_API void PaintSlots(IBSMenuCanvas& C, const FBSRunHudGaugeLayout& L, const TArray<FBSRunHudSlot>& Slots, const FBSRunHudCrescents& Crescents, float Alpha, float Zoom);
}
