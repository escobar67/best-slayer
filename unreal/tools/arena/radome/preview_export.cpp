// Écrit le décor du Radôme en binaire pour l'aperçu du cloud (cour/preview_hlsl.py, même format que cour/preview_export.cpp).
// Usage : preview_export <fichier de sortie>. Les poses des modules GLB suivent les lumières.
#include "Arena/Radome/BSRadomeDecor.h"
#include "BSRadomeJsonFixture.h"

#include <cstdio>
#include <cstring>

namespace
{
	std::FILE* Out = nullptr;
	void I(int32 V) { std::fwrite(&V, 4, 1, Out); }
	void F(double V) { const float X = static_cast<float>(V); std::fwrite(&X, 4, 1, Out); }
	void V3(const FVector& V) { F(V.X); F(V.Y); F(V.Z); }
	void Text(const char* T) { const int32 N = static_cast<int32>(std::strlen(T)); I(N); std::fwrite(T, 1, static_cast<size_t>(N), Out); }
	void Name(const FString& T) { Text(*T); }
	void Name(const char* T) { Text(T); }
}

int main(int Argc, char** Argv)
{
	if (Argc < 2) { return 2; }
	FBSFlatJson Arena, Maps, Grade;
	BSRadomeJsonFixture::LoadArena(Arena);
	BSRadomeJsonFixture::LoadMaps(Maps);
	BSRadomeJsonFixture::LoadGrade(Grade);
	FBSRadomeLayout L;
	TArray<FString> Errors;
	if (!FBSRadomeLayout::Parse(Arena, Maps, Grade, L, Errors)) { return 3; }
	static FBSRadomeDecor D;
	FBSRadomeDecor::Build(L, FBSRadomeModules(), D);
	Out = std::fopen(Argv[1], "wb");
	I(2);
	for (int32 Shadow = 0; Shadow < 2; ++Shadow)
	{
		Text(Shadow ? "Decor" : "DecorSansOmbre");
		I(Shadow);
		V3(FVector(1, 0, 0)); V3(FVector(0, 1, 0)); V3(FVector(0, 0, 1)); V3(FVector(0, 0, 0));
		const auto Mine = [&](int32 M) { return !D.Sections[M].IsEmpty() && FBSRadomeDecor::CastsShadow(static_cast<EBSRadomeMat>(M)) == (Shadow == 1); };
		int32 Used = 0;
		for (int32 M = 0; M < static_cast<int32>(EBSRadomeMat::Count); ++M) { Used += Mine(M) ? 1 : 0; }
		I(Used);
		for (int32 M = 0; M < static_cast<int32>(EBSRadomeMat::Count); ++M)
		{
			if (!Mine(M)) { continue; }
			const FBSRadomeSection& S = D.Sections[M];
			Name(FBSRadomeDecor::MaterialName(static_cast<EBSRadomeMat>(M)));
			I(S.Vertices.Num());
			for (const FVector& V : S.Vertices) { V3(V); }
			for (const FVector& V : S.Normals) { V3(V); }
			for (int32 K = 0; K < S.Vertices.Num(); ++K) { const FVector2D UV = K < S.UV1.Num() ? S.UV1[K] : FVector2D(0.0, 0.0); F(UV.X); F(UV.Y); }
			for (int32 K = 0; K < S.Vertices.Num(); ++K) { F(K < S.Shade.Num() ? S.Shade[K] : 0.5f); F(0); F(0); F(1); }
			I(S.Triangles.Num());
			for (const int32 T : S.Triangles) { I(T); }
		}
	}
	I(D.Lights.Num());
	for (const FBSRadomeLight& Li : D.Lights)
	{
		I(static_cast<int32>(Li.Kind));
		V3(Li.Location);
		F(FBSRadomeRgb::ToLinear(Li.Color.R)); F(FBSRadomeRgb::ToLinear(Li.Color.G)); F(FBSRadomeRgb::ToLinear(Li.Color.B)); F(Li.Energy);
	}
	I(D.Placements.Num());
	for (const FBSRadomePlacement& P : D.Placements) { Name(P.Module); V3(P.AxisX); V3(P.AxisY); V3(P.AxisZ); V3(P.Origin); }
	I(FBSRadomeDecor::ModulePieces().Num());
	for (const FBSRadomeModulePiece& P : FBSRadomeDecor::ModulePieces())
	{
		Name(P.Module); Name(P.Node); Name(FBSRadomeDecor::MaterialName(P.Material)); I(FBSRadomeDecor::CastsShadow(P.Material) ? 1 : 0);
	}
	std::fclose(Out);
	std::printf("radome : %d lumières, %d modules\n", D.Lights.Num(), D.Placements.Num());
	return 0;
}
