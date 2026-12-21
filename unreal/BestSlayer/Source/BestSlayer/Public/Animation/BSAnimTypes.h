#pragma once

#include "CoreMinimal.h"

/**
 * Types communs des animateurs (logique pure, testée dans le cloud) : un animateur ne joue rien lui-même, il
 * renvoie des ordres de lecture que le présentateur passe au lecteur de clips (UBSClipAnimInstance).
 * Portage de hero_animator.gd, enemy_animator.gd et boss_model.gd (présentation locale, ADR-0005) : ils lisent
 * l'état et les événements du jeu, ne décident rien du gameplay.
 */

/** Un ordre de lecture. Clip = nom de l'asset (nom plat du GLB exporté, ex. « kit__combo_1 »). */
struct BESTSLAYER_API FBSClipCommand
{
	FString Clip;
	bool bLoop = false;
	/** Vitesse de lecture (1 = durée du clip). */
	float Rate = 1.f;
	/** Départ dans le clip (s), si bRestart. */
	float Start = 0.f;
	/** Fondu depuis le clip affiché (s). */
	float Blend = 0.1f;
	/** Vrai : (re)démarre le clip à Start. Faux : même clip qui continue, seule la vitesse change. */
	bool bRestart = true;
};

/** Un clip connu de l'animateur : nom de l'asset, durée (s), méta « impact » (s, coups du héros), boucle. */
struct BESTSLAYER_API FBSAnimClip
{
	FString Clip;
	float Length = 0.f;
	float Impact = 0.f;
	bool bLoop = false;

	bool IsValid() const { return !Clip.IsEmpty() && Length > 0.f; }
};

namespace BSAnimMath
{
	/** Durée « infinie » d'un geste tenu jusqu'au suivant (INF de Godot). */
	constexpr float Forever = 1.0e9f;

	/** Reste positif de X / L (L > 0), comme fmod sur une boucle. */
	BESTSLAYER_API float Wrap(float X, float L);

	BESTSLAYER_API float Lerp(float A, float B, float T);

	/** Lissage exponentiel indépendant de la cadence : part du chemin parcourue en Dt à Rate (1/s). */
	BESTSLAYER_API float SmoothK(float Rate, float Dt);

	BESTSLAYER_API FVector Cross(const FVector& A, const FVector& B);
}
