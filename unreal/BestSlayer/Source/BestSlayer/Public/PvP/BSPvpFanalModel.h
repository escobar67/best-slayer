#pragma once

#include "CoreMinimal.h"
#include "PvP/BSPvpFx.h"
#include "PvP/BSPvpModel.h"

/** Bout de veine de Faille collé à la pierre (cm, repère du Fanal). */
struct BESTSLAYER_API FBSPvpVein
{
	FVector A = FVector(0.0, 0.0, 0.0);
	FVector B = FVector(0.0, 0.0, 0.0);
	FVector Normal = FVector(1.0, 0.0, 0.0);
	float Width = 3.f;
	/** Sur le fût : disparaît au-dessus de la cassure quand la tour tombe. */
	bool bShaft = false;
};

/** Morceaux du Fanal qui bougent d'un bloc. */
enum class EBSFanalGroup : uint8
{
	/** Socle, contreforts, gravats. */
	Base,
	/** Fût entier, puis fût rompu. */
	Shaft,
	Stump,
	Cradle,
	/** Lanterne. */
	Head,
	Spire,
	Pinnacle0,
	Pinnacle1,
	Pinnacle2,
	Count
};

/** Géométrie d'un groupe dans une matière, relative au pivot du groupe, à l'échelle du jeu (cm). */
struct BESTSLAYER_API FBSFanalPiece
{
	EBSFanalGroup Group = EBSFanalGroup::Base;
	FString Material;
	TArray<FVector> Points;
	TArray<FVector> Normals;
	TArray<FVector2D> UVs;
	TArray<int32> Triangles;
};

/**
 * Le Fanal prêt à poser : pièces du modèle fondues par groupe, veines de Faille tracées sur la pierre, pose de chaque
 * groupe. Le verre du modèle est laissé de côté : opaque, il cacherait la flamme ; BSPvpFx::Fanal dessine les vitraux
 * allumés. Repère du modèle : −X regarde le centre de l'arène, Z haut.
 */
class BESTSLAYER_API FBSFanalModel
{
public:
	TArray<FBSFanalPiece> Pieces;
	TArray<FBSPvpVein> Veins;

	void Build(const TArray<FBSPvpModelPart>& Parts, const FBSFanalLookConfig& InCfg);
	/** Pose du groupe dans le repère du Fanal. */
	FBSPvpFrame Place(EBSFanalGroup Group, const FBSFanalPose& Pose) const;
	bool IsShown(EBSFanalGroup Group, const FBSFanalPose& Pose) const;
	/** Éboulis de la tour tombée. */
	void Rubble(FBSVfxMesh& Solid, const FBSPvpFrame& F, const FBSFanalPose& Pose) const;

private:
	FBSFanalLookConfig Cfg;
	/** Pivot de chaque groupe (cm, à l'échelle du jeu). */
	FVector Pivot[static_cast<int32>(EBSFanalGroup::Count)];

	void TraceVeins();
};
