// Écrit le décor et les collisions d'une carte en binaire pour l'aperçu du cloud (preview_hlsl.py).
// Usage : preview_export <nuit|jour|obs> <graine de partie> <fichier de sortie>
#include "Arena/Cour/BSCourDecor.h"
#include "Arena/Cour/BSCourTestData.h"

#include <cstdio>
#include <cstring>
#include <cstdlib>

namespace
{
	std::FILE* Out = nullptr;
	void I(int32 V) { std::fwrite(&V, 4, 1, Out); }
	void F(double V) { const float X = static_cast<float>(V); std::fwrite(&X, 4, 1, Out); }
	void V3(const FVector& V) { F(V.X); F(V.Y); F(V.Z); }
	void Text(const char* T) { const int32 N = static_cast<int32>(std::strlen(T)); I(N); std::fwrite(T, 1, static_cast<size_t>(N), Out); }
}

int main(int Argc, char** Argv)
{
	if (Argc < 4)
	{
		return 2;
	}
	const EBSCourPlace Place = !std::strcmp(Argv[1], "jour") ? EBSCourPlace::Jour : (!std::strcmp(Argv[1], "obs") ? EBSCourPlace::Observatoire : EBSCourPlace::Nuit);
	bool bOk = false;
	FBSCourLayout L = BSCourTestData::Read(Place, bOk);
	if (!bOk)
	{
		return 3;
	}
	L.Generate(FBSCourLayout::ReliefSeedOf(std::strtoull(Argv[2], nullptr, 10)));
	L.ClearBossWay();
	FBSCourDecor D;
	FBSCourDecor::Build(L, D);
	Out = std::fopen(Argv[3], "wb");
	I(D.Blocks.Num());
	for (const FBSCourBlock& B : D.Blocks)
	{
		Text(*B.Name);
		I(B.bCastShadow ? 1 : 0);
		V3(B.AxisX); V3(B.AxisY); V3(B.AxisZ); V3(B.Origin);
		int32 Used = 0;
		for (const FBSCourSection& S : B.Sections) { Used += S.IsEmpty() ? 0 : 1; }
		I(Used);
		for (int32 m = 0; m < static_cast<int32>(EBSCourMat::Count); ++m)
		{
			const FBSCourSection& S = B.Sections[m];
			if (S.IsEmpty()) { continue; }
			Text(*FString(FBSCourDecor::MaterialName(static_cast<EBSCourMat>(m))));
			I(S.Vertices.Num());
			for (const FVector& V : S.Vertices) { V3(V); }
			for (const FVector& V : S.Normals) { V3(V); }
			for (const FVector2D& V : S.UV1) { F(V.X); F(V.Y); }
			for (const FLinearColor& C : S.Colors) { F(C.R); F(C.G); F(C.B); F(C.A); }
			I(S.Triangles.Num());
			for (const int32 T : S.Triangles) { I(T); }
		}
	}
	I(D.Lights.Num());
	for (const FBSCourLight& Li : D.Lights) { I(static_cast<int32>(Li.Kind)); V3(Li.Location); }
	std::fclose(Out);
	std::printf("%s : %d triangles, %d sommets, %d blocs, %d lumières\n", Argv[1], D.TriangleCount(), D.VertexCount(), D.Blocks.Num(), D.Lights.Num());
	for (const FBSCourBlock& B : D.Blocks) { std::printf("  %-10s %d\n", *B.Name, B.TriangleCount()); }
	return 0;
}
