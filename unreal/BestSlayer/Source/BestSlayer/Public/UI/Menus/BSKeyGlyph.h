#pragma once

#include "CoreMinimal.h"
#include "UI/Menus/BSMenuCanvas.h"

/**
 * Pictogrammes des touches et des boutons, dessinés par le jeu (aucune image, aucune marque), SANS moteur.
 *
 * On passe le nom écrit partout ailleurs (« A », « LB », « Croix ← », « Clic gauche », « Espace »…) : le dessin suit
 * l'appareil. Les boutons restent ivoire sur acier : le vert, le rouge, le bleu et le violet disent déjà un danger en combat.
 */
namespace BSKeyGlyph
{
	/** Appareil auquel appartient un nom ambigu (« A » : la lettre ou le bouton). Current : celui qui est affiché. */
	enum class EPad : uint8 { Current, No, Yes };

	/** Appareil affiché ; posé avant de dessiner un écran ou le HUD (dernière entrée, ou choix du joueur). */
	BESTSLAYER_API void SetPadShown(bool bPad);
	BESTSLAYER_API bool IsPadShown();

	/** Largeur du pictogramme, H px de haut. */
	BESTSLAYER_API float Width(const IBSMenuCanvas& C, const FString& Name, float H, EPad Pad = EPad::Current);
	/** Dessin calé à gauche sur X, centré en hauteur sur MidY. Press (0 à 1) : enfoncé. */
	BESTSLAYER_API void Draw(IBSMenuCanvas& C, float X, float MidY, const FString& Name, float H, float Alpha = 1.f, EPad Pad = EPad::Current, float Press = 0.f);

	/** Nom dit au joueur dans une phrase : « LB » devient « L1 » sur une manette PlayStation, « A » devient « Croix ». */
	BESTSLAYER_API FString Spoken(const FString& Name, EPad Pad = EPad::Current);
}
