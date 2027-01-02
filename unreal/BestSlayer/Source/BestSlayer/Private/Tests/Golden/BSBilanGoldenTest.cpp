// Bilan de fin de partie, boss final et cadrage du boss, comparés au jeu Godot : chaque cas de BSBilanGolden.h (règles
// GODOT, écrites par unreal/tools/cloud-tests/modules/bilan_golden.golden.gd) est refait en C++ et comparé. Un écart =
// Unreal ne fait plus comme le jeu Godot.
// Couvre « d'où viennent tes dégâts » et les objets décisifs de l'écran de fin (avec le vrai bloc hud.json > end_recap lu
// par le catalogue des menus, et de vrais objets), les sources compactes, le boss final tiré de la graine (même graine,
// même boss dans les deux jeux) et le cadrage du boss à son entrée (champ, lacet et tangage, rattrapage de l'angle).
// Les textes (libellés, nombres groupés, pourcentages) suivent la langue de chaque jeu : ils ne sont pas comparés.
// Unreal : UnrealEditor-Cmd.exe "<abs>/BestSlayer.uproject" -ExecCmds="Automation RunTests BestSlayer.BilanGolden; Quit" -unattended -nullrhi
// Cloud (logique pure, sans Unreal) : bash unreal/tools/cloud-tests/run.sh bilan_golden

#include "../BSTestMacros.h"

#if defined(BS_CLOUD_TESTS) || WITH_DEV_AUTOMATION_TESTS

#include "CoreMinimal.h"
#include "BSBilanGolden.h"
#include "Match/BSMatchRules.h"
#include "Presentation/BSBossArrival.h"
#include "UI/Menus/BSMenuCatalog.h"
#include "UI/Menus/BSMenuEnd.h"

#if defined(BS_CLOUD_TESTS)
#include "BSMenuFixture.h"
#else
#include "UI/Menus/BSMenuDataLoader.h"
#endif

#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <string>
#include <vector>

namespace BSBilanGoldenUtil
{
	inline FString Str(const char* S)
	{
#ifdef BS_CLOUD_TESTS
		return FString(S);
#else
		return FString(UTF8_TO_TCHAR(S));
#endif
	}
	inline FString Str(const std::string& S) { return Str(S.c_str()); }
	inline bool Same(double Got, double Want)
	{
		const double Tol = 1e-4 + 1e-4 * (Want < 0 ? -Want : Want);
		return Got - Want <= Tol && Want - Got <= Tol;
	}
	inline bool Is(const char* A, const char* B) { return std::strcmp(A, B) == 0; }
	inline bool Starts(const char* A, const char* Prefix) { return std::strncmp(A, Prefix, std::strlen(Prefix)) == 0; }
	inline int32 I(double V) { return static_cast<int32>(V < 0 ? V - 0.5 : V + 0.5); }
	inline float F(double V) { return static_cast<float>(V); }

	inline std::vector<std::string> Parts(const std::string& S, char Sep)
	{
		std::vector<std::string> Out;
		if (S.empty())
		{
			return Out;
		}
		std::string Cur;
		for (const char C : S)
		{
			if (C == Sep)
			{
				Out.push_back(Cur);
				Cur.clear();
			}
			else
			{
				Cur += C;
			}
		}
		Out.push_back(Cur);
		return Out;
	}

	/** Fichiers du jeu tels quels (données de Godot, sans les réglages d'Unreal). */
	inline FBSMenuFiles LoadFiles()
	{
		FBSMenuFiles F;
#if defined(BS_CLOUD_TESTS)
		F.Po = FString(BSMenuFixture::Po());
		auto Fill = [](FBSFlatJson& Out, const std::string& Name)
		{
			const auto It = BSMenuFixture::Files().find(Name);
			if (It == BSMenuFixture::Files().end())
			{
				return;
			}
			for (const BSMenuFixture::FEntry& E : It->second)
			{
				if (E.Text != nullptr)
				{
					Out.AddText(FString(E.Key), FString(E.Text));
				}
				else
				{
					Out.AddNumber(FString(E.Key), E.Number);
				}
			}
		};
		Fill(F.Hud, "hud.json");
		Fill(F.Maps, "arena_maps.json");
		Fill(F.MapArt, "map_art.json");
		Fill(F.Waves, "arena_waves.json");
		Fill(F.Meta, "meta.json");
		Fill(F.Credits, "credits.json");
		Fill(F.Alpha, "alpha.json");
		Fill(F.Items, "loot_items.json");
		Fill(F.Mutators, "mutators.json");
		Fill(F.CardArt, "card_art.json");
		for (const FString& Id : BSMenuCatalog::HeroIds())
		{
			FBSFlatJson J;
			Fill(J, "heroes/" + std::string(*Id) + ".json");
			F.Heroes.Add(J);
		}
#else
		TArray<FString> LoadErrors;
		BSMenuDataLoader::LoadFiles(F, LoadErrors);
#endif
		return F;
	}

	inline const FBSMenuCatalog& Catalog()
	{
		static FBSMenuCatalog Built;
		static bool bBuilt = false;
		if (!bBuilt)
		{
			bBuilt = true;
			TArray<FString> Errors;
			BSMenuCatalog::Build(LoadFiles(), FBSMenuAvailability(), Built, Errors);
		}
		return Built;
	}

	/** Partie du cas : S = « étiquette=dégâts,… | id,… ». */
	inline FBSMenuEndRun Run(const BSBilanGolden::FCase& C)
	{
		FBSMenuEndRun R;
		const std::vector<std::string> Halves = Parts(C.S, '|');
		for (const std::string& P : Parts(Halves[0], ','))
		{
			const size_t Eq = P.rfind('=');
			FBSMenuTagDamage D;
			D.Tag = Str(P.substr(0, Eq));
			D.Damage = std::strtoll(P.c_str() + Eq + 1, nullptr, 10);
			R.ByTag.Add(D);
		}
		for (const std::string& Id : Parts(Halves.size() > 1 ? Halves[1] : std::string(), ','))
		{
			for (const BSBilanGolden::FItem& It : BSBilanGolden::Items)
			{
				if (Id == It.Id)
				{
					FBSMenuPicked P;
					P.Id = Str(It.Id);
					P.Name = P.Id;
					P.Rarity = Str(It.Rarity);
					P.Special = Str(It.Special);
					P.Kit = Str(It.Kit);
					R.Picked.Add(P);
					break;
				}
			}
		}
		return R;
	}

	inline FBSMenuCatalog Tuned(const BSBilanGolden::FCase& C)
	{
		FBSMenuCatalog Cat = Catalog();
		Cat.End.MaxSources = I(C.In[0]);
		Cat.End.MaxItems = I(C.In[1]);
		Cat.End.MinItemShare = F(C.In[2]);
		return Cat;
	}

	inline FString Row(const FString& Key, int64 Damage, const FString& Rarity)
	{
		char Buf[32];
		std::snprintf(Buf, sizeof(Buf), ":%lld:", static_cast<long long>(Damage));
		return Key + Str(Buf) + Rarity;
	}

	inline FString Joined(const TArray<FString>& Text)
	{
		FString Out;
		for (int32 K = 0; K < Text.Num(); ++K)
		{
			Out += (K > 0 ? FString(TEXT(";")) : FString()) + Text[K];
		}
		return Out;
	}

	inline double Wrap180(double Deg)
	{
		while (Deg >= 180.0) { Deg -= 360.0; }
		while (Deg < -180.0) { Deg += 360.0; }
		return Deg;
	}

	/** Une règle ; renvoie le nombre de sorties numériques, −1 si Fn est inconnue. */
	inline int32 Exec(const BSBilanGolden::FCase& C, double* Got, FString& SGot)
	{
		const double* In = C.In;
		if (Is(C.Fn, "recap_classify")) { SGot = BSMenuEndModel::Classify(Catalog(), Str(C.S)); return 0; }
		if (Is(C.Fn, "recap_sources") || Is(C.Fn, "recap_compact"))
		{
			const FBSMenuCatalog Cat = Tuned(C);
			TArray<FBSMenuSource> Rows = BSMenuEndModel::Sources(Cat, Run(C));
			if (Is(C.Fn, "recap_compact"))
			{
				Rows = BSMenuEndModel::Compact(Cat.Texts, Rows, I(In[3]));
				SGot = FString::FromInt(Rows.Num());
			}
			TArray<FString> Text;
			int32 N = 0;
			for (const FBSMenuSource& S : Rows)
			{
				Text.Add(Row(S.Key, S.Damage, S.Rarity));
				if (N < 12) { Got[N++] = S.Share; }
			}
			if (Is(C.Fn, "recap_sources"))
			{
				SGot = Joined(Text);
			}
			return N;
		}
		if (Is(C.Fn, "recap_decisive"))
		{
			const FBSMenuEndRun R = Run(C);
			TArray<FString> Ids;
			for (const FBSMenuPicked& P : R.Picked)
			{
				if (!Ids.Contains(P.Id)) { Ids.Add(P.Id); }
			}
			TArray<FString> Text;
			int32 N = 0;
			for (const FBSMenuDecisive& D : BSMenuEndModel::Decisive(Tuned(C), R))
			{
				Text.Add(Row(Ids.IsValidIndex(D.Pick) ? Ids[D.Pick] : FString(TEXT("?")), D.Count, D.Rarity));
				if (N < 12) { Got[N++] = D.Share; }
			}
			SGot = Joined(Text);
			return N;
		}
		if (Is(C.Fn, "final_boss"))
		{
			// S : « boss du mode|tirage|graine »
			const std::vector<std::string> F3 = Parts(C.S, '|');
			FBSMatchModeRules Mode;
			Mode.FinalBoss = Str(F3[0]);
			TArray<FString> Pool;
			for (const std::string& B : Parts(F3[1], ',')) { Pool.Add(Str(B)); }
			SGot = BSMatchRules::FinalBossFor(Mode, Pool, static_cast<uint64>(std::strtoll(F3[2].c_str(), nullptr, 10)));
			return 0;
		}
		if (Is(C.Fn, "zoom_fov")) { Got[0] = BSBossArrival::ZoomFov(F(In[0]), F(In[1]), F(In[2]), F(In[3]), F(In[4])); return 1; }
		if (Is(C.Fn, "look_angles"))
		{
			float Yaw = 0.f;
			float Pitch = 0.f;
			const bool bOk = BSBossArrival::LookAngles(FVector(In[0], In[1], In[2]), FVector(In[3], In[4], In[5]), Yaw, Pitch);
			Got[0] = bOk ? 1.0 : 0.0;
			Got[1] = bOk ? Wrap180(Yaw) : 0.0;
			Got[2] = bOk ? Pitch : 0.0;
			return 3;
		}
		if (Is(C.Fn, "approach"))
		{
			Got[0] = Wrap180(BSBossArrival::ApproachDeg(F(In[0]), F(In[1]), F(In[2]), F(In[3])));
			return 1;
		}
		return -1;
	}

	inline bool Check(const BSBilanGolden::FCase& C, int32 NGot, const double* Got, const FString& SGot, char* Buf, size_t Size,
		int32 Index)
	{
		bool bSame = NGot == C.NOut && SGot == Str(C.SOut);
		for (int32 K = 0; bSame && K < C.NOut; ++K)
		{
			bSame = Same(Got[K], C.Out[K]);
		}
		if (!bSame)
		{
#ifdef BS_CLOUD_TESTS
#define BS_BILAN_UTF8(S) (*(S))
#else
#define BS_BILAN_UTF8(S) TCHAR_TO_UTF8(*(S))
#endif
			std::snprintf(Buf, Size, "#%d %s[%.120s](%g, %g, %g, %g) : C++ %d [%g, %g, %g] « %.120s » ≠ Godot %d [%g, %g, %g] « %.120s »%s",
				Index, C.Fn, C.S, C.In[0], C.In[1], C.In[2], C.In[3], NGot, Got[0], Got[1], Got[2], BS_BILAN_UTF8(SGot), C.NOut,
				C.Out[0], C.Out[1], C.Out[2], C.SOut, NGot < 0 ? " (fonction inconnue)" : "");
#undef BS_BILAN_UTF8
		}
		return bSame;
	}
}

#ifdef BS_CLOUD_TESTS
#define BS_GOLDEN_FAIL(Buf) BSCloud::Fail("cas Godot", Buf)
#else
#define BS_GOLDEN_FAIL(Buf) AddError(FString(UTF8_TO_TCHAR(Buf)))
#endif

/** Cas dont le nom commence par l'un des préfixes : nombre d'écarts (au plus 40 détaillés). */
#define BS_BILAN_CASES(Prefixes, Failures, Checked) \
	for (const BSBilanGolden::FCase& C : BSBilanGolden::Cases) \
	{ \
		bool bMine = false; \
		for (const char* P : Prefixes) { bMine = bMine || BSBilanGoldenUtil::Starts(C.Fn, P); } \
		if (!bMine) { continue; } \
		double Got[12] = {}; \
		FString SGot; \
		const int32 NGot = BSBilanGoldenUtil::Exec(C, Got, SGot); \
		char Buf[900]; \
		if (!BSBilanGoldenUtil::Check(C, NGot, Got, SGot, Buf, sizeof(Buf), Checked) && ++Failures <= 40) { BS_GOLDEN_FAIL(Buf); } \
		++Checked; \
	}

BS_TEST(FBSBilanGoldenRecapTest, "BestSlayer.BilanGolden.DamageSourcesAndDecisiveItemsMatchGodot")
{
	// Arrange : dégâts par étiquette, objets ramassés (doublons compris) et plafonds écrits dans chaque cas ; vrai bloc
	// hud.json > end_recap lu par le catalogue des menus.
	BS_TRUE("le catalogue connaît les étiquettes de coup", BSBilanGoldenUtil::Catalog().TagRules.Num() > 40);
	// Act + Assert
	static const char* const Prefixes[] = {"recap_"};
	int32 Checked = 0;
	int32 Failures = 0;
	BS_BILAN_CASES(Prefixes, Failures, Checked);
	BS_TRUE("des cas comparés", Checked > 2000);
	BS_EQ("aucun écart avec Godot (pièces du kit, sources de dégâts, objets décisifs, sources compactes)", Failures, 0);
	BS_PASS;
}

BS_TEST(FBSBilanGoldenFinalBossTest, "BestSlayer.BilanGolden.FinalBossFromSeedMatchesGodot")
{
	// Arrange : graines 64 bits (négatives, extrêmes) et tirages écrits dans chaque cas.
	// Act + Assert : même graine, même boss final
	static const char* const Prefixes[] = {"final_boss"};
	int32 Checked = 0;
	int32 Failures = 0;
	BS_BILAN_CASES(Prefixes, Failures, Checked);
	BS_TRUE("des cas comparés", Checked > 300);
	BS_EQ("aucun écart avec Godot (boss final tiré de la graine)", Failures, 0);
	BS_PASS;
}

BS_TEST(FBSBilanGoldenFocusTest, "BestSlayer.BilanGolden.BossFramingMatchesGodot")
{
	// Arrange : tailles, distances, positions (cm, axes d'Unreal) et angles écrits dans chaque cas.
	// Act + Assert
	static const char* const Prefixes[] = {"zoom_fov", "look_angles", "approach"};
	int32 Checked = 0;
	int32 Failures = 0;
	BS_BILAN_CASES(Prefixes, Failures, Checked);
	BS_TRUE("des cas comparés", Checked > 400);
	BS_EQ("aucun écart avec Godot (champ, lacet et tangage, rattrapage de l'angle)", Failures, 0);
	BS_PASS;
}

#undef BS_BILAN_CASES
#undef BS_GOLDEN_FAIL

#endif
