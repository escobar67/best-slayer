#pragma once

#include "CoreMinimal.h"
#include "Hero/Control/BSHeroPoseMath.h"
#include "Vfx/BSVfxConfig.h"

/** Boîte d'un morceau de boss (Data/depouilles.json) : cm, pose de repos, échelle 1 du modèle. */
struct BESTSLAYER_API FBSRemainBox
{
	FVector Joint = FVector::ZeroVector;
	FVector Center = FVector::ZeroVector;
	FVector Half = FVector::ZeroVector;
	/** Lit `<boss>.<morceau>` ; faux s'il n'y est pas. */
	bool Load(const FBSFlatJson& Json, const FString& Boss, const FString& Piece);
};

/**
 * Un morceau arraché (boss_shatter.gd) : il part, tourne, rebondit, puis se couche sur sa face la plus large au lieu de
 * rester sur une pointe. Center : milieu de sa boîte ; Turn : rotation depuis la pose de repos. Tout en cm.
 */
struct BESTSLAYER_API FBSRemainPiece
{
	FVector Half = FVector(10, 10, 10);
	FVector Center = FVector::ZeroVector;
	FBSPoseQuat Turn;
	FVector Velocity = FVector::ZeroVector;
	FVector Axis = FVector(1, 0, 0);
	/** Vitesse de rotation (rad/s). */
	float Spin = 0.f;
	/** Corps du boss : il tombe droit et ne bascule pas. */
	bool bBody = false;
	bool bLanded = false;
	bool bRest = false;

	/** Demi-hauteur de la boîte telle qu'elle est tournée. */
	double HalfHeight() const;
	/** Avance de Dt ; vrai au premier contact avec le sol. */
	bool Step(float Dt, float GravityCm, double FloorZ, float Bounce, float Friction);

private:
	/** Rapproche du haut l'axe le plus mince, d'un angle d'au plus MaxRad ; vrai s'il y est. */
	bool LayFlat(double MaxRad);
	void StepOnce(float Dt, float GravityCm, double FloorZ, float Bounce, float Friction, bool& bHit);
};

/**
 * Attache de la chaîne à la main : place du premier maillon dans le repère de l'os qui le porte. Le maillon lui-même ne
 * peut pas servir de repère : la corde le repose à chaque image, elle se suivrait elle-même et resterait en l'air.
 */
struct BESTSLAYER_API FBSRopeGrip
{
	/** Axes (unitaires) et place de l'os porteur, en cm dans le monde. */
	struct FHolder
	{
		FVector At = FVector::ZeroVector;
		FVector X = FVector(1, 0, 0);
		FVector Y = FVector(0, 1, 0);
		FVector Z = FVector(0, 0, 1);
	};
	/** Retient la place de Link sous Holder, avant que la corde ne prenne la main. */
	void Take(const FHolder& Holder, const FVector& Link);
	/** Où est le premier maillon maintenant que l'os porteur a bougé. */
	FVector Where(const FHolder& Holder) const;

private:
	FVector Local = FVector::ZeroVector;
};

/** Chaîne qui retombe et se couche au sol (chaine_au_sol.gd) : corde de Verlet, le premier point suit la main. */
struct BESTSLAYER_API FBSRemainRope
{
	TArray<FVector> Points;

	/** Joints : articulations du poing au crochet, plus le bout. Cfg : bloc `chain_ground`. */
	void Start(const TArray<FVector>& Joints, const FBSVfxSheet& Cfg);
	void Step(const FVector& Hand, float Dt, double FloorZ);
	bool IsRunning() const { return Points.Num() > 1; }

private:
	TArray<FVector> Before;
	TArray<double> Lengths;
	float GravityCm = 1400.f, Drag = 0.5f, RadiusCm = 8.f, Friction = 0.6f;
	/** Vitesse la plus forte d'un maillon de côté (cm/s), et presque rien vers le haut ; 0 = libre, comme dans Godot. */
	double MostCmS = 0.0;
	int32 Iterations = 10;
	float Debt = 0.f;
	void StepOnce(const FVector& Hand, float Dt, double FloorZ);
};

namespace BSRemains
{
	/** Départ d'un morceau à Offset du cœur : vers l'extérieur et vers le haut (cm/s ; bornes en m/s). */
	BESTSLAYER_API FVector LaunchVelocity(const FVector& Offset, int32 Seed, const FVector2D& SpeedMS, const FVector2D& UpMS);
	/** Lumières d'un robot qui se coupe, U secondes après : Flicker coupures franches, puis extinction. */
	BESTSLAYER_API float LightLevel(float U, int32 Flicker, float FlickerS, float FadeS);

	/** Fumée qui s'échappe d'un moignon (`shatter > smoke`) ; K : part de sa durée déjà passée. */
	BESTSLAYER_API void Puff(FBSVfxSim& Sim, const FBSVfxConfig& Cfg, const FBSVfxSheet& Shatter, const FString& Row, const FVector& At, float K);
	/** Un morceau s'arrache : étincelles, ferraille et suie dans son élan. */
	BESTSLAYER_API void Tear(FBSVfxSim& Sim, const FBSVfxConfig& Cfg, const FBSVfxSignature& Look, const FVector& At, const FVector& Way);
	/** Fracas du Recycleur : cratère qui refroidit, dalles, souffle rasant. */
	BESTSLAYER_API void Crash(FBSVfxSim& Sim, const FBSVfxConfig& Cfg, const FBSVfxSheet& Shatter, const FVector& Ground, float LifeS);
	/** Ventre de la Mère-Crachat : gerbe visqueuse, coulures, puis tache mate au sol. */
	BESTSLAYER_API void Splash(FBSVfxSim& Sim, const FBSVfxConfig& Cfg, const FBSVfxSheet& Shatter, const FVector& Belly, const FVector& Ground, float LifeS);
	/** Un morceau touche le sol : poussière et éclats à sa taille. */
	BESTSLAYER_API void Thud(FBSVfxSim& Sim, const FBSVfxConfig& Cfg, const FBSVfxSignature& Look, const FVector& Ground, float SizeCm);
	/** Voile de fumée d'une dépouille qui se défait (`shatter > vanish`). */
	BESTSLAYER_API void Veil(FBSVfxSim& Sim, const FBSVfxConfig& Cfg, const FBSVfxSheet& Shatter, const FVector& Feet, int32 Index);
}
