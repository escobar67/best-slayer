// Logique pure des boss : mêmes résultats que boss_rules.gd, boss_phases.gd, boss_attack_selector.gd, boss_stagger.gd.

#include "Bosses/BSBossLogic.h"
#include "Data/BSGameDataLoader.h"
#include "Data/BSGameDataSubsystem.h"
#include "Dom/JsonObject.h"
#include "Misc/AutomationTest.h"

#if WITH_DEV_AUTOMATION_TESTS

namespace BSBossTest
{
	constexpr EAutomationTestFlags Flags = EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter;

	FBSBossAttackData Attack(const TCHAR* Id, float Weight, float MinRange = 0.f, float MaxRange = -1.f, int32 MinPhase = 1, float Cooldown = 0.f)
	{
		FBSBossAttackData A;
		A.Id = Id;
		A.Weight = Weight;
		A.MinRange = MinRange;
		A.MaxRange = MaxRange;
		A.MinPhase = MinPhase;
		A.Cooldown = Cooldown;
		return A;
	}
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FBSBossRulesTest, "BestSlayer.Bosses.Rules", BSBossTest::Flags)
bool FBSBossRulesTest::RunTest(const FString& Parameters)
{
	TestEqual(TEXT("0,55 s = 33 ticks"), BSBossRules::ToTicks(0.55f), 33);
	TestEqual(TEXT("Plancher du télégraphe de boss (0,5 s)"), BSBossRules::TelegraphTicks(0.2f, 0.5f), 30);
	TestEqual(TEXT("Récupération phase 1"), BSBossRules::RecoverTicks(1.f, 1, 0.8f), 60);
	TestEqual(TEXT("Récupération phase 2 (× 0,8)"), BSBossRules::RecoverTicks(1.f, 2, 0.8f), 48);
	TestTrue(TEXT("Onde : héros au sol dans la bande"), BSBossRules::RingHits(7.2f, 7.f, 0.5f, 0.f, 0.6f));
	TestFalse(TEXT("Onde : héros qui saute"), BSBossRules::RingHits(7.2f, 7.f, 0.5f, 0.8f, 0.6f));
	TestFalse(TEXT("Onde : hors bande"), BSBossRules::RingHits(8.f, 7.f, 0.5f, 0.f, 0.6f));
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FBSBossPhasesTest, "BestSlayer.Bosses.Phases", BSBossTest::Flags)
bool FBSBossPhasesTest::RunTest(const FString& Parameters)
{
	FBSBossPhases P({0.5f});
	TestEqual(TEXT("2 phases"), P.PhaseCount(), 2);
	// 6000 PV, seuil à 3000 : un coup de 500 à 3200 PV ne retire que 200 (pas de saut de phase).
	TestEqual(TEXT("Coup plafonné au seuil"), P.ClampDamage(3200.f, 6000.f, 500.f), 200.f);
	TestTrue(TEXT("Seuil atteint"), P.Reached(3000.f, 6000.f));
	// Seuil atteint pendant l'Étourdi : différé ; en attendant, dégâts jusqu'à 1 PV (dernière phase non jouée).
	P.bPending = true;
	TestEqual(TEXT("En attente : jamais mort avant la phase 2"), P.ClampDamage(3000.f, 6000.f, 5000.f), 2999.f);
	TestEqual(TEXT("Phase 2"), P.Advance(), 2);
	TestFalse(TEXT("Plus d'attente"), P.bPending);
	TestEqual(TEXT("Dernière phase : dégâts entiers"), P.ClampDamage(100.f, 6000.f, 500.f), 500.f);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FBSBossSelectorTest, "BestSlayer.Bosses.AttackSelector", BSBossTest::Flags)
bool FBSBossSelectorTest::RunTest(const FString& Parameters)
{
	TMap<FName, FBSBossAttackData> Attacks;
	Attacks.Add(TEXT("pilon"), BSBossTest::Attack(TEXT("pilon"), 3.f, 0.f, 11.f));
	Attacks.Add(TEXT("hook"), BSBossTest::Attack(TEXT("hook"), 3.f, 5.f, 15.f));
	Attacks.Add(TEXT("leap"), BSBossTest::Attack(TEXT("leap"), 2.f, 5.f, 26.f, 2, 7.f));
	FBSBossAttackSelector Sel(Attacks, 0.5f, 2);

	TestTrue(TEXT("Près (3 m), phase 1 : pilon seul"), Sel.ReadyAttacks(1, 3.f) == TArray<FName>{FName(TEXT("pilon"))});
	TestTrue(TEXT("8 m, phase 1 : hook et pilon (triés)"), Sel.ReadyAttacks(1, 8.f) == TArray<FName>{FName(TEXT("hook")), FName(TEXT("pilon"))});
	TestTrue(TEXT("12 m, phase 2 : hook et leap (pilon hors portée)"), Sel.ReadyAttacks(2, 12.f) == TArray<FName>{FName(TEXT("hook")), FName(TEXT("leap"))});

	// Pas 3 fois de suite la même attaque ; poids × 0,5 juste après.
	Sel.Record(TEXT("pilon"));
	TestEqual(TEXT("Poids réduit après usage"), Sel.WeightOf(TEXT("pilon")), 1.5f);
	Sel.Record(TEXT("pilon"));
	TestEqual(TEXT("Plus de pilon après 2 de suite"), Sel.ReadyAttacks(1, 3.f).Num(), 0);
	FRandomStream Rng(7);
	TestTrue(TEXT("Rien de prêt : NAME_None"), Sel.Choose(Rng, 1, 3.f).IsNone());

	// Recharge de leap : 7 s = 420 ticks.
	Sel.Record(TEXT("leap"));
	TestEqual(TEXT("Recharge en ticks"), Sel.GetCooldownTicks(TEXT("leap")), 420);
	for (int32 i = 0; i < 420; ++i)
	{
		Sel.Tick();
	}
	TestEqual(TEXT("Recharge écoulée"), Sel.GetCooldownTicks(TEXT("leap")), 0);

	// Déterminisme : même graine, même suite.
	FBSBossAttackSelector A(Attacks, 0.5f, 2), B(Attacks, 0.5f, 2);
	FRandomStream RA(42), RB(42);
	for (int32 i = 0; i < 20; ++i)
	{
		TestTrue(TEXT("Même tirage avec la même graine"), A.Choose(RA, 2, 8.f) == B.Choose(RB, 2, 8.f));
	}
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FBSBossStaggerTest, "BestSlayer.Bosses.Stagger", BSBossTest::Flags)
bool FBSBossStaggerTest::RunTest(const FString& Parameters)
{
	// Valeurs réelles de bosses.json > stagger.
	FBSGameData Data;
	TArray<FString> Errors;
	FBSGameDataLoader::LoadAll(UBSGameDataSubsystem::ResolveDataDirectory(), Data, Errors);
	for (const FString& Error : Errors)
	{
		AddError(Error);
	}
	FBSBossStagger S(Data.BossCommon, 1, 0.5f);
	const float Threshold = Data.BossCommon.Stagger.FindRef(TEXT("threshold"));
	TestEqual(TEXT("Seuil solo"), S.GetThreshold(), Threshold);
	TestEqual(TEXT("Seuil à 2 héros (+50 %)"), FBSBossStagger::ThresholdFor(100.f, 0.5f, 2), 150.f);
	TestEqual(TEXT("Gain du finisher"), S.GainFor(TEXT("finisher"), false), Data.BossCommon.Stagger.FindRef(TEXT("gain_finisher")));
	TestEqual(TEXT("Lame dans le dos"), S.GainFor(TEXT("blade"), true), Data.BossCommon.Stagger.FindRef(TEXT("gain_blade_back")));
	TestEqual(TEXT("Étiquette d'un autre kit"), S.GainFor(TEXT("remparts"), false), Data.BossCommon.StaggerTagGains.FindRef(TEXT("remparts")));
	TestEqual(TEXT("Étiquette inconnue = normal"), S.GainFor(TEXT("inconnue"), false), Data.BossCommon.Stagger.FindRef(TEXT("gain_normal")));

	bool bStunned = false;
	for (int32 i = 0; i < 100 && !bStunned; ++i)
	{
		bStunned = S.AddHit(TEXT("finisher"));
	}
	TestTrue(TEXT("Jauge pleine → Étourdi"), S.IsStunned());
	TestEqual(TEXT("Dégâts × pendant l'Étourdi"), S.TakenMult(), Data.BossCommon.Stagger.FindRef(TEXT("damage_taken_mult")));
	TestFalse(TEXT("Pas de gain pendant l'Étourdi"), S.AddHit(TEXT("finisher")));
	const int32 StunTicks = BSBossRules::ToTicks(Data.BossCommon.Stagger.FindRef(TEXT("stun_time")));
	bool bEnded = false;
	for (int32 i = 0; i < StunTicks; ++i)
	{
		bEnded = S.Tick();
	}
	TestTrue(TEXT("Fin de l'Étourdi au bon tick"), bEnded);
	TestEqual(TEXT("Jauge vidée"), S.GetValue(), 0.f);

	TestTrue(TEXT("Coup dans le dos"), FBSBossStagger::IsBackHit(FVector(1, 0, 0), FVector::ZeroVector, FVector(-300, 10, 0), 120.f));
	TestFalse(TEXT("Coup de face"), FBSBossStagger::IsBackHit(FVector(1, 0, 0), FVector::ZeroVector, FVector(300, 0, 0), 120.f));
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FBSBossDataTest, "BestSlayer.Data.ContremaitreMatchesJson", BSBossTest::Flags)
bool FBSBossDataTest::RunTest(const FString& Parameters)
{
	TArray<FString> Errors;
	const TSharedPtr<FJsonObject> Raw = FBSGameDataLoader::ReadJsonFile(UBSGameDataSubsystem::ResolveDataDirectory() / TEXT("bosses.json"), Errors);
	if (!TestTrue(TEXT("bosses.json se lit"), Raw.IsValid()))
	{
		return false;
	}
	const TSharedPtr<FJsonObject> C = Raw->GetObjectField(TEXT("contremaitre"));
	FBSBossData Boss;
	TestTrue(TEXT("Lecture complète"), FBSGameDataLoader::ParseBoss(TEXT("contremaitre"), C, Boss, Errors));
	for (const FString& Error : Errors)
	{
		AddError(Error);
	}
	TestEqual(TEXT("PV"), Boss.Health, static_cast<float>(C->GetNumberField(TEXT("health"))));
	TestTrue(TEXT("Seuil de phase 2"), Boss.PhaseThresholds.Num() == 1 && Boss.PhaseThresholds[0] == static_cast<float>(C->GetNumberField(TEXT("phase2_at"))));
	const TSharedPtr<FJsonObject> Attacks = C->GetObjectField(TEXT("attacks"));
	TestEqual(TEXT("Nombre d'attaques"), Boss.Attacks.Num(), Attacks->Values.Num());
	const FBSBossAttackData* Pilon = Boss.Attacks.Find(TEXT("pilon"));
	if (TestNotNull(TEXT("Pilon"), Pilon))
	{
		TestEqual(TEXT("Dégâts du pilon"), Pilon->GetNumber(TEXT("damage")), static_cast<float>(Attacks->GetObjectField(TEXT("pilon"))->GetNumberField(TEXT("damage"))));
		TestEqual(TEXT("Préparation du pilon"), Pilon->Windup, static_cast<float>(Attacks->GetObjectField(TEXT("pilon"))->GetNumberField(TEXT("windup"))));
	}
	const FBSBossAttackData* Leap = Boss.Attacks.Find(TEXT("leap"));
	if (TestNotNull(TEXT("Chute de la presse"), Leap))
	{
		TestEqual(TEXT("Phase 2 seulement"), Leap->MinPhase, 2);
	}
	return true;
}

#endif // WITH_DEV_AUTOMATION_TESTS
