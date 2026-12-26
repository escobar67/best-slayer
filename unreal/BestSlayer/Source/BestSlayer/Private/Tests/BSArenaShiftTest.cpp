// L'arène se transforme après chaque boss (BestSlayer.ArenaShift.*) : places, cycles, coups et texte réseau, sur les
// vrais réglages (Data/arena_mue.json).

#include "BSTestMacros.h"

#include "Hero/Common/BSFlatJson.h"
#include "Match/BSArenaShift.h"
#include "BSArenaShiftBench.h"

#include <cstdio>
#include <cstdlib>

#ifdef BS_CLOUD_TESTS
#include "BSArenaShiftFixture.h"
#else
#include "Data/BSGamePaths.h"
#include "Hero/Common/BSFlatJsonLoader.h"
#endif

#if defined(BS_CLOUD_TESTS) || WITH_DEV_AUTOMATION_TESTS

namespace BSArenaShiftTest
{
	constexpr double StepS = 1.0 / 60.0;
	const TCHAR* const Bosses[] = { TEXT("contremaitre"), TEXT("mere_crachat"), TEXT("astrarique") };

	FBSFlatJson Json()
	{
		FBSFlatJson Out;
#ifdef BS_CLOUD_TESTS
		for (const BSArenaShiftFixture::FEntry& E : BSArenaShiftFixture::Entries)
		{
			if (E.Text) { Out.AddText(E.Key, E.Text); }
			else { Out.AddNumber(E.Key, E.Number); }
		}
#else
		TArray<FString> Errors;
		BSFlatJsonLoader::LoadFile(BSGamePaths::Project(TEXT("Data/arena_mue.json")), Out, Errors);
#endif
		return Out;
	}

	FBSArenaShift Ready()
	{
		FBSArenaShift Shift;
		TArray<FString> Errors;
		Shift.Load(Json(), Errors);
		return Shift;
	}

	/** Cour carrée de La Fonderie, la plus petite des arènes. */
	bool Yard(const FVector2D& P) { return FMath::Abs(P.X) < 22.5 && FMath::Abs(P.Y) < 22.5; }

	/** Avance de Seconds et rend tous les coups. */
	TArray<FBSTrapStrike> Run(FBSArenaShift& Shift, double Seconds)
	{
		TArray<FBSTrapStrike> All;
		const int32 Steps = static_cast<int32>(Seconds / StepS + 0.5);
		for (int32 I = 0; I < Steps; ++I) { Shift.Step(StepS, All); }
		return All;
	}
}

BS_TEST(FBSArenaShiftDataTest, "BestSlayer.ArenaShift.EveryMidBossLeavesATrap")
{
	FBSArenaShift Shift;
	TArray<FString> Errors;
	BS_TRUE("réglages lus", Shift.Load(BSArenaShiftTest::Json(), Errors));
	BS_EQ("sans erreur", Errors.Num(), 0);
	for (const TCHAR* Boss : BSArenaShiftTest::Bosses)
	{
		const FBSTrapTuning* T = Shift.TuningOf(FString(Boss));
		BS_TRUE("un piège par boss de mi-parcours", T != nullptr);
		if (!T) { continue; }
		BS_FALSE("annoncé par un titre", T->Title.IsEmpty() || T->Line.IsEmpty());
		BS_TRUE("les ennemis prennent bien plus que le héros", T->Foes >= T->Heroes * 2.f);
		BS_TRUE("un boss y perd moins qu'une Élite, une Élite moins qu'un ennemi", T->Bosses < T->Elites && T->Elites < T->Foes);
		BS_TRUE("un temps calme, une annonce, un coup : les trois ont un cycle", T->RestS >= 1.0 && T->LiveS > 0.0);
		BS_TRUE("toujours annoncé au moins une seconde", T->WarnS >= 1.0);
	}
	BS_TRUE("le boss final n'en laisse pas", Shift.TuningOf(FString(TEXT("grand_recycleur"))) == nullptr);
	FBSArenaShift Off;
	BS_FALSE("sans fichier, l'arène ne change pas", Off.Load(FBSFlatJson(), Errors));
	BS_EQ("et sans erreur", Errors.Num(), 0);
	BS_FALSE("rien n'est posé", Off.Add(FString(TEXT("contremaitre")), 1, BSArenaShiftTest::Yard, TArray<FVector2D>(), false));
	BS_PASS;
}

BS_TEST(FBSArenaShiftBossCapTest, "BestSlayer.ArenaShift.ABossLosesFivePercentAtMostInAWholeFight")
{
	// 150 s, la durée voulue du boss final, planté au pire endroit de chaque paire de pièges
	const FString Pairs[3][2] = { {TEXT("contremaitre"), TEXT("mere_crachat")}, {TEXT("contremaitre"), TEXT("astrarique")}, {TEXT("mere_crachat"), TEXT("astrarique")} };
	for (const auto& Pair : Pairs)
	{
		for (uint64 Seed = 1; Seed <= 4; ++Seed)
		{
			FBSArenaShift Shift = BSArenaShiftTest::Ready();
			for (const FString& Boss : Pair) { Shift.Add(Boss, Seed, BSArenaShiftTest::Yard, TArray<FVector2D>(), true); }
			double Worst = 0.0, Bare = 0.0;
			for (const FBSTrapSet& Set : Shift.GetSets())
			{
				for (int32 Unit = 0; Unit < Shift.UnitsOf(Set); ++Unit)
				{
					const FBSTrapStrike S = Shift.StrikeOf(Set, Unit, 0);
					const FVector2D At = (S.From + S.To) * 0.5;
					Worst = FMath::Max(Worst, BSArenaShiftBench::BossLoss(Shift, At, 1.6, 150.0, true));
					Bare = FMath::Max(Bare, BSArenaShiftBench::BossLoss(Shift, At, 1.6, 150.0, false));
				}
			}
			if (std::getenv("BS_MUE")) { std::printf("boss %s + %s, graine %d : %.1f %% (sans plafond %.1f %%)\n", TCHAR_TO_UTF8(*Pair[0]), TCHAR_TO_UTF8(*Pair[1]), static_cast<int32>(Seed), 100.0 * Worst, 100.0 * Bare); }
			BS_TRUE("5 % de sa vie au plus par combat", Worst <= 0.05 + 1.e-4);
			BS_TRUE("le piège se sent quand même", Worst >= 0.01);
		}
	}
	const FBSArenaShift Shift = BSArenaShiftTest::Ready();
	BS_NEAR("il reste ce qui manque", Shift.BossRoom(500.f, 10000.f, 300.f), 200.0, 0.01);
	BS_NEAR("plafond atteint : plus rien", Shift.BossRoom(500.f, 10000.f, 520.f), 0.0, 1.e-6);
	BS_NEAR("sans la clé, le coup entier", FBSArenaShift().BossRoom(500.f, 10000.f, 9000.f), 500.0, 1.e-6);
	BS_PASS;
}

BS_TEST(FBSArenaShiftBalanceTest, "BestSlayer.ArenaShift.WaitingNeverBeatsFighting")
{
	double Most = 0.0, Least = 1.e9;
	for (const TCHAR* Boss : BSArenaShiftTest::Bosses)
	{
		FBSArenaShift Shift = BSArenaShiftTest::Ready();
		Shift.Add(FString(Boss), 3, BSArenaShiftTest::Yard, TArray<FVector2D>(), true);
		BSArenaShiftBench::FPlan Plan;
		const auto Wait = BSArenaShiftBench::Everywhere(Shift, Plan);
		Plan.Play = BSArenaShiftBench::EPlay::Fight;
		if (std::getenv("BS_MUE")) { std::printf("%-13s attendre : au mieux %.0f morts/min en (%.1f ; %.1f), %.0f pour lui, moyenne %.0f\n", TCHAR_TO_UTF8(Boss), Wait.Best.Kills, Wait.At.X, Wait.At.Y, Wait.Best.Mine, Wait.Mean.Kills); }
		for (const BSArenaShiftBench::FHands& Hero : BSArenaShiftBench::Hands)
		{
			BSArenaShiftBench::Take(Plan, Hero);
			const auto Fight = BSArenaShiftBench::Everywhere(Shift, Plan, 3.0);
			const auto Same = BSArenaShiftBench::Play(Shift, Wait.At, Plan);
			if (std::getenv("BS_MUE"))
			{
				std::printf("   %-10s se battre : %.0f morts/min, dont piège %.1f (%.0f %%), au mieux %.0f dont piège %.0f ; au bord %.0f dont piège %.0f ; douleur %.2f/min\n", TCHAR_TO_UTF8(Hero.Hero),
					Fight.Mean.Kills, Fight.Mean.ByTrap, 100.0 * Fight.Mean.ByTrap / Fight.Mean.Kills, Fight.Best.Kills, Fight.Best.ByTrap, Same.Kills, Same.ByTrap, Fight.Mean.Pain);
			}
			BS_TRUE("le meilleur bord vaut moins de la moitié d'un combat ordinaire", Wait.Best.Kills < 0.5 * Fight.Mean.Kills);
			BS_TRUE("ce qui compte pour lui, encore moins", Wait.Best.Mine < 0.35 * Fight.Mean.Mine);
			BS_TRUE("se battre et pousser au même endroit rapporte toujours plus", Same.Mine > 1.8 * Wait.Best.Mine);
			BS_TRUE("bien placé, un piège achève au moins un ennemi sur dix : il n'est pas un décor", Same.ByTrap > 0.1 * Same.Kills);
		}
		BS_TRUE("le piège sert", Wait.Best.Kills >= 5.0);
		Most = FMath::Max(Most, Wait.Best.Kills);
		Least = FMath::Min(Least, Wait.Best.Kills);
	}
	BS_TRUE("aucun piège ne vaut 1,5 fois un autre", Most < 1.5 * Least);
	BS_PASS;
}

BS_TEST(FBSArenaShiftCreditTest, "BestSlayer.ArenaShift.LuredFoesCountOneInTwo")
{
	FBSArenaShift Shift = BSArenaShiftTest::Ready();
	int32 One = 0, Two = 0;
	for (int32 I = 0; I < 20; ++I)
	{
		One += Shift.CreditsChase(7) ? 1 : 0;
		if (I % 2 == 0) { Two += Shift.CreditsChase(9) ? 1 : 0; }
	}
	BS_EQ("la part promise, à tour de rôle", One, FMath::RoundToInt(20.f * Shift.ChaseCredit));
	BS_EQ("chaque héros a son compte", Two, FMath::RoundToInt(10.f * Shift.ChaseCredit));
	BS_TRUE("moins qu'un ennemi poussé", Shift.ChaseCredit > 0.f && Shift.ChaseCredit < 1.f);
	BS_FALSE("sans la clé, seul l'ennemi poussé compte", FBSArenaShift().CreditsChase(7));
	BS_PASS;
}

BS_TEST(FBSArenaShiftPushedTest, "BestSlayer.ArenaShift.APushedFoeLosesFarMore")
{
	const FBSArenaShift Shift = BSArenaShiftTest::Ready();
	BS_TRUE("pousser paie : trois fois plus sur un ennemi, moins sur une Élite", Shift.PushedMult >= 2.f && Shift.PushedElites > 1.f && Shift.PushedElites < Shift.PushedMult);
	for (const TCHAR* Boss : BSArenaShiftTest::Bosses)
	{
		FBSTrapStrike Hit;
		Hit.Kind = Shift.TuningOf(FString(Boss))->Kind;
		const auto Of = [&](EBSTrapVictim Who, bool bPushed) { return Shift.DamageOf(Hit, Who, 1000.f, bPushed); };
		BS_NEAR("ennemi", Of(EBSTrapVictim::Foe, true), Of(EBSTrapVictim::Foe, false) * Shift.PushedMult, 0.01);
		BS_NEAR("Élite", Of(EBSTrapVictim::Elite, true), Of(EBSTrapVictim::Elite, false) * Shift.PushedElites, 0.01);
		BS_NEAR("un boss, jamais", Of(EBSTrapVictim::Boss, true), Of(EBSTrapVictim::Boss, false), 1.e-6);
		BS_NEAR("un héros, jamais", Of(EBSTrapVictim::Hero, true), Of(EBSTrapVictim::Hero, false), 1.e-6);
	}
	BS_NEAR("sans la clé, rien ne change", FBSArenaShift().PushedMult, 1.0, 1.e-6);
	BS_PASS;
}

BS_TEST(FBSArenaShiftCatchTest, "BestSlayer.ArenaShift.CatchesTogetherMakeOneFlash")
{
	FBSTrapCatch Catch;
	FVector At;
	int32 Count = 0;
	BS_FALSE("personne : rien", Catch.Step(0.1, 0.3, At, Count));
	Catch.Note(FVector(100.0, 0.0, 0.0));
	Catch.Note(FVector(300.0, 0.0, 0.0));
	Catch.Note(FVector(200.0, 300.0, 0.0));
	BS_TRUE("trois ensemble : un seul éclat, tout de suite", Catch.Step(0.016, 0.3, At, Count) && Count == 3);
	BS_NEAR("au milieu d'eux", (At - FVector(200.0, 100.0, 0.0)).Size(), 0.0, 0.01);
	// Un par image pendant une seconde : quatre éclats au plus, et personne n'est oublié
	int32 Flashes = 0, Told = 0;
	for (int32 I = 0; I < 100; ++I)
	{
		if (I < 60) { Catch.Note(At); }
		if (Catch.Step(1.0 / 60.0, 0.3, At, Count)) { ++Flashes; Told += Count; }
	}
	BS_TRUE("jamais de rafale", Flashes >= 3 && Flashes <= 5);
	BS_EQ("chacun compté une fois", Told, 60);
	BS_PASS;
}

BS_TEST(FBSArenaShiftPlaceTest, "BestSlayer.ArenaShift.TrapsNeverOverlapWhateverTheSeedAndOrder")
{
	const int32 Orders[6][3] = { {0, 1, 2}, {0, 2, 1}, {1, 0, 2}, {1, 2, 0}, {2, 0, 1}, {2, 1, 0} };
	for (uint64 Seed = 1; Seed <= 40; ++Seed)
	{
		for (const int32(&Order)[3] : Orders)
		{
			FBSArenaShift Shift = BSArenaShiftTest::Ready();
			// Deux boss au plus dans une partie complète ; le troisième sert de marge
			for (int32 I = 0; I < 3; ++I)
			{
				const FBSTrapTuning* T = Shift.TuningOf(FString(BSArenaShiftTest::Bosses[Order[I]]));
				const bool bLaid = Shift.Add(T->Boss, Seed, BSArenaShiftTest::Yard, TArray<FVector2D>(), false);
				BS_TRUE("posé", bLaid);
				if (!bLaid) { BS_PASS; }
				if (I < 2) { BS_EQ("au complet", Shift.GetSets()[I].Spots.Num(), T->Count); }
			}
			for (int32 A = 0; A < 3; ++A)
			{
				const FBSTrapSet& One = Shift.GetSets()[A];
				for (const FVector2D& P : One.Spots)
				{
					BS_TRUE("centre dégagé", P.Size() > 4.0);
					BS_TRUE("dans l'arène", BSArenaShiftTest::Yard(P));
					for (int32 B = A + 1; B < 3; ++B)
					{
						const FBSTrapSet& Two = Shift.GetSets()[B];
						for (const FVector2D& Q : Two.Spots)
						{
							BS_TRUE("écart gardé", FVector2D::Distance(P, Q) > Shift.TuningOf(One.Kind)->FootM + Shift.TuningOf(Two.Kind)->FootM);
						}
					}
				}
			}
		}
	}
	BS_PASS;
}

BS_TEST(FBSArenaShiftClutterTest, "BestSlayer.ArenaShift.ScatteredObstaclesOnlyMoveTheTraps")
{
	for (uint64 Seed = 1; Seed <= 40; ++Seed)
	{
		// Huit caisses de 1,5 m en couronne, là où les pièges voudraient aller
		const auto Crates = [Seed](const FVector2D& P)
		{
			for (int32 I = 0; I < 8; ++I)
			{
				const float A = static_cast<float>(I) * 0.785f + static_cast<float>(Seed) * 0.31f;
				const double R = I % 2 == 0 ? 7.0 : 11.0;
				if (FVector2D::Distance(P, FVector2D(FMath::Cos(A) * R, FMath::Sin(A) * R)) < 1.5) { return false; }
			}
			return BSArenaShiftTest::Yard(P);
		};
		FBSArenaShift Shift = BSArenaShiftTest::Ready();
		for (int32 I = 0; I < 2; ++I)
		{
			const FBSTrapTuning* T = Shift.TuningOf(FString(BSArenaShiftTest::Bosses[(static_cast<int32>(Seed) + I) % 3]));
			const bool bLaid = Shift.Add(T->Boss, Seed, Crates, TArray<FVector2D>(), false);
			BS_TRUE("posé malgré les caisses", bLaid);
			if (!bLaid) { break; }
			BS_TRUE("presque au complet", Shift.GetSets()[I].Spots.Num() >= T->Count - 1);
			for (const FVector2D& P : Shift.GetSets()[I].Spots) { BS_TRUE("jamais dans une caisse", Crates(P)); }
		}
	}
	BS_PASS;
}

BS_TEST(FBSArenaShiftSeedTest, "BestSlayer.ArenaShift.SameSeedSameArenaAndNothingLandsOnATrap")
{
	FBSArenaShift A = BSArenaShiftTest::Ready();
	FBSArenaShift B = BSArenaShiftTest::Ready();
	FBSArenaShift C = BSArenaShiftTest::Ready();
	const FString Boss(TEXT("contremaitre"));
	const TArray<FVector2D> None;
	A.Add(Boss, 7, BSArenaShiftTest::Yard, None, false);
	B.Add(Boss, 7, BSArenaShiftTest::Yard, None, true);
	C.Add(Boss, 8, BSArenaShiftTest::Yard, None, false);
	BS_TRUE("reprise : mêmes places", FVector2D::Distance(A.GetSets()[0].Spots[0], B.GetSets()[0].Spots[0]) < 1.e-9);
	BS_TRUE("autre graine, autre arène", FVector2D::Distance(A.GetSets()[0].Spots[0], C.GetSets()[0].Spots[0]) > 0.05);
	BS_FALSE("un même boss ne le pose qu'une fois", A.Add(Boss, 7, BSArenaShiftTest::Yard, None, false));
	BS_TRUE("reprise : déjà en place", B.IsFormed(B.GetSets()[0]) && !B.IsForming());
	BS_TRUE("rien n'apparaît sur un piège", A.Covers(A.GetSets()[0].Spots[0]));
	BS_FALSE("le centre reste libre", A.Covers(FVector2D(0.0, 0.0)));
	const FVector2D Taken = A.GetSets()[0].Spots[1];
	TArray<FVector2D> Busy;
	Busy.Add(Taken);
	FBSArenaShift D = BSArenaShiftTest::Ready();
	BS_TRUE("posé ailleurs", D.Add(Boss, 7, BSArenaShiftTest::Yard, Busy, false));
	for (const FVector2D& P : D.GetSets()[0].Spots) { BS_TRUE("à l'écart d'un événement en cours", FVector2D::Distance(P, Taken) > 4.0); }
	FBSArenaShift E = BSArenaShiftTest::Ready();
	BS_FALSE("arène bouchée : rien, sans planter", E.Add(Boss, 7, [](const FVector2D&) { return false; }, None, false));
	BS_PASS;
}

BS_TEST(FBSArenaShiftSleepTest, "BestSlayer.ArenaShift.TrapsSleepUntilFormedAndBetweenWaves")
{
	for (const TCHAR* Boss : BSArenaShiftTest::Bosses)
	{
		FBSArenaShift Shift = BSArenaShiftTest::Ready();
		Shift.Add(FString(Boss), 3, BSArenaShiftTest::Yard, TArray<FVector2D>(), false);
		BS_TRUE("en train de sortir", Shift.IsForming());
		Shift.SetAwake(true);
		BS_EQ("aucun coup pendant la transformation", BSArenaShiftTest::Run(Shift, Shift.FormS - 0.05).Num(), 0);
		BSArenaShiftTest::Run(Shift, 0.2);
		BS_FALSE("sorti", Shift.IsForming());
		Shift.SetAwake(false);
		BS_EQ("aucun coup entre les vagues", BSArenaShiftTest::Run(Shift, 30.0).Num(), 0);
		BS_TRUE("au repos", Shift.BeatOf(Shift.GetSets()[0], 0).Phase == EBSTrapPhase::Rest);
		Shift.SetAwake(true);
		const FBSTrapTuning* T = Shift.TuningOf(FString(Boss));
		BS_EQ("au réveil, l'annonce passe avant le premier coup", BSArenaShiftTest::Run(Shift, T->RestS + T->WarnS - 0.05).Num(), 0);
		BS_TRUE("puis il frappe", BSArenaShiftTest::Run(Shift, 0.2).Num() > 0);
	}
	BS_PASS;
}

BS_TEST(FBSArenaShiftHammerTest, "BestSlayer.ArenaShift.HammersFallOneByOneAndTurnAQuarter")
{
	FBSArenaShift Shift = BSArenaShiftTest::Ready();
	Shift.Add(FString(TEXT("contremaitre")), 5, BSArenaShiftTest::Yard, TArray<FVector2D>(), true);
	const FBSTrapTuning T = *Shift.TuningOf(EBSArenaTrap::Hammers);
	const FBSTrapSet Set = Shift.GetSets()[0];
	Shift.SetAwake(true);
	int32 Falls = 0;
	double Last = -10.0;
	for (int32 I = 0; I < 60 * 40; ++I)
	{
		TArray<FBSTrapStrike> Now;
		const FBSTrapBeat Before = Shift.BeatOf(Set, 0);
		Shift.Step(BSArenaShiftTest::StepS, Now);
		for (const FBSTrapStrike& S : Now)
		{
			++Falls;
			BS_TRUE("jamais deux à la fois", Shift.GetClock() - Last > 0.8);
			Last = Shift.GetClock();
			BS_NEAR("au bout du bras", FVector2D::Distance(S.From, Set.Spots[S.Unit]), T.ArmM, 1.e-6);
			// Le bras montré est celui qui tombe
			const double Aim = Shift.AimOf(Set, S.Unit);
			BS_NEAR("là où il pointe", FVector2D::Distance(S.From, Set.Spots[S.Unit] + FVector2D(FMath::Cos(static_cast<float>(Aim)), FMath::Sin(static_cast<float>(Aim))) * T.ArmM), 0.0, 0.01);
			if (S.Unit == 0) { BS_TRUE("juste après son annonce", Before.Phase == EBSTrapPhase::Warn && Before.K > 0.95f); }
		}
	}
	const int32 Due = static_cast<int32>(40.0 * Set.Spots.Num() / T.PeriodS());
	BS_TRUE("quatre coups par tour, à temps égaux", Falls >= Due - 4 && Falls <= Due + 1);
	const FBSTrapStrike One = Shift.StrikeOf(Set, 0, 0), Two = Shift.StrikeOf(Set, 0, 1), Five = Shift.StrikeOf(Set, 0, 4);
	BS_NEAR("un quart de tour plus loin", FVector2D::Distance(One.From, Two.From), T.ArmM * 1.41421, 0.01);
	BS_NEAR("le tour est bouclé", FVector2D::Distance(One.From, Five.From), 0.0, 0.01);
	BS_PASS;
}

BS_TEST(FBSArenaShiftArcTest, "BestSlayer.ArenaShift.LightningRunsOneSideAtATime")
{
	FBSArenaShift Shift = BSArenaShiftTest::Ready();
	Shift.Add(FString(TEXT("astrarique")), 5, BSArenaShiftTest::Yard, TArray<FVector2D>(), true);
	const FBSTrapSet Set = Shift.GetSets()[0];
	BS_EQ("trois côtés", Shift.UnitsOf(Set), 3);
	Shift.SetAwake(true);
	int32 Sides[3] = {};
	for (int32 I = 0; I < 60 * 32; ++I)
	{
		TArray<FBSTrapStrike> Now;
		Shift.Step(BSArenaShiftTest::StepS, Now);
		int32 Up = 0;
		for (int32 Side = 0; Side < 3; ++Side)
		{
			const FBSTrapBeat Beat = Shift.BeatOf(Set, Side);
			Up += Beat.Phase == EBSTrapPhase::Live ? 1 : 0;
			for (const FBSTrapStrike& S : Now)
			{
				if (S.Unit == Side) { BS_TRUE("seul le côté allumé blesse", Beat.Phase == EBSTrapPhase::Live && Beat.Turn == S.Turn); }
			}
		}
		BS_TRUE("un côté à la fois", Up <= 1);
		for (const FBSTrapStrike& S : Now) { ++Sides[S.Unit]; }
	}
	BS_TRUE("chacun son tour", Sides[0] > 0 && Sides[1] > 0 && Sides[2] > 0);
	const FBSTrapStrike S = Shift.StrikeOf(Set, 0, 0);
	const FVector2D Middle = (S.From + S.To) * 0.5;
	BS_TRUE("touché entre les deux", S.Hits(Middle, 0.0));
	BS_FALSE("à l'abri à côté", S.Hits(Middle + (Middle - Set.Spots[2]).GetSafeNormal() * 1.2, 0.4));
	BS_PASS;
}

BS_TEST(FBSArenaShiftDamageTest, "BestSlayer.ArenaShift.PitsOverflowOneByOneAndNeverTakeMoreThanAPass")
{
	FBSArenaShift Shift = BSArenaShiftTest::Ready();
	Shift.Add(FString(TEXT("mere_crachat")), 5, BSArenaShiftTest::Yard, TArray<FVector2D>(), true);
	const FBSTrapTuning T = *Shift.TuningOf(EBSArenaTrap::Pits);
	Shift.SetAwake(true);
	// Trois tours complets : chaque fosse déborde une fois par tour, et rend exactement une part
	float Burned[3] = {};
	bool bAlone = true;
	for (int32 I = 0; I < static_cast<int32>((3.0 * T.PeriodS() + T.PeriodS() * 2.0 / 3.0) / BSArenaShiftTest::StepS); ++I)
	{
		int32 Up = 0;
		for (int32 Unit = 0; Unit < 3; ++Unit) { Up += Shift.BeatOf(Shift.GetSets()[0], Unit).Phase == EBSTrapPhase::Live ? 1 : 0; }
		bAlone = bAlone && Up <= 1;
		TArray<FBSTrapStrike> Now;
		Shift.Step(BSArenaShiftTest::StepS, Now);
		for (const FBSTrapStrike& S : Now)
		{
			BS_TRUE("elle ne mord que débordée", Shift.BeatOf(Shift.GetSets()[0], S.Unit).Phase == EBSTrapPhase::Live);
			if (S.Turn < 3) { Burned[S.Unit] += Shift.DamageOf(S, EBSTrapVictim::Foe, 200.f); }
		}
	}
	BS_TRUE("une fosse à la fois", bAlone);
	for (const float Lost : Burned) { BS_NEAR("rester tout un passage coûte la part annoncée, pas plus", Lost, 200.f * T.Foes * 3.f, 0.05); }
	FBSTrapStrike Blow;
	Blow.Kind = EBSArenaTrap::Hammers;
	const FBSTrapTuning* H = Shift.TuningOf(EBSArenaTrap::Hammers);
	BS_NEAR("héros", Shift.DamageOf(Blow, EBSTrapVictim::Hero, 150.f), 150.f * H->Heroes, 0.01);
	BS_NEAR("Élite", Shift.DamageOf(Blow, EBSTrapVictim::Elite, 1000.f), 1000.f * H->Elites, 0.01);
	BS_NEAR("boss", Shift.DamageOf(Blow, EBSTrapVictim::Boss, 30000.f), 30000.f * H->Bosses, 0.5);
	BS_PASS;
}

BS_TEST(FBSArenaShiftWireTest, "BestSlayer.ArenaShift.GuestsRebuildTheSameArena")
{
	FBSArenaShift Host = BSArenaShiftTest::Ready();
	for (const TCHAR* Boss : BSArenaShiftTest::Bosses) { Host.Add(FString(Boss), 11, BSArenaShiftTest::Yard, TArray<FVector2D>(), false); }
	Host.SetAwake(true);
	BSArenaShiftTest::Run(Host, 9.0);
	const FString Text = Host.Pack();
	BS_TRUE("tient dans un texte du réseau", Text.Len() <= 200);
	FBSArenaShift Guest = BSArenaShiftTest::Ready();
	BS_TRUE("relu", Guest.Unpack(Text));
	Guest.Follow(true, Host.GetClock());
	BS_EQ("autant de pièges", Guest.GetSets().Num(), 3);
	for (int32 A = 0; A < 3; ++A)
	{
		const FBSTrapSet& Here = Guest.GetSets()[A];
		const FBSTrapSet& There = Host.GetSets()[A];
		BS_TRUE("même genre", Here.Kind == There.Kind);
		BS_TRUE("déjà formé", Guest.IsFormed(Here));
		for (int32 I = 0; I < Here.Spots.Num(); ++I) { BS_TRUE("même place", FVector2D::Distance(Here.Spots[I], There.Spots[I]) < 1.e-6); }
		for (int32 Unit = 0; Unit < Host.UnitsOf(There); ++Unit)
		{
			const FBSTrapBeat X = Host.BeatOf(There, Unit), Y = Guest.BeatOf(Here, Unit);
			BS_TRUE("même moment du cycle", X.Phase == Y.Phase && X.Turn == Y.Turn);
			BS_NEAR("même bras", Host.AimOf(There, Unit), Guest.AimOf(Here, Unit), 1.e-4);
		}
	}
	const double Was = Guest.GetClock();
	Guest.Follow(true, Was + 0.03);
	BS_NEAR("un petit écart ne saccade pas", Guest.GetClock(), Was, 1.e-9);
	Guest.Follow(true, Was + 5.0);
	BS_NEAR("un grand se recale", Guest.GetClock(), Was + 5.0, 1.e-9);
	for (const double Drift : { 0.3, -0.3 })
	{
		// Un écart moyen se rattrape sans jamais reculer : chaque coup sonne une seule fois
		const double From = Guest.GetClock();
		FBSArenaShift Even = Guest;
		Guest.Follow(true, From + Drift);
		BS_NEAR("aucun saut", Guest.GetClock(), From, 1.e-9);
		double Before = From;
		bool bForward = true;
		TArray<FBSTrapStrike> Heard, Known;
		for (int32 I = 0; I < 60 * 20; ++I)
		{
			Guest.Step(BSArenaShiftTest::StepS, Heard);
			Even.Step(BSArenaShiftTest::StepS, Known);
			bForward = bForward && Guest.GetClock() > Before;
			Before = Guest.GetClock();
		}
		BS_TRUE("toujours en avant", bForward);
		BS_NEAR("rattrapé", Guest.GetClock(), From + 20.0 + Drift, 1.e-6);
		for (int32 A = 0; A < Heard.Num(); ++A)
		{
			for (int32 B = A + 1; B < Heard.Num(); ++B)
			{
				if (Heard[A].Kind == EBSArenaTrap::Hammers) { BS_FALSE("jamais deux fois le même coup", Heard[B].Kind == Heard[A].Kind && Heard[B].Unit == Heard[A].Unit && Heard[B].Turn == Heard[A].Turn); }
			}
		}
	}
	for (const TCHAR* Bad : { TEXT("x"), TEXT("4:0:1,1,1"), TEXT("1:0:"), TEXT("1:0:1,2"), TEXT("1:0:1,1,1|1:0:2,2,2"), TEXT("1:0:99999,0,0"), TEXT("3:0:1,1,1"), TEXT("1:0:1,1,1;") })
	{
		BS_FALSE("texte abîmé refusé", Guest.Unpack(FString(Bad)));
		BS_EQ("et rien ne bouge", Guest.GetSets().Num(), 3);
	}
	BS_TRUE("vide : aucune transformation", Guest.Unpack(FString()) && Guest.GetSets().Num() == 0);
	BS_PASS;
}

BS_TEST(FBSArenaShiftResumeTest, "BestSlayer.ArenaShift.AResumedRunKeepsPlacesAndOrder")
{
	int32 Moved = 0;
	for (uint64 Seed = 1; Seed <= 50; ++Seed)
	{
		for (int32 First = 0; First < 3; ++First)
		{
			// En jeu : un événement en cours écarte le piège, et la mort du second boss vient après
			TArray<FVector2D> Busy;
			Busy.Add(FVector2D(9.0, static_cast<double>(Seed % 7) - 3.0));
			const FString One(BSArenaShiftTest::Bosses[First]), Two(BSArenaShiftTest::Bosses[(First + 1) % 3]);
			FBSArenaShift Before = BSArenaShiftTest::Ready();
			BS_TRUE("posés", Before.Add(One, Seed, BSArenaShiftTest::Yard, Busy, false) && Before.Add(Two, Seed, BSArenaShiftTest::Yard, TArray<FVector2D>(), false));
			FBSArenaShift After = BSArenaShiftTest::Ready();
			BS_TRUE("relu", After.Restore(Before.Pack()));
			BS_TRUE("autant de pièges, déjà sortis", After.GetSets().Num() == 2 && !After.IsForming());
			for (int32 A = 0; A < 2; ++A)
			{
				BS_TRUE("dans l'ordre des morts", After.GetSets()[A].Kind == Before.GetSets()[A].Kind && After.GetSets()[A].Spots.Num() == Before.GetSets()[A].Spots.Num());
				for (int32 I = 0; I < After.GetSets()[A].Spots.Num(); ++I)
				{
					BS_TRUE("mêmes places, au dixième près", FVector2D::Distance(After.GetSets()[A].Spots[I], Before.GetSets()[A].Spots[I]) < 1.e-6);
					BS_NEAR("même sens", After.GetSets()[A].Aims[I], Before.GetSets()[A].Aims[I], 1.e-6);
				}
			}
			BS_FALSE("la reprise ne le repose pas une seconde fois", After.Add(One, Seed, BSArenaShiftTest::Yard, TArray<FVector2D>(), true));
			// Ce que faisait la reprise avant : reposer d'après la graine
			FBSArenaShift Old = BSArenaShiftTest::Ready();
			Old.Add(One, Seed, BSArenaShiftTest::Yard, TArray<FVector2D>(), true);
			Moved += After.Pack().StartsWith(Old.Pack()) ? 0 : 1;
		}
	}
	BS_TRUE("sans la liste, des places changeaient", Moved > 0);
	FBSArenaShift Shift = BSArenaShiftTest::Ready();
	Shift.Add(FString(BSArenaShiftTest::Bosses[0]), 4, BSArenaShiftTest::Yard, TArray<FVector2D>(), true);
	const FString Kept = Shift.Pack();
	for (const TCHAR* Bad : { TEXT(""), TEXT("x"), TEXT("1:0:"), TEXT("9:28:1,1,1") })
	{
		BS_FALSE("sauvegarde ancienne ou abîmée : rien n'est imposé", Shift.Restore(FString(Bad)));
		BS_TRUE("et rien ne bouge", Shift.Pack() == Kept);
	}
	BS_PASS;
}

BS_TEST(FBSArenaShiftRoomTest, "BestSlayer.ArenaShift.BossesAndPlacesKeepClear")
{
	const auto Shut = [](const FVector2D&) { return true; };
	for (uint64 Seed = 1; Seed <= 20; ++Seed)
	{
		FBSArenaShift Shift = BSArenaShiftTest::Ready();
		for (const TCHAR* Boss : BSArenaShiftTest::Bosses) { Shift.Add(FString(Boss), Seed, Shut, TArray<FVector2D>(), true); }
		// Bonds des boss : trois points fixes à 12 m, plus une grille
		for (int32 I = 0; I < 400; ++I)
		{
			const FVector2D Asked((I % 20) * 1.7 - 16.0, (I / 20) * 1.7 - 16.0);
			const FVector2D Free = Shift.Clear(Asked, 1.5);
			for (const FBSTrapSet& Set : Shift.GetSets())
			{
				if (Set.Kind == EBSArenaTrap::Pits) { continue; }
				for (const FVector2D& Spot : Set.Spots) { BS_TRUE("le boss tient à côté", FVector2D::Distance(Free, Spot) >= Shift.TuningOf(Set.Kind)->FootM + 1.5 - 1.e-3); }
			}
			BS_TRUE("sans partir loin", FVector2D::Distance(Free, Asked) < 7.0);
		}
		// Tout ce qu'un piège frappera un jour est connu d'avance
		for (const FBSTrapSet& Set : Shift.GetSets())
		{
			for (int32 Unit = 0; Unit < Shift.UnitsOf(Set); ++Unit)
			{
				for (int32 Turn = 0; Turn < 4; ++Turn)
				{
					const FBSTrapStrike S = Shift.StrikeOf(Set, Unit, Turn);
					BS_TRUE("zone frappée annoncée", Shift.Reaches(S.From, 0.0) && Shift.Reaches((S.From + S.To) * 0.5, 0.0));
				}
			}
		}
		BS_FALSE("le bord reste calme", Shift.Reaches(FVector2D(27.0, 27.0), 1.5));
	}
	// Un événement en cours : aucun marteau ne peut l'atteindre
	TArray<FVector2D> Busy;
	Busy.Add(FVector2D(10.0, 0.0));
	FBSArenaShift Shift = BSArenaShiftTest::Ready();
	BS_TRUE("posé à l'écart", Shift.Add(FString(TEXT("contremaitre")), 3, Shut, Busy, false));
	BS_FALSE("hors de portée", Shift.Reaches(Busy[0], 1.0));
	BS_TRUE("sans piège, rien ne bouge", FVector2D::Distance(BSArenaShiftTest::Ready().Clear(FVector2D(3.0, 4.0), 1.5), FVector2D(3.0, 4.0)) < 1.e-9);
	BS_PASS;
}

BS_TEST(FBSArenaShiftMarkTest, "BestSlayer.ArenaShift.ShownIsWhatHurts")
{
	constexpr double Body = 0.4; // corps d'un héros
	const auto Free = [](const FVector2D&) { return true; };
	FBSArenaShift Shift = BSArenaShiftTest::Ready();
	for (const TCHAR* Boss : BSArenaShiftTest::Bosses) { Shift.Add(FString(Boss), 5, Free, TArray<FVector2D>(), true); }
	for (const FBSTrapSet& Set : Shift.GetSets())
	{
		for (int32 Unit = 0; Unit < Shift.UnitsOf(Set); ++Unit)
		{
			const FBSTrapStrike S = Shift.StrikeOf(Set, Unit, 1);
			const FBSTrapMark M = FBSTrapMark::Of(S, Body);
			BS_EQ("la foudre est un couloir, le reste un disque", M.bLane, Set.Kind == EBSArenaTrap::Pylons);
			int32 Struck = 0;
			for (double X = -M.AlongM - 1.0; X <= M.AlongM + 1.0; X += 0.13)
			{
				for (double Y = -M.AlongM - 1.0; Y <= M.AlongM + 1.0; Y += 0.13)
				{
					const FVector2D At(M.Middle.X + X, M.Middle.Y + Y);
					// Couloir aux bouts ronds, comme FBSGroundShape::Lane
					const double Core = M.AlongM - M.AcrossM;
					const double T = FMath::Clamp(X * M.Dir.X + Y * M.Dir.Y, -Core, Core);
					const double Edge = FVector2D::Distance(At, M.Middle + M.Dir * T) - M.AcrossM;
					if (FMath::Abs(Edge) < 1.e-6) { continue; }
					BS_EQ("montré si et seulement si le corps y est touché", Edge < 0.0, S.Hits(At, Body));
					Struck += Edge < 0.0 ? 1 : 0;
				}
			}
			BS_TRUE("zone parcourue", Struck > 100);
		}
	}
	BS_PASS;
}

BS_TEST(FBSArenaShiftLookTest, "BestSlayer.ArenaShift.LookIsOptional")
{
	const FBSTrapLook Look = BSArenaShiftTest::Ready().GetLook();
	BS_TRUE("une pierre à eux", Look.Mark.Len() == 7);
	BS_TRUE("au repos, visible mais discret", Look.RestShare > 0.2f && Look.RestShare < 0.7f);
	BS_TRUE("la foudre s'entend tant qu'elle blesse", Look.CrackleS > 0.f && Look.CrackleS < 0.7f);
	FBSArenaShift There;
	TArray<FString> Errors;
	There.Load(BSArenaShiftTest::Json(), Errors, FString(TEXT("radome")));
	BS_TRUE("au Radôme, le sol noie le repère : plus fort", There.GetLook().RestShare > Look.RestShare && There.GetLook().Mark == Look.Mark);
	const FBSTrapLook Bare;
	BS_TRUE("sans la section : rien au repos, couleurs des attaques", Bare.Mark.IsEmpty() && Bare.RestShare <= 0.f && Bare.HammerShake <= 0.f);
	BS_PASS;
}

#endif
