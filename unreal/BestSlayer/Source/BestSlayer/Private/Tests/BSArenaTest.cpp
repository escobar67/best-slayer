// Tests de La Fonderie dans Unreal : la forme lue est celle des JSON du jeu Godot, les règles de circulation tiennent
// (passages, apparitions dégagées, tout est accessible), et les collisions du vrai moteur arrêtent le héros là où il faut.
// Lancer : UnrealEditor-Cmd.exe "<abs>/BestSlayer.uproject" -ExecCmds="Automation RunTests BestSlayer.Arena; Quit" -unattended -nullrhi -stdout

#include "Arena/BSArenaActor.h"
#include "Arena/BSArenaStage.h"
#include "Arena/BSArenaLayout.h"
#include "Data/BSGameDataLoader.h"
#include "Data/BSGameDataSubsystem.h"
#include "Dom/JsonObject.h"
#include "Engine/Engine.h"
#include "Engine/World.h"
#include "Misc/AutomationTest.h"

#if WITH_DEV_AUTOMATION_TESTS

namespace BSArenaTest
{
	constexpr EAutomationTestFlags Flags = EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter;

	/** Rayons de collision du jeu Godot (m) : héros (player.tscn), ennemi de base (enemy.tscn), Contremaître. */
	constexpr float HeroRadius = 0.38f;
	constexpr float EnemyRadius = 0.45f;
	constexpr float BossRadius = 2.55f;

	bool LoadFonderie(FAutomationTestBase& Test, FBSArenaLayout& Out)
	{
		TArray<FString> Errors;
		const bool bOk = FBSArenaLayoutLoader::Load(UBSGameDataSubsystem::ResolveDataDirectory(), TEXT("fonderie"), Out, Errors);
		for (const FString& E : Errors)
		{
			Test.AddError(E);
		}
		return Test.TestTrue(TEXT("arena_fonderie.json et arena_maps.json se lisent en entier"), bOk);
	}

	TSharedPtr<FJsonObject> Raw(FAutomationTestBase& Test, const TCHAR* File)
	{
		TArray<FString> Errors;
		TSharedPtr<FJsonObject> Obj = FBSGameDataLoader::ReadJsonFile(UBSGameDataSubsystem::ResolveDataDirectory() / File, Errors);
		Test.TestTrue(FString::Printf(TEXT("%s se lit"), File), Obj.IsValid());
		return Obj;
	}
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FBSArenaLayoutMatchesJsonTest, "BestSlayer.Arena.LayoutMatchesJson", BSArenaTest::Flags)
bool FBSArenaLayoutMatchesJsonTest::RunTest(const FString& Parameters)
{
	FBSArenaLayout L;
	if (!BSArenaTest::LoadFonderie(*this, L))
	{
		return false;
	}
	const TSharedPtr<FJsonObject> Arena = BSArenaTest::Raw(*this, TEXT("arena_fonderie.json"));
	const TSharedPtr<FJsonObject> Maps = BSArenaTest::Raw(*this, TEXT("arena_maps.json"));
	if (!Arena || !Maps)
	{
		return false;
	}
	TestEqual(TEXT("half"), L.Half, static_cast<float>(Arena->GetNumberField(TEXT("half"))));
	TestEqual(TEXT("wall.height"), L.WallHeight, static_cast<float>(Arena->GetObjectField(TEXT("wall"))->GetNumberField(TEXT("height"))));
	TestEqual(TEXT("wall.thickness"), L.WallThickness, static_cast<float>(Arena->GetObjectField(TEXT("wall"))->GetNumberField(TEXT("thickness"))));

	const TArray<TSharedPtr<FJsonValue>>& Plinths = Arena->GetArrayField(TEXT("plinths"));
	if (TestEqual(TEXT("nombre de socles"), L.Plinths.Num(), Plinths.Num()))
	{
		for (int32 i = 0; i < Plinths.Num(); ++i)
		{
			const TSharedPtr<FJsonObject> P = Plinths[i]->AsObject();
			TestEqual(TEXT("socle x"), L.Plinths[i].Pos.X, P->GetArrayField(TEXT("pos"))[0]->AsNumber());
			TestEqual(TEXT("socle z"), L.Plinths[i].Pos.Y, P->GetArrayField(TEXT("pos"))[1]->AsNumber());
			TestEqual(TEXT("socle rayon"), L.Plinths[i].Radius, static_cast<float>(P->GetNumberField(TEXT("radius"))));
			TestEqual(TEXT("socle hauteur"), L.Plinths[i].Height, static_cast<float>(P->GetNumberField(TEXT("height"))));
		}
	}
	const TArray<TSharedPtr<FJsonValue>>& Items = Arena->GetObjectField(TEXT("islands"))->GetArrayField(TEXT("items"));
	if (TestEqual(TEXT("nombre d'îlots"), L.Islands.Num(), Items.Num()))
	{
		for (int32 i = 0; i < Items.Num(); ++i)
		{
			const TSharedPtr<FJsonObject> I = Items[i]->AsObject();
			TestEqual(TEXT("îlot sorte"), L.Islands[i].Kind, I->GetStringField(TEXT("kind")));
			TestEqual(TEXT("îlot hauteur"), L.Islands[i].Size.Y, I->GetArrayField(TEXT("size"))[1]->AsNumber());
			TestEqual(TEXT("îlot rotation"), L.Islands[i].RotDeg, static_cast<float>(I->GetNumberField(TEXT("rot_deg"))));
		}
	}
	const TSharedPtr<FJsonObject> Over = Maps->GetObjectField(TEXT("maps"))->GetObjectField(TEXT("fonderie"))->GetObjectField(TEXT("arena_overrides"));
	TestEqual(TEXT("points d'apparition"), L.GatePoints.Num(), Over->GetArrayField(TEXT("gate_points")).Num());
	TestEqual(TEXT("demi-côté du gameplay"), L.GameplayHalf, static_cast<float>(Over->GetNumberField(TEXT("arena_half_size"))));
	// même découpe des arcades que fonderie_decor.gd > bay_count (6 travées de 8 m à half = 24)
	TestEqual(TEXT("travées par côté"), L.BayCount(), 6);
	TestEqual(TEXT("feux de forge par côté"), L.ForgeX.Num(), 2);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FBSArenaSpaceTest, "BestSlayer.Arena.Coordinates", BSArenaTest::Flags)
bool FBSArenaSpaceTest::RunTest(const FString& Parameters)
{
	TestEqual(TEXT("nord de Godot (-z) = +X d'Unreal"), BSArenaSpace::ToUnreal(FVector(0, 0, -1)), FVector(100, 0, 0));
	TestEqual(TEXT("est de Godot (+x) = +Y d'Unreal"), BSArenaSpace::ToUnreal(FVector(1, 0, 0)), FVector(0, 100, 0));
	TestEqual(TEXT("haut de Godot (+y) = +Z d'Unreal"), BSArenaSpace::ToUnreal(FVector(0, 1, 0)), FVector(0, 0, 100));
	TestTrue(TEXT("côté 2 = mur nord"), BSArenaSpace::SidePointGodot(2, 24.f, FVector::ZeroVector).Equals(FVector(0, 0, -24), 1e-3));
	TestTrue(TEXT("côté 1 = mur est"), BSArenaSpace::SidePointGodot(1, 24.f, FVector::ZeroVector).Equals(FVector(24, 0, 0), 1e-3));
	TestTrue(TEXT("côté 0 : x local le long du mur sud"), BSArenaSpace::SidePointGodot(0, 24.f, FVector(5, 0, 0)).Equals(FVector(5, 0, 24), 1e-3));
	const FVector Moon = BSArenaSpace::GodotLightDirectionToUnreal(FVector(-50, 35, 0));
	TestTrue(TEXT("la lune éclaire vers le bas (sin 50°)"), FMath::IsNearlyEqual(static_cast<double>(Moon.Z), -FMath::Sin(FMath::DegreesToRadians(50.0)), 1e-3));
	TestTrue(TEXT("lune unitaire"), FMath::IsNearlyEqual(Moon.Size(), 1.0, 1e-4));
	FLinearColor C;
	TestTrue(TEXT("couleur #FF8A3A"), BSArenaSpace::ParseHexColor(TEXT("#FF8A3A"), C));
	TestTrue(TEXT("rouge de #FF8A3A"), FMath::IsNearlyEqual(C.R, 1.f, 1e-3f));
	TestFalse(TEXT("couleur illisible refusée"), BSArenaSpace::ParseHexColor(TEXT("orange"), C));
	TestTrue(TEXT("ombre de la lune à 0,8 de couverture = 1,75°"), FMath::IsNearlyEqual(BSArenaSpace::MoonShadowAngleForCover(0.8f), 1.75f, 1e-3f));
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FBSArenaRulesTest, "BestSlayer.Arena.CirculationRules", BSArenaTest::Flags)
bool FBSArenaRulesTest::RunTest(const FString& Parameters)
{
	FBSArenaLayout L;
	if (!BSArenaTest::LoadFonderie(*this, L))
	{
		return false;
	}
	const FBSArenaNavigation Nav(L);
	const FBSArenaIslandRules& R = L.IslandRules;

	// Îlots : à mi-distance, bas, loin des portes et du départ du héros (règles de arena_fonderie.json > islands)
	for (int32 i = 0; i < L.Islands.Num(); ++i)
	{
		const FBSArenaIsland& I = L.Islands[i];
		const float D = I.Pos.Size();
		TestTrue(FString::Printf(TEXT("îlot %s à mi-distance (%.1f m)"), *I.Kind, D), D >= R.MinCenterDist && D <= R.MaxCenterDist);
		TestTrue(FString::Printf(TEXT("îlot %s bas (%.2f m)"), *I.Kind, I.Size.Y), I.Size.Y <= R.MaxHeight);
		const TArray<FVector2D>& Poly = Nav.GetObstacles()[L.Plinths.Num() + i].Polygon;
		for (const FVector2D& G : L.GatePoints)
		{
			const float Clear = FBSArenaNavigation::SignedDistanceToPolygon(G, Poly);
			TestTrue(FString::Printf(TEXT("îlot %s dégagé de la porte (%.1f, %.1f) : %.2f m"), *I.Kind, G.X, G.Y, Clear), Clear >= R.SpawnClear);
		}
		TestTrue(FString::Printf(TEXT("îlot %s dégagé du départ du héros"), *I.Kind),
			FBSArenaNavigation::SignedDistanceToPolygon(L.HeroStart, Poly) >= R.SpawnClear);
	}

	// Passages : au moins min_passage entre deux obstacles, et entre un obstacle et le muret
	FString Between;
	const float Narrow = Nav.NarrowestPassage(Between);
	AddInfo(FString::Printf(TEXT("Passage le plus étroit : %.2f m (%s)"), Narrow, *Between));
	TestTrue(FString::Printf(TEXT("passages ≥ %.1f m"), R.MinPassage), Narrow >= R.MinPassage);

	// Socles sautables : plus bas que la hauteur du saut du héros (hero_controller.json > jump)
	if (const TSharedPtr<FJsonObject> Hc = BSArenaTest::Raw(*this, TEXT("hero_controller.json")))
	{
		const TSharedPtr<FJsonObject> Jump = Hc->GetObjectField(TEXT("jump"));
		const double V = Jump->GetNumberField(TEXT("velocity"));
		const double G = 9.8 * Jump->GetNumberField(TEXT("gravity_multiplier"));
		const double Apex = V * V / (2.0 * G);
		for (const FBSArenaPlinth& P : L.Plinths)
		{
			TestTrue(FString::Printf(TEXT("socle de %.2f m sautable (sommet du saut %.2f m)"), P.Height, Apex), P.Height < Apex * 0.8);
		}
	}

	// Apparitions : dans la cour, hors des obstacles, et chacune rejoint le départ du héros
	TestTrue(TEXT("héros 9 m au sud, face à la porte (Godot)"), L.HeroStart.Equals(FVector2D(0, 9), 1e-3));
	TestTrue(TEXT("dalles des portes lues dans arena_waves.json"), L.bGateSlabs && L.SlabMinRadius == 18.f);
	for (const FVector2D& G : L.GatePoints)
	{
		TestTrue(FString::Printf(TEXT("porte (%.1f, %.1f) dégagée pour un ennemi"), G.X, G.Y), Nav.Clearance(G) >= BSArenaTest::EnemyRadius);
		float Len = 0.f;
		TestTrue(FString::Printf(TEXT("porte (%.1f, %.1f) → héros accessible"), G.X, G.Y),
			Nav.IsReachable(G, L.HeroStart, BSArenaTest::EnemyRadius, &Len));
		TestTrue(TEXT("détour raisonnable (≤ 1,5 × la ligne droite)"), Len <= 1.5f * FVector2D::Distance(G, L.HeroStart) + 1.f);
	}

	// Aucune poche fermée : tout endroit où l'on tient se rejoint depuis le départ du héros
	TestTrue(TEXT("aucune poche inaccessible au héros"), Nav.UnreachableShare(BSArenaTest::HeroRadius) < 0.001f);
	TestTrue(TEXT("aucune poche inaccessible aux ennemis"), Nav.UnreachableShare(BSArenaTest::EnemyRadius) < 0.001f);

	// Contremaître (rayon 2,55 m) : constat, pas une règle du jeu Godot (il fonce en ligne droite dans le jeu actuel)
	const FVector2D DoorIn(-L.Half + L.BayWidth() * (L.BossDoorBay + 0.5f), 0.f);
	const FVector2D Door = FVector2D(BSArenaSpace::SidePointGodot(L.BossDoorSide, L.Half, FVector(DoorIn.X, 0, -3.f)).X,
		BSArenaSpace::SidePointGodot(L.BossDoorSide, L.Half, FVector(DoorIn.X, 0, -3.f)).Z);
	float BossLen = 0.f;
	const bool bBoss = Nav.IsReachable(Door, L.HeroStart, BSArenaTest::BossRadius, &BossLen);
	AddInfo(FString::Printf(TEXT("Contremaître : porte → départ du héros %s (%.1f m) ; part de la cour inaccessible à sa taille : %.0f %%"),
		bBoss ? TEXT("accessible") : TEXT("bloqué"), BossLen, Nav.UnreachableShare(BSArenaTest::BossRadius) * 100.f));
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FBSArenaCharacterFillTest, "BestSlayer.Arena.CharacterFillPerArena", BSArenaTest::Flags)
bool FBSArenaCharacterFillTest::RunTest(const FString& Parameters)
{
	constexpr float CommonLux = 2.f;
	FBSArenaStage Stage;
	TestEqual(TEXT("arène sans réglage : valeur commune"), Stage.ResolveCharacterFillLux(CommonLux), CommonLux);

	TArray<FString> Errors;
	FBSArenaRenderCalibration Calib;
	TestTrue(TEXT("arena_render.json se lit"), FBSArenaRenderCalibration::Load(FBSArenaRenderCalibration::DefaultPath(), Calib, Errors));
	TestTrue(TEXT("La Fonderie donne sa contre-lumière"), Calib.CharacterFillLux > 0.f);
	FBSArenaRenderCalibration Old;
	TestTrue(TEXT("les réglages sans kit se lisent"), FBSArenaRenderCalibration::Load(FBSArenaRenderCalibration::DefaultPath(), Old, Errors, false));
	TestTrue(TEXT("sans kit : contre-lumière commune"), Old.CharacterFillLux < 0.f);
	TestEqual(TEXT("sans kit : feux d'avant le décor modélisé"), Old.BrazierCdPerEnergy, 12.f);
	TestTrue(TEXT("avec le kit : feux plus doux"), Calib.BrazierCdPerEnergy < Old.BrazierCdPerEnergy);
	Stage.CharacterFillLux = Calib.CharacterFillLux;
	TestEqual(TEXT("la valeur de l'arène l'emporte"), Stage.ResolveCharacterFillLux(CommonLux), Calib.CharacterFillLux);
	Stage.CharacterFillLux = 0.f;
	TestEqual(TEXT("0 lux coupe la contre-lumière de l'arène"), Stage.ResolveCharacterFillLux(CommonLux), 0.f);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FBSArenaCollisionTest, "BestSlayer.Arena.EngineCollisions", BSArenaTest::Flags)
bool FBSArenaCollisionTest::RunTest(const FString& Parameters)
{
	UWorld* World = UWorld::CreateWorld(EWorldType::Game, false, TEXT("BSArenaTest"));
	FWorldContext& Context = GEngine->CreateNewWorldContext(EWorldType::Game);
	Context.SetCurrentWorld(World);
	World->InitializeActorsForPlay(FURL());

	ABSArenaActor* Arena = World->SpawnActor<ABSArenaActor>();
	World->Tick(LEVELTICK_All, 1.f / 60.f);
	const bool bBuilt = TestTrue(TEXT("l'arène se construit depuis les JSON"), Arena && Arena->IsBuilt());
	if (bBuilt)
	{
		const FBSArenaLayout& L = Arena->GetLayout();
		const float R = BSArenaTest::HeroRadius * 100.f, Hh = 90.f;
		const FCollisionShape Capsule = FCollisionShape::MakeCapsule(R, Hh);
		FCollisionQueryParams Q(TEXT("BSArenaTest"));
		auto Sweep = [&](const FVector& From, const FVector& To, FHitResult& Hit)
		{
			return World->SweepSingleByChannel(Hit, From, To, FQuat::Identity, ECC_Pawn, Capsule, Q);
		};
		FHitResult Hit;
		// muret : le héros s'arrête au contact de la face intérieure, dans les 4 directions
		const FVector Center(0, 0, Hh + 5.f);
		const FVector Dirs[4] = {FVector(1, 0, 0), FVector(-1, 0, 0), FVector(0, 1, 0), FVector(0, -1, 0)};
		for (const FVector& D : Dirs)
		{
			// le héros flotte au-dessus des obstacles bas (≤ 1 m) : seul le muret (6 m) peut l'arrêter
			const FVector Lift(0, 0, 150.f);
			const FVector From = Center;
			const FVector To = From + D * (L.Half * 100.f + 500.f);
			FHitResult H;
			if (TestTrue(TEXT("le muret arrête le héros"), Sweep(From + Lift, To + Lift, H)))
			{
				TestTrue(FString::Printf(TEXT("arrêt au contact du muret (%.1f cm)"), FVector::DotProduct(H.Location, D)),
					FMath::IsNearlyEqual(FVector::DotProduct(H.Location, D), static_cast<double>(L.Half * 100.f - R), 2.0));
			}
		}
		// socle : bloque à hauteur de marche, laisse passer au-dessus de son sommet
		if (L.Plinths.Num() > 0)
		{
			const FBSArenaPlinth& P = L.Plinths[0];
			const FVector C = BSArenaSpace::GroundToUnreal(P.Pos);
			const FVector From = C + FVector(-600.f, 0, Hh + 5.f), To = C + FVector(600.f, 0, Hh + 5.f);
			TestTrue(TEXT("le socle bloque le héros au sol"), Sweep(From, To, Hit) && Hit.GetActor() == Arena);
			const FVector Up(0, 0, P.Height * 100.f + 10.f);
			FHitResult Over;
			const bool bOver = Sweep(From + Up, To + Up, Over);
			TestFalse(TEXT("au-dessus du socle, rien n'arrête le héros"), bOver && FVector::Dist2D(Over.Location, C) < P.Radius * 100.f + R + 5.f);
		}
		// îlots : chacun arrête le héros avant son centre
		for (const FBSArenaIsland& I : L.Islands)
		{
			const FVector C = BSArenaSpace::GroundToUnreal(I.Pos, 0.f);
			const FVector From = C * 0.4f + FVector(0, 0, Hh + 5.f);
			FHitResult H;
			TestTrue(FString::Printf(TEXT("l'îlot %s arrête le héros"), *I.Kind), Sweep(From, C + FVector(0, 0, Hh + 5.f), H) && H.Distance < FVector::Dist2D(From, C) - R);
		}
		// points d'apparition au sol, dans la cour
		for (const FVector& G : Arena->GetGatePoints())
		{
			TestTrue(TEXT("apparition dans la cour"), FMath::Abs(G.X) < L.Half * 100.f && FMath::Abs(G.Y) < L.Half * 100.f && FMath::IsNearlyZero(G.Z, 1.0));
		}
	}

	GEngine->DestroyWorldContext(World);
	World->DestroyWorld(false);
	return true;
}

#endif
