// Voisins par grille et ennemis lointains (Enemies/BSCrowdGrid, Presentation/BSFarCrowd). Cloud : run.sh livrable.

#include "BSTestMacros.h"
#include "Enemies/BSCrowdGrid.h"
#include "Enemies/BSSeparation.h"
#include "Presentation/BSFarCrowd.h"

#if defined(BS_CLOUD_TESTS)
#include <cstdio>
#endif

namespace BSCrowdGridTestKit
{
	/** Tirage à graine fixe : le test se rejoue à l'identique. */
	struct FDice
	{
		uint32 State = 20261224u;
		double Next() { State = State * 1664525u + 1013904223u; return static_cast<double>(State >> 8) / 16777216.0; }
		double In(double Low, double High) { return Low + (High - Low) * Next(); }
	};

	struct FWalker
	{
		FVector Pos;
		int32 Id = -1;
		bool bFlying = false;
		bool bDead = false;
		bool bGone = false;
	};

	bool Same(const FBSSeparation& A, const FBSSeparation& B)
	{
		if (A.Aways.Num() != B.Aways.Num() || A.Push.X != B.Push.X || A.Push.Y != B.Push.Y) { return false; }
		for (int32 I = 0; I < A.Aways.Num(); ++I)
		{
			if (A.Aways[I].X != B.Aways[I].X || A.Aways[I].Y != B.Aways[I].Y) { return false; }
		}
		return true;
	}
}

BS_TEST(FBSCrowdGridSameTest, "BestSlayer.Livrable.Voisins.MemeResultat")
{
	using namespace BSCrowdGridTestKit;
	constexpr double MinCm = 140.0;
	constexpr double Look = 1.25;
	FDice Dice;
	FBSCrowdGrid Grid;
	TArray<FWalker> Crowd; // dans l'ordre d'arrivée, comme la liste complète
	int32 Bad = 0, Queries = 0, Near = 0, Read = 0, Whole = 0, Stacked = 0;
	for (int32 Step = 0; Step < 600; ++Step)
	{
		int32 Alive = 0;
		for (const FWalker& W : Crowd) { Alive += W.bGone ? 0 : 1; }
		if (Alive < 60)
		{
			FWalker W;
			// Un sur deux naît exactement sur le précédent : le cas où le rang du voisin décide de la direction
			const bool bStack = Crowd.Num() > 0 && !Crowd.Last().bGone && Dice.Next() < 0.5;
			W.Pos = bStack ? Crowd.Last().Pos : FVector(Dice.In(-1500.0, 1500.0), Dice.In(-1500.0, 1500.0), 0.0);
			W.bFlying = bStack ? Crowd.Last().bFlying : Dice.Next() < 0.2;
			W.Id = Grid.Add(W.Pos);
			Crowd.Add(W);
		}
		for (int32 I = 0; I < Crowd.Num(); ++I)
		{
			FWalker& Me = Crowd[I];
			if (Me.bGone) { continue; }
			TArray<FVector> All, Some;
			TArray<int32> Ids, Ranks;
			for (int32 J = 0; J < Crowd.Num(); ++J)
			{
				const FWalker& Other = Crowd[J];
				if (J != I && !Other.bGone && !Other.bDead && Other.bFlying == Me.bFlying) { All.Add(Other.Pos); }
			}
			const auto WhoIs = [&Crowd](int32 Id) { for (const FWalker& W : Crowd) { if (!W.bGone && W.Id == Id) { return &W; } } return static_cast<const FWalker*>(nullptr); };
			const auto Keep = [&WhoIs, &Me](int32 Id) { const FWalker* W = WhoIs(Id); return W != nullptr && !W->bDead && W->bFlying == Me.bFlying; };
			Grid.Around(Me.Id, Me.Pos, MinCm * Look, Ids);
			for (const int32 Id : Ids)
			{
				if (!Keep(Id)) { continue; }
				const FVector There = WhoIs(Id)->Pos;
				const bool bSpot = FBSSeparation::IsSameSpot(Me.Pos, There);
				Stacked += bSpot ? 1 : 0;
				Some.Add(There);
				Ranks.Add(bSpot ? Grid.RankOf(Id, Me.Id, Keep) : 0);
			}
			FBSSeparation Old, New;
			Old.Sense(Me.Pos, All, MinCm, Look);
			New.Sense(Me.Pos, Some, MinCm, Look, &Ranks);
			Bad += Same(Old, New) ? 0 : 1;
			++Queries;
			Near += Old.Aways.Num();
			Read += Ids.Num();
			Whole += All.Num();
			// Le pas suivant : marche, ruée, téléportation, mort, disparition
			const double Luck = Dice.Next();
			const double Reach = Luck < 0.004 ? 1500.0 : (Luck < 0.05 ? 35.0 : 6.0);
			Me.Pos = Luck < 0.004 ? FVector(Dice.In(-Reach, Reach), Dice.In(-Reach, Reach), 0.0) : Me.Pos + FVector(Dice.In(-Reach, Reach), Dice.In(-Reach, Reach), 0.0);
			Grid.Move(Me.Id, Me.Pos);
			if (Luck > 0.998) { Me.bDead = true; }
			if (Me.bDead && Dice.Next() < 0.05) { Me.bGone = true; Grid.Remove(Me.Id); }
		}
	}
	BS_EQ("chaque relevé est identique au bit près", Bad, 0);
	BS_TRUE("le test a vu de vrais voisins", Near > 2000);
	BS_TRUE("le test a vu des ennemis confondus", Stacked > 20);
	BS_TRUE("trois fois moins de voisins lus", Read * 3 < Whole);
#if defined(BS_CLOUD_TESTS)
	std::printf("\t%d relevés identiques, %.1f ennemis lus par relevé au lieu de %.1f\n", Queries, static_cast<double>(Read) / Queries, static_cast<double>(Whole) / Queries);
#endif
	BS_PASS;
}

BS_TEST(FBSFarCrowdTest, "BestSlayer.Livrable.Voisins.Lointains")
{
	FBSFarCrowd Far;
	BS_EQ("sans réglage : maillage plein", Far.LevelOf(80.f, 0, 3), 0);
	BS_FALSE("sans réglage : pose à chaque image", Far.IsSpaced(80.f, false, false));
	Far.LevelsM.Add(12.f);
	Far.LevelsM.Add(22.f);
	Far.PoseM = 12.f;
	BS_EQ("de près : plein", Far.LevelOf(11.f, 0, 3), 0);
	BS_EQ("12 m : premier niveau", Far.LevelOf(12.5f, 0, 3), 1);
	BS_EQ("22 m : second niveau", Far.LevelOf(23.f, 1, 3), 2);
	BS_EQ("maillage à un seul niveau : plein", Far.LevelOf(40.f, 0, 1), 0);
	BS_EQ("au seuil, pas de retour immédiat", Far.LevelOf(11.f, 1, 3), 1);
	BS_EQ("retour franc sous la marge", Far.LevelOf(10.f, 1, 3), 0);
	Far.Reach = 0.5f;
	BS_EQ("qualité basse : premier niveau deux fois plus près", Far.LevelOf(6.5f, 0, 3), 1);
	BS_EQ("qualité basse : second niveau aussi", Far.LevelOf(11.5f, 1, 3), 2);
	BS_TRUE("qualité basse : pose espacée plus près", Far.IsSpaced(7.f, false, false));
	Far.FloorsM.Add(10.f);
	Far.FloorsM.Add(14.f);
	BS_EQ("plancher : modèle plein en mêlée, même en qualité basse", Far.LevelOf(9.5f, 0, 3), 0);
	BS_EQ("plancher du second niveau", Far.LevelOf(13.5f, 1, 3), 1);
	BS_FALSE("plancher : pose à chaque image en mêlée", Far.IsSpaced(9.5f, false, false));
	Far.Reach = 1.f;
	BS_EQ("très haute : distances du fichier, plancher sans effet", Far.LevelOf(11.f, 0, 3), 0);
	BS_TRUE("un marcheur lointain est espacé", Far.IsSpaced(14.f, false, false));
	BS_FALSE("jamais celui qui frappe", Far.IsSpaced(30.f, true, true));
	BS_TRUE("à 90°, la distance est la vraie", FMath::Abs(FBSFarCrowd::SeenM(1500.0, 90.f) - 15.f) < 0.01f);
	BS_TRUE("un plan serré rapproche : modèle plein à 15 m", Far.LevelOf(FBSFarCrowd::SeenM(1500.0, 50.f), 0, 3) == 0);
	BS_PASS;
}
