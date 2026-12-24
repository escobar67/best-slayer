#pragma once

// Banc hors moteur du corps vivant : lit un squelette réel (glb_poses.py), les réglages aplatis (flat_json.py) et un cycle
// en fichier, puis fait tourner FBSBodyPose comme le ferait le proxy d'Unreal. Sert à preview.cpp et aux tests du cloud.

#include "Animation/BSBodyPose.h"
#include "Hero/Common/BSFlatJson.h"

#include <cmath>
#include <fstream>
#include <map>
#include <sstream>
#include <string>
#include <vector>

struct FBodyClip
{
	double Length = 1.0;
	TArray<TArray<FBSPoseBone>> Frames;

	void At(double Time, bool bLoop, TArray<FBSPoseBone>& Out) const
	{
		const int32 Last = Frames.Num() - 1;
		double T = Length > 0.0 ? Time / Length : 0.0;
		T = bLoop ? T - std::floor(T) : FMath::Clamp(T, 0.0, 1.0);
		const double X = T * Last;
		const int32 A = FMath::Clamp(static_cast<int32>(X), 0, FMath::Max(Last - 1, 0));
		Out.Reset();
		for (int32 I = 0; I < Frames[A].Num(); ++I) { Out.Add(FBSPoseBone::Mix(Frames[A][I], Frames[FMath::Min(A + 1, Last)][I], X - A)); }
	}
};

struct FBodyModel
{
	FBSPoseSkeleton Skeleton;
	std::map<std::string, FBodyClip> Clips;

	bool Load(const std::string& Path)
	{
		std::ifstream In(Path);
		std::string Word;
		int Count = 0;
		if (!(In >> Word >> Count)) { return false; }
		for (int I = 0; I < Count; ++I)
		{
			std::string Name;
			int Parent = -1;
			FBSPoseBone B;
			In >> Name >> Parent >> B.Pos.X >> B.Pos.Y >> B.Pos.Z >> B.Rot.X >> B.Rot.Y >> B.Rot.Z >> B.Rot.W >> B.Scale;
			Skeleton.Names.Add(FString(Name.c_str()));
			Skeleton.Parents.Add(Parent);
			Skeleton.Rest.Add(B);
		}
		std::string Name;
		double Length = 0.0;
		int Frames = 0;
		while (In >> Word >> Name >> Length >> Frames)
		{
			FBodyClip& Clip = Clips[Name];
			Clip.Length = Length;
			for (int F = 0; F < Frames; ++F)
			{
				TArray<FBSPoseBone> Pose = Skeleton.Rest;
				for (int32 I = 0; I < Pose.Num(); ++I)
				{
					FBSPoseBone& B = Pose[I];
					In >> B.Pos.X >> B.Pos.Y >> B.Pos.Z >> B.Rot.X >> B.Rot.Y >> B.Rot.Z >> B.Rot.W;
				}
				Clip.Frames.Add(Pose);
			}
		}
		return true;
	}
};

/** « clé<TAB>n|t<TAB>valeur » par ligne. */
inline FBSFlatJson BodyFlat(const std::string& Path)
{
	FBSFlatJson Out;
	std::ifstream In(Path);
	std::string Line;
	while (std::getline(In, Line))
	{
		const size_t A = Line.find('\t');
		const size_t B = Line.find('\t', A + 1);
		const FString Key(Line.substr(0, A).c_str());
		const std::string Value = Line.substr(B + 1);
		if (Line[A + 1] == 'n') { Out.AddNumber(Key, std::stof(Value)); }
		else { Out.AddText(Key, FString(Value.c_str())); }
	}
	return Out;
}

/** Un personnage du banc : lecteur de clips minimal, corps vivant par-dessus (ou non), acteur qui se déplace. */
struct FBodyRig
{
	FBodyModel Model;
	FBSBodyConfig Config;
	FBSBodyPose Body;
	FBSBodyGaitTable Gait;
	double Scale = 1.0;
	bool bBody = true;
	bool bOk = false;

	FBSBodyInput In;
	std::string Clip;
	double Time = 0.0, Rate = 1.0;
	bool bLoop = true;
	/** Monde : position des pieds de l'acteur (cm) et lacet (rad) ; 0 = devant vers +Y. */
	FVector Pos = FVector::ZeroVector;
	double Yaw = 0.0;
	TArray<FBSPoseBone> Pose;
	std::vector<FBodyClip> Fade; // ancien lecteur : fondu croisé
	TArray<FBSPoseBone> From;
	double FadeS = 0.0, FadeT = 1.0;

	bool Start(const std::string& PosePath, const FBSFlatJson& Json, const std::string& Id, double InScale, const std::string& GaitPath = "")
	{
		Scale = InScale;
		bOk = Model.Load(PosePath) && FBSBodyConfig::Load(Json, TEXT("body_motion"), FString(Id.c_str()), Config);
		FBSPoseFrame Frame;
		Frame.UnitsPerM = 100.0 / Scale;
		bOk = bOk && Body.Bind(Model.Skeleton, Frame, Config);
		const std::string Name(*Config.GaitClip);
		if (bOk && !Name.empty() && Body.GetLegs().Num() > 0)
		{
			TArray<TArray<FBSPoseBone>> Frames = Model.Clips.count(Name) ? Model.Clips[Name].Frames : TArray<TArray<FBSPoseBone>>();
			double Length = Model.Clips.count(Name) ? Model.Clips[Name].Length : 1.0;
			if (!GaitPath.empty())
			{
				const FBSBodyGaitFile File = FBSBodyGaitFile::Read(BodyFlat(GaitPath));
				const TArray<FBSPoseBone> Base = Frames.Num() > 0 ? Frames[0] : Model.Skeleton.Rest;
				bOk = File.Expand(Model.Skeleton, Base, Frames);
				Length = File.LengthS;
			}
			bOk = bOk && Gait.Build(Model.Skeleton, Frame, Body.GetLegs(), Frames, Length);
		}
		return bOk;
	}

	void Play(const std::string& Name, bool bInLoop, double InRate = 1.0, double Blend = 0.1)
	{
		if (Name == Clip) { Rate = InRate; return; }
		From = Pose;
		FadeS = Blend;
		FadeT = 0.0;
		Clip = Name;
		Time = 0.0;
		Rate = InRate;
		bLoop = bInLoop;
		In.Kind = Config.Classify(FString(Name.c_str()));
		In.BlendS = Blend;
		++In.ClipSerial;
	}

	FBSPoseBone World() const
	{
		FBSPoseBone W;
		W.Rot = FBSPoseQuat::AroundAxis(FVector(0.0, 0.0, 1.0), Yaw);
		W.Pos = Pos;
		W.Scale = Scale;
		return W;
	}

	/** VelCm : monde, cm/s. */
	void Step(double Dt, const FVector& VelCm)
	{
		Pos = Pos + VelCm * Dt;
		Time += Dt * Rate;
		Model.Clips[Clip].At(Time, bLoop, Pose);
		In.Dt = Dt;
		In.Velocity = VelCm;
		In.Flat = World();
		In.Mesh = In.Flat;
		if (bBody)
		{
			Body.Blend(In, Gait.IsValid() ? &Gait : nullptr, Pose);
			Body.Plant(In, Pose);
			return;
		}
		FadeT += Dt;
		if (FadeS > 0.0 && FadeT < FadeS && From.Num() == Pose.Num())
		{
			for (int32 I = 0; I < Pose.Num(); ++I) { Pose[I] = FBSPoseBone::Mix(From[I], Pose[I], FadeT / FadeS); }
		}
	}

	FVector Bone(const char* Name) const { return World().ToParent(Model.Skeleton.Global(Pose, Model.Skeleton.Find(FString(Name))).Pos); }
	FVector Tip(int32 Leg) const
	{
		const FBSBodyLeg& L = Body.GetLegs()[Leg];
		return World().ToParent(Model.Skeleton.Global(Pose, L.ContactBone()).ToParent(L.Tip));
	}
};

/** Glissement : chemin fait au sol par un pied tant qu'il est bas, par appui. */
struct FBodySlip
{
	double Path = 0.0;
	double Worst = 0.0;
	int Steps = 0;
	double Low = 3.0; // cm au-dessus du plus bas
	struct FLeg { bool bDown = false; FVector At = FVector::ZeroVector; double Now = 0.0; };
	std::vector<FLeg> Legs;

	void Add(const FBodyRig& Rig, double Floor)
	{
		Legs.resize(static_cast<size_t>(Rig.Body.GetLegs().Num()));
		for (int32 I = 0; I < Rig.Body.GetLegs().Num(); ++I)
		{
			FLeg& L = Legs[static_cast<size_t>(I)];
			const FVector T = Rig.Tip(I);
			const bool bDown = T.Z < Floor + Low;
			if (bDown && L.bDown)
			{
				const FVector D = T - L.At;
				const double Move = std::sqrt(D.X * D.X + D.Y * D.Y);
				Path += Move;
				L.Now += Move;
				Worst = FMath::Max(Worst, L.Now);
			}
			if (bDown && !L.bDown) { ++Steps; L.Now = 0.0; }
			L.bDown = bDown;
			L.At = T;
		}
	}
	double PerStep() const { return Steps > 0 ? Path / Steps : 0.0; }
};
