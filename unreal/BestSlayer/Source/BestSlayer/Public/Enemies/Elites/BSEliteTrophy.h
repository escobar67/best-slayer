#pragma once

#include "CoreMinimal.h"

class FBSFlatJson;

/**
 * Signe d'un Élite qui ne doit rien à la lumière : les armes de chasseurs vaincus, plantées dans son dos
 * (Data/trophees_elite.json). Où les ancrer sur chaque type d'ennemi ; UBSEliteComponent les pose.
 */
struct BESTSLAYER_API FBSEliteTrophy
{
	/** Chemin `res://` du modèle, commun à tous. */
	FString Mesh;
	/** Force des gouttières des lames, teintes de la couleur de l'affixe. */
	float Glow = 1.f;
	/** Os qui les porte. */
	FString Bone;
	/** Ancrage au repos, en mètres du jeu, dans le repère du modèle : droite, dos, haut. */
	FVector AtM = FVector::ZeroVector;
	/** Inclinaison vers le dos. */
	float LeanDeg = 0.f;
	float Size = 1.f;

	/** Réglage du type ; faux s'il n'en a pas, l'Élite n'en porte alors aucun. */
	bool Load(const FBSFlatJson& Json, const FString& TypeId);
	/** Ancrage en cm dans le repère du maillage importé (avant vers +Y), pour un corps affiché à l'échelle BodyScale. */
	FVector InBody(double BodyScale) const;
	/** Vers où pointe la hampe dans ce même repère. */
	FVector Up() const;
};
