// Déroulé des vagues complètes, joué à 60 pas par seconde avec les vraies données (GDD vagues-et-apparitions).

#include "BSTestMacros.h"
#include "BSWaveTestData.h"
#include "Waves/BSWaveFlow.h"

#include <cmath>

namespace
{
	constexpr double WaveSimStep = 1.0 / 60.0;

	/** Partie jouée sans moteur : les ennemis sortis vivent Lifetime s, les boss BossLifetime s. */
	class FWaveSim
	{
	public:
		struct FFoe
		{
			int32 HoldsWave = 0;
			double Left = 0.0;
		};

		FBSWaveFlow Flow;
		FBSWaveInput In;
		FBSGameRng Waves;
		FBSGameRng Spawns;
		BSWaveTestData::FGround Ground;
		TArray<FFoe> Foes;
		TArray<FBSWaveEvent> Log;
		double Seconds = 0.0;
		double Lifetime = 3.0;
		double BossLifetime = 20.0;
		double BossLeft = -1.0;
		int32 MaxAliveSeen = 0;

		explicit FWaveSim(const FBSWaveTables& Tables, int32 Seed = 11)
		{
			Waves.SetSeed(static_cast<uint64>(Seed));
			Spawns.SetSeed(static_cast<uint64>(Seed + 7));
			In.LivingHeroes.Add(FVector2D(0.0, 0.0));
			Flow.Begin(Tables);
		}

		void Tick()
		{
			In.Ground = &Ground;
			In.WavesRng = &Waves;
			In.SpawnsRng = &Spawns;
			TArray<FFoe> Living;
			In.AliveInWave = 0;
			for (FFoe F : Foes)
			{
				F.Left -= WaveSimStep;
				if (F.Left > 0.0)
				{
					Living.Add(F);
					In.AliveInWave += F.HoldsWave > 0 && F.HoldsWave == Flow.GetWave() ? 1 : 0;
				}
			}
			Foes = Living;
			In.AliveTotal = Foes.Num() + (BossLeft > 0.0 ? 1 : 0);
			MaxAliveSeen = FMath::Max(MaxAliveSeen, In.AliveTotal);
			const int32 From = Log.Num();
			if (BossLeft > 0.0)
			{
				BossLeft -= WaveSimStep;
				if (BossLeft <= 0.0) { Flow.NotifyBossDefeated(Log); }
			}
			Seconds += WaveSimStep;
			Flow.Step(WaveSimStep, In, Log);
			if (!Flow.HoldsPaceClock()) { In.PaceSeconds += WaveSimStep; }
			for (int32 i = From; i < Log.Num(); ++i)
			{
				const FBSWaveEvent& E = Log[i];
				if (E.Type == EBSWaveEventType::StartMidBoss || E.Type == EBSWaveEventType::StartFinalBoss) { BossLeft = BossLifetime; }
				if (E.Type == EBSWaveEventType::GroupArrived)
				{
					for (const FBSWaveOrder& O : E.Orders)
					{
						FFoe F;
						F.HoldsWave = O.HoldsWave;
						F.Left = Lifetime;
						Foes.Add(F);
					}
				}
			}
		}

		void Run(double For)
		{
			for (int32 i = 0; i < FMath::RoundToInt(For / WaveSimStep); ++i) { Tick(); }
		}

		/** Avance jusqu'à cette phase (et cette vague si Wave > 0) ; faux après Limit s. */
		bool RunTo(EBSWaveStage Stage, int32 Wave = 0, double Limit = 2400.0)
		{
			const double End = Seconds + Limit;
			while (Seconds < End)
			{
				Tick();
				if (Flow.GetStage() == Stage && (Wave <= 0 || Flow.GetWave() == Wave)) { return true; }
			}
			return false;
		}

		int32 Count(EBSWaveEventType Type) const
		{
			int32 N = 0;
			for (const FBSWaveEvent& E : Log) { N += E.Type == Type ? 1 : 0; }
			return N;
		}

		/** Ennemis portés par les événements de ce type. */
		int32 Bodies(EBSWaveEventType Type) const
		{
			int32 N = 0;
			for (const FBSWaveEvent& E : Log) { N += E.Type == Type ? E.Orders.Num() : 0; }
			return N;
		}
	};

	bool WaveSameIds(const TArray<int32>& A, const TArray<int32>& B)
	{
		bool bSame = A.Num() == B.Num();
		for (int32 i = 0; bSame && i < A.Num(); ++i) { bSame = A[i] == B[i]; }
		return bSame;
	}

	FBSWaveTables WaveSimTables(const TCHAR* Map = TEXT("fonderie")) { return BSWaveTestData::Tables(TEXT("normal"), Map, false); }
}

BS_TEST(FBSWaveFlowWholeMatchTest, "BestSlayer.WavesFull.FlowWholeMatch")
{
	FWaveSim Sim(WaveSimTables());
	const FBSWaveTables& T = Sim.Flow.GetTables();
	BS_TRUE("la partie finit", Sim.RunTo(EBSWaveStage::Over));
	BS_EQ("toutes les vagues jouées", Sim.Count(EBSWaveEventType::WaveStarted), T.Mode.FinalWave);
	BS_EQ("chaque vague se termine une fois", Sim.Count(EBSWaveEventType::WaveEnded), T.Mode.FinalWave);
	BS_EQ("boss de mi-parcours", Sim.Count(EBSWaveEventType::StartMidBoss), T.Mode.MidBossAfterWaves.Num());
	BS_EQ("un seul boss final", Sim.Count(EBSWaveEventType::StartFinalBoss), 1);
	BS_TRUE("des ennemis sont sortis", Sim.Bodies(EBSWaveEventType::GroupArrived) > 30);

	int32 Wave = 0;
	int32 NextBoss = 0;
	TArray<int32> Announced;
	TArray<int32> Settled;
	for (const FBSWaveEvent& E : Sim.Log)
	{
		if (E.Type == EBSWaveEventType::WaveStarted) { BS_EQ("vagues dans l'ordre", E.Wave, ++Wave); }
		if (E.Type == EBSWaveEventType::StartMidBoss) { BS_EQ("boss dans l'ordre", E.BossIndex, NextBoss++); }
		if (E.Type == EBSWaveEventType::GroupAnnounced)
		{
			Announced.Add(E.GroupId);
			BS_NEAR("marque au sol", E.MarkerSeconds, T.MarkerTime, 1.0e-9);
			for (const FBSWaveOrder& O : E.Orders)
			{
				BS_TRUE("dans l'arène", BSWavePlacer::Distance(BSWavePlacer::ClampToArena(O.At, T), O.At) < 1.0e-6);
				BS_TRUE("loin du héros", BSWavePlacer::Distance(O.At, FVector2D(0.0, 0.0)) >= T.SpawnMinDistance - 1.0e-3);
			}
		}
		if (E.Type == EBSWaveEventType::GroupArrived)
		{
			Settled.Add(E.GroupId);
			for (const FBSWaveOrder& O : E.Orders)
			{
				BS_EQ("retient sa vague", O.HoldsWave, E.Wave);
				BS_NEAR("PV de la vague", O.HealthScale, BSWaveCompose::HealthMultiplier(E.Wave, T, 1) * (E.bRift ? T.Rift.HealthMult : 1.0), 1.0e-9);
			}
		}
		if (E.Type == EBSWaveEventType::GroupsCancelled)
		{
			for (const int32 Id : E.GroupIds) { Settled.Add(Id); }
		}
	}
	BS_EQ("chaque groupe annoncé sort ou est annulé, une seule fois", Settled.Num(), Announced.Num());
	const int32 Before = Sim.Log.Num();
	Sim.Run(5.0);
	BS_EQ("plus rien après la fin", Sim.Log.Num(), Before);
	BS_PASS;
}

BS_TEST(FBSWaveFlowNewcomersTest, "BestSlayer.WavesFull.FlowSaysWhatComes")
{
	FWaveSim Sim(WaveSimTables());
	const FBSWaveTables& T = Sim.Flow.GetTables();
	BS_TRUE("rien pendant la préparation", Sim.Flow.GetNewcomers().IsEmpty());
	int32 Told = 0;
	for (int32 W = 1; W < T.Mode.FinalWave; ++W)
	{
		BS_TRUE("vague", Sim.RunTo(EBSWaveStage::Wave));
		BS_TRUE("rien pendant la vague", Sim.Flow.GetNewcomers().IsEmpty());
		BS_TRUE("pause", Sim.RunTo(EBSWaveStage::Break));
		const FString New = FString(TEXT(",")) + Sim.Flow.GetNewcomers() + FString(TEXT(","));
		for (const FBSWaveValue& V : T.TypeUnlock)
		{
			const bool bOpens = !Sim.Flow.IsBossNext() && static_cast<int32>(V.Value) == Sim.Flow.GetWave() + 1;
			BS_TRUE("exactement ceux de la vague suivante", New.Contains(FString(TEXT(",")) + V.Id + FString(TEXT(","))) == bOpens);
			Told += bOpens ? 1 : 0;
		}
	}
	BS_TRUE("plusieurs annonces dans la partie", Told >= 3);
	BS_PASS;
}

BS_TEST(FBSWaveFlowTimingTest, "BestSlayer.WavesFull.FlowTiming")
{
	FWaveSim Sim(WaveSimTables());
	const FBSWaveTables T = Sim.Flow.GetTables();
	Sim.Tick();
	BS_TRUE("la préparation est annoncée", Sim.Log[0].Type == EBSWaveEventType::StageChanged && Sim.Log[0].Stage == EBSWaveStage::Prep);
	BS_EQ("les portes s'allument pendant la préparation", Sim.Count(EBSWaveEventType::GatesAnnounced), 1);
	const TArray<int32> Lit = Sim.Flow.GetNextGates();
	BS_NEAR("compte à rebours", Sim.Flow.GetCountdown(), T.PrepTime - WaveSimStep, 1.0e-6);
	BS_TRUE("vague 1", Sim.RunTo(EBSWaveStage::Wave));
	BS_NEAR("après la préparation", Sim.Seconds, T.PrepTime, WaveSimStep * 1.5);
	BS_TRUE("les portes annoncées s'ouvrent", WaveSameIds(Sim.Flow.GetOpenGates(), Lit));
	const double Start = Sim.Seconds;
	while (Sim.Count(EBSWaveEventType::GroupArrived) == 0 && Sim.Seconds < Start + 5.0) { Sim.Tick(); }
	const double AnnouncedAt = Start + WaveSimStep;
	BS_NEAR("la marque précède la sortie", Sim.Seconds - AnnouncedAt, T.MarkerTime, WaveSimStep * 1.5);
	BS_PASS;
}

BS_TEST(FBSWaveFlowTimeoutTest, "BestSlayer.WavesFull.FlowTimeout")
{
	// Ennemis increvables : la vague s'arrête à l'heure, sans tuer personne, et la vague suivante ne les attend pas
	FWaveSim Sim(WaveSimTables());
	const FBSWaveTables T = Sim.Flow.GetTables();
	Sim.Lifetime = 1.0e6;
	BS_TRUE("vague 1", Sim.RunTo(EBSWaveStage::Wave));
	const double Start = Sim.Seconds;
	BS_TRUE("pause", Sim.RunTo(EBSWaveStage::Break));
	BS_NEAR("durée maximale", Sim.Seconds - Start, T.WaveDuration, WaveSimStep * 1.5);
	BS_EQ("plus rien d'annoncé", Sim.Flow.GetAnnouncedCount() + Sim.Flow.GetQueuedCount(), 0);
	const double Rest = Sim.Seconds;
	BS_TRUE("vague 2", Sim.RunTo(EBSWaveStage::Wave, 2));
	BS_NEAR("pause", Sim.Seconds - Rest, T.BreakTime, WaveSimStep * 1.5);
	Sim.Run(60.0);
	BS_TRUE("plafond d'ennemis respecté", Sim.MaxAliveSeen <= BSWaveSchedule::MaxAlive(Sim.In.PaceSeconds / 60.0, 1, 1.0, T));
	BS_PASS;
}

BS_TEST(FBSWaveFlowBossTest, "BestSlayer.WavesFull.FlowBoss")
{
	FWaveSim Sim(WaveSimTables());
	const FBSWaveTables T = Sim.Flow.GetTables();
	Sim.In.PaceSeconds = T.Mode.MidBossTimes[0] - 10.0;
	BS_TRUE("vague 1", Sim.RunTo(EBSWaveStage::Wave));
	Sim.Run(0.5); // un groupe est annoncé, pas encore sorti
	BS_TRUE("groupe annoncé", Sim.Flow.GetAnnouncedCount() > 0);
	Sim.Lifetime = 1.0e6;
	Sim.BossLifetime = 1.0e6;
	BS_TRUE("boss à l'heure, en pleine vague", Sim.RunTo(EBSWaveStage::Boss, 0, 12.0));
	BS_EQ("mi-parcours", Sim.Count(EBSWaveEventType::StartMidBoss), 1);
	BS_FALSE("pas le boss final", Sim.Flow.IsFinalBoss());
	BS_EQ("annonces annulées", Sim.Flow.GetAnnouncedCount() + Sim.Flow.GetQueuedCount(), 0);

	// Renfort : écarté du héros, marqué, ne retient aucune vague
	const int32 From = Sim.Log.Num();
	Sim.Flow.AddBossAdd(TEXT("faucheur"), FVector2D(0.5, 0.0), Sim.In, Sim.Log);
	BS_EQ("renfort annoncé", Sim.Log.Num(), From + 1);
	BS_TRUE("écarté du héros", Sim.Log[From].Orders[0].At.Size() >= T.BossAddMinDistance - 1.0e-6);
	Sim.Flow.AddBossAdd(TEXT("volant"), FVector2D(5.0, 0.0), Sim.In, Sim.Log);
	BS_EQ("type inconnu d'Unreal ignoré", Sim.Log.Num(), From + 1);
	Sim.Run(T.MarkerTime + 0.1);
	const FBSWaveEvent& Out = Sim.Log[Sim.Log.Num() - 1];
	BS_TRUE("renfort sorti", Out.Type == EBSWaveEventType::GroupArrived && Out.bBossAdd);
	BS_EQ("ne retient aucune vague", Out.Orders[0].HoldsWave, 0);

	// Un renfort annoncé à la mort du boss ne sort plus
	Sim.Flow.AddBossAdd(TEXT("faucheur"), FVector2D(9.0, 0.0), Sim.In, Sim.Log);
	const int32 Arrived = Sim.Count(EBSWaveEventType::GroupArrived);
	Sim.BossLeft = WaveSimStep * 0.5;
	Sim.Tick();
	BS_TRUE("pause après le boss", Sim.Flow.GetStage() == EBSWaveStage::Break);
	Sim.Run(T.MarkerTime + 0.2);
	BS_EQ("renfort annulé", Sim.Count(EBSWaveEventType::GroupArrived), Arrived);
	BS_TRUE("la vague d'après n'est jamais spéciale", Sim.RunTo(EBSWaveStage::Wave) && Sim.Flow.GetSpecial().IsEmpty());
	BS_PASS;
}

BS_TEST(FBSWaveFlowBossPointTest, "BestSlayer.WavesFull.FlowBossPoint")
{
	FWaveSim Sim(WaveSimTables());
	const FBSWaveTables T = Sim.Flow.GetTables();
	Sim.Tick();
	Sim.In.HeroFacings.Add(FVector2D(1.0, 0.0));
	for (int32 i = 0; i < 20; ++i)
	{
		const FVector2D P = Sim.Flow.PickBossPoint(true, Sim.In);
		BS_TRUE("devant le héros", P.X > P.Size() * std::cos(T.BossFrontHalfAngle) - 1.0e-6);
		BS_TRUE("à bonne distance", P.Size() >= T.SpawnRingMin - 1.0e-6 && P.Size() <= T.SpawnRingMax + 1.0e-6);
	}
	BS_PASS;
}

BS_TEST(FBSWaveFlowAmbushTest, "BestSlayer.WavesFull.FlowAmbush")
{
	FWaveSim Sim(WaveSimTables());
	Sim.Tick();
	TArray<FBSWaveEntry> Entries;
	Entries.AddDefaulted_GetRef().TypeId = TEXT("faucheur");
	Entries.AddDefaulted_GetRef().TypeId = TEXT("soigneur");
	TArray<FVector2D> Points;
	Points.Add(FVector2D(10.0, 0.0));
	Points.Add(FVector2D(-10.0, 0.0));
	const int32 From = Sim.Log.Num();
	Sim.Flow.AddAmbush(Entries, Points, Sim.In, Sim.Log);
	BS_EQ("annoncée tout de suite", Sim.Log.Num(), From + 1);
	BS_EQ("type absent d'Unreal retiré", Sim.Log[From].Orders.Num(), 1);
	Sim.Run(1.0);
	BS_EQ("sort même en préparation", Sim.Bodies(EBSWaveEventType::GroupArrived), 1);

	// Une embuscade retient la vague en cours : tout le reste mort, la vague attend sa sortie puis sa mort (wave_manager.gd)
	BS_TRUE("vague 1", Sim.RunTo(EBSWaveStage::Wave));
	while (Sim.Flow.GetQueuedCount() > 0 || Sim.Flow.GetAnnouncedCount() > 0) { Sim.Tick(); }
	Sim.Lifetime = 10.0;
	Sim.Flow.AddAmbush(Entries, Points, Sim.In, Sim.Log);
	const double Start = Sim.Seconds;
	BS_TRUE("pause", Sim.RunTo(EBSWaveStage::Break));
	BS_NEAR("la vague attend l'embuscade", Sim.Seconds - Start, Sim.Flow.GetTables().MarkerTime + 10.0, 0.1);

	// Sortie pendant la pause : elle appartient à la vague finie et ne retient pas la suivante
	Sim.Lifetime = 1.0e6;
	Sim.Flow.AddAmbush(Entries, Points, Sim.In, Sim.Log);
	Sim.Run(1.0);
	const FBSWaveEvent& Late = Sim.Log[Sim.Log.Num() - 1];
	BS_TRUE("sort pendant la pause", Late.Type == EBSWaveEventType::GroupArrived && Late.Orders[0].bAmbush);
	BS_EQ("vague d'origine", Late.Orders[0].HoldsWave, 1);

	// Fin de vague à l'heure : une embuscade encore annoncée est annulée
	Sim.Lifetime = 1.0;
	BS_TRUE("vague 2", Sim.RunTo(EBSWaveStage::Wave));
	Sim.Lifetime = 1.0e6;
	Sim.Run(Sim.Flow.GetTables().WaveDuration - 0.2);
	Sim.Flow.AddAmbush(Entries, Points, Sim.In, Sim.Log);
	const int32 Before = Sim.Bodies(EBSWaveEventType::GroupArrived);
	Sim.Run(1.0);
	BS_TRUE("pause 2", Sim.Flow.GetStage() == EBSWaveStage::Break);
	BS_EQ("annulée avec la vague", Sim.Bodies(EBSWaveEventType::GroupArrived), Before);

	Sim.Flow.AddAmbush(Entries, Points, Sim.In, Sim.Log);
	Sim.Flow.NotifyMatchOver(Sim.Log);
	BS_EQ("fin de partie : rien ne reste annoncé", Sim.Flow.GetAnnouncedCount(), 0);
	BS_TRUE("annulation signalée", Sim.Log[Sim.Log.Num() - 1].Stage == EBSWaveStage::Over);
	BS_PASS;
}

BS_TEST(FBSWaveFlowRiftTest, "BestSlayer.WavesFull.FlowRift")
{
	FWaveSim Plain(WaveSimTables());
	FWaveSim Rift(WaveSimTables());
	const FBSWaveTables T = Rift.Flow.GetTables();
	Rift.In.bRiftAccepted = true;
	BS_TRUE("vague normale", Plain.RunTo(EBSWaveStage::Wave));
	BS_TRUE("vague de Faille", Rift.RunTo(EBSWaveStage::Wave));
	Rift.In.bRiftAccepted = false; // lu au début seulement
	BS_TRUE("Faille", Rift.Flow.IsRiftWave() && !Plain.Flow.IsRiftWave());
	BS_TRUE("nommée pendant toute la vague", Rift.Flow.GetWaveName(TEXT("VAGUE DE FAILLE")) == FString(TEXT("VAGUE DE FAILLE")));
	BS_TRUE("vague ordinaire sans nom", !Plain.Flow.GetSpecial().IsEmpty() || Plain.Flow.GetWaveName(TEXT("VAGUE DE FAILLE")).IsEmpty());
	BS_TRUE("plus d'ennemis", Rift.Flow.GetQueuedCount() > Plain.Flow.GetQueuedCount());
	BS_EQ("portes de Faille", Rift.Flow.GetOpenGates().Num(), BSWaveGates::Count(1, 1, T, true));
	Rift.Run(2.0);
	for (const FBSWaveEvent& E : Rift.Log)
	{
		if (E.Type == EBSWaveEventType::GroupArrived)
		{
			BS_NEAR("PV", E.Orders[0].HealthScale, BSWaveCompose::HealthMultiplier(1, T, 1) * T.Rift.HealthMult, 1.0e-9);
			BS_NEAR("dégâts", E.Orders[0].DamageScale, BSWaveCompose::DamageMultiplier(1, T) * T.Rift.DamageMult, 1.0e-9);
		}
	}
	BS_TRUE("pause", Rift.RunTo(EBSWaveStage::Break));
	BS_FALSE("la Faille s'arrête avec la vague", Rift.Flow.IsRiftWave());
	Rift.In.MinBreakSeconds = T.BreakTime + 4.0;
	const double Start = Rift.Seconds;
	BS_TRUE("vague 2", Rift.RunTo(EBSWaveStage::Wave));
	BS_NEAR("la décision allonge la pause", Rift.Seconds - Start, T.BreakTime + 4.0, WaveSimStep * 1.5);
	BS_PASS;
}

BS_TEST(FBSWaveFlowCoopTest, "BestSlayer.WavesFull.FlowCoop")
{
	FWaveSim Sim(WaveSimTables());
	const FBSWaveTables T = Sim.Flow.GetTables();
	Sim.In.HeroCount = 3;
	Sim.In.bCoop = true;
	Sim.In.LivingHeroes.Add(FVector2D(4.0, 0.0));
	Sim.In.LivingHeroes.Add(FVector2D(-4.0, 0.0));
	BS_TRUE("pause", Sim.RunTo(EBSWaveStage::Break));
	Sim.In.bPlayersBusy = true;
	const double Start = Sim.Seconds;
	const double Pace = Sim.In.PaceSeconds;
	Sim.Run(T.CoopBreakBase + 1.0);
	BS_TRUE("la pause attend", Sim.Flow.IsBreakHeld() && Sim.Flow.GetStage() == EBSWaveStage::Break);
	BS_NEAR("le surplus ne compte pas dans le rythme", Sim.In.PaceSeconds - Pace, T.BreakTime, WaveSimStep * 2.5);
	BS_TRUE("vague 2", Sim.RunTo(EBSWaveStage::Wave));
	BS_NEAR("mais pas pour toujours", Sim.Seconds - Start, T.CoopBreakHoldMax, WaveSimStep * 1.5);
	BS_NEAR("PV à trois", BSWaveCompose::HealthMultiplier(2, T, 3) / BSWaveCompose::HealthMultiplier(2, T, 1), 1.0 + 2.0 * T.CoopHealthPerPlayer, 1.0e-9);

	// Tous à terre : rien ne sort, et la partie ne plante pas
	Sim.In.LivingHeroes.Reset();
	Sim.Run(T.MarkerTime + 0.1);
	const int32 N = Sim.Count(EBSWaveEventType::GroupAnnounced);
	Sim.Run(5.0);
	BS_EQ("aucune annonce sans héros", Sim.Count(EBSWaveEventType::GroupAnnounced), N);
	BS_PASS;
}

BS_TEST(FBSWaveFlowRestoreTest, "BestSlayer.WavesFull.FlowRestore")
{
	// Deux parties identiques ; l'une est sauvegardée puis reprise pendant la pause : la suite est la même
	FWaveSim A(WaveSimTables());
	BS_TRUE("pause de la vague 3", A.RunTo(EBSWaveStage::Break, 3));
	A.Tick();
	FWaveSim B(WaveSimTables());
	B.Flow.Restore(WaveSimTables(), A.Flow.MakeSave());
	B.Waves.SetState(A.Waves.GetState());
	B.Spawns.SetState(A.Spawns.GetState());
	B.In.PaceSeconds = A.In.PaceSeconds;
	BS_EQ("reprend la vague", B.Flow.GetWave(), 3);
	BS_TRUE("reprend en pause", B.Flow.GetStage() == EBSWaveStage::Break);
	BS_TRUE("mêmes portes annoncées", WaveSameIds(B.Flow.GetNextGates(), A.Flow.GetNextGates()));
	BS_TRUE("vague 4 (A)", A.RunTo(EBSWaveStage::Wave, 4));
	BS_TRUE("vague 4 (B)", B.RunTo(EBSWaveStage::Wave, 4));
	BS_TRUE("même vague spéciale", A.Flow.GetSpecial() == B.Flow.GetSpecial());
	BS_EQ("même file", A.Flow.GetQueuedCount(), B.Flow.GetQueuedCount());
	BS_TRUE("mêmes portes", WaveSameIds(A.Flow.GetOpenGates(), B.Flow.GetOpenGates()));
	BS_TRUE("mêmes flux", A.Spawns.GetState() == B.Spawns.GetState() && A.Waves.GetState() == B.Waves.GetState());

	// Une porte qui n'existe plus est oubliée, et une sauvegarde vierge repart de la préparation
	FBSWaveSave Broken = A.Flow.MakeSave();
	Broken.NextGates.Add(999);
	Broken.PreviousGates.Add(-3);
	B.Flow.Restore(WaveSimTables(), Broken);
	BS_FALSE("porte inconnue", B.Flow.GetNextGates().Contains(999));
	B.Flow.Restore(WaveSimTables(), FBSWaveSave());
	BS_TRUE("préparation", B.Flow.GetStage() == EBSWaveStage::Prep);
	BS_PASS;
}

BS_TEST(FBSWaveFlowEscapeTest, "BestSlayer.WavesFull.FlowEscape")
{
	FWaveSim Sim(WaveSimTables());
	const FBSWaveTables T = Sim.Flow.GetTables();
	Sim.Tick();
	TArray<FBSWaveTracked> Foes;
	Foes.AddDefaulted_GetRef().Id = 1;
	Foes.AddDefaulted_GetRef().Id = 2;
	Foes[0].At = FVector2D(5.0, 5.0);
	Foes[1].At = FVector2D(T.ArenaHalfSize + T.EscapeMargin + 5.0, 0.0);
	int32 Steps = 0;
	TArray<FBSWaveTracked> Moved;
	while (Moved.Num() == 0 && Steps < 600)
	{
		Moved = Sim.Flow.RecoverEscaped(WaveSimStep, Foes, Sim.In);
		++Steps;
	}
	BS_NEAR("après le délai", Steps * WaveSimStep, T.EscapeDelay, WaveSimStep * 1.5);
	BS_EQ("un seul replacé", Moved.Num(), 1);
	BS_EQ("le bon", Moved[0].Id, 2);
	BS_TRUE("dans l'arène", !BSWavePlacer::Escaped(Moved[0].At, T));

	// Revenu à temps : le délai repart de zéro
	for (int32 i = 0; i < Steps - 3; ++i) { Sim.Flow.RecoverEscaped(WaveSimStep, Foes, Sim.In); }
	TArray<FBSWaveTracked> Back = Foes;
	Back[1].At = FVector2D(0.0, 5.0);
	Sim.Flow.RecoverEscaped(WaveSimStep, Back, Sim.In);
	for (int32 i = 0; i < 10; ++i) { BS_EQ("pas encore", Sim.Flow.RecoverEscaped(WaveSimStep, Foes, Sim.In).Num(), 0); }
	BS_PASS;
}

BS_TEST(FBSWaveFlowPortalsTest, "BestSlayer.WavesFull.FlowPortals")
{
	FWaveSim Sim(WaveSimTables(TEXT("proto_portails")));
	BS_TRUE("vague 1", Sim.RunTo(EBSWaveStage::Wave));
	Sim.Run(20.0);
	BS_TRUE("portails annoncés puis ouverts", Sim.Count(EBSWaveEventType::PortalsWarn) > 0 && Sim.Count(EBSWaveEventType::PortalsOpened) > 0);
	BS_EQ("pas de portes fixes", Sim.Count(EBSWaveEventType::GatesAnnounced) + Sim.Count(EBSWaveEventType::GatesOpened), 0);
	BS_TRUE("les ennemis en sortent", Sim.Bodies(EBSWaveEventType::GroupArrived) > 0);
	BS_PASS;
}

BS_TEST(FBSWaveFlowLeftTest, "BestSlayer.WavesFull.FlowWaveLeft")
{
	FWaveSim Sim(WaveSimTables());
	const FBSWaveTables T = Sim.Flow.GetTables();
	BS_TRUE("rien pendant la préparation", Sim.Flow.GetWaveLeft() < 0.0);
	BS_TRUE("vague 1", Sim.RunTo(EBSWaveStage::Wave));
	const double First = Sim.Flow.GetWaveLeft();
	BS_NEAR("toute la durée au début", First, T.WaveDuration, 1.0);
	Sim.Run(5.0);
	BS_TRUE("toujours en vague", Sim.Flow.GetStage() == EBSWaveStage::Wave);
	BS_NEAR("cinq secondes plus tard", Sim.Flow.GetWaveLeft(), First - 5.0, 0.1);
	if (Sim.RunTo(EBSWaveStage::Break)) { BS_TRUE("rien entre deux vagues", Sim.Flow.GetWaveLeft() < 0.0); }
	BS_TRUE("dernière vague", Sim.RunTo(EBSWaveStage::Wave, T.Mode.FinalWave));
	BS_TRUE("la dernière ne finit pas à l'horloge", Sim.Flow.GetWaveLeft() < 0.0);
	BS_PASS;
}

namespace
{
	/** Un rythme à soi (`modes.<id>.rhythm`), valeurs d'essai. */
	FBSWaveTables WaveRhythmTables()
	{
		FBSWaveTables T = WaveSimTables();
		T.BudgetBase = 40.0;
		T.MaxAliveStart = 15.0;
		T.BreakTime = 3.0;
		T.Rhythm.HealthPower = 0.5;
		T.Rhythm.DamagePower = 1.0;
		T.Rhythm.RefillBelow = 0.7;
		T.Rhythm.RefillInterval = 0.25;
		T.Rhythm.TailCount = 3;
		T.Rhythm.TailSeconds = 4.0;
		T.Rhythm.LessonBreak = 5.0;
		T.Rhythm.ForgeGrace = 2.0;
		return T;
	}
}

BS_TEST(FBSWaveFlowRefillTest, "BestSlayer.WavesFull.FlowRefill")
{
	const auto AliveAt = [](const FBSWaveTables& T, double For)
	{
		FWaveSim Sim(T);
		Sim.Lifetime = 100.0;
		Sim.RunTo(EBSWaveStage::Wave, 1);
		Sim.Run(For);
		return Sim.In.AliveTotal;
	};
	FBSWaveTables Slow = WaveRhythmTables();
	Slow.Rhythm.RefillBelow = 0.0;
	const int32 Fast = AliveAt(WaveRhythmTables(), 4.0), Plain = AliveAt(Slow, 4.0);
	BS_TRUE("l'arène se remplit dès les premières secondes", Fast >= 10);
	BS_TRUE("plus vite qu'à la cadence ordinaire", Fast > Plain);
	BS_TRUE("sans dépasser le plafond du moment", AliveAt(WaveRhythmTables(), 30.0) <= 16);
	BS_PASS;
}

BS_TEST(FBSWaveFlowTailTest, "BestSlayer.WavesFull.FlowTail")
{
	// Deux fuyards que personne n'atteint : la vague se termine quand même, et ils restent dans l'arène
	const auto Lasts = [](int32 Wave, int32 Left)
	{
		FWaveSim Sim(WaveRhythmTables());
		Sim.Lifetime = 1.0;
		Sim.BossLifetime = 1.0;
		if (!Sim.RunTo(EBSWaveStage::Wave, Wave)) { return -1.0; }
		for (int32 I = 0; I < Left; ++I) { FWaveSim::FFoe F; F.HoldsWave = Wave; F.Left = 1000.0; Sim.Foes.Add(F); }
		const double From = Sim.Seconds;
		while (Sim.Flow.GetStage() == EBSWaveStage::Wave && Sim.Seconds < From + 200.0) { Sim.Tick(); }
		return Sim.Foes.Num() >= Left ? Sim.Seconds - From : -2.0;
	};
	const double Clean = Lasts(2, 0), Dragged = Lasts(2, 3);
	BS_TRUE("trois fuyards : la pause vient quand même", Dragged > Clean && Dragged < Clean + 6.0);
	BS_NEAR("quatre : la vague attend le chrono", Lasts(2, 4), WaveRhythmTables().WaveDuration, 0.1);
	BS_TRUE("la dernière vague se vide en entier", Lasts(WaveRhythmTables().Mode.FinalWave, 1) > 199.0);
	BS_PASS;
}

BS_TEST(FBSWaveFlowForgeTest, "BestSlayer.WavesFull.FlowForgeGrace")
{
	FWaveSim Sim(WaveRhythmTables());
	Sim.Lifetime = 1.0;
	Sim.BossLifetime = 1.0;
	int32 Quiet = 0;
	while (Quiet < 19 && Sim.RunTo(EBSWaveStage::Break, Quiet + 1) && (!Sim.Flow.GetNewcomers().IsEmpty() || Sim.Flow.IsBossNext())) { ++Quiet; }
	++Quiet;
	BS_TRUE("une pause sans leçon", Sim.Flow.GetStage() == EBSWaveStage::Break && Sim.Flow.GetNewcomers().IsEmpty());
	Sim.Run(0.5);
	Sim.Flow.GiveForgeGrace();
	BS_NEAR("forge refermée tôt : la pause ne s'allonge pas", Sim.Flow.GetCountdown(), 2.5, 0.05);
	Sim.Run(2.2);
	Sim.Flow.GiveForgeGrace();
	BS_NEAR("refermée au dernier moment : deux secondes pour se retourner", Sim.Flow.GetCountdown(), 2.0, 0.02);
	Sim.Run(1.9);
	BS_TRUE("toujours en pause", Sim.Flow.GetStage() == EBSWaveStage::Break);
	Sim.Run(0.2);
	BS_TRUE("puis la vague part", Sim.Flow.GetStage() == EBSWaveStage::Wave);
	Sim.Flow.GiveForgeGrace();
	BS_TRUE("sans effet pendant une vague", Sim.Flow.GetStage() == EBSWaveStage::Wave);
	// La leçon d'un nouvel ennemi a le temps d'être lue
	int32 Taught = 0;
	for (int32 Wave = 1; Wave < 7; ++Wave)
	{
		FWaveSim One(WaveRhythmTables());
		One.Lifetime = 1.0;
		One.RunTo(EBSWaveStage::Break, Wave);
		if (One.Flow.GetNewcomers().IsEmpty()) { continue; }
		++Taught;
		const double From = One.Seconds;
		One.RunTo(EBSWaveStage::Wave);
		BS_NEAR("pause d'une leçon", One.Seconds - From, 5.0, 0.05);
	}
	BS_TRUE("il y a des leçons", Taught > 0);
	// À plusieurs : le dernier qui referme la forge a lui aussi ses deux secondes
	FWaveSim Team(WaveRhythmTables());
	Team.Lifetime = 1.0;
	Team.BossLifetime = 1.0;
	Team.In.bCoop = true;
	Team.In.HeroCount = 2;
	BS_TRUE("pause à deux", Team.RunTo(EBSWaveStage::Break, Quiet));
	Team.In.bPlayersBusy = true;
	Team.Run(Team.Flow.GetTables().CoopBreakBase + 3.0);
	BS_TRUE("la vague l'attend", Team.Flow.IsBreakHeld());
	Team.In.bPlayersBusy = false;
	Team.Run(1.9);
	BS_TRUE("il se retourne", Team.Flow.GetStage() == EBSWaveStage::Break);
	Team.Run(0.2);
	BS_TRUE("la vague part", Team.Flow.GetStage() == EBSWaveStage::Wave);
	BS_PASS;
}

BS_TEST(FBSWaveFlowHardCapTest, "BestSlayer.WavesFull.FlowHardCap")
{
	FWaveSim Sim(WaveRhythmTables());
	Sim.Lifetime = 1000.0;
	BS_TRUE("vague 1", Sim.RunTo(EBSWaveStage::Wave, 1));
	for (int32 I = 0; I < Sim.Flow.GetTables().MaxAliveCap - 3; ++I) { FWaveSim::FFoe F; F.HoldsWave = 1; F.Left = 1000.0; Sim.Foes.Add(F); }
	Sim.Tick();
	TArray<FBSWaveEntry> Many;
	TArray<FVector2D> At;
	for (int32 I = 0; I < 8; ++I) { FBSWaveEntry E; E.TypeId = TEXT("faucheur"); Many.Add(E); At.Add(FVector2D(12.0, I)); }
	Sim.Flow.AddAmbush(Many, At, Sim.In, Sim.Log);
	Sim.Flow.AddExtra(Many[0], At[0], Sim.In, Sim.Log);
	Sim.Run(3.0);
	BS_EQ("une embuscade ne dépasse pas la limite du jeu", Sim.In.AliveTotal, Sim.Flow.GetTables().MaxAliveCap);
	// Avant un boss, sa place est gardée : la vague coupée au chrono et le boss tiennent ensemble sous la limite
	FBSWaveTables Tide = WaveRhythmTables();
	Tide.MaxAliveStart = Tide.MaxAliveEnd = 200.0;
	Tide.BudgetBase = 400.0;
	const int32 BossWave = Tide.Mode.MidBossAfterWaves[0];
	FWaveSim Last(Tide);
	Last.Lifetime = 0.5;
	BS_TRUE("vague d'avant boss", Last.RunTo(EBSWaveStage::Wave, BossWave));
	Last.Lifetime = 1000.0;
	Last.MaxAliveSeen = 0;
	BS_TRUE("le boss arrive", Last.RunTo(EBSWaveStage::Boss));
	Last.Run(1.0);
	BS_EQ("foule et boss", Last.MaxAliveSeen, Tide.MaxAliveCap - 1);
	BS_PASS;
}

BS_TEST(FBSWaveCrowdTest, "BestSlayer.WavesFull.CrowdShare")
{
	const FBSWaveTables Plain = WaveSimTables(), Full = WaveRhythmTables();
	for (const int32 W : {1, 8, 20})
	{
		BS_NEAR("sans rythme propre, rien ne change", BSWaveCompose::CrowdShare(W, Plain), 1.0, 1.e-9);
		BS_NEAR("gain d'une vague : celui du budget de référence", BSWaveCompose::CrowdShare(W, Full) * BSWaveCompose::Budget(W, Full), BSWaveCompose::Budget(W, Plain), 1.e-6);
		BS_NEAR("PV", BSWaveCompose::CrowdHealth(W, Full), std::sqrt(BSWaveCompose::CrowdShare(W, Full)), 1.e-9);
		BS_NEAR("dégâts", BSWaveCompose::CrowdDamage(W, Full), BSWaveCompose::CrowdShare(W, Full), 1.e-9);
	}
	FWaveSim Sim(Full);
	Sim.Lifetime = 1.0;
	Sim.RunTo(EBSWaveStage::Break, 8);
	int32 Elites = 0;
	for (const FBSWaveEvent& E : Sim.Log)
	{
		if (E.Type != EBSWaveEventType::GroupArrived) { continue; }
		for (const FBSWaveOrder& O : E.Orders)
		{
			Elites += O.Entry.bElite;
			BS_NEAR("part portée par chaque ordre : entière pour une Élite", O.Share, O.Entry.bElite ? 1.0 : BSWaveCompose::CrowdShare(E.Wave, Full), 1.e-9);
		}
	}
	BS_TRUE("des Élites sont venues", Elites > 0);
	BS_PASS;
}

BS_TEST(FBSWaveFlowMissingInputTest, "BestSlayer.WavesFull.FlowMissingInput")
{
	FBSWaveFlow Flow;
	Flow.Begin(WaveSimTables());
	TArray<FBSWaveEvent> Out;
	FBSWaveInput In;
	Flow.Step(WaveSimStep, In, Out);
	Flow.NotifyBossDefeated(Out);
	BS_EQ("sans sol ni hasard, rien ne bouge", Out.Num(), 0);
	BS_PASS;
}
