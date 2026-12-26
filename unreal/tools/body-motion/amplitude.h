#pragma once

// Amplitude de chaque coup tel qu'il est joué (frappes.py) : ce que tournent le bassin et le buste, le chemin d'une main ou d'une
// arme, et ce que la préparation change au corps au repos. Sert au tableau des notes et au contrôle BestSlayer.Body.Amplitude*.

#include "body_rig.h"

#include "Animation/BSStrikeGlow.h"

struct FStrikeSeg
{
	char Kind = 'A';
	std::string Clip, Gesture, Held;
	double Start = 0.0, Rate = 1.0, Dur = 0.0, Blend = 0.1;
	bool bLoop = false;
};

struct FStrikePlay
{
	std::string Id, Model, Name;
	double Scale = 1.0, TallCm = 0.0;
	std::vector<FStrikeSeg> Segs;

	static std::vector<FStrikePlay> Read(const std::string& Path)
	{
		std::vector<FStrikePlay> Out;
		std::ifstream In(Path);
		std::string Word;
		while (In >> Word)
		{
			if (Word == "F")
			{
				FStrikePlay P;
				In >> P.Id >> P.Model >> P.Scale >> P.Name >> P.TallCm;
				Out.push_back(P);
				continue;
			}
			FStrikeSeg S;
			int Loop = 0;
			In >> S.Kind >> S.Clip >> S.Start >> S.Rate >> S.Dur >> S.Blend >> Loop >> S.Gesture >> S.Held;
			S.bLoop = Loop != 0;
			Out.back().Segs.push_back(S);
		}
		return Out;
	}
};

/** Un coup rejoué à 60 images par seconde ; Seen est appelé après chaque image avec le genre du morceau et le temps depuis le début. */
struct FStrikeRun
{
	FBodyRig Rig;
	FBSBossGesturePlayer Player;
	bool bGestured = false;

	/** Vitesse de marche (m/s, monde) et hauteur des pieds (m) selon le temps ; nulles : sur place. */
	std::function<FVector(double)> Walk;
	std::function<double(double)> Rise;

	bool Play(const FStrikePlay& Strike, const std::string& PosePath, const FBSFlatJson& Body, const FBSFlatJson* Written, const FBSFlatJson& Bosses,
		const std::function<void(const FBodyRig&, char, double)>& Seen)
	{
		constexpr double Dt = 1.0 / 60.0;
		Rig.Gestures = Written;
		if (!Rig.Start(PosePath, Body, Strike.Id, Strike.Scale)) { return false; }
		double Whole = 0.0, T = 0.0, Until = 0.0;
		for (const FStrikeSeg& S : Strike.Segs)
		{
			Until += S.Dur;
			for (int P = 0; P < static_cast<int>(EBSBodyPosture::Count); ++P)
			{
				Rig.In.Postures[P] = S.Held == *FString(FBSFoeMood::Key(static_cast<EBSBodyPosture>(P))) ? 1.f : 0.f;
			}
			if (S.Clip != "=")
			{
				if (Rig.Model.Clips.count(S.Clip) == 0) { return false; }
				const double Length = Rig.Model.Clips[S.Clip].Length;
				const double Pace = S.Rate < 0.0 ? Length / S.Dur : S.Rate;
				if (!(S.bLoop && Rig.Clip == S.Clip)) { Rig.Clip.clear(); }
				Rig.Play(S.Clip, S.bLoop, Pace, S.Blend);
				if (S.Start > 0.0) { Rig.Time = S.Start; }
				if (S.Held != "-") { Rig.In.Track = -1; } // seconde attaque : le clip à l'écran est emprunté
				if (S.Gesture != "-")
				{
					const FBSBossGesture G = FBodyRiposte::Read(Bosses, Rig.Model.Skeleton, Strike.Id, S.Gesture);
					Rig.Time = Length * G.From;
					Rig.Rate = Pace * G.Span();
					Player.Start(G, S.Kind == 'P' ? static_cast<float>(S.Dur) : G.SettleS);
					bGestured = true;
				}
				else if (bGestured) { Player.Release(0.16f); }
			}
			while (T + Dt * 0.5 < Until)
			{
				Player.Tick(static_cast<float>(Dt));
				Rig.Gesture = bGestured ? &Player : nullptr;
				const FVector Speed = Walk ? Walk(T) * 100.0 : FVector::ZeroVector;
				if (Rise)
				{
					Rig.Pos.Z = Rise(T) * 100.0;
					Rig.In.bGround = Rig.Pos.Z <= 0.0;
				}
				Rig.Step(Dt, Speed);
				T += Dt;
				Seen(Rig, S.Kind, T);
			}
			Whole += S.Dur;
		}
		return true;
	}
};

struct FStrikeSize
{
	bool bOk = false;
	double PelvisDeg = 0.0, ChestDeg = 0.0, HandCm = 0.0;
	/** Plus grand chemin d'un point du corps, en part de la taille : pendant tout le geste, et du repos à la fin de la préparation. */
	double Whole = 0.0, Ready = 0.0;
	/** Plus grand angle pris par un os entre le repos et la fin de la préparation. */
	double ReadyDeg = 0.0;
	bool bHasReady = false;
};

inline FStrikeSize MeasureStrike(const FStrikePlay& Strike, const std::string& PosePath, const FBSFlatJson& Body, const FBSFlatJson* Written, const FBSFlatJson& Bosses)
{
	struct FFrame
	{
		char Kind;
		std::vector<FVector> Points;
		std::vector<FBSPoseQuat> Turns;
	};
	std::vector<FFrame> Frames;
	FStrikeSize Out;
	FStrikeRun Run;
	FBSStrikeGlow Glow;
	FBSStrikeGlow::Load(Body, TEXT("strike_glow"), FString(Strike.Id.c_str()), Glow);
	std::vector<std::pair<int32, FVector>> Ends;
	int32 Hands[2] = {-1, -1}, Pelvis = -1, Chest = -1;
	const double Tall = Strike.TallCm;
	Out.bOk = Run.Play(Strike, PosePath, Body, Written, Bosses, [&](const FBodyRig& Rig, char Kind, double)
	{
		const FBSPoseSkeleton& S = Rig.Model.Skeleton;
		if (Frames.empty())
		{
			Pelvis = S.Find(Rig.Config.Pelvis);
			Chest = Rig.Config.Spine.Bones.Num() > 0 ? S.Find(Rig.Config.Spine.Bones.Last()) : Rig.Config.Hit.Bones.Num() > 0 ? S.Find(Rig.Config.Hit.Bones[0]) : Pelvis;
			Hands[0] = S.Find(TEXT("LeftHand"));
			Hands[1] = S.Find(TEXT("RightHand"));
			const TArray<FBSStrikeLimb>* Limbs = Glow.Find(FString(Strike.Name == "coup" ? "" : Strike.Name.c_str()));
			for (int32 I = 0; Limbs && I < Limbs->Num(); ++I) { Ends.push_back({S.Find((*Limbs)[I].To), (*Limbs)[I].B}); }
			for (const FBSBodyConfig::FPaw& Paw : Rig.Config.Paws)
			{
				const int32 B = S.Find(Paw.Bone);
				Ends.push_back({B, S.Global(S.Rest, B).ToLocal(FVector(-Paw.HomeM.X * 100.0 / Rig.Scale, Paw.HomeM.Y * 100.0 / Rig.Scale, 0.0))});
			}
		}
		FFrame F;
		F.Kind = Kind;
		const FBSPoseBone W = Rig.World();
		for (int32 I = 0; I < S.Num(); ++I)
		{
			const FBSPoseBone B = W.Child(S.Global(Rig.Pose, I));
			F.Points.push_back(B.Pos - Rig.Pos);
			F.Turns.push_back(B.Rot);
		}
		for (const auto& E : Ends) { F.Points.push_back(W.ToParent(S.Global(Rig.Pose, E.first).ToParent(E.second)) - Rig.Pos); }
		Frames.push_back(F);
	});
	if (!Out.bOk || Tall <= 0.0) { Out.bOk = false; return Out; }
	std::vector<const FFrame*> In;
	const FFrame* Rest = nullptr;
	const FFrame* Ready = nullptr;
	for (const FFrame& F : Frames)
	{
		if (F.Kind == 'A') { Rest = &F; } else { In.push_back(&F); }
		if (F.Kind == 'P') { Ready = &F; }
	}
	constexpr double Deg = 180.0 / 3.14159265358979;
	for (size_t A = 0; A < In.size(); ++A)
	{
		for (size_t B = A + 1; B < In.size(); ++B)
		{
			Out.PelvisDeg = FMath::Max(Out.PelvisDeg, FBSPoseQuat::Angle(In[A]->Turns[static_cast<size_t>(Pelvis)], In[B]->Turns[static_cast<size_t>(Pelvis)]) * Deg);
			Out.ChestDeg = FMath::Max(Out.ChestDeg, FBSPoseQuat::Angle(In[A]->Turns[static_cast<size_t>(Chest)], In[B]->Turns[static_cast<size_t>(Chest)]) * Deg);
			for (size_t P = 0; P < In[A]->Points.size(); ++P)
			{
				const double Far = (In[A]->Points[P] - In[B]->Points[P]).Size();
				Out.Whole = FMath::Max(Out.Whole, Far / Tall);
				if (static_cast<int32>(P) == Hands[0] || static_cast<int32>(P) == Hands[1]) { Out.HandCm = FMath::Max(Out.HandCm, Far); }
			}
		}
	}
	if (Rest && Ready)
	{
		Out.bHasReady = true;
		for (size_t P = 0; P < Rest->Points.size(); ++P) { Out.Ready = FMath::Max(Out.Ready, (Rest->Points[P] - Ready->Points[P]).Size() / Tall); }
		for (size_t P = 0; P < Rest->Turns.size(); ++P) { Out.ReadyDeg = FMath::Max(Out.ReadyDeg, FBSPoseQuat::Angle(Rest->Turns[P], Ready->Turns[P]) * Deg); }
	}
	return Out;
}
