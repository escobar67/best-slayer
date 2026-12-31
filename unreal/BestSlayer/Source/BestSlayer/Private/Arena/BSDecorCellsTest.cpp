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
