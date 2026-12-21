#pragma once

#include "CoreMinimal.h"

/**
 * Variété des corps et poids des attaques ennemies, logique pure (portage de crowd_variety.gd, enemy_variety.gd et
 * attack_weight_model.gd). Réglages : `assets/data/feedback.json > crowd_variety` et `> enemy_weight`.
 * Aucun tirage dans le hasard de partie : la variété vient d'un hachage de l'identifiant de l'instance.
 * Repère des poses : celui du modèle Godot (−Z = devant, +X = droite, +Y = haut) ; le présentateur le convertit.
 */

/** `feedback.json > crowd_variety` (Enabled faux = ancien comportement, aucune variété). */
struct BESTSLAYER_API FBSCrowdVarietyConfig
{
	bool bEnabled = false;
	/** loops : vitesse de lecture 1 ± RateJitter (idle, move, hit, death), départ des boucles décalé. */
	float RateJitter = 0.f;
	bool bPhaseOffset = true;
	/** flinch : ressort angulaire du coup reçu. */
	bool bFlinch = false;
	float Kick = 0.f;
	float HeavyKick = 0.f;
	float Stiffness = 160.f;
	float HeavyStiffness = 160.f;
	float Damping = 0.45f;
	float MaxDeg = 40.f;
	float TelegraphMult = 0.25f;
	float HeavyStepM = 0.f;
	float StepReturn = 6.f;
	/** strike : manière de frapper (enroulement du buste, profondeur de l'armement). */
	bool bStrike = false;
	float TwistMinDeg = 0.f;
	float TwistMaxDeg = 0.f;
	float FollowThrough = 0.6f;
	float DepthMin = 1.f;
	float DepthMax = 1.f;
	float StrikeSnap = 30.f;
	float StrikeSmooth = 10.f;
};

/** `feedback.json > enemy_weight` : défauts recouverts par le type (attack_weight_model.gd > config_for). */
struct BESTSLAYER_API FBSAttackWeightConfig
{
	bool bEnabled = false;
	float LeanBackDeg = 0.f;
	float CrouchM = 0.f;
	float StrikeLeanDeg = 0.f;
	float RecoverLean = 0.7f;
	float RecoverHold = 0.35f;
	float RecoverRate = 1.f;
	float Smooth = 14.f;
	float StrikeSnap = 40.f;
	float HitHoldS = 0.f;
	float WindupTremble = 0.f;
	float TrembleM = 0.03f;
};

/** Pose cible du poids d'une attaque : penché (rad, + = vers l'avant), accroupi (m), tremblement (0..1). */
struct BESTSLAYER_API FBSWeightPose
{
	float Lean = 0.f;
	float Crouch = 0.f;
	float Tremble = 0.f;
};

/** Manière de frapper d'une instance : Side (+1 droitier, −1 gaucher), Twist (rad), Depth (× armement). */
struct BESTSLAYER_API FBSStrikeStyle
{
	float Side = 1.f;
	float Twist = 0.f;
	float Depth = 1.f;
};

/** Élan d'un coup reçu : Spin (rad/s ; X = tangage, + = buste en arrière ; Y = roulis, + = vers la gauche), Step (m). */
struct BESTSLAYER_API FBSFlinchKick
{
	FVector2D Spin = FVector2D(0.0, 0.0);
	FVector Step = FVector::ZeroVector;
	bool bSoft = false;
};

namespace BSCrowdVariety
{
	/** Valeur stable dans [0, 1) pour l'instance Id et le canal Salt (même hachage que crowd_variety.gd > unit). */
	BESTSLAYER_API float Unit(int64 Id, int64 Salt);
	/** Valeur stable dans [-1, 1). */
	BESTSLAYER_API float Signed(int64 Id, int64 Salt);

	/** Multiplicateur de vitesse de Clip (idle, move, hit, death seulement ; jamais préparation ni coup). */
	BESTSLAYER_API float RateMult(const FBSCrowdVarietyConfig& Cfg, int64 Id, const FString& Clip);
	/** Départ (s) d'une boucle (idle, move) de durée Length pour l'instance Id ; 0 sinon. */
	BESTSLAYER_API float LoopStart(const FBSCrowdVarietyConfig& Cfg, int64 Id, const FString& Clip, float Length);

	BESTSLAYER_API FBSStrikeStyle StrikeStyle(const FBSCrowdVarietyConfig& Cfg, int64 Id);
	/** Lacet du buste (rad) : enroulé pendant la préparation, déroulé au coup, retour pendant la récupération. */
	BESTSLAYER_API float StrikeYaw(const FBSStrikeStyle& Style, const FBSCrowdVarietyConfig& Cfg, int32 Phase, float T);

	/** PushLocal : du frappeur vers l'ennemi, repère du modèle. Telegraph : pendant la préparation ou le coup. */
	BESTSLAYER_API FBSFlinchKick FlinchKick(const FBSCrowdVarietyConfig& Cfg, const FVector& PushLocal, bool bHeavy, bool bTelegraph);
	/** Un pas du ressort amorti (Euler semi-implicite en sous-pas de 1/120 s) ; angle borné à MaxDeg. */
	BESTSLAYER_API void FlinchStep(const FBSCrowdVarietyConfig& Cfg, FVector2D& X, FVector2D& V, float Dt, bool bSoft);
}

namespace BSAttackWeight
{
	/** Pose cible pour la phase (ordre de EBSEnemyPhase) avancée de T (0..1). */
	BESTSLAYER_API FBSWeightPose Pose(int32 Phase, float T, const FBSAttackWeightConfig& Cfg);
	/** Vitesse du clip `attack` pendant la récupération (geste lourd), bornée 0,2 – 2. */
	BESTSLAYER_API float RecoverRate(const FBSAttackWeightConfig& Cfg);
}
