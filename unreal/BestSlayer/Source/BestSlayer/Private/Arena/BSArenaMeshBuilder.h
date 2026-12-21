#pragma once

#include "CoreMinimal.h"
#include "ProceduralMeshComponent.h"

/**
 * Construit des maillages simples (boîtes, prismes, ogives) en cm d'Unreal, avec des UV en mètres du monde :
 * le matériau répète sa texture tous les « TileM » mètres, quelle que soit la taille de la pièce.
 * Un builder = une section de maillage (une matière).
 */
class FBSArenaMeshBuilder
{
public:
	TArray<FVector> Vertices;
	TArray<int32> Triangles;
	TArray<FVector> Normals;
	TArray<FVector2D> UV0;
	TArray<FProcMeshTangent> Tangents;

	bool IsEmpty() const { return Triangles.Num() == 0; }

	/** Triangle plat (sommets en cm, sens trigonométrique vu de l'extérieur dans le repère d'Unreal). */
	void AddTri(const FVector& A, const FVector& B, const FVector& C);
	void AddQuad(const FVector& A, const FVector& B, const FVector& C, const FVector& D);

	/** Boîte : centre (cm), demi-tailles (cm), lacet autour de Z (degrés). */
	void AddBox(const FVector& Center, const FVector& HalfExtent, float YawDeg = 0.f, float RollDeg = 0.f);

	/**
	 * Boîte dont les UV viennent de son propre repère : MapUV reçoit la position du sommet ramenée à 0-1 sur chaque axe
	 * de la boîte (X, Y, Z locaux avant lacet) et rend son UV. Sert aux matières qui habillent une pièce entière
	 * (gueule du haut-fourneau, coulée), comme `VERTEX / size + 0.5` dans les shaders de Godot.
	 */
	void AddBoxUV(const FVector& Center, const FVector& HalfExtent, float YawDeg, TFunctionRef<FVector2D(const FVector&)> MapUV);

	/**
	 * Prisme vertical à Sides côtés (cylindre si Sides est grand) : base au point Base (cm), rayons en bas et en haut,
	 * hauteur (cm), décalage angulaire (degrés). Couvercles inclus.
	 */
	void AddPrism(const FVector& Base, float RadiusBottom, float RadiusTop, float Height, int32 Sides, float AngleDeg = 0.f);

	/** Tube entre deux points (cm), de rayon Radius, à Sides côtés, sans couvercles. */
	void AddTube(const FVector& From, const FVector& To, float Radius, int32 Sides = 10);

	/**
	 * Arc brisé (ogive) de la Fonderie avec écoinçons pleins : ouverture de portée Span (m) dont les arcs ont un rayon
	 * 0,85 × Span, rempli au-dessus jusqu'à la clé. Points dans le repère local d'un côté de Godot (x le long du mur,
	 * y en haut, z vers l'extérieur), convertis par ToWorld (point local en m → point d'Unreal en cm).
	 * CenterX : milieu de l'arc ; BaseY : naissance ; ZFront / ZBack : faces côté cour et côté alcôve.
	 */
	void AddOgive(TFunctionRef<FVector(const FVector&)> ToWorld, float CenterX, float BaseY, float Span, float ZFront, float ZBack);

	/** Pose la section dans le composant. */
	void Commit(UProceduralMeshComponent* Mesh, int32 Section, UMaterialInterface* Material) const;
};
