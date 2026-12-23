// Boss comparés au jeu Godot : chaque cas de BSBossGolden.h (règles GODOT sur les vrais bosses.json, écrites par
// unreal/tools/cloud-tests/modules/boss_golden.golden.gd) est refait en C++ et comparé. Un écart = le portage ne joue
// plus comme le jeu Godot. Couvre les règles communes (préparation, récupération, dégâts, phases, déséquilibre, tirage
// des attaques, armure du boss final) et les fonctions pures du Contremaître, de la Mère-Crachat et du Grand Recycleur.
// Unreal : UnrealEditor-Cmd.exe "<abs>/BestSlayer.uproject" -ExecCmds="Automation RunTests BestSlayer.BossGolden; Quit" -unattended -nullrhi
// Cloud (logique pure, sans Unreal) : bash unreal/tools/cloud-tests/run.sh boss_golden

#include "../BSTestMacros.h"

#if defined(BS_CLOUD_TESTS) || WITH_DEV_AUTOMATION_TESTS

#include "CoreMinimal.h"
#include "BSBossGolden.h"
#include "../BSBossTestData.h"
#include "Bosses/BSBossLogic.h"
#include "Bosses/BSCrapaudLogic.h"
#include "Bosses/BSRecycleurLogic.h"

#include <cstdio>
#include <cstring>

namespace BSBossGoldenUtil
{
	inline FString Str(const char* S)
	{
#ifdef BS_CLOUD_TESTS
		return FString(S);
#else
		return FString(UTF8_TO_TCHAR(S));
#endif
	}
	inline FName Name(const char* S) { return FName(*Str(S)); }
	inline double B(bool V) { return V ? 1.0 : 0.0; }
	inline bool Same(double Got, double Want)
	{
		const double Tol = 1e-3 + 1e-4 * (Want < 0 ? -Want : Want);
		return Got - Want <= Tol && Want - Got <= Tol;
	}
	/** Point au sol Unreal (mètres). */
	inline FVector P(double X, double Y) { return FVector(X, Y, 0.0); }

	/** Rejoue un cas scalaire ; faux si la fonction est inconnue. */
	inline bool Run(const BSBossGolden::FScalar& C, const FBSSawSpin& Spin, double (&Out)[3])
	{
		const double* In = C.In;
		auto Is = [&C](const char* N) { return std::strcmp(C.Fn, N) == 0; };
		auto F = [In](int32 I) { return static_cast<float>(In[I]); };
		auto I32 = [In](int32 I) { return static_cast<int32>(In[I] < 0 ? In[I] - 0.5 : In[I] + 0.5); };
		auto Pt = [&Out](const FVector& V) { Out[0] = V.X; Out[1] = V.Y; };

		if (Is("to_ticks")) { Out[0] = BSBossRules::ToTicks(F(0)); }
		else if (Is("telegraph_ticks")) { Out[0] = BSBossRules::TelegraphTicks(F(0), F(1)); }
		else if (Is("recover_ticks")) { Out[0] = BSBossRules::RecoverTicks(F(0), I32(1), F(2)); }
		else if (Is("scaled_damage")) { Out[0] = BSBossRules::ScaledDamage(F(0), F(1), F(2), F(3)); }
		else if (Is("ring_hits")) { Out[0] = B(BSBossRules::RingHits(F(0), F(1), F(2), F(3), F(4))); }
		else if (Is("threshold_for")) { Out[0] = FBSBossStagger::ThresholdFor(F(0), F(1), I32(2)); }
		else if (Is("time_due")) { Out[0] = B(FBSBossPhases::TimeDue(I32(0), I32(1), I32(2), I32(3))); }
		else if (Is("is_back_hit")) { Out[0] = B(FBSBossStagger::IsBackHit(P(In[0], In[1]), P(0, 0), P(In[2], In[3]), F(4))); }
		else if (Is("in_annulus")) { Out[0] = B(BSContremaitreMath::InAnnulus(P(In[0], In[1]), P(0, 0), F(2), F(3))); }
		else if (Is("in_corridor")) { Out[0] = B(BSContremaitreMath::InCorridor(P(In[0], In[1]), P(0, 0), P(1, 0), F(2), F(3))); }
		else if (Is("gulp_orbs")) { Out[0] = BSCrapaudMath::GulpOrbs(I32(0), I32(1), I32(2), I32(3)); }
		else if (Is("ram_length"))
		{
			Out[0] = BSContremaitreMath::RamLength(P(In[0], In[1]), P(In[2], In[3]), F(4), F(5), F(6), F(7), F(8));
		}
		else if (Is("leap_height")) { Out[0] = BSContremaitreMath::LeapHeight(F(0), F(1), F(2), F(3)); }
		else if (Is("leap_glide")) { Out[0] = BSContremaitreMath::LeapGlide(F(0), F(1), F(2)); }
		else if (Is("pick_index")) { Out[0] = BSLaserLock::PickIndex(I32(0), F(1)); }
		else if (Is("is_locked")) { Out[0] = B(BSLaserLock::IsLocked(F(0), F(1))); }
		else if (Is("dodge_window")) { Out[0] = BSLaserLock::DodgeWindow(F(0), F(1)); }
		else if (Is("beam_length")) { Out[0] = BSLaserLock::BeamLength(F(0), F(1)); }
		else if (Is("can_hit")) { Out[0] = B(BSLaserLock::CanHit(F(0), F(1), F(2))); }
		else if (Is("fire_envelope")) { Out[0] = BSLaserLock::FireEnvelope(F(0), F(1), F(2)); }
		else if (Is("laser_hits")) { Out[0] = B(BSLaserLock::Hits(P(0, 0), P(1, 0), F(2), P(In[0], In[1]), F(3), F(4))); }
		else if (Is("push_dir")) { Pt(BSLaserLock::PushDir(P(0, 0), P(1, 0), P(In[0], In[1]))); }
		else if (Is("aim_dir")) { Pt(BSLaserLock::AimDir(P(0, 0), P(In[0], In[1]), P(1, 0), 0.01f)); }
		else if (Is("follow")) { Pt(BSLaserLock::Follow(P(In[0], In[1]), P(In[2], In[3]), F(4), F(5))); }
		else if (Is("spark_share")) { Out[0] = Spin.SparkShare(F(0)); }
		else if (Is("blur_share")) { Out[0] = Spin.BlurShare(F(0)); }
		else if (Is("stream_rate")) { Out[0] = Spin.StreamRateAt(F(0)); }
		else if (Is("angle_after")) { Out[0] = FBSSawSpin::AngleAfter(F(0), F(1)); }
		else if (Is("spark_delay")) { Out[0] = Spin.SparkDelay(I32(0), I32(1)); }
		else { return false; }
		return true;
	}
}

#ifdef BS_CLOUD_TESTS
#define BS_GOLDEN_FAIL(Buf) BSCloud::Fail("cas Godot", Buf)
#else
#define BS_GOLDEN_FAIL(Buf) AddError(FString(UTF8_TO_TCHAR(Buf)))
#endif

BS_TEST(FBSBossGoldenScalarsTest, "BestSlayer.BossGolden.PureRulesMatchGodot")
{
	using namespace BSBossGoldenUtil;
	// Arrange : rouages du Recycleur lus comme le fait ABSRecycleur (model > rouages_vivants).
	FBSBossData Rec;
	BS_TRUE("grand_recycleur lu dans bosses.json", BSBossTestData::Boss(TEXT("grand_recycleur"), Rec));
	FBSSawSpin Spin;
	Spin.SparkMinRpm = Rec.GetNumber(TEXT("model.rouages_vivants.spark_min_rpm"), Spin.SparkMinRpm);
	Spin.SparkFullRpm = Rec.GetNumber(TEXT("model.rouages_vivants.spark_full_rpm"), Spin.SparkFullRpm);
	Spin.BlurMinRpm = Rec.GetNumber(TEXT("model.rouages_vivants.blur.min_rpm"), Spin.BlurMinRpm);
	Spin.BlurFullRpm = Rec.GetNumber(TEXT("model.rouages_vivants.blur.full_rpm"), Spin.BlurFullRpm);
	Spin.StreamRate = Rec.GetNumber(TEXT("model.rouages_vivants.stream.rate"), Spin.StreamRate);
	Spin.SparkEveryMinS = Rec.GetNumber(TEXT("model.rouages_vivants.spark_every_s_0"), Spin.SparkEveryMinS);
	Spin.SparkEveryMaxS = Rec.GetNumber(TEXT("model.rouages_vivants.spark_every_s_1"), Spin.SparkEveryMaxS);

	// Act + Assert : chaque cas
	int32 Checked = 0;
	int32 Failures = 0;
	for (const BSBossGolden::FScalar& C : BSBossGolden::Scalars)
	{
		double Got[3] = {0, 0, 0};
		const bool bKnown = Run(C, Spin, Got);
		bool bSame = bKnown;
		for (int32 I = 0; bSame && I < C.NOut; ++I)
		{
			bSame = Same(Got[I], C.Out[I]);
		}
		++Checked;
		if (!bSame)
		{
			++Failures;
			char Buf[400];
			std::snprintf(Buf, sizeof(Buf), "%s(%g, %g, %g, %g, %g, %g) : C++ [%g, %g] ≠ Godot [%g, %g]%s", C.Fn, C.In[0], C.In[1],
				C.In[2], C.In[3], C.In[4], C.In[5], Got[0], Got[1], C.Out[0], C.Out[1], bKnown ? "" : " (fonction inconnue)");
			BS_GOLDEN_FAIL(Buf);
		}
	}
	BS_EQ("tous les cas Godot rejoués", Checked, static_cast<int32>(sizeof(BSBossGolden::Scalars) / sizeof(BSBossGolden::Scalars[0])));
	BS_EQ("aucun écart avec Godot (fonctions pures)", Failures, 0);
	BS_PASS;
}

BS_TEST(FBSBossGoldenPhasesTest, "BestSlayer.BossGolden.PhasesMatchGodot")
{
	using namespace BSBossGoldenUtil;
	int32 Failures = 0;
	FName Current;
	FBSBossPhases Phases;
	float MaxH = 0.f;
	float Health = 0.f;
	for (const BSBossGolden::FPhaseStep& S : BSBossGolden::Phases)
	{
		// Arrange : nouveau boss = seuils et PV lus dans bosses.json par le lecteur Unreal
		const FName Id = Name(S.Boss);
		if (Id != Current)
		{
			FBSBossData Boss;
			BS_TRUE("boss lu dans bosses.json", BSBossTestData::Boss(Id, Boss));
			Phases = FBSBossPhases(Boss.PhaseThresholds);
			MaxH = Boss.Health;
			Health = MaxH;
			Current = Id;
		}
		// Act
		const float Applied = Phases.ClampDamage(Health, MaxH, static_cast<float>(S.Damage));
		Health -= Applied;
		const bool bReached = Phases.Reached(Health, MaxH);
		if (bReached)
		{
			Phases.Advance();
		}
		// Assert
		if (!Same(Applied, S.Applied) || !Same(Health, S.Health) || Phases.Phase != S.Phase || static_cast<int32>(bReached) != S.Reached
			|| !Same(Phases.NextThresholdHP(MaxH), S.Next))
		{
			++Failures;
			char Buf[300];
			std::snprintf(Buf, sizeof(Buf), "phases %s, coup %g : C++ retire %g, PV %g, phase %d, seuil %g ≠ Godot %g, %g, %d, %g", S.Boss,
				S.Damage, Applied, Health, Phases.Phase, Phases.NextThresholdHP(MaxH), S.Applied, S.Health, S.Phase, S.Next);
			BS_GOLDEN_FAIL(Buf);
		}
	}
	BS_EQ("aucun écart avec Godot (phases)", Failures, 0);
	BS_PASS;
}

BS_TEST(FBSBossGoldenStaggerTest, "BestSlayer.BossGolden.StaggerMatchesGodot")
{
	using namespace BSBossGoldenUtil;
	const FBSBossCommonData Common = BSBossTestData::Common();
	int32 Failures = 0;
	int32 Heroes = -1;
	double PerExtra = -1.0;
	FBSBossStagger Gauge;
	for (const BSBossGolden::FStaggerStep& S : BSBossGolden::Stagger)
	{
		if (S.Heroes != Heroes || S.PerExtra != PerExtra)
		{
			Gauge = FBSBossStagger(Common, S.Heroes, static_cast<float>(S.PerExtra));
			Heroes = S.Heroes;
			PerExtra = S.PerExtra;
		}
		int32 Ret = 0;
		if (std::strncmp(S.Op, "hit:", 4) == 0)
		{
			Ret = Gauge.AddHit(Name(S.Op + 4), S.bBack != 0) ? 1 : 0;
		}
		else if (std::strcmp(S.Op, "amount") == 0)
		{
			Ret = Gauge.AddAmount(static_cast<float>(S.Arg)) ? 1 : 0;
		}
		else
		{
			const bool bDecay = std::strcmp(S.Op, "tick") == 0;
			for (int32 I = 0; I < static_cast<int32>(S.Arg); ++I)
			{
				Ret += Gauge.Tick(bDecay) ? 1 : 0;
			}
		}
		if (Ret != S.Ret || !Same(Gauge.GetValue(), S.Value) || static_cast<int32>(Gauge.IsStunned()) != S.bStunned
			|| !Same(Gauge.TakenMult(), S.Taken))
		{
			++Failures;
			char Buf[300];
			std::snprintf(Buf, sizeof(Buf), "jauge (%d héros, %g) %s %g : C++ %d, %g, étourdi %d, ×%g ≠ Godot %d, %g, %d, ×%g", S.Heroes,
				S.PerExtra, S.Op, S.Arg, Ret, Gauge.GetValue(), static_cast<int32>(Gauge.IsStunned()), Gauge.TakenMult(), S.Ret, S.Value,
				S.bStunned, S.Taken);
			BS_GOLDEN_FAIL(Buf);
		}
	}
	BS_EQ("aucun écart avec Godot (déséquilibre)", Failures, 0);
	BS_PASS;
}

BS_TEST(FBSBossGoldenSelectorTest, "BestSlayer.BossGolden.SelectorMatchesGodot")
{
	using namespace BSBossGoldenUtil;
	const FBSBossCommonData Common = BSBossTestData::Common();
	int32 Failures = 0;
	FName Current;
	FBSBossAttackSelector Sel;
	int32 NextStep = 0;
	int32 Phase = 1;
	float Dist = 0.f;
	for (const BSBossGolden::FSelectStep& S : BSBossGolden::Select)
	{
		const FName Id = Name(S.Boss);
		if (Id != Current)
		{
			FBSBossData Boss;
			BS_TRUE("boss lu dans bosses.json", BSBossTestData::Boss(Id, Boss));
			Sel = FBSBossAttackSelector(Boss.Attacks, Common.RepeatWeightMult, Common.MaxRepeats);
			Current = Id;
			NextStep = 0;
		}
		// Les pas sans ligne (rien d'enregistré, step % 3 ≠ 0) sont rejoués sans contrôle : seul Tick change l'état.
		for (; NextStep <= S.Step; ++NextStep)
		{
			Sel.Tick();
		}
		Phase = S.Phase;
		Dist = static_cast<float>(S.Dist);
		const TArray<FName> Ready = Sel.ReadyAttacks(Phase, Dist);
		FString Joined;
		double Sum = 0.0;
		for (int32 I = 0; I < Ready.Num(); ++I)
		{
			if (I)
			{
				Joined = Joined + FString(TEXT(","));
			}
			Joined = Joined + Ready[I].ToString();
			Sum += Sel.WeightOf(Ready[I]);
		}
		if (S.Recorded[0] != 0)
		{
			Sel.Record(Name(S.Recorded));
		}
		if (Joined != Str(S.Ready) || !Same(Sum, S.WeightSum))
		{
			++Failures;
			char Buf[400];
			std::snprintf(Buf, sizeof(Buf), "tirage %s pas %d (phase %d, %g m) : prêtes C++ ≠ Godot [%s], poids C++ %g ≠ %g", S.Boss, S.Step,
				S.Phase, S.Dist, S.Ready, Sum, S.WeightSum);
			BS_GOLDEN_FAIL(Buf);
		}
	}
	BS_EQ("aucun écart avec Godot (attaques prêtes et poids)", Failures, 0);
	BS_PASS;
}

BS_TEST(FBSBossGoldenArmorTest, "BestSlayer.BossGolden.ArmorMatchesGodot")
{
	using namespace BSBossGoldenUtil;
	// Arrange : armure du Contremaître (bosses.json > contremaitre > armor), activée comme pour le boss final.
	FBSBossData Boss;
	BS_TRUE("contremaitre lu dans bosses.json", BSBossTestData::Boss(TEXT("contremaitre"), Boss));
	FBSBossArmor Armor;
	Armor.bEnabled = Boss.GetNumber(TEXT("armor.enabled"), 1.f) > 0.5f;
	Armor.WindowTicks = FMath::RoundToInt(Boss.GetNumber(TEXT("armor.window_ticks"), static_cast<float>(Armor.WindowTicks)));
	Armor.ThresholdShare = Boss.GetNumber(TEXT("armor.threshold_share"), Armor.ThresholdShare);
	Armor.MaxTier = FMath::RoundToInt(Boss.GetNumber(TEXT("armor.max_tier"), static_cast<float>(Armor.MaxTier)));
	Armor.ReductionPerTier = Boss.GetNumber(TEXT("armor.reduction_per_tier"), Armor.ReductionPerTier);
	Armor.CalmTicks = FMath::RoundToInt(Boss.GetNumber(TEXT("armor.calm_ticks"), static_cast<float>(Armor.CalmTicks)));
	BS_NEAR("PV max du Contremaître comme Godot", Boss.Health, BSBossGolden::ArmorMaxHealth, 1e-3);
	int32 Failures = 0;
	for (const BSBossGolden::FArmorStep& S : BSBossGolden::Armor)
	{
		// Act
		if (std::strcmp(S.Op, "dmg") == 0)
		{
			Armor.Record(static_cast<float>(S.Arg), Boss.Health);
		}
		else
		{
			for (int32 I = 0; I < static_cast<int32>(S.Arg); ++I)
			{
				Armor.Tick();
			}
		}
		// Assert
		if (Armor.Tier != S.Tier || !Same(Armor.DamageMult(), S.Mult))
		{
			++Failures;
			char Buf[200];
			std::snprintf(Buf, sizeof(Buf), "armure %s %g : C++ palier %d ×%g ≠ Godot %d ×%g", S.Op, S.Arg, Armor.Tier, Armor.DamageMult(),
				S.Tier, S.Mult);
			BS_GOLDEN_FAIL(Buf);
		}
	}
	BS_EQ("aucun écart avec Godot (armure)", Failures, 0);
	BS_PASS;
}

#undef BS_GOLDEN_FAIL

#endif
