#pragma once

#include "CoreMinimal.h"
#include "Hero/Common/BSFlatJson.h"
#include "Hero/Control/BSHeroPoseMath.h"

/** Capsule du corps qui repousse l'étoffe : du haut de Bone à To (squelette au repos). Mètres. */
struct BESTSLAYER_API FBSClothCollider
{
	FString Bone, To;
	float RadiusM = 0.08f;
	/** Nappe concernée (son nom ; vide : toutes), et de quel côté du membre elle doit rester : 1 derrière, -1 devant, 0 au
	 *  plus court. Au plus court, une cape que le bras frôle finit devant lui et n'en revient pas. */
	FString Sheet;
	int32 Way = 0;
	/** Largeur de toile soulevée de chaque côté de ce membre (m), en pente douce : sans elle, seule la chaîne touchée part et la
	 *  cape se plie en deux. 0 : le rond du membre seul. */
	float TentM = 0.f;
	/** Avec un côté imposé (`behind`, `ahead`) : plus loin que ça du mauvais côté, la toile n'est pas ramenée (m). */
	float DeepM = 0.45f;
};

/** Une chaîne d'os d'étoffe : ses os de haut en bas, et ses points au repos (gauche, derrière, haut ; mètres). */
struct BESTSLAYER_API FBSClothChain
{
	TArray<FString> Bones;
	TArray<FVector> Points;
};

/** Nappe : chaînes voisines deux à deux, tissu tendu entre elles. */
struct BESTSLAYER_API FBSClothSheet
{
	FString Name;
	TArray<FBSClothChain> Chains;
	/** La dernière chaîne est voisine de la première : l'étoffe fait le tour. */
	bool bClosed = false;
	/** Rappel vers la coupe d'origine, par os (1/s²). */
	TArray<float> Stiffness;
	/** Écart toléré entre deux chaînes voisines, en part de leur écart au repos. */
	float SpreadMin = 0.6f;
	float SpreadMax = 1.06f;
};

/** Vent de l'arène (`Data/etoffes.json > wind > <carte>`, sinon « default »). */
struct BESTSLAYER_API FBSClothWind
{
	FVector Dir = FVector(1.0, 0.0, 0.0);
	float SpeedMs = 0.f;
	float GustMs = 0.f;
	float GustS = 4.f;
	float UpdraftMs = 0.f;

	void Load(const FBSFlatJson& File, const FString& MapId);
	/** Vent (m/s) à l'instant TimeS : une rafale est une montée franche puis une longue retombée, jamais un va-et-vient. */
	FVector At(double TimeS, double Phase) const;
};

/** Quand relire le vent : l'arène est souvent posée après les héros. Tout de suite, puis chaque seconde ; s'arrête à l'arène trouvée. */
struct BESTSLAYER_API FBSWindWatch
{
	/** Vrai quand il faut chercher l'arène ; au plus Tries fois (hub, cartes d'essai : il n'y en a pas). */
	bool Due(float Dt)
	{
		WaitS -= Dt;
		if (Tries <= 0 || WaitS > 0.f) { return false; }
		--Tries;
		WaitS = 1.f;
		return true;
	}
	void Found() { Tries = 0; }

private:
	float WaitS = 0.f;
	int32 Tries = 8;
};

/** Étoffes d'un héros (`Data/etoffes.json > heroes > <id>`). */
struct BESTSLAYER_API FBSHeroClothConfig
{
	bool bEnabled = false;
	/** Le corps en place n'a pas encore sa cape (waiting) : ni os ni simulation, bras gauche libre. La fiche est gardée pour elle. */
	bool bWaiting = false;
	/** L'étoffe pend derrière le bras gauche (free_arm) : il garde ses gestes entiers. Faux : bridé sous le tissu (ArmMaxDeg). */
	bool bFreeArm = false;
	TArray<FBSClothSheet> Sheets;
	TArray<FBSClothCollider> Colliders;
	/** Clips dont la fin du geste fait claquer l'étoffe. */
	TArray<FString> WhipClips;
	float Gravity = 9.8f;
	float Damping = 2.f;
	float Drag = 1.f;
	float Lift = 1.f;
	float Ripple = 0.5f;
	float Inertia = 0.5f;
	float Billow = 1.f;
	float Whip = 1.f;
	float EchoS = 0.f;
	float HemWeight = 1.f;
	float ThicknessM = 0.02f;
	/** Écart le plus grand de chaque os à la verticale de sa coupe, toute la chaîne comprise (degrés), et part de côté. */
	float MaxSwingDeg = 100.f;
	float MaxSideDeg = 90.f;
	/** Part de ces bornes laissée au premier os, sous l'attache ; l'ourlet a tout. Moins de 1 : le haut ne se tord pas, le bas s'envole. */
	float TopShare = 1.f;
	/** Freinage du va-et-vient de gauche à droite (1/s). */
	float SideDamping = 0.f;
	/** Part du roulis du buste que la coupe suit : 1, l'étoffe est cousue au buste ; 0, elle pend du héros. */
	float Follow = 1.f;
	/** Part d'un virage que l'étoffe fait avec le héros ; le reste l'ouvre vers l'extérieur. */
	float TurnShare = 0.f;
	/** Le buste tourne sans l'étoffe jusque-là (foulées) ; au-delà (coup tournoyant) il l'emmène. Une demi-cape, loin de la
	 *  colonne, le veut petit : sinon le haut dépasse le bas et la toile se retourne. */
	float FreeYawDeg = 34.4f;
	/** Buste qui tournoie : l'étoffe est emmenée à cette allure au plus (rad/s). */
	float SpinRads = 14.f;
	/** Tenue de la nappe : 1, elle garde la largeur et les plis de sa coupe, face au dos du héros ; 0, chaque chaîne pend seule. */
	float Hold = 0.f;
	/** Largeur en plus à l'ourlet, en part de la coupe : la cape s'ouvre vers le bas. */
	float Fan = 0.f;
	/** Part de la torsion de la toile suivie par chaque os (0 à 1) : une cape fine en a besoin, sinon sa doublure perce quand elle
	 *  se gonfle ; une robe épaisse à plusieurs couches s'y froisse. */
	float Face = 0.f;
	/** Allure la plus forte d'un point, vue du héros (m/s) : 14 fait 23 cm par image à 60 images/s, l'œil suit encore. */
	float TipMs = 14.f;
	float TeleportM = 2.5f;

	void Load(const FBSFlatJson& File, const FString& HeroId);
	/** Tous les os que le modèle doit avoir. */
	TArray<FString> BoneNames() const;
};

/**
 * Étoffe vivante des héros : nappes de chaînes d'os tenues au corps par le haut, simulées dans le monde, en mètres. Pas
 * fixe de 1/120 s (même geste à 30 et à 144 images/s) ; longueurs exactes, écart borné entre chaînes voisines, corps et
 * sol infranchissables. Présentation seulement : ne lit ni n'écrit rien du jeu.
 */
class BESTSLAYER_API FBSHeroCloth
{
public:
	/** Faux si l'étoffe est coupée ou si le modèle n'a pas tous ses os (MissingBones les nomme). */
	bool Setup(const FBSPoseSkeleton& InSkeleton, const FBSPoseFrame& InFrame, const FBSHeroClothConfig& InConfig, float InPhase);
	bool IsActive() const { return Chains.Num() > 0; }
	const TArray<FString>& MissingBones() const { return Missing; }
	/**
	 * Avance l'étoffe et écrit la rotation de ses os dans Locals. World : modèle → monde (mètres). bWhip : un coup qui
	 * claque est en cours. bGrounded : le héros a les pieds au sol, dit par le personnage. Dt : temps réel écoulé, même long.
	 */
	void Tick(float Dt, const FBSPoseBone& World, const FBSClothWind& Wind, bool bWhip, bool bGrounded, TArray<FBSPoseBone>& Locals);
	/** Repart d'une étoffe déjà en place (réapparition, changement de modèle). */
	void Reset() { bStarted = false; }
	/** Points montrés (monde, mètres), chaîne après chaîne, attaches comprises. */
	TArray<FVector> Points() const;
	/** Plus grande pénétration d'un point dans le corps montré (m), pour les tests. */
	double DeepestM() const;

	static constexpr double StepS = 1.0 / 120.0;

private:
	struct FJoint
	{
		int32 Bone = -1;
		/** Direction au repos (repère de l'os) et longueur (m) jusqu'au point suivant. */
		FVector Along = FVector::ZeroVector;
		/** Même direction, dans le repère du modèle debout. */
		FVector Hang = FVector::ZeroVector;
		/** Bout de l'os sur la coupe, depuis le milieu des attaches de la nappe (m), et rotation de l'os au repos (modèle). */
		FVector Spot = FVector::ZeroVector;
		FVector Tip = FVector::ZeroVector;          // bout de l'os au repos (m)
		FVector Across = FVector::ZeroVector;       // travers de l'étoffe au repos, vers les voisines (repère de l'os)
		FBSPoseQuat Stand;
		double LengthM = 0.0;
		double Stiffness = 0.0;
	};
	struct FChain
	{
		int32 Sheet = 0;
		int32 Parent = -1;
		/** Premier point ; la chaîne en a Joints.Num() + 1. */
		int32 First = 0;
		TArray<FJoint> Joints;
		/** Attache au début et à la fin de l'image (repère centré sur le héros). */
		FVector AnchorA = FVector::ZeroVector;
		FVector AnchorB = FVector::ZeroVector;
		FBSPoseQuat TurnA;
		FBSPoseQuat TurnB;
		FVector AnchorVel = FVector::ZeroVector;
		/** Rotation du premier os quand le modèle est debout au repos, et penché du corps en trop (radians). */
		FBSPoseQuat Stand;
		double Tilt = 0.0;
	};
	/** Deux points voisins de chaînes voisines. */
	struct FLink
	{
		int32 A = 0;
		int32 B = 0;
		double MinM = 0.0;
		double MaxM = 0.0;
		/** Tient la largeur entre deux chaînes non voisines : pas de tissu direct entre elles. */
		bool bWide = false;
	};
	struct FCapsule
	{
		int32 Bone = -1;
		FVector A = FVector::ZeroVector;
		FVector B = FVector::ZeroVector;
		double RadiusM = 0.0;
		/** Nappe concernée, -1 : toutes. */
		int32 Sheet = -1;
		int32 Way = 0;
		double TentM = 0.0;
		double DeepM = 0.0;
		FVector StartA = FVector::ZeroVector;
		FVector StartB = FVector::ZeroVector;
		FVector EndA = FVector::ZeroVector;
		FVector EndB = FVector::ZeroVector;
		FVector NowA = FVector::ZeroVector;
		FVector NowB = FVector::ZeroVector;
	};

	void Place(const FBSPoseBone& World, const TArray<FBSPoseBone>& Locals);
	/** Oriente l'étoffe comme le héros, emmenée par un buste qui tournoie ; rend l'angle tourné depuis l'image d'avant. */
	double Face(const FBSPoseBone& World, double Seconds);
	void Start(const TArray<FBSPoseBone>& Locals, const FBSClothWind& Wind);
	void Step(double U, const FBSClothWind& Wind, bool bWhip);
	void Constrain();
	/** Direction de l'os J ramenée dans ses bornes : arrière, avant et côtés du héros. */
	FVector Bound(const FChain& Chain, int32 J, const FVector& Dir) const;
	/** Sort les os d'une chaîne du corps et du sol sans changer leur longueur. */
	void Settle(const FChain& Chain, TArray<FVector>& P, double GroundZ, int32 Tries) const;
	/** Déplacement qui sort P du corps ; nul s'il est dehors. */
	FVector PushOut(const FVector& P, int32 I, int32 J) const;
	FVector NormalAt(const FChain& Chain, int32 J) const;
	/** L'os tourné autour de lui-même pour que sa face suive celle de l'étoffe, lue entre ses deux voisines. */
	FBSPoseQuat Faced(const FBSPoseQuat& Turned, const FJoint& Joint, int32 I, const FVector& Down) const;
	/** ReachM : chemin le plus long d'un point montré depuis l'image d'avant (m), 0 sans limite. */
	void Write(double Blend, double ReachM, const FBSPoseBone& World, TArray<FBSPoseBone>& Locals);

	FBSPoseSkeleton Skeleton;
	FBSPoseFrame Frame;
	FBSHeroClothConfig Config;
	TArray<FChain> Chains;
	TArray<FLink> Links;
	TArray<FCapsule> Capsules;
	/** Rayon de chaque capsule pour chaque point (points x capsules). */
	TArray<double> Clear;
	/** Direction du dos du buste : ce qui est « derrière un bras », penché ou tourné compris. Au début et à la fin de l'image. */
	FVector Behind = FVector(0.0, -1.0, 0.0);
	FVector BehindA = Behind;
	FVector BehindB = Behind;
	/** Nappe de chaque point. */
	TArray<int32> SheetOf;
	TArray<FString> Missing;
	/** Points : position, position d'avant, vitesse (repère centré sur le héros, axes du monde). */
	TArray<FVector> X;
	TArray<FVector> Old;
	TArray<FVector> V;
	/** Points montrés, sortis du corps affiché ; puis tampons d'un pas, gardés pour ne rien allouer par image. */
	TArray<FVector> Seen;
	TArray<FVector> Before;
	TArray<FVector> Shoved;
	/** Voisins de chaque point sur les chaînes d'à côté (−1 : bord). */
	TArray<int32> SideA;
	TArray<int32> SideB;
	/** Vitesse du corps, une valeur par pas : l'étoffe la ressent EchoS plus tard. */
	TArray<FVector> BodyVel;
	int32 VelHead = 0;
	FVector Felt = FVector::ZeroVector;
	FVector Eased = FVector::ZeroVector;
	FVector FrameVel = FVector::ZeroVector;
	FVector LastPos = FVector::ZeroVector;
	/** Orientation du héros et sa droite (monde) ; part de son virage faite à chaque pas (radians). */
	FBSPoseQuat Heading;
	/** Pose moyenne du buste : son angle avec le héros (rad). */
	double Stance = 0.0;
	FVector Side = FVector(0.0, 1.0, 0.0);
	double SpinStep = 0.0;
	bool bWarming = false;
	double FloorZ = 0.0;
	double DebtS = 0.0;
	double TimeS = 0.0;
	double WaveTurns = 0.0;
	double Phase = 0.0;
	bool bStarted = false;
};
