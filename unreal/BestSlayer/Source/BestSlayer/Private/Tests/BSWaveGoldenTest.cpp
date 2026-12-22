// Vagues complètes contre des sorties du vrai jeu Godot 4.7.2 (BSWaveGolden.h) : mêmes graines, mêmes vagues.

#include "BSTestMacros.h"
#include "BSWaveGolden.h"
#include "BSWaveTestData.h"
#include "Enemies/Elites/BSEliteRules.h"
#include "Waves/BSWaveCompose.h"
#include "Waves/BSWavePortals.h"
#include "Waves/BSWaveSchedule.h"

namespace
{
	/** Vector3 de Godot est en float : les positions se comparent au dixième de millimètre. */
	constexpr double WaveGoldenPosTol = 1.0e-4;

	FString WaveText(const char* S) { return FString(S); }

	FString WaveAffixLetter(const FString& Affix) { return Affix == TEXT("instable") ? FString(TEXT("n")) : Affix.Mid(0, 1); }

	FString WaveEncode(const TArray<FBSWaveEntry>& Queue)
	{
		static const TArray<FString> Types = {TEXT("faucheur"), TEXT("tireur"), TEXT("tank"), TEXT("petard"), TEXT("fissureur"), TEXT("soigneur"), TEXT("volant")};
		const FString Low = TEXT("ftkpxsv");
		const FString High = TEXT("FTKPXSV");
		FString Out;
		for (const FBSWaveEntry& E : Queue)
		{
			for (int32 i = 0; i < Types.Num(); ++i)
			{
				if (Types[i] == E.TypeId)
				{
					Out = Out + (E.bElite ? High : Low).Mid(i, 1);
				}
			}
			if (E.bElite)
			{
				Out = Out + TEXT("(") + WaveAffixLetter(E.Affix) + (E.Affix2.IsEmpty() ? FString() : WaveAffixLetter(E.Affix2)) + TEXT(")");
			}
		}
		return Out;
	}

	FString WaveIds(const TArray<int32>& Ids)
	{
		FString Out;
		for (int32 i = 0; i < Ids.Num(); ++i)
		{
			Out = Out + (i > 0 ? FString(TEXT(",")) : FString()) + FString::FromInt(Ids[i]);
		}
		return Out;
	}

	/** FString::operator== d'Unreal ignore la casse, qui distingue ici les Élites. */
	bool WaveSame(const FString& A, const FString& B)
	{
		if (A.Len() != B.Len())
		{
			return false;
		}
		const TCHAR* Pa = *A;
		const TCHAR* Pb = *B;
		for (int32 i = 0; i < A.Len(); ++i)
		{
			if (Pa[i] != Pb[i])
			{
				return false;
			}
		}
		return true;
	}
}

BS_TEST(FBSWaveGoldenComposeTest, "BestSlayer.WavesFull.GodotCompositions")
{
	for (const BSWaveGolden::FCompose& G : BSWaveGolden::Compose)
	{
		const FBSWaveTables Base = BSWaveTestData::Tables(WaveText(G.Difficulty), TEXT("fonderie"), G.bAllTypes);
		FBSGameRng Waves(static_cast<uint64>(G.Seed));
		FBSGameRng Spawns(static_cast<uint64>(G.Seed + 7));
		const TArray<FBSWaveEntry> Queue = BSWaveCompose::Compose(G.Wave, WaveText(G.Special), G.Heroes, G.bRift ? BSWaveCompose::RiftTables(Base) : Base, Waves, Spawns);
		BS_TRUE("même file que Godot", WaveSame(WaveEncode(Queue), WaveText(G.Queue)));
		BS_NEAR("flux waves au même point", Waves.Float01(), G.WavesAfter, 1.0e-10);
		BS_NEAR("flux spawns au même point", Spawns.Float01(), G.SpawnsAfter, 1.0e-10);
	}
	BS_PASS;
}

BS_TEST(FBSWaveGoldenNumbersTest, "BestSlayer.WavesFull.GodotDifficulties")
{
	for (const BSWaveGolden::FNumbers& G : BSWaveGolden::Numbers)
	{
		const FBSWaveTables T = BSWaveTestData::Tables(WaveText(G.Difficulty), WaveText(G.Map), true);
		BS_NEAR("PV", BSWaveCompose::HealthMultiplier(G.Wave, T, G.Heroes), G.Health, 1.0e-9);
		BS_NEAR("dégâts", BSWaveCompose::DamageMultiplier(G.Wave, T), G.Damage, 1.0e-9);
		BS_NEAR("espérance d'Élites", BSWaveCompose::EliteExpectation(G.Wave, G.Heroes, T), G.Elites, 1.0e-9);
		BS_EQ("plafond d'ennemis", BSWaveSchedule::MaxAlive(G.Minutes, G.Heroes, 1.0, T), G.MaxAlive);
		BS_EQ("plafond d'une Horde", BSWaveSchedule::MaxAlive(G.Minutes, G.Heroes, 1.5, T), G.MaxAliveHorde);
		BS_NEAR("XP", BSWaveSchedule::XpScale(1.5, G.Heroes, T), G.Xp, 1.0e-9);
		BS_EQ("portes", BSWaveGates::Count(G.Wave, G.Heroes, T), G.GateCount);
		BS_EQ("portes de Faille", BSWaveGates::Count(G.Wave, G.Heroes, T, true), G.RiftGateCount);
	}
	BS_PASS;
}

BS_TEST(FBSWaveGoldenSpecialsTest, "BestSlayer.WavesFull.GodotSpecials")
{
	const FBSWaveTables T = BSWaveTestData::Tables(TEXT("normal"), TEXT("fonderie"), true);
	for (const BSWaveGolden::FSpecials& G : BSWaveGolden::Specials)
	{
		FBSGameRng Rng(static_cast<uint64>(G.Seed));
		FBSSpecialStreak State;
		FString Out;
		for (int32 W = 1; W <= 20; ++W)
		{
			const FString Id = BSWaveSchedule::PickSpecial(W, State, W == 9 || W == 17, T, Rng);
			Out = Out + (Id.IsEmpty() ? FString(TEXT("-")) : Id.Mid(0, 1));
		}
		BS_TRUE("mêmes vagues spéciales que Godot", WaveSame(Out, WaveText(G.Letters)));
	}
	BS_PASS;
}

BS_TEST(FBSWaveGoldenGatesTest, "BestSlayer.WavesFull.GodotGates")
{
	const TArray<FVector2D> Heroes = {FVector2D(3.0, -14.0)};
	const BSWaveTestData::FGround Ground;
	FBSGameRng Rng;
	TArray<int32> Previous;
	int32 Index = 0;
	for (const BSWaveGolden::FGates& G : BSWaveGolden::Gates)
	{
		const FBSWaveTables T = BSWaveTestData::Tables(TEXT("normal"), WaveText(G.Map), true);
		if (Index++ % 6 == 0) // six vagues par graine
		{
			Rng.SetSeed(static_cast<uint64>(G.Seed));
			Previous.Reset();
		}
		const TArray<int32> Ids = BSWaveGates::Pick(G.Count, Previous, Heroes, T, Rng, Ground);
		const TArray<int32> More = BSWaveGates::PickMore(Ids, 4, Previous, Heroes, T, Rng, Ground);
		BS_TRUE("mêmes portes que Godot", WaveSame(WaveIds(Ids), WaveText(G.Ids)));
		BS_TRUE("mêmes portes de Faille que Godot", WaveSame(WaveIds(More), WaveText(G.More)));
		BS_NEAR("même écart", BSWaveGates::WidestGapDegrees(T.GatePoints, Ids), G.Gap, 1.0e-3);
		Previous = Ids;
	}
	BS_PASS;
}

BS_TEST(FBSWaveGoldenPlacesTest, "BestSlayer.WavesFull.GodotPlaces")
{
	const BSWaveTestData::FGround Ground(true);
	for (const BSWaveGolden::FPlaces& G : BSWaveGolden::Places)
	{
		const FBSWaveTables T = BSWaveTestData::Tables(TEXT("normal"), WaveText(G.Map), true);
		FBSGameRng Rng(static_cast<uint64>(G.Seed));
		const auto Draw = [&Rng](double Reach)
		{
			const double X = Rng.RangeF(-Reach, Reach);
			return FVector2D(X, Rng.RangeF(-Reach, Reach));
		};
		const FVector2D H = Draw(20.0);
		const FVector2D H2 = Draw(20.0);
		const TArray<FVector2D> Heroes = {H, H2};
		const TArray<FVector2D> Hazards = {Draw(15.0)};
		const FVector2D Ring = BSWavePlacer::PickOnRing(H, Heroes, Hazards, T, Rng, Ground);
		const FVector2D Member = BSWavePlacer::GroupMember(Ring, Heroes, Hazards, T, Rng, Ground);
		FVector2D Gate;
		const bool bGate = BSWaveGates::SpawnAt(T.GatePoints[(G.Seed - 900) % T.GatePoints.Num()], Heroes, Hazards, T, Rng, Ground, Gate);
		const FVector2D Away = BSWavePlacer::KeepAway(FVector2D(H.X + 1.0, H.Y + 0.5), Heroes, 4.0, T);
		const FVector2D Inside = BSWavePlacer::ClampToArena(H * 2.0, T);
		BS_NEAR("anneau x", Ring.X, G.V[0], WaveGoldenPosTol);
		BS_NEAR("anneau z", Ring.Y, G.V[1], WaveGoldenPosTol);
		BS_NEAR("membre x", Member.X, G.V[2], WaveGoldenPosTol);
		BS_NEAR("membre z", Member.Y, G.V[3], WaveGoldenPosTol);
		BS_EQ("porte praticable", bGate, G.V[4] > 0.5);
		if (bGate)
		{
			BS_NEAR("porte x", Gate.X, G.V[5], WaveGoldenPosTol);
			BS_NEAR("porte z", Gate.Y, G.V[6], WaveGoldenPosTol);
		}
		BS_NEAR("renfort écarté x", Away.X, G.V[7], WaveGoldenPosTol);
		BS_NEAR("renfort écarté z", Away.Y, G.V[8], WaveGoldenPosTol);
		BS_NEAR("ramené x", Inside.X, G.V[9], WaveGoldenPosTol);
		BS_NEAR("ramené z", Inside.Y, G.V[10], WaveGoldenPosTol);
	}
	BS_PASS;
}

BS_TEST(FBSWaveGoldenPortalsTest, "BestSlayer.WavesFull.GodotPortals")
{
	const FBSWaveTables T = BSWaveTestData::Tables(TEXT("normal"), TEXT("proto_portails"), true);
	const BSWaveTestData::FGround Ground;
	constexpr double Step = 1.0 / 60.0;
	BS_TRUE("la carte d'essai a des portails tournants", T.UsesPortals());
	for (const BSWaveGolden::FPortals& G : BSWaveGolden::Portals)
	{
		FBSWavePortals Rot;
		Rot.Setup(T, G.bEndless);
		FBSGameRng Rng(static_cast<uint64>(G.Seed));
		TArray<int32> Exits;
		for (int32 W = 0; W < 3; ++W)
		{
			const TArray<FVector2D> Heroes = {FVector2D(18.0 - 12.0 * W, 4.0 * W)};
			Rot.BeginWave(G.Wave + W, Heroes, Rng, Ground);
			double Timer = 0.0;
			for (int32 i = 0; i < 1800; ++i)
			{
				Rot.Step(Step, Heroes, Rng, Ground);
				Timer -= Step;
				if (Timer <= 0.0)
				{
					const int32 Id = Rot.ReadyGate(Heroes);
					if (Id >= 0)
					{
						Exits.Add(Id);
						Rot.NoteGroup(Id);
						Timer = T.GroupInterval;
					}
				}
			}
			Rot.Stop();
		}
		BS_TRUE("mêmes sorties que Godot", WaveSame(WaveIds(Exits), WaveText(G.Exits)));
	}
	BS_PASS;
}

BS_TEST(FBSEliteGoldenAffixTest, "BestSlayer.Elites.GodotAffixes")
{
	FBSEliteTables T;
	TArray<FString> Errors;
	BS_TRUE("enemies.json > elite lu", FBSEliteTables::Build(BSWaveTestData::Load(TEXT("enemies.json")), T, Errors));
	FString Out;
	for (int32 Seed = 0; Seed < 12; ++Seed)
	{
		FBSGameRng Rng(static_cast<uint64>(Seed));
		Out = Out + WaveAffixLetter(BSEliteRules::ResolveAffixes(TEXT(""), TEXT(""), T.Affixes, &Rng).First);
	}
	BS_TRUE("mêmes affixes que Godot", WaveSame(Out, WaveText(BSWaveGolden::DrawnAffixes)));
	BS_PASS;
}
