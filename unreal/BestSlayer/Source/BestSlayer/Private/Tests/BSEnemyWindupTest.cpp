// Interruption d'une préparation sans condition de recul (Contre-temps de Demain-9) : même règle que
// `enemy_base.gd > interrupt_windup` (jeu Godot). Tourne dans Unreal (PC) et dans le cloud (module demain9).

#include "BSTestMacros.h"

#if defined(BS_CLOUD_TESTS) || WITH_DEV_AUTOMATION_TESTS

#include "Enemies/BSEnemyRules.h"

BS_TEST(FBSEnemyInterruptWindupTest, "BestSlayer.Enemies.InterruptWindupRule")
{
	// Arrange : un ennemi ordinaire en préparation interruptible
	const bool bWindingUp = true;
	const bool bElite = false;
	const bool bBoss = false;
	const bool bInterruptible = true;

	// Act + Assert : chaque garde de `interrupt_windup` refuse à elle seule
	BS_TRUE("Préparation ordinaire : interrompue", BSEnemyRules::CanInterruptWindup(bWindingUp, bElite, bBoss, bInterruptible));
	BS_FALSE("Rien en préparation", BSEnemyRules::CanInterruptWindup(false, bElite, bBoss, bInterruptible));
	BS_FALSE("Élite", BSEnemyRules::CanInterruptWindup(bWindingUp, true, bBoss, bInterruptible));
	BS_FALSE("Boss (pas de squelette)", BSEnemyRules::CanInterruptWindup(bWindingUp, bElite, true, bInterruptible));
	BS_FALSE("Mèche du Pétard (non interruptible)", BSEnemyRules::CanInterruptWindup(bWindingUp, bElite, bBoss, false));
	// Contrairement à R7 (Interrupts), aucun seuil de recul : un coup sans recul interrompt quand même
	BS_FALSE("R7 sans recul n'interrompt pas", BSEnemyRules::Interrupts(true, 0.f, 0.f, false, true, 1.f));
	BS_PASS;
}

#endif
