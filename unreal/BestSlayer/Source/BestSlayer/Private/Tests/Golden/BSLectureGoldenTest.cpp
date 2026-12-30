// Ce que le joueur lit et voit bouger, comparé au jeu Godot : chaque cas de BSLectureGolden.h (règles GODOT, écrites par
// unreal/tools/cloud-tests/modules/lecture_golden.golden.gd) est refait en C++ et comparé. Un écart = Unreal ne fait plus
// comme le jeu Godot.
// Couvre les codes de graine partageables (un code copié de Godot ouvre la même partie, et l'inverse) et le champ de
// graine du lancement (mot libre haché comme String.hash), le choix des clips d'animation des ennemis et des boss, la
// cadence de course, et le regroupement et le plafond des chiffres de dégâts.
// Unreal : UnrealEditor-Cmd.exe "<abs>/BestSlayer.uproject" -ExecCmds="Automation RunTests BestSlayer.LectureGolden; Quit" -unattended -nullrhi
// Cloud (logique pure, sans Unreal) : bash unreal/tools/cloud-tests/run.sh lecture_golden

#include "../BSTestMacros.h"

#if defined(BS_CLOUD_TESTS) || WITH_DEV_AUTOMATION_TESTS

#include "CoreMinimal.h"
#include "BSLectureGolden.h"
#include "Presentation/BSClipRules.h"
#include "Presentation/BSCombatFxSim.h"
#include "UI/Menus/BSMenuSeed.h"

#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <string>
#include <vector>

namespace BSLectureGoldenUtil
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
	inline double B(bool V) { return V ? 1.0 : 0.0; }
	inline bool Same(double Got, double Want)
	{
		const double Tol = 1e-4 + 1e-4 * (Want < 0 ? -Want : Want);
		return Got - Want <= Tol && Want - Got <= Tol;
	}
	inline bool Is(const char* A, const char* B) { return std::strcmp(A, B) == 0; }
	inline bool Starts(const char* A, const char* Prefix) { return std::strncmp(A, Prefix, std::strlen(Prefix)) == 0; }
	inline int32 I(double V) { return static_cast<int32>(V < 0 ? V - 0.5 : V + 0.5); }

	inline std::vector<std::string> Parts(const char* S, char Sep)
	{
		std::vector<std::string> Out;
		std::string Cur;
		for (const char* P = S; *P; ++P)
		{
			if (*P == Sep)
			{
				Out.push_back(Cur);
				Cur.clear();
			}
			else
			{
				Cur += *P;
			}
		}
		Out.push_back(Cur);
		return Out;
	}

	inline FString Int64Text(int64 V)
	{
		char Buf[32];
		std::snprintf(Buf, sizeof(Buf), "%lld", static_cast<long long>(V));
		return Str(Buf);
	}

	/** Une fonction pure ; faux si Fn est inconnue. */
	inline bool Run(const BSLectureGolden::FCase& C, double* Got, FString& SGot)
	{
		const double* In = C.In;
		// --- Graines
		if (Is(C.Fn, "seed_encode")) { SGot = BSMenuSeed::Encode(static_cast<int64>(std::strtoll(C.S, nullptr, 10))); return true; }
		if (Is(C.Fn, "seed_parse"))
		{
			const FBSMenuSeedResult R = BSMenuSeed::Parse(Str(C.S));
			Got[0] = B(R.bOk);
			SGot = Int64Text(R.Master);
			return true;
		}
		// --- Clips (états de Godot, même ordre que BSClipRules)
		if (Is(C.Fn, "enemy_hit_allowed")) { Got[0] = B(BSClipRules::EnemyHitAllowed(I(In[0]))); return true; }
		if (Is(C.Fn, "enemy_clip"))
		{
			SGot = BSClipRules::EnemyClip(I(In[0]), In[1], BSLectureGolden::EnemyMoveThreshold, Str(C.S));
			return true;
		}
		if (Is(C.Fn, "boss_hit_allowed")) { Got[0] = B(BSClipRules::BossHitAllowed(I(In[0]))); return true; }
		if (Is(C.Fn, "boss_clip"))
		{
			// S : « attaque|clip en cours|clips du modèle »
			const std::vector<std::string> F = Parts(C.S, '|');
			TSet<FString> Has;
			if (!F[2].empty())
			{
				for (const std::string& Clip : Parts(F[2].c_str(), ',')) { Has.Add(Str(Clip)); }
			}
			SGot = BSClipRules::BossClip(I(In[0]), Str(F[0]), In[1], BSLectureGolden::BossMoveThreshold, Has, Str(F[1]), In[2] > 0.5);
			return true;
		}
		if (Is(C.Fn, "run_rate")) { Got[0] = BSClipRules::RunRate(In[0], BSLectureGolden::RunSpeedRef); return true; }
		// --- Plafond des chiffres : -1 de la place, l'index du plus petit qui cède, -2 le nouveau n'apparaît pas
		if (Is(C.Fn, "number_cap"))
		{
			FBSDamageNumbers N;
			N.Cfg.MaxOnScreen = 0;
			TArray<float> Live;
			if (C.S[0] != '\0')
			{
				for (const std::string& A : Parts(C.S, ','))
				{
					Live.Add(static_cast<float>(std::strtod(A.c_str(), nullptr)));
					N.Add(100 + Live.Num(), 0.f, Live.Last(), false, FVector::ZeroVector);
				}
			}
			N.Cfg.MaxOnScreen = I(In[1]);
			const int32 Shown = N.Add(1, 0.f, In[0], false, FVector::ZeroVector);
			if (Shown == 0)
			{
				Got[0] = -2;
				return true;
			}
			Got[0] = -1;
			if (N.GetItems().Num() == Live.Num() + 1)
			{
				return true;
			}
			// Un chiffre a cédé sa place : lequel manque
			for (int32 K = 0; K < Live.Num(); ++K)
			{
				bool bKept = false;
				for (const FBSDamageNumber& Item : N.GetItems()) { bKept = bKept || Item.TargetId == 101 + K; }
				if (!bKept)
				{
					Got[0] = K;
				}
			}
			return true;
		}
		return false;
	}

	inline bool Step(const BSLectureGolden::FCase& C, FBSDamageNumbers& N, double* Got)
	{
		const double* In = C.In;
		if (Is(C.Fn, "number_new"))
		{
			// damage_number_model.gd(window, max_span, stack) ; sans plafond ni écran chargé, comme le modèle de Godot
			N = FBSDamageNumbers();
			N.Cfg.MergeWindowS = In[0];
			N.Cfg.MergeMaxS = In[1];
			N.Cfg.StackMergeS = In[2];
			N.Cfg.MaxOnScreen = 0;
			return true;
		}
		if (Is(C.Fn, "number_add"))
		{
			const int32 Before = N.GetItems().Num();
			const int32 Total = N.Add(I(In[0]), In[1], In[2], In[3] > 0.5, FVector::ZeroVector);
			const bool bMerged = N.GetItems().Num() == Before;
			const FBSDamageNumber* Hit = nullptr;
			for (const FBSDamageNumber& Item : N.GetItems())
			{
				if (Item.TargetId == I(In[0]) && Item.LastS == static_cast<float>(In[1])) { Hit = &Item; }
			}
			Got[0] = B(bMerged);
			Got[1] = Total;
			Got[2] = Hit ? Hit->Hits : -1;
			Got[3] = B(Hit && Hit->bCrit);
			return true;
		}
		return false;
	}

	/** Compare un cas ; écrit le message d'écart dans Buf. */
	inline bool Check(const BSLectureGolden::FCase& C, bool bKnown, const double* Got, const FString& SGot, char* Buf, size_t Size,
		int32 Index)
	{
		bool bSame = bKnown && SGot == Str(C.SOut);
		for (int32 K = 0; bSame && K < C.NOut; ++K)
		{
			bSame = Same(Got[K], C.Out[K]);
		}
		if (!bSame)
		{
#ifdef BS_CLOUD_TESTS
#define BS_LECTURE_UTF8(S) (*(S))
#else
			// Le texte converti vit jusqu'à la fin de l'appel à snprintf, qui le recopie
#define BS_LECTURE_UTF8(S) TCHAR_TO_UTF8(*(S))
#endif
			std::snprintf(Buf, Size, "#%d %s[%.60s](%g, %g, %g, %g) : C++ [%g, %g, %g, %g] « %.40s » ≠ Godot [%g, %g, %g, %g] « %.40s »%s",
				Index, C.Fn, C.S, C.In[0], C.In[1], C.In[2], C.In[3], Got[0], Got[1], Got[2], Got[3],
				BS_LECTURE_UTF8(SGot), C.Out[0], C.Out[1], C.Out[2], C.Out[3], C.SOut, bKnown ? "" : " (fonction inconnue)");
#undef BS_LECTURE_UTF8
		}
		return bSame;
	}
}

#ifdef BS_CLOUD_TESTS
#define BS_GOLDEN_FAIL(Buf) BSCloud::Fail("cas Godot", Buf)
#else
#define BS_GOLDEN_FAIL(Buf) AddError(FString(UTF8_TO_TCHAR(Buf)))
#endif

/** Fonctions pures dont le nom commence par l'un des préfixes : nombre d'écarts (au plus 40 détaillés). */
#define BS_LECTURE_SCALARS(Prefixes, Failures, Checked) \
	for (const BSLectureGolden::FCase& C : BSLectureGolden::Scalars) \
	{ \
		bool bMine = false; \
		for (const char* P : Prefixes) { bMine = bMine || BSLectureGoldenUtil::Starts(C.Fn, P); } \
		if (!bMine) { continue; } \
		double Got[10] = {0, 0, 0, 0, 0, 0, 0, 0, 0, 0}; \
		FString SGot; \
		const bool bKnown = BSLectureGoldenUtil::Run(C, Got, SGot); \
		char Buf[700]; \
		if (!BSLectureGoldenUtil::Check(C, bKnown, Got, SGot, Buf, sizeof(Buf), Checked) && ++Failures <= 40) { BS_GOLDEN_FAIL(Buf); } \
		++Checked; \
	}

BS_TEST(FBSLectureGoldenSeedTest, "BestSlayer.LectureGolden.SeedCodesAndSeedFieldMatchGodot")
{
	// Arrange : codes et mots écrits dans chaque cas (codes du jeu Godot, recopiés de travers, mots libres, accents, émojis).
	// Act + Assert
	static const char* const Prefixes[] = {"seed_"};
	int32 Checked = 0;
	int32 Failures = 0;
	BS_LECTURE_SCALARS(Prefixes, Failures, Checked);
	BS_TRUE("des cas comparés", Checked > 800);
	BS_EQ("aucun écart avec Godot (codes de graine, champ de graine)", Failures, 0);
	BS_PASS;
}

BS_TEST(FBSLectureGoldenClipsTest, "BestSlayer.LectureGolden.AnimationClipsAndDamageNumberCapMatchGodot")
{
	// Arrange : états, vitesses, clips du modèle et chiffres à l'écran écrits dans chaque cas ; seuils de Godot.
	// Act + Assert
	static const char* const Prefixes[] = {"enemy_", "boss_", "run_", "number_cap"};
	int32 Checked = 0;
	int32 Failures = 0;
	BS_LECTURE_SCALARS(Prefixes, Failures, Checked);
	BS_TRUE("des cas comparés", Checked > 6000);
	BS_EQ("aucun écart avec Godot (clips des ennemis et des boss, cadence de course, plafond des chiffres)", Failures, 0);
	BS_PASS;
}

BS_TEST(FBSLectureGoldenMergeTest, "BestSlayer.LectureGolden.DamageNumbersMergeStepByStepMatchGodot")
{
	using namespace BSLectureGoldenUtil;
	// Arrange : chiffres de dégâts neufs, réglés comme chaque modèle de Godot.
	FBSDamageNumbers Numbers;

	// Act + Assert : chaque coup, dans l'ordre
	int32 Failures = 0;
	int32 Index = 0;
	for (const BSLectureGolden::FCase& C : BSLectureGolden::Steps)
	{
		double Got[10] = {0, 0, 0, 0, 0, 0, 0, 0, 0, 0};
		const bool bKnown = Step(C, Numbers, Got);
		char Buf[700];
		if (!Check(C, bKnown, Got, FString(), Buf, sizeof(Buf), Index) && ++Failures <= 40)
		{
			BS_GOLDEN_FAIL(Buf);
		}
		++Index;
	}
	BS_TRUE("des pas rejoués", Index > 1400);
	BS_EQ("aucun écart avec Godot (regroupement des chiffres de dégâts)", Failures, 0);
	BS_PASS;
}

#undef BS_LECTURE_SCALARS
#undef BS_GOLDEN_FAIL

#endif
