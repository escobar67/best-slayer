#pragma once

#include "CoreMinimal.h"

/** Dessin des boutons : celui de la manette branchée, ou choisi dans les options. Clavier ou manette : toujours la dernière entrée. */
enum class EBSKeyArt : uint8 { Auto, Xbox, PlayStation, Switch };

/**
 * Confort de lecture choisi par le joueur, SANS moteur. Menus, HUD et JcJ le lisent au moment de dessiner : une option
 * changée se voit aussitôt, sans rouvrir l'écran.
 */
struct FBSComfort
{
	/** 1 à 1,5 : taille des textes, en plus de la taille du HUD. */
	float TextScale = 1.f;
	/** Taille et opacité du HUD, lues par le JcJ au moment de dessiner ; solo et coop les reçoivent de UBSMenuSubsystem. */
	float HudScale = 1.f;
	float HudOpacity = 1.f;
	/** Textes éclaircis, ombres et plaques renforcées. */
	bool bContrast = false;
	EBSKeyArt KeyArt = EBSKeyArt::Auto;
	/** Manette branchée de la famille PlayStation (lue du matériel) : sert au choix Auto. */
	bool bSonyPad = false;
	/** Manette branchée de la famille Switch. */
	bool bSwitchPad = false;
	/** « Appuyer » au lieu de « Maintenir », et durée d'appui qui accroche une attaque tenue (s). */
	bool bHoldToggle = false;
	float HoldLatchS = 0.3f;
};

namespace BSComfort
{
	constexpr float TextMin = 1.f;
	constexpr float TextMax = 1.5f;
	constexpr float HudMin = 0.75f;
	constexpr float HudMax = 1.3f;
	constexpr float HudFaint = 0.4f;
	/** Plus petit texte du jeu, en pixels à 1080p ; double en 4K, puisque tout suit la hauteur de l'écran. */
	constexpr float FloorPx = 20.f;

	BESTSLAYER_API const FBSComfort& Get();
	/** Fil du jeu seulement. */
	BESTSLAYER_API void Set(const FBSComfort& Now);

	/** Taille voulue pour un texte dessiné à Px : les petits textes grandissent en entier, les titres, déjà lisibles, bien moins. */
	BESTSLAYER_API float Grown(float Px, float TextScale);
	BESTSLAYER_API float Grown(float Px);
	/** Vitesse du monde : celle choisie, seulement quand personne d'autre ne partage la partie. */
	BESTSLAYER_API float Pace(double Setting, bool bAlone);
	/** Symboles PlayStation plutôt que lettres Xbox. */
	BESTSLAYER_API bool IsSony();
	/** Le nom que donne le système à une manette (« DualSense », « PS5 Controller »…) est-il de la famille PlayStation ? */
	BESTSLAYER_API bool IsSonyName(const FString& Device);
	/** Lettres de la Switch : A et B, X et Y y sont échangés, « − » et « + » ouvrent les menus. */
	BESTSLAYER_API bool IsSwitch();
	BESTSLAYER_API bool IsSwitchName(const FString& Device);
}
