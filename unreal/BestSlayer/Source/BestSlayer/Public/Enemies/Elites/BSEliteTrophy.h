#pragma once

#include "CoreMinimal.h"

class FBSFlatJson;

/**
 * Signe d'un Élite qui ne doit rien à la lumière : les armes de chasseurs vaincus, plantées dans son dos
 * (Data/trophees_elite.json). Où les ancrer sur chaque type d'ennemi ; UBSEliteComponent les pose.
 */
struct BESTSLAYER_API FBSEliteTrophy
{
	/** Chemin `res://` du modèle : les armes communes à tous, ou celui du type (la bannière du Glaneur). */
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
	/** Pointe des armes au-dessus des pieds (cm), corps d'Élite grandi de Grown ; ArmsTopCm : haut du modèle des trophées. */
	double TopCm(double ArmsTopCm, double Grown) const;
};

/** Ce qui se lit au-dessus d'un Élite, du bas vers le haut : corps, trophées, étiquette, carte volée. En cm au-dessus des pieds. */
namespace BSEliteStack
{
	/** Milieu de l'étiquette : LiftCm au-dessus de la tête, ou juste au-dessus des trophées s'ils montent plus haut. TrophyTopCm : 0 sans trophées. */
	BESTSLAYER_API double LabelCm(double HeadCm, double TrophyTopCm, double LiftCm);
	/** D'où compter la hauteur de la carte volée (BSNemesisFx::Aloft) : la tête, ou plus haut si l'étiquette est montée. LabelAtCm : 0 sans étiquette. */
	BESTSLAYER_API double CardFromCm(double HeadCm, double LabelAtCm, double LiftCm);
}
