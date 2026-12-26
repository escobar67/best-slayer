#pragma once

#include "CoreMinimal.h"
#include "Hero/Control/BSHeroPoseMath.h"

class FBSFlatJson;

/**
 * Gestes écrits à la main par-dessus un clip (`Data/gestes.json > personnages > <id> > clips > <clip>`) : le bassin mène, le buste
 * suit, la main finit. Des clés datées en secondes du clip (il s'étire avec son annonce, il gèle avec l'arrêt sur image), une courbe
 * qui ralentit à chaque extrême et ne le dépasse jamais. Posé avant l'allure des jambes et le fondu : pour la suite, le geste EST le
 * clip. Sans fichier ou sans entrée pour ce clip, rien ne change. Tout est visuel. Repère du modèle : FBSPoseFrame.
 */

/** Une courbe de N valeurs : clés croissantes, tenue avant la première et après la dernière. */
struct BESTSLAYER_API FBSGestureCurve
{
	TArray<float> Times;
	/** Values[clé × Width + canal]. */
	TArray<float> Values;
	int32 Width = 0;

	bool IsValid() const { return Width > 0 && Times.Num() > 0 && Values.Num() == Times.Num() * Width; }
	double At(double Time, int32 Channel) const;
	FVector Vector(double Time) const { return FVector(At(Time, 0), At(Time, 1), At(Time, 2)); }

	/** « Prefix.i.0 » = temps, puis au moins MinWidth valeurs ; les lignes plus courtes que la première sont refusées. */
	static FBSGestureCurve Load(const FBSFlatJson& Json, const FString& Prefix, int32 MinWidth);
};

/** Une main : où elle est vue de l'épaule, où va le coude, où pointe l'arme. Directions : tour à droite puis hauteur (degrés). */
struct BESTSLAYER_API FBSGestureHand
{
	/** Tour, hauteur, éloignement (part du bras tendu), poids 0..1 facultatif. */
	FBSGestureCurve At;
	/** Tour, hauteur. */
	FBSGestureCurve Elbow;
	/** Tour, hauteur, poids facultatif. */
	FBSGestureCurve Blade;
};

struct BESTSLAYER_API FBSGestureTrack
{
	struct FTurn
	{
		FString Bone;
		/** Penché en avant, tourné à droite, basculé à droite (degrés), ajoutés au clip. */
		FBSGestureCurve Deg;
	};

	FString Clip;
	TArray<FTurn> Turns;
	/** Bassin : droite, avant, haut (m). */
	FBSGestureCurve ShiftM;
	/** Gauche, droite. */
	FBSGestureHand Hands[2];
	/** Par jambe des réglages : droite, avant, haut (m), tour à droite (degrés). Sans clé, le pied reste où le clip l'a posé. */
	TArray<FBSGestureCurve> Feet;

	/** Tous les gestes d'un personnage ; vide s'il n'en a pas. */
	static TArray<FBSGestureTrack> LoadAll(const FBSFlatJson& Json, const FString& Id, int32 Legs);
	/** Axe de l'arme dans la main droite (« lame » du personnage) ; nul : la main ne se tourne pas. */
	static FVector LoadBlade(const FBSFlatJson& Json, const FString& Id);
	static int32 Find(const TArray<FBSGestureTrack>& All, const FString& Name);
};
