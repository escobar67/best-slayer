// Chaîne du Contremaître (Presentation/BSChainSim) : elle pend, traîne, se lance avec ses propres maillons et revient.
// Cloud : unreal/tools/cloud-tests/run.sh depouilles.

#include <cstdio>
#include "BSTestMacros.h"
#include "BSVfxTestData.h"
#include "Presentation/BSChainSim.h"

namespace BSChainSimTestKit
{
	/** Chaîne du robot à l'échelle du jeu (os du GLB × 3,15). */
	FBSChainShape Robot()
	{
		FBSChainShape S;
		S.Offsets = {0.0, 86.3, 172.3, 258.3, 346.5};
		S.EndCm = 94.5;
		S.ReachCm = 94.5;
		S.TailCm = 55.8;
		return S;
	}

	bool Make(FBSChainSim& Out)
	{
		FBSFlatJson Json;
		if (!BSVfxTestData::LoadTuned(TEXT("bosses"), Json)) { return false; }
		Out.Setup(Robot(), Json, TEXT("contremaitre"));
		return true;
	}

	double Length(const TArray<FVector>& P)
	{
		double Sum = 0.0;
		for (int32 I = 1; I < P.Num(); ++I) { Sum += (P[I] - P[I - 1]).Size(); }
		return Sum;
	}
}

BS_TEST(FBSChainHangTest, "BestSlayer.Presentation.Chain.HangsAndTrails")
{
	using namespace BSChainSimTestKit;
	FBSChainSim Sim;
	BS_TRUE("données", Make(Sim));
	FBSChainInput In;
	In.Hand = FVector(0, 0, 600);
	for (int32 I = 0; I < 60; ++I) { Sim.Tick(In, 1.f / 60.f); }
	BS_EQ("cinq os et le bout", Sim.GetJoints().Num(), 6);
	BS_NEAR("elle pend droit", Sim.GetJoints().Last().X, 0.0, 1.0);
	BS_NEAR("à sa longueur", Length(Sim.GetJoints()), Robot().LengthCm(), 6.0);
	BS_FALSE("dans le poing", Sim.IsOut());

	// Le boss avance à 6 m/s : le crochet reste en arrière, puis se balance devant à l'arrêt
	double Behind = 0.0, Ahead = 0.0, Stretch = 0.0;
	for (int32 I = 0; I < 60; ++I)
	{
		In.Hand.X += 10.0;
		Sim.Tick(In, 1.f / 60.f);
		Behind = FMath::Max(Behind, In.Hand.X - Sim.GetJoints().Last().X);
		Stretch = FMath::Max(Stretch, FMath::Abs(Length(Sim.GetJoints()) - Robot().LengthCm()));
	}
	for (int32 I = 0; I < 180; ++I)
	{
		Sim.Tick(In, 1.f / 60.f);
		Ahead = FMath::Max(Ahead, Sim.GetJoints().Last().X - In.Hand.X);
	}
	BS_TRUE("elle traîne derrière", Behind > 60.0);
	BS_TRUE("elle se balance à l'arrêt", Ahead > 25.0);
	BS_TRUE("sans s'étirer", Stretch < 20.0);
	for (int32 I = 0; I < 900; ++I) { Sim.Tick(In, 1.f / 60.f); }
	BS_NEAR("puis se calme", Sim.GetJoints().Last().X - In.Hand.X, 0.0, 6.0);

	// Une réapparition loin de là ne la tire pas à travers l'arène
	In.Hand = FVector(3000, 2000, 600);
	Sim.Tick(In, 1.f / 60.f);
	BS_NEAR("remise sous le poing", Sim.GetJoints().Last().X, 3000.0, 5.0);
	BS_PASS;
}

BS_TEST(FBSChainCalmTest, "BestSlayer.Presentation.Chain.NeFouettePasBossATerre")
{
	using namespace BSChainSimTestKit;
	// Le poing s'abat en un tiers de seconde, puis un coup le soulève : le crochet ne monte jamais au-dessus de lui
	const auto Highest = [](bool bCalm)
	{
		FBSChainSim Sim;
		if (!Make(Sim)) { return 1.0e6; }
		FBSChainInput In;
		In.Hand = FVector(0, 0, 515);
		for (int32 I = 0; I < 60; ++I) { Sim.Tick(In, 1.f / 60.f); }
		In.bCalm = bCalm;
		double Top = -1.0e6;
		for (int32 I = 0; I < 120; ++I)
		{
			if (I < 20) { In.Hand = In.Hand + FVector(14, 0, -20); }
			else if (I >= 50 && I < 56) { In.Hand = In.Hand + FVector(18, 0, 30); }
			else if (I >= 60 && I < 78) { In.Hand = In.Hand + FVector(-6, 0, -10); }
			Sim.Tick(In, 1.f / 60.f);
			if (I > 20) { Top = FMath::Max(Top, Sim.GetJoints().Last().Z); }
		}
		return Top;
	};
	std::printf("  crochet au plus haut : %.0f cm, a terre %.0f cm\n", Highest(false), Highest(true));
	BS_TRUE("le crochet reste près du sol", Highest(true) < 120.0);
	BS_PASS;
}

BS_TEST(FBSChainFloorTest, "BestSlayer.Presentation.Chain.DragsOnTheFloorAroundTheLegs")
{
	using namespace BSChainSimTestKit;
	FBSChainSim Sim;
	BS_TRUE("données", Make(Sim));
	FBSChainInput In;
	In.Hand = FVector(0, 0, 260);
	FBSChainPost Leg;
	Leg.A = FVector(-140, 0, 0);
	Leg.B = FVector(-140, 0, 320);
	Leg.RadiusCm = 63.0;
	double Lowest = 1000.0, Scrape = 0.0, Nearest = 1000.0;
	for (int32 I = 0; I < 240; ++I)
	{
		if (I >= 60 && I < 180) { In.Hand.X += 8.0; Leg.A.X += 8.0; Leg.B.X += 8.0; }
		In.Posts = {Leg};
		Sim.Tick(In, 1.f / 60.f);
		for (int32 J = 1; J < 6; ++J)
		{
			const FVector P = Sim.GetJoints()[J];
			Lowest = FMath::Min(Lowest, P.Z);
			if (P.Z < 320.0) { Nearest = FMath::Min(Nearest, FVector(P.X - Leg.A.X, P.Y, 0).Size()); }
		}
		if (I > 90 && I < 180) { Scrape = FMath::Max(Scrape, Sim.GetScrape()); }
	}
	BS_TRUE("jamais sous le sol", Lowest > 4.0);
	BS_TRUE("jamais dans la jambe", Nearest > 55.0);
	BS_TRUE("le crochet racle en marchant", Scrape > 150.0);
	for (int32 I = 0; I < 120; ++I) { Sim.Tick(In, 1.f / 60.f); }
	BS_TRUE("et se tait à l'arrêt", Sim.GetScrape() < 20.0);
	BS_PASS;
}

BS_TEST(FBSChainThrowTest, "BestSlayer.Presentation.Chain.ThrownWithItsOwnLinks")
{
	using namespace BSChainSimTestKit;
	const FBSChainShape Shape = Robot();
	for (const float Rate : {30.f, 60.f, 144.f})
	{
		FBSChainSim Sim;
		BS_TRUE("données", Make(Sim));
		FBSChainInput In;
		In.Hand = FVector(0, 0, 480);
		for (int32 I = 0; I < 30; ++I) { Sim.Tick(In, 1.f / Rate); }
		In.bThrown = In.bFlying = true;
		double Far = 0.0, Hole = 0.0, Jump = 0.0, Short = 1.0e9;
		int32 Most = 0;
		FVector Was = Sim.GetJoints()[4];
		const auto Look = [&]()
		{
			// Fer du modèle, le long de la chaîne (cm) : dernier os jusqu'à 67,7 ; copie de 3,2 à 98 ; crochet dès 40 avant son os
			FVector From = Sim.GetJoints()[3];
			double Until = 67.7;
			for (const FBSChainLink& Link : Sim.GetLinks())
			{
				Hole = FMath::Max(Hole, (Link.At - From).Size() + 3.2 - Until);
				From = Link.At;
				Until = 98.0;
			}
			Hole = FMath::Max(Hole, (Sim.GetJoints()[4] - From).Size() - 40.0 - Until);
			Most = FMath::Max(Most, Sim.GetLinks().Num());
			Short = FMath::Min(Short, Length(Sim.GetJoints()));
			Jump = FMath::Max(Jump, (Sim.GetJoints()[4] - Was).Size() * static_cast<double>(Rate));
			Was = Sim.GetJoints()[4];
		};
		while (Far < 1400.0)
		{
			Far = FMath::Min(Far + 3000.0 / static_cast<double>(Rate), 1400.0);
			In.Hook = FVector(Far, 0, 140);
			Sim.Tick(In, 1.f / Rate);
			Look();
		}
		BS_TRUE("le crochet arrive sur sa cible", (Sim.GetJoints().Last() - In.Hook).Size() < 5.0);
		BS_TRUE("des copies comblent les 14 m", Most >= 12 && Most <= FBSChainSim::MaxLinks);
		In.bFlying = false;
		In.bPlanted = true;
		for (int32 I = 0; I < static_cast<int32>(Rate); ++I) { Sim.Tick(In, 1.f / Rate); Look(); }
		BS_TRUE("planté au sol", Sim.GetJoints().Last().Z < 40.0 && Sim.GetJoints().Last().Z > 4.0);
		In.bThrown = In.bPlanted = false;
		for (int32 I = 0; I < static_cast<int32>(Rate * 0.4f); ++I) { Sim.Tick(In, 1.f / Rate); Look(); }
		BS_FALSE("revenue dans le poing", Sim.IsOut());
		BS_EQ("plus une copie", Sim.GetLinks().Num(), 0);
		BS_TRUE("sans trou", Hole < 2.0);
		BS_TRUE("jamais tassée", Short > Shape.LengthCm() * 0.9);
		BS_TRUE("sans téléportation", Jump < 14000.0);
		for (int32 I = 0; I < static_cast<int32>(Rate); ++I) { Sim.Tick(In, 1.f / Rate); }
		BS_NEAR("à sa longueur", Length(Sim.GetJoints()), Shape.LengthCm(), 8.0);
	}
	BS_PASS;
}
