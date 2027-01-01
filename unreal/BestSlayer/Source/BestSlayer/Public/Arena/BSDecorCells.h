#pragma once

#include "CoreMinimal.h"

/**
 * Découpe d'un décor construit au lancement en cellules serrées (logique pure). Unreal écarte de l'image, et de chaque page
 * d'ombre, un composant entier d'après sa boîte : un côté de cour en un seul morceau était donc dessiné en entier dès qu'un
 * coin se voyait. Mêmes triangles, mêmes sommets, mêmes matières : l'image ne change pas.
 */

/** Section d'origine, lue sans être copiée. */
struct FBSDecorSource
{
	const TArray<FVector>* Vertices = nullptr;
	const TArray<int32>* Triangles = nullptr;
	/** Numéro rendu tel quel dans FBSDecorPart (la matière). */
	int32 Id = 0;
};

/** Ce qu'une cellule garde d'une section. */
struct FBSDecorPart
{
	int32 Id = 0;
	/** Sommets de la section d'origine, dans l'ordre de la nouvelle. */
	TArray<int32> Vertices;
	/** Triangles, numérotés dans Vertices. */
	TArray<int32> Triangles;
};

struct FBSDecorCell
{
	TArray<FBSDecorPart> Parts;
	/** Boîte de ses sommets, cm. */
	FVector Min = FVector(0, 0, 0);
	FVector Max = FVector(0, 0, 0);

	int32 TriangleCount() const;
};

/** Plus petit : moins de triangles hors champ, plus d'appels de dessin. Choisi avec tools/perf/mesure_image.sh. */
struct FBSDecorCellRule
{
	/** Une cellule qui en compte plus est coupée en deux. */
	int32 MaxTriangles = 12000;
	/** Une cellule plus petite n'est plus coupée, cm. */
	double MinSizeCm = 600.0;
};

/** Une matière d'un morceau de décor, prête à devenir un maillage (sommets en cm). */
struct FBSDecorMeshPart
{
	int32 Id = 0;
	TArray<FVector> Vertices;
	TArray<FVector> Normals;
	TArray<FVector> Tangents;
	TArray<FLinearColor> Colors;
	TArray<int32> Triangles;
};

namespace BSDecorCells
{
	/**
	 * Empreinte d'un morceau, 16 caractères : elle nomme son maillage Nanite. Le décor change, l'empreinte change, et l'ancien maillage
	 * n'est plus trouvé : jamais un vieux décor à l'écran. Insensible aux derniers bits des flottants (éditeur et jeu compilé).
	 */
	BESTSLAYER_API FString Key(const TArray<FBSDecorMeshPart>& Parts);

	/** Coupe les sections ensemble, le long du plus grand côté. Déterministe ; chaque triangle va dans une seule cellule. */
	BESTSLAYER_API TArray<FBSDecorCell> Split(const TArray<FBSDecorSource>& Sources, const FBSDecorCellRule& Rule = FBSDecorCellRule());

	/** Valeurs d'un canal (normales, couleurs…) pour les sommets gardés ; un canal absent reste absent. */
	template <typename T>
	TArray<T> Pick(const TArray<T>& From, const TArray<int32>& Vertices)
	{
		TArray<T> Out;
		if (From.Num() == 0) { return Out; }
		Out.Reserve(Vertices.Num());
		for (const int32 V : Vertices) { Out.Add(From[V]); }
		return Out;
	}
}
