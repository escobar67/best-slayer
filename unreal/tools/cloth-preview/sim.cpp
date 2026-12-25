// Fait tourner FBSHeroCloth (le code du jeu, sans moteur) sur des poses écrites par cloth_scene.py, qui le compile et le
// lance. Entrée : etoffes.json aplati (texte), puis squelette et images (binaire). Sortie : rotations des os, pose par pose.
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
}

int main(int Count, char** Args)
{
	if (Count < 9) { std::puts("sim <fiche> <squelette.txt> <images.bin> <sortie.bin> <heros> <arene> <vivante|figee> <bras 0|1>"); return 2; }
	FBSFlatJson File;
	std::ifstream Flat(Args[1]);
	std::string Key, Kind, Value;
	while (std::getline(Flat, Key) && std::getline(Flat, Kind) && std::getline(Flat, Value))
	{
		if (Kind == "n") { File.AddNumber(FString(Key.c_str()), std::stof(Value)); } else { File.AddText(FString(Key.c_str()), FString(Value.c_str())); }
	}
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
		if (bArm) { Arm.Apply(S, Locals); }
		const auto T0 = std::chrono::steady_clock::now();
		if (bAlive) { Cloth.Tick(static_cast<float>(Now[0]), World, Wind, Now[1] > 0.5, Now[2] > 0.5, Locals); }
		Spent += std::chrono::duration<double, std::micro>(std::chrono::steady_clock::now() - T0).count();
		Deepest = FMath::Max(Deepest, Cloth.DeepestM());
		for (int32 I = 0; I < S.Num(); ++I)
		{
			const FBSPoseQuat& Q = Locals[I].Rot;
			const double D[4] = {Q.X, Q.Y, Q.Z, Q.W};
			Out.write(reinterpret_cast<const char*>(D), sizeof(D));
		}
	}
	std::printf("%.1f %.1f\n", Deepest * 1000.0, Spent / Head[0]);
	return 0;
}
