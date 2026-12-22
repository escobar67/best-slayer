#pragma once

#include "CoreMinimal.h"
#include "Vfx/BSVfxTypes.h"

/**
 * Plan de caméra de la fin de partie, sans moteur (portage de `victory_stage.gd` et `shot_rules.gd`) : la caméra part de
 * la caméra de jeu, tourne autour du héros et vient le cadrer de face. Réglages : `feedback.json > victory_stage` ou
 * `defeat_stage`. Longueurs en cm, temps réel en secondes.
 */
class BESTSLAYER_API FBSEndShot
{
public:
	/** Pose de caméra ; FovDeg est vertical. */
	struct FPose
	{
		FVector Eye = FVector::ZeroVector;
		FVector Aim = FVector::ZeroVector;
		float FovDeg = 60.f;
	};

	/** Champs d'une clé du plan. */
	struct FValues
	{
		float Yaw = 0.f, Elev = 10.f, DistM = 4.f, AimUpM = 1.6f, AimSideM = 0.f;
		/** Négatif : aucune clé ne le donne, le champ de la caméra de jeu reste. */
		float Fov = -1.f;
	};

	/** Look : bloc entier. Feet et Facing : héros ; Eye, EyeDir, FovDeg : caméra de jeu à cet instant. */
	void Begin(const FBSVfxSheet& Look, const FVector& Feet, const FVector& Facing, const FVector& Eye, const FVector& EyeDir, float FovDeg);

	/** Pose à T secondes du début ; à 0, exactement celle de la caméra de jeu. */
	FPose At(float T) const;
	/** Clés interpolées, dérive lente après la dernière (lacet déjà mis du côté choisi). */
	FValues Sample(float T) const;
	/** Position d'une lumière [côté, hauteur, vers la caméra] (m) autour du héros. */
	FVector LampAt(const FVector& OffsetM, const FVector& Eye) const;
	const FVector& GetFeet() const { return Anchor; }
	/** Vrai si une caméra de cinéma est décrite (sinon la caméra de jeu reste). */
	bool HasShot() const { return Keys.Num() > 0; }

	/** Pas d'un obstacle : l'œil se rapproche aussitôt, s'éloigne en douceur. Renvoie la part de distance gardée. */
	static float EaseRoom(float Now, float Wanted, float Dt);

private:
	struct FTrackKey { float T = 0.f; float V = 0.f; int32 Ease = 0; };
	struct FTrack { TArray<FTrackKey> Points; float At(float T, float Fallback) const; };
	TArray<float> Keys;
	FTrack Yaw, Elev, Dist, Fov, AimUp, AimSide;
	float DriftDegS = 0.f;
	float BlendS = 1.2f;
	float MinHeightCm = 30.f;
	/** Sens de l'orbite : +1 comme écrit, −1 en miroir, pour ne jamais faire le grand tour. */
	float Side = 1.f;
	float RefYaw = 0.f;
	FVector Anchor = FVector::ZeroVector;
	FPose From;
	float FromYaw = 0.f, FromElev = 0.f, FromDist = 400.f;

	static FVector Orbit(const FVector& Aim, float RefRad, float YawDeg, float ElevDeg, float DistCm);
};

/** Air de la fin de partie, redessiné à chaque image : braises qui montent (victoire), cendres qui tombent (défaite). */
namespace BSEndFx
{
	/**
	 * Look : bloc victory_stage ou defeat_stage. TimeS : temps réel depuis le début ; le nuage est déjà vivant à 0. Power :
	 * éclat (braises) ou opacité (cendres). Sans hasard : la même image pour le même temps.
	 */
	BESTSLAYER_API void DrawMotes(FBSVfxMesh& Glow, FBSVfxMesh& Dust, const FBSVfxSheet& Look, const FVector& Feet, float TimeS, float Power, const FVector& Eye, float EnergyRef);
}
