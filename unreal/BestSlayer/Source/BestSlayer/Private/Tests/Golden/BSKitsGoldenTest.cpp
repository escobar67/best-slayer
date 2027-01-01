// Règles pures des kits des héros et des effets d'objets, comparées au jeu Godot : chaque cas de BSKitsGolden.h (règles
// GODOT, écrites par unreal/tools/cloud-tests/modules/kits_golden.golden.gd) est refait en C++ et comparé. Un écart =
// Unreal ne fait plus comme le jeu Godot.
// Couvre Acier résonant, Blindage réactif et Parade parfaite (Brèche), Mesure d'avance (recharge raccourcie), Second
// souffle (soin de riposte), l'éventail des lames du Fantassin, la charge, la garde frontale et l'Éventail de Sévère, les
// éventails de tirs, le recul du héros touché, et l'onde tranchante, l'onde vitale, la carapace, l'Égide et l'éventail
// de lames des objets.
// Unreal : UnrealEditor-Cmd.exe "<abs>/BestSlayer.uproject" -ExecCmds="Automation RunTests BestSlayer.KitsGolden; Quit" -unattended -nullrhi
// Cloud (logique pure, sans Unreal) : bash unreal/tools/cloud-tests/run.sh kits_golden

#include "../BSTestMacros.h"

#if defined(BS_CLOUD_TESTS) || WITH_DEV_AUTOMATION_TESTS

#include "CoreMinimal.h"
#include "BSKitsGolden.h"
#include "Animation/BSHeroAnimator.h"
#include "Combat/BSFantassinKit.h"
#include "Hero/Breche/BSBrecheKit.h"
#include "Hero/Common/BSHeroBody.h"
#include "Hero/Common/BSKitBolts.h"
#include "Hero/Severe/BSSevereKit.h"
#include "Items/BSItemEffects.h"

#include <cstdio>
#include <cstring>

namespace BSKitsGoldenUtil
{
	inline double B(bool V) { return V ? 1.0 : 0.0; }
	inline bool Same(double Got, double Want)
	{
		const double Tol = 1e-4 + 1e-4 * (Want < 0 ? -Want : Want);
		return Got - Want <= Tol && Want - Got <= Tol;
	}
	inline bool Is(const char* A, const char* B) { return std::strcmp(A, B) == 0; }
	inline bool Starts(const char* A, const char* Prefix) { return std::strncmp(A, Prefix, std::strlen(Prefix)) == 0; }
	inline int32 I(double V) { return static_cast<int32>(V < 0 ? V - 0.5 : V + 0.5); }
	inline float F(double V) { return static_cast<float>(V); }
	inline FVector V3(const double* In) { return FVector(In[0], In[1], In[2]); }

	inline int32 Put(const TArray<FVector>& Dirs, double* Got)
	{
		int32 N = 0;
		for (const FVector& D : Dirs)
		{
			Got[N++] = D.X;
			Got[N++] = D.Y;
			Got[N++] = D.Z;
		}
		return N;
	}

	/**
	 * Éventail de lames des objets : Unreal range les lames de droite à gauche, Godot de gauche à droite. Les lames sont
	 * identiques, l'ordre ne se voit pas en jeu : on compare l'ensemble des directions, remis dans l'ordre de Godot.
	 */
	inline void MatchOrder(const BSKitsGolden::FCase& C, double* Got, int32 N)
	{
		if (N != C.NOut || N % 3 != 0)
		{
			return;
		}
		double Sorted[24] = {};
		bool Used[8] = {};
		for (int32 K = 0; K < N / 3; ++K)
		{
			int32 Pick = -1;
			for (int32 J = 0; J < N / 3 && Pick < 0; ++J)
			{
				if (!Used[J] && Same(Got[J * 3], C.Out[K * 3]) && Same(Got[J * 3 + 1], C.Out[K * 3 + 1]) && Same(Got[J * 3 + 2], C.Out[K * 3 + 2]))
				{
					Pick = J;
				}
			}
			if (Pick < 0)
			{
				return; // une direction manque : l'écart sera signalé tel quel
			}
			Used[Pick] = true;
			for (int32 A = 0; A < 3; ++A) { Sorted[K * 3 + A] = Got[Pick * 3 + A]; }
		}
		for (int32 A = 0; A < N; ++A) { Got[A] = Sorted[A]; }
	}

	/** Une fonction pure ; renvoie le nombre de sorties, −1 si Fn est inconnue. */
	inline int32 Run(const BSKitsGolden::FCase& C, double* Got)
	{
		const double* In = C.In;
		// --- hero_kit.gd
		if (Is(C.Fn, "armor_power")) { Got[0] = FBSBrecheKit::ArmorPower(F(In[0]), F(In[1]), F(In[2]), F(In[3])); return 1; }
		if (Is(C.Fn, "guard_armor_after")) { Got[0] = FBSBrecheKit::GuardArmorAfter(F(In[0]), F(In[1]), F(In[2]), F(In[3])); return 1; }
		if (Is(C.Fn, "is_perfect_guard")) { Got[0] = B(FBSBrecheKit::IsPerfectGuard(F(In[0]), F(In[1]), In[2] > 0.5)); return 1; }
		if (Is(C.Fn, "cooldown_after_cut")) { Got[0] = FBSHeroBody::CooldownAfterCut(F(In[0]), F(In[1]), F(In[2])); return 1; }
		if (Is(C.Fn, "riposte_heal")) { Got[0] = BSItemEffectRules::RiposteHeal(F(In[0]), F(In[1]), F(In[2]), F(In[3])); return 1; }
		if (Is(C.Fn, "blade_fan_step")) { Got[0] = FBSFantassinKit::FanStepDeg(I(In[0]), F(In[1]), F(In[2])); return 1; }
		if (Is(C.Fn, "blade_fan_offset")) { Got[0] = FBSFantassinKit::FanOffsetDeg(I(In[0]), F(In[1])); return 1; }
		// --- hero_moves.gd
		if (Is(C.Fn, "charge_ratio")) { Got[0] = FBSBrecheKit::ChargeRatio(I(In[0]), I(In[1]), I(In[2])); return 1; }
		if (Is(C.Fn, "front_block"))
		{
			Got[0] = FBSBrecheKit::FrontBlockMultiplier(V3(In), V3(In + 3), V3(In + 6), F(In[9]), F(In[10]));
			return 1;
		}
		if (Is(C.Fn, "fan_count"))
		{
			// In : base, par croissant bonus (−1 = absent), plafond (−1 = absent), croissants bonus
			FBSSevereConfig Cfg;
			Cfg.ChargeBaseProjectiles = I(In[0]);
			Cfg.ChargeBonusPerProjectile = I(In[1]) < 0 ? 1 : I(In[1]);
			Cfg.ChargeMaxProjectiles = I(In[2]) < 0 ? 0 : I(In[2]);
			Got[0] = FBSSevereKit::FanCount(Cfg, I(In[3]));
			return 1;
		}
		// --- kit_bolts.gd, hero_flinch.gd
		if (Is(C.Fn, "fan_spread")) { Got[0] = FBSKitBolts::FanSpread(I(In[0]), F(In[1]), F(In[2])); return 1; }
		if (Is(C.Fn, "bolts_fan"))
		{
			TArray<FVector> Dirs;
			FBSKitBolts::Fan(V3(In), I(In[3]), F(In[4]), Dirs);
			return Put(Dirs, Got);
		}
		if (Is(C.Fn, "flinch_envelope")) { Got[0] = FBSHeroFlinch::Envelope(F(In[0]), F(In[1]), F(In[2])); return 1; }
		// --- item_behaviors.gd
		if (Is(C.Fn, "wave_step"))
		{
			int32 Counter = I(In[0]);
			Got[1] = BSItemEffectRules::Step(Counter, I(In[1]), I(In[2]));
			Got[0] = Counter;
			return 2;
		}
		if (Is(C.Fn, "nova_triggers"))
		{
			Got[0] = B(BSItemEffectRules::NovaTriggers(F(In[0]), F(In[1]), F(In[2]), F(In[3]), I(In[4]), I(In[5])));
			return 1;
		}
		if (Is(C.Fn, "thorns")) { Got[0] = BSItemEffectRules::ThornsDamage(F(In[0]), F(In[1]), F(In[2]), I(In[3])); return 1; }
		if (Is(C.Fn, "ward_absorb"))
		{
			float Ward = F(In[1]);
			Got[0] = BSItemEffectRules::WardAbsorb(F(In[0]), Ward, I(In[2]), I(In[3]));
			Got[1] = Ward;
			return 2;
		}
		if (Is(C.Fn, "fan_dirs"))
		{
			const int32 N = Put(BSItemEffectRules::FanDirs(V3(In), I(In[3]), F(In[4])), Got);
			MatchOrder(C, Got, N);
			return N;
		}
		return -1;
	}

	inline bool Check(const BSKitsGolden::FCase& C, int32 NGot, const double* Got, char* Buf, size_t Size, int32 Index)
	{
		bool bSame = NGot == C.NOut;
		for (int32 K = 0; bSame && K < C.NOut; ++K)
		{
			bSame = Same(Got[K], C.Out[K]);
		}
		if (!bSame)
		{
			std::snprintf(Buf, Size, "#%d %s(%g, %g, %g, %g, %g, %g) : C++ %d [%g, %g, %g, %g] ≠ Godot %d [%g, %g, %g, %g]%s", Index,
				C.Fn, C.In[0], C.In[1], C.In[2], C.In[3], C.In[4], C.In[5], NGot, Got[0], Got[1], Got[2], Got[3], C.NOut,
				C.Out[0], C.Out[1], C.Out[2], C.Out[3], NGot < 0 ? " (fonction inconnue)" : "");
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
#define BS_KITS_CASES(Prefixes, Failures, Checked) \
	for (const BSKitsGolden::FCase& C : BSKitsGolden::Cases) \
	{ \
		bool bMine = false; \
		for (const char* P : Prefixes) { bMine = bMine || BSKitsGoldenUtil::Starts(C.Fn, P); } \
		if (!bMine) { continue; } \
		double Got[24] = {}; \
		const int32 NGot = BSKitsGoldenUtil::Run(C, Got); \
		char Buf[700]; \
		if (!BSKitsGoldenUtil::Check(C, NGot, Got, Buf, sizeof(Buf), Checked) && ++Failures <= 40) { BS_GOLDEN_FAIL(Buf); } \
		++Checked; \
	}

BS_TEST(FBSKitsGoldenHeroKitTest, "BestSlayer.KitsGolden.HeroKitRulesMatchGodot")
{
	// Arrange : armure, recharges, soins et lames écrits dans chaque cas (valeurs courantes, négatives, plafonds).
	// Act + Assert
	static const char* const Prefixes[] = {"armor_power", "guard_armor_after", "is_perfect_guard", "cooldown_after_cut",
		"riposte_heal", "blade_fan_"};
	int32 Checked = 0;
	int32 Failures = 0;
	BS_KITS_CASES(Prefixes, Failures, Checked);
	BS_TRUE("des cas comparés", Checked > 600);
	BS_EQ("aucun écart avec Godot (Acier résonant, Blindage réactif, Parade, recharge raccourcie, Second souffle, lames)", Failures, 0);
	BS_PASS;
}

BS_TEST(FBSKitsGoldenMovesTest, "BestSlayer.KitsGolden.ChargeGuardFansAndFlinchMatchGodot")
{
	// Arrange : ticks de charge, positions et regards du héros, réglages de l'Éventail, directions de tir et temps écrits
	// dans chaque cas, dans les axes d'Unreal.
	// Act + Assert
	static const char* const Prefixes[] = {"charge_ratio", "front_block", "fan_count", "fan_spread", "bolts_fan", "flinch_envelope"};
	int32 Checked = 0;
	int32 Failures = 0;
	BS_KITS_CASES(Prefixes, Failures, Checked);
	BS_TRUE("des cas comparés", Checked > 1000);
	BS_EQ("aucun écart avec Godot (charge, garde frontale, Éventail de Sévère, éventails de tirs, recul)", Failures, 0);
	BS_PASS;
}

BS_TEST(FBSKitsGoldenItemsTest, "BestSlayer.KitsGolden.ItemEffectRulesMatchGodot")
{
	// Arrange : coups, PV, seuils, boucliers, ticks et directions écrits dans chaque cas.
	// Act + Assert
	static const char* const Prefixes[] = {"wave_step", "nova_triggers", "thorns", "ward_absorb", "fan_dirs"};
	int32 Checked = 0;
	int32 Failures = 0;
	BS_KITS_CASES(Prefixes, Failures, Checked);
	BS_TRUE("des cas comparés", Checked > 600);
	BS_EQ("aucun écart avec Godot (onde tranchante, onde vitale, carapace, Égide, éventail de lames)", Failures, 0);
	BS_PASS;
}

#undef BS_KITS_CASES
#undef BS_GOLDEN_FAIL

#endif
