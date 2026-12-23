#pragma once

#include "CoreMinimal.h"

struct FBSPvpPart;

/** Une pièce d'un modèle du jeu : un nœud, une matière. Repère d'Unreal, cm ; sommets relatifs au pied du nœud. */
struct BESTSLAYER_API FBSPvpModelPart
{
	FString Node;
	FString Material;
	/** Pose du nœud dans le modèle. */
	FVector At = FVector(0.0, 0.0, 0.0);
	float YawDeg = 0.f;
	TArray<FVector> Points;
	TArray<FVector> Normals;
	TArray<FVector2D> UVs;
	/** Triangles dont la normale (B − A) × (C − A) suit celle du modèle. */
	TArray<int32> Triangles;
};

/**
 * Lecteur de GLB minimal et sans moteur, pour poser un modèle du dépôt (`assets/models/pvp/prp_fanal.glb`) sans étape
 * d'import : nœuds à plat (sans parent), tournés autour de la verticale, positions, normales et UV en flottants.
 */
namespace BSPvpModel
{
	/** Octets d'un .glb → pièces ; faux avec un motif si le fichier n'entre pas dans ce cadre. */
	BESTSLAYER_API bool Read(const TArray<uint8>& Bytes, TArray<FBSPvpModelPart>& Out, FString& OutError);
	/** Retire les triangles au-dessus d'une cassure irrégulière à HeightCm (la dent vaut ±ToothCm). */
	BESTSLAYER_API FBSPvpModelPart Broken(const FBSPvpModelPart& Part, float HeightCm, float ToothCm);
	/** Faces d'une pièce du mobilier de l'arène, en cm d'Unreal, tournées vers l'extérieur : (B − A) × (C − A) sort. */
	BESTSLAYER_API void Faces(const FBSPvpPart& Part, TFunctionRef<void(const FVector&, const FVector&, const FVector&)> Tri);
}
