// Acteur de la Cour dans le vrai moteur : lecture des JSON, collisions, points de jeu, graine. PC seulement.
// Lancer : UnrealEditor-Cmd.exe "<abs>/BestSlayer.uproject" -ExecCmds="Automation RunTests BestSlayer.Arena.Cour; Quit" -unattended -nullrhi -stdout

#include "Arena/BSArenaStage.h"
#include "Arena/Cour/BSCourArenaActor.h"
#include "CollisionQueryParams.h"
#include "CollisionShape.h"
#include "Components/BoxComponent.h"
#include "Components/PrimitiveComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/Engine.h"
#include "Engine/HitResult.h"
#include "Engine/StaticMesh.h"
#include "Engine/World.h"
#include "Misc/AutomationTest.h"

#if WITH_DEV_AUTOMATION_TESTS

namespace BSCourEngineTest
{
	constexpr EAutomationTestFlags CourEngineFlags = EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter;
	/** Capsule du héros (player.tscn), cm. */
	constexpr float CourHeroRadius = 38.f;
	constexpr float CourHeroHalfHeight = 90.f;

	int32 CountPrimitives(const AActor* Actor)
	{
		TArray<UPrimitiveComponent*> Found;
		Actor->GetComponents<UPrimitiveComponent>(Found);
		return Found.Num();
	}
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FBSCourEngineCollisionTest, "BestSlayer.Arena.Cour.EngineCollisions", BSCourEngineTest::CourEngineFlags)
bool FBSCourEngineCollisionTest::RunTest(const FString& Parameters)
{
	using namespace BSCourEngineTest;
	UWorld* TestWorld = UWorld::CreateWorld(EWorldType::Game, false, TEXT("BSCourTest"));
	FWorldContext& Context = GEngine->CreateNewWorldContext(EWorldType::Game);
	Context.SetCurrentWorld(TestWorld);
	TestWorld->InitializeActorsForPlay(FURL());

	for (const TCHAR* const Map : {TEXT("cour"), TEXT("cour_jour"), TEXT("astres_morts")})
	{
		const FString Label(Map);
		const FBSArenaStage Stage = BSArenaStage::FindOrSpawn(*TestWorld, Label, 12);
		ABSCourArenaActor* Arena = Cast<ABSCourArenaActor>(Stage.Actor.Get());
		TestWorld->Tick(LEVELTICK_All, 1.f / 60.f);
		if (!TestTrue(Label + TEXT(" se construit depuis les JSON"), Arena && Arena->IsBuilt() && Stage.MapId == Label))
		{
			continue;
		}
		for (const FString& Error : Arena->GetBuildErrors())
		{
			AddError(Label + TEXT(" : ") + Error);
		}
		// rien de construit ne s'enregistre dans la carte : rechargée, elle aurait son décor et ses lumières en double
		TArray<UPrimitiveComponent*> Pieces;
		Arena->GetComponents<UPrimitiveComponent>(Pieces);
		int32 Saved = 0, Skies = 0;
		for (const UPrimitiveComponent* Piece : Pieces)
		{
			Saved += Piece->ComponentHasTag(TEXT("CourConstruite")) && !Piece->HasAnyFlags(RF_Transient) ? 1 : 0;
			Skies += Piece->ComponentHasTag(TEXT("CielPeint")) ? 1 : 0;
		}
		TestEqual(Label + TEXT(" : rien de construit dans la carte"), Saved, 0);
		TestTrue(Label + TEXT(" : un seul ciel, celui que la Nuit Néon assombrit"), Skies <= 1);
		// décor Nanite : aucun morceau fabriqué n'est resté en arrière du code, et chacun a vraiment ses données Nanite
		if (Arena->GetNanitePieces() == 0)
		{
			AddInfo(Label + TEXT(" : aucun maillage Nanite, lancer build_cour.py"));
		}
		else
		{
			TestEqual(Label + TEXT(" : tout le décor fixe est en Nanite"), Arena->GetClassicPieces(), 0);
		}
		int32 NoNanite = 0;
		for (const UPrimitiveComponent* Piece : Pieces)
		{
			const UStaticMeshComponent* Fixed = Cast<UStaticMeshComponent>(Piece);
			if (Fixed && Fixed->GetName().StartsWith(TEXT("Nanite")))
			{
				NoNanite += Fixed->GetStaticMesh() && Fixed->GetStaticMesh()->HasValidNaniteData() ? 0 : 1;
			}
		}
		TestEqual(Label + TEXT(" : maillages sans données Nanite"), NoNanite, 0);
		const FBSCourLayout& L = Arena->GetLayout();
		TestEqual(Label + TEXT(" : sortie du boss transmise à la partie"), static_cast<double>(Stage.BossExitM), Arena->GetBossExitM(), 0.01);
		TestTrue(Label + TEXT(" : le boss a une porte dans la Cour seulement"), (Arena->GetBossExitM() > 5.0) == !L.IsObservatory());
		const FCollisionShape Hero = FCollisionShape::MakeCapsule(CourHeroRadius, CourHeroHalfHeight);
		const FCollisionQueryParams Query(TEXT("BSCourTest"));
		const FVector Lift(0.0, 0.0, CourHeroHalfHeight + 5.0);

		// le sol porte le héros à la hauteur du relief, partout où l'on marche (centre des cases, corps entier libre)
		int32 Wrong = 0, Tested = 0;
		const double Reach = L.InnerHalf() - 1.0;
		for (double X = -Reach; X <= Reach; X += 1.7)
		{
			for (double Z = -Reach; Z <= Reach; Z += 1.7)
			{
				const FVector2D P(X, Z);
				if (!L.IsOpen(P, 0.6))
				{
					continue;
				}
				const FVector Above = BSRadomeSpace::ToUnreal(FVector(X, 4.0, Z));
				FHitResult Hit;
				const bool bHit = TestWorld->LineTraceSingleByObjectType(Hit, Above, Above - FVector(0.0, 0.0, 800.0),
					FCollisionObjectQueryParams(ECC_WorldStatic), Query);
				++Tested;
				// rampes de collision lisses, marches visibles : 12 cm de tolérance
				const bool bGood = bHit && FMath::Abs(Hit.ImpactPoint.Z - L.WalkHeight(P) * 100.0) < 12.0;
				if (!bGood && Wrong < 40)
				{
					AddInfo(FString::Printf(TEXT("%s : écart en (%.1f, %.1f), touché %d à %.1f cm au lieu de %.1f, %s"), *Label, X, Z, bHit ? 1 : 0,
						Hit.ImpactPoint.Z, L.WalkHeight(P) * 100.0, *GetNameSafe(Hit.GetComponent())));
				}
				Wrong += bGood ? 0 : 1;
			}
		}
		TestTrue(FString::Printf(TEXT("%s : sol à la hauteur du relief (%d écarts sur %d)"), *Label, Wrong, Tested), Tested > 200 && Wrong == 0);

		// murs : huit directions, au-dessus des obstacles bas
		for (int32 i = 0; i < 8; ++i)
		{
			const double A = i * UE_DOUBLE_PI / 4.0;
			const FVector Way(FMath::Cos(A), FMath::Sin(A), 0.0);
			const FVector From(0.0, 0.0, 300.0 + CourHeroHalfHeight);
			FHitResult Hit;
			TestTrue(FString::Printf(TEXT("%s : le mur arrête le héros (%d°)"), *Label, i * 45),
				TestWorld->SweepSingleByChannel(Hit, From, From + Way * 6000.0, FQuat::Identity, ECC_Pawn, Hero, Query)
				&& FMath::Max(FMath::Abs(Hit.Location.X), FMath::Abs(Hit.Location.Y)) < Arena->GetPlayHalfCm());
		}

		// départs, apparitions : au sol, libres
		TestTrue(Label + TEXT(" : le héros regarde le nord"), Stage.HeroStart.GetUnitAxis(EAxis::X).Equals(FVector(1.0, 0.0, 0.0), 1e-3));
		TArray<FVector> Points = Arena->GetEnemySpawns();
		for (const FTransform& Start : Arena->GetHeroStarts())
		{
			Points.Add(Start.GetLocation());
		}
		for (const FVector& Point : Points)
		{
			TestFalse(Label + TEXT(" : départ libre"), TestWorld->OverlapBlockingTestByChannel(Point + Lift, FQuat::Identity, ECC_Pawn, Hero, Query));
		}
		const FVector Door = Arena->GetBossDoor().GetLocation();
		TestFalse(Label + TEXT(" : place du boss libre"), TestWorld->OverlapBlockingTestByChannel(Door + FVector(0.0, 0.0, 275.0), FQuat::Identity,
			ECC_Pawn, FCollisionShape::MakeSphere(250.f), Query));

		// graine : reconstruire ne laisse aucun double, le relief change
		const int32 Before = CountPrimitives(Arena);
		Arena->Rebuild();
		TestEqual(Label + TEXT(" : reconstruction sans double"), CountPrimitives(Arena), Before);
		const uint64 Relief = L.ReliefSeed;
		const int32 Seed = Arena->MatchSeed;
		Arena->SetMatchSeed(Seed + 13);
		TestTrue(Label + TEXT(" : relief tiré de la graine"), L.IsObservatory() || Arena->GetLayout().ReliefSeed != Relief);
		Arena->SetMatchSeed(Seed);
		TestEqual(Label + TEXT(" : revenir à la graine rend le même nombre de pièces"), CountPrimitives(Arena), Before);

		// autres parties : la place et la sortie du boss restent libres dans le vrai monde
		for (const int32 Other : {1, 2, 3, 5, 8, 21, 34, 55})
		{
			Arena->SetMatchSeed(Other);
			TestTrue(FString::Printf(TEXT("%s, graine %d : construite sans erreur"), *Label, Other), Arena->IsBuilt() && Arena->GetBuildErrors().Num() == 0);
			const FVector Fight = Arena->GetBossDoor().GetLocation() + FVector(0.0, 0.0, 275.0);
			TestFalse(FString::Printf(TEXT("%s, graine %d : place du boss libre"), *Label, Other), TestWorld->OverlapBlockingTestByChannel(Fight,
				FQuat::Identity, ECC_Pawn, FCollisionShape::MakeSphere(250.f), Query));
		}
	}

	GEngine->DestroyWorldContext(TestWorld);
	TestWorld->DestroyWorld(false);
	return true;
}

#endif
