// Écrit le décor du Radôme 12 tel que le jeu le construit (FBSRadomeDecor) : l'aperçu du cloud montre la même géométrie.
#include <cstdio>
#include "Arena/Radome/BSRadomeDecor.h"
#include "BSRadomeJsonFixture.h"

int main()
{
	FBSFlatJson Arena, Maps, Grade;
	BSRadomeJsonFixture::LoadArena(Arena);
	BSRadomeJsonFixture::LoadMaps(Maps);
	BSRadomeJsonFixture::LoadGrade(Grade);
	static FBSRadomeLayout Layout;
	TArray<FString> Errors;
	if (!FBSRadomeLayout::Parse(Arena, Maps, Grade, Layout, Errors)) { return 1; }
	static FBSRadomeDecor Decor;
	FBSRadomeDecor::Build(Layout, FBSRadomeModules(), Decor);
	std::printf("{\"sections\":{");
	for (int32 S = 0; S < static_cast<int32>(EBSRadomeMat::Count); ++S)
	{
		const FBSRadomeSection& Part = Decor.Sections[S];
		std::printf("%s\"%s\":{\"v\":[", S ? ",\n" : "", *FString(FBSRadomeDecor::MaterialName(static_cast<EBSRadomeMat>(S))));
		for (int32 I = 0; I < Part.Vertices.Num(); ++I) { std::printf("%s%.1f,%.1f,%.1f", I ? "," : "", Part.Vertices[I].X, Part.Vertices[I].Y, Part.Vertices[I].Z); }
		std::printf("],\"s\":[");
		for (int32 I = 0; I < Part.Shade.Num(); ++I) { std::printf("%s%.2f", I ? "," : "", Part.Shade[I]); }
		std::printf("],\"t\":[");
		for (int32 I = 0; I < Part.Triangles.Num(); ++I) { std::printf("%s%d", I ? "," : "", Part.Triangles[I]); }
		std::printf("]}");
	}
	std::printf("},\n\"placements\":[");
	for (int32 I = 0; I < Decor.Placements.Num(); ++I)
	{
		const FBSRadomePlacement& P = Decor.Placements[I];
		std::printf("%s[\"%s\"", I ? ",\n" : "", *P.Module);
		for (const FVector& V : {P.AxisX, P.AxisY, P.AxisZ, P.Origin}) { std::printf(",%.4f,%.4f,%.4f", V.X, V.Y, V.Z); }
		std::printf("]");
	}
	std::printf("],\n\"lights\":[");
	for (int32 I = 0; I < Decor.Lights.Num(); ++I)
	{
		const FBSRadomeLight& L = Decor.Lights[I];
		std::printf("%s[%d,%.1f,%.1f,%.1f,%.3f]", I ? "," : "", static_cast<int>(L.Kind), L.Location.X, L.Location.Y, L.Location.Z, L.Energy);
	}
	std::printf("],\"pieces\":[");
	int32 K = 0;
	for (const FBSRadomeModulePiece& P : FBSRadomeDecor::ModulePieces()) { std::printf("%s[\"%s\",\"%s\",\"%s\"]", K++ ? "," : "", *FString(P.Module), *FString(P.Node), *FString(FBSRadomeDecor::MaterialName(P.Material))); }
	std::printf("]}\n");
	return 0;
}
