// Ressenti des coups et règles de partie comparés au jeu Godot : chaque cas de BSRessentiGolden.h (règles GODOT sur les
// vrais JSON, écrites par unreal/tools/cloud-tests/modules/ressenti_golden.golden.gd) est refait en C++ et comparé. Un
// écart = le portage ne joue plus comme le jeu Godot. Couvre l'arrêt sur image, la secousse d'écran, le coup de caméra,
// le budget de lisibilité, les vibrations, les délais de réapparition, la rage, la série, le point de réapparition sûr,
// la réanimation, la courbe d'XP et son partage, les règles des ennemis (bouclier, Pétard, projection contre le décor)
// et les courbes des entrées en scène.
// Unreal : UnrealEditor-Cmd.exe "<abs>/BestSlayer.uproject" -ExecCmds="Automation RunTests BestSlayer.RessentiGolden; Quit" -unattended -nullrhi
// Cloud (logique pure, sans Unreal) : bash unreal/tools/cloud-tests/run.sh ressenti_golden

#include "../BSTestMacros.h"

#if defined(BS_CLOUD_TESTS) || WITH_DEV_AUTOMATION_TESTS

#include "CoreMinimal.h"
#include "BSRessentiGolden.h"
#include "../BSMatchTestData.h"
#include "../BSVfxTestData.h"
#include "Combat/BSFeedbackModels.h"
#include "Enemies/BSEnemyRules.h"
#include "Hero/Control/BSHeroEntranceRules.h"
#include "Match/BSMatchRules.h"
#include "Match/BSMatchState.h"
#include "Progression/BSXpCurve.h"
#include "Vfx/BSVfxFeedback.h"

#include <cstdio>
#include <cstdlib>
#include <cstring>

namespace BSRessentiGoldenUtil
{
	inline FString Str(const char* S)
	{
#ifdef BS_CLOUD_TESTS
		return FString(S);
#else
		return FString(UTF8_TO_TCHAR(S));
#endif
	}
	inline double B(bool V) { return V ? 1.0 : 0.0; }
	inline bool Same(double Got, double Want)
	{
		const double Tol = 1e-4 + 1e-4 * (Want < 0 ? -Want : Want);
		return Got - Want <= Tol && Want - Got <= Tol;
	}
	inline bool Is(const char* A, const char* B) { return std::strcmp(A, B) == 0; }
	inline int32 I(double V) { return static_cast<int32>(V < 0 ? V - 0.5 : V + 0.5); }

	/** « x,z;x,z » → points ; s'arrête à End (« | » ou fin). Renvoie la position après le séparateur. */
	inline const char* Points(const char* P, TArray<FVector2D>& Out)
	{
		while (*P && *P != '|')
		{
			char* Next = nullptr;
			const double X = std::strtod(P, &Next);
			P = Next + 1; // ','
			const double Y = std::strtod(P, &Next);
			P = Next;
			Out.Add(FVector2D(X, Y));
			if (*P == ';') { ++P; }
		}
		return *P == '|' ? P + 1 : P;
	}

	/** Réglages de partie pour une difficulté ou un mode ; ModeId vide : mode par défaut. */
	inline bool MatchConfig(const FBSFlatJson& Waves, const FString& ModeId, const FString& Diff, FBSMatchConfig& Out)
	{
		TArray<FString> Errors;
		return Out.Load(Waves, ModeId, Diff, Errors);
	}

	/** Rejoue un cas scalaire ; faux si la fonction est inconnue. */
	inline bool Run(const BSRessentiGolden::FScalar& C, const FBSFlatJson& Waves, const FBSXpCurve& Xp, const FBSVfxHaptics& Haptics,
		const BSEnemyRules::FWallSlam& Slam, double (&Out)[4])
	{
		const double* In = C.In;
		auto F = [In](int32 K) { return static_cast<float>(In[K]); };
		const char* Fn = C.Fn;
		if (Is(Fn, "shake_noise")) { Out[0] = FBSShakeModel::Noise(F(0), F(1)); }
		else if (Is(Fn, "haptic_pulse"))
		{
			const FBSVfxHaptics::FPulse P = Haptics.Pulse(F(0), F(1));
			Out[0] = P.Weak; Out[1] = P.Strong; Out[2] = P.DurationS;
		}
		else if (Is(Fn, "revive_duration") || Is(Fn, "respawn_seconds") || Is(Fn, "enrage"))
		{
			// S : « difficulté|solo ou coop » pour les délais, le mode pour la rage
			FString Diff = TEXT("normal");
			FString Mode;
			bool bCoop = false;
			if (Is(Fn, "respawn_seconds"))
			{
				const char* Bar = std::strchr(C.S, '|');
				char Buf[64] = {0};
				std::memcpy(Buf, C.S, Bar ? static_cast<size_t>(Bar - C.S) : 0);
				Diff = Str(Buf);
				bCoop = Bar && Is(Bar + 1, "coop");
			}
			else if (Is(Fn, "enrage"))
			{
				Mode = Str(C.S);
			}
			FBSMatchConfig Cfg;
			if (!MatchConfig(Waves, Mode, Diff, Cfg)) { return false; }
			if (Is(Fn, "revive_duration")) { Out[0] = BSReviveRules::DurationSeconds(Cfg.Revive, I(In[0])); }
			else if (Is(Fn, "respawn_seconds")) { Out[0] = bCoop ? BSMatchRules::CoopRespawnSeconds(F(0), Cfg) : Cfg.RespawnDelay; }
			else { Out[0] = BSMatchRules::EnrageMultiplier(In[0], Cfg.Mode); }
		}
		else if (Is(Fn, "revive_ticks")) { Out[0] = BSMatchRules::ToTicks(F(0)); }
		else if (Is(Fn, "next_streak")) { Out[0] = BSMatchRules::NextStreak(I(In[0]), In[1], In[2]); }
		else if (Is(Fn, "streak_expired")) { Out[0] = B(BSMatchRules::StreakExpired(In[0], In[1])); }
		else if (Is(Fn, "streak_bonus")) { Out[0] = BSMatchRules::StreakDamageBonus(I(In[0])); }
		else if (Is(Fn, "advance_respawn")) { Out[0] = BSMatchRules::AdvanceRespawn(I(In[0]), In[1] > 0.5); }
		else if (Is(Fn, "safe_point"))
		{
			TArray<FVector2D> Cands, Enemies, Hazards, Allies;
			const char* P = Points(C.S, Cands);
			P = Points(P, Enemies);
			P = Points(P, Hazards);
			Points(P, Allies);
			Out[0] = BSMatchRules::ChooseSafePoint(Cands, Enemies, Hazards, Allies);
		}
		else if (Is(Fn, "xp_cost")) { Out[0] = Xp.Cost(I(In[0])); }
		else if (Is(Fn, "xp_cumulative")) { Out[0] = Xp.Cumulative(I(In[0])); }
		else if (Is(Fn, "xp_tier")) { Out[0] = Xp.ValueTier(F(0)); }
		else if (Is(Fn, "xp_add"))
		{
			const FBSXpGain G = Xp.Add(I(In[0]), I(In[1]), I(In[2]));
			Out[0] = G.Level; Out[1] = G.Xp; Out[2] = G.LevelsGained;
		}
		else if (Is(Fn, "xp_share"))
		{
			TArray<FVector2D> Spots;
			Points(C.S, Spots);
			TArray<FBSXpReceiver> Heroes;
			const int32 Alive = I(In[1]);
			for (int32 K = 0; K < Spots.Num(); ++K)
			{
				FBSXpReceiver R;
				R.At = FVector(Spots[K].X, Spots[K].Y, 0.0);
				R.bAlive = ((Alive >> K) & 1) != 0;
				Heroes.Add(R);
			}
			const TArray<int32> Shares = Xp.Shares(I(In[0]), Heroes, 10);
			int32 Mask = 0;
			for (int32 K = 0; K < Shares.Num(); ++K)
			{
				Mask |= Shares[K] > 0 ? (1 << K) : 0;
			}
			Out[0] = Mask;
		}
		else if (Is(Fn, "shield"))
		{
			// Direction vers la source en centimètres, comme BSEnemyBase la donne (le générateur l'écrit en mètres)
			Out[0] = BSEnemyRules::ShieldMultiplier(FVector(In[0], In[1], In[2]), FVector(In[3], In[4], In[5]) * 100.0, In[6] > 0.5, In[7] > 0.5, F(8), F(9));
		}
		else if (Is(Fn, "petard")) { Out[0] = B(BSEnemyRules::PetardExplodesOnDeath(In[0] > 0.5, In[1] > 0.5)); }
		else if (Is(Fn, "blast_credit"))
		{
			const BSEnemyRules::EBlastCredit Got = BSEnemyRules::BlastCredit(In[0] > 0.5, In[1] > 0.5, In[2] > 0.5, F(3), F(4), F(5));
			Out[0] = Got == BSEnemyRules::EBlastCredit::Killer ? 1 : (Got == BSEnemyRules::EBlastCredit::Pusher ? 2 : 0);
		}
		else if (Is(Fn, "wall_arms")) { Out[0] = B(BSEnemyRules::WallSlamArms(Slam, F(0), In[1] > 0.5)); }
		else if (Is(Fn, "wall_impact")) { Out[0] = BSEnemyRules::WallImpactSpeed(FVector(In[0], In[1], In[2]), FVector(In[3], In[4], In[5]), F(6)); }
		else if (Is(Fn, "wall_stun")) { Out[0] = BSEnemyRules::WallSlamStun(Slam, F(0), In[1] > 0.5); }
		else if (Is(Fn, "curve"))
		{
			Out[0] = FBSHeroEntranceRules::Curve(FBSHeroEntranceRules::EaseOf(Str(C.S), EBSHeroEase::Linear), F(0));
		}
		else { return false; }
		return true;
	}

	/** Modèles à état, rejoués pas à pas comme dans le générateur. */
	struct FModels
	{
		FBSHitstopModel Hitstop;
		FBSShakeModel Shake;
		FBSCameraKickModel Kick;
		FBSVfxReadability Read;
		FBSVfxReadability ReadFresh;
		FBSVfxHaptics Haptic;
		FBSVfxHaptics HapticFresh;
		FBSReviveState Revive;
	};

	/** Rejoue un pas ; faux si le modèle ou l'opération est inconnu. NOut sorties dans Out. */
	inline bool Step(const BSRessentiGolden::FStep& S, FModels& M, double (&Out)[4])
	{
		const double* In = S.In;
		auto F = [In](int32 K) { return static_cast<float>(In[K]); };
		const char* Op = S.Op;
		if (Is(S.Model, "hitstop"))
		{
			if (Is(Op, "new")) { M.Hitstop = FBSHitstopModel(I(In[0]), I(In[1])); }
			else if (Is(Op, "reset")) { M.Hitstop.Reset(); }
			else if (Is(Op, "req"))
			{
				const int64 Now = static_cast<int64>(I(In[0]));
				Out[0] = M.Hitstop.Request(Now, I(In[1]));
				Out[1] = static_cast<double>(M.Hitstop.EndMs);
				Out[2] = M.Hitstop.UsedInWindow(Now);
				Out[3] = B(M.Hitstop.IsFrozen(Now + 5));
			}
			else { return false; }
		}
		else if (Is(S.Model, "shake"))
		{
			if (Is(Op, "new")) { M.Shake = FBSShakeModel(); M.Shake.MaxOffset = F(0); M.Shake.MaxRollDeg = F(1); M.Shake.Decay = F(2); }
			else if (Is(Op, "add")) { M.Shake.Add(F(0)); Out[0] = M.Shake.Trauma; }
			else if (Is(Op, "step")) { M.Shake.Step(F(0)); Out[0] = M.Shake.Trauma; }
			else if (Is(Op, "off"))
			{
				const FVector O = M.Shake.Offset(F(0), F(1));
				Out[0] = O.X; Out[1] = O.Y; Out[2] = O.Z; Out[3] = M.Shake.Trauma;
			}
			else { return false; }
		}
		else if (Is(S.Model, "kick"))
		{
			if (Is(Op, "new")) { M.Kick = FBSCameraKickModel(); M.Kick.InS = F(0); M.Kick.OutS = F(1); }
			else if (Is(Op, "env")) { Out[0] = M.Kick.Envelope(F(0)); }
			else if (Is(Op, "kick")) { M.Kick.Kick(F(0), F(1), FVector2D(In[2], In[3])); }
			else if (Is(Op, "off"))
			{
				const FVector2D O = M.Kick.Offset(F(0), F(1));
				Out[0] = O.X; Out[1] = O.Y; Out[2] = B(M.Kick.IsActive(F(0)));
			}
			else { return false; }
		}
		else if (Is(S.Model, "read"))
		{
			if (Is(Op, "new")) { M.Read = M.ReadFresh; }
			else if (Is(Op, "reg"))
			{
				Out[0] = M.Read.Register(I(In[0]), In[1], F(2));
				Out[1] = M.Read.GetLevel();
				Out[2] = M.Read.LoadAt(In[1]);
			}
			else if (Is(Op, "upd")) { Out[0] = M.Read.Update(In[0]); Out[1] = M.Read.LoadAt(In[0]); }
			else if (Is(Op, "scale")) { Out[0] = M.Read.ScaleFor(I(In[0])); }
			else { return false; }
		}
		else if (Is(S.Model, "haptic"))
		{
			if (Is(Op, "new")) { M.Haptic = M.HapticFresh; }
			else if (Is(Op, "reset")) { M.Haptic.Reset(); }
			else if (Is(Op, "req"))
			{
				const FBSVfxHaptics::FPulse P = M.Haptic.Request(In[0], F(1), F(2));
				Out[0] = P.IsPlayed() ? P.Weak : 0.0;
				Out[1] = P.IsPlayed() ? P.Strong : 0.0;
				Out[2] = P.DurationS;
			}
			else { return false; }
		}
		else if (Is(S.Model, "revive"))
		{
			if (Is(Op, "new")) { M.Revive = FBSReviveState(); M.Revive.Duration = FMath::Max(I(In[0]), 1); }
			else if (Is(Op, "step"))
			{
				// Comme FBSMatchState::StepRevive : coups du sauveteur retenu à ce tick
				TArray<int32> InRadius;
				const int32 Mask = I(In[0]);
				for (int32 Slot = 1; Slot <= 4; ++Slot)
				{
					if ((Mask >> (Slot - 1)) & 1) { InRadius.Add(Slot); }
				}
				const int32 Rescuer = BSReviveRules::PickRescuer(M.Revive.Rescuer, InRadius);
				const int32 Hits = Rescuer > 0 ? I(In[Rescuer]) : 0;
				M.Revive = BSReviveRules::Step(M.Revive, InRadius, Hits, I(In[5]), In[6] > 0.5);
				Out[0] = M.Revive.Progress; Out[1] = M.Revive.Pause; Out[2] = M.Revive.Rescuer; Out[3] = B(M.Revive.bDone);
			}
			else if (Is(Op, "ratio")) { Out[0] = M.Revive.Ratio(); }
			else { return false; }
		}
		else { return false; }
		return true;
	}
}

#ifdef BS_CLOUD_TESTS
#define BS_GOLDEN_FAIL(Buf) BSCloud::Fail("cas Godot", Buf)
#else
#define BS_GOLDEN_FAIL(Buf) AddError(FString(UTF8_TO_TCHAR(Buf)))
#endif

BS_TEST(FBSRessentiGoldenScalarsTest, "BestSlayer.RessentiGolden.PureRulesMatchGodot")
{
	using namespace BSRessentiGoldenUtil;
	// Arrange : les vrais JSON, lus par les lecteurs du jeu Unreal.
	FBSFlatJson Waves, Progression, Enemies, Feedback;
	BS_TRUE("arena_waves.json lu", BSMatchTestData::Load(TEXT("arena_waves.json"), Waves));
	BS_TRUE("progression.json lu", BSMatchTestData::Load(TEXT("progression.json"), Progression));
	BS_TRUE("enemies.json lu", BSMatchTestData::Load(TEXT("enemies.json"), Enemies));
	BS_TRUE("feedback.json lu", BSVfxTestData::Load(TEXT("feedback.json"), Feedback));
	TArray<FString> Errors;
	FBSXpCurve Xp;
	BS_TRUE("progression.json compris par FBSXpCurve", Xp.Load(Progression, Errors));
	FBSVfxHaptics Haptics;
	BS_TRUE("feedback.json > haptics compris", Haptics.Load(Feedback, Errors));
	// Projection contre le décor : enemies.json > ai > wall_slam, comme enemy_rules.gd le lit
	BSEnemyRules::FWallSlam Slam;
	Slam.bEnabled = Enemies.BoolOr(TEXT("ai.wall_slam.enabled"), true);
	Slam.MinKnockback = Enemies.NumberOr(TEXT("ai.wall_slam.min_knockback"), 9.5f);
	Slam.MinSpeed = Enemies.NumberOr(TEXT("ai.wall_slam.min_impact_speed"), 3.f);
	Slam.MaxNormalZ = Enemies.NumberOr(TEXT("ai.wall_slam.max_normal_y"), 0.5f);
	Slam.Stun = Enemies.NumberOr(TEXT("ai.wall_slam.stun_s"), 1.f);
	Slam.EliteStun = Enemies.NumberOr(TEXT("ai.wall_slam.elite_stun_s"), 0.5f);

	// Act + Assert
	int32 Checked = 0;
	int32 Failures = 0;
	for (const BSRessentiGolden::FScalar& C : BSRessentiGolden::Scalars)
	{
		double Got[4] = {0, 0, 0, 0};
		const bool bKnown = Run(C, Waves, Xp, Haptics, Slam, Got);
		bool bSame = bKnown;
		for (int32 K = 0; bSame && K < C.NOut; ++K)
		{
			bSame = Same(Got[K], C.Out[K]);
		}
		++Checked;
		if (!bSame)
		{
			++Failures;
			char Buf[400];
			std::snprintf(Buf, sizeof(Buf), "%s[%.40s](%g, %g, %g, %g) : C++ [%g, %g, %g] ≠ Godot [%g, %g, %g]%s", C.Fn, C.S, C.In[0], C.In[1],
				C.In[2], C.In[3], Got[0], Got[1], Got[2], C.Out[0], C.Out[1], C.Out[2], bKnown ? "" : " (fonction ou réglage inconnus)");
			BS_GOLDEN_FAIL(Buf);
		}
	}
	BS_EQ("tous les cas Godot rejoués", Checked, static_cast<int32>(sizeof(BSRessentiGolden::Scalars) / sizeof(BSRessentiGolden::Scalars[0])));
	BS_EQ("aucun écart avec Godot (fonctions pures)", Failures, 0);
	BS_PASS;
}

BS_TEST(FBSRessentiGoldenModelsTest, "BestSlayer.RessentiGolden.FeelAndReviveMatchGodot")
{
	using namespace BSRessentiGoldenUtil;
	// Arrange : budget de lisibilité et vibrations réglés par feedback.json, comme feedback_service.gd.
	FBSFlatJson Feedback;
	BS_TRUE("feedback.json lu", BSVfxTestData::Load(TEXT("feedback.json"), Feedback));
	FModels M;
	TArray<FString> Errors;
	BS_TRUE("feedback.json > readability compris", M.ReadFresh.Load(Feedback, Errors));
	BS_TRUE("feedback.json > haptics compris", M.HapticFresh.Load(Feedback, Errors));

	// Act + Assert : chaque pas, dans l'ordre
	int32 Failures = 0;
	int32 Index = 0;
	for (const BSRessentiGolden::FStep& S : BSRessentiGolden::Steps)
	{
		double Got[4] = {0, 0, 0, 0};
		const bool bKnown = Step(S, M, Got);
		bool bSame = bKnown;
		for (int32 K = 0; bSame && K < S.NOut; ++K)
		{
			bSame = Same(Got[K], S.Out[K]);
		}
		if (!bSame)
		{
			++Failures;
			char Buf[400];
			std::snprintf(Buf, sizeof(Buf), "pas %d, %s.%s(%g, %g, %g, %g) : C++ [%g, %g, %g, %g] ≠ Godot [%g, %g, %g, %g]%s", Index, S.Model, S.Op,
				S.In[0], S.In[1], S.In[2], S.In[3], Got[0], Got[1], Got[2], Got[3], S.Out[0], S.Out[1], S.Out[2], S.Out[3],
				bKnown ? "" : " (opération inconnue)");
			BS_GOLDEN_FAIL(Buf);
		}
		++Index;
	}
	BS_EQ("aucun écart avec Godot (ressenti et réanimation)", Failures, 0);
	BS_PASS;
}

#undef BS_GOLDEN_FAIL

#endif
