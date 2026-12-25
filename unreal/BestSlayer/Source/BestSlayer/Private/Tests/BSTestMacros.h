#pragma once

// Macros de test communes : le même fichier de tests tourne
//  - dans Unreal (tests d'automatisation « BestSlayer.* », sur le PC) ;
//  - dans le cloud avec g++ (BS_CLOUD_TESTS, unreal/tools/cloud-tests/run.sh), pour la logique pure seulement.
// BS_TEST(Classe, "BestSlayer.Groupe.Nom") { ... BS_PASS; }

#ifdef BS_CLOUD_TESTS

#include <cmath>
#include <cstdio>
#include <functional>
#include <string>
#include <vector>

namespace BSCloud
{
	struct FCase { const char* Name; std::function<void()> Body; };
	inline std::vector<FCase>& Cases() { static std::vector<FCase> C; return C; }
	inline int& Failures() { static int F = 0; return F; }
	inline const char*& Current() { static const char* C = ""; return C; }
	/** Pendant le rejeu dans une autre langue (BSLangueProbe.h), les attentes écrites en français ne comptent pas. */
	inline bool& Muted() { static bool B = false; return B; }
	using FReplay = int (*)(const std::vector<FCase*>&);
	inline FReplay& ReplayHook() { static FReplay H = nullptr; return H; }
	using FDrew = bool& (*)();
	inline FDrew& DrewHook() { static FDrew H = nullptr; return H; }
	struct FRegister { FRegister(const char* N, std::function<void()> B) { Cases().push_back({N, B}); } };
	inline void Fail(const char* What, const std::string& Detail)
	{
		if (Muted()) { return; }
		++Failures();
		std::printf("  ÉCHEC [%s] %s : %s\n", Current(), What, Detail.c_str());
	}
	template <typename A, typename B> void Eq(const char* What, const A& X, const B& Y)
	{
		if (!(X == Y)) Fail(What, std::to_string(static_cast<double>(X)) + " ≠ " + std::to_string(static_cast<double>(Y)));
	}
	inline void Near(const char* What, double X, double Y, double Tol)
	{
		if (std::fabs(X - Y) > Tol) Fail(What, std::to_string(X) + " ≠ " + std::to_string(Y));
	}
	inline void True(const char* What, bool B) { if (!B) Fail(What, "faux"); }
}

#define BS_TEST(Class, Pretty) \
	static void Class##_Body(); \
	static BSCloud::FRegister Class##_Reg(Pretty, &Class##_Body); \
	static void Class##_Body()
#define BS_EQ(What, A, B) BSCloud::Eq(What, A, B)
#ifndef TCHAR_TO_UTF8
#define TCHAR_TO_UTF8(S) S // sans moteur, un TCHAR est déjà un char
#endif
#define BS_NEAR(What, A, B, Tol) BSCloud::Near(What, static_cast<double>(A), static_cast<double>(B), Tol)
#define BS_TRUE(What, X) BSCloud::True(What, static_cast<bool>(X))
#define BS_FALSE(What, X) BSCloud::True(What, !static_cast<bool>(X))
#define BS_PASS return

#else

#include "Misc/AutomationTest.h"

namespace BSTestFlags
{
	constexpr EAutomationTestFlags Flags = EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter;
}

#define BS_TEST(Class, Pretty) \
	IMPLEMENT_SIMPLE_AUTOMATION_TEST(Class, Pretty, BSTestFlags::Flags) \
	bool Class::RunTest(const FString& Parameters)
#define BS_EQ(What, A, B) TestEqual(TEXT(What), A, B)
#define BS_NEAR(What, A, B, Tol) TestEqual(TEXT(What), static_cast<double>(A), static_cast<double>(B), static_cast<double>(Tol))
#define BS_TRUE(What, X) TestTrue(TEXT(What), static_cast<bool>(X))
#define BS_FALSE(What, X) TestFalse(TEXT(What), static_cast<bool>(X))
#define BS_PASS return true

#endif
