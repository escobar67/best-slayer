#pragma once

#include "CoreMinimal.h"
#include "Arena/Radome/BSRadomeLayout.h"

/**
 * Géométrie du décor du Radôme 12, portée de `src/levels/radome/radome_terrain.gd` et `radome_decor.gd`.
 * Logique pure : les maillages sortent déjà en cm d'Unreal (voir BSRadomeSpace), prêts pour un
 * UProceduralMeshComponent ; ABSRadomeArenaActor les pose, l'aperçu Blender du cloud les affiche.
 */

/** Matière d'une section du décor (une section de maillage = une matière). */
enum class EBSRadomeMat : uint8
{
	Track, Drain, Tundra, Lake, Concrete, Panel, Steel, DarkSteel, Metal, Rail, Dark, Hazard, Lamp, Tarp, Barrel, Dish,
	Rock, Snow, Grass, Mountain, Paint, Slab, SlabInlay, Sky, Count
};

/** Section de maillage : sommets en cm, normales sortantes, triangles dans le sens attendu par Unreal. */
struct BESTSLAYER_API FBSRadomeSection
{
	TArray<FVector> Vertices;
	TArray<FVector> Normals;
	TArray<FVector> Tangents;
	/** Mètres du monde (projection sur le plan de la face). */
	TArray<FVector2D> UV0;
	/** Panneaux du dôme : coordonnées barycentriques (joints sombres au bord). */
	TArray<FVector2D> UV1;
	/** Variation propre à la pièce, 0 à 1 (canal rouge de la couleur de sommet). */
	TArray<float> Shade;
	TArray<int32> Triangles;

	bool IsEmpty() const { return Triangles.Num() == 0; }
};

/** Pose d'un module modélisé dans Blender (GLB du jeu) : axes X, Y, Z du maillage importé et origine, en cm. */
struct FBSRadomePlacement
{
	FString Module;
	FVector AxisX = FVector(1, 0, 0);
	FVector AxisY = FVector(0, 1, 0);
	FVector AxisZ = FVector(0, 0, 1);
	FVector Origin = FVector(0, 0, 0);
};

/** Une pièce de module : nœud du GLB et matière du jeu. */
struct FBSRadomeModulePiece
{
	const TCHAR* Module;
	/** Nom du nœud dans le GLB. */
	const TCHAR* Node;
	EBSRadomeMat Material;
};

enum class EBSRadomeLightKind : uint8 { Accent, Dome, Lamp };

/** Lumière locale du décor (énergie de Godot, position en cm). */
struct FBSRadomeLight
{
	EBSRadomeLightKind Kind = EBSRadomeLightKind::Lamp;
	FVector Location = FVector(0, 0, 0);
	FBSRadomeRgb Color;
	float Energy = 1.f;
	float RangeM = 6.f;
};

/** Boîte de collision (cm, lacet d'Unreal en degrés). */
struct FBSRadomeCollisionBox
{
	const TCHAR* Name = TEXT("Collision");
	FVector Center = FVector(0, 0, 0);
	FVector HalfExtent = FVector(0, 0, 0);
	float YawDeg = 0.f;
};

/** Modules disponibles : ceux qui manquent (GLB pas encore importés) sont remplacés par des volumes simples. */
struct FBSRadomeModules
{
	bool bSocle = true;
	bool bAnnexes = true;
	bool bBreach = true;
	bool bMountains = true;
	bool bNature = true;
	bool bIslands = true;
};

/** Décor complet : sections, modules à poser, lumières. */
struct BESTSLAYER_API FBSRadomeDecor
{
	FBSRadomeSection Sections[static_cast<int32>(EBSRadomeMat::Count)];
	TArray<FBSRadomePlacement> Placements;
	TArray<FBSRadomeLight> Lights;

	const FBSRadomeSection& Section(EBSRadomeMat Mat) const { return Sections[static_cast<int32>(Mat)]; }

	/** Construit tout le décor. Déterministe : mêmes données, même décor. */
	static void Build(const FBSRadomeLayout& Layout, const FBSRadomeModules& Modules, FBSRadomeDecor& Out);

	/** Collisions de l'arène, identiques à Godot : sol, 32 pans de muret, blocs, îlots. */
	static TArray<FBSRadomeCollisionBox> Collisions(const FBSRadomeLayout& Layout);

	/** Pièces de tous les modules (nœuds des GLB de `assets/models/environment/`). */
	static const TArray<FBSRadomeModulePiece>& ModulePieces();

	/** Nom d'une matière, suffixe de son instance : MI_Radome_<nom>. */
	static const TCHAR* MaterialName(EBSRadomeMat Mat);
	/** Vrai si la matière porte une ombre (faux pour les sols, le ciel, les montagnes, l'herbe). */
	static bool CastsShadow(EBSRadomeMat Mat);

	/** Vrai si le panneau du dôme de direction N (unité, repère de Godot) est arraché. */
	static bool IsPanelMissing(const FBSRadomeDecorConfig& Config, const FVector& N);
	/** Marge (degrés) entre un panneau manquant et le bord de la brèche ; négatif hors de la brèche. */
	static double BreachMargin(const FBSRadomeDecorConfig& Config, const FVector& N);
	/** Triangles d'un icosaèdre subdivisé projeté sur la sphère unité : 3 sommets par triangle. */
	static TArray<FVector> Geodesic(int32 Frequency);
};
