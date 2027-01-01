// Découpe du décor en cellules (BSDecorCells) : rien de perdu, rien de changé, boîtes justes ; et niveaux de qualité du jeu.
// Cloud : unreal/tools/cloud-tests/run.sh cour ; PC : Automation RunTests BestSlayer.Arena.Cells

#include "Arena/BSDecorCells.h"
#include "Arena/Cour/BSCourDecor.h"
#include "Core/BSQualityTiers.h"
#include "Cour/BSCourTestData.h"
#include "../Tests/BSTestMacros.h"

#include <memory>
#include <vector>

namespace BSDecorCellsTest
{
	bool SameCorner(const FVector& A, const FVector& B) { return A.X == B.X && A.Y == B.Y && A.Z == B.Z; }

	/** Bande de carrés le long de X, deux triangles par mètre. */
	void Strip(int32 Count, TArray<FVector>& V, TArray<int32>& T)
	{
		for (int32 I = 0; I <= Count; ++I)
		{
			V.Add(FVector(I * 100.0, 0.0, 0.0));
			V.Add(FVector(I * 100.0, 100.0, 0.0));
		}
		for (int32 I = 0; I < Count; ++I)
		{
			for (const int32 K : {0, 1, 2, 2, 1, 3}) { T.Add(I * 2 + K); }
		}
	}
}

BS_TEST(FBSDecorCellsCourTest, "BestSlayer.Arena.Cells.CourKeepsEveryTriangle")
{
	using namespace BSDecorCellsTest;
	bool bOk = false;
	FBSCourLayout L = BSCourTestData::Read(EBSCourPlace::Nuit, bOk);
	BS_TRUE("données lues", bOk);
	L.Generate(FBSCourLayout::ReliefSeedOf(7));
	const std::unique_ptr<FBSCourDecor> D = std::make_unique<FBSCourDecor>();
	FBSCourDecor::Build(L, *D);
	int32 Lost = 0, Changed = 0, Outside = 0, Heavy = 0, Cells = 0;
	const FBSDecorCellRule Rule;
	for (const FBSCourBlock& B : D->Blocks)
	{
		TArray<FBSDecorSource> Sources;
		for (int32 M = 0; M < static_cast<int32>(EBSCourMat::Count); ++M)
		{
			if (!B.Sections[M].IsEmpty()) { Sources.Add({&B.Sections[M].Vertices, &B.Sections[M].Triangles, M}); }
		}
		// chaque triangle d'origine se retrouve une fois, mêmes sommets, même sens, dans une seule cellule
		std::vector<std::vector<int>> Found(static_cast<size_t>(EBSCourMat::Count));
		for (const FBSDecorSource& S : Sources) { Found[static_cast<size_t>(S.Id)].assign(static_cast<size_t>(S.Triangles->Num() / 3), 0); }
		for (const FBSDecorCell& Cell : BSDecorCells::Split(Sources, Rule))
		{
			++Cells;
			const FVector Size = Cell.Max - Cell.Min;
			Heavy += Cell.TriangleCount() > Rule.MaxTriangles && FMath::Max(Size.X, FMath::Max(Size.Y, Size.Z)) > 2.0 * Rule.MinSizeCm ? 1 : 0;
			for (const FBSDecorPart& Part : Cell.Parts)
			{
				const FBSCourSection& From = B.Sections[Part.Id];
				const TArray<FVector> Placed = BSDecorCells::Pick(From.Vertices, Part.Vertices);
				for (const FVector& P : Placed)
				{
					Outside += P.X < Cell.Min.X || P.Y < Cell.Min.Y || P.Z < Cell.Min.Z || P.X > Cell.Max.X || P.Y > Cell.Max.Y || P.Z > Cell.Max.Z ? 1 : 0;
				}
				int32 Next = 0;   // l'ordre d'origine est gardé : la recherche avance
				for (int32 I = 0; I + 2 < Part.Triangles.Num(); I += 3)
				{
					const int32 A = Part.Vertices[Part.Triangles[I]], E = Part.Vertices[Part.Triangles[I + 1]], C = Part.Vertices[Part.Triangles[I + 2]];
					while (Next + 2 < From.Triangles.Num() && !(From.Triangles[Next] == A && From.Triangles[Next + 1] == E && From.Triangles[Next + 2] == C)) { Next += 3; }
					if (Next + 2 >= From.Triangles.Num()) { ++Changed; break; }
					Changed += SameCorner(Placed[Part.Triangles[I]], From.Vertices[A]) ? 0 : 1;
					++Found[static_cast<size_t>(Part.Id)][static_cast<size_t>(Next / 3)];
					Next += 3;
				}
			}
		}
		for (const std::vector<int>& Section : Found)
		{
			for (const int Times : Section) { Lost += Times == 1 ? 0 : 1; }
		}
	}
	BS_EQ("chaque triangle une fois et une seule", Lost, 0);
	BS_EQ("aucun triangle changé", Changed, 0);
	BS_EQ("aucun sommet hors de sa boîte", Outside, 0);
	BS_EQ("aucune cellule trop lourde qui pouvait se couper", Heavy, 0);
	BS_TRUE("la cour est vraiment découpée, sans noyer le processeur", Cells > 60 && Cells < 260);
	BS_PASS;
}

BS_TEST(FBSDecorCellsEdgeTest, "BestSlayer.Arena.Cells.Edges")
{
	using namespace BSDecorCellsTest;
	BS_EQ("rien à couper", BSDecorCells::Split(TArray<FBSDecorSource>()).Num(), 0);
	TArray<FVector> V;
	TArray<int32> T;
	Strip(16, V, T);
	TArray<FBSDecorSource> One;
	One.Add({&V, &T, 5});
	FBSDecorCellRule Rule;
	Rule.MaxTriangles = 8;
	Rule.MinSizeCm = 100.0;
	const TArray<FBSDecorCell> Cells = BSDecorCells::Split(One, Rule);
	BS_EQ("32 triangles, 8 au plus", Cells.Num(), 4);
	BS_NEAR("cellule serrée", Cells[0].Max.X - Cells[0].Min.X, 400.0, 1e-6);
	BS_EQ("la matière suit", Cells[0].Parts[0].Id, 5);
	Rule.MinSizeCm = 5000.0;
	BS_EQ("plus petite que le minimum : entière", BSDecorCells::Split(One, Rule).Num(), 1);
	// triangles tous au même endroit : pas de coupe sans fin
	TArray<int32> Same;
	for (int32 I = 0; I < 40; ++I) { for (const int32 K : {0, 1, 2}) { Same.Add(K); } }
	TArray<FBSDecorSource> Pile;
	Pile.Add({&V, &Same, 0});
	Rule.MinSizeCm = 0.0;
	BS_EQ("pile au même point : une cellule", BSDecorCells::Split(Pile, Rule).Num(), 1);
	BS_EQ("un canal absent reste absent", BSDecorCells::Pick(TArray<FVector>(), Cells[0].Parts[0].Vertices).Num(), 0);
	BS_FALSE("les étoffes, que leur matière déplace, restent entières", FBSCourDecor::CanCut(EBSCourMat::Drap));
	BS_TRUE("la pierre se découpe", FBSCourDecor::CanCut(EBSCourMat::Pale));
	BS_PASS;
}

BS_TEST(FBSDecorKeyTest, "BestSlayer.Arena.Cells.NaniteKeys")
{
	// morceaux du décor fixe de la Cour, comme ABSCourArenaActor les fabrique
	const auto Keys = [](EBSCourPlace Place, uint64 Seed, double Noise, double ShiftCm, TArray<FString>& Out, int32& Painted)
	{
		bool bOk = false;
		FBSCourLayout L = BSCourTestData::Read(Place, bOk);
		L.Generate(FBSCourLayout::ReliefSeedOf(Seed));
		L.ClearBossWay();
		const std::unique_ptr<FBSCourDecor> D = std::make_unique<FBSCourDecor>();
		FBSCourDecor::Build(L, *D);
		for (FBSCourBlock& B : D->Blocks)
		{
			TArray<FBSDecorSource> Sources;
			for (int32 M = 0; M < static_cast<int32>(EBSCourMat::Count); ++M)
			{
				// avant la découpe, et pas le même pour chaque sommet : un autre compilateur n'arrondit pas pareil
				for (int32 I = 0; I < B.Sections[M].Vertices.Num(); ++I)
				{
					FVector& V = B.Sections[M].Vertices[I];
					V = V * (1.0 + Noise * ((I * 7) % 5 - 2)) + FVector(0.0, 0.0, I % 3 == 0 ? ShiftCm : 0.0);
				}
				if (B.Name != TEXT("Relief") && !B.bShadowOnly && FBSCourDecor::CanCut(static_cast<EBSCourMat>(M)) && !B.Sections[M].IsEmpty())
				{
					Sources.Add({&B.Sections[M].Vertices, &B.Sections[M].Triangles, M});
					for (const FVector2D& U : B.Sections[M].UV1) { Painted += U.X != 0.0 || U.Y != 0.0 ? 1 : 0; }
				}
			}
			for (const FBSDecorCell& Cell : BSDecorCells::Split(Sources))
			{
				TArray<FBSDecorMeshPart> Parts;
				for (const FBSDecorPart& Part : Cell.Parts)
				{
					const FBSCourSection& S = B.Sections[Part.Id];
					FBSDecorMeshPart Mesh;
					Mesh.Id = Part.Id;
					Mesh.Vertices = BSDecorCells::Pick(S.Vertices, Part.Vertices);
					Mesh.Normals = BSDecorCells::Pick(S.Normals, Part.Vertices);
					Mesh.Colors = BSDecorCells::Pick(S.Colors, Part.Vertices);
					Mesh.Triangles = Part.Triangles;
					Parts.Add(Mesh);
				}
				Out.Add(BSDecorCells::Key(Parts));
			}
		}
		return bOk;
	};
	const auto Same = [](const TArray<FString>& A, const TArray<FString>& B)
	{
		int32 Count = 0;
		for (int32 I = 0; I < FMath::Min(A.Num(), B.Num()); ++I) { Count += A[I] == B[I] ? 1 : 0; }
		return Count;
	};
	int32 Painted = 0;
	TArray<FString> Night, Other, Moved, Day;
	for (const EBSCourPlace Place : {EBSCourPlace::Nuit, EBSCourPlace::Jour, EBSCourPlace::Observatoire})
	{
		TArray<FString> Clean, Rough;
		int32 None = 0;
		Keys(Place, 7, 0.0, 0.0, Clean, None);
		Keys(Place, 7, 1e-15, 0.0, Rough, None);
		BS_EQ("derniers bits des flottants : mêmes morceaux", Same(Clean, Rough), Clean.Num());
	}
	BS_TRUE("nuit lue", Keys(EBSCourPlace::Nuit, 7, 0.0, 0.0, Night, Painted));
	Keys(EBSCourPlace::Nuit, 99, 0.0, 0.0, Other, Painted);
	Keys(EBSCourPlace::Nuit, 7, 0.0, 0.01, Moved, Painted);
	Keys(EBSCourPlace::Jour, 7, 0.0, 0.0, Day, Painted);
	BS_TRUE("le décor fixe donne des morceaux", Night.Num() > 40 && Night[0].Len() == 16);
	BS_EQ("autre graine : mêmes morceaux, rien à refaire", Same(Night, Other), Night.Num());
	BS_EQ("un sommet sur trois monté d'un dixième de millimètre : tous refaits", Same(Night, Moved), 0);
	int32 Twins = 0, Shared = 0;
	for (int32 I = 0; I < Night.Num(); ++I)
	{
		for (int32 J = I + 1; J < Night.Num(); ++J) { Twins += Night[I] == Night[J] ? 1 : 0; }
		Shared += Day.Contains(Night[I]) ? 1 : 0;
	}
	BS_EQ("deux morceaux, deux noms", Twins, 0);
	BS_TRUE("la nuit et le jour partagent leur pierre", Shared * 2 > Night.Num());
	BS_EQ("aucune coordonnée de texture à transporter", Painted, 0);
	BS_PASS;
}

BS_TEST(FBSQualityTiersTest, "BestSlayer.Arena.Cells.QualityTiers")
{
	FBSQualityTiers Tiers;
	BS_NEAR("sans fiche, rien n'est allégé", FBSQualityTiers::At(Tiers.FoeReach, 0), 1.0, 1e-6);
	FBSFlatJson Json;
	const float Foes[] = {0.45f, 0.65f, 0.f, 0.3f};
	for (int32 I = 0; I < 4; ++I) { Json.AddNumber(FBSFlatJson::Key(TEXT("ennemis_distance"), I), Foes[I]); }
	Tiers.Load(Json);
	BS_NEAR("basse", FBSQualityTiers::At(Tiers.FoeReach, 0), 0.45, 1e-6);
	BS_NEAR("une valeur nulle n'efface rien", FBSQualityTiers::At(Tiers.FoeReach, 2), 0.2, 1e-6);
	BS_NEAR("très haute : toujours l'image de référence", FBSQualityTiers::At(Tiers.FoeReach, 3), 1.0, 1e-6);
	BS_NEAR("cinématique : comme très haute", FBSQualityTiers::At(Tiers.FoeReach, 4), 1.0, 1e-6);
	BS_NEAR("niveau inconnu : le plus bas", FBSQualityTiers::At(Tiers.FoeReach, -1), 0.45, 1e-6);
	BS_NEAR("les effets ont leur propre liste", FBSQualityTiers::At(Tiers.FxDensity, 0), 1.0, 1e-6);
	BS_PASS;
}
