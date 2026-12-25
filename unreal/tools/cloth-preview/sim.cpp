// Fait tourner FBSHeroCloth (le code du jeu, sans moteur) sur des poses écrites par cloth_scene.py, qui le compile et le
// lance. Entrée : etoffes.json aplati (texte), puis squelette et images (binaire). Sortie : rotation et place des os, pose par
// pose. Avec les trois derniers fichiers, le corps vivant du jeu (FBSBodyPose) passe d'abord, comme dans FBSHeroPoseProxy.
#include "Animation/BSBodyPose.h"
#include "Hero/Control/BSHeroCape.h"
#include "Hero/Control/BSHeroCloth.h"

#include <chrono>
#include <cstdio>
#include <fstream>
#include <iostream>
#include <string>
#include <vector>

namespace
{
	FBSPoseBone ReadBone(std::ifstream& In)
	{
		double D[8];
		In.read(reinterpret_cast<char*>(D), sizeof(D));
		FBSPoseBone B;
		B.Rot = FBSPoseQuat(D[0], D[1], D[2], D[3]);
		B.Pos = FVector(D[4], D[5], D[6]);
		B.Scale = D[7];
		return B;
	}

	FBSFlatJson ReadFlat(const char* Path)
	{
		FBSFlatJson Out;
		std::ifstream Flat(Path);
		std::string Key, Kind, Value;
		while (std::getline(Flat, Key) && std::getline(Flat, Kind) && std::getline(Flat, Value))
		{
			if (Kind == "n") { Out.AddNumber(FString(Key.c_str()), std::stof(Value)); } else { Out.AddText(FString(Key.c_str()), FString(Value.c_str())); }
		}
		return Out;
	}
}

int main(int Count, char** Args)
{
	if (Count < 9) { std::puts("sim <fiche> <squelette.txt> <images.bin> <sortie.bin> <heros> <arene> <vivante|figee> <bras 0|1> [corps.txt clips.txt allure.bin]"); return 2; }
	const FBSFlatJson File = ReadFlat(Args[1]);
	FBSPoseSkeleton S;
	std::ifstream Bones(Args[2]);
	std::ifstream In(Args[3], std::ios::binary);
	std::string Name;
	int Parent = -1;
	while (Bones >> Name >> Parent) { S.Names.Add(FString(Name.c_str())); S.Parents.Add(Parent); }
	for (int32 I = 0; I < S.Num(); ++I) { S.Rest.Add(ReadBone(In)); }
	FBSHeroClothConfig Config;
	Config.Load(File, FString(Args[5]));
	FBSClothWind Wind;
	Wind.Load(File, FString(Args[6]));
	double Head[2];
	In.read(reinterpret_cast<char*>(Head), sizeof(Head));
	FBSPoseFrame Frame;
	Frame.UnitsPerM = Head[1];
	FBSHeroCloth Cloth;
	const bool bAlive = std::string(Args[7]) == "vivante";
	const bool bArm = std::string(Args[8]) == "1";
	FBSHeroCapeArm Arm;
	Arm.Bind(S);
	if (bAlive && !Cloth.Setup(S, Frame, Config, 0.4f))
	{
		for (const FString& One : Cloth.MissingBones()) { std::cerr << "os absent : " << *One << "\n"; }
		return 1;
	}
	FBSBodyConfig Moves;
	FBSBodyPose Body;
	FBSBodyGaitTable Gait;
	FBSBodyInput Feel;
	std::ifstream Clips;
	const bool bBody = Count >= 12;
	if (bBody)
	{
		Clips.open(Args[10]);
		if (!FBSBodyConfig::Load(ReadFlat(Args[9]), TEXT("body_motion"), FString(Args[5]), Moves) || !Body.Bind(S, Frame, Moves)) { std::cerr << "corps vivant non relié\n"; return 1; }
		std::ifstream Cycle(Args[11], std::ios::binary);
		double Size[2] = {0.0, 0.0};
		if (Body.GetLegs().Num() > 0 && Cycle.read(reinterpret_cast<char*>(Size), sizeof(Size)))
		{
			TArray<TArray<FBSPoseBone>> Frames;
			for (int F = 0; F < static_cast<int>(Size[0]); ++F)
			{
				TArray<FBSPoseBone> One;
				for (int32 I = 0; I < S.Num(); ++I) { One.Add(ReadBone(Cycle)); }
				Frames.Add(One);
			}
			if (!Gait.Build(S, Frame, Body.GetLegs(), Frames, Size[1])) { std::cerr << "allure illisible\n"; return 1; }
		}
	}
	FVector LastPos = FVector::ZeroVector;
	std::ofstream Out(Args[4], std::ios::binary);
	double Deepest = 0.0;
	double Spent = 0.0;
	for (int F = 0; F < static_cast<int>(Head[0]); ++F)
	{
		double Now[3];
		In.read(reinterpret_cast<char*>(Now), sizeof(Now));
		const FBSPoseBone World = ReadBone(In);
		TArray<FBSPoseBone> Locals;
		for (int32 I = 0; I < S.Num(); ++I) { Locals.Add(ReadBone(In)); }
		if (bBody)
		{
			std::string Clip;
			int Serial = 0;
			Clips >> Serial >> Clip;
			Feel.Dt = Now[0];
			Feel.Flat = World;
			Feel.Flat.Pos = World.Pos * 100.0;
			Feel.Flat.Scale = World.Scale * 100.0;
			Feel.Mesh = Feel.Flat;
			Feel.Velocity = F > 0 ? (World.Pos - LastPos) * (100.0 / Now[0]) : FVector::ZeroVector;
			LastPos = World.Pos;
			Feel.bGround = Now[2] > 0.5;
			Feel.Kind = Moves.Classify(FString(Clip.c_str()));
			Feel.ClipSerial = Serial;
			Body.Blend(Feel, Gait.IsValid() ? &Gait : nullptr, Locals);
		}
		if (bArm) { Arm.Apply(S, Locals); }
		if (bBody) { Body.Plant(Feel, Locals); }
		const auto T0 = std::chrono::steady_clock::now();
		if (bAlive) { Cloth.Tick(static_cast<float>(Now[0]), World, Wind, Now[1] > 0.5, Now[2] > 0.5, Locals); }
		Spent += std::chrono::duration<double, std::micro>(std::chrono::steady_clock::now() - T0).count();
		Deepest = FMath::Max(Deepest, Cloth.DeepestM());
		for (int32 I = 0; I < S.Num(); ++I)
		{
			const FBSPoseQuat& Q = Locals[I].Rot;
			const FVector& P = Locals[I].Pos;
			const double D[7] = {Q.X, Q.Y, Q.Z, Q.W, P.X, P.Y, P.Z};
			Out.write(reinterpret_cast<const char*>(D), sizeof(D));
		}
	}
	std::printf("%.1f %.1f\n", Deepest * 1000.0, Spent / Head[0]);
	return 0;
}
