#pragma once

// Décor du hub « Parvis des Astres », SANS moteur (hub_decor.gd et le kit de la Cour des Astres Morts) : liste de faces
// planes en mètres dans le repère de Godot (x à droite, y en haut, z vers le sud), avec leur matière, les lumières et les
// boîtes de collision. ABSMenuHubActor en fait le maillage ; les aperçus cloud lisent les mêmes faces.
// Règle de Juan David : ni cercle gravé ni fêlure lumineuse au sol.

#include "CoreMinimal.h"

enum class EBSMenuHubMat : uint8 { Floor, Pale, Mid, Dark, Cloth, Iron, Bronze, Wood, Straw, Slate, Flame, Cold, Far, Core, Void, Count };

struct FBSMenuHubFace
{
	/** Sommets dans le sens trigonométrique vus de l'extérieur (repère de Godot, main droite). Triangle : D = C. */
	FVector A = FVector(0, 0, 0);
	FVector B = FVector(0, 0, 0);
	FVector C = FVector(0, 0, 0);
	FVector D = FVector(0, 0, 0);
	EBSMenuHubMat Mat = EBSMenuHubMat::Pale;
};

struct FBSMenuHubLight
{
	FVector At = FVector(0, 0, 0);
	/** sRGB 0..1. */
	float R = 1.f;
	float G = 1.f;
	float B = 1.f;
	/** Énergie et portée (m) de Godot. */
	float Energy = 1.f;
	float Range = 6.f;
	/** Flamme : l'intensité vacille. */
	bool bFlicker = false;
};

/** Feu vivant : pied des flammes, rayon du foyer, hauteur de la plus haute langue (m). */
struct FBSMenuHubFire
{
	FVector At = FVector(0, 0, 0);
	float R = 0.3f;
	float H = 0.6f;
};

struct FBSMenuHubBlock
{
	FVector Center = FVector(0, 0, 0);
	FVector Size = FVector(1, 1, 1);
	/** Meuble ou mur (la caméra le traverse sans se rapprocher si faux). */
	bool bWall = false;
};

struct FBSMenuHubDecor
{
	TArray<FBSMenuHubFace> Faces;
	TArray<FBSMenuHubLight> Lights;
	TArray<FBSMenuHubBlock> Blocks;
	TArray<FBSMenuHubFire> Fires;
	/** Centre et rayon du voile du portail. */
	FVector PortalCenter = FVector(0, 0, 0);
	float PortalRadius = 0.f;
};

namespace BSMenuHubLayout
{
	/** Demi-aire de jeu (m). */
	inline constexpr float HalfX = 15.f;
	inline constexpr float HalfZ = 10.f;
	BESTSLAYER_API FBSMenuHubDecor Build();
	/** Langues de feu et braises à l'instant Clock (s) : toujours le même nombre de faces, dans le même ordre. */
	BESTSLAYER_API void BuildFires(const TArray<FBSMenuHubFire>& Fires, float Clock, TArray<FBSMenuHubFace>& Faces);
	/** Mannequin d'entraînement, pied à l'origine, face au sud (+z) ; la cible est à part pour l'éclat au coup. */
	BESTSLAYER_API void BuildDummy(TArray<FBSMenuHubFace>& Body, TArray<FBSMenuHubFace>& Target);
}
