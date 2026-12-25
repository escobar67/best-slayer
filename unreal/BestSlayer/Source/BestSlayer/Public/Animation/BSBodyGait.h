#pragma once

#include "CoreMinimal.h"
#include "Hero/Control/BSHeroPoseMath.h"

class FBSFlatJson;

/**
 * Allure d'un corps sur pieds, logique pure. Les cycles de marche du jeu avancent tous moins vite que les corps (mesuré le
 * 24/12/2026 : Brèche 1,2 m/s de pas pour 5,9 m/s de course). Ici le clip ne donne plus que la forme du geste ; la cadence,
 * la longueur du pas et la durée d'appui viennent de la vitesse réelle, et le pied posé recule exactement à cette vitesse.
 */

/** Une jambe : indices dans le squelette, −1 = absent. Sans os de pied, le bout du tibia fait le contact. */
struct BESTSLAYER_API FBSBodyLeg
{
	int32 Thigh = -1;
	int32 Shin = -1;
	int32 Foot = -1;
	int32 Toe = -1;
	/** Point de contact dans le repère de son os (Toe, sinon Foot, sinon Shin), unités du modèle. */
	FVector Tip = FVector::ZeroVector;
	/** Longueur cuisse + tibia (unités du modèle). */
	double Length = 0.0;
	/** Avancée du contact au repos, pour un corps à plus de deux jambes ; 0 pour un bipède. */
	double Home = 0.0;

	bool IsValid() const { return Thigh >= 0 && Shin >= 0; }
	int32 ContactBone() const { return Toe >= 0 ? Toe : (Foot >= 0 ? Foot : Shin); }
};

/** Réglages d'allure (`animation.json > body_motion > … > gait`). Longueurs de pas en longueurs de jambe. */
struct BESTSLAYER_API FBSBodyGaitConfig
{
	/** Durée d'un cycle (s) à RefSpeedMS ; 0 = celle du clip. */
	float CycleS = 0.f;
	float RefSpeedMS = 5.f;
	/** Part de la vitesse prise par la cadence ; le reste allonge le pas. Bas = lourd. */
	float CadenceExp = 0.45f;
	/** Part du cycle où un pied est posé, au plus et au moins (la course raccourcit l'appui). */
	float Duty = 0.6f;
	float DutyMin = 0.24f;
	/** Recul maximal d'un pied posé, et décalage du milieu de l'appui (négatif = derrière le bassin). */
	float StrideLegs = 1.f;
	float CenterLegs = -0.1f;
	/** Hauteur du pied levé : × celle du clip, et au moins (longueurs de jambe). */
	float LiftMult = 1.f;
	float LiftMinLegs = 0.05f;
	/** Rebond du bassin × celui du clip ; écart des pieds × celui du clip. */
	float BobMult = 1.f;
	float WidthMult = 1.f;
	/** Cabrage et roulis du bassin et de la colonne × ceux du clip : un corps qui bondit dans son clip garde ses pattes au sol. */
	float TiltMult = 1.f;
	/** Corps qui flotte : jambes du clip telles quelles, à sa vitesse. */
	bool bHover = false;
};

/** Cadence et appui pour une vitesse donnée. */
struct BESTSLAYER_API FBSBodyStride
{
	/** Durée du cycle (s), part d'appui, recul du pied pendant l'appui (m) : StrideM = vitesse × Duty × CycleS. */
	double CycleS = 1.0;
	double Duty = 0.6;
	double StrideM = 0.0;

	static FBSBodyStride Solve(const FBSBodyGaitConfig& Cfg, double ClipS, double SpeedMS, double LegM);
};

/** Où en est un pied : phase du clip à lire, posé ou levé, avancée de l'appui ou du pas (0..1). */
struct BESTSLAYER_API FBSBodyFootPhase
{
	double Clip = 0.0;
	bool bStance = true;
	double T = 0.0;
};

/** Cycle de marche ou de course échantillonné une fois, avec le trajet de chaque pied. */
class BESTSLAYER_API FBSBodyGaitTable
{
public:
	struct FLeg
	{
		/** Contact, orientation du pied et sens du genou à chaque image (repère du modèle). */
		TArray<FVector> Tip;
		TArray<FBSPoseQuat> FootRot;
		TArray<FVector> Knee;
		/** Milieu de l'appui (phase 0..1) ; début et fin de l'appui dans le clip, comptés depuis ce milieu. */
		double Mid = 0.0;
		double In = 0.25;
		double Out = 0.25;
	};

	/** Frames : une boucle entière, dernière image = première. Faux si le cycle n'a pas de jambes lisibles. */
	bool Build(const FBSPoseSkeleton& Skeleton, const FBSPoseFrame& Frame, const TArray<FBSBodyLeg>& Legs,
		const TArray<TArray<FBSPoseBone>>& Frames, double InLengthS);

	bool IsValid() const { return Poses.Num() > 1; }
	double GetLengthS() const { return LengthS; }
	const TArray<FLeg>& GetLegs() const { return Tracks; }
	/** Pose locale de tout le corps à Phase (0..1, boucle). */
	void Sample(double Phase, TArray<FBSPoseBone>& Out) const;
	FVector TipAt(int32 Leg, double Phase) const;
	FBSPoseQuat FootAt(int32 Leg, double Phase) const;
	FVector KneeAt(int32 Leg, double Phase) const;
	/** Hauteur moyenne du bassin sur le cycle (unités du modèle). */
	double GetPelvisMean() const { return PelvisMean; }

	/** Phase du corps → phase du clip pour ce pied, l'appui ramené à Duty. */
	FBSBodyFootPhase Warp(int32 Leg, double Phase, double Duty) const;

private:
	TArray<TArray<FBSPoseBone>> Poses;
	TArray<FLeg> Tracks;
	double LengthS = 1.0;
	double PelvisMean = 0.0;

	void Split(double Phase, int32& A, int32& B, double& T) const;
};

/** Cycle écrit dans `Data/gaits/<nom>.json` : pas d'import, le clip se pose sur le squelette au premier usage. */
struct BESTSLAYER_API FBSBodyGaitFile
{
	double LengthS = 1.0;
	TArray<FString> Bones;
	/** Une ligne par image : x y z qx qy qz qw de chaque os. */
	TArray<TArray<float>> Rows;

	static FBSBodyGaitFile Read(const FBSFlatJson& Json);
	/** Images complètes ; Base donne les os que le fichier ne tient pas (doigts). Faux si un os ou une valeur manque. */
	bool Expand(const FBSPoseSkeleton& Skeleton, const TArray<FBSPoseBone>& Base, TArray<TArray<FBSPoseBone>>& Out) const;
};

namespace BSBodyMath
{
	/** Reste dans [0, 1). */
	BESTSLAYER_API double Wrap01(double X);
	/** Angle ramené dans [−π, π]. */
	BESTSLAYER_API double WrapPi(double X);
	BESTSLAYER_API double Smooth01(double X);
	/** Part du chemin faite en Dt vers une cible, à Rate (1/s) ; ne dépend pas de la cadence d'images. */
	BESTSLAYER_API double Follow(double Rate, double Dt);
	/** Vrai si les jambes marchent à reculons, Angle = déplacement par rapport au regard (rad) ; tient entre 80° et 100°. */
	BESTSLAYER_API bool Backward(bool bWas, double Angle);
	/**
	 * Écart laissé par un changement de clip, T s après : part de X0 à la vitesse V0 et s'éteint à BlendS sans à-coup
	 * (polynôme de degré 5, comme le nœud Inertialization d'Unreal). X0 ≥ 0.
	 */
	BESTSLAYER_API double Inertia(double X0, double V0, double BlendS, double T);
}
