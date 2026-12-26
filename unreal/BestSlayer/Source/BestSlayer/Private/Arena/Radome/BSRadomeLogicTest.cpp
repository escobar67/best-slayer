// Tests de la disposition et de la géométrie du Radôme 12 sur les vrais JSON du jeu Godot (mêmes règles que
// tests/unit/levels/radome_layout_test.gd et tests/integration/levels/radome_islands_test.gd).
// Cloud : bash unreal/tools/cloud-tests/run.sh radome
// PC : UnrealEditor-Cmd.exe "<abs>/BestSlayer.uproject" -ExecCmds="Automation RunTests BestSlayer.Arena.Radome; Quit" -unattended -nullrhi -stdout

#include "Arena/Radome/BSRadomeDecor.h"
#include "Arena/Radome/BSRadomeDust.h"
#include "Arena/Radome/BSRadomeLayout.h"
#include "../../Tests/BSTestMacros.h"

#include <array>
#include <cmath>
#include <map>
#include <utility>

#ifdef BS_CLOUD_TESTS
#include "BSRadomeJsonFixture.h"
#else
#include "Hero/Common/BSFlatJsonLoader.h"
#include "Misc/Paths.h"
#endif

#if defined(BS_CLOUD_TESTS) || WITH_DEV_AUTOMATION_TESTS

namespace BSRadomeLogicTest
{
	struct FFixture
	{
		FBSFlatJson Arena;
		FBSFlatJson Maps;
		FBSFlatJson Grade;
		FBSFlatJson Render;
		FBSRadomeLayout Layout;
		TArray<FString> Errors;
		bool bOk = false;
	};

	void LoadJson(FFixture& F)
	{
#ifdef BS_CLOUD_TESTS
		BSRadomeJsonFixture::LoadArena(F.Arena);
		BSRadomeJsonFixture::LoadMaps(F.Maps);
		BSRadomeJsonFixture::LoadGrade(F.Grade);
		BSRadomeJsonFixture::LoadRender(F.Render);
#else
		BSFlatJsonLoader::LoadDataFile(TEXT("arena_radome.json"), F.Arena, F.Errors);
		BSFlatJsonLoader::LoadDataFile(TEXT("arena_maps.json"), F.Maps, F.Errors);
		BSFlatJsonLoader::LoadDataFile(TEXT("arena_grade.json"), F.Grade, F.Errors);
		BSFlatJsonLoader::LoadFile(FPaths::ConvertRelativePathToFull(FPaths::ProjectDir() / TEXT("Data/arena_render_radome.json")), F.Render, F.Errors);
#endif
	}

	/** Disposition des vrais JSON. */
	const FFixture& Real()
	{
		static const FFixture Loaded = []()
		{
			FFixture F;
			LoadJson(F);
			F.bOk = FBSRadomeLayout::Parse(F.Arena, F.Maps, F.Grade, F.Layout, F.Errors) && F.Errors.Num() == 0;
			return F;
		}();
		return Loaded;
	}

	/** Décor avec ou sans les modules Blender (construit une fois). */
	const FBSRadomeDecor& Decor(bool bModules)
	{
		static const FBSRadomeDecor With = []() { FBSRadomeDecor D; FBSRadomeDecor::Build(Real().Layout, FBSRadomeModules(), D); return D; }();
		static const FBSRadomeDecor Without = []()
		{
			FBSRadomeModules None;
			None.bSocle = None.bAnnexes = None.bBreach = None.bMountains = None.bNature = None.bIslands = false;
			FBSRadomeDecor D;
			FBSRadomeDecor::Build(Real().Layout, None, D);
			return D;
		}();
		return bModules ? With : Without;
	}

	double Distance(const FVector2D& A, const FVector2D& B) { return (A - B).Size(); }

	FVector Cross(const FVector& A, const FVector& B)
	{
		return FVector(A.Y * B.Z - A.Z * B.Y, A.Z * B.X - A.X * B.Z, A.X * B.Y - A.Y * B.X);
	}
}

BS_TEST(FBSRadomeReadsJsonTest, "BestSlayer.Arena.Radome.ReadsGameJson")
{
	const auto& F = BSRadomeLogicTest::Real();
	BS_TRUE("arena_radome, arena_maps et arena_grade se lisent en entier", F.bOk);
	const FBSRadomeLayout& L = F.Layout;
	BS_NEAR("rayon", L.PlayRadius, F.Arena.NumberOr(TEXT("play_radius"), 0.f), 1e-5);
	BS_NEAR("collision du muret", L.WallBlockHeight, F.Arena.NumberOr(TEXT("wall.block_height"), 0.f), 1e-5);
	BS_EQ("blocs", L.Barriers.Num(), F.Arena.ArrayNum(TEXT("barriers.rings.0.angles")) + F.Arena.ArrayNum(TEXT("barriers.rings.1.angles")));
	BS_EQ("îlots", L.Islands.Num(), F.Arena.ArrayNum(TEXT("islands.items")));
	BS_EQ("portes", L.GatePoints.Num(), F.Maps.ArrayNum(TEXT("maps.radome.arena_overrides.gate_points")));
	BS_EQ("projecteurs", L.Decor.FloodAngles.Num(), F.Arena.ArrayNum(TEXT("decor_detail.floodlights.angles")));
	BS_NEAR("dôme du décor détaillé, pas celui du blocage", L.Decor.DomeRadius, F.Arena.NumberOr(TEXT("decor_detail.dome.radius"), 0.f), 1e-5);
	BS_EQ("annexes de la planche", L.Decor.Annexes.Num(), F.Arena.ArrayNum(TEXT("decor_detail.annexes")));
	BS_PASS;
}

BS_TEST(FBSRadomeMissingKeyTest, "BestSlayer.Arena.Radome.MissingKeyIsNamed")
{
	const auto& F = BSRadomeLogicTest::Real();
	FBSFlatJson Broken = F.Arena;
	Broken.Entries.RemoveAll([](const FBSFlatJson::FEntry& E) { return E.Key == TEXT("play_radius"); });
	FBSRadomeLayout L;
	TArray<FString> Errors;
	BS_FALSE("clé manquante refusée", FBSRadomeLayout::Parse(Broken, F.Maps, F.Grade, L, Errors));
	bool bNamed = false;
	for (const FString& E : Errors)
	{
		bNamed = bNamed || E.Contains(TEXT("play_radius"));
	}
	BS_TRUE("l'erreur nomme la clé", bNamed);
	BS_PASS;
}

BS_TEST(FBSRadomeDuskLookTest, "BestSlayer.Arena.Radome.DuskOverridesDay")
{
	const auto& F = BSRadomeLogicTest::Real();
	const FBSRadomeLook& L = F.Layout.Look;
	BS_TRUE("crépuscule (choix de Juan David)", L.TimeOfDay == TEXT("dusk"));
	BS_NEAR("soleil de look_dusk", L.SunEnergy, F.Arena.NumberOr(TEXT("look_dusk.sun_energy"), 0.f), 1e-5);
	BS_NEAR("clé absente de look_dusk : celle de look_aaa", L.SsaoIntensity, F.Arena.NumberOr(TEXT("look_aaa.ssao_intensity"), 0.f), 1e-5);
	BS_TRUE("profil d'étalonnage du crépuscule", L.GradeProfile == F.Arena.TextOr(TEXT("grade_profile_dusk"), TEXT("")));
	BS_TRUE("zones de danger au profil du jour, comme Godot", L.bDayZones);
	BS_TRUE("saturation sous le plafond du profil", L.Saturation <= F.Grade.NumberOr(FString(TEXT("profiles.")) + L.GradeProfile + TEXT(".saturation_cap"), 0.f) + 1e-6f);
	BS_TRUE("soleil chaud", L.SunColor.R > L.SunColor.B);
	BS_TRUE("contre-jour froid", L.RimColor.B > L.RimColor.R);

	FBSFlatJson Day = F.Arena;
	for (FBSFlatJson::FEntry& E : Day.Entries)
	{
		if (E.Key == TEXT("time_of_day"))
		{
			E.Text = TEXT("inconnue");
		}
	}
	FBSRadomeLayout D;
	TArray<FString> Errors;
	BS_TRUE("heure inconnue : le jour", FBSRadomeLayout::Parse(Day, F.Maps, F.Grade, D, Errors) && D.Look.TimeOfDay == TEXT("day"));
	BS_NEAR("soleil du jour", D.Look.SunEnergy, F.Arena.NumberOr(TEXT("look_aaa.sun_energy"), 0.f), 1e-5);
	BS_PASS;
}

BS_TEST(FBSRadomeSpaceTest, "BestSlayer.Arena.Radome.Coordinates")
{
	const FVector North = BSRadomeSpace::ToUnreal(FVector(0, 0, -1));
	BS_TRUE("nord = +X, 1 m = 100 cm", (North - FVector(100, 0, 0)).Size() < 1e-9);
	const FVector East = BSRadomeSpace::ToUnreal(FVector(1, 2, 0));
	BS_TRUE("est = +Y, haut = +Z", (East - FVector(0, 100, 200)).Size() < 1e-9);
	const FVector2D South = BSRadomeSpace::Dir(90.0);
	BS_NEAR("90° = sud (z positif)", South.Y, 1.0, 1e-9);
	const FVector Turned = BSRadomeSpace::RotateY(FVector(1, 0, 0), 3.14159265358979 * 0.5);
	BS_NEAR("quart de tour de Godot : x vers −z", Turned.Z, -1.0, 1e-9);
	// valeurs calculées par la formule de Godot : fposmod(sin(v × 12,9898) × 43758,5453, 1)
	for (int32 i = 0; i < 200; ++i)
	{
		const double H = BSRadomeSpace::Hash(i * 1.37 - 80.0);
		BS_TRUE("hachage dans [0, 1[", H >= 0.0 && H < 1.0);
	}
	FBSRadomeRgb C;
	BS_TRUE("couleur lue", FBSRadomeRgb::ParseHex(TEXT("#7C8CC4"), C));
	BS_NEAR("rouge", C.R, 124.0 / 255.0, 1e-6);
	BS_NEAR("bleu", C.B, 196.0 / 255.0, 1e-6);
	BS_FALSE("texte refusé", FBSRadomeRgb::ParseHex(TEXT("#12345G"), C));
	BS_FALSE("longueur refusée", FBSRadomeRgb::ParseHex(TEXT("#123"), C));
	BS_NEAR("sRGB 0,5 en linéaire", FBSRadomeRgb::ToLinear(0.5f), 0.2140, 1e-3);
	BS_PASS;
}

BS_TEST(FBSRadomeTrackRulesTest, "BestSlayer.Arena.Radome.TrackRules")
{
	const FBSRadomeLayout& L = BSRadomeLogicTest::Real().Layout;
	BS_TRUE("piste plus grande que la planche", L.PlayRadius * 2.f > 46.f);
	BS_TRUE("surface jouable", L.PlayArea() >= 54.0 * 54.0 * 0.95);
	BS_NEAR("toute la piste est accessible (passages de 3 m)", L.ReachableRatio(FVector2D(0, 0), 0.5, 1.5, false), 1.0, 1e-9);
	BS_NEAR("toute la piste est accessible à un ennemi, îlots compris", L.ReachableRatio(FVector2D(0, 0), 0.25, 0.45, true), 1.0, 1e-9);
	for (const FBSRadomeBarrier& B : L.Barriers)
	{
		BS_TRUE("bloc sautable", B.Size.Y <= 0.8);
		BS_TRUE("centre dégagé", B.Pos.Size() - B.Size.X * 0.5 >= L.CenterClear);
	}
	BS_NEAR("distance nulle dans un bloc", L.BarrierDistance(L.Barriers[0].Pos), 0.0, 1e-9);
	// bloc posé à l'est, tourné le long de l'anneau : sa longueur suit z
	FBSRadomeLayout One;
	FBSRadomeBarrier& B = One.Barriers.AddDefaulted_GetRef();
	B.Pos = FVector2D(15, 0);
	B.RotRad = 3.14159265358979 * 0.5;
	B.Size = FVector(2.6, 0.75, 1.0);
	BS_NEAR("dans la longueur", One.BarrierDistance(FVector2D(15.0, 1.2)), 0.0, 1e-9);
	BS_NEAR("hors de l'épaisseur", One.BarrierDistance(FVector2D(16.2, 0.0)), 0.7, 1e-6);
	BS_PASS;
}

BS_TEST(FBSRadomeSpawnRulesTest, "BestSlayer.Arena.Radome.SpawnRules")
{
	const FBSRadomeLayout& L = BSRadomeLogicTest::Real().Layout;
	BS_EQ("quatre départs", L.HeroSpawns.Num(), 4);
	BS_TRUE("départ dans l'axe du dôme dégagé", L.IsOpen(L.SoloSpawn, 1.5, true));
	for (int32 i = 0; i < L.HeroSpawns.Num(); ++i)
	{
		BS_TRUE("départ dégagé", L.IsOpen(L.HeroSpawns[i], 1.5, true));
		for (int32 j = i + 1; j < L.HeroSpawns.Num(); ++j)
		{
			BS_TRUE("départs espacés", BSRadomeLogicTest::Distance(L.HeroSpawns[i], L.HeroSpawns[j]) >= 2.0);
		}
	}
	BS_EQ("anneau d'apparition complet", L.EnemySpawns.Num(), 16);
	for (const FVector2D& P : L.EnemySpawns)
	{
		BS_TRUE("apparition dégagée", L.IsOpen(P, 1.0, true));
		for (const FVector2D& H : L.HeroSpawns)
		{
			BS_TRUE("apparition loin des héros", BSRadomeLogicTest::Distance(P, H) >= 8.0);
		}
	}
	for (const FVector2D& G : L.GatePoints)
	{
		BS_TRUE("porte dans l'arène", G.Size() <= L.ArenaRadius);
		BS_TRUE("porte dégagée", L.IsOpen(G, 0.45, true));
	}
	const FVector2D Boss = L.BossEntry();
	BS_TRUE("le boss rejoint le centre tout droit", L.IsCorridorClear(Boss, FVector2D(0, 0), L.BossBodyRadius));
	BS_TRUE("il entre dans le champ du héros (nord)", -Boss.Y > std::fabs(Boss.X));
	BS_FALSE("plein nord, il resterait coincé entre deux blocs", L.IsCorridorClear(FVector2D(0, -25), FVector2D(0, 0), L.BossBodyRadius));
	for (const FVector2D& H : L.HeroSpawns)
	{
		BS_TRUE("boss loin des héros", BSRadomeLogicTest::Distance(Boss, H) >= 8.0);
	}
	BS_PASS;
}

BS_TEST(FBSRadomeIslandRulesTest, "BestSlayer.Arena.Radome.IslandRules")
{
	const FBSRadomeLayout& L = BSRadomeLogicTest::Real().Layout;
	BS_TRUE("3 ou 4 îlots", L.Islands.Num() >= 3 && L.Islands.Num() <= 4);
	for (int32 i = 0; i < L.Islands.Num(); ++i)
	{
		const FBSRadomeIsland& I = L.Islands[i];
		auto To = [&I](const FVector2D& P) { return FBSRadomeLayout::FootprintDistance(P, I.Pos, I.RotRad, I.Size); };
		BS_TRUE("loin du centre", To(FVector2D(0, 0)) >= L.IslandMinCenter);
		BS_TRUE("à mi-distance", I.Pos.Size() <= L.IslandMaxCenter);
		BS_TRUE("bas", I.Size.Y <= L.IslandMaxHeight);
		for (const FVector2D& P : L.HeroSpawns)
		{
			BS_TRUE("loin des départs", To(P) >= L.IslandSpawnClear);
		}
		for (const FVector2D& P : L.GatePoints)
		{
			BS_TRUE("loin des portes", To(P) >= L.IslandSpawnClear);
		}
		for (const FBSRadomeBarrier& B : L.Barriers)
		{
			BS_TRUE("passage de 3 m avec les blocs", To(B.Pos) - std::hypot(B.Size.X, B.Size.Z) * 0.5 >= L.IslandMinPassage);
		}
		for (int32 j = i + 1; j < L.Islands.Num(); ++j)
		{
			const FBSRadomeIsland& O = L.Islands[j];
			BS_TRUE("passage de 3 m entre îlots", To(O.Pos) - std::hypot(O.Size.X, O.Size.Z) * 0.5 >= L.IslandMinPassage);
		}
	}
	BS_PASS;
}

BS_TEST(FBSRadomeCollisionShapesTest, "BestSlayer.Arena.Radome.CollisionShapes")
{
	const FBSRadomeLayout& L = BSRadomeLogicTest::Real().Layout;
	const TArray<FBSRadomeCollisionBox> Boxes = FBSRadomeDecor::Collisions(L);
	BS_EQ("sol + muret + blocs + îlots", Boxes.Num(), 1 + L.WallSegments + L.Barriers.Num() + L.Islands.Num());
	BS_NEAR("dessus du sol à 0", Boxes[0].Center.Z + Boxes[0].HalfExtent.Z, 0.0, 1e-9);
	// contient un point d'Unreal (cm) ? (lacet d'Unreal : X' = X cos − Y sin)
	auto Inside = [](const FBSRadomeCollisionBox& B, const FVector& P)
	{
		const double A = B.YawDeg * 3.14159265358979 / 180.0;
		const double Dx = P.X - B.Center.X, Dy = P.Y - B.Center.Y;
		return std::fabs(Dx * std::cos(A) + Dy * std::sin(A)) <= B.HalfExtent.X + 0.01
			&& std::fabs(-Dx * std::sin(A) + Dy * std::cos(A)) <= B.HalfExtent.Y + 0.01 && std::fabs(P.Z - B.Center.Z) <= B.HalfExtent.Z + 0.01;
	};
	// muret fermé : tous les 0,5°, un point au milieu de l'épaisseur est dans un pan, un point à r − 5 cm n'y est pas
	for (int32 k = 0; k < 720; ++k)
	{
		const FVector2D D = BSRadomeSpace::Dir(k * 0.5);
		bool bWall = false, bInner = false;
		for (int32 b = 1; b <= L.WallSegments; ++b)
		{
			const double Mid = L.PlayRadius + 0.45, In = L.PlayRadius - 0.05;
			bWall = bWall || Inside(Boxes[b], BSRadomeSpace::ToUnreal(FVector(D.X * Mid, 1.0, D.Y * Mid)));
			bInner = bInner || Inside(Boxes[b], BSRadomeSpace::ToUnreal(FVector(D.X * In, 1.0, D.Y * In)));
		}
		BS_TRUE("muret sans trou", bWall);
		BS_FALSE("muret hors de la piste", bInner);
	}
	// chaque obstacle de la disposition est à la place de sa boîte : même test dedans / dehors sur une grille
	int32 Mismatch = 0;
	for (double X = -24.0; X <= 24.0; X += 0.37)
	{
		for (double Z = -24.0; Z <= 24.0; Z += 0.37)
		{
			bool bIn = false;
			for (int32 b = 1 + L.WallSegments; b < Boxes.Num(); ++b)
			{
				bIn = bIn || Inside(Boxes[b], BSRadomeSpace::ToUnreal(FVector(X, 0.2, Z)));
			}
			const double Dist = FMath::Min(L.BarrierDistance(FVector2D(X, Z)), L.IslandDistance(FVector2D(X, Z)));
			Mismatch += (bIn != (Dist <= 0.0)) && Dist < 0.0001 + 1.0e6 && (Dist > 0.001 || !bIn) ? 1 : 0;
		}
	}
	BS_EQ("collisions = règles de circulation", Mismatch, 0);
	BS_PASS;
}

BS_TEST(FBSRadomeMeshSanityTest, "BestSlayer.Arena.Radome.MeshIsSound")
{
	for (const bool bModules : {true, false})
	{
		const FBSRadomeDecor& D = BSRadomeLogicTest::Decor(bModules);
		int32 BadWinding = 0, BadNormal = 0, BadIndex = 0, Total = 0;
		for (const FBSRadomeSection& S : D.Sections)
		{
			BS_TRUE("tableaux de même taille", S.Normals.Num() == S.Vertices.Num() && S.UV0.Num() == S.Vertices.Num()
				&& S.UV1.Num() == S.Vertices.Num() && S.Tangents.Num() == S.Vertices.Num() && S.Shade.Num() == S.Vertices.Num());
			Total += S.Triangles.Num() / 3;
			for (int32 t = 0; t + 2 < S.Triangles.Num(); t += 3)
			{
				const int32 A = S.Triangles[t], B = S.Triangles[t + 1], C = S.Triangles[t + 2];
				if (!S.Vertices.IsValidIndex(A) || !S.Vertices.IsValidIndex(B) || !S.Vertices.IsValidIndex(C))
				{
					++BadIndex;
					continue;
				}
				// convention validée sur PC (BSArenaMeshBuilder, bFlipWinding) : (B − A) ^ (C − A) opposé à la normale
				const FVector Face = BSRadomeLogicTest::Cross(S.Vertices[B] - S.Vertices[A], S.Vertices[C] - S.Vertices[A]);
				BadWinding += FVector::DotProduct(Face, S.Normals[A] + S.Normals[B] + S.Normals[C]) < 0.0 ? 0 : 1;
				BadNormal += std::fabs(S.Normals[A].Size() - 1.0) < 1e-3 ? 0 : 1;
			}
		}
		BS_EQ("indices valides", BadIndex, 0);
		BS_EQ("faces dans le sens d'Unreal", BadWinding, 0);
		BS_EQ("normales unitaires", BadNormal, 0);
		BS_TRUE("décor présent et borné", Total > 20000 && Total < 250000);
	}
	BS_PASS;
}

BS_TEST(FBSRadomeTrackSeamTest, "BestSlayer.Arena.Radome.TrackHasNoSeam")
{
	// Une arête de la piste portée par un seul triangle est un bord : il ne doit y en avoir qu'au pourtour. Ailleurs, c'est
	// une fente par où l'on voit la toundra (un faux anneau au sol, pris pour une zone de danger).
	const FBSRadomeSection& S = BSRadomeLogicTest::Decor(true).Section(EBSRadomeMat::Track);
	std::map<std::array<long long, 4>, int32> Uses;
	auto Key = [](const FVector& V) { return std::array<long long, 2>{std::llround(V.X * 10.0), std::llround(V.Y * 10.0)}; };
	for (int32 t = 0; t + 2 < S.Triangles.Num(); t += 3)
	{
		for (int32 e = 0; e < 3; ++e)
		{
			std::array<long long, 2> A = Key(S.Vertices[S.Triangles[t + e]]), B = Key(S.Vertices[S.Triangles[t + (e + 1) % 3]]);
			if (B < A)
			{
				std::swap(A, B);
			}
			++Uses[{A[0], A[1], B[0], B[1]}];
		}
	}
	int32 Rim = 0, Holes = 0;
	const double Edge = BSRadomeLogicTest::Real().Layout.PlayRadius * 1000.0;
	for (const auto& Use : Uses)
	{
		if (Use.second == 1)
		{
			const double R = std::hypot(static_cast<double>(Use.first[0]), static_cast<double>(Use.first[1]));
			(R > Edge ? Rim : Holes) += 1;
		}
	}
	BS_TRUE("pourtour trouvé", Rim > 32);
	BS_EQ("aucune fente dans la piste", Holes, 0);
	BS_PASS;
}

BS_TEST(FBSRadomePropsFitCollisionTest, "BestSlayer.Arena.Radome.PropsFitTheirCollision")
{
	// Ce qu'on voit sur la piste tient dans ce qui bloque (à 6 cm près) : ni mur invisible, ni prop traversé.
	const FBSRadomeLayout& L = BSRadomeLogicTest::Real().Layout;
	const FBSRadomeDecor& D = BSRadomeLogicTest::Decor(false);
	int32 Loose = 0, OnTrack = 0;
	for (int32 m = 0; m < static_cast<int32>(EBSRadomeMat::Sky); ++m)   // le ciel couvre tout
	{
		for (const FVector& V : D.Sections[m].Vertices)
		{
			const FVector2D P(V.Y / 100.0, -V.X / 100.0);
			if (V.Z < 12.0 || P.Size() > L.PlayRadius - 1.0)   // sol, dalles et caniveau : sans collision, sous 12 cm
			{
				continue;
			}
			++OnTrack;
			Loose += FMath::Min(L.BarrierDistance(P), L.IslandDistance(P)) > 0.06 || V.Z > 106.0 ? 1 : 0;
		}
	}
	BS_TRUE("des obstacles se voient", OnTrack > 1000);
	BS_EQ("rien de visible hors des collisions", Loose, 0);
	BS_PASS;
}

BS_TEST(FBSRadomeDomeTest, "BestSlayer.Arena.Radome.DomeAndBreach")
{
	const FBSRadomeDecorConfig& C = BSRadomeLogicTest::Real().Layout.Decor;
	BS_EQ("20 faces × fréquence² triangles", FBSRadomeDecor::Geodesic(C.DomeFrequency).Num(), 20 * C.DomeFrequency * C.DomeFrequency * 3);
	const double Az = C.BreachAzimuth * 3.14159265358979 / 180.0, El = 0.35;
	BS_TRUE("percé au milieu de la brèche", FBSRadomeDecor::IsPanelMissing(C, FVector(std::cos(El) * std::cos(Az), std::sin(El), std::cos(El) * std::sin(Az))));
	BS_FALSE("fermé du côté opposé", FBSRadomeDecor::IsPanelMissing(C, FVector(-std::cos(El) * std::cos(Az), std::sin(El), -std::cos(El) * std::sin(Az))));
	BS_FALSE("fermé au sommet", FBSRadomeDecor::IsPanelMissing(C, FVector(0, 1, 0)));
	int32 Missing = 0, Kept = 0;
	const TArray<FVector> T = FBSRadomeDecor::Geodesic(C.DomeFrequency);
	for (int32 t = 0; t + 2 < T.Num(); t += 3)
	{
		const FVector N = (T[t] + T[t + 1] + T[t + 2]).GetSafeNormal();
		(FBSRadomeDecor::IsPanelMissing(C, N) ? Missing : Kept) += 1;
	}
	BS_TRUE("brèche large mais dôme encore debout", Missing >= 20 && Missing * 5 < Kept);
	BS_PASS;
}

BS_TEST(FBSRadomePlacementsTest, "BestSlayer.Arena.Radome.ModulePlacements")
{
	const FBSRadomeLayout& L = BSRadomeLogicTest::Real().Layout;
	const FBSRadomeDecor& D = BSRadomeLogicTest::Decor(true);
	int32 Tufts = 0, Rocks = 0, Snow = 0, Socles = 0;
	for (const FBSRadomePlacement& P : D.Placements)
	{
		bool bKnown = false;
		for (const FBSRadomeModulePiece& Piece : FBSRadomeDecor::ModulePieces())
		{
			bKnown = bKnown || P.Module == Piece.Module;
		}
		BS_TRUE("module connu", bKnown);
		// jamais en miroir : FTransform ne porte pas de repère indirect
		BS_TRUE("repère direct", FVector::DotProduct(BSRadomeLogicTest::Cross(P.AxisX, P.AxisY), P.AxisZ) > 0.0);
		Tufts += P.Module.StartsWith(TEXT("touffe_")) ? 1 : 0;
		Rocks += P.Module.StartsWith(TEXT("rocher_")) ? 1 : 0;
		Snow += P.Module.StartsWith(TEXT("neige_")) ? 1 : 0;
		Socles += P.Module.StartsWith(TEXT("socle_")) ? 1 : 0;
		if (P.Module.StartsWith(TEXT("touffe_")) || P.Module.StartsWith(TEXT("rocher_")) || P.Module.StartsWith(TEXT("neige_")))
		{
			// rayon au sol des modules à l'échelle 1 (GLB : 2,3 m au plus pour un rocher)
			const double Reach = (P.Module.StartsWith(TEXT("rocher_")) ? 2.4 : (P.Module.StartsWith(TEXT("touffe_")) ? 0.45 : 2.55)) * P.AxisX.Size();
			BS_TRUE("rien ne traverse le muret", std::hypot(P.Origin.X, P.Origin.Y) >= (L.PlayRadius + L.WallThickness + Reach) * 100.0);
		}
	}
	BS_EQ("touffes", Tufts, L.Decor.Tufts);
	BS_EQ("rochers", Rocks, L.Decor.Rocks);
	BS_EQ("neige", Snow, L.Decor.Snow);
	BS_TRUE("anneau du dôme", Socles >= 25);
	int32 Accents = 0;
	for (const FBSRadomeLight& Li : D.Lights)
	{
		if (Li.Kind == EBSRadomeLightKind::Accent)
		{
			++Accents;
			BS_TRUE("projecteur au-dessus du bord de piste", std::hypot(Li.Location.X, Li.Location.Y) < L.PlayRadius * 100.0 && Li.Location.Z > 200.0);
		}
	}
	BS_EQ("un éclairage par projecteur", Accents, L.Decor.FloodAngles.Num());
	BS_PASS;
}

BS_TEST(FBSRadomeDeterminismTest, "BestSlayer.Arena.Radome.DeterministicDecor")
{
	FBSRadomeDecor Again;
	FBSRadomeDecor::Build(BSRadomeLogicTest::Real().Layout, FBSRadomeModules(), Again);
	const FBSRadomeDecor& First = BSRadomeLogicTest::Decor(true);
	BS_EQ("mêmes modules", Again.Placements.Num(), First.Placements.Num());
	double Gap = 0.0;
	for (int32 i = 0; i < Again.Placements.Num(); ++i)
	{
		Gap += (Again.Placements[i].Origin - First.Placements[i].Origin).Size();
	}
	for (int32 m = 0; m < static_cast<int32>(EBSRadomeMat::Count); ++m)
	{
		BS_EQ("mêmes sommets", Again.Sections[m].Vertices.Num(), First.Sections[m].Vertices.Num());
		for (int32 v = 0; v < Again.Sections[m].Vertices.Num(); ++v)
		{
			Gap += (Again.Sections[m].Vertices[v] - First.Sections[m].Vertices[v]).Size();
		}
	}
	BS_NEAR("décor identique d'une construction à l'autre", Gap, 0.0, 1e-9);
	BS_PASS;
}

BS_TEST(FBSRadomeDustReadTest, "BestSlayer.Arena.Radome.DustReadsGameJson")
{
	const auto& F = BSRadomeLogicTest::Real();
	BS_EQ("un système par entrée de look_dusk > atmosphere", F.Layout.Look.Atmosphere.Num(), F.Arena.ArrayNum(TEXT("look_dusk.atmosphere")));
	BS_TRUE("au moins un système", F.Layout.Look.Atmosphere.Num() > 0);
	const FBSRadomeMotes& M = F.Layout.Look.Atmosphere[0];
	BS_TRUE("nom, donc matière MI_Radome_<nom>", M.Name == F.Arena.TextOr(TEXT("look_dusk.atmosphere.0.node"), TEXT("")));
	BS_EQ("nombre de grains", M.Amount, F.Arena.IntOr(TEXT("look_dusk.atmosphere.0.amount"), -1));
	BS_NEAR("vent", M.Drift.X, F.Arena.NumberOr(TEXT("look_dusk.atmosphere.0.drift.0"), -1.f), 1e-6);
	BS_NEAR("durée", M.Lifetime, F.Arena.NumberOr(TEXT("look_dusk.atmosphere.0.lifetime"), -1.f), 1e-6);
	BS_PASS;
}

BS_TEST(FBSRadomeDustMeshTest, "BestSlayer.Arena.Radome.DustMeshIsSound")
{
	const FBSRadomeMotes& System = BSRadomeLogicTest::Real().Layout.Look.Atmosphere[0];
	const float Scale = FBSRadomeCalibration::Parse(BSRadomeLogicTest::Real().Render).DustAmountScale;
	FBSRadomeMoteMesh M, Again;
	FBSRadomeDust::Build(System, Scale, M);
	FBSRadomeDust::Build(System, Scale, Again);
	BS_EQ("densité des réglages", M.Num(), static_cast<int32>(System.Amount * Scale + 0.5f));
	BS_EQ("six indices par grain", M.Triangles.Num(), M.Num() * 6);
	BS_TRUE("autant de données que de sommets", M.Corner.Num() == M.Vertices.Num() && M.PhaseScale.Num() == M.Vertices.Num()
		&& M.VelocityXY.Num() == M.Vertices.Num() && M.VelocityZSwirl.Num() == M.Vertices.Num());
	for (const int32 Index : M.Triangles)
	{
		BS_TRUE("indice valide", Index >= 0 && Index < M.Vertices.Num());
	}
	double Gap = 0.0;
	const double Wind = System.Drift.Size();
	for (int32 i = 0; i < M.Num(); ++i)
	{
		const int32 V = i * 4;
		Gap += (M.Vertices[V] - Again.Vertices[V]).Size() + (M.PhaseScale[V] - Again.PhaseScale[V]).Size();
		BS_NEAR("les quatre sommets sont confondus", (M.Vertices[V] - M.Vertices[V + 2]).Size(), 0.0, 1e-9);
		BS_TRUE("les quatre coins sont distincts", (M.Corner[V] - M.Corner[V + 2]).Size() > 1.4 && (M.Corner[V + 1] - M.Corner[V + 3]).Size() > 1.4);
		const FVector Speed(M.VelocityXY[V].X, M.VelocityXY[V].Y, M.VelocityZSwirl[V].X);
		BS_TRUE("vent de 0,6 à 1,4 fois la dérive", Speed.Size() > Wind * 0.599 && Speed.Size() < Wind * 1.401);
	}
	BS_NEAR("semis identique d'une construction à l'autre", Gap, 0.0, 1e-12);
	FBSRadomeDust::Build(System, 1000.f, Again);
	BS_EQ("nombre plafonné", Again.Num(), FBSRadomeDust::MaxMotes);
	FBSRadomeDust::Build(System, 0.f, Again);
	BS_EQ("densité nulle : rien", Again.Vertices.Num(), 0);
	BS_PASS;
}

BS_TEST(FBSRadomeDustMotionTest, "BestSlayer.Arena.Radome.DustDriftsWithoutJump")
{
	const FBSRadomeMotes& System = BSRadomeLogicTest::Real().Layout.Look.Atmosphere[0];
	FBSRadomeMoteMesh M;
	FBSRadomeDust::Build(System, 1.f, M);
	constexpr double Step = 1.0 / 60.0;
	const double Reach = System.Drift.Size() * 1.4 * System.Lifetime + System.Turbulence;
	for (int32 i = 0; i < M.Num(); i += 7)
	{
		for (double T = 0.0; T < System.Lifetime * 2.0; T += Step)
		{
			const FVector At = FBSRadomeDust::PositionAt(System, M, i, T);
			const double Fade = FBSRadomeDust::FadeAt(System, M, i, T);
			BS_TRUE("opacité de 0 à 1", Fade >= 0.0 && Fade <= 1.0);
			BS_TRUE("reste autour de la boîte", FMath::Abs(At.X - System.Center.X) < System.Extents.X + Reach
				&& FMath::Abs(At.Z - System.Center.Z) < System.Extents.Z + Reach);
			const double Move = (FBSRadomeDust::PositionAt(System, M, i, T + Step) - At).Size();
			// un grand saut n'a lieu qu'à la renaissance, quand le grain est éteint
			BS_TRUE("aucun saut visible", Move < 0.05 || Fade < 0.02);
		}
	}
	BS_PASS;
}

BS_TEST(FBSRadomeCalibrationTest, "BestSlayer.Arena.Radome.RenderCalibration")
{
	const FBSFlatJson& J = BSRadomeLogicTest::Real().Render;
	const FBSRadomeCalibration C = FBSRadomeCalibration::Parse(J);
	BS_NEAR("soleil", C.SunLuxPerEnergy, J.NumberOr(TEXT("sun_lux_per_energy"), -1.f), 1e-6);
	BS_NEAR("densité de la poussière", C.DustAmountScale, J.NumberOr(TEXT("dust_amount_scale"), -1.f), 1e-6);
	BS_NEAR("projecteurs", C.AccentCdPerEnergy, J.NumberOr(TEXT("accent_cd_per_energy"), -1.f), 1e-6);
	BS_NEAR("appoint froid", C.ColdFillLux, J.NumberOr(TEXT("cold_fill_lux"), -1.f), 1e-6);
	BS_TRUE("ombres froides : ciel et appoint tirent au bleu", C.SkyLightTint.B > C.SkyLightTint.R && C.ColdFillTint.B > C.ColdFillTint.R);
	BS_TRUE("le soleil du crépuscule domine l'appoint", C.ColdFillLux < 0.5f * C.SunLuxPerEnergy * BSRadomeLogicTest::Real().Layout.Look.SunEnergy);
	const FBSRadomeCalibration Default = FBSRadomeCalibration::Parse(FBSFlatJson());
	BS_NEAR("défaut gardé sans fichier", Default.SunLuxPerEnergy, FBSRadomeCalibration().SunLuxPerEnergy, 1e-6);
	BS_PASS;
}

#endif
