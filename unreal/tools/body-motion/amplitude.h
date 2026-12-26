#pragma once

// Amplitude de chaque coup tel qu'il est joué (frappes.py) : ce que tournent le bassin et le buste, le chemin d'une main ou d'une
// arme, et ce que la préparation change au corps au repos. Sert au tableau des notes et au contrôle BestSlayer.Body.Amplitude*.

#include "body_rig.h"

#include "Animation/BSStrikeGlow.h"

#include <algorithm>
#include <array>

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

/** Une mesure et où elle a été prise : os, instant depuis le début du geste (s). */
struct FStrikePeak
{
	double Value = 0.0, At = 0.0;
	std::string Where;

	void Take(double V, double T, const std::string& Bone)
	{
		if (V > Value) { Value = V; At = T; Where = Bone; }
	}
};

/** Ce qu'un corps ne fait pas : un membre qui saute d'une image à l'autre, une articulation trop pliée, une main ou l'épée dans le corps. */
struct FStrikeFlaws
{
	bool bOk = false;
	/** Rotation d'un os du buste ou du bras en une image, vue du monde (degrés). */
	FStrikePeak Turn;
	/** Écart au repos du squelette (degrés) : tête sur buste, pied sur tibia, main sur avant-bras. */
	FStrikePeak Neck, Ankle, Wrist;
	/** Enfoncement dans le tronc, la tête ou les cuisses (cm) : milieu des mains, puis lame. */
	FStrikePeak Hand, Blade;
};

/** Distance (cm) dont P s'enfonce dans la capsule A-B de rayon R ; nulle dehors. */
inline double SunkIn(const FVector& P, const FVector& A, const FVector& B, double R)
{
	const FVector Along = B - A;
	const double T = FMath::Clamp(FVector::DotProduct(P - A, Along) / FMath::Max(Along.SizeSquared(), 1e-6), 0.0, 1.0);
	return FMath::Max(R - (P - (A + Along * T)).Size(), 0.0);
}

/** Rayons du corps (cm, à l'échelle 1) mesurés sur le maillage de chaque héros : distance médiane de la peau à l'os, sans cape ni robe. */
struct FHeroGirth
{
	double Trunk = 11.5, Thigh = 7.0, Head = 9.0, Forearm = 4.0;

	static FHeroGirth Of(const std::string& Id)
	{
		if (Id == "breche") { return {16.0, 14.0, 8.5, 8.0}; } // 17 cm au buste avec sa stature (1,075)
		if (Id == "severe") { return {11.5, 7.0, 6.7, 4.0}; }
		if (Id == "demain_9") { return {10.7, 7.5, 10.3, 3.6}; }
		return {};
	}
};

inline FStrikeFlaws FlawsOf(const FStrikePlay& Strike, const std::string& PosePath, const FBSFlatJson& Body, const FBSFlatJson* Written, const FBSFlatJson& Bosses, const FBSFlatJson& Blades, double WalkMS = 0.0)
{
	constexpr double Deg = 180.0 / 3.14159265358979;
	constexpr double BladeCm = 92.0; // longueur de l'épée depuis la main
	const FHeroGirth Girth = FHeroGirth::Of(Strike.Id);
	const char* const Free[] = {"Hips", "Spine2", "LeftArm", "LeftForeArm", "RightArm", "RightForeArm", "LeftHand", "RightHand", "Head"};
	FStrikeFlaws Out;
	FStrikeRun Run;
	if (WalkMS > 0.0) { Run.Walk = [WalkMS](double) { return FVector(0.0, WalkMS, 0.0); }; }
	const FVector Axis = Strike.Id == "fantassin" ? FBSGestureTrack::LoadBlade(Blades, TEXT("fantassin")) : FVector::ZeroVector;
	double Rest = 0.0;
	for (const FStrikeSeg& Seg : Strike.Segs)
	{
		if (Seg.Kind != 'A') { break; }
		Rest += Seg.Dur;
	}
	std::vector<FBSPoseQuat> Last;
	Out.bOk = Run.Play(Strike, PosePath, Body, Written, Bosses, [&](const FBodyRig& Rig, char Kind, double T)
	{
		const FBSPoseSkeleton& K = Rig.Model.Skeleton;
		const auto At = [&](const char* Name) { return Rig.World().Child(K.Global(Rig.Pose, K.Find(FString(Name)))); };
		const auto Bent = [&](const char* Bone, const char* From)
		{
			const FBSPoseQuat Then = K.Global(K.Rest, K.Find(FString(From))).Rot.Inverse() * K.Global(K.Rest, K.Find(FString(Bone))).Rot;
			return FBSPoseQuat::Angle(Then, At(From).Rot.Inverse() * At(Bone).Rot) * Deg;
		};
		std::vector<FBSPoseQuat> Now;
		for (const char* Name : Free) { Now.push_back(At(Name).Rot); }
		const double Since = T - Rest;
		if (Kind != 'A' && !Last.empty())
		{
			for (size_t I = 0; I < Now.size(); ++I) { Out.Turn.Take(FBSPoseQuat::Angle(Now[I], Last[I]) * Deg, Since, Free[I]); }
			Out.Neck.Take(Bent("Head", "Spine2"), Since, "Head");
			for (const std::string Side : {"Left", "Right"})
			{
				Out.Ankle.Take(Bent((Side + "Foot").c_str(), (Side + "Leg").c_str()), Since, Side);
				Out.Wrist.Take(Bent((Side + "Hand").c_str(), (Side + "ForeArm").c_str()), Since, Side);
			}
			const double S = Rig.Scale;
			const FVector Hips = At("Hips").Pos, Neck = At("Neck").Pos, Head = At("Head").Pos, Top = At("HeadTop_End").Pos;
			const auto Sunk = [&](const FVector& P)
			{
				double In = FMath::Max(SunkIn(P, Hips, Hips + (Neck - Hips) * 0.85, Girth.Trunk * S), SunkIn(P, Head + (Top - Head) * 0.3, Head + (Top - Head) * 0.7, Girth.Head * S));
				for (const std::string Side : {"Left", "Right"}) { In = FMath::Max(In, SunkIn(P, At((Side + "UpLeg").c_str()).Pos, At((Side + "Leg").c_str()).Pos, Girth.Thigh * S)); }
				return In;
			};
			for (const std::string Side : {"Left", "Right"})
			{
				const FBSPoseBone Palm = At((Side + "Hand").c_str());
				Out.Hand.Take(Sunk(Palm.Pos + (Palm.Pos - At((Side + "ForeArm").c_str()).Pos).GetSafeNormal() * (6.0 * S)), Since, Side);
			}
			if (!Axis.IsNearlyZero())
			{
				const FBSPoseBone Palm = At("RightHand");
				for (double Far = 15.0; Far <= BladeCm; Far += 5.0)
				{
					const FVector P = Palm.Pos + Palm.Rot.Rotate(Axis) * (Far * S);
					Out.Blade.Take(FMath::Max(Sunk(P), SunkIn(P, At("LeftForeArm").Pos, At("LeftHand").Pos, Girth.Forearm * S)), Since, "lame");
				}
			}
		}
		Last = Now;
	});
	return Out;
}

/** Plus grande rotation d'un os en une image (degrés), dans le repère de son parent : sert à tous les corps, humains ou non. */
inline FStrikePeak JumpOf(const FStrikePlay& Strike, const std::string& PosePath, const FBSFlatJson& Body, const FBSFlatJson* Written, const FBSFlatJson& Bosses)
{
	FStrikePeak Out;
	FStrikeRun Run;
	double Rest = 0.0;
	for (const FStrikeSeg& Seg : Strike.Segs)
	{
		if (Seg.Kind != 'A') { break; }
		Rest += Seg.Dur;
	}
	TArray<FBSPoseBone> Last;
	Run.Play(Strike, PosePath, Body, Written, Bosses, [&](const FBodyRig& Rig, char Kind, double T)
	{
		for (int32 I = 0; Kind != 'A' && I < Last.Num(); ++I) { Out.Take(FBSPoseQuat::Angle(Rig.Pose[I].Rot, Last[I].Rot) * 57.29577951, T - Rest, *Rig.Model.Skeleton.Names[I]); }
		Last = Rig.Pose;
	});
	return Out;
}

/** Quand le coup frappe et où sont les mains à cet instant. */
struct FStrikeBeat
{
	bool bOk = false;
	/** Image où la main ou le pied le plus rapide va le plus vite, après l'instant du coup (s) ; négatif : avant. */
	double Late = 0.0;
	/** Main la plus avancée devant le bassin à l'instant du coup (cm). */
	double AheadCm = -1e9;
};

inline FStrikeBeat BeatOf(const FStrikePlay& Strike, const std::string& PosePath, const FBSFlatJson& Body, const FBSFlatJson* Written, const FBSFlatJson& Bosses)
{
	FStrikeBeat Out;
	FStrikeRun Run;
	double Begin = 0.0, Hit = 0.0, Fast = 0.0;
	bool bBefore = true;
	for (const FStrikeSeg& Seg : Strike.Segs)
	{
		if (Seg.Kind == 'P') { Hit = FMath::Max(Hit, Begin) + Seg.Dur; bBefore = false; }
		if (bBefore) { Begin += Seg.Dur; }
	}
	if (bBefore) { return Out; }
	std::vector<FVector> Last;
	Out.bOk = Run.Play(Strike, PosePath, Body, Written, Bosses, [&](const FBodyRig& Rig, char Kind, double T)
	{
		const FBSPoseSkeleton& K = Rig.Model.Skeleton;
		std::vector<FVector> Now;
		for (const char* Name : {"LeftHand", "RightHand", "LeftFoot", "RightFoot"}) { Now.push_back(Rig.World().Child(K.Global(Rig.Pose, K.Find(FString(Name)))).Pos - Rig.Pos); }
		for (size_t I = 0; Kind != 'A' && T < Hit + 0.25 && I < Last.size(); ++I)
		{
			const double Step = (Now[I] - Last[I]).Size();
			if (Step > Fast) { Fast = Step; Out.Late = T - Hit; }
		}
		if (std::fabs(T - Hit) < 0.5 / 60.0)
		{
			const double Hips = (Rig.World().Child(K.Global(Rig.Pose, K.Find(TEXT("Hips")))).Pos - Rig.Pos).Y;
			Out.AheadCm = FMath::Max(Now[0].Y, Now[1].Y) - Hips;
		}
		Last = Now;
	});
	return Out;
}

/** Surface d'un modèle en points accrochés aux os (peaux.py) : sa silhouette noire, vue de loin. */
struct FBodySkin
{
	static constexpr int Side = 96;
	using FMask = std::vector<char>;

	struct FHold
	{
		int32 Bone = -1;
		double Weight = 0.0;
		FVector At = FVector::ZeroVector;
	};
	std::vector<std::vector<FHold>> Points;

	bool Read(const std::string& Path, const FBSPoseSkeleton& Skeleton)
	{
		std::ifstream In(Path);
		std::string Word;
		std::vector<FHold> Point;
		while (In >> Word)
		{
			if (Word == "-") { if (!Point.empty()) { Points.push_back(Point); } Point.clear(); continue; }
			FHold H;
			H.Bone = Skeleton.Find(FString(Word.c_str()));
			In >> H.Weight >> H.At.X >> H.At.Y >> H.At.Z;
			if (H.Bone >= 0) { Point.push_back(H); }
		}
		return !Points.empty();
	}

	/** Points dans le monde (cm), corps ramené à l'origine. */
	std::vector<FVector> Spots(const FBodyRig& Rig) const
	{
		std::vector<FBSPoseBone> Bones;
		std::vector<FVector> Out;
		for (int32 I = 0; I < Rig.Pose.Num(); ++I) { Bones.push_back(Rig.World().Child(Rig.Model.Skeleton.Global(Rig.Pose, I))); }
		Out.reserve(Points.size());
		for (const std::vector<FHold>& Point : Points)
		{
			FVector P = FVector::ZeroVector;
			double Whole = 0.0;
			for (const FHold& H : Point) { P = P + Bones[static_cast<size_t>(H.Bone)].ToParent(H.At) * H.Weight; Whole += H.Weight; }
			Out.push_back(P * (1.0 / Whole) - Rig.Pos);
		}
		return Out;
	}

	/** Silhouette à DistCm, sous un angle (degrés) : 0 = de dos, 180 = de face. TallCm : hauteur du corps au repos, qui fixe le cadre. */
	FMask Black(const FBodyRig& Rig, double YawDeg, double PitchDeg, double DistCm, double TallCm) const
	{
		constexpr double Rad = 3.14159265358979 / 180.0;
		const FVector Flat(-std::sin(YawDeg * Rad), std::cos(YawDeg * Rad), 0.0);
		const FVector Look = Flat * std::cos(PitchDeg * Rad) - FVector(0.0, 0.0, std::sin(PitchDeg * Rad));
		const FVector Right(Flat.Y, -Flat.X, 0.0);
		const FVector Up = FVector(0.0, 0.0, std::cos(PitchDeg * Rad)) + Flat * std::sin(PitchDeg * Rad);
		const double Zoom = Side / (TallCm * 2.0) * DistCm;
		FMask Mask(static_cast<size_t>(Side * Side), 0);
		for (FVector P : Spots(Rig))
		{
			P.X = -P.X;
			const FVector From = P - FVector(0.0, 0.0, TallCm * 0.6) + Look * DistCm;
			const double Deep = FVector::DotProduct(From, Look);
			if (Deep < 10.0) { continue; }
			const int X = static_cast<int>(Side * 0.5 + FVector::DotProduct(From, Right) / Deep * Zoom);
			const int Y = static_cast<int>(Side * 0.5 - FVector::DotProduct(From, Up) / Deep * Zoom);
			if (X >= 0 && Y >= 0 && X < Side && Y < Side) { Mask[static_cast<size_t>(Y * Side + X)] = 1; }
		}
		return Mask;
	}
};

struct FStrikeShade
{
	bool bOk = false;
	/** Surface de silhouette gagnée ou perdue entre le repos et la fin de la préparation, en part de celle du repos : jeu, face, profil. */
	double Views[3] = {0.0, 0.0, 0.0};

	double Mean() const { return (Views[0] + Views[1] + Views[2]) / 3.0; }
	double Least() const { return FMath::Min(Views[0], FMath::Min(Views[1], Views[2])); }
};

inline FStrikeShade ShadeOf(const FStrikePlay& Strike, const std::string& PosePath, const std::string& SkinPath, const FBSFlatJson& Body, const FBSFlatJson* Written, const FBSFlatJson& Bosses)
{
	const double Angles[3][2] = {{-22.0, 14.0}, {152.0, 9.0}, {-90.0, 6.0}};
	const double Far = Strike.TallCm < 400.0 ? 1500.0 : 2500.0;
	FStrikeShade Out;
	FStrikeRun Run;
	FBodySkin Skin;
	FBodySkin::FMask Rest[3], Ready[3];
	double Ends[2] = {0.0, 0.0}; // fin du repos, fin de la préparation
	for (const FStrikeSeg& Seg : Strike.Segs)
	{
		if (Seg.Kind == 'A') { Ends[0] += Seg.Dur; }
		if (Seg.Kind != 'C') { Ends[1] += Seg.Dur; }
	}
	bool bSkin = false;
	double Last = -1.0;
	const bool bPlayed = Run.Play(Strike, PosePath, Body, Written, Bosses, [&](const FBodyRig& Rig, char Kind, double T)
	{
		if (Last < 0.0) { bSkin = Skin.Read(SkinPath, Rig.Model.Skeleton); }
		Last = T;
		FBodySkin::FMask* const To = Kind == 'A' ? Rest : Kind == 'P' ? Ready : nullptr;
		if (!bSkin || !To || std::fabs(T - Ends[Kind == 'A' ? 0 : 1]) > 1.01 / 60.0) { return; }
		for (int V = 0; V < 3; ++V) { To[V] = Skin.Black(Rig, Angles[V][0], Angles[V][1], Far, Strike.TallCm); }
	});
	if (!bPlayed || !bSkin || Rest[0].empty() || Ready[0].empty()) { return Out; }
	for (int V = 0; V < 3; ++V)
	{
		double Was = 0.0, Changed = 0.0;
		for (size_t I = 0; I < Rest[V].size(); ++I)
		{
			Was += Rest[V][I];
			Changed += Rest[V][I] != Ready[V][I] ? 1.0 : 0.0;
		}
		Out.Views[V] = Changed / FMath::Max(Was, 1.0);
	}
	Out.bOk = true;
	return Out;
}

/** Peau tirée par un geste : un trou ou un éclat entre deux plaques se voit ici avant de se voir à l'écran. */
struct FStrikeStretch
{
	bool bOk = false;
	/** Part de la surface affichée dont l'aire a plus que quadruplé (%), et étirement dépassé par 1 % de la surface (fois), au pire moment. */
	FStrikePeak TornPct, Most;
};

inline FStrikeStretch StretchOf(const FStrikePlay& Strike, const std::string& PosePath, const std::string& TriPath, const FBSFlatJson& Body, const FBSFlatJson* Written, const FBSFlatJson& Bosses)
{
	FStrikeStretch Out;
	FStrikeRun Run;
	FBodySkin Tris;
	/** Repos d'un triangle : premier côté, second côté le long du premier et en travers. */
	std::vector<std::array<double, 3>> Flat;
	double Rest = 0.0, Last = -1.0;
	for (const FStrikeSeg& Seg : Strike.Segs)
	{
		if (Seg.Kind != 'A') { break; }
		Rest += Seg.Dur;
	}
	int Frame = 0;
	const bool bPlayed = Run.Play(Strike, PosePath, Body, Written, Bosses, [&](const FBodyRig& Rig, char Kind, double T)
	{
		if (Last < 0.0) { Tris.Read(TriPath, Rig.Model.Skeleton); }
		Last = T;
		const bool bRest = Kind == 'A' && std::fabs(T - Rest) < 0.5 / 60.0;
		if (!bRest && (Flat.empty() || ++Frame % 3 != 0)) { return; }
		const std::vector<FVector> At = Tris.Spots(Rig);
		std::vector<std::pair<double, double>> Pulled; // étirement, aire gagnée
		double Whole = 0.0, Torn = 0.0;
		for (size_t I = 0; I + 2 < At.size(); I += 3)
		{
			const FVector A = At[I + 1] - At[I], B = At[I + 2] - At[I];
			if (bRest)
			{
				const double Long = FMath::Max(A.Size(), 1e-6), Along = FVector::DotProduct(A, B) / Long;
				Flat.push_back({Long, Along, std::sqrt(FMath::Max(B.SizeSquared() - Along * Along, 0.0))});
				continue;
			}
			const std::array<double, 3>& Was = Flat[I / 3];
			if (Was[2] < 0.05 || Was[0] < 0.05) { continue; }
			const FVector U = A * (1.0 / Was[0]), V = (B - U * Was[1]) * (1.0 / Was[2]);
			const double Uu = U.SizeSquared(), Vv = V.SizeSquared(), Uv = FVector::DotProduct(U, V);
			const double Area = std::sqrt(FMath::Max(Uu * Vv - Uv * Uv, 0.0));
			Pulled.push_back({std::sqrt((Uu + Vv) * 0.5 + std::sqrt((Uu - Vv) * (Uu - Vv) * 0.25 + Uv * Uv)), Area});
			Whole += Area;
			Torn += Area > 4.0 ? Area : 0.0;
		}
		if (bRest || Pulled.empty()) { return; }
		std::sort(Pulled.rbegin(), Pulled.rend());
		double Seen = 0.0, Most = 0.0;
		for (const auto& Each : Pulled) { Most = Each.first; Seen += Each.second; if (Seen > Whole * 0.01) { break; } }
		Out.TornPct.Take(Torn / Whole * 100.0, T - Rest, "peau");
		Out.Most.Take(Most, T - Rest, "peau");
	});
	Out.bOk = bPlayed && !Flat.empty();
	return Out;
}

/** Les deux remparts de Brèche tels que le kit les place : BSBrecheKit.cpp, TickHeldWalls, HeldPose et RempartPose. */
struct FBrecheWalls
{
	static constexpr double Stature = 1.075, Cell = 4.0, FarCm = 8.0;
	/** Surface de chaque pièce (cm, X à droite, Y devant, Z en haut), rangée en cases de Cell. */
	std::vector<FVector> Piece[2];
	std::vector<std::vector<int>> Cells[2];
	/** Cases à moins de FarCm d'une case pleine : ailleurs, rien à chercher. */
	std::vector<char> Close[2];
	static constexpr int Wide = 36;

	static int Slot(const FVector& P)
	{
		const int X = static_cast<int>(std::floor(P.X / Cell)) + Wide / 2, Y = static_cast<int>(std::floor(P.Y / Cell)) + Wide / 2, Z = static_cast<int>(std::floor(P.Z / Cell)) + Wide / 2;
		return X < 0 || Y < 0 || Z < 0 || X >= Wide || Y >= Wide || Z >= Wide ? -1 : (Z * Wide + Y) * Wide + X;
	}

	template <typename FDo>
	static void Around(const FVector& P, FDo Do)
	{
		for (double X = -FarCm; X <= FarCm; X += Cell)
		{
			for (double Y = -FarCm; Y <= FarCm; Y += Cell)
			{
				for (double Z = -FarCm; Z <= FarCm; Z += Cell)
				{
					const int At = Slot(P + FVector(X, Y, Z));
					if (At >= 0) { Do(static_cast<size_t>(At)); }
				}
			}
		}
	}

	bool Read(const std::string& Path)
	{
		std::ifstream In(Path);
		int Side = 0;
		FVector P;
		for (std::vector<std::vector<int>>& C : Cells) { C.assign(static_cast<size_t>(Wide * Wide * Wide), {}); }
		while (In >> Side >> P.X >> P.Y >> P.Z)
		{
			P = P * Stature;
			const int At = Slot(P);
			if (Side < 0 || Side > 1 || At < 0) { return false; }
			Cells[Side][static_cast<size_t>(At)].push_back(static_cast<int>(Piece[Side].size()));
			Piece[Side].push_back(P);
		}
		for (int S = 0; S < 2; ++S)
		{
			Close[S].assign(Cells[S].size(), 0);
			for (const FVector& Each : Piece[S]) { Around(Each, [&](size_t At) { Close[S][At] = 1; }); }
		}
		return !Piece[0].empty() && !Piece[1].empty();
	}

	/** Distance (cm) d'un point à la surface d'une pièce, dans son repère ; FarCm au-delà. */
	double Off(int Side, const FVector& P) const
	{
		const int Here = Slot(P);
		if (Here < 0 || !Close[Side][static_cast<size_t>(Here)]) { return FarCm; }
		double Best = FarCm * FarCm;
		Around(P, [&](size_t At)
		{
			for (const int I : Cells[Side][At]) { Best = FMath::Min(Best, (Piece[Side][static_cast<size_t>(I)] - P).SizeSquared()); }
		});
		return std::sqrt(Best);
	}
};

/** Plus petite distance (cm) entre les avant-bras ou les mains de Brèche et ses remparts : zéro dès que l'un entre dans l'autre. */
struct FWallMargin
{
	bool bOk = false;
	double Cm = 1e9, At = 0.0;
	std::string Where;
	/** Points de peau à moins de 2,5 cm, toutes images confondues : ce qui reste à dégager. */
	int Near = 0;
};

inline FWallMargin WallMarginOf(const FStrikePlay& Strike, const std::string& PosePath, const std::string& ArmPath, const FBrecheWalls& Walls, const FBSFlatJson& Body, const FBSFlatJson* Written, const FBSFlatJson& Bosses, double WalkMS = 0.0)
{
	constexpr double Dt = 1.0 / 60.0, Pi = 3.14159265358979;
	FWallMargin Out;
	FStrikeRun Run;
	FBodySkin Arms;
	if (WalkMS > 0.0) { Run.Walk = [WalkMS](double) { return FVector(0.0, WalkMS, 0.0); }; }
	/** Ce que fait le kit et quand : élan du bras, garde, rempart lancé (bit 0 gauche, bit 1 droite). */
	struct FBeat { double At; bool bSwing, bGuard; int Thrown; };
	std::vector<FBeat> Beats;
	double Start = 0.0, Rest = -1.0;
	for (const FStrikeSeg& Seg : Strike.Segs)
	{
		if (Seg.Kind != 'A' && Rest < 0.0) { Rest = Start; }
		const bool bIdle = Seg.Clip.rfind("kit__", 0) != 0 || Seg.Clip == "kit__charge_hold" || Seg.Clip == "kit__ult_windup" || Seg.Clip.rfind("kit__hit_", 0) == 0;
		const bool bGuard = Seg.Clip == "kit__guard_up";
		if (!bIdle) { Beats.push_back({Start, !bGuard, bGuard, Seg.Clip == "kit__skill_throw" ? 3 : 0}); }
		const int Thrown = Seg.Clip == "kit__combo_1" ? 2 : Seg.Clip == "kit__combo_2" ? 1 : Seg.Clip == "kit__combo_3" ? 3 : 0;
		if (Thrown) { Beats.push_back({Start + Seg.Dur, false, false, Thrown}); }
		Start += Seg.Dur;
	}
	FVector Held(0.69, -0.18, 1.31), Before = Held, From[2];
	double Swing = 0.0, FlownS[2] = {1.0, 1.0};
	int Volley = 0;
	bool bGuard = false, bRead = false;
	size_t Next = 0;
	const bool bPlayed = Run.Play(Strike, PosePath, Body, Written, Bosses, [&](const FBodyRig& Rig, char Kind, double T)
	{
		if (!bRead) { bRead = Arms.Read(ArmPath, Rig.Model.Skeleton); }
		for (double& Flown : FlownS) { Flown += Dt; }
		for (; Next < Beats.size() && Beats[Next].At < T - Dt * 0.5; ++Next)
		{
			const FBeat& Beat = Beats[Next];
			if (Beat.bSwing) { Swing = 1.0; }
			bGuard = bGuard || Beat.bGuard;
			for (int Side = 0; Side < 2; ++Side) { if (Beat.Thrown & (1 << Side)) { From[Side] = Held; FlownS[Side] = 0.0; Volley = Beat.Thrown; } }
		}
		Swing = FMath::Max(Swing - Dt * 4.6, 0.0);
		const double Push = std::sin(Swing * Pi);
		Before = Held;
		Held = Held + ((bGuard ? FVector(0.37, 0.42, 1.31) : FVector(0.69 + Push * 0.24, -0.18 + Push * 0.8, 1.31)) - Held) * (1.0 - std::exp(-16.0 * Dt));
		if (Kind == 'A' || !bRead) { return; }
		const std::vector<FVector> At = Arms.Spots(Rig);
		for (int Side = 0; Side < 2; ++Side)
		{
			const double Sign = Side == 0 ? -1.0 : 1.0, Go = FMath::Min(FlownS[Side] / 0.16, 1.0), Back = FMath::Clamp((FlownS[Side] - 0.16) / 0.28, 0.0, 1.0);
			const double Open = (bGuard ? 0.38 : 0.08) - (FlownS[Side] < 0.44 ? std::sin(Go * Pi) * 0.28 : 0.0);
			const double Cos = std::cos(Open), Sin = std::sin(Open) * -Sign;
			// L'image tombe entre deux ticks du kit, et le bouclier flotte de 4 cm en hauteur
			for (const FVector& Tick : {Before, Held})
			{
				FVector Spot(Tick.X * Sign, Tick.Y, Tick.Z);
				if (FlownS[Side] < 0.44)
				{
					const FVector Left(From[Side].X * Sign, From[Side].Y, From[Side].Z), Far(Volley == 3 ? 0.0 : Left.X, 5.0, 1.31);
					Spot = (Left + (Far - Left) * Go) * (1.0 - Back) + Spot * Back;
				}
				for (const double Bob : {-0.04, 0.0, 0.04})
				{
					const FVector Middle = (Spot + FVector(0.0, 0.0, Bob)) * (100.0 * FBrecheWalls::Stature);
					for (size_t I = 0; I < At.size(); ++I)
					{
						// Le banc regarde vers +Y avec la droite du corps en −X
						const double X = -At[I].X - Middle.X, Y = At[I].Y - Middle.Y;
						const double Cm = Walls.Off(Side, FVector(X * Cos - Y * Sin, X * Sin + Y * Cos, At[I].Z - Middle.Z));
						Out.Near += Cm < 2.5 ? 1 : 0;
						if (Cm < Out.Cm)
						{
							Out.Cm = Cm;
							Out.At = T - Rest;
							Out.Where = std::string(Side == 0 ? "rempart gauche, " : "rempart droit, ") + *Rig.Model.Skeleton.Names[Arms.Points[I][0].Bone];
						}
					}
				}
			}
		}
	});
	Out.bOk = bPlayed && bRead;
	return Out;
}
