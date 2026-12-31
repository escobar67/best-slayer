#pragma once

#include "CoreMinimal.h"
#include "Hero/Common/BSFlatJson.h"

/** Ce qu'un ennemi loin de la caméra peut économiser sans que le joueur le voie (Data/foule_lointaine.json). Logique pure. */
struct BESTSLAYER_API FBSFarCrowd
{
	/** Distances (m) où le maillage passe au niveau suivant ; vide : maillage plein partout. */
	TArray<float> LevelsM;
	/** Distance (m) où la pose n'est plus calculée à chaque image ; 0 : jamais espacée. */
	float PoseM = 0.f;
	float MarginM = 1.5f;
	/** Part des distances gardée, selon le niveau de qualité (BSQualityLevel) ; 1 : celles du fichier. */
	float Reach = 1.f;
	/** Distances (m) sous lesquelles la qualité ne fait jamais descendre LevelsM ; la première borne aussi PoseM. */
	TArray<float> FloorsM;

	void Load(const FBSFlatJson& Json);
	/** Distance ressentie : un champ plus étroit que 90° rapproche. */
	static float SeenM(double DistanceCm, float FovDeg);
	/** Niveau de détail (0 : plein), Now compris pour la marge ; borné aux niveaux que le maillage possède. */
	int32 LevelOf(float DistanceM, int32 Now, int32 LevelCount) const;
	/** Vrai si la pose peut être espacée. bReadable : il attaque, encaisse ou meurt, donc toutes ses images comptent. */
	bool IsSpaced(float DistanceM, bool bNow, bool bReadable) const;

private:
	/** Distance réglée, rapprochée par la qualité sans passer sous son plancher. */
	float Drawn(float Meters, int32 Floor) const;
};
