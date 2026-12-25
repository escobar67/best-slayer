#include "BSTestMacros.h"

#if defined(BS_CLOUD_TESTS)

#include "UI/Hud/BSLockMark.h"

#include <cstdio>
#include <cstdlib>
#include <string>

// Repère de la cible verrouillée : deux mors différents, qui n'écrivent rien sur la cible et ne se touchent jamais.

namespace
{
	void MarkDump(FILE* F, const char* Name, float R, float Open)
	{
		for (const float Rim : {2.f, 0.f})
		{
			for (const bool bLong : {false, true})
			{
				const FBSLockMark::FJaw Jaw = FBSLockMark::Jaw(bLong, R, Open, Rim);
				std::fprintf(F, "{\"mark\":\"%s\",\"r\":%.1f,\"rim\":%.0f,\"poly\":[", Name, static_cast<double>(R), static_cast<double>(Rim));
				for (int32 I = 0; I < Jaw.Inner.Num(); ++I) { std::fprintf(F, "%s[%.2f,%.2f]", I ? "," : "", Jaw.Inner[I].X, Jaw.Inner[I].Y); }
				for (int32 I = Jaw.Outer.Num() - 1; I >= 0; --I) { std::fprintf(F, ",[%.2f,%.2f]", Jaw.Outer[I].X, Jaw.Outer[I].Y); }
				std::fprintf(F, "]}\n");
			}
		}
	}
}

BS_TEST(FBSLockMarkTest, "BestSlayer.Camera.Cible.Repere")
{
	for (const float R : {26.f, 40.f, 62.f})
	{
		for (const float Open : {0.f, 0.5f, 1.f})
		{
			const FBSLockMark::FJaw Short = FBSLockMark::Jaw(false, R, Open, 0.f);
			const FBSLockMark::FJaw Long = FBSLockMark::Jaw(true, R, Open, 0.f);
			double Between = 1e9;
			for (int32 I = 0; I < Short.Inner.Num(); ++I)
			{
				BS_TRUE("le milieu de la cible reste libre", Short.Inner[I].Size() > 0.55 * R && Long.Inner[I].Size() > 0.55 * R);
				for (int32 K = 0; K < Long.Inner.Num(); ++K) { Between = FMath::Min(Between, (Short.Inner[I] - Long.Inner[K]).Size()); }
			}
			BS_TRUE("deux mors séparés : jamais un cercle", Between > 0.35 * R);
		}
	}
	BS_NEAR("petite cible, repère lisible", FBSLockMark::Radius(8.f), 26.0, 1e-4);
	BS_NEAR("boss géant, repère sobre", FBSLockMark::Radius(900.f), 62.0, 1e-4);
	BS_TRUE("se referme en 0,16 s", FBSLockMark::Opening(0.f, 0.f, false) == 1.f && FBSLockMark::Opening(0.16f, 1.f, false) == 0.f);
	BS_TRUE("cible cachée : la pince s'ouvre et pâlit", FBSLockMark::Opening(1.f, 0.2f, false) > 0.5f && FBSLockMark::Alpha(1.f, 0.2f) < 0.5f);
	BS_TRUE("mouvements réduits : elle ne bouge pas", FBSLockMark::Opening(0.f, 0.f, true) == 0.f);
	if (const char* Path = std::getenv("BS_MARK_DUMP"))
	{
		if (FILE* F = std::fopen(Path, "w"))
		{
			MarkDump(F, "tenue", 62.f, 0.f);
			MarkDump(F, "tenue_petite", 26.f, 0.f);
			MarkDump(F, "prise", 62.f, 0.5f);
			MarkDump(F, "cachee", 62.f, 0.6f);
			std::fclose(F);
		}
	}
	BS_PASS;
}

#endif
