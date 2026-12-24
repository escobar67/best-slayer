// Choix de cible par menace et séparation entre ennemis (target_selector.gd, separation.gd), sur enemies.json.
// Cloud (logique pure, sans Unreal) : bash unreal/tools/cloud-tests/run.sh ennemis

#include "BSTestMacros.h"

#if defined(BS_CLOUD_TESTS) || WITH_DEV_AUTOMATION_TESTS

#include "BSEnemyTestData.h"
#include "Enemies/BSSeparation.h"
#include "Enemies/BSTargetSelector.h"

namespace BSTargetingTestDetail
{
	FBSTargetingData Rules()
	{
		FBSTargetingData T;
		T.ThreatBonus = BSEnemyTestData::Root(TEXT("targeting.threat_bonus"), -1.f);
		T.ThreatWindow = BSEnemyTestData::Root(TEXT("targeting.threat_window"), -1.f);
		T.SwitchMargin = BSEnemyTestData::Root(TEXT("targeting.switch_margin"), -1.f);
		T.SwitchCooldown = BSEnemyTestData::Root(TEXT("targeting.switch_cooldown"), -1.f);
		T.GuardThreatBonus = BSEnemyTestData::Root(TEXT("targeting.guard_threat_bonus"), -1.f);
		T.GuardRadius = BSEnemyTestData::Root(TEXT("targeting.guard_radius"), -1.f);
		return T;
	}

	/** Deux héros, aux distances données ; le second peut tenir sa garde. */
	TArray<FBSTargetCandidate> Duo(double First, double Second, bool bGuard = false)
	{
		TArray<FBSTargetCandidate> Out;
		FBSTargetCandidate A;
		A.Key = 10;
		A.Slot = 0;
		A.DistanceM = First;
		Out.Add(A);
		FBSTargetCandidate B;
		B.Key = 20;
		B.Slot = 1;
		B.DistanceM = Second;
		B.bGuarding = bGuard;
		Out.Add(B);
		return Out;
	}
}

BS_TEST(FBSTargetSelectorThreatTest, "BestSlayer.Enemies.Targeting.ThreatAndHysteresis")
{
	using namespace BSTargetingTestDetail;
	FBSTargetSelector S;
	S.Cfg = Rules();
	BS_NEAR("enemies.json > ai > targeting", S.Cfg.ThreatBonus, 6.0f, 1e-6);
	BS_EQ("le plus proche", static_cast<int32>(S.Pick(Duo(5.0, 6.0), 0.0)), 10);
	BS_EQ("1 m de mieux ne suffit pas", static_cast<int32>(S.Pick(Duo(5.0, 4.0), 5.0)), 10);
	BS_EQ("3 m de mieux, si", static_cast<int32>(S.Pick(Duo(5.0, 2.0), 5.0)), 20);
	BS_EQ("pas deux changements en 2 s", static_cast<int32>(S.Pick(Duo(2.0, 8.0), 6.0)), 20);
	BS_EQ("ensuite, oui", static_cast<int32>(S.Pick(Duo(2.0, 8.0), 7.1)), 10);
	// Celui qui frappe de loin attire le monstre
	S.RecordHit(20, 10.0, 30.0);
	BS_EQ("il se retourne vers qui le frappe", static_cast<int32>(S.Pick(Duo(5.0, 8.0), 10.0)), 20);
	BS_EQ("puis oublie", static_cast<int32>(S.Pick(Duo(5.0, 8.0), 14.0)), 10);
	TArray<FBSTargetCandidate> Alone = Duo(5.0, 30.0);
	Alone.RemoveAt(0);
	BS_EQ("cible perdue : tout de suite", static_cast<int32>(S.Pick(Alone, 14.1)), 20);
	BS_EQ("plus personne", static_cast<int32>(S.Pick(TArray<FBSTargetCandidate>(), 14.2)), -1);
	FBSTargetSelector Fresh;
	Fresh.Cfg = Rules();
	BS_EQ("à égalité, le premier de l'équipe", static_cast<int32>(Fresh.Pick(Duo(4.0, 4.0), 0.0)), 10);
	BS_PASS;
}

BS_TEST(FBSTargetSelectorGuardTest, "BestSlayer.Enemies.Targeting.GuardTaunts")
{
	using namespace BSTargetingTestDetail;
	FBSTargetSelector S;
	S.Cfg = Rules();
	BS_EQ("au contact du premier", static_cast<int32>(S.Pick(Duo(1.0, 7.0), 0.0)), 10);
	BS_EQ("la garde provoque sans attendre", static_cast<int32>(S.Pick(Duo(1.0, 7.0, true), 0.1)), 20);
	BS_EQ("hors de portée, non", static_cast<int32>(S.Pick(Duo(1.0, 9.0, true), 5.0)), 10);
	BS_PASS;
}

BS_TEST(FBSTargetSelectorDamageTest, "BestSlayer.Enemies.Targeting.BossHatesWhoHurtsMost")
{
	using namespace BSTargetingTestDetail;
	FBSTargetSelector S;
	S.Cfg = Rules();
	S.Cfg.DamageThreatBonus = 6.f;
	S.Cfg.DamageHalfLife = 4.f;
	S.RecordHit(10, 0.0, 20.0);
	S.RecordHit(20, 0.0, 100.0);
	BS_NEAR("moitié moins après 4 s", S.DamageThreat(20, 4.0), 50.0, 1e-6);
	BS_NEAR("la menace restante s'ajoute au coup suivant", (S.RecordHit(20, 4.0, 10.0), S.DamageThreat(20, 4.0)), 60.0, 1e-6);
	BS_EQ("4 m plus loin, mais il a tout fait", static_cast<int32>(S.Pick(Duo(3.0, 7.0), 4.0)), 20);
	BS_PASS;
}

BS_TEST(FBSSeparationTest, "BestSlayer.Enemies.Separation.QueueInsteadOfPushing")
{
	const double Apart = BSEnemyTestData::Root(TEXT("separation_distance"), 0.f) * 100.0;
	const double Look = BSEnemyTestData::Root(TEXT("separation_lookahead"), 0.f);
	const double Gain = BSEnemyTestData::Root(TEXT("separation_gain"), 0.f);
	const FVector Here(0, 0, 0);
	FBSSeparation S;
	TArray<FVector> Near;
	Near.Add(FVector(Apart * 1.1, 0, 0));
	S.Sense(Here, Near, Apart, Look);
	const FVector Queue = S.Apply(FVector(300, 200, 0), Gain);
	BS_NEAR("n'avance plus vers le voisin", Queue.X, 0.0, 1e-6);
	BS_NEAR("glisse de côté", Queue.Y, 200.0, 1e-6);
	BS_NEAR("s'en éloigne librement", S.Apply(FVector(-300, 0, 0), Gain).X, -300.0, 1e-6);
	Near.Reset();
	Near.Add(FVector(Apart - 20.0, 0, 50));
	S.Sense(Here, Near, Apart, Look);
	BS_NEAR("trop serrés : 20 cm × gain", S.Apply(FVector(0, 0, 0), Gain).X, -20.0 * Gain, 1e-6);
	Near.Reset();
	Near.Add(FVector(Apart * Look + 1.0, 0, 0));
	S.Sense(Here, Near, Apart, Look);
	BS_NEAR("trop loin : rien", S.Apply(FVector(300, 0, 0), Gain).X, 300.0, 1e-6);
	Near.Reset();
	Near.Add(Here);
	S.Sense(Here, Near, Apart, Look);
	BS_NEAR("confondus : écartés quand même", S.Apply(FVector(0, 0, 0), Gain).Size(), Apart * Gain, 1e-3);
	BS_PASS;
}

#endif
