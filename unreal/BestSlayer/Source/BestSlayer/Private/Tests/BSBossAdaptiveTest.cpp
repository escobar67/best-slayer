// Boss adaptatifs (GDD design/gdd/boss-adaptatifs.md) : mêmes cas que tests/unit/*/boss_adaptive_test.gd, avec les
// réglages et les contres lus dans le vrai bosses.json, puis l'effet sur le tirage du Contremaître.
// Unreal : Automation RunTests BestSlayer.Bosses.Adaptive ; cloud : bash unreal/tools/cloud-tests/run.sh boss_adaptatif

#include "BSTestMacros.h"

#if defined(BS_CLOUD_TESTS) || WITH_DEV_AUTOMATION_TESTS

#include "BSBossTestData.h"
#include "BSMatchTestData.h"
#include "Bosses/BSBossAdaptive.h"
#include "Bosses/BSBossLogic.h"

namespace BSBossAdaptiveTest
{
	const FVector2D ToLeft(-1.0, 0.0);
	const FVector2D ToRight(1.0, 0.0);
	const FVector2D ToBack(0.0, 1.0);
	const FVector2D ToFront(0.0, -1.0);

	FBSFlatJson Bosses()
	{
		FBSFlatJson Json;
		BSMatchTestData::Load(TEXT("bosses.json"), Json);
		return Json;
	}

	void Dodge(FBSBossAdaptive& Model, int32 Slot, const FVector2D& Move, int32 Times)
	{
		for (int32 i = 0; i < Times; ++i) { Model.RecordDodge(Slot, Move); }
	}

	FBSBossHabit HabitOf(EBSDodgeHabit Habit, double Force)
	{
		FBSBossHabit H;
		H.Habit = Habit;
		H.Force = Force;
		return H;
	}

	/** Nombre de fois où le Contremaître tire Wanted, à 5 m, toutes attaques prêtes, sur Rolls tirages. */
	int32 CountPicks(const FBSBossData& Boss, const FBSBossCommonData& Common, FName Wanted, int32 Rolls, const TArray<FBSBossHabit>& Habits, const FBSBossCounters& Counters)
	{
		int32 Count = 0;
		for (int32 Seed = 0; Seed < Rolls; ++Seed)
		{
			FBSBossAttackSelector Selector(Boss.Attacks, Common.RepeatWeightMult, Common.MaxRepeats);
			FRandomStream Rng(Seed * 7919 + 13);
			const FName Picked = Selector.Choose(Rng, 1, 5.f, [](FName) { return true; },
				[&Habits, &Counters](FName Id) { return static_cast<float>(FBSBossAdaptive::WeightMult(Habits, Counters, Id)); });
			Count += Picked == Wanted ? 1 : 0;
		}
		return Count;
	}
}

BS_TEST(FBSBossAdaptiveDataTest, "BestSlayer.Bosses.Adaptive.ReadsRealData")
{
	const FBSFlatJson Json = BSBossAdaptiveTest::Bosses();
	const FBSBossAdaptiveConfig C = FBSBossAdaptiveConfig::Load(Json);
	BS_TRUE("adaptation allumée", C.bEnabled);
	BS_NEAR("minimum d'esquives", C.MinObservations, 12.0, 1e-4);
	BS_NEAR("seuil", C.Threshold, 0.55, 1e-4);
	BS_NEAR("force max", C.ForceMax, 1.0, 1e-4);
	BS_NEAR("oubli", C.DecayPeriodS, 180.0, 1e-4);
	const FBSBossCounters K = FBSBossCounters::Load(Json, TEXT("contremaitre"));
	BS_TRUE("contres présents", K.HasAny());
	BS_TRUE("gauche", K.Of(EBSDodgeHabit::Left) == FName(TEXT("chain")));
	BS_TRUE("droite", K.Of(EBSDodgeHabit::Right) == FName(TEXT("chain")));
	BS_TRUE("arrière", K.Of(EBSDodgeHabit::Back) == FName(TEXT("hook")));
	BS_TRUE("avant", K.Of(EBSDodgeHabit::Forward) == FName(TEXT("pilon")));
	BS_FALSE("boss inconnu : aucun contre", FBSBossCounters::Load(Json, TEXT("inconnu")).HasAny());
	for (const EBSDodgeHabit Habit : {EBSDodgeHabit::Left, EBSDodgeHabit::Right, EBSDodgeHabit::Back, EBSDodgeHabit::Forward})
	{
		BS_FALSE("une réplique par habitude", Json.TextOr(FString(TEXT("adaptive.lines.")) + FBSBossAdaptive::HabitKey(Habit), FString()).IsEmpty());
	}
	BS_PASS;
}

BS_TEST(FBSBossAdaptiveClassifyTest, "BestSlayer.Bosses.Adaptive.Classify")
{
	using namespace BSBossAdaptiveTest;
	BS_TRUE("gauche", FBSBossAdaptive::Classify(ToLeft, 0.3) == EBSDodgeHabit::Left);
	BS_TRUE("droite", FBSBossAdaptive::Classify(ToRight, 0.3) == EBSDodgeHabit::Right);
	BS_TRUE("arrière", FBSBossAdaptive::Classify(ToBack, 0.3) == EBSDodgeHabit::Back);
	BS_TRUE("avant", FBSBossAdaptive::Classify(ToFront, 0.3) == EBSDodgeHabit::Forward);
	BS_TRUE("diagonale : l'axe dominant", FBSBossAdaptive::Classify(FVector2D(-0.8, 0.5), 0.3) == EBSDodgeHabit::Left);
	// Caméra tournée : la même touche donne la même habitude. Unreal : X devant, Y à droite, lacet vers la droite
	for (const double Yaw : {0.0, 37.0, 90.0, 180.0, -120.0})
	{
		const double R = FMath::DegreesToRadians(Yaw);
		const FVector Ahead(FMath::Cos(R), FMath::Sin(R), 0.0);
		const FVector Aside(-FMath::Sin(R), FMath::Cos(R), 0.0);
		const float Look = static_cast<float>(Yaw);
		BS_TRUE("touche avant", FBSBossAdaptive::Classify(FBSBossAdaptive::CameraMove(Ahead, Look), 0.3) == EBSDodgeHabit::Forward);
		BS_TRUE("touche arrière", FBSBossAdaptive::Classify(FBSBossAdaptive::CameraMove(Ahead * -1.0, Look), 0.3) == EBSDodgeHabit::Back);
		BS_TRUE("touche droite", FBSBossAdaptive::Classify(FBSBossAdaptive::CameraMove(Aside, Look), 0.3) == EBSDodgeHabit::Right);
		BS_TRUE("touche gauche", FBSBossAdaptive::Classify(FBSBossAdaptive::CameraMove(Aside * -1.0, Look), 0.3) == EBSDodgeHabit::Left);
	}
	FBSBossAdaptive Model(FBSBossAdaptiveConfig::Load(Bosses()));
	BS_TRUE("sans direction tenue", Model.RecordDodge(1, FVector2D(0.1, 0.0)) == EBSDodgeHabit::None);
	BS_NEAR("rien compté", Model.Total(1), 0.0, 1e-9);
	BS_PASS;
}

BS_TEST(FBSBossAdaptiveProfileTest, "BestSlayer.Bosses.Adaptive.Profile")
{
	using namespace BSBossAdaptiveTest;
	const FBSFlatJson Json = Bosses();
	const FBSBossAdaptiveConfig C = FBSBossAdaptiveConfig::Load(Json);
	const FBSBossCounters K = FBSBossCounters::Load(Json, TEXT("contremaitre"));
	FBSBossAdaptive Model(C);
	// Joueur 1 : 11 sur 15 à gauche (CA-01) ; 2 : trop peu ; 3 : partagé ; 4 : toujours en arrière
	Dodge(Model, 1, ToLeft, 11);
	Dodge(Model, 1, ToRight, 2);
	Dodge(Model, 1, ToBack, 2);
	Dodge(Model, 2, ToLeft, 6);
	Dodge(Model, 3, ToLeft, 10);
	Dodge(Model, 3, ToRight, 10);
	Dodge(Model, 4, ToBack, 20);
	const TArray<FBSBossHabit> Habits = Model.Profile(1);
	BS_EQ("une habitude", Habits.Num(), 1);
	BS_NEAR("contre de la gauche", FBSBossAdaptive::WeightMult(Habits, K, TEXT("chain")), 1.0 + (11.0 / 15.0 - 0.55) / 0.45, 1e-3);
	BS_NEAR("autre attaque inchangée", FBSBossAdaptive::WeightMult(Habits, K, TEXT("hook")), 1.0, 1e-9);
	BS_EQ("6 esquives : rien", Model.Profile(2).Num(), 0);
	BS_EQ("50/50 : rien", Model.Profile(3).Num(), 0);
	BS_NEAR("un seul côté : x2 au plus", FBSBossAdaptive::WeightMult(Model.Profile(4), K, TEXT("hook")), 2.0, 1e-4);

	// Seuil abaissé : deux habitudes, la seconde à 60 % de sa force
	FBSBossAdaptiveConfig Low = C;
	Low.Threshold = 0.3;
	FBSBossAdaptive Two(Low);
	Dodge(Two, 1, ToLeft, 12);
	Dodge(Two, 1, ToBack, 8);
	const TArray<FBSBossHabit> Pair = Two.Profile(1);
	BS_EQ("deux habitudes", Pair.Num(), 2);
	if (Pair.Num() == 2)
	{
		BS_TRUE("la plus marquée d'abord", Pair[0].Habit == EBSDodgeHabit::Left);
		BS_NEAR("première force", Pair[0].Force, 0.3 / 0.7, 1e-3);
		BS_NEAR("seconde force", Pair[1].Force, 0.1 / 0.7 * 0.6, 1e-3);
	}
	// Même attaque contre les deux : la plus forte, pas le produit
	const TArray<FBSBossHabit> Sides = {HabitOf(EBSDodgeHabit::Left, 0.5), HabitOf(EBSDodgeHabit::Right, 0.2)};
	BS_NEAR("la plus forte compte", FBSBossAdaptive::WeightMult(Sides, K, TEXT("chain")), 1.5, 1e-9);

	FBSBossAdaptiveConfig Off = C;
	Off.bEnabled = false;
	FBSBossAdaptive Closed(Off);
	Dodge(Closed, 1, ToLeft, 30);
	BS_EQ("adaptation coupée", Closed.Profile(1).Num(), 0);
	BS_PASS;
}

BS_TEST(FBSBossAdaptiveMemoryTest, "BestSlayer.Bosses.Adaptive.ForgetsAndSpeaksOnce")
{
	using namespace BSBossAdaptiveTest;
	FBSBossAdaptive Model(FBSBossAdaptiveConfig::Load(Bosses()));
	Dodge(Model, 1, ToLeft, 16);
	Model.Advance(179.0);
	BS_NEAR("avant l'échéance", Model.Total(1), 16.0, 1e-9);
	BS_EQ("habitude tenue", Model.Profile(1).Num(), 1);
	Model.Advance(1.0);
	BS_NEAR("moitié oubliée", Model.Total(1), 8.0, 1e-9);
	BS_EQ("retombée sous le minimum", Model.Profile(1).Num(), 0);
	BS_TRUE("annoncée", Model.TakeAnnouncement(1, EBSDodgeHabit::Left));
	BS_FALSE("une seule fois", Model.TakeAnnouncement(1, EBSDodgeHabit::Left));
	BS_TRUE("chaque joueur la sienne", Model.TakeAnnouncement(2, EBSDodgeHabit::Left));
	BS_PASS;
}

BS_TEST(FBSBossAdaptiveSuspendTest, "BestSlayer.Bosses.Adaptive.SurvivesSuspend")
{
	using namespace BSBossAdaptiveTest;
	FBSBossAdaptive Before(FBSBossAdaptiveConfig::Load(Bosses()));
	Dodge(Before, 1, ToLeft, 16);
	Before.Advance(179.0);
	Before.TakeAnnouncement(1, EBSDodgeHabit::Left);
	FBSBossAdaptive After(FBSBossAdaptiveConfig::Load(Bosses()));
	After.Restore(Before.MakeSave());
	BS_NEAR("esquives gardées", After.Total(1), 16.0, 1e-9);
	BS_FALSE("déjà annoncée", After.TakeAnnouncement(1, EBSDodgeHabit::Left));
	After.Advance(1.0);
	BS_NEAR("l'oubli reprend où il en était", After.Total(1), 8.0, 1e-9);
	BS_PASS;
}

BS_TEST(FBSBossAdaptiveDrawTest, "BestSlayer.Bosses.Adaptive.CounterComesOutMoreOften")
{
	using namespace BSBossAdaptiveTest;
	FBSBossData Boss;
	BS_TRUE("contremaitre lu", BSBossTestData::Boss(TEXT("contremaitre"), Boss));
	const FBSBossCommonData Common = BSBossTestData::Common();
	const FBSBossCounters K = FBSBossCounters::Load(Bosses(), TEXT("contremaitre"));
	const FName Counter = K.Of(EBSDodgeHabit::Left);
	constexpr int32 Rolls = 4000;
	const int32 Plain = CountPicks(Boss, Common, Counter, Rolls, {}, K);
	const int32 Known = CountPicks(Boss, Common, Counter, Rolls, {HabitOf(EBSDodgeHabit::Left, 1.0)}, K);
	BS_TRUE("le contre sort aussi sans habitude", Plain > 0);
	// Poids doublé : part p devient 2p / (1 + p)
	const double P = static_cast<double>(Plain) / Rolls;
	BS_NEAR("part attendue", static_cast<double>(Known) / Rolls, 2.0 * P / (1.0 + P), 0.03);
	BS_PASS;
}

#endif
