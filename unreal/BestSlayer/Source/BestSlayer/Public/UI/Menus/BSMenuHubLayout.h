#pragma once

// Décor du hub « Parvis des Astres », SANS moteur (hub_decor.gd et le kit de la Cour des Astres Morts) : liste de faces
// planes en mètres dans le repère de Godot (x à droite, y en haut, z vers le sud), avec leur matière, les lumières et les
// boîtes de collision. ABSMenuHubActor en fait le maillage ; les aperçus cloud lisent les mêmes faces.
// Règle de Juan David : ni cercle gravé ni fêlure lumineuse au sol.

#include "CoreMinimal.h"

struct FBSMenuColor;
struct FBSMenuHearth;

enum class EBSMenuHubMat : uint8 { Floor, Pale, Mid, Dark, Cloth, Iron, Bronze, Wood, Straw, Slate, Flame, Cold, Far, Core, Void, DallePale, Dalle, DalleSombre, Count };

struct FBSMenuHubFace
{
	/** Sommets dans le sens trigonométrique vus de l'extérieur (repère de Godot, main droite). Triangle : D = C. */
	FVector A = FVector(0, 0, 0);
	FVector B = FVector(0, 0, 0);
	FVector C = FVector(0, 0, 0);
	FVector D = FVector(0, 0, 0);
	EBSMenuHubMat Mat = EBSMenuHubMat::Pale;
	/** Décalage de la texture (m) propre à la pièce, 0 à 12 : ses fissures et son grain s'arrêtent à ses joints (ShiftUV). */
	float Seed = 0.f;
	FVector2D ShiftUV() const { return FVector2D(Seed, FMath::Fmod(Seed * 7.31f, 12.f)); }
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
	/** Lampe maîtresse d'une station : elle porte des ombres. Trois au plus, chacune coûte à l'image. */
	bool bShadow = false;
};

/** Feu vivant : pied des flammes, rayon du foyer, hauteur de la plus haute langue (m). */
struct FBSMenuHubFire
{
	FVector At = FVector(0, 0, 0);
	float R = 0.3f;
	float H = 0.6f;
	/** Part de la gerbe d'étincelles : réduite sous une hotte, qui la couperait. */
	float Spark = 1.f;
	/** Flamme d'un ouvrage du Foyer : elle prend sa couleur (linéaire, 0..1). Faux : feu ordinaire. */
	bool bTint = false;
	FVector Tint = FVector(1.0, 0.27, 0.035);
};

/** Flamme peinte (planche animée 8 × 8) debout face à la caméra : le moteur et l'aperçu en font un quadrilatère. */
struct FBSMenuHubTongue
{
	/** Hue : la planche du feu, en couleur d'ouvrage. */
	enum class ESheet : uint8 { Fire, Candle, Embers, Hue, Count };

	ESheet Sheet = ESheet::Fire;
	/** Couleur linéaire (0..1). */
	FVector Tint = FVector(1.0, 0.27, 0.035);
	/** Rang de son feu, ou nombre de feux + rang de sa mèche. */
	int32 Source = 0;
	/** Milieu du bord bas, hauteur et largeur (m). */
	FVector Foot = FVector(0, 0, 0);
	float High = 0.2f;
	float Wide = 0.2f;
	/** Image de la planche (0 à 64, la partie fractionnaire fond vers la suivante). */
	float Frame = 0.f;
	float Energy = 1.f;
	float Alpha = 1.f;
};

/** Meuble modelé (unreal/tools/blender/hub_props.py), pied à l'origine, face à +z quand Yaw = 0. */
struct FBSMenuHubProp
{
	/** Nom du modèle : /Game/BestSlayer/Models/props/<Model>. */
	const TCHAR* Model = nullptr;
	FVector At = FVector(0, 0, 0);
	/** Tour autour de la verticale (degrés, sens de Godot : +90 tourne la face de +z vers +x). */
	float Yaw = 0.f;
	/** Inclinaison vers l'arrière (degrés). */
	float Lean = 0.f;
	/** Volumes simples dessinés tant que le modèle n'est pas importé. */
	TArray<FBSMenuHubFace> Spare;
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
	/** Mèches allumées : bougies et lanternes. */
	TArray<FVector> Wicks;
	TArray<FBSMenuHubProp> Props;
	/** Socles de l'allée et pièces prises aux boss : hors de Faces, dont hub_decor.glb garde l'empreinte. */
	TArray<FBSMenuHubFace> Trophies;
	/** Centre et rayon du voile du portail. */
	FVector PortalCenter = FVector(0, 0, 0);
	float PortalRadius = 0.f;
	/** Cœur de l'ouverture de l'anneau brisé, juste devant ses astres, et demi-axes (m) : place du tourbillon. */
	FVector PortalMouth = FVector(0, 0, 0);
	float PortalHalfWide = 0.f;
	float PortalHalfTall = 0.f;
};

/** Sommes pondérées du décor : BSMenuHubLayout::Totals. */
struct FBSMenuHubTotals
{
	int32 Mats = 0;
	double X = 0.0;
	double Y = 0.0;
	double Z = 0.0;
};

namespace BSMenuHubLayout
{
	/** Demi-aire de jeu (m). */
	inline constexpr float HalfX = 15.f;
	inline constexpr float HalfZ = 10.f;
	BESTSLAYER_API FBSMenuHubDecor Build();
	/** Vasques de l'allée, dans l'ordre des ouvrages du Foyer, et socles des boss dans celui des trophées (m, au sol). */
	inline constexpr int32 NumBasins = 6;
	inline constexpr int32 NumPlinths = 4;
	BESTSLAYER_API FVector BasinAt(int32 Work);
	BESTSLAYER_API FVector PlinthAt(int32 Trophy);
	/**
	 * Le parvis selon le Foyer du joueur : chaque vasque brûle de la couleur de son ouvrage, à la hauteur de ses paliers, et reste
	 * éteinte tant qu'il n'a rien reçu ; la forge garde la couleur de la dernière fin ; les bougies se rallument avec l'ensemble ;
	 * les pièces des boss vaincus sont posées sur leur socle. Foyer éteint dans les données : rien ne change.
	 */
	/** Vasque où brûle ce feu ; -1 : la forge ou un feu ordinaire. */
	BESTSLAYER_API int32 BasinOf(const FBSMenuHubFire& Fire);
	inline constexpr float FlareS = 5.f;
	/** Flambée d'une vasque, Age secondes après : elle monte vite, retombe lentement, finit exactement à 1. */
	BESTSLAYER_API float FlareScale(float Age);
	BESTSLAYER_API void Dress(FBSMenuHubDecor& Plan, const FBSMenuHearth& State);
	/** Ce que dit la vasque ou le socle devant lequel se tient le héros (−1 : aucun) : vasques d'abord, puis socles. */
	BESTSLAYER_API int32 SightAt(float X, float Z);
	BESTSLAYER_API FBSMenuColor SightTint(int32 Sight, const FBSMenuHearth& State);
	BESTSLAYER_API FString SightText(int32 Sight, const FBSMenuHearth& State);
	/** Langues de feu et braises à l'instant Clock (s) : toujours le même nombre de faces, dans le même ordre. */
	BESTSLAYER_API void BuildFires(const TArray<FBSMenuHubFire>& Fires, float Clock, TArray<FBSMenuHubFace>& Faces);
	/** Les mêmes feux et les mèches en flammes peintes, douces au bord ; même nombre et même ordre à chaque instant. */
	BESTSLAYER_API void BuildTongues(const TArray<FBSMenuHubFire>& Fires, const TArray<FVector>& Wicks, float Clock, TArray<FBSMenuHubTongue>& Out);
	/**
	 * Groupe de chaque Source : un par feu, puis un par bouquet de mèches voisines. Le moteur ne trie les flammes qu'entre
	 * composants : un composant par groupe laisse une vasque cacher les bougies qui sont derrière elle, et l'inverse.
	 */
	BESTSLAYER_API TArray<int32> GroupFlames(const TArray<FBSMenuHubFire>& Fires, const TArray<FVector>& Wicks);
	/** Du plus loin au plus près de l'œil (même repère que Foot) : les flammes couvrent ce qu'elles cachent, l'ordre se voit. */
	BESTSLAYER_API void SortTongues(TArray<FBSMenuHubTongue>& Tongues, const FVector& Eye);
	/** Modèle du mannequin (à défaut : BuildDummy). */
	inline constexpr const TCHAR* DummyModel = TEXT("hub_mannequin");
	/** Empreinte des faces du décor, au millimètre : dit si le maillage importé (hub_decor.glb) est à jour. */
	BESTSLAYER_API uint32 Stamp(const TArray<FBSMenuHubFace>& Faces);
	/** Sommes pondérées des matières et des sommets (m) : comparables d'un compilateur à l'autre, à la différence de Stamp. */
	BESTSLAYER_API FBSMenuHubTotals Totals(const TArray<FBSMenuHubFace>& Faces);
	/** Mannequin d'entraînement, pied à l'origine, face au sud (+z) ; la cible est à part pour l'éclat au coup. */
	BESTSLAYER_API void BuildDummy(TArray<FBSMenuHubFace>& Body, TArray<FBSMenuHubFace>& Target);
}
