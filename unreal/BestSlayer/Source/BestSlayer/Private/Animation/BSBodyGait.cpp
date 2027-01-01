#include "Animation/BSBodyGait.h"

#include "Hero/Common/BSFlatJson.h"

#include <cmath>

namespace
{
	constexpr double GaitPi = 3.14159265358979;
	/** Part du trajet arrière au-delà de laquelle le pied du clip quitte le sol (fin d'appui). */
	constexpr double GaitOutShare = 0.75;
}

// --- Calculs ----------------------------------------------------------------------------------------------------------

double BSBodyMath::Wrap01(double X)
{
	const double R = X - std::floor(X);
	return R >= 1.0 ? 0.0 : R;
}

double BSBodyMath::WrapPi(double X)
{
	return X - 2.0 * GaitPi * std::floor((X + GaitPi) / (2.0 * GaitPi));
}

double BSBodyMath::Smooth01(double X)
{
	const double T = FMath::Clamp(X, 0.0, 1.0);
	return T * T * (3.0 - 2.0 * T);
}

double BSBodyMath::Follow(double Rate, double Dt)
{
	return 1.0 - std::exp(-Rate * Dt);
}

bool BSBodyMath::Backward(bool bWas, double Angle)
{
	return std::fabs(Angle) > (bWas ? 80.0 : 100.0) * GaitPi / 180.0;
}

double BSBodyMath::Inertia(double X0, double V0, double BlendS, double T)
{
	if (X0 < 1e-9 || BlendS <= 0.0 || T >= BlendS)
	{
		return 0.0;
	}
	const double V = FMath::Min(V0, 0.0); // un écart qui grandit encore dépasserait la cible
	const double End = V < 0.0 ? FMath::Min(BlendS, -5.0 * X0 / V) : BlendS;
	if (T >= End)
	{
		return 0.0;
	}
	const double E2 = End * End;
	const double Accel = FMath::Max((-8.0 * V * End - 20.0 * X0) / E2, 0.0);
	const double A = -(Accel * E2 + 6.0 * V * End + 12.0 * X0) / (2.0 * E2 * E2 * End);
	const double B = (3.0 * Accel * E2 + 16.0 * V * End + 30.0 * X0) / (2.0 * E2 * E2);
	const double C = -(3.0 * Accel * E2 + 12.0 * V * End + 20.0 * X0) / (2.0 * E2 * End);
	return FMath::Max(((((A * T + B) * T + C) * T + Accel * 0.5) * T + V) * T + X0, 0.0);
}

// --- Cadence et appui ---------------------------------------------------------------------------------------------------

FBSBodyStride FBSBodyStride::Solve(const FBSBodyGaitConfig& Cfg, double ClipS, double SpeedMS, double LegM)
{
	FBSBodyStride Out;
	const double Base = FMath::Max(Cfg.CycleS > 0.f ? static_cast<double>(Cfg.CycleS) : ClipS, 0.1);
	const double Ratio = FMath::Clamp(SpeedMS / FMath::Max(static_cast<double>(Cfg.RefSpeedMS), 0.1), 0.05, 4.0);
	Out.CycleS = Base / FMath::Max(std::pow(Ratio, static_cast<double>(Cfg.CadenceExp)), 0.35);
	Out.Duty = static_cast<double>(Cfg.Duty);
	const double Longest = FMath::Max(static_cast<double>(Cfg.StrideLegs) * LegM, 0.05);
	if (SpeedMS * Out.Duty * Out.CycleS > Longest)
	{
		// Trop de sol à couvrir : l'appui raccourcit (la course décolle), puis la cadence monte
		Out.Duty = FMath::Max(Longest / (SpeedMS * Out.CycleS), static_cast<double>(FMath::Min(Cfg.DutyMin, Cfg.Duty)));
		Out.CycleS = FMath::Min(Out.CycleS, Longest / (SpeedMS * Out.Duty));
	}
	Out.StrideM = SpeedMS * Out.Duty * Out.CycleS;
	return Out;
}

// --- Cycle échantillonné ------------------------------------------------------------------------------------------------

bool FBSBodyGaitTable::Build(const FBSPoseSkeleton& Skeleton, const FBSPoseFrame& Frame, const TArray<FBSBodyLeg>& Legs,
	const TArray<TArray<FBSPoseBone>>& Frames, double InLengthS)
{
	Poses.Reset();
	Tracks.Reset();
	LengthS = FMath::Max(InLengthS, 0.05);
	if (Frames.Num() < 4 || Skeleton.Num() == 0)
	{
		return false;
	}
	Poses = Frames;
	const int32 Count = Poses.Num() - 1; // la dernière image répète la première
	PelvisMean = 0.0;
	for (const FBSBodyLeg& Leg : Legs)
	{
		FLeg& Track = Tracks.AddDefaulted_GetRef();
		if (!Leg.IsValid())
		{
			return false;
		}
		TArray<double> Along;
		double Hip = 0.0;
		for (int32 F = 0; F < Poses.Num(); ++F)
		{
			const TArray<FBSPoseBone>& Pose = Poses[F];
			const FBSPoseBone Thigh = Skeleton.Global(Pose, Leg.Thigh);
			const FBSPoseBone Shin = Skeleton.Global(Pose, Leg.Shin);
			const FBSPoseBone Contact = Skeleton.Global(Pose, Leg.ContactBone());
			const FVector Tip = Contact.ToParent(Leg.Tip);
			const FVector End = Leg.Foot >= 0 ? Skeleton.Global(Pose, Leg.Foot).Pos : Tip;
			Track.Tip.Add(Tip);
			Track.FootRot.Add(Leg.Foot >= 0 ? Skeleton.Global(Pose, Leg.Foot).Rot : Shin.Rot);
			Track.Knee.Add(Shin.Pos - (Thigh.Pos + End) * 0.5);
			Along.Add(FVector::DotProduct(Tip, Frame.Forward));
			if (F < Count)
			{
				Hip += FVector::DotProduct(Thigh.Pos, Frame.Forward) / Count;
				PelvisMean += FVector::DotProduct(Thigh.Pos, Frame.Up) / (Count * Legs.Num());
			}
		}
		// Début d'appui : pied le plus en avant ; milieu : il repasse sous la hanche ; fin : bien parti derrière
		int32 Front = 0;
		int32 Back = 0;
		for (int32 F = 1; F < Count; ++F)
		{
			if (Along[F] > Along[Front]) { Front = F; }
			if (Along[F] < Along[Back]) { Back = F; }
		}
		if (Along[Front] - Along[Back] < Leg.Length * 0.02)
		{
			return false; // les jambes ne bougent pas : rien à caler
		}
		// Une patte écartée du corps (Mère-Crachat) ne passe jamais sous sa hanche : son appui est centré sur sa course
		if (Legs.Num() > 2 || Hip <= Along[Back] || Hip >= Along[Front]) { Hip = (Along[Front] + Along[Back]) * 0.5; }
		const double Limit = Hip + (Along[Back] - Hip) * GaitOutShare;
		double Mid = -1.0;
		double End = -1.0;
		for (int32 Step = 0; Step < Count && End < 0.0; ++Step)
		{
			const double Here = Along[(Front + Step) % Count];
			const double Next = Along[(Front + Step + 1) % Count];
			if (Mid < 0.0 && Here >= Hip && Next < Hip) { Mid = Step + (Here - Hip) / FMath::Max(Here - Next, 1e-6); }
			if (Mid >= 0.0 && Here >= Limit && Next < Limit) { End = Step + (Here - Limit) / FMath::Max(Here - Next, 1e-6); }
		}
		if (Mid <= 0.0 || End <= Mid)
		{
			return false;
		}
		Track.Mid = BSBodyMath::Wrap01((Front + Mid) / Count);
		Track.In = FMath::Clamp(Mid / Count, 0.05, 0.45);
		Track.Out = FMath::Clamp((End - Mid) / Count, 0.05, 0.45);
	}
	return true;
}

void FBSBodyGaitTable::Split(double Phase, int32& A, int32& B, double& T) const
{
	const int32 Count = Poses.Num() - 1;
	const double At = BSBodyMath::Wrap01(Phase) * Count;
	A = FMath::Clamp(static_cast<int32>(std::floor(At)), 0, Count - 1);
	B = A + 1;
	T = At - A;
}

void FBSBodyGaitTable::Sample(double Phase, TArray<FBSPoseBone>& Out) const
{
	int32 A = 0;
	int32 B = 0;
	double T = 0.0;
	Split(Phase, A, B, T);
	Out.Reset();
	for (int32 I = 0; I < Poses[A].Num(); ++I)
	{
		Out.Add(FBSPoseBone::Mix(Poses[A][I], Poses[B][I], T));
	}
}

FVector FBSBodyGaitTable::TipAt(int32 Leg, double Phase) const
{
	int32 A = 0;
	int32 B = 0;
	double T = 0.0;
	Split(Phase, A, B, T);
	return Tracks[Leg].Tip[A] + (Tracks[Leg].Tip[B] - Tracks[Leg].Tip[A]) * T;
}

FBSPoseQuat FBSBodyGaitTable::FootAt(int32 Leg, double Phase) const
{
	int32 A = 0;
	int32 B = 0;
	double T = 0.0;
	Split(Phase, A, B, T);
	return FBSPoseQuat::Slerp(Tracks[Leg].FootRot[A], Tracks[Leg].FootRot[B], T);
}

FVector FBSBodyGaitTable::KneeAt(int32 Leg, double Phase) const
{
	int32 A = 0;
	int32 B = 0;
	double T = 0.0;
	Split(Phase, A, B, T);
	return Tracks[Leg].Knee[A] + (Tracks[Leg].Knee[B] - Tracks[Leg].Knee[A]) * T;
}

FBSBodyFootPhase FBSBodyGaitTable::Warp(int32 Leg, double Phase, double Duty) const
{
	const FLeg& Track = Tracks[Leg];
	const double Half = FMath::Clamp(Duty, 0.05, 0.95) * 0.5;
	double X = BSBodyMath::Wrap01(Phase - Track.Mid);
	if (X >= 1.0 - Half) { X -= 1.0; }
	FBSBodyFootPhase Out;
	Out.bStance = X <= Half;
	if (Out.bStance)
	{
		Out.T = (X + Half) / (2.0 * Half);
		Out.Clip = BSBodyMath::Wrap01(Track.Mid + (X < 0.0 ? X / Half * Track.In : X / Half * Track.Out));
	}
	else
	{
		Out.T = (X - Half) / (1.0 - 2.0 * Half);
		Out.Clip = BSBodyMath::Wrap01(Track.Mid + Track.Out + Out.T * (1.0 - Track.In - Track.Out));
	}
	return Out;
}

// --- Cycle lu d'un fichier ------------------------------------------------------------------------------------------------

FBSBodyGaitFile FBSBodyGaitFile::Read(const FBSFlatJson& Json)
{
	FBSBodyGaitFile Out;
	Out.LengthS = Json.NumberOr(TEXT("length_s"), 1.f);
	Out.Bones = Json.Texts(TEXT("bones"));
	// Les valeurs viennent dans l'ordre du fichier : une lecture clé par clé relirait tout pour chacune
	const int32 Width = Out.Bones.Num() * 7;
	for (const FBSFlatJson::FEntry& Entry : Json.Entries)
	{
		if (!Entry.bIsNumber || !Entry.Key.StartsWith(TEXT("frames.")) || Width == 0) { continue; }
		if (Out.Rows.Num() == 0 || Out.Rows.Last().Num() == Width) { Out.Rows.AddDefaulted(); }
		Out.Rows.Last().Add(Entry.Number);
	}
	return Out;
}

bool FBSBodyGaitFile::Expand(const FBSPoseSkeleton& Skeleton, const TArray<FBSPoseBone>& Base, TArray<TArray<FBSPoseBone>>& Out) const
{
	Out.Reset();
	if (Rows.Num() < 4 || Bones.Num() == 0 || Base.Num() != Skeleton.Num())
	{
		return false;
	}
	TArray<int32> Where;
	for (const FString& Name : Bones)
	{
		Where.Add(Skeleton.Find(Name));
		if (Where.Last() < 0) { return false; }
	}
	for (const TArray<float>& Row : Rows)
	{
		if (Row.Num() != Bones.Num() * 7) { return false; }
		TArray<FBSPoseBone> Pose = Base;
		for (int32 B = 0; B < Where.Num(); ++B)
		{
			const int32 At = B * 7;
			FBSPoseBone& Bone = Pose[Where[B]];
			Bone.Pos = FVector(Row[At], Row[At + 1], Row[At + 2]);
			Bone.Rot = FBSPoseQuat(Row[At + 3], Row[At + 4], Row[At + 5], Row[At + 6]).Normalized();
		}
		Out.Add(Pose);
	}
	return true;
}
