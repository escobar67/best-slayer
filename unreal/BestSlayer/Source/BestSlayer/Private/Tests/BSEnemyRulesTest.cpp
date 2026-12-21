// Règles pures des ennemis : mêmes résultats que enemy_phases.gd, telegraph.gd et enemy_rules.gd (jeu Godot).

#include "Enemies/BSEnemyRules.h"
#include "Misc/AutomationTest.h"

#if WITH_DEV_AUTOMATION_TESTS

namespace BSEnemyRulesTest
{
	constexpr EAutomationTestFlags Flags = EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FBSEnemyPhasesTest, "BestSlayer.Enemies.PhaseTransitions", BSEnemyRulesTest::Flags)
bool FBSEnemyPhasesTest::RunTest(const FString& Parameters)
{
	using P = EBSEnemyPhase;
	TestTrue(TEXT("Déplacement → Préparation"), BSEnemyRules::CanTransition(P::Move, P::Windup));
	TestTrue(TEXT("Préparation → Récupération (interruption)"), BSEnemyRules::CanTransition(P::Windup, P::Recover));
	TestTrue(TEXT("Active → Mort (le Pétard explose)"), BSEnemyRules::CanTransition(P::Active, P::Dead));
	TestTrue(TEXT("Étourdi prolongé"), BSEnemyRules::CanTransition(P::Stunned, P::Stunned));
	TestFalse(TEXT("Déplacement → Active sans préparation"), BSEnemyRules::CanTransition(P::Move, P::Active));
	TestFalse(TEXT("Rien après la mort"), BSEnemyRules::CanTransition(P::Dead, P::Move));
	TestFalse(TEXT("L'étourdi n'agit pas"), BSEnemyRules::IsActing(P::Stunned));
	TestTrue(TEXT("La récupération compte comme agir"), BSEnemyRules::IsActing(P::Recover));
	TestTrue(TEXT("Tick de décision 6 sur 3"), BSEnemyRules::IsDecisionTick(6, 3));
	TestFalse(TEXT("Tick 7 sur 3"), BSEnemyRules::IsDecisionTick(7, 3));
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FBSEnemyPrepDurationTest, "BestSlayer.Enemies.PrepDuration", BSEnemyRulesTest::Flags)
bool FBSEnemyPrepDurationTest::RunTest(const FString& Parameters)
{
	// Faucheur : 0,55 s = 33 ticks.
	TestEqual(TEXT("Sans variation"), BSEnemyRules::PrepDuration(0.55f, 1.f, 0.f, 0.4f), 33.f / 60.f);
	// Variation de +15 % : 0,6325 s → 38 ticks.
	TestEqual(TEXT("Variation +15 %"), BSEnemyRules::PrepDuration(0.55f, 1.f, 0.15f, 0.4f), 38.f / 60.f);
	// Plancher : jamais sous 0,4 s = 24 ticks, quels que soient affixes et variations.
	TestEqual(TEXT("Plancher du télégraphe"), BSEnemyRules::PrepDuration(0.2f, 0.5f, -0.15f, 0.4f), 24.f / 60.f);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FBSEnemyInterruptTest, "BestSlayer.Enemies.Interrupts", BSEnemyRulesTest::Flags)
bool FBSEnemyInterruptTest::RunTest(const FString& Parameters)
{
	// 3e coup du Fantassin (recul 14) contre un Faucheur (kr 0) : interrompt (seuil 10).
	TestTrue(TEXT("Finisher interrompt le Faucheur"), BSEnemyRules::Interrupts(true, 14.f, 0.f, false, true, 10.f));
	// Coup 1 (recul 4) : non.
	TestFalse(TEXT("Coup léger n'interrompt pas"), BSEnemyRules::Interrupts(true, 4.f, 0.f, false, true, 10.f));
	// Tank (kr 0,5) : 14 × 0,5 = 7 < 10.
	TestFalse(TEXT("Le Tank résiste"), BSEnemyRules::Interrupts(true, 14.f, 0.5f, false, true, 10.f));
	TestFalse(TEXT("Élite jamais interrompu"), BSEnemyRules::Interrupts(true, 30.f, 0.f, true, true, 10.f));
	TestFalse(TEXT("Mèche du Pétard non interruptible"), BSEnemyRules::Interrupts(true, 30.f, 0.f, false, false, 10.f));
	TestFalse(TEXT("Hors préparation"), BSEnemyRules::Interrupts(false, 30.f, 0.f, false, true, 10.f));
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FBSEnemyShieldTest, "BestSlayer.Enemies.TankShield", BSEnemyRulesTest::Flags)
bool FBSEnemyShieldTest::RunTest(const FString& Parameters)
{
	const FVector Forward(1.f, 0.f, 0.f);
	TestEqual(TEXT("Coup de face réduit de 80 %"), BSEnemyRules::ShieldMultiplier(Forward, FVector(300.f, 50.f, 0.f), false, false, 60.f, 0.8f), 0.2f, 1e-4f);
	TestEqual(TEXT("Coup dans le dos"), BSEnemyRules::ShieldMultiplier(Forward, FVector(-300.f, 0.f, 0.f), false, false, 60.f, 0.8f), 1.f);
	TestEqual(TEXT("Bord à 70° : non bloqué"), BSEnemyRules::ShieldMultiplier(Forward, FVector(100.f, 274.7f, 0.f), false, false, 60.f, 0.8f), 1.f);
	TestEqual(TEXT("Zone : jamais bloquée"), BSEnemyRules::ShieldMultiplier(Forward, FVector(300.f, 0.f, 0.f), true, false, 60.f, 0.8f), 1.f);
	TestEqual(TEXT("Bouclier baissé"), BSEnemyRules::ShieldMultiplier(Forward, FVector(300.f, 0.f, 0.f), false, true, 60.f, 0.8f), 1.f);
	TestEqual(TEXT("Hauteur ignorée"), BSEnemyRules::ShieldMultiplier(Forward, FVector(300.f, 0.f, 900.f), false, false, 60.f, 0.8f), 0.2f, 1e-4f);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FBSPetardDeathTest, "BestSlayer.Enemies.PetardExplodesOnDeath", BSEnemyRulesTest::Flags)
bool FBSPetardDeathTest::RunTest(const FString& Parameters)
{
	TestTrue(TEXT("Tué pendant la mèche : explose"), BSEnemyRules::PetardExplodesOnDeath(true, true));
	TestFalse(TEXT("Tué avant la mèche : non"), BSEnemyRules::PetardExplodesOnDeath(false, true));
	return true;
}

#endif // WITH_DEV_AUTOMATION_TESTS
