#pragma once

#include "CoreMinimal.h"
#include "Hero/Common/BSFlatJson.h"

/** Réglages de la caméra du héros : `hero_controller.json > camera` et `feedback.json > hero_readability`. Mètres, degrés. */
struct BESTSLAYER_API FBSHeroCameraConfig
{
	float DistanceM = 3.9f;
	float PivotHeightM = 1.6f;
	float PitchDeg = -10.f;
	float ShoulderOffsetM = 1.1f;
	float ShoulderMarginM = 0.3f;
	float ShoulderK = 6.f;
	/** Sphère du bras à ressort et garde de l'objectif devant le décor. */
	float ProbeRadiusM = 0.25f;

	/** Recul en mêlée (`camera_crowd`) ; bCrowd faux : absent des données. */
	bool bCrowd = false;
	float CrowdRadiusM = 4.5f;
	float CrowdStart = 1.f;
	float CrowdFull = 4.5f;
	float CrowdExtraDistanceM = 1.5f;
	float CrowdExtraPitchDeg = 14.f;
	float CrowdShoulderCenter = 1.f;
	float CrowdRiseK = 6.f;
	float CrowdFallK = 0.8f;
	float CrowdHoldS = 0.5f;
	/** Déplacement (m) qui relance tout de suite la lecture des ennemis proches. */
	float RescanMoveM = 0.75f;

	void Load(const FBSFlatJson& Controller, const FBSFlatJson& Feedback, TArray<FString>& OutErrors);
};

/** Règles pures de la caméra du héros (hero_camera.gd, hero_readability.gd). Distances d'un appel : même unité. */
struct BESTSLAYER_API FBSHeroCameraRules
{
	/** Images entre deux lectures des ennemis proches (hero_readability.gd > SCAN_EVERY). */
	static constexpr int32 ScanEvery = 6;

	/** Décalage d'épaule voulu : Offset × Part, réduit pour garder Margin devant un mur à Free ; jamais négatif. */
	static float ShoulderTarget(float Offset, float Part, float Free, float Margin);
	/** Épaule de cette image : rentre d'un coup devant un mur, ressort en douceur. */
	static float ShoulderStep(float Current, float Target, float K, float Dt);
	/** Part de foule (0 à 1) autour du héros : somme des proximités (1 au contact, 0 au bord de Radius). */
	static float CrowdWeight(const FVector& Hero, const TArray<FVector>& Enemies, float Radius, float Start, float Full);
	/** Rapproche Current de Target : RiseK en montée, FallK en descente ; indépendant de la cadence. */
	static float Smooth(float Current, float Target, float RiseK, float FallK, float Dt);
	/** Vrai s'il faut relire les ennemis : toutes les Every images, ou dès que le héros a bougé de MoveDist. */
	static bool NeedsScan(int32 Frame, int32 Every, const FVector& LastPos, const FVector& Pos, float MoveDist);
	/** Tangage ajouté réellement possible sans que UserPitch + Add sorte de [MinDeg, MaxDeg]. */
	static float PitchAssist(float UserPitchDeg, float AddDeg, float MinDeg, float MaxDeg);
	/** Position de l'objectif gardée à Radius devant un obstacle touché à HitDist du pivot, sur l'axe Pivot → Lens. */
	static FVector GuardLens(const FVector& Pivot, const FVector& Lens, float HitDist, float Radius);
	/** Décalage d'écran raccourci pour garder Clearance devant un obstacle à Free dans sa direction. */
	static FVector2D LimitOffset(const FVector2D& Offset, float Free, float Clearance);
};

/** Recul de caméra en mêlée avec palier : recule vite, attend CrowdHoldS, revient lentement (pas de pompage). */
struct BESTSLAYER_API FBSHeroCrowdPull
{
	float Weight = 0.f;
	float BelowS = 0.f;
	void Step(float Target, const FBSHeroCameraConfig& Config, float Dt);
};

/** Réglages du plan d'ultime (`heroes/<id>.json > vfx > aaa > ult_camera`). Degrés de champ vertical, mètres, secondes. */
struct BESTSLAYER_API FBSHeroCastConfig
{
	bool bValid = false;
	float ZoomFovDeg = -12.f;
	float ZoomDistanceM = -1.4f;
	float SnapFovDeg = 9.f;
	float SnapDistanceM = 1.2f;
	float SnapS = 0.08f;
	float SettleS = 0.45f;
	float MaxHoldS = 0.6f;

	void Load(const FBSFlatJson& Hero);
};

/**
 * Plan d'ultime (cast_camera.gd) : la caméra se resserre pendant la préparation, est éjectée à la frappe, puis revient.
 * Current() : X = degrés de champ, Y = mètres de bras à AJOUTER.
 */
class BESTSLAYER_API FBSHeroCastCamera
{
public:
	void Begin(float InWindupS, const FBSHeroCastConfig& InConfig);
	/** Frappe : éjection puis retour, depuis le resserrement en cours. */
	void Release();
	void Cancel();
	/** Avance le plan ; une frappe jamais venue libère la caméra après MaxHoldS. */
	FVector2D Tick(float Dt);
	FVector2D Current() const;
	bool IsActive() const { return Phase != EPhase::Idle; }

private:
	enum class EPhase : uint8 { Idle, In, Out };
	EPhase Phase = EPhase::Idle;
	float Time = 0.f;
	float WindupS = 1.f;
	FVector2D From = FVector2D::ZeroVector;
	FBSHeroCastConfig Config;

	FVector2D OffsetIn(float AtS) const;
};
