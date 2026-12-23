#pragma once

#include "CoreMinimal.h"
#include "Hero/Common/BSFlatJson.h"

/** Lacet et tangage en degrés, convention d'Unreal : lacet 0 = +X, positif vers la droite ; tangage positif = haut. */
struct BESTSLAYER_API FBSAimAngles
{
	float YawDeg = 0.f;
	float PitchDeg = 0.f;
};

/** Réglages de visée (`hero_controller.json > aim`), en mètres et degrés comme dans les données. */
struct BESTSLAYER_API FBSHeroAimConfig
{
	/** Hauteur du départ de la visée (poitrine) au-dessus des pieds. */
	float OriginHeightM = 1.2f;
	/** Portée du rayon tiré du centre de l'écran. */
	float MaxRangeM = 80.f;
	/** Sous cette distance à l'horizontale, on vise dans l'axe de la caméra. */
	float MinPointM = 2.f;
	/** Zone posée au sol : jamais plus près. */
	float GroundMinM = 1.5f;

	/** Aide à la visée à la manette (`aim > assist`) ; bAssist faux : absente des données. */
	bool bAssist = false;
	float ConeDeg = 6.f;
	float AssistRangeM = 30.f;
	float TargetHeightM = 1.f;
	float SlowFactor = 0.55f;
	float PullDegS = 14.f;
	float MeleeSnapDeg = 10.f;
	float MeleeSnapRangeM = 4.5f;

	/** Lit `hero_controller.json` aplati ; une clé absente est nommée dans OutErrors. */
	void Load(const FBSFlatJson& Json, TArray<FString>& OutErrors);
};

/**
 * Règles pures de la visée au viseur fixe et de l'aide à la manette (aim_rules.gd, aim_assist_rules.gd). Le centre de
 * l'écran désigne un point ; le héros vise CE point depuis sa poitrine, ce qui corrige la parallaxe de la caméra à
 * l'épaule. Les distances d'une même fonction sont toutes dans la même unité (cm côté moteur).
 *
 * Exemple : AimFrom((0,0,120), (1000,0,120), (1,0,0), 200) → lacet 0, tangage 0 (droit devant).
 */
struct BESTSLAYER_API FBSHeroAimRules
{
	/** Angles pour viser Point depuis Origin ; un point trop proche à l'horizontale rend l'axe Fallback. */
	static FBSAimAngles AimFrom(const FVector& Origin, const FVector& Point, const FVector& Fallback, float MinDist);
	/**
	 * Distance le long du rayon où il passe à hauteur du milieu d'un corps touché à HitDist : viser ce point plutôt que la
	 * peau garde le coup dans l'axe du corps, même à bout portant. Bornée à l'épaisseur du corps.
	 */
	static float BodyDepth(const FVector& From, const FVector& Dir, const FVector& Center, float Radius, float HitDist);
	/** Direction unitaire d'un lacet et d'un tangage (inverse d'AimFrom). */
	static FVector Direction(const FBSAimAngles& Aim);
	/** Arrivée d'un tir de Reach vers Dir, jamais sous FloorZ + Clearance : un tir vers le sol s'arrête à son ras. */
	static FVector ClampAboveFloor(const FVector& Origin, const FVector& Dir, float Reach, float FloorZ, float Clearance);
	/** Distance à plat où un regard parti de Height touche un sol plat, bornée à [MinDist, MaxDist] ; vers le haut : MaxDist. */
	static float GroundDistance(float PitchDeg, float Height, float MinDist, float MaxDist);

	/** Angle (degrés) entre deux directions. */
	static float AngleDeg(const FVector& A, const FVector& B);
	/** Indice du point le plus proche du centre de l'écran, dans ConeDeg et MaxDist ; −1 sinon. */
	static int32 Pick(const FVector& CamPos, const FVector& CamDir, const TArray<FVector>& Points, float ConeDeg, float MaxDist);
	/** Vitesse de la caméra au stick : SlowFactor sur la cible, 1 au bord du cône et au-delà. */
	static float Slowdown(float OffAxisDeg, float ConeDeg, float SlowFactor);
	/** Écart (degrés) entre l'axe de la caméra et la direction de Point. */
	static FBSAimAngles ErrorTo(const FVector& CamPos, const FVector& CamDir, const FVector& Point);
	/** Collage de cette image (degrés) : ramène Error vers 0 à PullDegS au plus × Stick, sans jamais la dépasser. */
	static FBSAimAngles Pull(const FBSAimAngles& Error, float Stick, float PullDegS, float Dt);
	/** Lacet de mêlée aimanté vers l'ennemi le plus proche de l'axe (cône et portée bornés) ; ne touche jamais la caméra. */
	static float MeleeSnapYaw(const FVector& Origin, float AimYawDeg, const TArray<FVector>& Points, float ConeDeg, float MaxDist);
};
