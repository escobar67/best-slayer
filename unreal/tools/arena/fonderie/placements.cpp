// Écrit en JSON les poses de FBSFonderieKit : l'aperçu du cloud (preview.py) montre exactement ce que pose le jeu.
#include <cstdio>
#include <string>
#include "Arena/BSFonderieKit.h"
#include "BSFonderieFixture.h"

int main(int Count, char**)
{
	FBSFonderieKit Kit;
	FBSFonderieKit::Build(Count > 1 ? BSFonderieFixture::MakeCourt() : BSFonderieFixture::MakeLayout(), true, Kit);   // un argument : cour du PvP
	std::printf("{\"placements\":[");
	for (int32 i = 0; i < Kit.Placements.Num(); ++i)
	{
		const FBSFonderiePlacement& P = Kit.Placements[i];
		std::string Name;
		for (const TCHAR* C = P.Module; *C; ++C) { Name += static_cast<char>(*C); }
		std::printf("%s[\"%s\",%.3f,%.3f,%.3f,%.4f,%.4f,%.4f,%.4f]", i ? ",\n" : "\n", Name.c_str(), P.Location.X, P.Location.Y, P.Location.Z,
			P.YawDeg, P.Scale.X, P.Scale.Y, P.Scale.Z);
	}
	std::printf("],\n\"lights\":[");
	static const char* const Kinds[] = {"Brazier", "Alcove", "Door", "DoorSill", "BayFill", "Focal", "CourtFill"};
	for (int32 i = 0; i < Kit.Lights.Num(); ++i)
	{
		const FBSFonderieLight& L = Kit.Lights[i];
		std::printf("%s[\"%s\",%.3f,%.3f,%.3f]", i ? ",\n" : "\n", Kinds[static_cast<int>(L.Kind)], L.Location.X, L.Location.Y, L.Location.Z);
	}
	std::printf("]}\n");
	return 0;
}
