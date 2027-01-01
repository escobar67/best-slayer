#pragma once

#include "CoreMinimal.h"
#include "Hero/Common/BSFlatJson.h"
#include "Hero/Control/BSHeroEntranceRules.h"
#include "Hero/Control/BSHeroPoseMath.h"

/** Réglage « Plans cinématiques » (Options > Jeu) : complet, réduit (mouvements courts, ni orbite ni secousse), désactivé. */
enum class EBSHeroShotMode : uint8 { Full, Reduced, Off };

/** Une secousse d'un plan : pic (degrés) à T, amorti en DecayS. */
struct BESTSLAYER_API FBSHeroShotShake
{
	float T = 0.f;
	float Amount = 0.f;
	float DecayS = 0.3f;
};

/** Plan d'une séquence : clés relatives au héros (yaw 0 = derrière, 90 = à droite, 180 = de face). */
struct BESTSLAYER_API FBSHeroShotPlan
{
	TArray<FBSHeroTrackKey> Keys;
	TArray<FBSHeroShotShake> Shake;
	/** Repère tourné comme la caméra du joueur (vrai) ou comme le héros. */
	bool bCameraFrame = false;
	float BlendInS = 0.f;
	float DriftDegS = 0.f;
	/** Retour à la caméra de jeu ; ReturnAtS négatif : à la dernière clé. */
	float ReturnAtS = -1.f;
	float ReturnS = 0.6f;

	bool IsValid() const { return Keys.Num() > 0; }
	float LastKeyS() const;
};

/** Image de caméra : mètres, champ de vision VERTICAL en degrés. Repère Unreal (X devant, Y droite, Z haut). */
struct BESTSLAYER_API FBSHeroShotView
{
	FVector PosM = FVector::ZeroVector;
	FBSPoseQuat Rot;
	float FovDeg = 74.f;
};

/** Valeurs d'un plan à un instant. */
struct BESTSLAYER_API FBSHeroShotValues
{
	float Yaw = 0.f, Elev = 10.f, Dist = 4.f, AimUp = 1.6f, AimFwd = 0.f, AimSide = 0.f, Follow = 0.f, Roll = 0.f, Fov = 74.f;
};

/** Étalonnage de la mort : l'image se désature et s'assombrit sur les bords. */
struct BESTSLAYER_API FBSHeroDeathGradeConfig
{
	bool bValid = false;
	float Saturation = 0.25f;
	float Vignette = 0.5f;
	FString Tint = TEXT("#1a1421");
	float TintMix = 0.25f;
	float FadeInS = 0.8f;
	float FadeOutS = 0.8f;
};

/** `feedback.json > sequence_camera` (réglages et plans communs) et `heroes/<id>.json > entrance > camera` (plans du héros). */
struct BESTSLAYER_API FBSHeroShotConfig
{
	float WallMarginM = 0.35f;
	float WallOutK = 4.f;
	float MinHeightM = 0.3f;
	float FollowK = 9.f;
	float CutDistM = 6.f;
	float InputReturnS = 0.3f;
	float ReducedAmount = 0.4f;
	float ReducedMaxBlendInS = 0.4f;
	float AllyMaxDistM = 14.f;
	float AllyWeight = 0.5f;
	float AllyFit = 0.9f;
	float AllyClearDeg = 0.f;
	float AllyYawK = 3.f;
	FBSHeroDeathGradeConfig Grade;
	FBSHeroShotPlan Solo[4];
	FBSHeroShotPlan Coop[4];

	void Load(const FBSFlatJson& Hero, const FBSFlatJson& Feedback);
	/** Plan à jouer ; faux : la caméra de jeu reste en place. */
	bool Resolve(EBSHeroPhase Phase, EBSHeroShotMode Mode, bool bCoop, FBSHeroShotPlan& Out) const;
};

/** Géométrie et raccords des plans (shot_rules.gd). Angles de repère : lacet Unreal, positif vers la droite. */
struct BESTSLAYER_API FBSHeroShotRules
{
	static constexpr float ElevMaxDeg = 84.f;
	/** Le raccord ne s'achève jamais avant le pas qui rend les commandes. */
	static constexpr float HoldBeforeLock = 0.999f;

	static FBSHeroShotValues Sample(const FBSHeroShotPlan& Plan, float T, const FBSHeroShotValues& Game);
	/** Mode réduit : ni orbite ni roulis, le reste ramené vers la caméra de jeu (Amount = part gardée). */
	static FBSHeroShotValues Reduce(const FBSHeroShotValues& Values, const FBSHeroShotValues& Game, float Amount);
	static FVector Forward(float YawDeg);
	static FVector Right(float YawDeg);
	static FVector AimPoint(const FVector& Anchor, float RefYawDeg, const FBSHeroShotValues& Values, const FVector& Follow);
	static FVector Orbit(const FVector& Aim, float RefYawDeg, float YawDeg, float ElevDeg, float Dist);
	static FBSPoseQuat Look(const FVector& From, const FVector& To, float RollDeg);
	/** Saut d'image entre deux vues qui se suivent : plus que ce qu'un dash ou un coup de souris peut faire. */
	static bool IsCut(const FBSHeroShotView& Before, const FBSHeroShotView& Now, float Dt);
	static FBSHeroShotView Blend(const FBSHeroShotView& A, const FBSHeroShotView& B, float W);
	/** Lacet (degrés, sens des plans) qui écarte la caméra d'un allié placé entre elle et le corps ; 0 si l'angle suffit. */
	static float AllyClearYaw(const FVector& CamDir, const FVector& AllyDir, float ClearDeg, float Prefer);
	/** Avance du raccord : vaut exactement 1 quand Remaining atteint 0, sans saut si Remaining raccourcit. */
	static float AdvanceBlend(float S, float Dt, float Remaining, float ReturnS);
	/** Secousse : X = lacet, Y = tangage (degrés), sans hasard. */
	static FVector2D ShakeOffset(const TArray<FBSHeroShotShake>& Events, float T, float Scale);
};

/** Ce que la caméra de séquence lit à chaque image. */
struct BESTSLAYER_API FBSHeroShotInput
{
	FVector HeroPosM = FVector::ZeroVector;
	/** Décalage du corps visuel pendant la séquence (monde, mètres). */
	FVector BodyOffsetM = FVector::ZeroVector;
	/** Bassin du mort par rapport à ses pieds simulés (monde, mètres) : le plan de mort cadre le corps où il est tombé. */
	bool bHasPelvis = false;
	FVector PelvisOffsetM = FVector::ZeroVector;
	float HeroYawDeg = 0.f;
	float CameraYawDeg = 0.f;
	/** Temps de la séquence du héros ; négatif : elle ne joue plus, la caméra compte seule. */
	float SequenceTimeS = -1.f;
	/** Verrou d'arrivée restant (s) ; 0 : commandes rendues. */
	float LockS = 0.f;
	bool bActing = false;
	bool bHasAlly = false;
	FVector AllyPosM = FVector::ZeroVector;
	/** Force des secousses (Options), 0 à 1. */
	float ShakeScale = 1.f;
	/** Caméra de jeu de cette image et ses termes de plan. */
	FBSHeroShotView GameView;
	FBSHeroShotValues GameValues;
};

/** Distance (m) du premier décor entre deux points, négative si rien. */
using FBSHeroShotTrace = TFunctionRef<float(const FVector& FromM, const FVector& ToM)>;

/**
 * Caméra des séquences du héros local (sequence_camera.gd) : arrivée, mort tenue, réapparition, relève, puis raccord
 * exact sur la caméra de jeu courante. À l'arrivée, la remise tombe pile sur le pas qui rend les commandes.
 */
class BESTSLAYER_API FBSHeroSequenceCamera
{
public:
	void Setup(const FBSHeroShotConfig& InConfig) { Config = InConfig; }
	/** Lit les plans du héros et s'en sert ; rend le nombre de séquences qui ont un plan (4 attendues). */
	int32 Load(const FBSFlatJson& Hero, const FBSFlatJson& Feedback);
	/** Séquence commencée. Faux : pas de plan (la caméra de jeu garde ou reprend l'image). */
	bool Begin(EBSHeroPhase InPhase, EBSHeroShotMode Mode, bool bCoop, const FBSHeroShotInput& In, FBSHeroShotTrace Trace);
	/** Héros relevé ou réapparu sans séquence : simple retour. */
	void OnRespawned();
	/** Image suivante ; vrai tant que la caméra de séquence a la main (la dernière image est la caméra de jeu). */
	bool Tick(float Dt, const FBSHeroShotInput& In, FBSHeroShotTrace Trace);
	/** Rend l'image tout de suite ; l'étalonnage de mort suit sa propre pente (HoldGrade). */
	void Cancel() { Phase = EBSHeroPhase::None; }
	/** Étalonnage de mort voulu à cette image, quel que soit le plan ou la caméra qui tient l'image. */
	void HoldGrade(bool bDead) { GradeTarget = bDead && Config.Grade.bValid ? 1.f : 0.f; }
	/** Couleurs rendues d'un coup (fin de partie). */
	void ClearGrade() { Grade = GradeTarget = 0.f; }
	bool IsGrading() const { return Grade > 0.f || GradeTarget > 0.f; }

	bool IsActive() const { return Phase != EBSHeroPhase::None; }
	EBSHeroPhase GetPhase() const { return Phase; }
	const FBSHeroShotView& GetView() const { return View; }
	/** Avancement du raccord vers la caméra de jeu, 0 à 1. */
	float GetHandoff() const { return FBSHeroEntranceRules::Curve(EBSHeroEase::InOut, S); }
	/** Force de l'étalonnage de mort, 0 à 1. */
	float GetGrade() const { return Grade; }
	const FBSHeroShotConfig& GetConfig() const { return Config; }

private:
	void Update(float Dt, const FBSHeroShotInput& In, FBSHeroShotTrace Trace);
	void ReturnIn(float Seconds);
	float Remaining(const FBSHeroShotInput& In) const;
	FBSHeroShotView ShotView(float Dt, const FBSHeroShotInput& In, FBSHeroShotTrace Trace);
	FVector AvoidWalls(const FVector& Aim, const FVector& Pos, const FVector& Anchor, float Dt, FBSHeroShotTrace Trace);

	FBSHeroShotConfig Config;
	FBSHeroShotPlan Plan;
	EBSHeroPhase Phase = EBSHeroPhase::None;
	bool bReduced = false;
	FBSHeroShotView View;
	FBSHeroShotView From;
	FVector StartAnchor = FVector::ZeroVector;
	FVector Follow = FVector::ZeroVector;
	float RefYawDeg = 0.f;
	float T = 0.f;
	float Since = 0.f;
	float S = 0.f;
	float DeadlineS = -1.f;
	float WallDistM = -1.f;
	float AllyYawDeg = 0.f;
	float Grade = 0.f;
	float GradeTarget = 0.f;
};
