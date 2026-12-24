// Combat, héros, visée, événements et boss adaptatifs comparés au jeu Godot : chaque cas de BSCombatGolden.h (règles
// GODOT, écrites par unreal/tools/cloud-tests/modules/combat_golden.golden.gd) est refait en C++ et comparé. Un écart =
// le portage ne joue plus comme le jeu Godot. Couvre combat_math (dégâts F1, chaîne, durées d'attaque, recul, micro-pause),
// stat_formulas (armure, PV effectifs, critique, PV max), la jauge d'ultime de chaque héros, la visée au viseur fixe et
// l'aide à la manette, les règles des événements (fenêtres, autel, marchand, convoi, faille, tirages par GameRng) et les
// boss adaptatifs (habitudes d'esquive, oubli, force des contres, poids du Contremaître).
// Unreal : UnrealEditor-Cmd.exe "<abs>/BestSlayer.uproject" -ExecCmds="Automation RunTests BestSlayer.CombatGolden; Quit" -unattended -nullrhi
// Cloud (logique pure, sans Unreal) : bash unreal/tools/cloud-tests/run.sh combat_golden

#include "../BSTestMacros.h"

#if defined(BS_CLOUD_TESTS) || WITH_DEV_AUTOMATION_TESTS

#include "CoreMinimal.h"
#include "BSCombatGolden.h"
#include "../BSMatchTestData.h"
#include "Bosses/BSBossAdaptive.h"
#include "Combat/BSCombatMath.h"
#include "Hero/Common/BSHeroStats.h"
#include "Hero/Common/BSUltimateGauge.h"
#include "Hero/Control/BSHeroAimRules.h"
#include "Match/BSMatchEvents.h"
#include "Progression/BSGameRng.h"
#include "Progression/BSStatTools.h"

#include <cstdio>
#include <cstring>

namespace BSCombatGoldenUtil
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
		const double Tol = 1e-3 + 1e-4 * (Want < 0 ? -Want : Want);
		return Got - Want <= Tol && Want - Got <= Tol;
	}
	/** Écart d'angles en degrés, ramené dans ]−180, 180]. */
	inline bool SameAngle(double Got, double Want)
	{
		double D = Got - Want;
		while (D > 180.0) { D -= 360.0; }
		while (D <= -180.0) { D += 360.0; }
		return D <= 1e-2 && D >= -1e-2;
	}
	inline FVector V3(const double* In) { return FVector(In[0], In[1], In[2]); }

	/** Rejoue un cas scalaire ; faux si la fonction est inconnue. bAngles : sorties en degrés (lacet, tangage). */
	inline bool Run(const BSCombatGolden::FScalar& C, const FBSEventsConfig& Events, double (&Out)[3], bool& bAngles)
	{
		const double* In = C.In;
		auto Is = [&C](const char* N) { return std::strcmp(C.Fn, N) == 0; };
		auto F = [In](int32 I) { return static_cast<float>(In[I]); };
		auto I32 = [In](int32 I) { return static_cast<int32>(In[I] < 0 ? In[I] - 0.5 : In[I] + 0.5); };
		auto Ang = [&Out, &bAngles](const FBSAimAngles& A) { Out[0] = A.YawDeg; Out[1] = A.PitchDeg; bAngles = true; };
		auto Ev = [&Events](const char* Id) { return Events.Find(Str(Id)); };
		bAngles = false;

		if (Is("resolve_damage")) { Out[0] = BSCombatMath::ResolveDamage(In[0], In[1], In[2] > 0.5, In[3], In[4], In[5], In[6] > 0.5); }
		else if (Is("resolve_damage_exact")) { Out[0] = BSCombatMath::ResolveDamageExact(In[0], In[1], In[2] > 0.5, In[3], In[4], In[5], In[6] > 0.5); }
		else if (Is("chain_factor")) { Out[0] = FBSStatValue::ChainFactor(F(0), F(1), F(2)); }
		else if (Is("phase_ticks")) { Out[0] = BSCombatMath::PhaseTicks(I32(0), F(1)); }
		else if (Is("attack_phases"))
		{
			const TArray<int32> Base = In[0] > 0.5 ? TArray<int32>{22, 4, 14} : TArray<int32>{3, 3, 8};
			const TArray<int32> P = BSCombatMath::ScaledPhases(Base, F(1));
			Out[0] = P[0]; Out[1] = P[1]; Out[2] = P[2];
		}
		else if (Is("knockback_distance")) { Out[0] = BSCombatMath::KnockbackDistance(F(0), F(1)); }
		else if (Is("interrupts")) { Out[0] = B(BSCombatMath::Interrupts(F(0), F(1), In[2] > 0.5)); }
		else if (Is("hitstop_end")) { Out[0] = BSCombatMath::HitstopEnd(I32(0), I32(1), I32(2)); }
		else if (Is("armor_reduction")) { Out[0] = BSStatTools::ArmorReduction(F(0)); }
		else if (Is("effective_health")) { Out[0] = BSStatTools::EffectiveHealth(F(0), F(1)); }
		else if (Is("expected_damage")) { Out[0] = BSStatTools::ExpectedDamage(F(0), F(1), F(2)); }
		else if (Is("max_health_change"))
		{
			const FBSHealthChange H = BSStatTools::ApplyMaxHealthChange(F(0), F(1), F(2));
			Out[0] = H.Current; Out[1] = H.Max;
		}
		else if (Is("aim_from")) { Ang(FBSHeroAimRules::AimFrom(V3(In), V3(In + 3), V3(In + 6), F(9))); }
		else if (Is("aim_vector"))
		{
			FBSAimAngles A;
			A.YawDeg = F(0);
			A.PitchDeg = F(1);
			const FVector D = FBSHeroAimRules::Direction(A);
			Out[0] = D.X; Out[1] = D.Y; Out[2] = D.Z;
		}
		else if (Is("assist_pick"))
		{
			// S liste les indices des points de la scène (mêmes points que le générateur, repère Unreal).
			static const FVector Points[] = {FVector(10, 0, 1), FVector(12, 1.5, 1), FVector(6, -0.4, 1.2), FVector(40, 0, 1), FVector(2, 8, 1)};
			TArray<FVector> Chosen;
			for (const char* P = C.S; *P; ++P)
			{
				if (*P >= '0' && *P <= '9') { Chosen.Add(Points[*P - '0']); }
			}
			Out[0] = FBSHeroAimRules::Pick(V3(In), V3(In + 3), Chosen, F(6), F(7));
		}
		else if (Is("assist_slowdown")) { Out[0] = FBSHeroAimRules::Slowdown(F(0), F(1), F(2)); }
		else if (Is("assist_pull"))
		{
			FBSAimAngles E;
			E.YawDeg = F(0);
			E.PitchDeg = F(1);
			Ang(FBSHeroAimRules::Pull(E, F(2), F(3), F(4)));
		}
		else if (Is("assist_error")) { Ang(FBSHeroAimRules::ErrorTo(V3(In), V3(In + 3), V3(In + 6))); }
		else if (Is("is_window")) { Out[0] = B(BSEventRules::IsWindow(I32(0), Events, Str(C.S))); }
		else if (Is("pact_cost")) { const FBSEventDef* D = Ev("autel_pacte"); if (!D) { return false; } Out[0] = BSEventRules::PactCost(I32(0), *D); }
		else if (Is("pact_allowed_hp"))
		{
			const FBSEventDef* D = Ev("autel_pacte");
			if (!D) { return false; }
			Out[0] = B(BSEventRules::PactAllowed(F(0), F(1), F(2), *D));
		}
		else if (Is("merchant_price"))
		{
			const FBSEventDef* D = Ev("marchand_louche");
			if (!D) { return false; }
			Out[0] = BSEventRules::MerchantPrice(Str(C.S), In[0], *D);
		}
		else if (Is("convoy_loot_gold")) { const FBSEventDef* D = Ev("convoi_ecrase"); if (!D) { return false; } Out[0] = BSEventRules::ConvoyLootGold(I32(0), *D); }
		else if (Is("convoy_escort_gold")) { const FBSEventDef* D = Ev("convoi_ecrase"); if (!D) { return false; } Out[0] = BSEventRules::ConvoyEscortGold(I32(0), *D); }
		else if (Is("convoy_ambush_count")) { const FBSEventDef* D = Ev("convoi_ecrase"); if (!D) { return false; } Out[0] = BSEventRules::ConvoyAmbushCount(I32(0), *D); }
		else if (Is("breach_chest_count")) { const FBSEventDef* D = Ev("faille_instable"); if (!D) { return false; } Out[0] = BSEventRules::BreachChestCount(I32(0), *D); }
		else { return false; }
		return true;
	}

	inline EBSDodgeHabit Habit(const char* S)
	{
		if (std::strcmp(S, "dodge_left") == 0) { return EBSDodgeHabit::Left; }
		if (std::strcmp(S, "dodge_right") == 0) { return EBSDodgeHabit::Right; }
		if (std::strcmp(S, "dodge_back") == 0) { return EBSDodgeHabit::Back; }
		if (std::strcmp(S, "dodge_forward") == 0) { return EBSDodgeHabit::Forward; }
		return EBSDodgeHabit::None;
	}

	/** Profil au format du générateur : « habitude:part:force;… ». Parts et forces comparées avec tolérance. */
	inline bool SameProfile(const TArray<FBSBossHabit>& Got, const char* Want)
	{
		int32 I = 0;
		const char* P = Want;
		while (*P)
		{
			char Name[32] = {0};
			double Share = 0.0;
			double Force = 0.0;
			int Used = 0;
			if (std::sscanf(P, "%31[^:]:%lf:%lf%n", Name, &Share, &Force, &Used) != 3) { return false; }
			if (I >= Got.Num() || Got[I].Habit != Habit(Name) || !Same(Got[I].Share, Share) || !Same(Got[I].Force, Force)) { return false; }
			++I;
			P += Used;
			if (*P == ';') { ++P; }
		}
		return I == Got.Num();
	}
}

#ifdef BS_CLOUD_TESTS
#define BS_GOLDEN_FAIL(Buf) BSCloud::Fail("cas Godot", Buf)
#else
#define BS_GOLDEN_FAIL(Buf) AddError(FString(UTF8_TO_TCHAR(Buf)))
#endif

BS_TEST(FBSCombatGoldenScalarsTest, "BestSlayer.CombatGolden.PureRulesMatchGodot")
{
	using namespace BSCombatGoldenUtil;
	// Arrange : events.json lu comme le jeu Unreal (FBSEventsConfig).
	FBSFlatJson EventsJson;
	BS_TRUE("events.json lu", BSMatchTestData::Load(TEXT("events.json"), EventsJson));
	FBSEventsConfig Events;
	TArray<FString> Errors;
	BS_TRUE("events.json compris par FBSEventsConfig", Events.Load(EventsJson, Errors));

	// Act + Assert
	int32 Checked = 0;
	int32 Failures = 0;
	for (const BSCombatGolden::FScalar& C : BSCombatGolden::Scalars)
	{
		double Got[3] = {0, 0, 0};
		bool bAngles = false;
		const bool bKnown = Run(C, Events, Got, bAngles);
		bool bSame = bKnown;
		for (int32 I = 0; bSame && I < C.NOut; ++I)
		{
			bSame = bAngles ? SameAngle(Got[I], C.Out[I]) : Same(Got[I], C.Out[I]);
		}
		++Checked;
		if (!bSame)
		{
			++Failures;
			char Buf[400];
			std::snprintf(Buf, sizeof(Buf), "%s[%s](%g, %g, %g, %g, %g, %g) : C++ [%g, %g, %g] ≠ Godot [%g, %g, %g]%s", C.Fn, C.S, C.In[0],
				C.In[1], C.In[2], C.In[3], C.In[4], C.In[5], Got[0], Got[1], Got[2], C.Out[0], C.Out[1], C.Out[2],
				bKnown ? "" : " (fonction inconnue)");
			BS_GOLDEN_FAIL(Buf);
		}
	}
	BS_EQ("tous les cas Godot rejoués", Checked, static_cast<int32>(sizeof(BSCombatGolden::Scalars) / sizeof(BSCombatGolden::Scalars[0])));
	BS_EQ("aucun écart avec Godot (fonctions pures)", Failures, 0);
	BS_PASS;
}

BS_TEST(FBSCombatGoldenUltimateTest, "BestSlayer.CombatGolden.UltimateGaugeMatchesGodot")
{
	using namespace BSCombatGoldenUtil;
	int32 Failures = 0;
	for (const BSCombatGolden::FHeroUltimate& H : BSCombatGolden::Ultimates)
	{
		// Arrange : réglages de la fiche du héros (heroes/<id>.json > ultimate), comme les lit Godot.
		TArray<FString> Tags;
		for (const char* P = H.Tags; *P;)
		{
			const char* End = std::strchr(P, '|');
			const size_t Len = End ? static_cast<size_t>(End - P) : std::strlen(P);
			char Tag[64] = {0};
			std::memcpy(Tag, P, Len < sizeof(Tag) - 1 ? Len : sizeof(Tag) - 1);
			Tags.Add(Str(Tag));
			P += Len + (End ? 1 : 0);
		}
		FBSUltimateGauge G;
		G.Configure(static_cast<float>(H.ChargeMax), static_cast<float>(H.Hit), static_cast<float>(H.Kill), static_cast<float>(H.Burst),
			static_cast<float>(H.Interrupt), static_cast<float>(H.Per5), Tags);
		for (const BSCombatGolden::FGaugeStep& S : BSCombatGolden::Gauge)
		{
			if (std::strcmp(S.Hero, H.Hero) != 0)
			{
				continue;
			}
			// Act
			auto Event = [](const char* E)
			{
				if (std::strcmp(E, "kill") == 0) { return FBSUltimateGauge::EEvent::Kill; }
				if (std::strcmp(E, "burst") == 0) { return FBSUltimateGauge::EEvent::Burst; }
				if (std::strcmp(E, "interrupt") == 0) { return FBSUltimateGauge::EEvent::Interrupt; }
				return FBSUltimateGauge::EEvent::Hit;
			};
			const float Num = static_cast<float>(S.Num);
			double Ret = 0.0;
			if (std::strcmp(S.Op, "hit_tag") == 0) { Ret = G.GainHit(Str(S.Arg)); }
			else if (std::strcmp(S.Op, "damage") == 0) { Ret = G.TakeDamage(Num); }
			else if (std::strcmp(S.Op, "scaled") == 0) { Ret = G.GainScaled(Event(S.Arg), Num); }
			else if (std::strcmp(S.Op, "add") == 0) { Ret = G.Add(Num); }
			else if (std::strcmp(S.Op, "consume") == 0) { Ret = G.Consume() ? 1.0 : 0.0; }
			else if (std::strcmp(S.Op, "set") == 0) { G.SetCharge(Num); }
			else if (std::strcmp(S.Op, "reset") == 0) { G.Reset(); }
			else { Ret = G.Gain(Event(S.Op), static_cast<int32>(S.Num)); }
			// Assert
			if (!Same(Ret, S.Ret) || !Same(G.Charge, S.Charge) || static_cast<int32>(G.IsFull()) != S.bFull)
			{
				++Failures;
				char Buf[300];
				std::snprintf(Buf, sizeof(Buf), "jauge %s %s(%s, %g) : C++ +%g → %g plein %d ≠ Godot +%g → %g plein %d", S.Hero, S.Op, S.Arg, S.Num,
					Ret, G.Charge, static_cast<int32>(G.IsFull()), S.Ret, S.Charge, S.bFull);
				BS_GOLDEN_FAIL(Buf);
			}
		}
	}
	BS_EQ("aucun écart avec Godot (jauges d'ultime)", Failures, 0);
	BS_PASS;
}

BS_TEST(FBSCombatGoldenAdaptiveTest, "BestSlayer.CombatGolden.AdaptiveBossMatchesGodot")
{
	using namespace BSCombatGoldenUtil;
	// Arrange : réglages et contres lus dans bosses.json par le lecteur Unreal.
	FBSFlatJson Bosses;
	BS_TRUE("bosses.json lu", BSMatchTestData::Load(TEXT("bosses.json"), Bosses));
	const FBSBossAdaptiveConfig Config = FBSBossAdaptiveConfig::Load(Bosses);
	BS_TRUE("adaptation activée comme dans Godot", Config.bEnabled);
	FBSBossAdaptive Model(Config);
	int32 Failures = 0;
	for (const BSCombatGolden::FAdaptStep& S : BSCombatGolden::Adapt)
	{
		bool bSame = true;
		const FVector2D Move(S.X, S.Y);
		if (std::strcmp(S.Op, "classify") == 0)
		{
			bSame = FBSBossAdaptive::Classify(Move, Config.DeadZone) == Habit(S.Habit);
		}
		else
		{
			if (std::strcmp(S.Op, "dodge") == 0)
			{
				bSame = Model.RecordDodge(S.Slot, Move) == Habit(S.Habit);
			}
			else if (std::strcmp(S.Op, "advance") == 0)
			{
				Model.Advance(S.X);
			}
			else
			{
				bSame = SameProfile(Model.Profile(S.Slot), S.Profile);
			}
			bSame = bSame && Same(Model.Total(S.Slot > 0 ? S.Slot : 1), S.Total);
		}
		if (!bSame)
		{
			++Failures;
			char Buf[300];
			std::snprintf(Buf, sizeof(Buf), "boss adaptatif %s joueur %d (%g, %g) : C++ total %g ≠ Godot %g, habitude/profil Godot [%s|%s]", S.Op,
				S.Slot, S.X, S.Y, Model.Total(S.Slot > 0 ? S.Slot : 1), S.Total, S.Habit, S.Profile);
			BS_GOLDEN_FAIL(Buf);
		}
	}
	// Poids du Contremaître (contres de bosses.json)
	const FBSBossCounters Counters = FBSBossCounters::Load(Bosses, TEXT("contremaitre"));
	const TArray<TArray<FBSBossHabit>> Profiles = [] {
		auto Make = [](EBSDodgeHabit Habit, double Share, double Force) { FBSBossHabit H; H.Habit = Habit; H.Share = Share; H.Force = Force; return H; };
		return TArray<TArray<FBSBossHabit>>{
			{Make(EBSDodgeHabit::Left, 0.8, 0.55)},
			{Make(EBSDodgeHabit::Left, 0.6, 0.11), Make(EBSDodgeHabit::Right, 0.4, 0.3)},
			{Make(EBSDodgeHabit::Back, 0.9, 0.77), Make(EBSDodgeHabit::Forward, 0.6, 0.066)},
			{}};
	}();
	for (const BSCombatGolden::FScalar& W : BSCombatGolden::WeightMults)
	{
		const double Got = FBSBossAdaptive::WeightMult(Profiles[static_cast<int32>(W.In[0])], Counters, FName(*Str(W.S)));
		if (!Same(Got, W.Out[0]))
		{
			++Failures;
			char Buf[200];
			std::snprintf(Buf, sizeof(Buf), "poids %s, profil %g : C++ ×%g ≠ Godot ×%g", W.S, W.In[0], Got, W.Out[0]);
			BS_GOLDEN_FAIL(Buf);
		}
	}
	BS_EQ("aucun écart avec Godot (boss adaptatifs)", Failures, 0);
	BS_PASS;
}

BS_TEST(FBSCombatGoldenEventDrawTest, "BestSlayer.CombatGolden.EventDrawsMatchGodot")
{
	using namespace BSCombatGoldenUtil;
	FBSFlatJson EventsJson;
	BS_TRUE("events.json lu", BSMatchTestData::Load(TEXT("events.json"), EventsJson));
	FBSEventsConfig Events;
	TArray<FString> Errors;
	BS_TRUE("events.json compris par FBSEventsConfig", Events.Load(EventsJson, Errors));
	int32 Failures = 0;
	for (const BSCombatGolden::FEventDraw& D : BSCombatGolden::EventDraws)
	{
		// Même graine, même suite de tirages qu'en Godot (GameRng porté).
		FBSGameRng Rng(static_cast<uint64>(D.Seed));
		FString Joined;
		for (int32 I = 0; I < 12; ++I)
		{
			const FBSEventDef* E = BSEventRules::Draw(Events, D.Wave, D.bSolo != 0, Rng);
			if (I)
			{
				Joined = Joined + FString(TEXT(","));
			}
			Joined = Joined + (E ? E->Id : FString());
		}
		if (Joined != Str(D.Ids))
		{
			++Failures;
			char Buf[300];
			std::snprintf(Buf, sizeof(Buf), "tirages d'événements graine %llu vague %d solo %d : C++ différent de Godot [%s]", D.Seed, D.Wave, D.bSolo, D.Ids);
			BS_GOLDEN_FAIL(Buf);
		}
	}
	BS_EQ("aucun écart avec Godot (tirages d'événements)", Failures, 0);
	BS_PASS;
}

#undef BS_GOLDEN_FAIL

#endif
