#pragma once

#include "CoreMinimal.h"
#include "Core/BSSettingsModel.h"

/** Touches écrites dans les consignes, d'après les réglages du joueur. Sans moteur : testable au cloud. */
namespace BSTutorialKeys
{
	/** L'action n'a plus de touche dans cet emplacement : ni choisie, ni fixe (B du dash à la manette). */
	BESTSLAYER_API bool Keyless(const FBSBindings& B, const FString& Action, bool bPad);
	/**
	 * Touche à écrire. Marche au stick : « Stick G » ou « Stick D ». Sans touche : « à régler », sauf l'interaction,
	 * qui garde sa touche de départ (F, X) pour que le tutoriel reste faisable ; le contrôleur la lit aussi.
	 */
	BESTSLAYER_API FString Label(const FBSBindings& B, const FBSKeyLayout& Layout, const FString& Action, bool bPad);
}
