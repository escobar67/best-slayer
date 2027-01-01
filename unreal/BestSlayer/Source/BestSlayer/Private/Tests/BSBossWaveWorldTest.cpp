// Tests d'intégration du Contremaître et de la boucle de vagues dans un vrai monde Unreal (Unreal seulement, pas en
// cloud) : données lues par le sous-système, sol, héros possédé, boss et directeur menés pas à pas (1/60 s).
// Le monde ne « tique » pas : le test appelle lui-même StepBoss et StepMatch, les ennemis restent immobiles.

#include "Misc/AutomationTest.h"

#if WITH_DEV_AUTOMATION_TESTS

#include "Bosses/BSContremaitre.h"
#include "Combat/BSHeroCombatComponent.h"
#include "Combat/BSHittable.h"
#include "Components/CapsuleComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Data/BSGameDataSubsystem.h"
#include "Engine/Engine.h"
#include "Engine/GameInstance.h"
#include "Engine/StaticMesh.h"
#include "Engine/StaticMeshActor.h"
#include "Engine/World.h"
#include "EngineUtils.h"
#include "Enemies/BSEnemyTypes.h"
#include "GameFramework/PlayerController.h"
#include "Hero/BSHeroCharacter.h"
#include "Waves/BSWaveDirector.h"

namespace BSBossWaveWorldTest
{
	constexpr EAutomationTestFlags Flags = EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter;
	constexpr float Step = 1.f / 60.f;

	/**
	 * Partie jetable : une instance de jeu autonome (ses sous-systèmes, donc les JSON, sont chargés), son monde démarré,
	 * un sol plat de 80 m de côté (dessus à Z = 0) et le héros possédé par un contrôleur de joueur.
	 */
	struct FScopedGame
	{
		UGameInstance* Game = nullptr;
		UWorld* World = nullptr;
		ABSHeroCharacter* Hero = nullptr;

		explicit FScopedGame(const FVector& HeroXY)
		{
			Game = NewObject<UGameInstance>(GEngine);
			Game->AddToRoot();
			Game->InitializeStandalone(TEXT("BSBossWaveWorldTest"));
			World = Game->GetWorld();
			if (!World)
			{
				return;
			}
			World->InitializeActorsForPlay(FURL());
			World->BeginPlay();
			// Sans mode de jeu, le monde n'est pas marqué démarré : les acteurs créés ensuite ne recevraient pas BeginPlay.
			World->SetBegunPlay(true);

			FActorSpawnParameters Params;
			Params.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
			AStaticMeshActor* Floor = World->SpawnActor<AStaticMeshActor>(FVector(0.f, 0.f, -50.f), FRotator::ZeroRotator, Params);
			UStaticMesh* Cube = LoadObject<UStaticMesh>(nullptr, TEXT("/Engine/BasicShapes/Cube.Cube"));
			if (Floor && Cube)
			{
				// Un composant statique déjà enregistré refuse SetStaticMesh : mobile le temps de poser le cube.
				// Le type d'objet reste WorldStatic (profil BlockAll), celui que tracent le sol et la place libre.
				Floor->GetStaticMeshComponent()->SetMobility(EComponentMobility::Movable);
				Floor->GetStaticMeshComponent()->SetStaticMesh(Cube);
				Floor->SetActorScale3D(FVector(80.f, 80.f, 1.f));
				FHitResult Hit;
				bFloor = World->LineTraceSingleByObjectType(Hit, FVector(0.f, 0.f, 100.f), FVector(0.f, 0.f, -100.f),
					FCollisionObjectQueryParams(ECC_WorldStatic));
			}
			Hero = World->SpawnActor<ABSHeroCharacter>(FVector(HeroXY.X, HeroXY.Y, 100.f), FRotator::ZeroRotator, Params);
			APlayerController* Pc = World->SpawnActor<APlayerController>(FVector::ZeroVector, FRotator::ZeroRotator, Params);
			if (Hero && Pc)
			{
				Pc->Possess(Hero);
			}
		}

		~FScopedGame()
		{
			if (Game)
			{
				Game->Shutdown();
				if (World)
				{
					GEngine->DestroyWorldContext(World);
					World->DestroyWorld(false);
				}
				Game->RemoveFromRoot();
			}
		}

		bool IsReady() const
		{
			const UBSGameDataSubsystem* Data = Game ? Game->GetSubsystem<UBSGameDataSubsystem>() : nullptr;
			return World && Hero && Data && Data->IsLoaded() && bFloor;
		}

		bool bFloor = false;
	};

	/** Coup du héros de BaseDamage (étiquette combo), venu de 2 m devant le boss. */
	FBSHitPacket HeroHit(const AActor* Target, float BaseDamage)
	{
		FBSHitPacket P;
		P.BaseDamage = BaseDamage;
		P.From = (Target->GetActorLocation() + Target->GetActorForwardVector() * 200.f) / 100.f;
		P.Tag = EBSHitTag::Combo;
		return P;
	}
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FBSContremaitreFightLoopTest, "BestSlayer.Bosses.World.ContremaitreFightLoop", BSBossWaveWorldTest::Flags)
bool FBSContremaitreFightLoopTest::RunTest(const FString& Parameters)
{
	// Arrange : héros immobile à 5 m du Contremaître, entrée courte, boss final (armure active).
	BSBossWaveWorldTest::FScopedGame Scoped(FVector(500.f, 0.f, 0.f));
	if (!TestTrue(TEXT("Partie de test prête (monde, héros, JSON)"), Scoped.IsReady()))
	{
		return false;
	}
	UWorld* World = Scoped.World;
	const FTransform Xf(FRotator::ZeroRotator, FVector(0.f, 0.f, 200.f));
	ABSContremaitre* Boss = World->SpawnActorDeferred<ABSContremaitre>(ABSContremaitre::StaticClass(), Xf, nullptr, nullptr,
		ESpawnActorCollisionHandlingMethod::AlwaysSpawn);
	if (!TestNotNull(TEXT("Contremaître"), Boss))
	{
		return false;
	}
	Boss->AISeed = 7;
	Boss->IntroTimeOverride = 0.2f;
	Boss->bFinalBoss = true;
	Boss->ArenaHalfSizeM = 30.f;
	Boss->FinishSpawning(Xf);
	UBSHeroCombatComponent* HeroCombat = Scoped.Hero->Combat;
	const float HeroMax = HeroCombat ? HeroCombat->GetMaxHealth() : 0.f;

	// Act 1 : 30 s de combat sans riposte.
	bool bLeftIntro = false;
	TSet<FName> Attacks;
	float HeroMin = HeroMax;
	int32 BareHook = 0; // images où le crochet vole sans sa bande au sol
	for (int32 i = 0; i < 60 * 30 && !Boss->IsDead(); ++i)
	{
		Boss->StepBoss(BSBossWaveWorldTest::Step);
		BareHook += Boss->GetHookStep() == EBSHookStep::Fly && !Boss->Zones.ContainsByPredicate([](const FBSBossZone& Z) { return Z.Attack == TEXT("hook"); }) ? 1 : 0;
		bLeftIntro |= Boss->GetBossState() != EBSBossState::Intro;
		if (!Boss->GetCurrentAttack().IsNone())
		{
			Attacks.Add(Boss->GetCurrentAttack());
		}
		if (HeroCombat)
		{
			HeroMin = FMath::Min(HeroMin, HeroCombat->GetHealth());
		}
	}

	// Assert 1 : la boucle tourne et le héros est vraiment frappé (IBSHeroDamageable).
	TestTrue(TEXT("Le boss sort de son entrée"), bLeftIntro);
	TestTrue(FString::Printf(TEXT("Plusieurs attaques jouées (%d)"), Attacks.Num()), Attacks.Num() >= 2);
	TestTrue(TEXT("Le héros a perdu des PV"), HeroMin < HeroMax);
	TestEqual(TEXT("La bande du crochet reste au sol pendant tout son vol"), BareHook, 0);

	// Act 2 : un coup énorme bute sur le seuil de phase, puis la phase 2 démarre.
	while (Boss->GetBossState() == EBSBossState::Stunned || Boss->GetBossState() == EBSBossState::Transition)
	{
		Boss->StepBoss(BSBossWaveWorldTest::Step);
	}
	const float Max = Boss->GetMaxHealth();
	Boss->ReceiveHeroHit(BSBossWaveWorldTest::HeroHit(Boss, Max * 10.f));
	TestTrue(TEXT("Pas de saut de phase : PV au seuil, boss vivant"), !Boss->IsDead() && Boss->GetHealth() > 0.f);
	for (int32 i = 0; i < 60 * 10 && Boss->GetBossPhase() < 2; ++i)
	{
		Boss->StepBoss(BSBossWaveWorldTest::Step);
	}
	TestEqual(TEXT("Phase 2"), Boss->GetBossPhase(), 2);
	TestEqual(TEXT("Invulnérable pendant le changement de phase"), Boss->ReceiveHeroHit(BSBossWaveWorldTest::HeroHit(Boss, 50.f)), 0);

	// Act 3 : on l'achève (l'armure ralentit, ne bloque pas).
	for (int32 i = 0; i < 60 * 60 && !Boss->IsDead(); ++i)
	{
		Boss->StepBoss(BSBossWaveWorldTest::Step);
		if (i % 10 == 0)
		{
			Boss->ReceiveHeroHit(BSBossWaveWorldTest::HeroHit(Boss, Max));
		}
	}
	TestTrue(TEXT("Le Contremaître meurt"), Boss->IsDead());
	TestTrue(TEXT("Plus aucune zone au sol après sa mort"), Boss->Zones.IsEmpty());
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FBSWaveMatchLoopTest, "BestSlayer.Waves.World.MatchLoop", BSBossWaveWorldTest::Flags)
bool FBSWaveMatchLoopTest::RunTest(const FString& Parameters)
{
	// Arrange : directeur au centre, au sol ; héros au centre ; les 3 ennemis et le Contremaître en classes C++.
	BSBossWaveWorldTest::FScopedGame Scoped(FVector::ZeroVector);
	if (!TestTrue(TEXT("Partie de test prête (monde, héros, JSON)"), Scoped.IsReady()))
	{
		return false;
	}
	UWorld* World = Scoped.World;
	const FTransform Center(FRotator::ZeroRotator, FVector::ZeroVector);
	ABSWaveDirector* Director = World->SpawnActorDeferred<ABSWaveDirector>(ABSWaveDirector::StaticClass(), Center);
	if (!TestNotNull(TEXT("Directeur"), Director))
	{
		return false;
	}
	Director->EnemyClasses = {{TEXT("faucheur"), ABSFaucheur::StaticClass()}, {TEXT("petard"), ABSPetard::StaticClass()},
		{TEXT("tank"), ABSTank::StaticClass()}, {TEXT("tireur"), ABSTireur::StaticClass()}};
	Director->BossClass = ABSContremaitre::StaticClass();
	Director->Seed = 3;
	Director->FinishSpawning(Center);

	// Act : la partie avance jusqu'au boss. Les ennemis ne bougent pas : les vagues 1 et 2 finissent à l'horloge ;
	// la vague finale doit être nettoyée (règle de wave_manager.gd) : passé wave_duration, le test retire ses ennemis.
	TSet<TWeakObjectPtr<ABSEnemyBase>> Seen;
	int32 Spawned = 0;
	bool bPetardTooEarly = false;
	bool bTankTooEarly = false;
	bool bSpawnTooClose = false;
	bool bSpawnOutside = false;
	bool bFinalHeldByEnemies = false;
	int32 FinalSteps = 0;
	const float Half = 27.f * 100.f;
	for (int32 i = 0; i < 60 * 60 * 10 && Director->GetMatchPhase() != EBSMatchPhase::Boss; ++i)
	{
		Director->StepMatch(BSBossWaveWorldTest::Step);
		const int32 Wave = Director->GetCurrentWave();
		for (TActorIterator<ABSEnemyBase> It(World); It; ++It)
		{
			if (Seen.Contains(*It))
			{
				continue;
			}
			Seen.Add(*It);
			++Spawned;
			bPetardTooEarly |= It->IsA<ABSPetard>() && Wave < 2;
			bTankTooEarly |= It->IsA<ABSTank>() && Wave < 3;
			const FVector P = It->GetActorLocation();
			bSpawnTooClose |= FVector::Dist2D(P, Scoped.Hero->GetActorLocation()) < 7.9f * 100.f;
			bSpawnOutside |= FMath::Abs(P.X) > Half + 1.f || FMath::Abs(P.Y) > Half + 1.f;
		}
		if (Wave == Director->GetFinalWave() && Director->GetMatchPhase() == EBSMatchPhase::Wave && ++FinalSteps > 70 * 60)
		{
			bFinalHeldByEnemies = true; // toujours en vague finale après wave_duration : l'horloge ne la termine pas
			for (TActorIterator<ABSEnemyBase> It(World); It; ++It)
			{
				It->Destroy();
			}
		}
	}

	// Assert : 3 vagues, ennemis débloqués vague par vague, jamais collés au héros ni hors de l'arène, puis le boss.
	TestEqual(TEXT("Le boss arrive"), Director->GetMatchPhase(), EBSMatchPhase::Boss);
	TestEqual(TEXT("Après la vague finale"), Director->GetCurrentWave(), Director->GetFinalWave());
	TestTrue(FString::Printf(TEXT("Des ennemis sont sortis (%d)"), Spawned), Spawned > 0);
	TestTrue(TEXT("La vague finale se gagne en tuant tout, pas à l'horloge"), bFinalHeldByEnemies);
	TestFalse(TEXT("Pétard pas avant la vague 2"), bPetardTooEarly);
	TestFalse(TEXT("Tank pas avant la vague 3"), bTankTooEarly);
	TestFalse(TEXT("Aucune apparition à moins de spawn_min_distance du héros"), bSpawnTooClose);
	TestFalse(TEXT("Aucune apparition hors de l'arène"), bSpawnOutside);

	ABSBossBase* Boss = nullptr;
	for (TActorIterator<ABSBossBase> It(World); It; ++It)
	{
		Boss = *It;
	}
	if (!TestNotNull(TEXT("Contremaître apparu"), Boss))
	{
		return false;
	}
	TestTrue(TEXT("Boss final de la tranche"), Boss->bFinalBoss);
	TestFalse(TEXT("Minuteur de phase éteint (choix du 2026-12-21)"), Boss->bAllowPhaseTimer);
	const float Feet = Boss->GetActorLocation().Z - Boss->GetCapsuleComponent()->GetScaledCapsuleHalfHeight();
	TestTrue(FString::Printf(TEXT("Boss posé au sol (pieds à %.1f cm)"), Feet), FMath::Abs(Feet) < 20.f);

	// Act 2 : le boss meurt, la partie est gagnée et le combat se fige.
	for (int32 i = 0; i < 60 * 120 && Director->GetMatchPhase() == EBSMatchPhase::Boss; ++i)
	{
		Boss->StepBoss(BSBossWaveWorldTest::Step);
		if (i % 10 == 0)
		{
			Boss->ReceiveHeroHit(BSBossWaveWorldTest::HeroHit(Boss, Boss->GetMaxHealth()));
		}
		Director->StepMatch(BSBossWaveWorldTest::Step);
	}
	TestEqual(TEXT("Victoire à la mort du boss"), Director->GetMatchPhase(), EBSMatchPhase::Victory);
	for (TActorIterator<ABSEnemyBase> It(World); It; ++It)
	{
		TestFalse(TEXT("Ennemis figés après la victoire"), It->IsActorTickEnabled());
	}
	return true;
}

#endif
