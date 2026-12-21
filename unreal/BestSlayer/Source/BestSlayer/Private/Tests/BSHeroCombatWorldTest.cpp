// Test d'intégration du composant de combat dans un vrai monde Unreal (Unreal seulement, pas en cloud) :
// recherche des cibles par la physique, une touche par coup, hit-stop, coup reçu par IBSHeroDamageable.

#include "Misc/AutomationTest.h"

#if WITH_DEV_AUTOMATION_TESTS

#include "Combat/BSEnemyHit.h"
#include "Combat/BSHeroCombatComponent.h"
#include "Combat/BSHittable.h"
#include "Engine/Engine.h"
#include "Engine/World.h"
#include "GameFramework/Character.h"
#include "Hero/BSHeroCharacter.h"

namespace BSCombatWorldTest
{
	/** Monde de jeu jetable, détruit à la fin du test. */
	struct FScopedWorld
	{
		UWorld* World = nullptr;

		FScopedWorld()
		{
			World = UWorld::CreateWorld(EWorldType::Game, false, TEXT("BSCombatWorldTest"));
			FWorldContext& Context = GEngine->CreateNewWorldContext(EWorldType::Game);
			Context.SetCurrentWorld(World);
			World->InitializeActorsForPlay(FURL());
			World->BeginPlay();
			// Sans GameMode, UWorld::BeginPlay ne marque pas le monde comme démarré : les acteurs créés ensuite
			// ne recevraient pas BeginPlay (où le combat lit ses JSON). On le marque à la main.
			World->SetBegunPlay(true);
		}

		~FScopedWorld()
		{
			if (World)
			{
				GEngine->DestroyWorldContext(World);
				World->DestroyWorld(false);
			}
		}
	};
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FBSCombatWorldSwingTest, "BestSlayer.Combat.World.SwingHitsTaggedEnemyOnce",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)

bool FBSCombatWorldSwingTest::RunTest(const FString& Parameters)
{
	// Arrange : le héros à l'origine regarde vers +X, un ennemi (repli : étiquette « Enemy ») à 1,5 m devant,
	// un second à 1,5 m derrière, hors du secteur du coup 1
	BSCombatWorldTest::FScopedWorld Scoped;
	UWorld* World = Scoped.World;
	TestNotNull(TEXT("Monde de test"), World);
	if (!World)
	{
		return false;
	}
	FActorSpawnParameters Params;
	Params.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
	ABSHeroCharacter* Hero = World->SpawnActor<ABSHeroCharacter>(FVector(0, 0, 100), FRotator::ZeroRotator, Params);
	ACharacter* Front = World->SpawnActor<ACharacter>(FVector(150, 0, 100), FRotator::ZeroRotator, Params);
	ACharacter* Back = World->SpawnActor<ACharacter>(FVector(-150, 0, 100), FRotator::ZeroRotator, Params);
	TestNotNull(TEXT("Héros"), Hero);
	TestNotNull(TEXT("Ennemi devant"), Front);
	TestNotNull(TEXT("Ennemi derrière"), Back);
	if (!Hero || !Front || !Back)
	{
		return false;
	}
	Front->Tags.Add(TEXT("Enemy"));
	Back->Tags.Add(TEXT("Enemy"));
	UBSHeroCombatComponent* Combat = Hero->Combat;
	TestTrue(TEXT("Réglages lus dans les JSON"), Combat && Combat->IsConfigured());
	if (!Combat || !Combat->IsConfigured())
	{
		return false;
	}
	TArray<AActor*> Landed;
	Combat->OnHitLanded.AddLambda([&Landed](AActor* Target, const FBSHitPacket&, int32 Final)
	{
		if (Final > 0)
		{
			Landed.Add(Target);
		}
	});

	// Act : clic puis 8 ticks (préparation 3, actif 3)
	Combat->SetAimYaw(0.f);
	Combat->PressAttack();
	for (int32 i = 0; i < 8; ++i)
	{
		Combat->StepSimulation();
	}

	// Assert
	TestEqual(TEXT("Une seule touche pour le coup 1 (registre)"), Landed.Num(), 1);
	TestTrue(TEXT("La cible est l'ennemi de devant"), Landed.Num() == 1 && Landed[0] == Front);
	TestTrue(TEXT("Hit-stop en cours après la touche"), Combat->IsHitstopFrozen());
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FBSCombatWorldHurtTest, "BestSlayer.Combat.World.EnemyHitGoesThroughHeroDamageable",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)

bool FBSCombatWorldHurtTest::RunTest(const FString& Parameters)
{
	// Arrange
	BSCombatWorldTest::FScopedWorld Scoped;
	UWorld* World = Scoped.World;
	if (!World)
	{
		return false;
	}
	FActorSpawnParameters Params;
	Params.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
	ABSHeroCharacter* Hero = World->SpawnActor<ABSHeroCharacter>(FVector(0, 0, 100), FRotator::ZeroRotator, Params);
	if (!Hero || !Hero->Combat || !Hero->Combat->IsConfigured())
	{
		AddError(TEXT("Héros non configuré"));
		return false;
	}
	IBSHeroDamageable* Damageable = Cast<IBSHeroDamageable>(Hero);
	TestNotNull(TEXT("Le héros implémente IBSHeroDamageable"), Damageable);
	if (!Damageable)
	{
		return false;
	}
	const float Before = Hero->Combat->GetHealth();

	// Act : un coup physique de 20 venu de derrière
	FBSEnemyHitPacket Packet;
	Packet.Damage = 20.f;
	Packet.Knockback = 800.f;
	Packet.From = FVector(-100, 0, 100);
	const float Taken = Damageable->ReceiveEnemyHit(Packet);
	const float Again = Damageable->ReceiveEnemyHit(Packet);

	// Assert
	TestTrue(TEXT("L'armure réduit le coup"), Taken > 0.f && Taken < 20.f);
	TestEqual(TEXT("PV retirés"), Hero->Combat->GetHealth(), Before - Taken);
	TestEqual(TEXT("Invulnérable juste après"), Again, 0.f);
	TestTrue(TEXT("Toujours ciblable"), Damageable->IsTargetable());
	TestTrue(TEXT("Étourdi"), Hero->Combat->IsStaggered());
	return true;
}

#endif
