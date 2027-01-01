#pragma once

#include "CoreMinimal.h"
#include "Animation/BSBodyGait.h"
#include "Animation/BSBodyMood.h"
#include "Animation/BSGestureTrack.h"

class FBSFlatJson;

/**
 * Corps vivant, logique pure (V4, V15, G3, G11) : par-dessus le clip choisi par l'animateur, des jambes qui suivent la vitesse
 * et la direction réelles, un buste qui garde son geste, des pieds tenus au sol, un bassin qui compense, la tête vers la
 * cible, le choc orienté des coups et le souffle. Tout est local et visuel : rien du gameplay n'est lu en retour, chaque
 * machine d'une partie en ligne calcule le sien. Repère du modèle : FBSPoseFrame.
 */

/** Ce que le clip en cours veut des jambes. */
enum class EBSBodyClip : uint8
{
	/** Attente ou course : l'allure prend tout le corps dès que ça bouge. */
	Loco,
	/** Geste : le buste au clip, les jambes à l'allure si le corps avance, au clip s'il est planté. Un état inconnu est ici. */
	Layered,
	/** Saut, ruée, chute, mort : le corps entier au clip, pieds libres. */
	Full,
};

/** Os et leur part, dans l'ordre parent → enfant. */
struct BESTSLAYER_API FBSBodyShares
{
	TArray<FString> Bones;
	TArray<float> Share;
};

/** Tenue par-dessus le clip : chaque os tourne autour de son attache, axes du corps. */
struct BESTSLAYER_API FBSBodyPostureConfig
{
	TArray<FString> Bones;
	/** Par os : penché en avant, tourné à droite, basculé à droite (degrés). */
	TArray<FVector> TurnDeg;
	/** Bassin : droite, avant, haut (m). */
	FVector ShiftM = FVector::ZeroVector;
	/** Par jambe, dans l'ordre de `legs` : le pied s'écarte à droite et en avant (m), talon levé (degrés) ; il reste au sol. Vide : les appuis du clip. */
	TArray<FVector> Feet;
	/** Genoux ouverts vers le dehors et vers le haut (longueurs de jambe) : un corps très bas ne les enfonce pas dans le sol. */
	FVector2D KneesLegs = FVector2D(0.0, 0.0);
	/** Corps repoussé sous cette tenue : un pied posé traîne au plus à cette distance (longueurs de jambe) ; négatif : il tient, puis fait un pas. */
	float DragLegs = -1.f;
	/** Montée et retour (s) ; tremblement du bassin (degrés). */
	float InS = 0.08f;
	float OutS = 0.2f;
	float ShakeDeg = 0.f;
	/** La tenue retombe d'elle-même après ce temps (s) au plus fort, même si son état dure ; négatif : tenue jusqu'au bout. */
	float HoldS = -1.f;
};

/** Réglages d'un personnage : `animation.json > body_motion > defaults`, puis `profiles > <id>` par-dessus. */
struct BESTSLAYER_API FBSBodyConfig
{
	struct FLegNames
	{
		FString Thigh, Shin, Foot, Toe;
	};

	bool bEnabled = false;
	TArray<FLegNames> Legs;
	/** Pattes d'un seul os : le balancement du clip est tourné vers le vrai déplacement et les bouts restent au sol. */
	struct FPaw
	{
		FString Bone;
		/** Appui au repos : droite et avant (m). */
		FVector2D HomeM = FVector2D(0.0, 0.0);
	};
	TArray<FPaw> Paws;
	/** Dans l'ordre de EBSBodyPosture ; sans os ni décalage : rien. */
	TArray<FBSBodyPostureConfig> Postures;
	/** Pièces qui pendent et se posent au sol sous une tenue : une boule de rayon RadiusM, à AlongM du début de l'os sur son axe, ne s'enfonce pas. */
	struct FRest
	{
		FString Bone;
		float AlongM = 0.f;
		float RadiusM = 0.f;
	};
	TArray<FRest> Floor;
	/** Clip joué sous la tenue de la deuxième attaque, à la place de attack_windup et attack ; vide : inchangé. */
	FString LateWindupClip;
	FString LateStrikeClip;
	/** Penché vers le déplacement d'un corps sans genoux (degrés à 3 m/s). */
	float TravelDeg = 0.f;
	/** Accessoires qui flottent à ses côtés, à pleine course : avancée (m) et penché (degrés). */
	float CarryForwardM = 0.f;
	float CarryPitchDeg = 0.f;
	FString Pelvis;
	/** Colonne : part du clip gardée par chaque os quand les jambes sont à l'allure. */
	FBSBodyShares Spine;
	FBSBodyShares Look;
	FBSBodyShares Hit;
	FBSBodyShares Breath;
	/** Morceaux de nom de clip : corps entier, et locomotion (le premier l'emporte). */
	TArray<FString> FullTokens;
	TArray<FString> LocoTokens;
	/** Clips joués sur leurs appuis malgré leur nom (nom exact) : les jambes suivent l'allure si le corps avance. */
	TArray<FString> LayeredClips;
	/** Gestes écrits par-dessus un clip (`gestes.json`), et axe de l'arme dans la main droite. */
	TArray<FBSGestureTrack> Tracks;
	FVector BladeAxis = FVector::ZeroVector;
	float NeckMaxDeg = 0.f;
	/** Pendant un geste écrit, et juste après, un bras ne tourne pas plus vite (degrés par seconde) ; 0 : libre. */
	float ArmMaxDegS = 0.f;

	/** Cycle de l'allure : clip du modèle, ou fichier de `Data/gaits/`. */
	FString GaitClip;
	FString GaitData;
	FBSBodyGaitConfig Gait;

	/** Vitesses (m/s) où l'allure commence et où elle a tout le poids ; montée et descente (s) ; attente pendant un geste (s). */
	float MoveMinMS = 0.35f;
	float MoveFullMS = 1.2f;
	float InS = 0.08f;
	float OutS = 0.16f;
	float ActionDelayS = 0.1f;
	/** Part du déport de marche prise par le bassin ; le buste reste face au geste. */
	float PelvisYaw = 0.6f;
	/** Fondu par inertie : × la durée demandée, et au moins (s). */
	float InertiaMult = 1.4f;
	float InertiaMinS = 0.09f;

	/** Pieds : pas de replacement au-delà de cette dérive (longueurs de jambe) ou de ce lacet, durée et hauteur du pas. */
	bool bFeet = true;
	float StepLegs = 0.26f;
	float StepYawDeg = 38.f;
	float StepS = 0.17f;
	float StepLiftLegs = 0.08f;
	float ContactLegs = 0.09f;
	/** Relief suivi (m), descente du bassin au plus (longueurs de jambe), pente suivie par la semelle (degrés). */
	float GroundMaxM = 0.4f;
	float DropLegs = 0.3f;
	float SlopeDeg = 25.f;

	/** Penché sur l'accélération (degrés par m/s², au plus) ; 0 : tenu ailleurs (héros). Tassement au freinage (m). */
	float LeanGain = 0.f;
	float LeanMaxDeg = 10.f;
	float BrakeDipM = 0.05f;

	/** Regard : lacet et tangage au plus (degrés), vitesse de suivi (1/s), part gardée pendant un geste. */
	float LookYawDeg = 60.f;
	float LookPitchDeg = 25.f;
	float LookRate = 7.f;
	float LookAction = 0.35f;

	/** Choc d'un coup : angle (degrés), raideur (1/s), amorti, recul du bassin (m). Coup fort : × HitHeavy. */
	float HitDeg = 9.f;
	float HitHeavy = 1.9f;
	float HitOmega = 17.f;
	float HitDamping = 0.42f;
	float HitPushM = 0.035f;
	/** Part de la bascule rigide d'origine gardée quand le corps encaisse par la colonne. */
	float HitRigid = 0.35f;

	/** Souffle : angle au repos (degrés), fréquence (Hz), × après l'effort ; balancement du bassin (m) et sa fréquence. */
	float BreathDeg = 1.1f;
	float BreathHz = 0.27f;
	float BreathEffort = 2.4f;
	float SwayM = 0.014f;
	float SwayHz = 0.11f;

	/** Prefix : « body_motion ». Faux si la section est absente ou coupée, ou si le profil n'existe pas. */
	static bool Load(const FBSFlatJson& Json, const FString& Prefix, const FString& Id, FBSBodyConfig& Out);
	/** Nom de clip → rôle. Inconnu : Layered. */
	EBSBodyClip Classify(const FString& Clip) const;
};

/** Sol sous un pied, lu par le moteur. */
struct BESTSLAYER_API FBSBodyGround
{
	bool bValid = false;
	/** Hauteur (cm) au-dessus des pieds de l'acteur, et normale (monde). */
	double HeightCm = 0.0;
	FVector Normal = FVector(0.0, 0.0, 1.0);
};

struct BESTSLAYER_API FBSBodyInput
{
	double Dt = 0.0;
	/** Corps debout (lacet seul, pieds de l'acteur) et maillage tel qu'il est posé (penché, recul) → monde, en cm. */
	FBSPoseBone Flat;
	FBSPoseBone Mesh;
	/** Vitesse de l'acteur (monde, cm/s) ; pour un ennemi, sa marche seule, sans la poussée d'un coup. */
	FVector Velocity = FVector::ZeroVector;
	/** Part voulue de chaque tenue. */
	float Postures[static_cast<int32>(EBSBodyPosture::Count)] = {};
	/** Sens du coup du sursaut (monde) ; nul : pris de face. */
	FVector FlinchPush = FVector::ZeroVector;
	bool bGround = true;
	/** Geste de riposte en cours : les pieds gardent leurs appuis, quels que soient les pas du clip emprunté. */
	bool bStance = false;
	/** Jambes (un bit par rang) que ce geste lève : elles suivent la pose. */
	int32 LooseLegs = 0;
	EBSBodyClip Kind = EBSBodyClip::Loco;
	/** Change à chaque nouveau clip ; durée du fondu demandée. */
	int32 ClipSerial = 0;
	double BlendS = 0.12;
	/** Coupe franche : le coup reçu d'un héros montre sa pose dans l'image même du choc, sans l'élan du geste d'avant. */
	bool bCut = false;
	/** Geste écrit de ce clip (rang dans FBSBodyConfig::Tracks, négatif : aucun) et temps du clip, qui continue après sa dernière image. */
	int32 Track = -1;
	double TrackS = 0.0;
	bool bLook = false;
	FVector LookAt = FVector::ZeroVector;
	TArray<FBSBodyGround> Ground;
	/** Change à chaque coup reçu ; sens du coup (monde), force (1 = léger). */
	int32 HitSerial = 0;
	FVector HitPush = FVector::ZeroVector;
	double HitPower = 1.0;
	/** 1 = corps vivant entier, 0 = clip seul (mise en scène). */
	double Weight = 1.0;
	double Seed = 0.0;
};

class BESTSLAYER_API FBSBodyPose
{
public:
	/** Relie les réglages au squelette. Faux si un os demandé manque : l'appelant garde l'ancien lecteur. Peut être rappelé en cours de route. */
	bool Bind(const FBSPoseSkeleton& InSkeleton, const FBSPoseFrame& InFrame, const FBSBodyConfig& InConfig);
	bool IsBound() const { return bBound; }
	/** Unités du modèle par mètre, si la taille du corps change en cours de route. */
	void SetUnits(double UnitsPerM) { Frame.UnitsPerM = UnitsPerM; }
	const TArray<FBSBodyLeg>& GetLegs() const { return Legs; }
	const FBSBodyConfig& GetConfig() const { return Config; }

	/** Clip → clip et allure mêlés, fondu par inertie. Avant toute retouche (mise en scène, penché). */
	void Blend(const FBSBodyInput& In, const FBSBodyGaitTable* Gait, TArray<FBSPoseBone>& Locals);
	/** Penché, regard, choc, souffle, puis bassin et pieds. Après les retouches. */
	void Plant(const FBSBodyInput& In, TArray<FBSPoseBone>& Locals);

	/** Contact de chaque pied (monde, cm) à la dernière image : point à sonder. */
	const TArray<FVector>& GetFeet() const { return FeetWorld; }
	/** Poids des jambes à l'allure, 0..1. */
	double GetLegWeight() const { return LegWeight; }
	bool IsStance(int32 Leg) const { return Feet.IsValidIndex(Leg) && Feet[Leg].bContact; }
	double GetPosture(EBSBodyPosture Which) const { return PostureNow[static_cast<int32>(Which)]; }
	const FBSBodyStride& GetStride() const { return Stride; }
	void Reset();

private:
	struct FFoot
	{
		/** But de cette image, repère debout : contact, orientation du pied, sens du genou. */
		FVector Want = FVector::ZeroVector;
		FBSPoseQuat Rot;
		FVector Knee = FVector::ZeroVector;
		bool bContact = false;
		bool bLocked = false;
		FVector Lock = FVector::ZeroVector;
		double LockYaw = 0.0;
		FVector Err = FVector::ZeroVector;
		double YawErr = 0.0;
		/** Pas de replacement : avancée 0..1, négatif = aucun. */
		double Step = -1.0;
		FVector StepFrom = FVector::ZeroVector;
		double StepYaw = 0.0;
		double Lift = 0.0;
		double Ground = 0.0;
		/** Appui gardé pendant un geste de riposte, son poids, et part du pied tenue au sol (0 : jambe levée par le geste). */
		FVector StandAt = FVector::ZeroVector, StandKnee = FVector::ZeroVector;
		FBSPoseQuat StandRot;
		double Stance = 0.0;
		double Held = 1.0;
		/** Écart demandé par les tenues (droite, avant : m ; talon levé : degrés), par-dessus l'appui. */
		FVector Spread = FVector::ZeroVector;
		/** Sens ajouté au genou par les tenues (repère du modèle). */
		FVector KneeAim = FVector::ZeroVector;
	};

	/** Écart d'un os laissé par un changement de clip. */
	struct FGap
	{
		FVector Axis = FVector::ZeroVector;
		double Angle = 0.0, AngleV = 0.0;
		FVector Dir = FVector::ZeroVector;
		double Dist = 0.0, DistV = 0.0;
	};

	FBSPoseSkeleton Skeleton;
	FBSPoseFrame Frame;
	FBSBodyConfig Config;
	bool bBound = false;
	TArray<FBSBodyLeg> Legs;
	int32 Pelvis = -1;
	/** Os au rythme de l'allure pendant un geste (jambes, bassin et ce qu'il porte hors colonne). */
	TArray<uint8> LowerBody;
	TArray<int32> SpineBones, LookBones, HitBones, BreathBones;

	/** Os d'un geste écrit : ceux qu'il tourne (parents d'abord), puis bras, avant-bras et main de chaque côté. */
	struct FTrackBones
	{
		TArray<int32> Turned;
		TArray<int32> Order;
	};
	TArray<FTrackBones> TrackBones;
	int32 ArmBones[2][3] = {{-1, -1, -1}, {-1, -1, -1}};
	/** Buste, cou, tête (−1 : absent), et pli de la tête sur le buste au repos. */
	int32 NeckBones[3] = {-1, -1, -1};
	FBSPoseQuat NeckRest;
	/** Bout d'une jambe avant le geste. High : hauteur du contact au-dessus du sol. */
	struct FHeldLeg
	{
		FVector End = FVector::ZeroVector, Knee = FVector::ZeroVector;
		FBSPoseQuat Rot;
		double High = 0.0;
	};
	/** Tampons de chaque image : rien n'est alloué pendant un geste. */
	TArray<FHeldLeg> HeldLegs;
	TArray<FVector> HeldTips, SmoothEnds;
	/** Bras à l'image précédente, repère du modèle ; vaut si bArmsSeen. */
	FBSPoseQuat ArmsSeen[2][3];
	bool bArmsSeen = false;
	/** Temps restant (s) où les bras restent retenus après un geste écrit, coupé ou fini. */
	double ArmsLateS = 0.0;

	struct FPaw
	{
		int32 Bone = -1;
		/** Bout de la patte dans l'os, et son appui au repos. */
		FVector Tip = FVector::ZeroVector;
		FVector Home = FVector::ZeroVector;
	};
	TArray<FPaw> Paws;
	/** Os de chaque tenue, dans l'ordre de ses réglages (−1 : absent de ce corps). */
	TArray<TArray<int32>> PostureBones;
	TArray<int32> FloorBones;
	/** Distance au plus (longueurs de jambe) où un pied traîne sous une tenue qui repousse le corps ; négatif : aucune. */
	double DragLegs = -1.0;
	double PostureNow[static_cast<int32>(EBSBodyPosture::Count)] = {};
	/** Temps passé au plus fort d'une tenue qui retombe d'elle-même. */
	double PostureHeld[static_cast<int32>(EBSBodyPosture::Count)] = {};
	/** Part des tenues encore portée : 1 en temps normal, rendue en douceur quand un geste entier commence. */
	double PostureShare = 1.0;
	double PosturePart = 0.0;
	double ShakeS = 0.0;

	bool bStarted = false;
	FVector2D Vel = FVector2D(0.0, 0.0); // droite, avant (m/s)
	FVector2D Accel = FVector2D(0.0, 0.0);
	double LegWeight = 0.0;
	double MovingS = 0.0;
	double Phase = 0.0;
	double Fold = 0.0;
	bool bBackward = false;
	FBSBodyStride Stride;
	bool bGaitReady = false;

	int32 SeenClip = 0;
	double GapS = 0.0;
	double GapT = 0.0;
	TArray<FGap> Gaps;
	TArray<FVector> FootGaps; // écart du bout de chaque pied au départ du fondu (gestes écrits)
	TArray<FBSPoseBone> Prev, PrevPrev;
	double PrevDt = 0.0;

	TArray<FFoot> Feet;
	TArray<FVector> FeetWorld;
	double Drop = 0.0;
	double FeetWeight = 0.0;
	FVector LastPos = FVector::ZeroVector;
	double LastYaw = 0.0;

	double LookYaw = 0.0, LookPitch = 0.0;
	int32 SeenHit = 0;
	FVector2D Hit = FVector2D(0.0, 0.0), HitV = FVector2D(0.0, 0.0), HitLag = FVector2D(0.0, 0.0);
	double Effort = 0.0;
	double BreathPhase = 0.0;
	double SwayPhase = 0.0;
	double Dip = 0.0;

	void BindTracks();
	void PlayTrack(const FBSBodyInput& In, TArray<FBSPoseBone>& Locals);
	/** Tête trop tournée : l'excès est rendu, moitié par le cou, moitié par la tête. */
	void EaseNeck(TArray<FBSPoseBone>& Locals) const;
	/** Bras retenus sous leur vitesse pendant un geste écrit et 0,25 s après : même coupé par une esquive, aucun membre ne saute. */
	void EaseArms(const FBSBodyInput& In, double Dt, TArray<FBSPoseBone>& Locals);
	/** Semelle : au sol, tenue comme Sole (corps) ; en l'air, la cheville garde son pli et le pied suit le tibia. */
	void SetSole(const FBSBodyLeg& Leg, const FBSPoseQuat& Sole, double High, TArray<FBSPoseBone>& Locals) const;
	FHeldLeg HeldLeg(const FBSBodyLeg& Leg, const TArray<FBSPoseBone>& Locals) const;
	void PlayHand(const FBSGestureHand& Hand, int32 Side, double Time, TArray<FBSPoseBone>& Locals) const;
	void Move(const FBSBodyInput& In, double Dt, const FBSBodyGaitTable* Gait);
	void MixGait(const FBSBodyInput& In, const FBSBodyGaitTable& Gait, TArray<FBSPoseBone>& Locals);
	void Smooth(const FBSBodyInput& In, double Dt, TArray<FBSPoseBone>& Locals);
	void AimFeet(const FBSBodyInput& In, double Dt, const FBSBodyGaitTable* Gait, const TArray<FBSPoseBone>& Locals);
	void TurnPaws(TArray<FBSPoseBone>& Locals) const;
	void StandOnPaws(const TArray<FVector>& Tips, TArray<FBSPoseBone>& Locals) const;
	void Posture(const FBSBodyInput& In, double Dt, TArray<FBSPoseBone>& Locals);
	void Upper(const FBSBodyInput& In, double Dt, TArray<FBSPoseBone>& Locals);
	void HoldFeet(const FBSBodyInput& In, double Dt);
	void Solve(const FBSBodyInput& In, double Dt, TArray<FBSPoseBone>& Locals);

	void Turn(TArray<FBSPoseBone>& Locals, int32 Bone, const FBSPoseQuat& Rot) const;
	void Shift(TArray<FBSPoseBone>& Locals, int32 Bone, const FVector& By) const;
	/** Penché en avant, tourné à droite, basculé à droite (degrés). */
	FBSPoseQuat Tilted(const FVector& Deg) const;
	static double YawOf(const FBSPoseBone& Flat);
};
