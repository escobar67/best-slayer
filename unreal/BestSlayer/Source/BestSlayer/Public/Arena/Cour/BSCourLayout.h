#pragma once

#include "CoreMinimal.h"
#include "Arena/Radome/BSRadomeLayout.h"

/**
 * La Cour des Astres Morts (nuit et jour) et l'observatoire : disposition et réglages lus dans les JSON du jeu Godot.
 * Portage de `src/levels/arena/arena_layout.gd` (relief tiré au sort), `arena_look.gd` (lumière), `wave_gate_slab.gd`
 * (dalles des portes) et de la scène `src/levels/astres_morts/`. Logique pure, testée dans le cloud
 * (`unreal/tools/cloud-tests/run.sh cour`) contre des sorties du vrai Godot (BSCourGolden.h).
 *
 * Repère des données : celui de Godot, en mètres. Au sol, FVector2D(X, Y) = (x, z). Conversion : BSRadomeSpace
 * (nord −z = +X, est +x = +Y, cm). La même graine de partie donne le même relief que dans Godot, au bit près.
 */

/** Carte tenue par ABSCourArenaActor. */
enum class EBSCourPlace : uint8
{
	/** `cour` : la nuit, relief tiré au sort. */
	Nuit,
	/** `cour_jour` : même cour en plein jour. */
	Jour,
	/** `astres_morts` : l'observatoire, petite arène fixe. */
	Observatoire
};

enum class EBSCourFeature : uint8 { Dais, Pit, Plinth, Stump, Terrace };

/** Un élément du relief (`arena_layout.gd > generate`) ; seuls les champs de son type servent. */
struct BESTSLAYER_API FBSCourFeature
{
	EBSCourFeature Kind = EBSCourFeature::Dais;
	FVector2D Pos = FVector2D(0, 0);
	/** Rotation autour de la verticale (radians), dais, socle, fût. */
	double Rot = 0.0;
	/** Hauteur (dais, terrasse, fût). */
	double Height = 0.0;
	/** Longueur des rampes et nombre de marches (dais, terrasse). */
	double Run = 0.0;
	int32 Steps = 0;
	/** Dais : octogone (vrai) ou carré, demi-largeur du plateau. */
	bool bOcto = false;
	double TopHalf = 0.0;
	/** Bassin et fût : rayon ; bassin : profondeur, largeur du bord en pente. */
	double Radius = 0.0;
	double Depth = 0.0;
	double Rim = 0.0;
	/** Socle : largeur, hauteur, épaisseur. */
	FVector Size = FVector(0, 0, 0);
	/** Terrasse : côté (−1 ouest, +1 est), bord intérieur, demi-longueur. */
	double Side = 0.0;
	double InnerEdge = 0.0;
	double HalfLength = 0.0;

	/** Rayon du cercle englobant au sol (0 pour une terrasse). */
	double Footprint() const;
	/** Pente des rampes en degrés (0 pour un obstacle à flancs droits). */
	double SlopeDeg() const;
	/** Contour d'un dais agrandi de Offset (0 = plateau), sens trigonométrique de Godot. */
	TArray<FVector2D> DaisOutline(double Offset) const;
	/** Contour d'une terrasse : de |x| = XIn à XOut, |z| ≤ HalfZ. */
	static TArray<FVector2D> TerraceOutline(double InSide, double XIn, double XOut, double HalfZ);
};

/** Règles du tirage (`arena_layout.json`). */
struct FBSCourRules
{
	double HalfSize = 30.0;
	double GridStep = 0.5;
	double CenterClear = 12.0;
	double RingMax = 24.0;
	double MinGap = 3.0;
	double MaxSlopeDeg = 30.0;
	int32 Attempts = 60;
	int32 DaisMin = 2, DaisMax = 3, DaisSteps = 3;
	double DaisTopMin = 3.6, DaisTopMax = 5.6, DaisHeightMin = 0.45, DaisHeightMax = 0.7, DaisTread = 0.45;
	int32 PitMin = 1, PitMax = 2;
	double PitRadiusMin = 2.4, PitRadiusMax = 3.4, PitDepthMin = 0.3, PitDepthMax = 0.45, PitRim = 1.4;
	int32 PlinthCount = 2;
	FVector PlinthSize = FVector(3.4, 0.9, 1.6);
	double PlinthRadiusMin = 13.5, PlinthRadiusMax = 17.0;
	int32 StumpMin = 2, StumpMax = 4;
	double StumpRadius = 0.55, StumpHeightMin = 0.5, StumpHeightMax = 1.1;
	bool bTerraces = true;
	int32 TerraceSteps = 4;
	double TerraceHeight = 0.8, TerraceTread = 0.42, TerraceInner = 26.2, TerraceHalfLength = 21.0;
};

/** Lumière et ambiance du moment (`lighting_peint` ou `lighting_jour` + `lighting_peint_jour`). */
struct BESTSLAYER_API FBSCourLook
{
	bool bDay = false;
	/** Astre (lune ou soleil) : rotation de Godot (tangage, lacet, roulis, degrés). */
	FVector StarRotationDeg = FVector(-40, 28, 0);
	FBSRadomeRgb StarColor;
	float StarEnergy = 1.f;
	float StarSoftDeg = 0.9f;
	FBSRadomeRgb AmbientColor;
	float AmbientEnergy = 0.18f;
	/** Contre-jour : suit la caméra, dessine le bord des silhouettes. */
	FBSRadomeRgb RimColor;
	float RimEnergy = 0.f;
	float RimElevationDeg = 12.f;
	/** Lumière du héros : au-dessus de lui, côté caméra (droite, haut, recul, m). */
	FBSRadomeRgb HeroColor;
	float HeroEnergy = 0.f;
	float HeroRange = 7.5f;
	FVector HeroOffset = FVector(0.6, 2.6, 2.2);
	FBSRadomeRgb BrazierColor;
	float BrazierEnergy = 0.f;
	float BrazierRange = 18.f;
	FBSRadomeRgb FocalColor;
	float FocalEnergy = 0.f;
	float FocalRange = 36.f;
	float CandleEnergy = 0.f;
	float GlowIntensity = 0.75f;
	float GlowThreshold = 1.05f;
	float SsaoRadius = 1.6f;
	float SsaoIntensity = 2.f;
	float Contrast = 1.12f;
	float Saturation = 1.f;
	float Exposure = 1.15f;
	FBSRadomeRgb FogColor;
	float FogDensity = 0.0065f;
	/** Sommet de la nappe basse, sous la cour (m). */
	float FogTopM = -1.5f;
	FBSRadomeRgb VolFogAlbedo;
	float VolFogAnisotropy = 0.55f;
	float VolFogLength = 56.f;
	/** Distance de la caméra où la brume commence (m). */
	float FogStartM = 0.f;
	/** Part de la brume volumétrique gardée (le jour l'allège : sinon les ombres portées y dessinent des rais). */
	float VolFogScale = 1.f;
	float VignetteAlpha = 0.42f;
};

/** Porte de forge du Contremaître au fond de la galerie Est (`boss_door`). */
struct FBSCourDoor
{
	bool bPresent = false;
	/** Milieu de la travée, le long de la galerie (m, 0 = axe de la cour). */
	double AlongM = 0.0;
	/** Seuil au nu du mur du fond et place de combat, devant (x de Godot, m). */
	double SillX = 39.3;
	double FightX = 23.6;
};

/** Disposition complète d'une des trois cartes. */
struct BESTSLAYER_API FBSCourLayout
{
	EBSCourPlace Place = EBSCourPlace::Nuit;
	FBSCourRules Rules;
	FBSCourLook Look;
	uint64 ReliefSeed = 0;
	TArray<FBSCourFeature> Features;
	/** Portes des vagues (`arena_waves.json > gate_points`, surcharge de la carte comprise). */
	TArray<FVector2D> GatePoints;
	/** Bord jouable annoncé aux vagues (`arena_half_size`) et marge d'évasion. */
	double ArenaHalf = 27.0;
	bool bGateSlabs = true;
	double SlabMinRadius = 18.0;
	/** Largeur, épaisseur (< 0,1 m : on marche dessus), profondeur. */
	FVector SlabSize = FVector(3.2, 0.06, 1.6);
	FBSRadomeRgb SlabTint;
	FBSRadomeRgb SlabInlay;
	FBSCourDoor Door;
	TArray<FVector2D> HeroSpawns;
	TArray<FVector2D> EnemySpawns;
	/** Observatoire : demi-côté intérieur des murs et socles ronds (centre, rayon, hauteur). */
	double ObsHalf = 24.0;
	TArray<FVector2D> ObsPlinths;
	double ObsPlinthRadius = 2.6;
	double ObsPlinthHeight = 0.6;

	bool IsObservatory() const { return Place == EBSCourPlace::Observatoire; }
	/** Demi-côté du carré jouable (nu intérieur des murs de collision, m). */
	double InnerHalf() const { return IsObservatory() ? ObsHalf : Rules.HalfSize; }

	/** Tire le relief pour une graine de relief (voir ReliefSeedOf). Sans effet sur l'observatoire. */
	void Generate(uint64 InReliefSeed);
	/** À appeler après Generate : retire l'élément de relief posé sur la sortie du boss ou sur sa place de combat. Rend le nombre retiré (0 presque toujours). */
	int32 ClearBossWay();
	/** Graine du relief d'une partie : flux « arena » de la graine maître (`ArenaLayout.arena_seed`). */
	static uint64 ReliefSeedOf(uint64 MasterSeed);

	/** Hauteur du sol sans les dais ni les obstacles : 0, négative dans un bassin (`ground_height`). */
	double GroundHeight(const FVector2D& P) const;
	/** Hauteur où l'on marche : bassins, dais et terrasses compris (obstacles exclus). */
	double WalkHeight(const FVector2D& P) const;
	/** Vrai si un corps de rayon Radius tient en P : dans les murs, hors des socles et des fûts. */
	bool IsOpen(const FVector2D& P, double Radius) const;
	/** Part (0 à 1) des cases ouvertes de côté Cell atteignables depuis le centre pour un corps de rayon Radius. */
	double ReachableRatio(double Cell, double Radius) const;
	/** Points de porte qui reçoivent une dalle gravée : au bord, sur sol plat (jamais au-dessus d'un bassin). */
	TArray<FVector2D> SlabPoints() const;
	/** Vrai si un corps de Radius (m) tient debout au niveau de la cour : pieds (1,2 m) à plat, rien qui monte de plus de 25 cm sous lui ; un creux au bord est permis. */
	bool CanStand(const FVector2D& P, double Radius) const;
	/** Place de combat du boss : devant la porte, sur la première aire libre où il tient debout, selon le relief tiré. */
	FVector2D BossEntry() const;

	/** Identifiant de `arena_maps.json` ; « astres_morts » pour l'observatoire. */
	static const TCHAR* MapIdOf(EBSCourPlace InPlace);
	/** Faux si l'identifiant n'est pas une de ces trois cartes. */
	static bool PlaceOf(const FString& MapId, EBSCourPlace& Out);

	/**
	 * Lit une carte. Arena, Waves, Maps, Grade : `arena_layout.json`, `arena_waves.json`, `arena_maps.json`,
	 * `arena_grade.json` aplatis ; Render : `Data/arena_render_cour.json` (observatoire : valeurs de sa scène Godot).
	 * Faux si une clé obligatoire manque (nommée dans OutErrors). Le relief se tire ensuite avec Generate.
	 */
	static bool Parse(EBSCourPlace InPlace, const FBSFlatJson& Arena, const FBSFlatJson& Waves, const FBSFlatJson& Maps,
		const FBSFlatJson& Grade, const FBSFlatJson& Render, FBSCourLayout& Out, TArray<FString>& OutErrors);
};

/** Réglages propres au rendu d'Unreal (`unreal/BestSlayer/Data/arena_render_cour.json`). */
struct BESTSLAYER_API FBSCourCalibration
{
	float ExposureEV = 0.3f;
	float StarLuxPerEnergy = 3.14f;
	float RimLuxPerEnergy = 3.14f;
	float HeroCdPerEnergy = 8.f;
	float BrazierCdPerEnergy = 14.f;
	float FocalCdPerEnergy = 60.f;
	float CandleCdPerEnergy = 6.3f;
	float SkyLightPerEnergy = 3.f;
	/** Un ciel de nuit capté est plus sombre que l'ambiante de Godot : ce gain en rend une part, sans blanchir les reflets (nuit, observatoire). */
	float NightSkyGain = 5.f;
	float DaySkyGain = 1.7f;
	/** Part du reflet de l'astre sur les surfaces : entier, il blanchit le sol à contre-jour (vers le sud). */
	float StarSpecular = 0.2f;
	/** Teinte de la SkyLight de jour : compense le bleu du ciel capté. */
	FLinearColor DaySkyTint = FLinearColor(1.2f, 1.f, 0.78f);
	/** Appoint sans ombre ni reflet, la nuit : il révèle les faces à l'ombre de l'astre (lux). */
	float NightFillLux = 2.2f;
	/** Le même, le jour : rebond chaud de la cour ensoleillée (lux). */
	float DayFillLux = 2.4f;
	/** Lueurs froides sans reflet au fond des galeries, la nuit (cd). */
	float GalleryCd = 280.f;
	/** Les mêmes de jour : rebond chaud de la cour ensoleillée sous les voûtes. */
	float DayGalleryCd = 120.f;
	/** Dernière lampe du registre des astres, repère du sud (cd) : la nuit seulement. */
	float LastStarCd = 1500.f;
	/** Contre-lumière des personnages, la nuit (lux) : sans elle, un ennemi à 10 m a la valeur du sol. Négatif : valeur commune. */
	float NightCharacterFillLux = 7.f;
	/** La même de jour. */
	float DayCharacterFillLux = -1.f;
	/** Ombres portées des huit braseros mobiles : coûteuses, et Godot n'en a pas. */
	bool bBrazierShadows = false;
	/** Hauteur de l'appoint sur l'horizon (degrés) : presque rasant, il touche les murs, peu le sol. */
	float FillElevationDeg = 14.f;
	float FogDensityScale = 10.f;
	float FogHeightFalloff = 0.2f;
	float VolumetricExtinctionScale = 1.f;
	float BloomScale = 1.f;
	/** Correction de lacet (degrés) des pièces de la porte de forge, si l’import les a tournées. */
	float DoorMeshYawDeg = 0.f;
	/** Lampe de secours du seuil si les pièces de la porte ne sont pas importées (cd). */
	float DoorSpillCd = 60.f;

	static FBSCourCalibration Parse(const FBSFlatJson& Json);
};
