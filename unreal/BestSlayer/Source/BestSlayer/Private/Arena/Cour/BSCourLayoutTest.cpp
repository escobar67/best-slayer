// Disposition de la Cour des Astres Morts contre le vrai Godot 4.7.2 (BSCourGolden.h), règles du relief
// (tests/unit/levels/arena_layout_test.gd) et répartition des portes de vagues sur ses 16 points.
// Cloud : bash unreal/tools/cloud-tests/run.sh cour
// PC : UnrealEditor-Cmd.exe "<abs>/BestSlayer.uproject" -ExecCmds="Automation RunTests BestSlayer.Arena.Cour; Quit" -unattended -nullrhi -stdout

#include "../../Tests/BSTestMacros.h"
#include "../../Tests/BSWaveTestData.h"
#include "Arena/Cour/BSCourLayout.h"
#include "BSCourGolden.h"
#include "BSCourTestData.h"

#include <cmath>
#include <string>

#if defined(BS_CLOUD_TESTS) || WITH_DEV_AUTOMATION_TESTS

namespace BSCourLayoutTest
{
	constexpr int32 CourSeeds = 300;

	/** « 3,7,12 », comme cour.golden.gd. */
	std::string CourIds(const TArray<int32>& Ids)
	{
		std::string Out;
		for (int32 i = 0; i < Ids.Num(); ++i)
		{
			Out += (i > 0 ? "," : "") + std::to_string(Ids[i]);
		}
		return Out;
	}

	/** Sol de la Cour vu par les vagues : comme FBSWaveWorldGround, au niveau de l'arène et libre d'obstacle. */
	class FCourGround final : public IBSWaveGround
	{
	public:
		explicit FCourGround(const FBSCourLayout& InLayout) : Layout(InLayout) {}
		virtual bool IsFree(const FVector2D& P) const override
		{
			return Layout.IsOpen(P, 0.6) && std::fabs(Layout.WalkHeight(P)) < 0.05;
		}

	private:
		const FBSCourLayout& Layout;
	};
}

BS_TEST(FBSCourReadTest, "BestSlayer.Arena.Cour.ReadsGameData")
{
	for (const EBSCourPlace Place : {EBSCourPlace::Nuit, EBSCourPlace::Jour, EBSCourPlace::Observatoire})
	{
		bool bOk = false;
		const FBSCourLayout L = BSCourTestData::Read(Place, bOk);
		BS_TRUE("carte lue sans erreur", bOk);
		EBSCourPlace Back = EBSCourPlace::Nuit;
		BS_TRUE("identifiant connu", FBSCourLayout::PlaceOf(FBSCourLayout::MapIdOf(Place), Back) && Back == Place);
		BS_EQ("16 points de porte", L.GatePoints.Num(), 16);
		BS_TRUE("départs des héros", L.HeroSpawns.Num() >= 4);
		BS_TRUE("astre qui descend", L.Look.StarRotationDeg.X < -20.0 && L.Look.StarEnergy > 0.f);
		BS_TRUE("dalle qu'on enjambe sans marche", L.SlabSize.Y < 0.1);
	}
	bool bOk = false;
	const FBSCourLayout Night = BSCourTestData::Read(EBSCourPlace::Nuit, bOk);
	const FBSCourLayout Day = BSCourTestData::Read(EBSCourPlace::Jour, bOk);
	BS_NEAR("lune de lighting_peint", Night.Look.StarEnergy, 1.15, 1.0e-4);
	BS_NEAR("soleil de lighting_jour", Day.Look.StarRotationDeg.Y, 45.0, 1.0e-4);
	BS_NEAR("braseros presque éteints le jour", Day.Look.BrazierEnergy, 0.6, 1.0e-4);
	BS_NEAR("astrolabe éteint le jour", Day.Look.FocalEnergy, 0.0, 1.0e-6);
	BS_TRUE("nuit et jour ont le même relief", Night.Rules.CenterClear == Day.Rules.CenterClear);
	BS_TRUE("porte dans l'axe est", Night.Door.bPresent && std::fabs(Night.Door.AlongM) < 1.0e-6);
	EBSCourPlace Other = EBSCourPlace::Nuit;
	BS_FALSE("une autre carte n'est pas la Cour", FBSCourLayout::PlaceOf(TEXT("radome"), Other));
	BS_PASS;
}

BS_TEST(FBSCourGodotReliefTest, "BestSlayer.Arena.Cour.SameReliefAsGodot")
{
	bool bOk = false;
	FBSCourLayout L = BSCourTestData::Read(EBSCourPlace::Nuit, bOk);
	BS_TRUE("carte lue", bOk);
	bool bFirst = true;
	long long Master = 0;
	int32 Index = 0, Partie = 0;
	for (const BSCourGolden::FRelief& G : BSCourGolden::Relief)
	{
		if (bFirst || G.Master != Master)
		{
			if (!bFirst)
			{
				BS_EQ("aucun élément de trop", L.Features.Num(), Index);
			}
			bFirst = false;
			Master = G.Master;
			Index = 0;
			++Partie;
			const uint64 Seed = FBSCourLayout::ReliefSeedOf(static_cast<uint64>(G.Master));
			BS_TRUE("même graine de relief", Seed == static_cast<uint64>(G.Seed));
			L.Generate(Seed);
		}
		if (Index >= L.Features.Num())
		{
			BS_TRUE("élément manquant", false);
			break;
		}
		const FBSCourFeature& F = L.Features[Index++];
		BS_EQ("même type", static_cast<int32>(F.Kind), G.Kind);
		BS_NEAR("x", F.Pos.X, G.X, 1.0e-6);
		BS_NEAR("z", F.Pos.Y, G.Z, 1.0e-6);
		BS_NEAR("rotation", F.Rot, G.Rot, 1.0e-6);
		double V[4] = {F.TopHalf, F.Height, F.Run, F.bOcto ? 1.0 : 0.0};
		if (F.Kind == EBSCourFeature::Pit) { V[0] = F.Radius; V[1] = F.Depth; V[2] = F.Rim; V[3] = 0.0; }
		if (F.Kind == EBSCourFeature::Plinth) { V[0] = F.Size.X; V[1] = F.Size.Y; V[2] = F.Size.Z; V[3] = 0.0; }
		if (F.Kind == EBSCourFeature::Stump) { V[0] = F.Radius; V[1] = F.Height; V[2] = 0.0; V[3] = 0.0; }
		if (F.Kind == EBSCourFeature::Terrace) { V[0] = F.Side; V[1] = F.InnerEdge; V[2] = F.Height; V[3] = F.Run; }
		BS_NEAR("mesure 1", V[0], G.A, 1.0e-6);
		BS_NEAR("mesure 2", V[1], G.B, 1.0e-6);
		BS_NEAR("mesure 3", V[2], G.C, 1.0e-6);
		BS_NEAR("mesure 4", V[3], G.D, 1.0e-6);
	}
	BS_EQ("60 parties comparées", Partie, 60);
	for (const BSCourGolden::FGround& G : BSCourGolden::Ground)
	{
		L.Generate(FBSCourLayout::ReliefSeedOf(static_cast<uint64>(G.Master)));
		BS_NEAR("même pente de bassin", L.GroundHeight(FVector2D(G.X, G.Z)), G.Height, 1.0e-4);
	}
	BS_PASS;
}

BS_TEST(FBSCourRulesTest, "BestSlayer.Arena.Cour.CenterClearAndWalkable")
{
	using namespace BSCourLayoutTest;
	bool bOk = false;
	FBSCourLayout L = BSCourTestData::Read(EBSCourPlace::Nuit, bOk);
	double WorstReach = 1.0;
	for (int32 S = 0; S < CourSeeds; ++S)
	{
		L.Generate(FBSCourLayout::ReliefSeedOf(static_cast<uint64>(S)));
		int32 Pits = 0, Daises = 0, Stumps = 0;
		for (const FBSCourFeature& F : L.Features)
		{
			Pits += F.Kind == EBSCourFeature::Pit;
			Daises += F.Kind == EBSCourFeature::Dais;
			Stumps += F.Kind == EBSCourFeature::Stump;
			BS_TRUE("pente gravissable à pied", F.SlopeDeg() <= L.Rules.MaxSlopeDeg + 1.0e-6);
			if (F.Kind != EBSCourFeature::Terrace)
			{
				BS_TRUE("centre dégagé", F.Pos.Size() - F.Footprint() >= L.Rules.CenterClear - 1.0e-4);
			}
			if (F.Kind == EBSCourFeature::Dais)
			{
				BS_NEAR("plateau du dais à sa hauteur", L.WalkHeight(F.Pos), F.Height, 1.0e-9);
				const TArray<FVector2D> Foot = F.DaisOutline(F.Run);
				for (const FVector2D& P : Foot)
				{
					BS_NEAR("pied de rampe au sol", L.WalkHeight(P), 0.0, 1.0e-6);
				}
			}
		}
		BS_TRUE("1 à 2 bassins, 2 à 3 dais, 2 à 4 fûts au plus", Pits <= 2 && Daises <= 3 && Stumps <= 4);
		if (S < 40)
		{
			WorstReach = FMath::Min(WorstReach, L.ReachableRatio(0.5, 0.9));   // corps du Tank
		}
	}
	BS_TRUE("tout le sol atteignable par un Tank", WorstReach > 0.995);
	L.Generate(FBSCourLayout::ReliefSeedOf(12));
	BS_NEAR("terrasse est", L.WalkHeight(FVector2D(29.0, 0.0)), 0.8, 1.0e-9);
	BS_NEAR("pied de la terrasse", L.WalkHeight(FVector2D(-26.2, 0.0)), 0.0, 1.0e-9);
	BS_PASS;
}

BS_TEST(FBSCourObservatoryTest, "BestSlayer.Arena.Cour.ObservatoryPoints")
{
	bool bOk = false;
	FBSCourLayout L = BSCourTestData::Read(EBSCourPlace::Observatoire, bOk);
	BS_TRUE("observatoire lu", bOk);
	L.Generate(123);
	BS_EQ("pas de relief tiré au sort", L.Features.Num(), 0);
	for (const FVector2D& P : L.HeroSpawns) { BS_TRUE("départ de héros libre", L.IsOpen(P, 0.6)); }
	for (const FVector2D& P : L.EnemySpawns) { BS_TRUE("apparition libre", L.IsOpen(P, 0.6)); }
	BS_TRUE("boss au nord, corps de 2,55 m", L.IsOpen(L.BossEntry(), 2.55) && L.BossEntry().Y < -10.0);
	BS_TRUE("tout le sol atteignable", L.ReachableRatio(0.5, 0.9) > 0.995);
	BS_PASS;
}

// --- Portes des vagues --------------------------------------------------------------------------------------------------

BS_TEST(FBSCourGodotGatesTest, "BestSlayer.Arena.Cour.SameGatesAsGodot")
{
	const TArray<FVector2D> Heroes = {FVector2D(3.0, -14.0)};
	const BSWaveTestData::FGround Ground;
	FBSGameRng Rng;
	TArray<int32> Previous;
	int32 Index = 0;
	for (const BSCourGolden::FGates& G : BSCourGolden::Gates)
	{
		const FBSWaveTables T = BSWaveTestData::Tables(TEXT("normal"), FString(G.Map), true);
		if (Index++ % 6 == 0)   // six vagues par graine
		{
			Rng.SetSeed(static_cast<uint64>(G.Seed));
			Previous.Reset();
		}
		const TArray<int32> Ids = BSWaveGates::Pick(G.Count, Previous, Heroes, T, Rng, Ground);
		const TArray<int32> More = BSWaveGates::PickMore(Ids, 4, Previous, Heroes, T, Rng, Ground);
		BS_TRUE("mêmes portes que Godot", BSCourLayoutTest::CourIds(Ids) == G.Ids);
		BS_TRUE("mêmes portes de Faille que Godot", BSCourLayoutTest::CourIds(More) == G.More);
		BS_NEAR("même écart", BSWaveGates::WidestGapDegrees(T.GatePoints, Ids), G.Gap, 1.0e-3);
		Previous = Ids;
	}
	BS_EQ("120 vagues comparées", Index, 120);
	BS_PASS;
}

BS_TEST(FBSCourGateSpreadTest, "BestSlayer.Arena.Cour.GatesSpreadOnRelief")
{
	using namespace BSCourLayoutTest;
	bool bOk = false;
	FBSCourLayout L = BSCourTestData::Read(EBSCourPlace::Nuit, bOk);
	const FBSWaveTables T = BSWaveTestData::Tables(TEXT("normal"), TEXT("cour"), true);
	const TArray<FVector2D> Heroes = {FVector2D(0.0, 0.0)};
	int32 Drawn[16] = {};
	int32 OneSide = 0, Waves = 0, FewestUsable = 16, FewestSlabs = 16;
	for (int32 S = 0; S < CourSeeds; ++S)
	{
		L.Generate(FBSCourLayout::ReliefSeedOf(static_cast<uint64>(S)));
		const FCourGround Ground(L);
		int32 Usable = 0;
		for (const FVector2D& P : L.GatePoints)
		{
			Usable += BSWaveGates::IsUsable(P, Heroes, T, Ground);
		}
		FewestUsable = FMath::Min(FewestUsable, Usable);
		const TArray<FVector2D> Slabs = L.SlabPoints();
		FewestSlabs = FMath::Min(FewestSlabs, Slabs.Num());
		for (const FVector2D& P : Slabs)
		{
			BS_TRUE("dalle sur sol plat, au bord", P.Size() >= L.SlabMinRadius && std::fabs(L.WalkHeight(P)) < 1.0e-9);
		}
		FBSGameRng Rng(static_cast<uint64>(S));
		TArray<int32> Previous;
		for (int32 W = 0; W < 8; ++W)
		{
			const int32 Wanted = 3;
			const TArray<int32> Ids = BSWaveGates::Pick(Wanted, Previous, Heroes, T, Rng, Ground);
			BS_EQ("autant de portes que demandé", Ids.Num(), Wanted);
			for (int32 i = 0; i < Ids.Num(); ++i)
			{
				++Drawn[Ids[i]];
				BS_TRUE("porte sur sol libre", Ground.IsFree(L.GatePoints[Ids[i]]));
				BS_FALSE("jamais une porte de la vague d'avant", Previous.Contains(Ids[i]));
			}
			OneSide += BSWaveGates::WidestGapDegrees(T.GatePoints, Ids) > 180.0;
			++Waves;
			Previous = Ids;
		}
	}
	BS_TRUE("au moins 8 portes utilisables sur chaque relief", FewestUsable >= 8);
	BS_TRUE("au moins 3 dalles gravées visibles", FewestSlabs >= 3);
	BS_TRUE("presque jamais toutes les portes du même côté (moins de 2 %)", OneSide * 50 < Waves);
	for (const int32 Count : Drawn)
	{
		BS_TRUE("chaque porte sert", Count > Waves / 40);
	}
	BS_PASS;
}

#endif
