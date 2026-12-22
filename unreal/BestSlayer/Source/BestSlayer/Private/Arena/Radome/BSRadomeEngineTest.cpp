// Acteur du Radôme dans le vrai moteur : lecture des JSON, collisions, points de jeu, reconstruction. PC seulement.
// Lancer : UnrealEditor-Cmd.exe "<abs>/BestSlayer.uproject" -ExecCmds="Automation RunTests BestSlayer.Arena.Radome; Quit" -unattended -nullrhi -stdout

#include "Arena/BSArenaLayout.h"
#include "Arena/Radome/BSRadomeArenaActor.h"
#include "Arena/Radome/BSRadomeDecor.h"
#include "Arena/Radome/BSRadomeLayout.h"
#include "CollisionQueryParams.h"
#include "CollisionShape.h"
#include "Components/BoxComponent.h"
#include "Engine/Engine.h"
#include "Engine/HitResult.h"
#include "Engine/World.h"
#include "Misc/AutomationTest.h"

#if WITH_DEV_AUTOMATION_TESTS

namespace BSRadomeEngineTest
{
	constexpr EAutomationTestFlags RadomeEngineFlags = EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter;
	/** Capsule du héros (player.tscn), cm. */
	constexpr float RadomeHeroRadius = 38.f;
	constexpr float RadomeHeroHalfHeight = 90.f;

	int32 CountBoxes(const AActor* Actor)
	{
		TArray<UBoxComponent*> Boxes;
		Actor->GetComponents<UBoxComponent>(Boxes);
		return Boxes.Num();
	}
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FBSRadomeSameSpaceTest, "BestSlayer.Arena.Radome.SameSpaceAsFonderie", BSRadomeEngineTest::RadomeEngineFlags)
bool FBSRadomeSameSpaceTest::RunTest(const FString& Parameters)
{
	const FVector Point(3.0, 1.5, -7.0);
	TestTrue(TEXT("même conversion Godot vers Unreal que la Fonderie"),
		BSRadomeSpace::ToUnreal(Point).Equals(BSArenaSpace::ToUnreal(Point), 1e-3));
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FBSRadomeEngineCollisionTest, "BestSlayer.Arena.Radome.EngineCollisions", BSRadomeEngineTest::RadomeEngineFlags)
bool FBSRadomeEngineCollisionTest::RunTest(const FString& Parameters)
{
	using namespace BSRadomeEngineTest;
	UWorld* TestWorld = UWorld::CreateWorld(EWorldType::Game, false, TEXT("BSRadomeTest"));
	FWorldContext& Context = GEngine->CreateNewWorldContext(EWorldType::Game);
	Context.SetCurrentWorld(TestWorld);
	TestWorld->InitializeActorsForPlay(FURL());

	ABSRadomeArenaActor* Arena = TestWorld->SpawnActor<ABSRadomeArenaActor>();
	TestWorld->Tick(LEVELTICK_All, 1.f / 60.f);
	if (TestTrue(TEXT("le Radôme se construit depuis les JSON"), Arena && Arena->IsBuilt()))
	{
		const FBSRadomeLayout& L = Arena->GetLayout();
		const FCollisionShape Hero = FCollisionShape::MakeCapsule(RadomeHeroRadius, RadomeHeroHalfHeight);
		const FCollisionQueryParams Query(TEXT("BSRadomeTest"));
		auto SweepHero = [&](const FVector& From, const FVector& To, FHitResult& OutHit)
		{
			return TestWorld->SweepSingleByChannel(OutHit, From, To, FQuat::Identity, ECC_Pawn, Hero, Query);
		};
		const FVector Walk(0.0, 0.0, RadomeHeroHalfHeight + 5.0);
		const FVector OverBlocks(0.0, 0.0, RadomeHeroHalfHeight + 160.0);

		// muret : 16 directions, au-dessus des blocs bas ; l'arrêt suit le rayon jouable (facettes : ± 25 cm)
		for (int32 i = 0; i < 16; ++i)
		{
			const FVector2D Flat = BSRadomeSpace::Dir(i * 22.5);
			const FVector Way = BSRadomeSpace::DirToUnreal(FVector(Flat.X, 0.0, Flat.Y));
			FHitResult Hit;
			if (TestTrue(FString::Printf(TEXT("le muret arrête le héros à %.1f°"), i * 22.5),
				SweepHero(OverBlocks, OverBlocks + Way * (L.PlayRadius * 100.0 + 600.0), Hit)))
			{
				const double Stop = FVector::DotProduct(Hit.Location, Way);
				TestTrue(FString::Printf(TEXT("arrêt au contact du muret (%.0f cm)"), Stop),
					FMath::Abs(Stop - (L.PlayRadius * 100.0 - RadomeHeroRadius)) < 25.0);
			}
		}
		// sol
		FHitResult Ground;
		TestTrue(TEXT("le sol porte le héros au centre"), SweepHero(FVector(0.0, 0.0, 300.0), FVector(0.0, 0.0, -100.0), Ground)
			&& FMath::IsNearlyEqual(Ground.Location.Z, static_cast<double>(RadomeHeroHalfHeight), 2.0));
		// blocs et îlots : arrêtent le héros au sol, laissent passer un saut
		auto CheckObstacle = [&](const FString& Label, const FVector2D& Pos)
		{
			const FVector Center = BSRadomeSpace::ToUnreal(FVector(Pos.X, 0.0, Pos.Y));
			const FVector Side = Center.GetSafeNormal2D() * 350.0;
			FHitResult Hit;
			TestTrue(FString::Printf(TEXT("%s arrête le héros au sol"), *Label), SweepHero(Center - Side + Walk, Center + Walk, Hit));
			FHitResult Above;
			TestFalse(FString::Printf(TEXT("%s se franchit d'un saut"), *Label), SweepHero(Center - Side + OverBlocks, Center + OverBlocks, Above));
		};
		for (const FBSRadomeBarrier& Block : L.Barriers)
		{
			CheckObstacle(TEXT("bloc jersey"), Block.Pos);
		}
		for (const FBSRadomeIsland& Island : L.Islands)
		{
			CheckObstacle(Island.Kind, Island.Pos);
		}
		// points de jeu : dans la piste, au sol, libres
		TestEqual(TEXT("portes des vagues"), Arena->GetGatePoints().Num(), L.GatePoints.Num());
		TestTrue(TEXT("au moins un départ de héros"), Arena->GetHeroStarts().Num() > 0);
		TestTrue(TEXT("le héros regarde le nord (dôme)"), Arena->GetHeroStart().GetUnitAxis(EAxis::X).Equals(FVector(1.0, 0.0, 0.0), 1e-3));
		TArray<FVector> Points = Arena->GetGatePoints();
		Points.Append(Arena->GetEnemySpawns());
		for (const FVector& Point : Points)
		{
			TestTrue(TEXT("apparition au sol dans la piste"), Point.Size2D() < Arena->GetPlayRadiusCm() && FMath::IsNearlyZero(Point.Z, 1.0));
			TestFalse(TEXT("apparition libre"), TestWorld->OverlapBlockingTestByChannel(Point + Walk, FQuat::Identity, ECC_Pawn, Hero, Query));
		}
		// le boss rejoint le centre tout droit, corps de 2,55 m
		const FVector Door = Arena->GetBossDoor().GetLocation();
		const FCollisionShape BossBody = FCollisionShape::MakeSphere(L.BossBodyRadius * 100.f);
		const FVector BossLift(0.0, 0.0, L.BossBodyRadius * 100.0 + 5.0);
		FHitResult BossHit;
		TestFalse(TEXT("le boss marche droit de sa porte au centre"),
			TestWorld->SweepSingleByChannel(BossHit, Door + BossLift, BossLift, FQuat::Identity, ECC_Pawn, BossBody, Query));
		// reconstruire ne laisse aucun double
		const int32 Before = CountBoxes(Arena);
		Arena->Rebuild();
		TestEqual(TEXT("reconstruction sans boîte en double"), CountBoxes(Arena), Before);
	}

	GEngine->DestroyWorldContext(TestWorld);
	TestWorld->DestroyWorld(false);
	return true;
}

#endif
