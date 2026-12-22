// Règles pures des vagues : mêmes formules que wave_composer.gd, wave_schedule.gd, wave_gates.gd.

#include "Data/BSGameDataLoader.h"
#include "Data/BSGameDataSubsystem.h"
#include "Misc/AutomationTest.h"
#include "Waves/BSWaveRules.h"

#if WITH_DEV_AUTOMATION_TESTS

namespace BSWaveTest
{
	constexpr EAutomationTestFlags Flags = EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter;

	/** Réglages de référence (ceux d'arena_waves.json au 2026-12-21, écrits ici pour que le test ne bouge pas avec l'équilibrage). */
	FBSWaveData Cfg()
	{
		FBSWaveData C;
		C.Numbers = {{TEXT("budget_base"), 12.f}, {TEXT("budget_growth"), 1.3f}, {TEXT("health_growth_per_wave"), 0.58f},
			{TEXT("damage_growth_per_wave"), 0.09f}, {TEXT("max_alive_start"), 6.f}, {TEXT("max_alive_end"), 30.f},
			{TEXT("max_alive_ramp_minutes"), 20.f}, {TEXT("max_alive_cap"), 60.f}};
		C.TypeWeights = {{TEXT("faucheur"), 4.f}, {TEXT("petard"), 2.f}, {TEXT("tank"), 1.f}, {TEXT("tireur"), 2.f}};
		C.TypeMaxShare = {{TEXT("tank"), 0.25f}, {TEXT("petard"), 0.25f}};
		C.Gates = {{TEXT("min_separation"), 16.f}, {TEXT("max_gap_deg"), 180.f}, {TEXT("pick_attempts"), 12.f}};
		C.GatePoints = {FVector2D(0, -24), FVector2D(16.97, -16.97), FVector2D(24, 0), FVector2D(16.97, 16.97),
			FVector2D(0, 24), FVector2D(-16.97, 16.97), FVector2D(-24, 0), FVector2D(-16.97, -16.97)};
		return C;
	}

	const TMap<FName, int32> Unlock = {{TEXT("faucheur"), 1}, {TEXT("petard"), 2}, {TEXT("tank"), 3}};
	const TMap<FName, float> Costs = {{TEXT("faucheur"), 1.f}, {TEXT("petard"), 1.f}, {TEXT("tank"), 3.f}};
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FBSWaveFormulasTest, "BestSlayer.Waves.Formulas", BSWaveTest::Flags)
bool FBSWaveFormulasTest::RunTest(const FString& Parameters)
{
	const FBSWaveData C = BSWaveTest::Cfg();
	TestEqual(TEXT("F1 : budget de la vague 1"), BSWaveRules::Budget(1, C), 12.f);
	TestEqual(TEXT("F1 : budget de la vague 3"), BSWaveRules::Budget(3, C), 14.6f, 1e-4f);
	TestEqual(TEXT("R12 : PV vague 1"), BSWaveRules::HealthMultiplier(1, C), 1.f);
	TestEqual(TEXT("R12 : PV vague 3"), BSWaveRules::HealthMultiplier(3, C), 2.16f, 1e-4f);
	TestEqual(TEXT("F8 : dégâts vague 3"), BSWaveRules::DamageMultiplier(3, C), 1.18f, 1e-4f);
	TestEqual(TEXT("F5 : plafond au départ"), BSWaveRules::MaxAlive(0.f, C), 6);
	TestEqual(TEXT("F5 : plafond à 10 min"), BSWaveRules::MaxAlive(10.f, C), 18);
	TestEqual(TEXT("F5 : plafond après la montée"), BSWaveRules::MaxAlive(60.f, C), 30);
	TestEqual(TEXT("Places : jamais négatif"), BSWaveRules::SpawnRoom(6, 5, 3), 0);
	TestEqual(TEXT("Places"), BSWaveRules::SpawnRoom(6, 2, 1), 3);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FBSWaveComposeTest, "BestSlayer.Waves.Compose", BSWaveTest::Flags)
bool FBSWaveComposeTest::RunTest(const FString& Parameters)
{
	const FBSWaveData C = BSWaveTest::Cfg();
	for (int32 W = 1; W <= 3; ++W)
	{
		FRandomStream Rng(1234 + W);
		const TArray<FName> Queue = BSWaveRules::Compose(W, C, BSWaveTest::Unlock, BSWaveTest::Costs, Rng);
		float Spent = 0.f;
		TMap<FName, float> PerType;
		for (const FName& T : Queue)
		{
			TestTrue(FString::Printf(TEXT("Vague %d : %s est débloqué"), W, *T.ToString()), W >= BSWaveTest::Unlock.FindRef(T));
			TestTrue(TEXT("Type absent de la partie courte jamais acheté"), T != FName(TEXT("tireur")));
			Spent += BSWaveTest::Costs.FindRef(T);
			PerType.FindOrAdd(T) += BSWaveTest::Costs.FindRef(T);
		}
		const float Budget = BSWaveRules::Budget(W, C);
		TestTrue(FString::Printf(TEXT("Vague %d : budget respecté"), W), Spent <= Budget + 1e-3f);
		TestTrue(FString::Printf(TEXT("Vague %d : budget presque dépensé"), W), Spent > Budget - 1.f);
		for (const TPair<FName, float>& Share : C.TypeMaxShare)
		{
			TestTrue(FString::Printf(TEXT("Vague %d : part max de %s"), W, *Share.Key.ToString()), PerType.FindRef(Share.Key) <= Share.Value * Budget + 1e-3f);
		}
	}
	// Régression : un coût nul dans les données bouclait sans fin (avant le correctif, ce test ne se terminait pas).
	{
		TMap<FName, float> ZeroCost = BSWaveTest::Costs;
		ZeroCost.Add(TEXT("faucheur"), 0.f);
		FRandomStream Rng(5);
		const TArray<FName> Queue = BSWaveRules::Compose(3, C, BSWaveTest::Unlock, ZeroCost, Rng);
		TestFalse(TEXT("Coût nul : type ignoré"), Queue.Contains(FName(TEXT("faucheur"))));
		TestTrue(TEXT("Coût nul : la vague se compose quand même"), !Queue.IsEmpty());
	}
	FRandomStream A(77), B(77);
	TestTrue(TEXT("Même graine, même vague"), BSWaveRules::Compose(3, C, BSWaveTest::Unlock, BSWaveTest::Costs, A)
		== BSWaveRules::Compose(3, C, BSWaveTest::Unlock, BSWaveTest::Costs, B));
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FBSWaveGatesTest, "BestSlayer.Waves.Gates", BSWaveTest::Flags)
bool FBSWaveGatesTest::RunTest(const FString& Parameters)
{
	const FBSWaveData C = BSWaveTest::Cfg();
	TestEqual(TEXT("Une seule porte : écart 360°"), BSWaveRules::WidestGapDeg(C.GatePoints, {0}), 360.f);
	TestEqual(TEXT("Portes opposées : écart 180°"), BSWaveRules::WidestGapDeg(C.GatePoints, {0, 4}), 180.f, 1e-3f);
	for (int32 S = 0; S < 20; ++S)
	{
		FRandomStream Rng(S);
		const TArray<int32> Previous = {0, 2, 4};
		const TArray<int32> Ids = BSWaveRules::PickGates(C.GatePoints, 3, Previous, C, Rng);
		TestEqual(TEXT("3 portes"), Ids.Num(), 3);
		for (int32 Id : Ids)
		{
			TestFalse(TEXT("Pas une porte de la vague précédente"), Previous.Contains(Id));
		}
		for (int32 i = 0; i < Ids.Num(); ++i)
		{
			for (int32 j = i + 1; j < Ids.Num(); ++j)
			{
				TestTrue(TEXT("Portes séparées"), FVector2D::Distance(C.GatePoints[Ids[i]], C.GatePoints[Ids[j]]) >= 16.f);
			}
		}
		TestTrue(TEXT("Portes triées"), Ids.Num() < 2 || (Ids[0] < Ids[1] && Ids[1] < Ids[2]));
	}
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FBSWaveDataTest, "BestSlayer.Data.WavesAndSlice", BSWaveTest::Flags)
bool FBSWaveDataTest::RunTest(const FString& Parameters)
{
	FBSGameData Data;
	TArray<FString> Errors;
	FBSGameDataLoader::LoadAll(UBSGameDataSubsystem::ResolveDataDirectory(), Data, Errors);
	for (const FString& Error : Errors)
	{
		AddError(Error);
	}
	TestTrue(TEXT("Portes lues"), Data.Waves.GatePoints.Num() >= 8);
	TestTrue(TEXT("Rythme lu"), Data.Waves.GetNumber(TEXT("wave_duration")) > 0.f && Data.Waves.GetNumber(TEXT("prep_time")) > 0.f);
	TestEqual(TEXT("Partie courte : 3 vagues"), Data.Slice.FinalWave, 3);
	TestTrue(TEXT("Partie courte : entrée du boss réglée"), Data.Slice.BossIntroTime > 0.f);
	TestTrue(TEXT("Partie courte : le Contremaître est le boss final (armure)"), Data.Slice.bBossIsFinal);
	TestFalse(TEXT("Partie courte : minuteur de phase éteint (choix du 2026-12-21)"), Data.Slice.bBossPhaseTimer);
	TestEqual(TEXT("Partie courte : le Tireur entre en vague 2 (choix du 2026-12-21)"), Data.Slice.TypeUnlockWave.FindRef(TEXT("tireur")), 2);
	TestTrue(TEXT("Partie courte : le Contremaître"), Data.Slice.Boss == FName(TEXT("contremaitre")));
	for (const TPair<FName, int32>& Pair : Data.Slice.TypeUnlockWave)
	{
		TestTrue(FString::Printf(TEXT("%s est un ennemi de la partie courte"), *Pair.Key.ToString()), Data.Enemies.Contains(Pair.Key));
		TestTrue(FString::Printf(TEXT("%s a un poids de tirage"), *Pair.Key.ToString()), Data.Waves.TypeWeights.FindRef(Pair.Key) > 0.f);
	}
	return true;
}

#endif // WITH_DEV_AUTOMATION_TESTS
