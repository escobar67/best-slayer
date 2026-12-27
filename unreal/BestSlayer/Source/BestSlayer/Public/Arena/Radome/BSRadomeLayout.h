#pragma once

#include "CoreMinimal.h"
#include "Hero/Common/BSFlatJson.h"

/**
 * Le Radôme 12 : disposition et réglages lus dans les JSON du jeu Godot (`arena_radome.json`, `arena_maps.json >
 * maps > radome > arena_overrides`, `arena_grade.json`), comme `src/levels/radome/radome_layout.gd` et `radome_look.gd`.
 * Logique pure : aucun moteur, testée dans le cloud (`unreal/tools/cloud-tests/run.sh radome`) et sur le PC.
 *
 * Repère des données : celui de Godot, en mètres. Au sol, FVector2D(X, Y) = (x, z) de Godot ; angle 0° = est (+x),
 * 90° = sud (+z). `BSRadomeSpace` convertit vers Unreal (même règle que BSArenaSpace : nord = +X, est = +Y, cm).
 */
namespace BSRadomeSpace
{
	/** Point de Godot (m) → point d'Unreal (cm). */
	BESTSLAYER_API FVector ToUnreal(const FVector& Godot);
	/** Direction de Godot → direction d'Unreal (sans échelle). */
	BESTSLAYER_API FVector DirToUnreal(const FVector& Godot);
	/** Direction au sol d'un angle de la planche (0° = est, 90° = sud) : (x, z) de Godot. Ex. : Dir(90) = (0, 1). */
	BESTSLAYER_API FVector2D Dir(double AngleDeg);
	/** Rotation autour de la verticale de Godot (radians) appliquée à un point local (x, y, z). */
	BESTSLAYER_API FVector RotateY(const FVector& Local, double YawRad);
	/** Hachage du décor de Godot (`radome_decor.gd > _hash`) : 0 à 1, déterministe. */
	BESTSLAYER_API double Hash(double V);
}

/** Couleur sRGB telle qu'écrite dans les JSON (0 à 1 par canal). */
struct BESTSLAYER_API FBSRadomeRgb
{
	float R = 1.f;
	float G = 1.f;
	float B = 1.f;

	/** Lit « #RRGGBB » ; faux (et couleur inchangée) si le texte n'en est pas une. */
	static bool ParseHex(const FString& Hex, FBSRadomeRgb& Out);
	/** Un canal sRGB → linéaire (moteur). */
	static float ToLinear(float Channel);
};

/** Bloc de béton « jersey » : obstacle bas, sautable. */
struct FBSRadomeBarrier
{
	FVector2D Pos = FVector2D(0, 0);
	/** Rotation Godot autour de la verticale (radians) : la longueur suit l'anneau. */
	double RotRad = 0.0;
	/** Longueur, hauteur, épaisseur (m). */
	FVector Size = FVector(0, 0, 0);
};

/** Îlot bas de props (fûts, caisses, parabole, poutrelles). */
struct FBSRadomeIsland
{
	FString Kind;
	FVector2D Pos = FVector2D(0, 0);
	double RotRad = 0.0;
	FVector Size = FVector(0, 0, 0);
};

/** Bâtiment annexe du décor (hors de la piste, sans collision). */
struct FBSRadomeAnnex
{
	float AngleDeg = 0.f;
	float Distance = 40.f;
	FVector Size = FVector(0, 0, 0);
};

/** Décor de la planche (`decor_detail`). */
struct BESTSLAYER_API FBSRadomeDecorConfig
{
	bool bEnabled = true;
	/** Dôme : rayon, hauteur du centre, position z (négatif = nord). */
	float DomeRadius = 32.f;
	float DomeCenterY = 14.f;
	float DomeCenterZ = -64.f;
	int32 DomeFrequency = 6;
	float PanelGap = 0.025f;
	float PanelThickness = 0.09f;
	float Strut = 0.08f;
	float BaseHeight = 7.f;
	float BaseDepth = 4.f;
	/** Brèche du dôme (degrés). */
	bool bBreach = true;
	float BreachAzimuth = 62.f;
	float BreachHalfWidth = 34.f;
	float BreachMinEl = 4.f;
	float BreachMaxEl = 50.f;
	/** Largeur (degrés) du bord où des tôles arrachées pendent encore. */
	float TornMarginDeg = 7.f;
	float MastHeight = 14.f;
	/** Projecteurs du bord de piste. */
	TArray<float> FloodAngles;
	float FloodOffset = 1.2f;
	float FloodHeight = 4.2f;
	float FloodLightDrop = 0.6f;
	float FloodLightInward = 1.6f;
	float FloodSpecular = 0.2f;
	/** Rochers, gros blocs, touffes et plaques de neige semés hors de la piste. */
	int32 Rocks = 95;
	int32 Boulders = 18;
	int32 Tufts = 1800;
	int32 Snow = 40;
	float NatureOuter = 80.f;
	/** Bordure de pavés clairs de la piste. */
	float PaverInner = 29.35f;
	float PaverWidth = 1.25f;
	int32 MountainPeaks = 64;
	float MountainInner = 650.f;
	float MountainScaleXZ = 1.25f;
	float MountainScaleY = 0.55f;
	TArray<FBSRadomeAnnex> Annexes;

	/** Rayon du dôme au ras du sol. */
	double GroundRadius() const;
	/** Rayon extérieur de l'anneau de bâtiments au pied du dôme. */
	double BaseRadius() const { return GroundRadius() + BaseDepth; }
};

/** Particules d'ambiance (`atmosphere`, voir `arena_atmosphere.gd`) : poussière dans la lumière. Repère de Godot, mètres. */
struct FBSRadomeMotes
{
	/** Nom du système ; sa matière s'appelle MI_Radome_<Name>. */
	FString Name;
	int32 Amount = 60;
	float Lifetime = 8.f;
	FVector Center = FVector(0, 3, 0);
	FVector Extents = FVector(20, 3, 20);
	/** Vent (m/s) et ouverture du cône de direction (degrés). */
	FVector Drift = FVector(0, 0, 0);
	float SpreadDeg = 25.f;
	float Turbulence = 0.f;
};

/** Lumière et ambiance de l'heure choisie (`look_aaa` recouvert clé par clé par `look_<heure>`). */
struct BESTSLAYER_API FBSRadomeLook
{
	/** « day », « dusk » ou « night ». */
	FString TimeOfDay = TEXT("day");
	float SunEnergy = 1.95f;
	FBSRadomeRgb SunColor;
	/** Rotation de Godot (tangage, lacet, roulis, degrés). */
	FVector SunRotationDeg = FVector(0, 0, 0);
	float SunSoftDeg = 0.6f;
	float RimEnergy = 0.45f;
	FBSRadomeRgb RimColor;
	FVector RimRotationDeg = FVector(0, 0, 0);
	float RimSpecular = 0.2f;
	FBSRadomeRgb AccentColor;
	float AccentRange = 12.f;
	float AccentEnergy = 12.f;
	float AmbientEnergy = 0.18f;
	float Contrast = 1.15f;
	float Saturation = 0.86f;
	float GlowIntensity = 0.45f;
	float GlowThreshold = 1.05f;
	float SsaoRadius = 1.6f;
	float SsaoIntensity = 2.2f;
	float VolFogAnisotropy = 0.75f;
	float VolFogLength = 120.f;
	float SunFogEnergy = 1.8f;
	/** Poussière dans la lumière. */
	TArray<FBSRadomeMotes> Atmosphere;
	/** Étalonnage de l'heure (`arena_grade.json > profiles`). */
	FString GradeProfile;
	/** Zones de danger au profil du jour (`telegraph_profile` du profil d'étalonnage). */
	bool bDayZones = false;
	FBSRadomeRgb FogColor;
	float FogDensity = 0.0012f;
	FBSRadomeRgb VolFogAlbedo;
	/** Plafond de saturation du profil déjà appliqué à Saturation. */
	float Exposure = 1.15f;
};

/** Disposition complète du Radôme. */
struct BESTSLAYER_API FBSRadomeLayout
{
	float PlayRadius = 30.f;
	/** Muret : hauteur visible, épaisseur, hauteur de la collision (on ne l'enjambe pas), pans, main courante. */
	float WallHeight = 1.1f;
	float WallThickness = 0.8f;
	float WallBlockHeight = 6.f;
	int32 WallSegments = 32;
	float RailHeight = 1.f;
	float DrainInner = 28.4f;
	float DrainWidth = 0.9f;
	/** Rayon dégagé au centre (`barriers > center_clear`). */
	float CenterClear = 11.f;
	TArray<FBSRadomeBarrier> Barriers;
	TArray<FBSRadomeIsland> Islands;
	/** Règles des îlots (`islands`). */
	float IslandMinCenter = 11.f;
	float IslandMaxCenter = 15.f;
	float IslandMaxHeight = 1.f;
	float IslandSpawnClear = 4.f;
	float IslandMinPassage = 3.f;
	/** Éclats au pied de chaque îlot (`islands > debris`). */
	int32 IslandDebris = 6;
	TArray<FVector2D> HeroSpawns;
	/** Départ du premier héros, dans l'axe du dôme (radome_arena.tscn > PlayerSpawn). */
	FVector2D SoloSpawn = FVector2D(0.0, 9.0);
	TArray<FVector2D> EnemySpawns;
	/** Portes des vagues (`arena_maps.json`). */
	TArray<FVector2D> GatePoints;
	/** Bord d'arrivée du boss (m du centre, au nord devant le dôme). */
	float BossArenaEdge = 20.f;
	/** Rayon de corps prévu pour l'entrée d'un boss (m) : la capsule du Contremaître. */
	float BossBodyRadius = 2.55f;
	/** Rayon que le jeu annonce aux règles d'arène (`arena_radius`). */
	float ArenaRadius = 28.5f;
	/** Dalles gravées sous les portes du bord. */
	bool bGateSlabs = true;
	float SlabMinRadius = 18.f;
	FVector SlabSize = FVector(3.2, 0.06, 1.6);
	/** Portail du sud. */
	float GateAngle = 90.f;
	float GateWidth = 8.f;
	float GateHeight = 5.f;
	FBSRadomeDecorConfig Decor;
	FBSRadomeLook Look;

	/** Côté court du muret vu du centre : longueur d'un pan (m), un peu recouvrante. */
	double WallSegmentLength() const;

	/** Distance au bloc le plus proche (0 dedans). */
	double BarrierDistance(const FVector2D& P) const;
	/** Distance à l'îlot le plus proche (0 dedans). */
	double IslandDistance(const FVector2D& P) const;
	/** Vrai si un cercle de rayon Radius posé en P tient dans la piste sans toucher un bloc (ni un îlot). */
	bool IsOpen(const FVector2D& P, double Radius, bool bWithIslands = false) const;
	/** Surface jouable (m²). */
	double PlayArea() const;
	/** Part (0 à 1) des cases ouvertes de côté Cell atteignables depuis Start pour un corps de rayon Radius. */
	double ReachableRatio(const FVector2D& Start, double Cell, double Radius, bool bWithIslands) const;

	/** Vrai si un corps de rayon Radius va de From à To en ligne droite sans rien toucher (îlots compris). */
	bool IsCorridorClear(const FVector2D& From, const FVector2D& To, double Radius) const;
	/**
	 * Entrée du boss : la porte la plus au nord (dans le champ du héros au départ) d'où il rejoint le centre en ligne
	 * droite. Les boss avancent droit, sans contournement : la porte plein nord les coincerait entre deux blocs.
	 */
	FVector2D BossEntry() const;

	/** Distance d'un point à un rectangle tourné (0 dedans). */
	static double FootprintDistance(const FVector2D& P, const FVector2D& Center, double RotRad, const FVector& Size);

	/**
	 * Lit la disposition. Arena, Maps, Grade : `arena_radome.json`, `arena_maps.json`, `arena_grade.json` aplatis.
	 * Faux si une clé obligatoire manque (nommée dans OutErrors).
	 */
	static bool Parse(const FBSFlatJson& Arena, const FBSFlatJson& Maps, const FBSFlatJson& Grade,
		FBSRadomeLayout& Out, TArray<FString>& OutErrors);
};

/**
 * Réglages propres au rendu d'Unreal (`unreal/BestSlayer/Data/arena_render_radome.json`) : conversion des énergies de
 * Godot vers les unités physiques. Les couleurs, énergies et portées restent celles des JSON du jeu.
 */
struct BESTSLAYER_API FBSRadomeCalibration
{
	float ExposureEV = 0.4f;
	float SunLuxPerEnergy = 3.14f;
	float RimLuxPerEnergy = 3.14f;
	/** Appoint froid du décor, à l'opposé du soleil, sans ombre ni reflet (lux ; 0 = éteint). */
	float ColdFillLux = 0.f;
	/** Sa couleur (linéaire). */
	FLinearColor ColdFillTint = FLinearColor(0.3f, 0.5f, 1.f);
	/** Sa hauteur (degrés) : assez haut pour toucher le sol. */
	float ColdFillElevationDeg = 40.f;
	/** Balance de la SkyLight (linéaire) : le ciel du couchant peindrait les ombres en orange. */
	FLinearColor SkyLightTint = FLinearColor(1.f, 1.f, 1.f);
	float AccentCdPerEnergy = 11.3f;
	float DomeCdPerEnergy = 31.f;
	float LampCdPerEnergy = 6.3f;
	float SkyLightPerEnergy = 3.f;
	float FogDensityScale = 10.f;
	float FogHeightFalloff = 0.2f;
	float VolumetricExtinctionScale = 1.f;
	float BloomScale = 1.f;
	float VignetteIntensity = 0.35f;
	/** Densité de la poussière : grains d'Unreal par grain de Godot. */
	float DustAmountScale = 4.f;
	/** Correction de lacet (degrés) des modules importés, si l'import les a tournés. */
	float ModuleMeshYawDeg = 0.f;

	/** Lit les clés présentes, garde les défauts sinon. */
	static FBSRadomeCalibration Parse(const FBSFlatJson& Json);
};
