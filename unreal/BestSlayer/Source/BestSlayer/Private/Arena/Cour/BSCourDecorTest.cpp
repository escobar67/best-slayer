// Décor et collisions de la Cour et de l'observatoire : budget, maillages sains, lumières, sol dégagé, mêmes formes que Godot.
// Cloud : unreal/tools/cloud-tests/run.sh cour ; PC : Automation RunTests BestSlayer.Arena.Cour

#include "BSCourTestData.h"
#include "../../Tests/BSTestMacros.h"

#include "Arena/Cour/BSCourDecor.h"

#include <array>
#include <cmath>
#include <cstdio>
#include <memory>
#include <set>

namespace BSCourDecorTest
{
	const EBSCourPlace AllPlaces[] = {EBSCourPlace::Nuit, EBSCourPlace::Jour, EBSCourPlace::Observatoire};

	FBSCourLayout Laid(EBSCourPlace Place, uint64 Master, bool& bOk)
	{
		FBSCourLayout L = BSCourTestData::Read(Place, bOk);
		L.Generate(FBSCourLayout::ReliefSeedOf(Master));
		L.ClearBossWay();   // comme ABSCourArenaActor
		return L;
	}

	int32 CountLights(const FBSCourDecor& D, EBSCourLight Kind)
	{
		int32 N = 0;
		for (const FBSCourLight& Li : D.Lights)
		{
			N += Li.Kind == Kind ? 1 : 0;
		}
		return N;
	}

	bool CourIsSprite(EBSCourMat Mat)
	{
		return Mat == EBSCourMat::Flamme || Mat == EBSCourMat::Bougie || Mat == EBSCourMat::Poussiere || Mat == EBSCourMat::Escarbille || Mat == EBSCourMat::Brume || Mat == EBSCourMat::Ciel || Mat == EBSCourMat::Drap;
	}

	double Dot(const FVector& A, const FVector& B) { return A.X * B.X + A.Y * B.Y + A.Z * B.Z; }
	FVector Cross(const FVector& A, const FVector& B) { return FVector(A.Y * B.Z - A.Z * B.Y, A.Z * B.X - A.X * B.Z, A.X * B.Y - A.Y * B.X); }
}

BS_TEST(FBSCourDecorSoundTest, "BestSlayer.Arena.Cour.DecorMeshesAreSound")
{
	using namespace BSCourDecorTest;
	for (const EBSCourPlace Place : AllPlaces)
	{
		bool bOk = false;
		const FBSCourLayout L = Laid(Place, 12, bOk);
		BS_TRUE("données lues", bOk);
		const std::unique_ptr<FBSCourDecor> D = std::make_unique<FBSCourDecor>();
		FBSCourDecor::Build(L, *D);
		int32 Broken = 0, Turned = 0, Faces = 0, OutOfRange = 0;
		for (const FBSCourBlock& B : D->Blocks)
		{
			// pose : rotation propre, sans miroir (sinon les faces se retournent dans le moteur)
			BS_NEAR("pose directe", Dot(Cross(B.AxisX, B.AxisY), B.AxisZ), 1.0, 1e-6);
			for (const FBSCourSection& S : B.Sections)
			{
				const int32 N = S.Vertices.Num();
				BS_TRUE("tableaux de même taille", S.Normals.Num() == N && S.Tangents.Num() == N && S.UV1.Num() == N && S.Colors.Num() == N);
				BS_EQ("triangles complets", S.Triangles.Num() % 3, 0);
				for (int32 i = 0; i < N; ++i)
				{
					const FVector& P = S.Vertices[i];
					const FVector& Nm = S.Normals[i];
					Broken += std::isfinite(P.X + P.Y + P.Z) && std::fabs(std::sqrt(Dot(Nm, Nm)) - 1.0) < 1e-3 ? 0 : 1;
				}
				const bool bSprite = &S >= &B.Sections[static_cast<int32>(EBSCourMat::Bougie)] && &S <= &B.Sections[static_cast<int32>(EBSCourMat::Escarbille)];
				for (int32 t = 0; t + 2 < S.Triangles.Num(); t += 3)
				{
					const int32 A = S.Triangles[t], C = S.Triangles[t + 1], E = S.Triangles[t + 2];
					if (A < 0 || C < 0 || E < 0 || A >= N || C >= N || E >= N)
					{
						++OutOfRange;
						continue;
					}
					const FVector Face = Cross(S.Vertices[E] - S.Vertices[A], S.Vertices[C] - S.Vertices[A]);
					if (bSprite || Dot(Face, Face) < 1.0)
					{
						continue;   // carré tourné par la matière, ou triangle sans surface
					}
					++Faces;
					Turned += Dot(Face, S.Normals[A] + S.Normals[C] + S.Normals[E]) > 0.0 ? 0 : 1;
				}
			}
		}
		BS_EQ("sommets finis, normales unitaires", Broken, 0);
		BS_EQ("indices valides", OutOfRange, 0);
		BS_TRUE("faces tournées vers leur normale (au plus 1 sur 1 000 rasante)", Turned * 1000 <= Faces);
	}
	BS_PASS;
}

BS_TEST(FBSCourDecorBudgetTest, "BestSlayer.Arena.Cour.DecorBudgetAndLights")
{
	using namespace BSCourDecorTest;
	for (const EBSCourPlace Place : AllPlaces)
	{
		bool bOk = false;
		const FBSCourLayout L = Laid(Place, 77, bOk);
		const std::unique_ptr<FBSCourDecor> D = std::make_unique<FBSCourDecor>();
		FBSCourDecor::Build(L, *D);
		BS_TRUE("moins de 650 000 triangles", D->TriangleCount() < 650000);
		BS_TRUE("moins de 600 000 sommets", D->VertexCount() < 600000);
		BS_TRUE("assez de détail", D->TriangleCount() > 100000);
		BS_EQ("un astre au foyer de l'astrolabe", CountLights(*D, EBSCourLight::Focal), 1);
		int32 Spinning = 0;
		for (const FBSCourBlock& B : D->Blocks)
		{
			Spinning += B.SpinRad != 0.0 ? 1 : 0;
		}
		BS_TRUE("l'astrolabe tourne", Spinning >= 3);
		if (!L.IsObservatory())
		{
			BS_EQ("huit braseros, comme Godot", CountLights(*D, EBSCourLight::Brazier), 8);
			BS_EQ("dix candélabres éclairés, comme Godot", CountLights(*D, EBSCourLight::Candle), 10);
			BS_TRUE("lueurs froides réparties dans les galeries", CountLights(*D, EBSCourLight::Gallery) >= 10 && CountLights(*D, EBSCourLight::Gallery) <= 16);
			BS_EQ("une lueur de forge", CountLights(*D, EBSCourLight::Door), 1);
			BS_EQ("une seule lampe veille au registre des astres", CountLights(*D, EBSCourLight::LastStar), 1);
			for (const FBSCourLight& Li : D->Lights)
			{
				if (Li.Kind == EBSCourLight::LastStar)
				{
					// repère Unreal : le sud de Godot (+Z) est à -X, l'est (+X) à +Y
					BS_TRUE("au sud, au-delà des murs de collision", std::fabs(Li.Location.X) > 2900.0);
					BS_TRUE("hors de l'axe", std::fabs(Li.Location.Y) > 800.0);
				}
			}
		}
	}
	BS_TRUE("nom d'instance", FString(FBSCourDecor::MaterialName(EBSCourMat::Lune)) == FString(TEXT("Lune")));
	for (int32 a = 0; a < static_cast<int32>(EBSCourMat::Count); ++a)
	{
		for (int32 b = 0; b < a; ++b)
		{
			BS_FALSE("deux matières ont le même nom", FString(FBSCourDecor::MaterialName(static_cast<EBSCourMat>(a)))
				== FString(FBSCourDecor::MaterialName(static_cast<EBSCourMat>(b))));
		}
	}
	BS_NEAR("vacillement au départ", FBSCourDecor::BrazierFlicker(0.f, 0), 1.0, 1e-6);
	for (int32 i = 0; i < 400; ++i)
	{
		const float K = FBSCourDecor::BrazierFlicker(i * 0.037f, i % 8);
		BS_TRUE("vacillement entre 0,85 et 1,15", K >= 0.849f && K <= 1.151f);
	}
	BS_PASS;
}

BS_TEST(FBSCourDecorSameSeedTest, "BestSlayer.Arena.Cour.DecorFollowsSeed")
{
	using namespace BSCourDecorTest;
	bool bOk = false;
	const FBSCourLayout A = Laid(EBSCourPlace::Nuit, 5, bOk), B = Laid(EBSCourPlace::Nuit, 6, bOk);
	const std::unique_ptr<FBSCourDecor> D0 = std::make_unique<FBSCourDecor>(), D1 = std::make_unique<FBSCourDecor>(), D2 = std::make_unique<FBSCourDecor>();
	FBSCourDecor::Build(A, *D0);
	FBSCourDecor::Build(A, *D1);
	FBSCourDecor::Build(B, *D2);
	const FBSCourBlock* R0 = D0->Find(TEXT("Relief"));
	const FBSCourBlock* R1 = D1->Find(TEXT("Relief"));
	const FBSCourBlock* R2 = D2->Find(TEXT("Relief"));
	BS_TRUE("bloc du relief", R0 && R1 && R2);
	bool bSame = R0->TriangleCount() == R1->TriangleCount(), bOther = R0->TriangleCount() != R2->TriangleCount();
	for (int32 m = 0; m < static_cast<int32>(EBSCourMat::Count); ++m)
	{
		const FBSCourSection &S0 = R0->Sections[m], &S1 = R1->Sections[m], &S2 = R2->Sections[m];
		for (int32 i = 0; i < S0.Vertices.Num(); ++i)
		{
			bSame = bSame && S0.Vertices[i].X == S1.Vertices[i].X && S0.Vertices[i].Z == S1.Vertices[i].Z;
			bOther = bOther || i >= S2.Vertices.Num() || S0.Vertices[i].X != S2.Vertices[i].X;
		}
	}
	BS_TRUE("même graine, même décor", bSame);
	BS_TRUE("autre graine, autre relief", bOther);

	// la nouvelle graine ne refait que « Relief » : il doit être celui de la construction complète, et tout le reste identique
	const std::unique_ptr<FBSCourDecor> Only = std::make_unique<FBSCourDecor>();
	FBSCourDecor::BuildRelief(B, *Only);
	BS_EQ("un seul bloc refait", Only->Blocks.Num(), 1);
	BS_TRUE("même nom", Only->Blocks[0].Name == R2->Name);
	bool bWhole = true, bRest = D0->Blocks.Num() == D2->Blocks.Num();
	for (int32 m = 0; m < static_cast<int32>(EBSCourMat::Count); ++m)
	{
		bWhole = bWhole && Only->Blocks[0].Sections[m].Vertices.Num() == R2->Sections[m].Vertices.Num();
		for (int32 b = 0; bRest && b < D0->Blocks.Num(); ++b)
		{
			const FBSCourSection &P0 = D0->Blocks[b].Sections[m], &P2 = D2->Blocks[b].Sections[m];
			if (D0->Blocks[b].Name == R0->Name)
			{
				continue;
			}
			bRest = P0.Vertices.Num() == P2.Vertices.Num();
			for (int32 i = 0; bRest && i < P0.Vertices.Num(); ++i)
			{
				bRest = P0.Vertices[i].X == P2.Vertices[i].X && P0.Vertices[i].Y == P2.Vertices[i].Y && P0.Vertices[i].Z == P2.Vertices[i].Z;
			}
		}
	}
	BS_TRUE("relief seul = relief complet", bWhole);
	BS_TRUE("rien d'autre ne dépend de la graine", bRest);
	BS_PASS;
}

BS_TEST(FBSCourDecorClearTest, "BestSlayer.Arena.Cour.NothingHidesTheFight")
{
	// Dans les murs, rien de visible au-dessus du sol sans collision : ce qu'on voit est ce qui arrête.
	using namespace BSCourDecorTest;
	for (const EBSCourPlace Place : AllPlaces)
	{
		for (const uint64 Seed : {3ull, 12ull, 401ull})
		{
			bool bOk = false;
			const FBSCourLayout L = Laid(Place, Seed, bOk);
			const std::unique_ptr<FBSCourDecor> D = std::make_unique<FBSCourDecor>();
			FBSCourDecor::Build(L, *D);
			const double Edge = L.InnerHalf() - 1.0;
			int32 Ghost = 0, Tall = 0;
			for (const FBSCourBlock& B : D->Blocks)
			{
				if (B.SpinRad != 0.0)
				{
					continue;
				}
				for (int32 m = 0; m < static_cast<int32>(EBSCourMat::Count); ++m)
				{
					const EBSCourMat Mat = static_cast<EBSCourMat>(m);
					if (Mat == EBSCourMat::Ciel || Mat == EBSCourMat::Brume || Mat == EBSCourMat::Poussiere || Mat == EBSCourMat::Escarbille)
					{
						continue;
					}
					for (const FVector& V : B.Sections[m].Vertices)
					{
						// Unreal (cm) → Godot (m), pose du bloc comprise
						const FVector P = (B.AxisX * V.X + B.AxisY * V.Y + B.AxisZ * V.Z + B.Origin) * 0.01;
						const FVector2D G(P.Y, -P.X);
						if (std::fabs(G.X) > Edge || std::fabs(G.Y) > Edge)
						{
							continue;
						}
						Tall += P.Z > 1.6 ? 1 : 0;
						Ghost += P.Z > L.WalkHeight(G) + 0.35 && L.IsOpen(G, 0.25) ? 1 : 0;   // une moulure, un drap qui pend dépassent un peu
					}
				}
			}
			BS_EQ("rien de plus haut que 1,60 m dans les murs", Tall, 0);
			BS_EQ("aucun volume visible sans collision", Ghost, 0);
		}
	}
	BS_PASS;
}

BS_TEST(FBSCourCollisionTest, "BestSlayer.Arena.Cour.CollisionsMatchLayout")
{
	using namespace BSCourDecorTest;
	for (const uint64 Seed : {3ull, 12ull, 401ull, 9001ull})
	{
		bool bOk = false;
		const FBSCourLayout L = Laid(EBSCourPlace::Nuit, Seed, bOk);
		FBSCourCollision C;
		FBSCourCollision::Build(L, C);
		int32 Plinths = 0, Hulls = 0;
		for (const FBSCourFeature& F : L.Features)
		{
			Plinths += F.Kind == EBSCourFeature::Plinth ? 1 : 0;
			Hulls += F.Kind == EBSCourFeature::Dais || F.Kind == EBSCourFeature::Terrace || F.Kind == EBSCourFeature::Stump ? 1 : 0;
		}
		BS_EQ("quatre murs, un filet, les socles", C.Boxes.Num(), 5 + Plinths);
		BS_EQ("un volume par estrade, terrasse et fût", C.Hulls.Num(), Hulls);
		// le sol maillé passe par la hauteur du relief, bassins compris, et regarde vers le haut
		double Worst = 0.0, Low = 0.0;
		for (const FVector& V : C.FloorVertices)
		{
			Worst = std::fmax(Worst, std::fabs(V.Z * 0.01 - L.GroundHeight(FVector2D(V.Y * 0.01, -V.X * 0.01))));
			Low = std::fmin(Low, V.Z);
		}
		BS_NEAR("sol à la hauteur du relief", Worst, 0.0, 1e-6);
		BS_TRUE("au moins un bassin", Low < -25.0);
		int32 Down = 0;
		for (int32 t = 0; t + 2 < C.FloorTriangles.Num(); t += 3)
		{
			const FVector A = C.FloorVertices[C.FloorTriangles[t]];
			Down += Cross(C.FloorVertices[C.FloorTriangles[t + 2]] - A, C.FloorVertices[C.FloorTriangles[t + 1]] - A).Z > 0.0 ? 0 : 1;
		}
		BS_EQ("sol tourné vers le haut", Down, 0);
		BS_TRUE("sol léger", C.FloorTriangles.Num() / 3 < 6000);
	}
	bool bOk = false;
	const FBSCourLayout Obs = Laid(EBSCourPlace::Observatoire, 1, bOk);
	FBSCourCollision C;
	FBSCourCollision::Build(Obs, C);
	BS_EQ("observatoire : quatre murs et un sol", C.Boxes.Num(), 5);
	BS_EQ("observatoire : deux socles", C.Hulls.Num(), 2);
	BS_PASS;
}

BS_TEST(FBSCourBossPathTest, "BestSlayer.Arena.Cour.BossDoorReachesCourt")
{
	using namespace BSCourDecorTest;
	bool bOk = false;
	constexpr double BossBody = 2.55;
	int32 Bad = 0, Blocked = 0, Rough = 0, Cleared = 0;
	double Nearest = 99.0;
	for (uint64 Seed = 1; Seed <= 200; ++Seed)
	{
		const FBSCourLayout L = Laid(EBSCourPlace::Nuit, Seed, bOk);
		const FVector2D Fight = L.BossEntry();
		// au sol de la cour, debout : ni sur les marches de la terrasse, ni sur une estrade, ni contre un obstacle
		Bad += L.Door.bPresent && L.IsOpen(Fight, BossBody) && L.CanStand(Fight, 1.2) ? 0 : 1;
		FBSCourLayout Raw = L;
		Raw.Generate(L.ReliefSeed);
		Cleared += Raw.Features.Num() != L.Features.Num() ? 1 : 0;
		Nearest = FMath::Min(Nearest, Fight.X);
		// trajet de sortie sur la vraie disposition : rien de solide dans la cour, aucune marche qu'il ne puisse suivre
		bool bThrough = false;
		double Was = L.WalkHeight(FVector2D(29.0, L.Door.AlongM));
		for (double X = 29.0; X > Fight.X; X -= 0.4)
		{
			const FVector2D P(X, L.Door.AlongM);
			const double Z = L.WalkHeight(P);
			bThrough = bThrough || (X < 26.2 && !L.IsOpen(P, BossBody));
			Rough += Z - Was > 0.25 ? 1 : 0;
			Was = Z;
		}
		Blocked += bThrough ? 1 : 0;
	}
	BS_EQ("place du boss plate et libre", Bad, 0);
	BS_EQ("rien de solide sur sa sortie, corps entier", Blocked, 0);
	BS_TRUE("le relief de Godot ne change presque jamais", Cleared > 0 && Cleared <= 24);
	std::printf("places du boss : %d prises, %d sorties barrées sur 200, %d reliefs dégagés, au plus près x = %.1f m\n", Bad, Blocked, Cleared, Nearest);
	BS_EQ("aucune marche montante sur sa sortie", Rough, 0);
	BS_NEAR("il combat toujours à la même place : même longueur, même vitesse de sortie", Nearest, 23.6, 1.0e-4);
	BS_PASS;
}

BS_TEST(FBSCourNoTwinTest, "BestSlayer.Arena.Cour.NoTwinFaces")
{
	using namespace BSCourDecorTest;
	for (const EBSCourPlace Place : AllPlaces)
	{
		bool bOk = false;
		const FBSCourLayout L = Laid(Place, 12, bOk);
		const std::unique_ptr<FBSCourDecor> D = std::make_unique<FBSCourDecor>();
		FBSCourDecor::Build(L, *D);
		// deux faces au même endroit, tournées du même côté : elles scintillent en jeu
		std::set<std::array<long long, 6>> Seen;
		int32 Twins = 0;
		for (const FBSCourBlock& B : D->Blocks)
		{
			for (int32 m = 0; m < static_cast<int32>(EBSCourMat::Count); ++m)
			{
				const FBSCourSection& S = B.Section(static_cast<EBSCourMat>(m));
				if (B.bShadowOnly || CourIsSprite(static_cast<EBSCourMat>(m)))
				{
					continue;
				}
				for (int32 t = 0; t + 2 < S.Triangles.Num(); t += 3)
				{
					const FVector& P0 = S.Vertices[S.Triangles[t]], & P1 = S.Vertices[S.Triangles[t + 1]], & P2 = S.Vertices[S.Triangles[t + 2]];
					const FVector N = Cross(P1 - P0, P2 - P0);
					if (Dot(N, N) < 1.0)
					{
						continue;
					}
					const FVector G = B.Origin + B.AxisX * ((P0.X + P1.X + P2.X) / 3.0) + B.AxisY * ((P0.Y + P1.Y + P2.Y) / 3.0) + B.AxisZ * ((P0.Z + P1.Z + P2.Z) / 3.0);
					const FVector W = B.AxisX * N.X + B.AxisY * N.Y + B.AxisZ * N.Z;
					const double Len = std::sqrt(Dot(W, W));
					const std::array<long long, 6> Key = {std::llround(G.X * 20.0), std::llround(G.Y * 20.0), std::llround(G.Z * 20.0),
						std::llround(W.X / Len * 20.0), std::llround(W.Y / Len * 20.0), std::llround(W.Z / Len * 20.0)};
					if (!Seen.insert(Key).second)
					{
						++Twins;
						if (Twins < 12) { std::printf("jumelle : matière %d en (%.2f, %.2f, %.2f) m\n", m, G.X / 100.0, G.Y / 100.0, G.Z / 100.0); }
					}
				}
			}
		}
		std::printf("lieu %d : %d faces jumelles\n", static_cast<int>(Place), Twins);
		BS_EQ("aucune face en double", Twins, 0);
	}
	BS_PASS;
}
