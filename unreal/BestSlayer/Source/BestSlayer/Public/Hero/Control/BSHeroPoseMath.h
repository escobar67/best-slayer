#pragma once

#include "CoreMinimal.h"

/**
 * Rotation en quaternion pour la logique pure (les tests du cloud n'ont pas FQuat). Mêmes composantes et même ordre de
 * produit que FQuat : A * B applique B puis A. Le moteur convertit composante par composante.
 */
struct BESTSLAYER_API FBSPoseQuat
{
	double X = 0.0, Y = 0.0, Z = 0.0, W = 1.0;

	FBSPoseQuat() = default;
	FBSPoseQuat(double InX, double InY, double InZ, double InW) : X(InX), Y(InY), Z(InZ), W(InW) {}
	/** Rotation de Radians autour de Axis (unitaire). */
	static FBSPoseQuat AroundAxis(const FVector& Axis, double Radians);
	/** Plus petite rotation qui amène From sur To (unitaires). */
	static FBSPoseQuat Arc(const FVector& From, const FVector& To);
	/** Repère d'une caméra ou d'un os : Front = axe X, Top = axe Z (redressé). */
	static FBSPoseQuat LookAlong(const FVector& Front, const FVector& Top);
	/** Interpolation sur la sphère, par le plus court chemin. */
	static FBSPoseQuat Slerp(const FBSPoseQuat& A, const FBSPoseQuat& B, double T);
	/** Angle (radians) entre deux rotations. */
	static double Angle(const FBSPoseQuat& A, const FBSPoseQuat& B);

	FBSPoseQuat operator*(const FBSPoseQuat& B) const;
	FBSPoseQuat Inverse() const { return FBSPoseQuat(-X, -Y, -Z, W); }
	FBSPoseQuat Normalized() const;
	FVector Rotate(const FVector& V) const;
};

/** Placement d'un os : rotation, position, échelle uniforme. */
struct BESTSLAYER_API FBSPoseBone
{
	FBSPoseQuat Rot;
	FVector Pos = FVector::ZeroVector;
	double Scale = 1.0;

	/** Placement d'un enfant (Local) dans le repère de This. */
	FBSPoseBone Child(const FBSPoseBone& Local) const;
	FVector ToParent(const FVector& P) const { return Pos + Rot.Rotate(P * Scale); }
	FVector ToLocal(const FVector& P) const { return Rot.Inverse().Rotate(P - Pos) / Scale; }
	static FBSPoseBone Mix(const FBSPoseBone& A, const FBSPoseBone& B, double T);
};

/** Squelette : un parent avant ses enfants, −1 = racine. */
struct BESTSLAYER_API FBSPoseSkeleton
{
	TArray<FString> Names;
	TArray<int32> Parents;
	TArray<FBSPoseBone> Rest;

	int32 Num() const { return Names.Num(); }
	/** Os par nom, tel quel ou préfixé « mixamorig_ » (les données nomment « Hips ») ; −1 : absent. */
	int32 Find(const FString& Name) const;
	/** Placement d'un os dans le repère du modèle pour une pose locale donnée. */
	FBSPoseBone Global(const TArray<FBSPoseBone>& Locals, int32 Bone) const;
};

/** Repère du corps dans celui du modèle : droite, haut, devant (unitaires) et unités du modèle par mètre. */
struct BESTSLAYER_API FBSPoseFrame
{
	/** Maillages du jeu : devant = +Y, droite = −X, haut = +Z. */
	FVector Right = FVector(-1.0, 0.0, 0.0);
	FVector Up = FVector(0.0, 0.0, 1.0);
	FVector Forward = FVector(0.0, 1.0, 0.0);
	double UnitsPerM = 100.0;

	/** Direction des données (x droite, y haut, z devant) dans le repère du modèle, sans unité. */
	FVector Dir(const FVector& V) const { return Right * V.X + Up * V.Y + Forward * V.Z; }
	/** Point ou décalage en mètres (x droite, y haut, z devant) → unités du modèle. */
	FVector Metres(const FVector& V) const { return Dir(V) * UnitsPerM; }
};

/**
 * Retouche d'une pose par cibles (pose_builder.gd) : où sont les mains et les pieds, vers où penche le buste. Os visé
 * absent du modèle : l'opération est ignorée.
 */
class BESTSLAYER_API FBSPoseBuilder
{
public:
	FBSPoseBuilder(const FBSPoseSkeleton& InSkeleton, const TArray<FBSPoseBone>& InLocals) : Skeleton(InSkeleton), Locals(InLocals) {}

	/** Position d'un os (unités du modèle) dans la pose en cours ; origine si l'os est absent. */
	FVector Position(const FString& Bone) const;
	void MoveTo(const FString& Bone, const FVector& At);
	/** Tourne l'os pour que Bone → Child pointe vers Dir. */
	void Aim(const FString& Bone, const FString& Child, const FVector& Dir);
	void Turn(const FString& Bone, const FVector& Axis, double Radians);
	/** Cinématique inverse à deux os : End amené sur Target, coude ou genou tiré vers Pole. */
	void Reach(const FString& Root, const FString& Mid, const FString& End, const FVector& Target, const FVector& Pole);

	const TArray<FBSPoseBone>& GetLocals() const { return Locals; }

private:
	void RotateGlobal(int32 Bone, const FBSPoseQuat& Rot);

	const FBSPoseSkeleton& Skeleton;
	TArray<FBSPoseBone> Locals;
};

/** Bornes d'un membre (bras_sous_cape.gd). */
struct BESTSLAYER_API FBSPoseLimits
{
	/**
	 * Ramène l'axe Axis (repère de l'os) à MaxRad au plus de sa direction au repos ; la torsion est gardée. Rend l'écart
	 * avant bornage (radians).
	 */
	static double ClampSwing(FBSPoseQuat& Rot, const FBSPoseQuat& RestRot, const FVector& Axis, double MaxRad);
};
