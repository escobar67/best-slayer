#pragma once

#include "CoreMinimal.h"
#include "Hero/Common/BSFlatJson.h"
#include "Presentation/BSBossFraming.h"

/** Réglages du verrouillage de cible (`hero_controller.json > lock`, propres à Unreal), en m, degrés et secondes. */
struct BESTSLAYER_API FBSHeroLockConfig
{
	/** Section présente et complète ; faux : l'action ne fait rien. */
	bool bOn = false;
	/** Prise : portée et demi-angle autour du regard. Gardée un peu plus loin (KeepM). */
	float RangeM = 26.f;
	float KeepM = 30.f;
	float ConeDeg = 50.f;
	/** Cible derrière un mur : lâchée après ce temps. */
	float HiddenS = 1.2f;
	/** Cible abattue : on voit sa mort, puis la suivante est prise dans NextConeDeg. */
	float NextDelayS = 0.25f;
	float NextConeDeg = 80.f;
	/** Poids de la distance (part du score à RangeM) et avance d'un boss ou d'une élite. */
	float DistanceWeight = 0.6f;
	float BigBonus = 0.25f;
	/** Rotation : vivacité (1/s) et vitesse au plus (degrés/s), en mouvements réduits, contre un joueur, et à bout portant. */
	float TurnK = 11.f;
	float MaxDegS = 220.f;
	float CalmDegS = 110.f;
	float RivalDegS = 130.f;
	float NearM = 2.5f;
	float NearShare = 0.4f;
	/** Cible qui tourne autour du joueur : part de sa vitesse suivie d'avance, et vivacité de cette avance (1/s). */
	float FollowShare = 0.75f;
	float FollowK = 18.f;
	/** Tangage : bornes. Boss géant : BigPitchDeg au contact (BigNearM), où son cadrage relève l'image ; vers son corps, BigFarPitchDeg au plus, dès BigFarM. */
	float PitchMinDeg = -26.f;
	float PitchMaxDeg = 16.f;
	float BigPitchDeg = -9.f;
	float BigFarPitchDeg = 4.f;
	float BigNearM = 4.f;
	float BigFarM = 10.f;
	float BigHeightM = 4.f;
	/** Écart vertical laissé au joueur, et vitesse à laquelle il s'efface (1/s). */
	float LeanDeg = 12.f;
	float LeanK = 1.2f;
	/** Changement de cible : coup de souris (degrés de regard), coup de stick, délai entre deux. */
	float SwipeDeg = 11.f;
	float SwipeK = 5.f;
	/** Main au repos : sous PauseDegS pendant PauseS. Un geste ne sert qu'une fois ; il faut ce repos avant le suivant. */
	float PauseDegS = 30.f;
	float PauseS = 0.1f;
	/** Après un geste, la main revient au milieu du tapis : ce premier retour ne compte pas s'il part à moins de ReturnS du repos. */
	float ReturnS = 0.f;
	/** Lâcher à la souris : deux grands gestes distincts du même côté, sans voisine, à moins de ReleaseAgainS l'un de l'autre. */
	float ReleaseDeg = 26.f;
	float ReleaseAgainS = 0.9f;
	float StickOn = 0.7f;
	float StickOff = 0.35f;
	float StickReleaseS = 0.7f;
	float SwitchS = 0.22f;
	/** Personne à fixer : la caméra revient derrière le héros (vivacité 1/s, degrés/s au plus). */
	float HomeK = 7.f;
	float HomeDegS = 200.f;
	/** Tir et coups : ils visent la cible si elle est à moins de cet angle du centre (jamais contre un joueur). */
	float AimDeg = 14.f;
	/** Part gardée des secousses de caméra pendant le verrouillage. */
	float ShakeShare = 0.6f;

	void Load(const FBSFlatJson& Json, TArray<FString>& OutErrors);
};

/** Une cible possible, vue par la caméra de ce joueur. Positions en cm. */
struct FBSLockFoe
{
	int32 Id = 0;
	FVector At = FVector::ZeroVector;
	float HeightM = 1.8f;
	bool bBig = false;
	bool bRival = false;
	/** Rien entre la caméra et elle. */
	bool bSeen = true;
};

/** Ce que la caméra sait à cette image. Pivot : attache du bras (cm). */
struct FBSLockView
{
	FVector Pivot = FVector::ZeroVector;
	float YawDeg = 0.f;
	float PitchDeg = 0.f;
	float ShoulderCm = 0.f;
	/** Où regarde le héros. */
	float FacingDeg = 0.f;
	bool bCalm = false;
};

/** Gestes de cette image. */
struct FBSLockHands
{
	/** Touche enfoncée à l'instant, et tenue. */
	bool bPressed = false;
	bool bHeld = false;
	/** Molette ou touches : −1 à gauche, 1 à droite. */
	int32 Step = 0;
	/** Souris de l'image (degrés) et stick (−1 à 1), déjà dans le sens voulu par le joueur. */
	FVector2D Mouse = FVector2D::ZeroVector;
	FVector2D Stick = FVector2D::ZeroVector;
};

/**
 * Verrouillage de cible (G10), local à un joueur : il ne tourne que son regard, comme le ferait sa main. Pur : la scène
 * entre, le regard sort. Même mouvement à 30, 60 et 144 images/s.
 *
 *   Lock.Step(Config, Mode, bNext, Hands, View, Foes, Dt);
 *   if (Lock.IsTurning()) { SetControlRotation(Lock.GetPitch(), Lock.GetYaw()); }
 */
class BESTSLAYER_API FBSHeroLock
{
public:
	/** Ce qui vient de se passer, pour le son et le repère. */
	enum class EEvent : uint8 { None, Took, Switched, Lost, Homing };

	/** Mode : 0 appuyer, 1 tenir, 2 jamais. bNext : la suivante est prise à la mort de la cible. */
	EEvent Step(const FBSHeroLockConfig& C, int32 Mode, bool bNext, const FBSLockHands& Hands, const FBSLockView& View, const TArray<FBSLockFoe>& Foes, float Dt);
	void Release();

	/** Une cible est tenue. */
	bool IsOn() const { return Target != 0; }
	int32 GetTarget() const { return Target; }
	/** Personne à fixer : la caméra revient derrière le héros. Un geste du joueur l'arrête. */
	bool IsHoming() const { return bHoming; }
	/** GetYaw et GetPitch sont à appliquer. */
	bool IsTurning() const { return IsOn() || bHoming; }
	/** La cible vient de tomber et la suivante arrive : le regard ne bouge pas. */
	bool IsWaiting() const { return WaitS > 0.f; }
	float GetYaw() const { return Yaw; }
	float GetPitch() const { return Pitch; }
	/** 1 : bien tenue ; vers 0 : cachée, bientôt lâchée. */
	float GetGrip() const { return Grip; }

	/** Meilleure prise autour du regard, ou −1. */
	static int32 Best(const FBSHeroLockConfig& C, const FBSLockView& View, const TArray<FBSLockFoe>& Foes, float ConeDeg);
	/** Voisine de From à gauche (Way −1) ou à droite (1), dans la prise ; −1 s'il n'y en a pas. */
	static int32 Beside(const FBSHeroLockConfig& C, const FBSLockView& View, const TArray<FBSLockFoe>& Foes, int32 From, int32 Way);
	/** Regard (degrés) qui met Foe au centre de l'image, caméra à l'épaule comprise. */
	static void LookAt(const FBSHeroLockConfig& C, const FBSLockView& View, const FBSLockFoe& Foe, float& OutYawDeg, float& OutPitchDeg);

private:
	void Take(int32 Id, const FBSLockView& View);
	/** Gestes pendant le verrouillage : change de cible ou lâche. */
	EEvent Gesture(const FBSHeroLockConfig& C, const FBSLockHands& Hands, const FBSLockView& View, const TArray<FBSLockFoe>& Foes, int32 At, float Dt);
	/** Un nouveau geste de souris, et un seul : son sens, sinon 0. Le reste de ce geste ne compte plus. */
	int32 MouseWay(const FBSHeroLockConfig& C, float YawDeg, float Dt);
	/** Un geste vient de servir dans ce sens : le retour de la main ne sera pas pris pour un autre. */
	void NoteServed(const FBSHeroLockConfig& C, int32 Way);
	void Turn(const FBSHeroLockConfig& C, const FBSLockView& View, const FBSLockFoe& Foe, float Dt);
	/** Retour derrière le héros. */
	void Home(const FBSHeroLockConfig& C, const FBSLockHands& Hands, const FBSLockView& View, float Dt);

	int32 Target = 0;
	float Yaw = 0.f;
	float Pitch = 0.f;
	float Grip = 0.f;
	float HiddenS = 0.f;
	float WaitS = 0.f;
	float SwitchLeftS = 0.f;
	/** Geste de souris : cumul, prêt à compter, repos de la main ; grand geste resté sans voisine (sens et temps restant). */
	float Swipe = 0.f;
	bool bMouseReady = true;
	float MouseRestS = 0.f;
	/** Sens du dernier geste servi, temps qui reste pour en ignorer le retour, et chemin déjà fait dans l'autre sens (degrés). */
	int32 ServedWay = 0;
	float ServedS = 0.f;
	float BackDeg = 0.f;
	int32 AskedWay = 0;
	float AskedS = 0.f;
	/** Stick : revenu au centre depuis la prise ; poussé sans voisine depuis ce temps, −1 si cette poussée ne compte pas. */
	bool bStickReady = true;
	float StickS = -1.f;
	bool bHoming = false;
	float HomeYaw = 0.f;
	float Lean = 0.f;
	/** Écarts au regard voulu, ramenés à zéro sans rebond. */
	FBSCalmSpring YawOff;
	FBSCalmSpring PitchOff;
	/** Vitesse propre de la cible autour du joueur (degrés/s), lissée, et le regard voulu juste avant. */
	float Follow = 0.f;
	float LastWant = 0.f;
	bool bHasWant = false;
};
