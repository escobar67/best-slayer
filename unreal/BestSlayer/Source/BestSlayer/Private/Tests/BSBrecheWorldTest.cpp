// Brèche dans un vrai monde Unreal (Unreal seulement, pas en cloud) : les remparts traversent les corps, s'arrêtent au
// décor, et le bélier passe la meute mais bute sur un mur. C'est ce que le monde factice du cloud ne peut pas prouver.

#include "Misc/AutomationTest.h"

#if WITH_DEV_AUTOMATION_TESTS

#include "Combat/BSEnemyHit.h"
#include "Components/BoxComponent.h"
#include "Components/CapsuleComponent.h"
#include "Engine/Engine.h"
#include "Engine/World.h"
#include "GameFramework/Character.h"
#include "Hero/Breche/BSBrecheCharacter.h"
#include "Hero/Breche/BSBrecheComponent.h"

namespace BSBrecheWorldTest
{
	/** Monde de jeu jetable, détruit à la fin du test (même principe que BSHeroCombatWorldTest). */
	struct FBrecheScopedWorld
	{
		UWorld* World = nullptr;
		ABSBrecheCharacter* Hero = nullptr;

		FBrecheScopedWorld()
		{
			World = UWorld::CreateWorld(EWorldType::Game, false, TEXT("BSBrecheWorldTest"));
			FWorldContext& Context = GEngine->CreateNewWorldContext(EWorldType::Game);
			Context.SetCurrentWorld(World);
			World->InitializeActorsForPlay(FURL());
			World->BeginPlay();
			World->SetBegunPlay(true);
			Hero = World->SpawnActor<ABSBrecheCharacter>(FVector(0, 0, 100), FRotator::ZeroRotator, BrecheSpawnParams());
		}

		~FBrecheScopedWorld()
		{
			GEngine->DestroyWorldContext(World);
			World->DestroyWorld(false);
		}

		static FActorSpawnParameters BrecheSpawnParams()
		{
			FActorSpawnParameters Params;
			Params.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
			return Params;
		}

		bool IsReady() const { return Hero && Hero->Breche && Hero->Breche->IsConfigured(); }

		ACharacter* AddEnemy(double X)
		{
			ACharacter* Enemy = World->SpawnActor<ACharacter>(FVector(X, 0, 100), FRotator::ZeroRotator, BrecheSpawnParams());
			if (Enemy)
			{
				Enemy->Tags.Add(TEXT("Enemy"));
			}
			return Enemy;
		}

		/** Mur du décor (type WorldStatic) en travers de l'axe +X. */
		void AddWall(double X)
		{
			AActor* Wall = World->SpawnActor<AActor>(FVector::ZeroVector, FRotator::ZeroRotator, BrecheSpawnParams());
			UBoxComponent* Box = NewObject<UBoxComponent>(Wall);
			Box->SetBoxExtent(FVector(20, 1000, 400));
			Box->SetCollisionProfileName(TEXT("BlockAll"));
			Wall->SetRootComponent(Box);
			Box->SetRelativeLocation(FVector(X, 0, 100));
			Box->RegisterComponent();
		}

		/** Écoute touches et événements, puis avance de N ticks. */
		void BrecheListen()
		{
			Hero->Breche->OnHitLanded.AddLambda([this](const FBSBrecheHitInfo& Info) { Touched.Add(Info.Target.Get()); });
			Hero->Breche->OnBrecheEvent.AddLambda([this](const FBSBrecheEventInfo& Info) { Kinds.Add(Info.Kind); });
		}
		void Run(int32 Ticks)
		{
			for (int32 I = 0; I < Ticks; ++I)
			{
				Hero->Breche->StepSimulation();
			}
		}
		int32 HitsOn(const AActor* Target) const
		{
			int32 N = 0;
			for (const AActor* A : Touched) { N += A == Target ? 1 : 0; }
			return N;
		}

		TArray<const AActor*> Touched;
		TArray<EBSBrecheEventKind> Kinds;
	};
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FBSBrecheWorldPierceTest, "BestSlayer.Breche.World.RempartsPierceBodies",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)

bool FBSBrecheWorldPierceTest::RunTest(const FString& Parameters)
{
	// Arrange : deux ennemis l'un derrière l'autre
	BSBrecheWorldTest::FBrecheScopedWorld W;
	if (!W.IsReady())
	{
		AddError(TEXT("Brèche non configurée"));
		return false;
	}
	const ACharacter* Near = W.AddEnemy(300);
	const ACharacter* Far = W.AddEnemy(450);
	W.BrecheListen();

	// Act : garde puis lancer des deux remparts
	W.Hero->Breche->SetAimYaw(0.f);
	W.Hero->Breche->PressSkill();
	W.Run(2);
	W.Hero->Breche->PressSkill();
	W.Run(40);

	// Assert
	TestEqual(TEXT("Premier corps touché une fois"), W.HitsOn(Near), 1);
	TestEqual(TEXT("Le corps de devant ne sert pas de mur"), W.HitsOn(Far), 1);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FBSBrecheWorldWallTest, "BestSlayer.Breche.World.RempartsStopAtDecor",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)

bool FBSBrecheWorldWallTest::RunTest(const FString& Parameters)
{
	// Arrange : un mur entre le héros et l'ennemi
	BSBrecheWorldTest::FBrecheScopedWorld W;
	if (!W.IsReady())
	{
		AddError(TEXT("Brèche non configurée"));
		return false;
	}
	W.AddWall(200);
	const ACharacter* Hidden = W.AddEnemy(400);
	W.BrecheListen();

	// Act
	W.Hero->Breche->SetAimYaw(0.f);
	W.Hero->Breche->PressSkill();
	W.Run(2);
	W.Hero->Breche->PressSkill();
	W.Run(40);

	// Assert
	TestTrue(TEXT("Le lancer est bien parti"), W.Kinds.Contains(EBSBrecheEventKind::SkillThrow));
	TestEqual(TEXT("Personne n'est touché derrière un mur"), W.HitsOn(Hidden), 0);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FBSBrecheWorldPassTest, "BestSlayer.Breche.World.HeroWalksThroughEnemies",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)

bool FBSBrecheWorldPassTest::RunTest(const FString& Parameters)
{
	// Arrange
	BSBrecheWorldTest::FBrecheScopedWorld W;
	if (!W.IsReady())
	{
		AddError(TEXT("Brèche non configurée"));
		return false;
	}
	W.AddEnemy(150);
	W.AddWall(600);

	// Act : déplacement balayé, comme celui du mouvement de personnage
	FHitResult Body;
	W.Hero->AddActorWorldOffset(FVector(300, 0, 0), true, &Body);
	const double AfterBody = W.Hero->GetActorLocation().X;
	FHitResult Decor;
	W.Hero->AddActorWorldOffset(FVector(600, 0, 0), true, &Decor);

	// Assert
	TestFalse(TEXT("Un ennemi ne bloque pas le héros"), Body.bBlockingHit);
	TestTrue(TEXT("Il est passé au travers"), FMath::IsNearlyEqual(AfterBody, 300.0, 1.0));
	TestTrue(TEXT("Le décor l'arrête"), Decor.bBlockingHit && W.Hero->GetActorLocation().X < 600.0);
	return true;
}

#endif
