#pragma once

#include "CoreMinimal.h"
#include "Arena/Cour/BSCourLayout.h"

/**
 * Géométrie de la Cour des Astres Morts et de l'observatoire, portée et enrichie depuis `arena_terrain.gd`, `arena_cour.gd`,
 * `wave_gate_slab.gd` et `observatoire_decor.gd`. Logique pure : les maillages sortent en cm d'Unreal (BSRadomeSpace) ;
 * ABSCourArenaActor les pose, l'aperçu Blender du cloud les affiche.
 */

/** Matière d'une section (une section de maillage = une matière). Nom : FBSCourDecor::MaterialName. */
enum class EBSCourMat : uint8
{
	Sol, Pale, Milieu, Sombre, Lointain, Drap, Bronze, Fer, Cire, Braise, Fenetre, Dalle, Incrustation, Maconnerie, Basalte,
	/** Pierre et bronze des pièces qui tournent : texture attachée à l'objet, pas au monde. */
	PaleMobile, BronzeMobile,
	/** Quads tournés vers la caméra et animés par la matière. */
	Bougie, Flamme, Poussiere, Escarbille,
	/** Mer de brume sous la cour, coupole du ciel. */
	Brume, Ciel,
	/** Croissant au cœur de l'astrolabe : pierre pâle qui luit. */
	Lune,
	/** Fûts ronds : même pierre que Pale, sans joints verticaux. */
	Fut,
	Count
};

/** Section de maillage : sommets en cm, normales sortantes, triangles dans le sens attendu par Unreal. */
struct BESTSLAYER_API FBSCourSection
{
	TArray<FVector> Vertices;
	TArray<FVector> Normals;
	TArray<FVector> Tangents;
	/** Quads tournés vers la caméra : coin (−1 à 1) ; étoffes : (−1 à 1 en travers, 0 à 1 vers le bas) ; nul ailleurs. */
	TArray<FVector2D> UV1;
	/** R : ton de la pierre ; G : ouverture au ciel (1 dehors, 0 au fond d'une galerie) ; B : phase ou souplesse d'étoffe ; A : taille du quad / 4 m ou motif tissé. */
	TArray<FLinearColor> Colors;
	TArray<int32> Triangles;

	bool IsEmpty() const { return Triangles.Num() == 0; }
	/** Fusionne les sommets identiques (position, normale, couleur) : le décor tient dans la mémoire du moteur. */
	void Weld();
};

/** Groupe de sections posé par un composant : un par côté de la cour, un par pièce mobile. */
struct BESTSLAYER_API FBSCourBlock
{
	FString Name;
	bool bCastShadow = true;
	/** Invisible : ne sert qu'à porter une ombre. */
	bool bShadowOnly = false;
	/** Pose du composant (axes et origine d'Unreal, cm) ; identité pour le décor fixe. */
	FVector AxisX = FVector(1, 0, 0);
	FVector AxisY = FVector(0, 1, 0);
	FVector AxisZ = FVector(0, 0, 1);
	FVector Origin = FVector(0, 0, 0);
	/** Rotation lente autour de son axe Z (radians par seconde de lacet d'Unreal) ; 0 = fixe. */
	double SpinRad = 0.0;
	FBSCourSection Sections[static_cast<int32>(EBSCourMat::Count)];

	const FBSCourSection& Section(EBSCourMat Mat) const { return Sections[static_cast<int32>(Mat)]; }
	int32 TriangleCount() const;
};

/** Gallery : lueur froide sans reflet au fond des galeries, la nuit. */
enum class EBSCourLight : uint8 { Candle, Brazier, Focal, Door, Gallery, LastStar };

/** Lumière locale (position en cm). Couleur, énergie, portée : FBSCourLook. */
struct FBSCourLight
{
	EBSCourLight Kind = EBSCourLight::Candle;
	FVector Location = FVector(0, 0, 0);
};

/** Boîte de collision (cm, lacet d'Unreal en degrés). */
struct FBSCourBox
{
	const TCHAR* Name = TEXT("Collision");
	FVector Center = FVector(0, 0, 0);
	FVector HalfExtent = FVector(0, 0, 0);
	float YawDeg = 0.f;
};

/** Volume convexe de collision (rampes des estrades et des terrasses, fûts), points en cm. */
struct FBSCourHull
{
	const TCHAR* Name = TEXT("Rampe");
	TArray<FVector> Points;
};

/** Collisions de l'arène, mêmes formes que Godot. */
struct BESTSLAYER_API FBSCourCollision
{
	TArray<FBSCourBox> Boxes;
	TArray<FBSCourHull> Hulls;
	/** Sol épousant les bassins : triangles (cm). Vide pour l'observatoire (une boîte suffit). */
	TArray<FVector> FloorVertices;
	TArray<int32> FloorTriangles;

	static void Build(const FBSCourLayout& Layout, FBSCourCollision& Out);
};

/** Décor complet d'une carte. */
struct BESTSLAYER_API FBSCourDecor
{
	TArray<FBSCourBlock> Blocks;
	TArray<FBSCourLight> Lights;

	/** Construit le décor. Déterministe : même disposition, même décor. */
	static void Build(const FBSCourLayout& Layout, FBSCourDecor& Out);
	/** Le seul bloc qui dépend de la graine de la partie (« Relief »), identique à celui de Build ; vide pour l'observatoire. */
	static void BuildRelief(const FBSCourLayout& Layout, FBSCourDecor& Out);

	const FBSCourBlock* Find(const TCHAR* Name) const;
	int32 TriangleCount() const;
	int32 VertexCount() const;

	/** Suffixe de l'instance de matière : MI_Cour_<Nuit|Jour|Obs>_<nom>. */
	static const TCHAR* MaterialName(EBSCourMat Mat);
	/** Suffixe de la carte dans le nom des matières. */
	static const TCHAR* PlaceName(EBSCourPlace Place);
	/** Vrai si la matière porte une ombre (faux pour les sols, flammes, brume, ciel, lointains). */
	static bool CastsShadow(EBSCourMat Mat);
	/** Vrai si la section se découpe en cellules (BSDecorCells) et passe en Nanite : pierre et métal. Faux pour ce que la matière déplace ou mélange (étoffes, flammes, brume, ciel). */
	static bool CanCut(EBSCourMat Mat);
	/** Vacillement d'un brasero (`arena_cour.gd > brazier_flicker`), autour de 1. */
	static float BrazierFlicker(float Time, int32 Index);

private:
	static void FillRelief(const FBSCourLayout& Layout, FBSCourBlock& Block);
	static void BuildCourt(const FBSCourLayout& Layout, FBSCourDecor& Out);
	static void BuildObservatory(const FBSCourLayout& Layout, FBSCourDecor& Out);
};
