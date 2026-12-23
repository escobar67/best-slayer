// Règles pures des ennemis : mêmes résultats que enemy_phases.gd, telegraph.gd et enemy_rules.gd (jeu Godot).

// Tournent dans Unreal (PC) et dans le cloud avec g++ (bash unreal/tools/cloud-tests/run.sh).

#include "BSTestMacros.h"

#if defined(BS_CLOUD_TESTS) || WITH_DEV_AUTOMATION_TESTS

#include "BSEnemyTestData.h"
#include "Data/BSGameDataTypes.h"
#include "Enemies/BSEnemyRules.h"

BS_TEST(FBSEnemyPhasesTest, "BestSlayer.Enemies.PhaseTransitions")
{
	using P = EBSEnemyPhase;
	BS_TRUE("Déplacement → Préparation", BSEnemyRules::CanTransition(P::Move, P::Windup));
	BS_TRUE("Préparation → Récupération (interruption)", BSEnemyRules::CanTransition(P::Windup, P::Recover));
	BS_TRUE("Active → Mort (le Pétard explose)", BSEnemyRules::CanTransition(P::Active, P::Dead));
	BS_TRUE("Étourdi prolongé", BSEnemyRules::CanTransition(P::Stunned, P::Stunned));
	BS_FALSE("Déplacement → Active sans préparation", BSEnemyRules::CanTransition(P::Move, P::Active));
	BS_FALSE("Rien après la mort", BSEnemyRules::CanTransition(P::Dead, P::Move));
	BS_FALSE("L'étourdi n'agit pas", BSEnemyRules::IsActing(P::Stunned));
	BS_TRUE("La récupération compte comme agir", BSEnemyRules::IsActing(P::Recover));
	BS_TRUE("Tick de décision 6 sur 3", BSEnemyRules::IsDecisionTick(6, 3));
	BS_FALSE("Tick 7 sur 3", BSEnemyRules::IsDecisionTick(7, 3));
	BS_PASS;
}

BS_TEST(FBSEnemyPrepDurationTest, "BestSlayer.Enemies.PrepDuration")
{
	// Faucheur : 0,55 s = 33 ticks.
	BS_NEAR("Sans variation", BSEnemyRules::PrepDuration(0.55f, 1.f, 0.f, 0.4f), 33.f / 60.f, 1e-6);
	// Variation de +15 % : 0,6325 s → 38 ticks.
	BS_NEAR("Variation +15 %", BSEnemyRules::PrepDuration(0.55f, 1.f, 0.15f, 0.4f), 38.f / 60.f, 1e-6);
	// Plancher : jamais sous 0,4 s = 24 ticks, quels que soient affixes et variations.
	BS_NEAR("Plancher du télégraphe", BSEnemyRules::PrepDuration(0.2f, 0.5f, -0.15f, 0.4f), 24.f / 60.f, 1e-6);
	BS_PASS;
}

BS_TEST(FBSEnemyInterruptTest, "BestSlayer.Enemies.Interrupts")
{
	// 3e coup du Fantassin (recul 14) contre un Faucheur (kr 0) : interrompt (seuil 10).
	BS_TRUE("Finisher interrompt le Faucheur", BSEnemyRules::Interrupts(true, 14.f, 0.f, false, true, 10.f));
	// Coup 1 (recul 4) : non.
	BS_FALSE("Coup léger n'interrompt pas", BSEnemyRules::Interrupts(true, 4.f, 0.f, false, true, 10.f));
	// Tank (kr 0,5) : 14 × 0,5 = 7 < 10.
	BS_FALSE("Le Tank résiste", BSEnemyRules::Interrupts(true, 14.f, 0.5f, false, true, 10.f));
	BS_FALSE("Élite jamais interrompu", BSEnemyRules::Interrupts(true, 30.f, 0.f, true, true, 10.f));
	BS_FALSE("Mèche du Pétard non interruptible", BSEnemyRules::Interrupts(true, 30.f, 0.f, false, false, 10.f));
	BS_FALSE("Hors préparation", BSEnemyRules::Interrupts(false, 30.f, 0.f, false, true, 10.f));
	BS_PASS;
}

BS_TEST(FBSEnemyShieldTest, "BestSlayer.Enemies.TankShield")
{
	const FVector Forward(1.f, 0.f, 0.f);
	BS_NEAR("Coup de face réduit de 80 %", BSEnemyRules::ShieldMultiplier(Forward, FVector(300.f, 50.f, 0.f), false, false, 60.f, 0.8f), 0.2f, 1e-4);
	BS_NEAR("Coup dans le dos", BSEnemyRules::ShieldMultiplier(Forward, FVector(-300.f, 0.f, 0.f), false, false, 60.f, 0.8f), 1.f, 1e-6);
	BS_NEAR("Bord à 70° : non bloqué", BSEnemyRules::ShieldMultiplier(Forward, FVector(100.f, 274.7f, 0.f), false, false, 60.f, 0.8f), 1.f, 1e-6);
	BS_NEAR("Zone : jamais bloquée", BSEnemyRules::ShieldMultiplier(Forward, FVector(300.f, 0.f, 0.f), true, false, 60.f, 0.8f), 1.f, 1e-6);
	BS_NEAR("Bouclier baissé", BSEnemyRules::ShieldMultiplier(Forward, FVector(300.f, 0.f, 0.f), false, true, 60.f, 0.8f), 1.f, 1e-6);
	BS_NEAR("Hauteur ignorée", BSEnemyRules::ShieldMultiplier(Forward, FVector(300.f, 0.f, 900.f), false, false, 60.f, 0.8f), 0.2f, 1e-4);
	BS_PASS;
}

BS_TEST(FBSEnemyReachedTest, "BestSlayer.Enemies.PhaseTimeReachedOnTheExactTick")
{
	// 0,8 s cumulée par pas de 1/60 s en float : 48 pas, pas 49 (régression : le Tank frappait un tick trop tard).
	float Elapsed = 0.f;
	int32 Ticks = 0;
	while (!BSEnemyRules::Reached(Elapsed, 0.8f) && Ticks < 100)
	{
		Elapsed += 1.f / 60.f;
		++Ticks;
	}
	BS_EQ("0,8 s = 48 ticks", Ticks, 48);
	BS_FALSE("Un tick avant : pas encore", BSEnemyRules::Reached(47.f / 60.f, 0.8f));
	BS_PASS;
}

BS_TEST(FBSPetardBlastCreditTest, "BestSlayer.Enemies.PetardBlastCredit")
{
	using C = BSEnemyRules::EBlastCredit;
	BS_TRUE("Tué pendant la mèche : son tueur", BSEnemyRules::BlastCredit(true, true, true, 0.f, 10.f, 2.f) == C::Killer);
	BS_TRUE("Poussé il y a 1,5 s : le pousseur", BSEnemyRules::BlastCredit(false, false, true, 8.5f, 10.f, 2.f) == C::Pusher);
	BS_TRUE("Poussé il y a 2,5 s : personne", BSEnemyRules::BlastCredit(false, false, true, 7.5f, 10.f, 2.f) == C::None);
	BS_TRUE("Mèche finie sans héros : personne (pas de morts créditées)", BSEnemyRules::BlastCredit(false, false, false, 0.f, 10.f, 2.f) == C::None);
	BS_PASS;
}

BS_TEST(FBSPetardDeathTest, "BestSlayer.Enemies.PetardExplodesOnDeath")
{
	BS_TRUE("Tué pendant la mèche : explose", BSEnemyRules::PetardExplodesOnDeath(true, true));
	BS_FALSE("Tué avant la mèche : non", BSEnemyRules::PetardExplodesOnDeath(false, true));
	BS_PASS;
}

BS_TEST(FBSEnemyAttackCooldownTest, "BestSlayer.Enemies.AttackCooldownScale")
{
	const TCHAR* Kinds[] = {TEXT("faucheur"), TEXT("tireur"), TEXT("tank"), TEXT("petard")};
	const TCHAR* Keys[] = {TEXT("health"), TEXT("speed"), TEXT("damage"), TEXT("armor"), TEXT("windup"), TEXT("recover"), TEXT("fire_interval"),
		TEXT("fire_jitter"), TEXT("first_shot_delay"), TEXT("attack_trigger_range"), TEXT("fuse"), TEXT("xp")};
	for (const TCHAR* Kind : Kinds)
	{
		FBSEnemyData Base;
		Base.Health = BSEnemyTestData::Number(Kind, TEXT("health"), 0.f);
		Base.Speed = BSEnemyTestData::Number(Kind, TEXT("speed"), 0.f);
		Base.Damage = BSEnemyTestData::Number(Kind, TEXT("damage"), 0.f);
		Base.Armor = BSEnemyTestData::Number(Kind, TEXT("armor"), 0.f);
		Base.KnockbackResist = BSEnemyTestData::Number(Kind, TEXT("knockback_resist"), 0.f);
		Base.Windup = BSEnemyTestData::Number(Kind, TEXT("windup"), 0.f);
		Base.Recover = BSEnemyTestData::Number(Kind, TEXT("recover"), 0.f);
		for (const TCHAR* Key : Keys)
		{
			const float Value = BSEnemyTestData::Number(Kind, Key, -1.f);
			if (Value >= 0.f) { Base.Numbers.Add(FName(Key), Value); }
		}
		for (const float Scale : {1.f, 0.6f})
		{
			FBSEnemyData Data = Base;
			BSEnemyRules::ScaleAttackCooldown(Data, Scale);
			// Comparaisons exactes : à 1, pas un bit ne bouge
			BS_TRUE("récupération", Data.Recover == Base.Recover * Scale);
			BS_TRUE("vie, vitesse, dégâts, armure, recul inchangés", Data.Health == Base.Health && Data.Speed == Base.Speed && Data.Damage == Base.Damage
				&& Data.Armor == Base.Armor && Data.KnockbackResist == Base.KnockbackResist);
			BS_TRUE("préparation inchangée : le télégraphe reste lisible", Data.Windup == Base.Windup);
			BS_EQ("aucune valeur ajoutée", Data.Numbers.Num(), Base.Numbers.Num());
			for (const TCHAR* Key : Keys)
			{
				const FName Name(Key);
				const bool bFire = FString(Key) == TEXT("fire_interval");
				BS_TRUE("seul l'intervalle de tir suit", Data.GetNumber(Name, -1.f) == (bFire && Base.Numbers.Contains(Name) ? Base.GetNumber(Name) * Scale : Base.GetNumber(Name, -1.f)));
			}
		}
	}
	BS_TRUE("le Tireur a bien un intervalle de tir", BSEnemyTestData::Number(TEXT("tireur"), TEXT("fire_interval"), 0.f) > 0.f);
	BS_PASS;
}

#endif
