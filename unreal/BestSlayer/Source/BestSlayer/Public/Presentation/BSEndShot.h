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
	/** Le héros a bougé (il retombe, il finit une ruée) : tout le plan le rejoint en douceur. */
	void Follow(const FVector& Feet, float Dt);
	/** Lacet ajouté au plan (degrés) pour contourner un boss ou un mur ; il s'installe avec le raccord. */
	void SetSwing(float Deg) { SwingDeg = Deg; }
	float GetSwing() const { return SwingDeg; }
	/** Hauteur ajoutée au plan (degrés) : passer au-dessus d'une dépouille qui entoure le héros. */
	void SetLift(float Deg) { LiftDeg = Deg; }
	float GetLift() const { return LiftDeg; }
	/** Part de la distance écrite (cadrage plus serré que Godot si < 1). */
	void SetReach(float Share) { ReachShare = FMath::Clamp(Share, 0.2f, 2.f); }
	/** Plan fixe : coupe franche vers la dernière clé, sans orbite ni dérive (option « Plans cinématiques : réduits »). */
	void SetStill(bool bOn) { bStill = bOn; }
	/** Le plan commence par une coupe au lieu d'un raccord : le trajet traverserait une dépouille. Les clés jouent quand même. */
	void SetCut(bool bOn) { bCut = bOn; }
	bool IsCut() const { return bCut || bStill; }
	/** Instant de la dernière clé (s). */
	float GetLastKey() const { return Keys.Num() > 0 ? Keys.Last() : 0.f; }
	/** Part du trajet Origin → Goal libre avant la boîte ; 1 sans obstacle, ou si Origin est déjà dedans et Goal dehors. */
	static float FreeShare(const FVector& Origin, const FVector& Goal, const FVector& BoxMin, const FVector& BoxMax);
	/** Part du trajet Origin → Goal libre avant une boule (un os d'une dépouille) ; 1 si elle est à l'écart ou touche déjà Origin. */
	static float FreePast(const FVector& Origin, const FVector& Goal, const FVector& Ball, float RadiusCm);
	/** Épaisseur d'un os, bornée pour que le héros collé à la dépouille reste dehors : les plans qui la traversent comptent encore. */
	static float BoneRadius(const FVector& Origin, const FVector& Bone, float RadiusCm);
	/**
	 * Part de l'image (0 à 1) mangée par une dépouille au premier plan : ses os devant le héros, projetés sur dix colonnes.
	 * Un corps à côté du trajet ne coupe pas la vue du héros, mais il remplit la moitié de l'écran.
	 */
	static float Foreground(const FPose& Pose, const TArray<FVector>& Bones, float RadiusCm);
	/**
	 * Pas à faire (cm, à plat) pour sortir d'une dépouille : le plus court des seize directions qui met Feet à RadiusCm de tous
	 * les points à hauteur d'homme. Nul s'il est déjà dehors, ou si aucune issue n'est à moins de 12 m. Open refuse un pas
	 * (un mur sur le chemin) : l'issue suivante est alors essayée.
	 */
	static FVector StepOut(const FVector& Feet, const TArray<FVector>& Points, float RadiusCm, TFunctionRef<bool(const FVector&)> Open);
	static FVector StepOut(const FVector& Feet, const TArray<FVector>& Points, float RadiusCm) { return StepOut(Feet, Points, RadiusCm, [](const FVector&) { return true; }); }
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
	float SwingDeg = 0.f;
	float LiftDeg = 0.f;
	float ReachShare = 1.f;
	bool bStill = false;
	bool bCut = false;
	FVector Anchor = FVector::ZeroVector;
	FPose From;
	float FromYaw = 0.f, FromElev = 0.f, FromDist = 400.f;

	static FVector Orbit(const FVector& Aim, float RefRad, float YawDeg, float ElevDeg, float DistCm);
};

/** Réglages de l'air (bloc « embers »), lus une fois : le nuage est redessiné à chaque image. */
struct BESTSLAYER_API FBSEndMotes
{
	int32 Count = 0;
	float LifeS = 3.5f;
	float RadiusCm = 250.f, HeightCm = 100.f, RiseCm = 50.f;
	float SpeedMin = 20.f, SpeedMax = 70.f;
	float SizeCm = 2.5f, ScaleMin = 0.5f, ScaleMax = 1.f;
	FLinearColor Tint = FLinearColor(0.f, 0.f, 0.f);
	bool bAsh = false;

	/** Look : bloc victory_stage ou defeat_stage. */
	void Load(const FBSVfxSheet& Look);
};

/** Air de la fin de partie, redessiné à chaque image : braises qui montent (victoire), cendres qui tombent (défaite). */
namespace BSEndFx
{
	/**
	 * TimeS : temps réel depuis le début ; le nuage est déjà vivant à 0. Power :
	 * éclat (braises) ou opacité (cendres). Sans hasard : la même image pour le même temps.
	 */
	BESTSLAYER_API void DrawMotes(FBSVfxMesh& Glow, FBSVfxMesh& Dust, const FBSEndMotes& Air, const FVector& Feet, float TimeS, float Power, const FVector& Eye, float EnergyRef);
}
