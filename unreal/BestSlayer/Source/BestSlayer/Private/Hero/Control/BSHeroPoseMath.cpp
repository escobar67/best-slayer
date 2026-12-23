#include "Hero/Control/BSHeroPoseMath.h"

#include <cmath>

namespace
{
	double PoseDot(const FBSPoseQuat& A, const FBSPoseQuat& B)
	{
		return A.X * B.X + A.Y * B.Y + A.Z * B.Z + A.W * B.W;
	}

	/** Angle (radians) entre deux vecteurs, exact aussi près de 0. */
	double PoseAngle(const FVector& A, const FVector& B)
	{
		return std::atan2(FVector::CrossProduct(A, B).Size(), FVector::DotProduct(A, B));
	}
}

FBSPoseQuat FBSPoseQuat::AroundAxis(const FVector& Axis, double Radians)
{
	const double S = std::sin(Radians * 0.5);
	return FBSPoseQuat(Axis.X * S, Axis.Y * S, Axis.Z * S, std::cos(Radians * 0.5));
}

FBSPoseQuat FBSPoseQuat::Arc(const FVector& From, const FVector& To)
{
	const FVector N = FVector::CrossProduct(From, To);
	if (N.Size() >= 0.00001)
	{
		return AroundAxis(N.GetSafeNormal(), PoseAngle(From, To));
	}
	if (FVector::DotProduct(From, To) > 0.0)
	{
		return FBSPoseQuat();
	}
	// Demi-tour : n'importe quel axe perpendiculaire convient
	const FVector Any = std::fabs(From.Z) < 0.9 ? FVector(0.0, 0.0, 1.0) : FVector(1.0, 0.0, 0.0);
	return AroundAxis(FVector::CrossProduct(From, Any).GetSafeNormal(), 3.14159265358979);
}

FBSPoseQuat FBSPoseQuat::LookAlong(const FVector& Front, const FVector& Top)
{
	const FVector AxisX = Front.GetSafeNormal();
	FVector AxisY = FVector::CrossProduct(Top, AxisX);
	AxisY = AxisY.Size() < 0.00001 ? FVector::CrossProduct(FVector(1.0, 0.0, 0.0), AxisX).GetSafeNormal() : AxisY.GetSafeNormal();
	const FVector AxisZ = FVector::CrossProduct(AxisX, AxisY);
	const FBSPoseQuat First = Arc(FVector(1.0, 0.0, 0.0), AxisX);
	// Puis roulis autour de X pour amener l'axe Y à sa place
	const FVector HasY = First.Rotate(FVector(0.0, 1.0, 0.0));
	const double Roll = std::atan2(FVector::DotProduct(HasY, AxisZ), FVector::DotProduct(HasY, AxisY));
	return (AroundAxis(AxisX, -Roll) * First).Normalized();
}

FBSPoseQuat FBSPoseQuat::Slerp(const FBSPoseQuat& A, const FBSPoseQuat& B, double T)
{
	double D = PoseDot(A, B);
	const double Sign = D < 0.0 ? -1.0 : 1.0;
	D *= Sign;
	double Wa = 1.0 - T;
	double Wb = T;
	if (D < 0.9995)
	{
		const double Whole = std::acos(D);
		Wa = std::sin(Whole * (1.0 - T)) / std::sin(Whole);
		Wb = std::sin(Whole * T) / std::sin(Whole);
	}
	Wb *= Sign;
	return FBSPoseQuat(A.X * Wa + B.X * Wb, A.Y * Wa + B.Y * Wb, A.Z * Wa + B.Z * Wb, A.W * Wa + B.W * Wb).Normalized();
}

double FBSPoseQuat::Angle(const FBSPoseQuat& A, const FBSPoseQuat& B)
{
	const FBSPoseQuat D = A.Inverse() * B;
	return 2.0 * std::atan2(std::sqrt(D.X * D.X + D.Y * D.Y + D.Z * D.Z), std::fabs(D.W));
}

FBSPoseQuat FBSPoseQuat::operator*(const FBSPoseQuat& B) const
{
	return FBSPoseQuat(
		W * B.X + X * B.W + Y * B.Z - Z * B.Y,
		W * B.Y - X * B.Z + Y * B.W + Z * B.X,
		W * B.Z + X * B.Y - Y * B.X + Z * B.W,
		W * B.W - X * B.X - Y * B.Y - Z * B.Z);
}

FBSPoseQuat FBSPoseQuat::Normalized() const
{
	const double L = std::sqrt(PoseDot(*this, *this));
	return L < 1e-12 ? FBSPoseQuat() : FBSPoseQuat(X / L, Y / L, Z / L, W / L);
}

FVector FBSPoseQuat::Rotate(const FVector& V) const
{
	const FVector Q(X, Y, Z);
	const FVector T = FVector::CrossProduct(Q, V) * 2.0;
	return V + T * W + FVector::CrossProduct(Q, T);
}

FBSPoseBone FBSPoseBone::Child(const FBSPoseBone& Local) const
{
	FBSPoseBone Out;
	Out.Rot = Rot * Local.Rot;
	Out.Pos = ToParent(Local.Pos);
	Out.Scale = Scale * Local.Scale;
	return Out;
}

FBSPoseBone FBSPoseBone::Mix(const FBSPoseBone& A, const FBSPoseBone& B, double T)
{
	FBSPoseBone Out;
	Out.Rot = FBSPoseQuat::Slerp(A.Rot, B.Rot, T);
	Out.Pos = A.Pos + (B.Pos - A.Pos) * T;
	Out.Scale = A.Scale + (B.Scale - A.Scale) * T;
	return Out;
}

int32 FBSPoseSkeleton::Find(const FString& Name) const
{
	const FString Prefixed = FString(TEXT("mixamorig_")) + Name;
	int32 Found = -1;
	for (int32 I = 0; I < Names.Num(); ++I)
	{
		if (Names[I] == Name)
		{
			return I;
		}
		if (Names[I] == Prefixed)
		{
			Found = I;
		}
	}
	return Found;
}

FBSPoseBone FBSPoseSkeleton::Global(const TArray<FBSPoseBone>& Locals, int32 Bone) const
{
	FBSPoseBone Out = Locals[Bone];
	for (int32 P = Parents[Bone]; P >= 0; P = Parents[P])
	{
		Out = Locals[P].Child(Out);
	}
	return Out;
}

FVector FBSPoseBuilder::Position(const FString& Bone) const
{
	const int32 B = Skeleton.Find(Bone);
	return B < 0 ? FVector::ZeroVector : Skeleton.Global(Locals, B).Pos;
}

void FBSPoseBuilder::MoveTo(const FString& Bone, const FVector& At)
{
	const int32 B = Skeleton.Find(Bone);
	if (B >= 0)
	{
		const int32 P = Skeleton.Parents[B];
		Locals[B].Pos = P < 0 ? At : Skeleton.Global(Locals, P).ToLocal(At);
	}
}

void FBSPoseBuilder::Aim(const FString& Bone, const FString& Child, const FVector& Dir)
{
	const int32 B = Skeleton.Find(Bone);
	const int32 C = Skeleton.Find(Child);
	if (B < 0 || C < 0)
	{
		return;
	}
	const FVector Now = (Skeleton.Global(Locals, C).Pos - Skeleton.Global(Locals, B).Pos).GetSafeNormal();
	const FVector Want = Dir.GetSafeNormal();
	if (!Now.IsNearlyZero() && !Want.IsNearlyZero())
	{
		RotateGlobal(B, FBSPoseQuat::Arc(Now, Want));
	}
}

void FBSPoseBuilder::Turn(const FString& Bone, const FVector& Axis, double Radians)
{
	const int32 B = Skeleton.Find(Bone);
	if (B >= 0)
	{
		RotateGlobal(B, FBSPoseQuat::AroundAxis(Axis.GetSafeNormal(), Radians));
	}
}

void FBSPoseBuilder::Reach(const FString& Root, const FString& Mid, const FString& End, const FVector& Target, const FVector& Pole)
{
	if (Skeleton.Find(Root) < 0 || Skeleton.Find(Mid) < 0 || Skeleton.Find(End) < 0)
	{
		return;
	}
	const FVector From = Position(Root);
	const double Upper = (Position(Mid) - From).Size();
	const double Lower = (Position(End) - Position(Mid)).Size();
	const double Slack = (Upper + Lower) * 0.001;
	const FVector To = Target - From;
	const double Dist = FMath::Clamp(To.Size(), std::fabs(Upper - Lower) + Slack, Upper + Lower - Slack);
	const FVector Along = To.GetSafeNormal();
	// Loi des cosinus : avancée le long de l'axe et écart du coude
	const double Ahead = (Upper * Upper - Lower * Lower + Dist * Dist) / (2.0 * Dist);
	const double Off = std::sqrt(FMath::Max(Upper * Upper - Ahead * Ahead, 0.0));
	FVector Side = Pole - Along * FVector::DotProduct(Pole, Along);
	Side = Side.Size() > 0.001 ? Side.GetSafeNormal() : FVector::CrossProduct(Along, FVector(0.0, 0.0, 1.0)).GetSafeNormal();
	const FVector Elbow = From + Along * Ahead + Side * Off;
	Aim(Root, Mid, Elbow - From);
	Aim(Mid, End, From + Along * Dist - Elbow);
}

void FBSPoseBuilder::RotateGlobal(int32 Bone, const FBSPoseQuat& Rot)
{
	// Rotation donnée dans le repère du modèle, ramenée dans celui du parent
	const int32 P = Skeleton.Parents[Bone];
	const FBSPoseQuat Parent = P < 0 ? FBSPoseQuat() : Skeleton.Global(Locals, P).Rot;
	Locals[Bone].Rot = (Parent.Inverse() * Rot * Parent * Locals[Bone].Rot).Normalized();
}

double FBSPoseLimits::ClampSwing(FBSPoseQuat& Rot, const FBSPoseQuat& RestRot, const FVector& Axis, double MaxRad)
{
	if (Axis.IsNearlyZero())
	{
		return 0.0;
	}
	const FVector Want = RestRot.Rotate(Axis);
	const FVector Now = Rot.Rotate(Axis);
	const double Off = PoseAngle(Now, Want);
	if (Off <= MaxRad || Off < 1e-5)
	{
		return Off;
	}
	const FVector Turned = FBSPoseQuat::Slerp(FBSPoseQuat(), FBSPoseQuat::Arc(Want, Now), MaxRad / Off).Rotate(Want);
	Rot = (FBSPoseQuat::Arc(Now, Turned) * Rot).Normalized();
	return Off;
}
