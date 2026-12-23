#pragma once

#include "CoreMinimal.h"
#include "Hero/Common/BSFlatJson.h"
#include "Hero/Control/BSHeroPoseMath.h"

/** Capsule qui repousse la cape : du haut de Bone à To (squelette au repos). Mètres. */
struct BESTSLAYER_API FBSHeroCapeCapsule
{
	FString Bone, To;
	float RadiusM = 0.08f;
	float BackM = 0.f;
};

/** Réglages `heroes/fantassin.json > cape`. */
struct BESTSLAYER_API FBSHeroCapeConfig
{
	bool bEnabled = false;
	/** Os de chaque chaîne, de la racine au bas. */
	TArray<TArray<FString>> Chains;
	TArray<float> JointStiffness;
	float EndLengthM = 0.1f;
	float RadiusM = 0.02f;
	float Stiffness = 1.f;
	float Drag = 0.4f;
	float Gravity = 2.f;
	float TeleportM = 2.f;
	TArray<FBSHeroCapeCapsule> Capsules;
	/** Flottement : traînée de course et rafales. */
	float FullSpeed = 7.f;
	float DragPerSpeed = 0.f;
	float GustHz = 0.7f;
	float IdleGust = 0.f;
	float RunGust = 0.f;
	float RunLift = 0.f;

	void Load(const FBSFlatJson& Hero);
};

/**
 * Cape vivante du Fantassin (cape_vivante.gd et le SpringBoneSimulator de Godot) : chaînes d'os à ressort simulées dans
 * le monde, en mètres. Même résultat que Godot à 60 images/s, stable aux autres cadences. Présentation seulement.
 */
class BESTSLAYER_API FBSHeroCape
{
public:
	/** Faux si la cape est coupée ou si le modèle n'a pas les os des chaînes. */
	bool Setup(const FBSPoseSkeleton& InSkeleton, const FBSPoseFrame& InFrame, const FBSHeroCapeConfig& InConfig, float InGustPhase);
	bool IsActive() const { return Chains.Num() > 0; }
	/**
	 * Avance la cape et écrit la rotation de ses os dans Locals. World : modèle → monde (mètres, donc échelle = mètres par
	 * unité du modèle).
	 */
	void Tick(float Dt, const FBSPoseBone& World, TArray<FBSPoseBone>& Locals);
	/** Repart de la pose animée (réapparition, changement de modèle). */
	void Reset() { bHasTails = false; }
	/** Bas de chaque articulation simulée (monde, mètres). */
	TArray<FVector> Tails() const;

private:
	struct FJoint
	{
		int32 Bone = -1;
		/** Direction (repère de l'os) et longueur (m) jusqu'à l'articulation suivante. */
		FVector Along = FVector::ZeroVector;
		double LengthM = 0.0;
		float Stiffness = 1.f;
		FVector Tail = FVector::ZeroVector;
		FVector Prev = FVector::ZeroVector;
	};
	struct FCapsule
	{
		int32 Bone = -1;
		FVector A = FVector::ZeroVector;
		FVector B = FVector::ZeroVector;
		double RadiusM = 0.0;
	};
	struct FCapsuleWorld
	{
		FVector A = FVector::ZeroVector;
		FVector B = FVector::ZeroVector;
		double RadiusM = 0.0;
	};

	void Step(float Dt, const FBSPoseBone& World, const TArray<FCapsuleWorld>& Walls, const FVector& Wind, TArray<FBSPoseBone>& Locals);
	FVector Wind(float Dt, const FBSPoseBone& World);
	FVector Push(const FVector& P, const TArray<FCapsuleWorld>& Walls) const;

	/** Mises à jour où la cape suit l'animation après une téléportation. */
	static constexpr int32 MuteUpdates = 3;

	FBSPoseSkeleton Skeleton;
	FBSPoseFrame Frame;
	FBSHeroCapeConfig Config;
	TArray<TArray<FJoint>> Chains;
	TArray<FCapsule> Capsules;
	double UnitsPerM = 100.0;
	FVector LastPos = FVector::ZeroVector;
	FVector Vel = FVector::ZeroVector;
	bool bHasPos = false;
	bool bHasTails = false;
	int32 Mute = 0;
	float TimeS = 0.f;
	float GustPhase = 0.f;
	float LastStep = 1.f / 60.f;
};

/**
 * Bras gauche du Fantassin tenu sous la cape (bras_sous_cape.gd) : bras et poignet bornés autour du repos, doigts
 * soudés ramenés vers la main détendue du modèle.
 */
struct BESTSLAYER_API FBSHeroCapeArm
{
	float ArmMaxDeg = 22.f;
	float WristMaxDeg = 25.f;
	/** Part de repos des doigts, 0 à 1. */
	float FingersRest = 0.85f;

	void Bind(const FBSPoseSkeleton& Skeleton);
	void Apply(const FBSPoseSkeleton& Skeleton, TArray<FBSPoseBone>& Locals) const;

private:
	int32 Arm = -1;
	int32 Hand = -1;
	FVector ArmAxis = FVector::ZeroVector;
	FVector HandAxis = FVector::ZeroVector;
	TArray<int32> Fingers;
};
