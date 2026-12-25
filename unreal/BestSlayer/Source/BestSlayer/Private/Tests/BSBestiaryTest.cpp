// Arpenteur, Bourdon et Glaneur : ce qu'ils demandent au joueur, leur arrivée dans les vagues et leur poids, joués sur les
// données réglées pour Unreal. Cloud seulement : bash unreal/tools/cloud-tests/run.sh bestiaire.

#include "BSTestMacros.h"

#ifdef BS_CLOUD_TESTS

#include "BSBestiaryFixture.h"
#include "Enemies/BSBestiaryBrains.h"
#include "Enemies/Elites/BSEliteRules.h"
#include "Hero/Common/BSFlatJson.h"
#include "Progression/BSGameRng.h"
#include "Waves/BSWaveCompose.h"
#include "Waves/BSWaveTables.h"
#include <cstdio>
#include <map>
#include <random>
#include <set>
#include <type_traits>

namespace BSBestiaryTest
{
	constexpr float Dt = 1.f / 60.f;
	/** Marche du Fantassin (heroes/fantassin.json > stats.move_speed), cm/s. */
	constexpr double HeroWalk = 700.0;

	template <size_t N>
	FBSFlatJson Read(const BSBestiaryFixture::FEntry (&From)[N])
	{
		FBSFlatJson Out;
		for (const BSBestiaryFixture::FEntry& E : From)
		{
			if (E.Text) { Out.AddText(E.Key, E.Text); } else { Out.AddNumber(E.Key, E.Number); }
		}
		return Out;
	}
	const FBSFlatJson& Foes(bool bTuned = true)
	{
		static const FBSFlatJson Before = Read(BSBestiaryFixture::enemiesBefore), After = Read(BSBestiaryFixture::enemiesAfter);
		return bTuned ? After : Before;
	}
	const FBSFlatJson& WavesJson(bool bTuned = true)
	{
		static const FBSFlatJson Before = Read(BSBestiaryFixture::arena_wavesBefore), After = Read(BSBestiaryFixture::arena_wavesAfter);
		return bTuned ? After : Before;
	}
	const FBSFlatJson& Maps()
	{
		static const FBSFlatJson All = Read(BSBestiaryFixture::arena_mapsAfter);
		return All;
	}
	struct FGet
	{
		std::string Type;
		float operator()(const TCHAR* Key, float Default) const { return Foes().NumberOr((std::string("types.") + Type + "." + Key).c_str(), Default); }
	};

	class FDice final : public IBSEnemyDice
	{
	public:
		explicit FDice(unsigned Seed = 7) : Rng(Seed) {}
		virtual float Range(float Lo, float Hi) override { return Lo + (Hi - Lo) * static_cast<float>(Rng() % 10001) / 10000.f; }
		virtual bool Chance(float P) override { return Range(0.f, 1.f) < P; }
	private:
		std::mt19937 Rng;
	};

	bool Inside(const TArray<FBSAttackZone>& Zones, const FVector& P)
	{
		for (const FBSAttackZone& Z : Zones) { if (Z.Contains(P)) { return true; } }
		return false;
	}

	/** Un corps qui obéit à son cerveau, contre un héros posé où le test le veut. */
	template <typename FBrain>
	struct FBody
	{
		FBrain Brain;
		FDice Dice{7};
		EBSEnemyPhase Phase = EBSEnemyPhase::Move;
		float PhaseTime = 0.f;
		int32 Ticks = 0;
		float Speed = 340.f;
		FVector At = FVector::ZeroVector;
		FVector Forward = FVector(1, 0, 0);
		FVector Hero = FVector(300, 0, 0);
		bool bAllies = false;
		std::vector<EBSBestiaryAttack> Struck;
		TArray<FBSAttackZone> StruckAt;
		float LastWindup = 0.f;

		bool Step()
		{
			++Ticks;
			PhaseTime += Dt;
			if constexpr (std::is_same_v<FBrain, FBSArpenteurBrain>) { Brain.Age(Dt); }
			FBSEnemySense S;
			S.Phase = Phase;
			S.PhaseTime = PhaseTime;
			S.bHasTarget = true;
			S.Position = At;
			S.HeroPos = Hero;
			S.ToTarget = Hero - At;
			S.Forward = Forward;
			S.MoveSpeed = Speed;
			S.bHasAllies = bAllies;
			S.bDecisionTick = Ticks % 3 == 0;
			const FBSEnemyIntent I = Brain.Step(S, Dt, Dice);
			At = At + I.Velocity * static_cast<double>(Dt);
			if (!I.FaceDir.IsNearlyZero()) { Forward = I.FaceDir.GetSafeNormal2D(); }
			if (I.Enters(EBSEnemyPhase::Windup)) { LastWindup = I.WindupDuration; }
			const bool bHit = I.Action == EBSEnemyAction::StrikeZones;
			if (bHit)
			{
				Struck.push_back(Brain.GetAttack());
				StruckAt = Brain.Zones(At, Forward);
			}
			for (int32 N = 0; N < I.NumPhases; ++N)
			{
				BS_TRUE("phase permise", BSEnemyRules::CanTransition(Phase, I.Phases[N]));
				Phase = I.Phases[N];
				PhaseTime = 0.f;
			}
			return bHit;
		}
		void Run(float Seconds) { for (int32 i = 0; i < FMath::RoundToInt(Seconds * 60.f); ++i) { Step(); } }
		bool RunUntilStrike(float Seconds)
		{
			for (int32 i = 0; i < FMath::RoundToInt(Seconds * 60.f); ++i) { if (Step()) { return true; } }
			return false;
		}
	};

	FBody<FBSArpenteurBrain> Arpenteur()
	{
		FBody<FBSArpenteurBrain> B;
		B.Brain.T = FBSArpenteurTuning::FromData(FGet{"arpenteur"});
		B.Brain.Begin(B.Dice);
		B.Hero = FVector(800, 0, 0);
		return B;
	}
	FBody<FBSBourdonBrain> Bourdon()
	{
		FBody<FBSBourdonBrain> B;
		B.Brain.T = FBSBourdonTuning::FromData(FGet{"bourdon"});
		B.Hero = FVector(200, 0, 0);
		return B;
	}
	FBody<FBSGlaneurBrain> Glaneur()
	{
		FBody<FBSGlaneurBrain> B;
		B.Brain.T = FBSGlaneurTuning::FromData(FGet{"glaneur"});
		return B;
	}

	bool Tables(uint64 Seed, FBSWaveTables& Out, bool bTuned = true, const TCHAR* Difficulty = TEXT("normal"))
	{
		FBSWaveSelection Pick;
		Pick.Mode = TEXT("complete");
		Pick.Difficulty = Difficulty;
		Pick.Map = TEXT("fonderie");
		Pick.Seed = Seed;
		TArray<FString> Errors;
		return FBSWaveTables::Build(WavesJson(bTuned), Foes(bTuned), Maps(), Pick, Out, Errors);
	}
	int32 UnlockOf(const FBSWaveTables& T, const TCHAR* Id) { return static_cast<int32>(FBSWaveTables::ValueOf(T.TypeUnlock, Id, 0.0)); }
	const TCHAR* const NewIds[] = {TEXT("arpenteur"), TEXT("bourdon"), TEXT("glaneur")};
}

using namespace BSBestiaryTest;

// ---------------------------------------------------------------- Arpenteur

BS_TEST(FBSBestiaryDashWatch, "BestSlayer.Bestiary.DashWatchKeepsTheWholePath")
{
	FBSDashWatch W;
	BS_FALSE("au repos", W.Step(false, FVector(0, 0, 0)));
	BS_FALSE("il part", W.Step(true, FVector(40, 0, 0)));
	BS_FALSE("il file", W.Step(true, FVector(300, 0, 0)));
	BS_TRUE("il finit", W.Step(false, FVector(420, 0, 0)));
	BS_NEAR("départ d'avant le premier pas", W.From.X, 0.0, 0.01);
	BS_NEAR("arrivée", W.To.X, 420.0, 0.01);
	BS_FALSE("une seule fois", W.Step(false, FVector(430, 0, 0)));
	BS_PASS;
}

BS_TEST(FBSBestiaryTrace, "BestSlayer.Bestiary.DashPathIsCut")
{
	auto B = Arpenteur();
	B.Run(2.f);
	BS_EQ("sans esquive, rien au début", static_cast<int32>(B.Struck.size()), 0);
	const FVector From(600, -200, 0), To(600, 250, 0);
	BS_TRUE("esquive relevée", B.Brain.NoteDash(B.At, From, To));
	B.Hero = To;
	BS_TRUE("il répond", B.RunUntilStrike(1.2f));
	BS_TRUE("entaille", B.Struck.back() == EBSBestiaryAttack::Trace);
	BS_TRUE("resté à l'arrivée : touché", Inside(B.StruckAt, To));
	BS_TRUE("au milieu du tracé : touché", Inside(B.StruckAt, (From + To) * 0.5));
	const double Half = B.Brain.T.Trace.HalfWidth;
	BS_FALSE("un pas de côté suffit", Inside(B.StruckAt, To + FVector(Half + 5.0, 0, 0)));
	// Le pas de côté prend bien moins que la préparation, à la marche
	BS_TRUE("le temps de sortir", (Half + B.Brain.T.PadCm) / HeroWalk < 0.4 * B.LastWindup);
	// L'allié d'en face, resté sur le tracé, prend l'entaille
	BS_TRUE("la horde aussi", Inside(B.StruckAt, FVector(620, 0, 0)) && B.Brain.T.Trace.FoeShare > 0.f);
	BS_PASS;
}

BS_TEST(FBSBestiaryTraceLimits, "BestSlayer.Bestiary.OnlyRealDashesCount")
{
	auto B = Arpenteur();
	BS_FALSE("trop courte", B.Brain.NoteDash(B.At, FVector(500, 0, 0), FVector(600, 0, 0)));
	BS_FALSE("trop loin", B.Brain.NoteDash(B.At, FVector(1900, 0, 0), FVector(1900, 400, 0)));
	// Relevée pendant sa pause : oubliée, il ne frappe pas à retardement
	B.Run(2.f);
	B.Brain.NoteDash(B.At, FVector(500, 0, 0), FVector(500, 400, 0));
	B.RunUntilStrike(1.5f);
	B.Brain.NoteDash(B.At, FVector(500, 0, 0), FVector(500, 400, 0));
	for (int32 i = 0; i < 150; ++i) { B.Step(); }
	BS_EQ("une esquive pendant la pause est gratuite", static_cast<int32>(B.Struck.size()), 1);
	BS_PASS;
}

BS_TEST(FBSBestiaryPoint, "BestSlayer.Bestiary.StandingStillIsPointedAt")
{
	auto B = Arpenteur();
	bool bHit = false;
	int32 At = 0;
	for (int32 i = 0; i < 600 && !bHit; ++i) { bHit = B.Step(); At = i; }
	BS_TRUE("il pointe", bHit && B.Struck.back() == EBSBestiaryAttack::Point);
	BS_TRUE("pas avant idle_time", static_cast<float>(At) * Dt >= B.Brain.T.IdleS);
	BS_TRUE("vers le héros", Inside(B.StruckAt, B.Hero));
	const FVector Side(-B.Forward.Y, B.Forward.X, 0.0);
	BS_FALSE("un pas de côté l'évite", Inside(B.StruckAt, B.Hero + Side * static_cast<double>(B.Brain.T.Point.HalfWidth + 5.f)));
	// Axe figé : il reste assez de temps pour sortir à pied
	const float Left = B.LastWindup * (1.f - B.Brain.T.Point.LockShare);
	BS_TRUE("le temps de sortir", B.Brain.T.Point.HalfWidth / HeroWalk < Left);
	const double Dist = (B.Hero - B.At).Size();
	BS_TRUE("il tient ses distances", Dist >= B.Brain.T.MinDistance - 80.f && Dist <= B.Brain.T.MaxDistance + 80.f);
	BS_PASS;
}

// ---------------------------------------------------------------- Bourdon

namespace BSBestiaryTest
{
	/** Frappe un Bourdon à intervalle régulier par salves : Burst coups, puis Rest s de pause. */
	struct FBellRun { int32 Overloads = 0; float KillS = 0.f; };
	FBellRun Ring(int32 Burst, float Gap, float Rest, float Hit, float Health)
	{
		auto B = Bourdon();
		FBellRun Out;
		float Next = 0.f;
		int32 Done = 0;
		for (int32 i = 0; i < 60 * 60 && Health > 0.f; ++i)
		{
			Next -= Dt;
			B.Brain.Gauge.Step(B.Brain.T, Dt);
			if (Next <= 0.f)
			{
				Health -= Hit * (B.Brain.Gauge.IsSilent(B.Brain.T) ? B.Brain.T.SilentMult : 1.f);
				B.Brain.Gauge.Strike(B.Brain.T, 1, true);
				++Done;
				Next = Done % Burst == 0 ? Rest : Gap;
			}
			if (B.Step() && B.Struck.back() == EBSBestiaryAttack::Overload) { ++Out.Overloads; }
			Out.KillS = static_cast<float>(i) * Dt;
		}
		return Out;
	}
}

BS_TEST(FBSBestiaryBell, "BestSlayer.Bestiary.HammeringMakesTheBellAnswer")
{
	const FBellRun Mash = Ring(1000, 0.3f, 0.3f, 10.f, 300.f);
	const FBellRun Calm = Ring(4, 0.3f, 0.85f, 10.f, 300.f);
	std::printf("  Bourdon, 300 PV, coups de 10 : marteler %d notes en %.1f s ; quatre coups puis une pause %d note en %.1f s\n",
		Mash.Overloads, Mash.KillS, Calm.Overloads, Calm.KillS);
	BS_TRUE("marteler fait déborder", Mash.Overloads >= 2);
	BS_EQ("souffler après quatre coups : jamais", Calm.Overloads, 0);
	BS_TRUE("le bon rythme coûte à peine plus de temps", Calm.KillS < Mash.KillS * 1.35f);
	BS_PASS;
}

BS_TEST(FBSBestiaryGauge, "BestSlayer.Bestiary.GaugeRules")
{
	const FBSBourdonTuning T = FBSBourdonTuning::FromData(FGet{"bourdon"});
	FBSBellGauge G;
	const auto Wait = [&](float S) { for (int32 i = 0; i < FMath::RoundToInt(S * 60.f); ++i) { G.Step(T, Dt); } };
	BS_TRUE("intact : dans le silence", G.IsSilent(T));
	BS_TRUE("premier coup", G.Strike(T, 1, true));
	BS_FALSE("plus de silence", G.IsSilent(T));
	BS_FALSE("deux coups du même geste comptent pour un", G.Strike(T, 1, true));
	Wait(0.2f);
	BS_FALSE("une brûlure ne sonne pas", G.Strike(T, 1, false));
	for (int32 i = 0; i < 4; ++i) { Wait(0.2f); G.Strike(T, 1, true); }
	BS_TRUE("cinq coups : pleine", G.IsFull(T));
	BS_EQ("cinq fêlures", G.Cracks(T), 5);
	Wait(2.f);
	BS_TRUE("pleine, elle ne se tait plus", G.IsFull(T));
	G.Close();
	BS_FALSE("elle sonne : fermée", G.Strike(T, 1, true));
	BS_FALSE("pas de coup de silence gratuit", G.IsSilent(T));
	G.Reopen();
	Wait(0.2f);
	G.Strike(T, 1, true);
	Wait(0.2f);
	G.Strike(T, 2, true);
	BS_EQ("à deux, elle en encaisse plus", G.Limit(T), T.Hits + T.HitsPerHero);
	Wait(T.SilenceS + 0.02f);
	BS_EQ("le silence l'apaise", G.GetRung(), 0);
	BS_PASS;
}

BS_TEST(FBSBestiaryOverload, "BestSlayer.Bestiary.OverloadConeCanBeTurned")
{
	auto B = Bourdon();
	for (int32 i = 0; i < 5; ++i) { for (int32 k = 0; k < 12; ++k) { B.Brain.Gauge.Step(B.Brain.T, Dt); } B.Brain.Gauge.Strike(B.Brain.T, 1, true); }
	BS_TRUE("elle répond", B.RunUntilStrike(1.5f));
	BS_TRUE("la note de trop", B.Struck.back() == EBSBestiaryAttack::Overload);
	const FBSBestiaryMove& M = B.Brain.T.Overload;
	// Au contact, sortir par le côté se fait à pied une fois l'axe figé
	const double Aside = 200.0 * FMath::Sin(FMath::DegreesToRadians(M.HalfAngle));
	BS_TRUE("sortir du cône au contact", Aside / HeroWalk < M.Windup * (1.f - M.LockShare));
	BS_TRUE("un allié derrière le héros est pris", Inside(B.StruckAt, B.Hero + B.Forward * 300.0));
	BS_FALSE("derrière lui, on est à l'abri", Inside(B.StruckAt, B.At - B.Forward * 150.0));
	BS_TRUE("elle étourdit la horde", M.FoeStunS > 1.f && M.FoeShare > 0.f);
	BS_EQ("la jauge repart de zéro", B.Brain.Gauge.GetRung(), 0);
	// La note qui déborde pendant un coup normal n'attend pas la fin de sa récupération
	auto C = Bourdon();
	C.RunUntilStrike(3.f);
	for (int32 i = 0; i < 5; ++i) { for (int32 k = 0; k < 8; ++k) { C.Brain.Gauge.Step(C.Brain.T, Dt); } C.Brain.Gauge.Strike(C.Brain.T, 1, true); }
	int32 Ticks = 0;
	while (C.Brain.GetAttack() != EBSBestiaryAttack::Overload && Ticks < 60) { C.Step(); ++Ticks; }
	BS_TRUE("elle passe devant", Ticks < 20);
	BS_PASS;
}

// ---------------------------------------------------------------- Glaneur

BS_TEST(FBSBestiaryGleaner, "BestSlayer.Bestiary.GleanerFeedsOnDeathsNearHim")
{
	auto B = Glaneur();
	BS_FALSE("mort trop loin : rien", B.Brain.Reach(950.f));
	const auto Wait = [&](float S) { int32 N = 0; for (int32 i = 0; i < FMath::RoundToInt(S * 60.f); ++i) { N += B.Brain.StepLoad(Dt); } return N; };
	BS_TRUE("mort proche", B.Brain.Reach(500.f));
	BS_FALSE("deux morts d'un coup : une seule pièce", B.Brain.Reach(500.f));
	BS_EQ("le débris vole d'abord", Wait(0.5f), 0);
	BS_EQ("puis tombe dans la hotte", Wait(0.25f), 1);
	for (int32 i = 0; i < 8; ++i) { B.Brain.Reach(300.f); Wait(0.8f); }
	BS_EQ("cinq pièces au plus", B.Brain.GetLoad(), FBSGlaneurTuning::MaxLoad);
	BS_NEAR("pleine, elle pare devant", B.Brain.Guard(1.f, false), 0.5f, 0.001f);
	BS_NEAR("pas les zones", B.Brain.Guard(1.f, true), 1.f, 0.001f);
	BS_TRUE("le dos est ouvert", B.Brain.Guard(-1.f, false) > 1.f);
	BS_NEAR("renversée, elle écrase ses voisins", B.Brain.SpillShare(5), B.Brain.T.SpillCap, 0.001f);
	BS_EQ("et se vide", B.Brain.Spill(), 5);
	BS_EQ("vide", B.Brain.GetLoad(), 0);
	BS_PASS;
}

BS_TEST(FBSBestiaryDump, "BestSlayer.Bestiary.DumpGrowsWithTheLoad")
{
	auto B = Glaneur();
	B.bAllies = true;
	B.Hero = FVector(520, 0, 0);
	B.Run(6.f);
	BS_EQ("léger, il reste en retrait", static_cast<int32>(B.Struck.size()), 0);
	const double Dist = (B.Hero - B.At).Size();
	BS_TRUE("à distance", Dist > 330.0 && Dist < 720.0);
	B.Brain.SetLoad(3);
	BS_TRUE("chargé, il vient déverser", B.RunUntilStrike(6.f) && B.Struck.back() == EBSBestiaryAttack::Dump);
	const float Far3 = B.StruckAt[0].FarCm, Mult3 = B.Brain.DamageMult();
	auto C = Glaneur();
	C.Hero = FVector(520, 0, 0);
	C.Brain.SetLoad(5);
	BS_TRUE("plein", C.RunUntilStrike(6.f) && C.Struck.back() == EBSBestiaryAttack::Dump);
	BS_TRUE("plus loin et plus fort", C.StruckAt[0].FarCm > Far3 + 100.f && C.Brain.DamageMult() > Mult3 + 0.3f);
	BS_TRUE("le temps de sortir de l'axe à pied", B.Brain.T.Dump.HalfWidth / HeroWalk < B.Brain.T.Dump.Windup * (1.f - B.Brain.T.Dump.LockShare));
	auto D = Glaneur();
	D.Hero = FVector(200, 0, 0);
	BS_TRUE("sans charge ni allié : le croc", D.RunUntilStrike(3.f) && D.Struck.back() == EBSBestiaryAttack::Hook);
	BS_PASS;
}

// ---------------------------------------------------------------- Communs

BS_TEST(FBSBestiaryLongRun, "BestSlayer.Bestiary.LongRunsKeepLegalPhases")
{
	std::mt19937 Rng(3);
	auto A = Arpenteur();
	auto B = Bourdon();
	auto G = Glaneur();
	FVector Hero(500, 0, 0);
	for (int32 i = 0; i < 60 * 120; ++i)
	{
		Hero = Hero + FVector(static_cast<double>(Rng() % 21) - 10.0, static_cast<double>(Rng() % 21) - 10.0, 0.0);
		A.Hero = B.Hero = G.Hero = Hero;
		if (i % 200 == 0) { A.Brain.NoteDash(A.At, Hero, Hero + FVector(0, 380, 0)); }
		if (i % 17 == 0) { B.Brain.Gauge.Strike(B.Brain.T, 1, true); }
		if (i % 90 == 0) { G.Brain.Reach(200.f); }
		B.Brain.Gauge.Step(B.Brain.T, Dt);
		G.Brain.StepLoad(Dt);
		A.Step();
		B.Step();
		G.Step();
	}
	std::set<EBSBestiaryAttack> Seen(A.Struck.begin(), A.Struck.end());
	Seen.insert(B.Struck.begin(), B.Struck.end());
	Seen.insert(G.Struck.begin(), G.Struck.end());
	BS_TRUE("leurs coups sortent tous", Seen.size() >= 5);
	BS_TRUE("ils ne restent jamais bloqués", A.Struck.size() > 20 && B.Struck.size() > 20 && G.Struck.size() > 15);
	BS_PASS;
}

BS_TEST(FBSBestiaryElites, "BestSlayer.Bestiary.ElitesChangeTheQuestion")
{
	FBSEliteTables T;
	TArray<FString> Errors;
	BS_TRUE("table des Élites", FBSEliteTables::Build(Foes(), T, Errors));
	const FBSEliteAffixPair Worn;
	FBSArpenteurBrain A;
	A.T = FBSArpenteurTuning::FromData(FGet{"arpenteur"});
	BS_EQ("une entaille", A.TraceZones(FVector(0, 0, 0), FVector(400, 0, 0)).Num(), 1);
	BSEliteRules::Tune(A.T, T.ModsOf(TEXT("arpenteur")), Worn, T);
	const TArray<FBSAttackZone> Cross = A.TraceZones(FVector(0, 0, 0), FVector(400, 0, 0));
	BS_EQ("l'Élite croise la sienne", Cross.Num(), 2);
	BS_TRUE("au milieu du tracé", Cross[1].Contains(FVector(200, 140, 0)));
	FBSBourdonTuning B = FBSBourdonTuning::FromData(FGet{"bourdon"});
	const int32 Hits = B.Hits;
	BSEliteRules::Tune(B, T.ModsOf(TEXT("bourdon")), Worn, T);
	BS_EQ("la grosse cloche encaisse plus", B.Hits, Hits + 2);
	BS_NEAR("un Élite pris dans le coup d'un allié en prend le quart", BSBestiaryRules::FoeDamage(1000.f, 0.4f, true, 0.25f), 100.f, 0.01f);
	BS_PASS;
}

BS_TEST(FBSBestiaryMirror, "BestSlayer.Bestiary.GuestShowsTheSameZone")
{
	auto Host = Arpenteur();
	Host.Run(2.f);
	Host.Brain.NoteDash(Host.At, FVector(600, -200, 0), FVector(600, 250, 0));
	Host.RunUntilStrike(1.2f);
	FBSArpenteurBrain Guest;
	Guest.T = Host.Brain.T;
	Guest.Mirror(EBSBestiaryAttack::Trace, Guest.T.Trace, Host.StruckAt);
	const TArray<FBSAttackZone> Shown = Guest.Zones(FVector(0, 0, 0), FVector(0, 1, 0));
	BS_EQ("même nombre", Shown.Num(), Host.StruckAt.Num());
	BS_NEAR("même départ", Shown[0].Origin.Y, Host.StruckAt[0].Origin.Y, 0.01);
	Guest.Drop();
	BS_EQ("coupé : plus rien", Guest.Zones(FVector(0, 0, 0), FVector(0, 1, 0)).Num(), 0);
	BS_PASS;
}

// ---------------------------------------------------------------- Vagues

BS_TEST(FBSBestiaryArrival, "BestSlayer.Bestiary.OneNewTypeAtATime")
{
	std::map<std::string, int> Orders;
	for (uint64 Seed = 1; Seed <= 600; ++Seed)
	{
		FBSWaveTables T;
		BS_TRUE("tables", Tables(Seed, T));
		std::set<int32> Waves;
		std::string Order;
		for (const TCHAR* Id : NewIds)
		{
			Waves.insert(UnlockOf(T, Id));
			Order += std::to_string(UnlockOf(T, Id)) + " ";
		}
		BS_TRUE("vagues 3, 10 et 15", Waves == std::set<int32>({3, 10, 15}));
		++Orders[Order];
	}
	BS_EQ("les six ordres sortent", static_cast<int32>(Orders.size()), 6);
	for (const auto& O : Orders) { BS_TRUE("à peu près autant", O.second > 60 && O.second < 145); }
	FBSWaveTables Again, Same, Plain;
	Tables(77, Again);
	Tables(77, Same);
	Tables(0, Plain);
	for (const TCHAR* Id : NewIds) { BS_EQ("partie reprise : même ordre", UnlockOf(Again, Id), UnlockOf(Same, Id)); }
	BS_EQ("sans graine : ordre du fichier", UnlockOf(Plain, TEXT("glaneur")), 3);
	// Une vague, une leçon : aucun type d'avant n'arrive à ces vagues-là
	for (const FBSWaveValue& V : Again.TypeUnlock)
	{
		const bool bNew = Again.Newcomers.Contains(V.Id);
		const int32 W = static_cast<int32>(V.Value);
		BS_TRUE("vague libre", bNew || (W != 3 && W != 10 && W != 15));
	}
	BS_PASS;
}

BS_TEST(FBSBestiaryGuaranteed, "BestSlayer.Bestiary.NewTypeIsSeenOnItsWave")
{
	int32 Late = 0;
	for (uint64 Seed = 1; Seed <= 120; ++Seed)
	{
		FBSWaveTables T;
		Tables(Seed, T);
		FBSRngStreams Rng;
		Rng.BeginMatch(Seed);
		for (int32 W = 1; W <= 20; ++W)
		{
			for (const TCHAR* Special : {TEXT(""), TEXT("horde")})
			{
				double Spent = 0.0;
				std::set<std::string> Seen;
				for (const FBSWaveEntry& E : BSWaveCompose::Compose(W, Special, 1, T, *Rng.Stream(TEXT("waves")), *Rng.Stream(TEXT("spawns"))))
				{
					Seen.insert(std::string(*E.TypeId));
					Spent += E.bElite ? 0.0 : FBSWaveTables::ValueOf(T.TypeCosts, E.TypeId, 0.0);
				}
				for (const TCHAR* Id : NewIds)
				{
					const int32 Opens = UnlockOf(T, Id);
					if (W == Opens) { BS_TRUE("là le jour de sa leçon", Seen.count(Id) == 1); }
					if (W < Opens) { BS_TRUE("jamais avant", Seen.count(Id) == 0); }
					if (W > Opens && Seen.count(Id)) { ++Late; }
				}
				const double Mult = std::string(Special).empty() ? 1.0 : 1.3;
				BS_TRUE("le budget tient", Spent <= BSWaveCompose::Budget(W, T) * Mult + 0.01);
			}
		}
	}
	BS_TRUE("ils reviennent ensuite", Late > 1000);
	BS_PASS;
}

BS_TEST(FBSBestiaryWeight, "BestSlayer.Bestiary.WavesKeepTheirWeight")
{
	std::printf("  vague : PV de la vague et XP, avant → après (moyenne de 400 parties)\n");
	for (const int32 W : {3, 6, 10, 15, 20})
	{
		double Hp[2] = {0, 0}, Xp[2] = {0, 0}, Kinds[2] = {0, 0};
		for (int32 Side = 0; Side < 2; ++Side)
		{
			for (uint64 Seed = 1; Seed <= 400; ++Seed)
			{
				FBSWaveTables T;
				Tables(Seed, T, Side == 1);
				FBSRngStreams Rng;
				Rng.BeginMatch(Seed);
				std::set<std::string> Seen;
				for (const FBSWaveEntry& E : BSWaveCompose::Compose(W, TEXT(""), 1, T, *Rng.Stream(TEXT("waves")), *Rng.Stream(TEXT("spawns"))))
				{
					const FString Root = FString(TEXT("types.")) + E.TypeId;
					Seen.insert(std::string(*E.TypeId));
					Hp[Side] += Foes(Side == 1).NumberOr(*(Root + TEXT(".health")), 0.f) * (E.bElite ? 5.0 : 1.0);
					Xp[Side] += Foes(Side == 1).NumberOr(*(Root + TEXT(".xp")), 0.f) * (E.bElite ? 8.0 : 1.0);
				}
				Kinds[Side] += static_cast<double>(Seen.size());
			}
		}
		std::printf("  %2d : %.0f → %.0f PV, %.1f → %.1f XP, %.1f → %.1f types\n", W, Hp[0] / 400, Hp[1] / 400, Xp[0] / 400, Xp[1] / 400, Kinds[0] / 400, Kinds[1] / 400);
		BS_NEAR("PV", Hp[1] / Hp[0], 1.0, 0.12);
		BS_NEAR("XP", Xp[1] / Xp[0], 1.0, 0.12);
		BS_TRUE("plus de types à la fois", Kinds[1] > Kinds[0]);
	}
	BS_PASS;
}

BS_TEST(FBSBestiaryOff, "BestSlayer.Bestiary.NothingWithoutTheKeys")
{
	FBSWaveTables T;
	Tables(42, T, false);
	BS_EQ("aucun nouveau", T.Newcomers.Num(), 0);
	for (const TCHAR* Id : NewIds) { BS_FALSE("inconnu", FBSWaveTables::HasValue(T.TypeCosts, Id)); }
	FBSWaveTables S;
	Tables(1234, S, false);
	for (int32 i = 0; i < T.TypeUnlock.Num(); ++i) { BS_NEAR("la graine ne change rien", T.TypeUnlock[i].Value, S.TypeUnlock[i].Value, 0.0); }
	BS_PASS;
}

#endif
