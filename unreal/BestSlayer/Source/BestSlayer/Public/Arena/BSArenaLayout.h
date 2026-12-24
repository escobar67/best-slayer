#pragma once

#include "CoreMinimal.h"

class FJsonObject;

/**
 * Forme et éclairage de base d'une arène, lus dans les JSON du jeu Godot (une seule source) :
 *  - `arena_fonderie.json` : cour (half), muret, socles, îlots, feux de forge, haut-fourneau, porte du boss, lumières ;
 *  - `arena_maps.json > maps > <id> > arena_overrides` : points d'apparition des vagues (gate_points).
 *
 * Tout est gardé dans le repère et les unités de Godot (mètres, Y vers le haut, nord = -Z).
 * La conversion vers Unreal (cm, Z vers le haut, nord = +X) passe par BSArenaSpace.
 */

/** Socle octogonal (sautable si assez bas). */
struct BESTSLAYER_API FBSArenaPlinth
{
	/** Centre au sol (x, z de Godot, m). */
	FVector2D Pos = FVector2D::ZeroVector;
	float Radius = 0.f;
	float Height = 0.f;
};

/** Îlot de props bas, avec collision (boîte). */
struct BESTSLAYER_API FBSArenaIsland
{
	FString Kind;
	/** Centre au sol (x, z de Godot, m). */
	FVector2D Pos = FVector2D::ZeroVector;
	/** Rotation autour de la verticale, en degrés, sens de Godot (`rot_deg`). */
	float RotDeg = 0.f;
	/** Taille de la boîte de collision (x, hauteur, z de Godot, m). */
	FVector Size = FVector::ZeroVector;
};

/** Règles d'implantation des îlots (`islands`), vérifiées par les tests. */
struct BESTSLAYER_API FBSArenaIslandRules
{
	float MinCenterDist = 0.f;
	float MaxCenterDist = 0.f;
	float MaxHeight = 0.f;
	float SpawnClear = 0.f;
	float MinPassage = 0.f;
};

/** Lumière ponctuelle de Godot (couleur sRGB, énergie et portée de Godot). */
struct BESTSLAYER_API FBSArenaLightSpec
{
	FLinearColor Color = FLinearColor::White;
	float Energy = 0.f;
	float RangeM = 0.f;
	/** Part des reflets (`light_specular`) : 1 = physique, 0 = lumière d'appoint sans reflet. */
	float Specular = 1.f;
};

/** Éclairage de base (`lighting_peint`, `alcoves`, `sky`). Valeurs de Godot, converties par l'acteur d'arène. */
struct BESTSLAYER_API FBSArenaLighting
{
	FLinearColor MoonColor = FLinearColor::White;
	float MoonEnergy = 0.f;
	/** Rotation de la lumière directionnelle de Godot (x, y, z en degrés, ordre YXZ). */
	FVector MoonRotationDeg = FVector::ZeroVector;
	/** Couverture nuageuse 0..1 (`sky.cover`) : règle la douceur des ombres de la lune. */
	float SkyCover = 0.f;
	FLinearColor AmbientColor = FLinearColor::Black;
	float AmbientEnergy = 0.f;
	float SkyEnergy = 0.f;
	FLinearColor SkyZenith = FLinearColor::Black;
	FLinearColor SkyHorizon = FLinearColor::Black;
	FLinearColor SkyGround = FLinearColor::Black;
	FBSArenaLightSpec Brazier;
	FBSArenaLightSpec Focal;
	FBSArenaLightSpec Alcove;
	/** Lueur de la porte du boss (remplace la lampe de son alcôve). */
	FBSArenaLightSpec Door;
	float FogDensity = 0.f;
	float FogHeight = 0.f;
	float FogHeightDensity = 0.f;
	float VolFogDensity = 0.f;
	FLinearColor VolFogAlbedo = FLinearColor::White;
	float VolFogAnisotropy = 0.f;
	float VignetteAlpha = 0.f;
	float GlowIntensity = 0.f;
	/** Ombres des feux et du haut-fourneau (`physique.local_shadows`) dès cette énergie de Godot. */
	bool bLocalShadows = false;
	float LocalShadowMinEnergy = 0.f;
};

/** Toute l'arène telle que le jeu Godot la construit (forme, apparitions, éclairage de base). */
struct BESTSLAYER_API FBSArenaLayout
{
	FName MapId;
	/** Demi-côté de la cour jouable : face intérieure du muret (m). */
	float Half = 0.f;
	float WallHeight = 0.f;
	float WallThickness = 0.f;
	/** Demi-côté utilisé par le gameplay (vagues, fuite) : `arena_overrides.arena_half_size`. */
	float GameplayHalf = 0.f;
	TArray<FBSArenaPlinth> Plinths;
	TArray<FBSArenaIsland> Islands;
	FBSArenaIslandRules IslandRules;
	/** Points d'apparition des vagues (x, z de Godot, m). */
	TArray<FVector2D> GatePoints;
	/** Départ du héros (x, z de Godot, m) : 9 m au sud, face à la porte de forge (`fonderie_arena.tscn > Player`). */
	FVector2D HeroStart = FVector2D(0, 9);
	/** Dalles gravées des points de porte du bord (`gate_slabs`) : posées à partir de ce rayon (m). Leurs cotes sont dans le modèle. */
	bool bGateSlabs = false;
	float SlabMinRadius = 18.f;
	/** Feux de forge : abscisses le long de chaque côté (m) et recul derrière la face du muret (m). */
	TArray<float> ForgeX;
	float ForgeZ = 0.f;
	float ForgeBaseHeight = 0.f;
	float ForgeLightHeight = 0.f;
	float ForgeLightForward = 0.f;
	/** Haut-fourneau : côté (0 sud, 1 est, 2 nord, 3 ouest) et travée ; -1 = absent. */
	int32 FurnaceSide = -1;
	int32 FurnaceBay = -1;
	float FurnaceWidth = 0.f;
	float FurnaceHeight = 0.f;
	float FurnaceLightHeight = 0.f;
	float FurnaceLightZ = 0.f;
	FLinearColor FurnaceMouthColor = FLinearColor::Black;
	/** Gueule (hauteur, m) et coulée de métal vers la cour (largeur, m ; s'arrête à `run_to` m de la face du muret). */
	float FurnaceMouthHeight = 1.8f;
	float FurnaceRunWidth = 0.45f;
	float FurnaceRunTo = 0.9f;
	/** Porte de forge du boss : côté, travée, profondeur derrière la face du muret (m) ; -1 = absente. */
	int32 BossDoorSide = -1;
	int32 BossDoorBay = -1;
	float BossDoorDepth = 0.f;
	/** Lampes des alcôves : hauteur sous l'arc et profondeur (m). */
	float AlcoveLightZ = 0.f;
	float AlcoveLightDrop = 0.f;
	FBSArenaLighting Lighting;

	/** Nombre de travées d'arcades par côté (même règle que `fonderie_decor.gd > bay_count`). */
	int32 BayCount() const;
	/** Largeur d'une travée (m). */
	float BayWidth() const { return Half * 2.f / FMath::Max(BayCount(), 1); }
};

/** Dimensions fixes des arcades de la Fonderie (`fonderie_decor.gd`, constantes), en m. */
namespace BSArenaDecor
{
	constexpr float Pier = 1.5f;
	constexpr float PierDepth = 1.8f;
	constexpr float PierZ = 1.6f;
	constexpr float Spring = 6.0f;
	constexpr float WallTop = 12.5f;
	constexpr float Alcove = 6.5f;
	constexpr int32 WantedBays = 6;
}

/** Repère de Godot (m, Y en haut, nord = -Z) → repère d'Unreal (cm, Z en haut, nord = +X). */
namespace BSArenaSpace
{
	/** Point de Godot (x, y, z en m) → point d'Unreal (cm). x de Godot → Y d'Unreal, -z → X, y → Z. */
	BESTSLAYER_API FVector ToUnreal(const FVector& Godot);
	/** Point au sol (x, z de Godot) à la hauteur y de Godot. */
	BESTSLAYER_API FVector GroundToUnreal(const FVector2D& GodotXZ, float GodotY = 0.f);
	/** Rotation de Godot autour de la verticale (degrés) → lacet d'Unreal (degrés). Le changement de main inverse le sens. */
	BESTSLAYER_API float YawToUnreal(float GodotYawDeg);
	/**
	 * Point exprimé dans le repère d'un côté de la cour (comme `fonderie_decor.gd > _side`) :
	 * x le long du mur, y vers le haut, z vers l'extérieur depuis la face intérieure du muret (m).
	 * Côté 0 = sud (+z de Godot), 1 = est (+x), 2 = nord (-z), 3 = ouest (-x).
	 */
	BESTSLAYER_API FVector SidePointGodot(int32 Side, float Half, const FVector& Local);
	/** Rotation de Godot (degrés autour de la verticale) du repère d'un côté. */
	BESTSLAYER_API float SideYawGodotDeg(int32 Side);
	/** Direction d'éclairage d'une DirectionalLight3D de Godot (rotation YXZ en degrés) dans le repère d'Unreal. */
	BESTSLAYER_API FVector GodotLightDirectionToUnreal(const FVector& RotationDeg);
	/** Couleur « #RRGGBB » des JSON (sRGB) → couleur linéaire ; faux si la chaîne ne se lit pas. */
	BESTSLAYER_API bool ParseHexColor(const FString& Hex, FLinearColor& Out);
	/** Douceur de l'ombre de la lune selon la couverture nuageuse (`arena_look.gd > moon_shadow_for_cover`), degrés. */
	BESTSLAYER_API float MoonShadowAngleForCover(float Cover);
}

/** Lit FBSArenaLayout dans les JSON et vérifie les règles de circulation (logique pure, testable sans monde). */
class BESTSLAYER_API FBSArenaLayoutLoader
{
public:
	/** Lit `arena_fonderie.json` et `arena_maps.json > maps > MapId` dans DataDir. */
	static bool Load(const FString& DataDir, FName MapId, FBSArenaLayout& Out, TArray<FString>& OutErrors);

	/** Lecture à partir des objets JSON déjà ouverts (pour les tests). MapEntry peut être nul (pas de points d'apparition). */
	static bool Parse(const TSharedPtr<FJsonObject>& Arena, const TSharedPtr<FJsonObject>& MapEntry, FName MapId,
		FBSArenaLayout& Out, TArray<FString>& OutErrors);
};

/** Un obstacle au sol, en polygone convexe (x, z de Godot, m). */
struct BESTSLAYER_API FBSArenaObstacle
{
	FString Name;
	TArray<FVector2D> Polygon;
	/** Hauteur au-dessus du sol (m). */
	float Height = 0.f;
};

/**
 * Circulation dans l'arène (logique pure) : obstacles en polygones, largeur des passages, accessibilité des points
 * d'apparition pour un corps d'un rayon donné (grille de 10 cm). Sert aux tests et au rapport de validation.
 */
class BESTSLAYER_API FBSArenaNavigation
{
public:
	explicit FBSArenaNavigation(const FBSArenaLayout& InLayout);

	const TArray<FBSArenaObstacle>& GetObstacles() const { return Obstacles; }

	/** Distance d'un point au bord du polygone (négative à l'intérieur). */
	static float SignedDistanceToPolygon(const FVector2D& P, const TArray<FVector2D>& Poly);
	/** Plus petite distance entre deux polygones convexes disjoints (0 s'ils se touchent ou se chevauchent). */
	static float PolygonDistance(const TArray<FVector2D>& A, const TArray<FVector2D>& B);

	/** Distance libre entre un point et le plus proche obstacle ou muret (m). */
	float Clearance(const FVector2D& P) const;

	/** Passage le plus étroit : entre deux obstacles, ou entre un obstacle et le muret (m), avec leurs noms. */
	float NarrowestPassage(FString& OutBetween) const;

	/**
	 * Accessibilité pour un corps de rayon Radius (m) : vrai si un chemin relie From à To sans approcher un obstacle
	 * ni le muret à moins de Radius. OutLength : longueur du chemin trouvé (m, approchée sur la grille).
	 */
	bool IsReachable(const FVector2D& From, const FVector2D& To, float Radius, float* OutLength = nullptr) const;

	/** Part de la cour où un corps de rayon Radius peut se tenir mais qu'il ne peut pas rejoindre depuis le centre (0..1). */
	float UnreachableShare(float Radius) const;

private:
	FBSArenaLayout Layout;
	TArray<FBSArenaObstacle> Obstacles;

	/** Grille : cellules libres pour Radius ; retourne la taille et l'origine. */
	void BuildGrid(float Radius, TArray<uint8>& OutFree, int32& OutN, float& OutCell, float& OutOrigin) const;
};
