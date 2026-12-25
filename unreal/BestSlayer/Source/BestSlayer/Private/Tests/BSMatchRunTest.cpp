// Parties complètes simulées (BestSlayer.MatchRun.*) : vagues, événements, Faille, boss et économie ensemble, sur les
// vraies données du jeu. Le monde est remplacé par un héros qui bouge et des ennemis qui meurent au bout d'un temps fixe.

#include "BSMatchTestData.h"
#include "BSTestMacros.h"

#include "../Core/Tests/BSHearthTestData.h"
#include "Core/BSRunSave.h"
#include "Match/BSMatchRun.h"
#include "Progression/BSRunProgression.h"

#include <memory>

#include <cmath>

namespace
{
	class FMatchRunGround : public IBSWaveGround
	{
	public:
		virtual bool IsFree(const FVector2D& P) const override { return std::fabs(P.X) < 29.0 && std::fabs(P.Y) < 29.0; }
	};

	/** Économie du fil Progression derrière l'interface de la partie, comme ABSMatchDirector avec UBSProgressionSubsystem. */
	class FMatchRunEconomy : public IBSMatchHost
	{
	public:
		FBSProgressionData Data;
		std::unique_ptr<FBSRunProgression> Progress;
		FBSHeroStats Stats[4];
		int32 Rewards = 0;
		int32 RewardsOf[4] = {};
		int32 BossGifts = 0;
		/** Mutateurs et épreuves tels que le joueur les a, réglages d'Unreal compris ; sinon ceux d'assets/data. */
		bool bTuned = false;

		bool Setup(uint64 Seed, const FString& Mode, int32 Players)
		{
			FBSFlatJson Items;
			FBSFlatJson Progression;
			FBSFlatJson Currencies;
			FBSFlatJson Mutators;
			FBSFlatJson StatsJson;
			TArray<FString> Errors;
			BSMatchTestData::Load(TEXT("loot_items.json"), Items);
			BSMatchTestData::Load(TEXT("progression.json"), Progression);
			BSMatchTestData::Load(TEXT("currencies.json"), Currencies);
			if (bTuned) { Mutators = BSHearthTestData::Tuned(TEXT("mutators.json")); }
			else { BSMatchTestData::Load(TEXT("mutators.json"), Mutators); }
			BSMatchTestData::Load(TEXT("stats.json"), StatsJson);
			if (!Data.Load(Items, Progression, Currencies, Mutators, StatsJson, Errors)) { return false; }
			Progress = std::make_unique<FBSRunProgression>(Data);
			Progress->Begin(Seed, Mode);
			for (int32 i = 0; i < Players; ++i)
			{
				Stats[i].LoadCatalog(StatsJson);
				Progress->AddPlayer(i + 1, TEXT("severe"));
				Progress->AttachStats(i + 1, &Stats[i]);
			}
			return true;
		}

		virtual void Grant(int32 Slot, const TArray<FBSResourceAmount>& Gains) override { Progress->Grant(Slot, Gains); }
		virtual FString SpendRefusal(int32 Slot, const TArray<FBSResourceAmount>& Costs) const override { return Progress->Player(Slot)->Wallet.Refusal(Costs); }
		virtual bool Spend(int32 Slot, const TArray<FBSResourceAmount>& Costs) override { return Progress->Spend(Slot, Costs); }
		virtual bool MaxHealthOf(int32 Slot, float& OutCurrent, float& OutBase) const override
		{
			OutCurrent = Stats[Slot - 1].Get(TEXT("max_health"));
			OutBase = Stats[Slot - 1].Find(TEXT("max_health"))->Def.Base;
			return true;
		}
		virtual bool AddModifier(int32 Slot, const FString& Stat, const FString& Layer, float Value, const FString& Source) override
		{
			return Stats[Slot - 1].AddModifier(Stat, Layer == TEXT("mult") ? EBSStatLayer::Mult : EBSStatLayer::Add, Value, Source);
		}
		virtual void RemoveModifiers(int32 Slot, const FString& Source) override { Stats[Slot - 1].RemoveSource(Source); }
		virtual void OpenRewardOffer(int32 Slot, const FString& MinRarity) override
		{
			++Rewards;
			++RewardsOf[Slot - 1];
			const int32 Offer = Progress->OpenOffer(Slot, true, 0, MinRarity);
			Progress->Choose(Slot, Offer, 0);
		}
		virtual TArray<FBSItemDef> DrawMerchantItems(int32 Slot, const FString& MinRarity, int32 Count, FBSGameRng& Rng) override
		{
			return Progress->RollStock(Slot, Rng, Count, MinRarity);
		}
		virtual bool GiveItem(int32 Slot, const FBSItemDef& Item) override { return Progress->GiveItem(Slot, Item); }
		virtual TArray<FBSResourceAmount> RollChest(int32 Wave, int32 Slot) override { return Progress->RollDrops(Slot, TEXT("chest"), Wave); }
		virtual void RewardWave(int32 Wave) override
		{
			if (!Data.Drops.IsShortWaveRewarded(Wave)) { return; }
			for (int32 Slot = 1; Slot <= Progress->PlayerCount(); ++Slot) { Progress->Grant(Slot, Progress->RollDrops(Slot, TEXT("short_wave"), Wave)); }
		}
		virtual void RewardMidBoss(int32 Wave) override
		{
			for (int32 Slot = 1; Slot <= Progress->PlayerCount(); ++Slot) { Progress->Grant(Slot, Progress->RollDrops(Slot, TEXT("boss"), Wave)); }
		}
		virtual void CollectLoot() override {}
		virtual void NoteBossReward(const FString& MinRarity) override { ++BossGifts; }

		int32 Amount(int32 Slot, const TCHAR* Id) const { return BSResources::Get(Progress->Player(Slot)->Wallet.All(), Id); }
	};

	FBSMatchFiles MatchRunFiles()
	{
		FBSMatchFiles F;
		BSMatchTestData::Load(TEXT("arena_waves.json"), F.ArenaWaves);
		BSMatchTestData::Load(TEXT("arena_maps.json"), F.ArenaMaps);
		BSMatchTestData::Load(TEXT("enemies.json"), F.Enemies);
		BSMatchTestData::Load(TEXT("events.json"), F.Events);
		BSMatchTestData::Load(TEXT("bosses.json"), F.Bosses);
		return F;
	}

	FBSMatchChoice MatchRunChoice(uint64 Seed, const TCHAR* Mode = TEXT("complete"))
	{
		FBSMatchChoice C;
		C.Seed = Seed;
		C.Mode = Mode;
		C.Map = TEXT("fonderie");
		C.EnemyTypes = {TEXT("faucheur"), TEXT("tireur"), TEXT("tank"), TEXT("petard")};
		return C;
	}

	/** Une partie et son monde de remplacement. */
	struct FMatchRunSim
	{
		FBSMatchRun Run;
		FMatchRunEconomy Economy;
		FMatchRunGround Ground;
		struct FEnemy { int32 HoldsWave = 0; int32 Ticks = 0; bool bElite = false; FString Type; FVector2D At; };
		TArray<FEnemy> Enemies;
		int32 EnemyTicks = 240;
		int32 BossTicks = 3600;
		int32 BossLeft = -1;
		/** Mutateur Double Boss ; les ordres reçus, jumeaux compris. */
		int32 BossCount = 1;
		TArray<FBSMatchBossOrder> Orders;
		bool bInteract = true;
		int32 Players = 1;
		/** Quelqu'un choisit une carte ou lit la forge, tout le temps. */
		bool bBusy = false;
		// Relevés
		TArray<FString> Bosses;
		TArray<float> BossHealth;
		int32 Waves = 0;
		int32 Spawned = 0;
		int32 Elites = 0;
		int32 Ambushed = 0;
		/** Épreuve Derniers mots : éclats laissés par les morts. */
		int32 Words = 0;
		int32 MaxAlive = 0;
		int32 EventsStarted = 0;
		int32 RiftWaves = 0;
		int32 PoiDuringBoss = 0;
		int32 StageJumps = 0;
		/** « Ton bourreau » : vagues où il est sorti, et chaque arrivée (type, Élite, place, hasard de l'IA). */
		TArray<int32> NemesisWaves;
		struct FArrival { FString Type; bool bElite = false; FVector2D At; int32 AISeed = 0; };
		TArray<FArrival> Arrivals;
		uint64 Trace = 1469598103934665603ULL;

		void Note(uint64 V) { Trace = (Trace ^ V) * 1099511628211ULL; }
		void Note(const FString& S)
		{
			const TCHAR* P = *S;
			for (int32 i = 0; i < S.Len(); ++i) { Note(static_cast<uint64>(P[i])); }
		}

		bool Begin(const FBSMatchChoice& Choice)
		{
			TArray<FString> Errors;
			const bool bOk = Economy.Setup(Choice.Seed, Choice.Mode, Players) && Run.Begin(MatchRunFiles(), Choice, Economy, Errors);
			Run.SetBossRules(BossCount, 0.6f);
			return bOk;
		}

		FBSMatchWorldInput World() const
		{
			FBSMatchWorldInput W;
			W.Ground = &Ground;
			W.bPlayersBusy = bBusy;
			const double T = Run.GetState().Clock();
			for (int32 i = 0; i < Players; ++i)
			{
				FBSMatchHero H;
				H.Slot = i + 1;
				H.bAlive = !Run.GetState().IsDown(i + 1);
				H.Pos = FVector2D(9.0 * std::cos(T * 0.35 + i), 9.0 * std::sin(T * 0.35 + i));
				// Va au point d'intérêt ou au portail quand il y en a un
				if (bInteract && Run.GetEvents().HasPoi()) { H.Pos = Run.GetEvents().PoiPos(); }
				else if (bInteract && Run.GetRift().IsPortalOpen()) { H.Pos = Run.GetRift().PortalPos(); }
				if (bInteract && Run.GetEvents().Chests().Num() > 0) { H.Pos = Run.GetEvents().Chests()[0].Pos; }
				W.Heroes.Add(H);
				W.Facings.Add(FVector2D(0.0, -1.0));
			}
			const int32 Wave = Run.GetFlow().GetWave();
			W.AliveTotal = Enemies.Num() + (BossLeft > 0 ? 1 : 0);
			for (const FEnemy& E : Enemies) { W.AliveInWave += E.HoldsWave == Wave && Wave > 0 ? 1 : 0; }
			return W;
		}

		void Step()
		{
			Run.Tick(World());
			for (const FBSWaveEvent& E : Run.TakeWaveEvents())
			{
				Note(static_cast<uint64>(E.Type));
				Waves += E.Type == EBSWaveEventType::WaveStarted ? 1 : 0;
				RiftWaves += E.Type == EBSWaveEventType::WaveStarted && E.bRift ? 1 : 0;
				if (E.Type == EBSWaveEventType::GroupArrived)
				{
					for (const FBSWaveOrder& O : E.Orders)
					{
						FEnemy N;
						N.HoldsWave = O.HoldsWave;
						N.Ticks = EnemyTicks;
						N.bElite = O.Entry.bElite;
						N.Type = O.Entry.TypeId;
						N.At = O.At;
						Enemies.Add(N);
						if (O.Entry.bNemesis) { NemesisWaves.Add(Run.GetFlow().GetWave()); }
						Arrivals.Add({O.Entry.TypeId, O.Entry.bElite, O.At, O.AISeed});
						++Spawned;
						Elites += O.Entry.bElite ? 1 : 0;
						Ambushed += O.bAmbush ? 1 : 0;
						Note(O.Entry.TypeId);
						Note(static_cast<uint64>(static_cast<int64>(O.At.X * 1000.0)));
						Note(static_cast<uint64>(O.AISeed));
					}
				}
			}
			for (const FBSMatchBossOrder& B : Run.TakeBossOrders())
			{
				Orders.Add(B);
				if (B.bTwin) { continue; }
				Bosses.Add(B.Id);
				BossHealth.Add(B.Health);
				Note(B.Id);
				BossLeft = BossTicks;
				Run.CallGuard(FVector2D(0.0, 0.0), false);
			}
			for (const FBSEventNotice& N : Run.TakeNotices())
			{
				Note(N.What);
				EventsStarted += N.What == TEXT("started") ? 1 : 0;
			}
			for (const FBSMatchEvent& E : Run.TakeMatchEvents())
			{
				if (E.Kind != EBSMatchEventKind::StreakChanged) { Note(static_cast<uint64>(E.Kind)); } // une reprise perd la série en cours
			}
			MaxAlive = FMath::Max(MaxAlive, Enemies.Num());
			if (Run.GetState().GetStage() == EBSMatchStage::Boss)
			{
				PoiDuringBoss += Run.GetEvents().IsActive() || Run.GetRift().IsPortalOpen() ? 1 : 0;
			}
			for (int32 i = Enemies.Num() - 1; i >= 0; --i)
			{
				if (--Enemies[i].Ticks <= 0)
				{
					const FEnemy Down = Enemies[i];
					Enemies.RemoveAt(i);
					Run.NoteEnemyKilled(1);
					if (!Down.bElite && Run.LastWord())
					{
						++Words;
						Note(TEXT("mot"));
					}
					if (!Down.bElite) { Run.Relay(Down.Type, Down.At); }
					Economy.Grant(1, Economy.Progress->RollDrops(1, TEXT("normal"), Run.GetFlow().GetWave()));
				}
			}
			if (BossLeft > 0 && --BossLeft == 0)
			{
				Run.NoteBossKilled(1);
				// Chaque jumeau tient aussi longtemps que le premier
				BossLeft = Run.GetBossesUp() > 0 && Run.GetState().GetStage() == EBSMatchStage::Boss ? BossTicks : -1;
			}
			if (bInteract)
			{
				for (int32 Slot = 1; Slot <= Players; ++Slot)
				{
					if (!Run.Prompt(Slot).IsEmpty() && Run.Interact(Slot).IsEmpty()) { Note(TEXT("interact")); }
				}
			}
		}

		void Play(int32 MaxMinutes = 60)
		{
			for (int32 i = 0; i < MaxMinutes * 3600 && !Run.GetState().IsOver(); ++i) { Step(); }
		}
	};
}

BS_TEST(FBSMatchRunComplete, "BestSlayer.MatchRun.Complete")
{
	FMatchRunSim S;
	BS_TRUE("la partie démarre", S.Begin(MatchRunChoice(20261222)));
	S.Play();
	BS_TRUE("victoire", S.Run.GetState().GetOutcome() == EBSMatchOutcome::Victory);
	BS_EQ("20 vagues", S.Waves, 20);
	BS_EQ("deux boss de mi-parcours et le final", S.Bosses.Num(), 3);
	BS_EQ("offre de boss annoncée aux deux boss seulement, pas aux autels ni à la Faille", S.Economy.BossGifts, 2);
	BS_TRUE("d'autres offres ont été ouvertes", S.Economy.Rewards > S.Economy.BossGifts);
	if (S.Bosses.Num() == 3)
	{
		BS_TRUE("mi-parcours différents", !(S.Bosses[0] == S.Bosses[1]));
		BS_TRUE("final : Grand Recycleur", S.Bosses[2] == TEXT("grand_recycleur"));
		BS_NEAR("PV du créneau 1", S.BossHealth[0], 11500.f, 0.5f);
		BS_NEAR("PV du créneau 2", S.BossHealth[1], 30500.f, 0.5f);
		BS_NEAR("PV propres du final", S.BossHealth[2], 0.f, 0.f);
	}
	BS_TRUE("des événements ont eu lieu", S.EventsStarted >= 2);
	BS_EQ("ni événement ni portail pendant un boss", S.PoiDuringBoss, 0);
	BS_TRUE("au moins une vague de Faille", S.RiftWaves >= 1);
	BS_TRUE("des Élites", S.Elites > 5);
	BS_TRUE("plafond de vivants tenu (60, embuscades en plus)", S.MaxAlive <= 60 + S.Ambushed);
	BS_TRUE("objets reçus et posés", S.Economy.Rewards >= 2 && S.Economy.Progress->Player(1)->Picked.Num() >= 2);
	BS_TRUE("or gagné", S.Economy.Amount(1, TEXT("gold")) > 40);
	BS_EQ("bilan : 3 boss", S.Run.GetState().GetRunStats().BossesKilled, 3);
	BS_PASS;
}

BS_TEST(FBSMatchRunTwins, "BestSlayer.MatchRun.DoubleBoss")
{
	FMatchRunSim S;
	S.bInteract = false;
	S.BossCount = 2;
	S.Begin(MatchRunChoice(5));
	S.Play();
	BS_TRUE("victoire une fois les deux derniers tombés", S.Run.GetState().GetOutcome() == EBSMatchOutcome::Victory);
	BS_EQ("trois combats", S.Bosses.Num(), 3);
	BS_EQ("deux boss par combat", S.Orders.Num(), 6);
	for (int32 i = 0; i + 1 < S.Orders.Num(); i += 2)
	{
		const FBSMatchBossOrder& First = S.Orders[i];
		const FBSMatchBossOrder& Twin = S.Orders[i + 1];
		BS_TRUE("le jumeau suit le premier", !First.bTwin && Twin.bTwin && First.Id == Twin.Id && First.bFinal == Twin.bFinal);
		BS_NEAR("PV réduits du premier", First.HealthMult, 0.6f, 0.0001f);
		BS_NEAR("mêmes réglages", Twin.Health * Twin.HealthMult, First.Health * First.HealthMult, 0.001f);
		BS_EQ("XP au rang du boss", First.XpScale, First.bFinal ? 1 : i / 2 + 1);
		BS_EQ("la même pour le jumeau", Twin.XpScale, First.XpScale);
		BS_TRUE("ils ne pensent pas pareil", First.AISeed != Twin.AISeed);
		BS_TRUE("ils ne naissent pas au même endroit", (First.At - Twin.At).Size() > 0.5);
	}
	BS_EQ("un combat compte un boss vaincu", S.Run.GetState().GetRunStats().BossesKilled, 3);
	BS_EQ("une seule récompense par combat de mi-parcours", S.Economy.Rewards, 2);

	// Le premier seul est tombé : rien n'est encore gagné. Un jumeau introuvable ne perd pas la partie
	FMatchRunSim M;
	M.bInteract = false;
	M.BossCount = 2;
	M.BossTicks = 1000000;
	M.Begin(MatchRunChoice(3, TEXT("tranche")));
	for (int32 i = 0; i < 60 * 3600 && M.BossLeft < 0; ++i) { M.Step(); }
	M.Run.NoteBossKilled(1);
	BS_FALSE("un boss tombé, la partie continue", M.Run.GetState().IsOver());
	BS_EQ("il en reste un", M.Run.GetBossesUp(), 1);
	M.Run.NoteBossKilled(1);
	BS_TRUE("les deux tombés : victoire", M.Run.GetState().GetOutcome() == EBSMatchOutcome::Victory);
	FMatchRunSim T;
	T.bInteract = false;
	T.BossCount = 2;
	T.BossTicks = 1000000;
	T.Begin(MatchRunChoice(3, TEXT("tranche")));
	for (int32 i = 0; i < 60 * 3600 && T.BossLeft < 0; ++i) { T.Step(); }
	T.Run.NoteBossMissing();
	BS_FALSE("jumeau introuvable : le combat continue", T.Run.GetState().IsOver());
	BS_PASS;
}

BS_TEST(FBSMatchRunTeam, "BestSlayer.MatchRun.EquipeEtSolo")
{
	// Ce que le jeu en équipe ajoute au directeur ne change pas une partie en solo, pas pour pas
	FMatchRunSim Plain;
	Plain.Begin(MatchRunChoice(77));
	Plain.Play();
	FMatchRunSim Busy;
	Busy.bBusy = true;
	Busy.Begin(MatchRunChoice(77));
	Busy.Play();
	BS_TRUE("solo : un écran ouvert ne retient rien", Plain.Trace == Busy.Trace);
	BS_EQ("solo : toutes les offres au joueur 1", Plain.Economy.RewardsOf[0], Plain.Economy.Rewards);

	FMatchRunSim Team;
	Team.Players = 3;
	Team.bInteract = false;
	FBSMatchChoice Choice = MatchRunChoice(77);
	Choice.Team = EBSTeamMode::Coop;
	Team.Begin(Choice);
	Team.Play();
	BS_TRUE("équipe : victoire", Team.Run.GetState().GetOutcome() == EBSMatchOutcome::Victory);
	BS_TRUE("équipe : une offre de boss chacun", Team.Economy.RewardsOf[0] == 2 && Team.Economy.RewardsOf[1] == 2 && Team.Economy.RewardsOf[2] == 2);
	BS_PASS;
}

BS_TEST(FBSMatchRunSeeds, "BestSlayer.MatchRun.Seeds")
{
	FMatchRunSim A;
	FMatchRunSim B;
	FMatchRunSim C;
	A.Begin(MatchRunChoice(7));
	B.Begin(MatchRunChoice(7));
	C.Begin(MatchRunChoice(8));
	A.Play();
	B.Play();
	C.Play();
	BS_TRUE("même graine, même partie", A.Trace == B.Trace && A.Spawned == B.Spawned);
	BS_TRUE("autre graine, autre partie", !(A.Trace == C.Trace));
	// Aucune graine ne bloque une partie
	for (uint64 Seed = 100; Seed < 112; ++Seed)
	{
		FMatchRunSim S;
		S.bInteract = Seed % 2 == 0;
		S.Begin(MatchRunChoice(Seed));
		S.Play();
		BS_TRUE("chaque graine se termine", S.Run.GetState().GetOutcome() == EBSMatchOutcome::Victory && S.Bosses.Num() == 3);
	}
	BS_PASS;
}

BS_TEST(FBSMatchRunShort, "BestSlayer.MatchRun.Tranche")
{
	FMatchRunSim S;
	S.bInteract = false;
	S.Begin(MatchRunChoice(3, TEXT("tranche")));
	S.Play();
	BS_TRUE("victoire", S.Run.GetState().GetOutcome() == EBSMatchOutcome::Victory);
	BS_EQ("8 vagues", S.Waves, 8);
	BS_EQ("un seul boss", S.Bosses.Num(), 1);
	BS_TRUE("ferrite des vagues courtes", S.Economy.Amount(1, TEXT("ferrite")) >= 1 + 4 * 2);
	BS_EQ("os de rouille des vagues 4 et 6", S.Economy.Amount(1, TEXT("bones")), 2);
	BS_PASS;
}

BS_TEST(FBSMatchRunFinalBoss, "BestSlayer.MatchRun.BossChoisi")
{
	FMatchRunSim S;
	S.bInteract = false;
	FBSMatchChoice Choice = MatchRunChoice(3, TEXT("tranche"));
	Choice.FinalBoss = TEXT("mere_crachat");
	S.Begin(Choice);
	S.Play();
	BS_TRUE("boss choisi au lancement", S.Bosses.Num() == 1 && S.Bosses[0] == TEXT("mere_crachat"));

	// Boss final introuvable : défaite nommée ; à mi-parcours : la partie continue
	FMatchRunSim M;
	M.bInteract = false;
	M.BossTicks = 1000000;
	M.Begin(MatchRunChoice(3));
	int32 Missing = 0;
	for (int32 i = 0; i < 60 * 3600 && !M.Run.GetState().IsOver(); ++i)
	{
		M.Step();
		if (M.BossLeft > 0)
		{
			M.BossLeft = -1;
			++Missing;
			M.Run.NoteBossMissing();
		}
	}
	BS_EQ("trois boss demandés", Missing, 3);
	BS_TRUE("défaite boss_missing", M.Run.GetState().GetReason() == TEXT("boss_missing"));
	BS_PASS;
}

BS_TEST(FBSMatchRunDefeat, "BestSlayer.MatchRun.Defaite")
{
	FMatchRunSim S;
	S.bInteract = false;
	S.Begin(MatchRunChoice(5));
	for (int32 i = 0; i < 40 * 60; ++i) { S.Step(); }
	int32 Deaths = 0;
	for (int32 i = 0; i < 5 * 3600 && !S.Run.GetState().IsOver(); ++i)
	{
		if (!S.Run.GetState().IsDown(1))
		{
			S.Run.NoteHeroDied(1, FVector2D(0.0, 0.0));
			++Deaths;
		}
		S.Step();
	}
	BS_EQ("une mort de plus que les réapparitions", Deaths, S.Run.GetState().GetConfig().SoloRespawns + 1);
	BS_TRUE("défaite", S.Run.GetState().GetOutcome() == EBSMatchOutcome::Defeat);
	BS_TRUE("les vagues s'arrêtent", S.Run.GetFlow().GetStage() == EBSWaveStage::Over);
	const int32 Before = S.Spawned;
	for (int32 i = 0; i < 600; ++i) { S.Step(); }
	BS_EQ("plus rien ne sort", S.Spawned, Before);
	BS_TRUE("plus d'interaction", !S.Run.Interact(1).IsEmpty());
	BS_PASS;
}

BS_TEST(FBSMatchRunTwist, "BestSlayer.MatchRun.Epreuves")
{
	// Une seule vie et presque aucune pause : la règle se sent dans la partie entière, pas seulement dans ses tables
	const auto UntilOver = [](const FBSMatchTwist& Twist, int32& OutDeaths)
	{
		FMatchRunSim S;
		S.bInteract = false;
		S.Begin(MatchRunChoice(5));
		S.Run.SetTwist(Twist);
		int32 Waves = 0;
		for (int32 i = 0; i < 100 * 60; ++i) { S.Step(); Waves = FMath::Max(Waves, S.Run.GetFlow().GetWave()); }
		OutDeaths = 0;
		for (int32 i = 0; i < 5 * 3600 && !S.Run.GetState().IsOver(); ++i)
		{
			if (!S.Run.GetState().IsDown(1)) { S.Run.NoteHeroDied(1, FVector2D(0.0, 0.0)); ++OutDeaths; }
			S.Step();
		}
		return Waves;
	};
	int32 Plain = 0;
	int32 Bare = 0;
	const int32 WavesPlain = UntilOver(FBSMatchTwist(), Plain);
	FBSMatchTwist Hard;
	Hard.bNoLives = true;
	Hard.Break = 0.35;
	const int32 WavesHard = UntilOver(Hard, Bare);
	std::printf("  100 s de jeu : vague %d, puis vague %d sans pause ; chutes avant la défaite : %d puis %d\n", WavesPlain, WavesHard, Plain, Bare);
	BS_EQ("dernière chance : la première chute finit la partie", Bare, 1);
	BS_TRUE("sans elle, il restait des vies", Plain > 1);
	{
		// En coop il n'y a pas de vies : elle retire le retour tout seul, il faut un allié
		FMatchRunSim Team;
		FBSMatchChoice Choice = MatchRunChoice(4);
		Choice.Team = EBSTeamMode::Coop;
		Team.Begin(Choice);
		BS_TRUE("avant : on revient après un délai", BSMatchRules::CoopRespawnSeconds(5.f, Team.Run.GetState().GetConfig()) > 0.f);
		Team.Run.SetTwist(Hard);
		BS_TRUE("dernière chance en coop : relève seulement", BSMatchRules::CoopRespawnSeconds(5.f, Team.Run.GetState().GetConfig()) < 0.f);
	}
	BS_TRUE("sans pause, les vagues arrivent plus vite", WavesHard >= WavesPlain);
	BS_PASS;
}

BS_TEST(FBSMatchRunRules, "BestSlayer.MatchRun.EpreuvesQuiChangentLesRegles")
{
	int32 Foes[2] = {};
	int32 Guards[2] = {};
	int32 Rifts[2] = {};
	int32 Done = 0;
	for (uint64 Seed = 1; Seed <= 6; ++Seed)
	{
		for (int32 With = 0; With < 2; ++With)
		{
			// La relève : la vague finit quand même, avec un ennemi de plus sur trois environ
			FMatchRunSim A;
			A.Begin(MatchRunChoice(Seed, TEXT("tranche")));
			FBSMatchTwist Relays;
			Relays.RelayEvery = With ? 4 : 0;
			A.Run.SetTwist(Relays);
			A.Play();
			Foes[With] += A.Spawned;
			Done += A.Run.GetState().GetOutcome() == EBSMatchOutcome::Victory ? 1 : 0;

			// Garde rapprochée : des Élites pendant le boss, qui ne le retiennent pas
			FMatchRunSim B;
			B.Begin(MatchRunChoice(Seed, TEXT("tranche")));
			FBSMatchTwist Guard;
			Guard.GuardStart = With ? 2 : 0;
			Guard.GuardPhase = With ? 1 : 0;
			B.Run.SetTwist(Guard);
			bool bCalled = false;
			for (int32 i = 0; i < 60 * 3600 && !B.Run.GetState().IsOver(); ++i)
			{
				const int32 Before = B.Elites;
				B.Step();
				if (B.Run.GetState().GetStage() != EBSMatchStage::Boss) { continue; }
				Guards[With] += B.Elites - Before;
				if (!bCalled) { bCalled = true; B.Run.CallGuard(FVector2D(0.0, 0.0), true); }
			}
			Done += B.Run.GetState().GetOutcome() == EBSMatchOutcome::Victory ? 1 : 0;

			// Murs minces : bien plus de Failles, jamais pendant un boss
			FMatchRunSim C;
			C.Begin(MatchRunChoice(Seed));
			FBSMatchTwist Thin;
			Thin.RiftChance = With ? 1.0 : 0.0;
			Thin.RiftMax = With ? 10 : 0;
			C.Run.SetTwist(Thin);
			C.Play();
			Rifts[With] += C.RiftWaves;
			BS_EQ("aucun portail pendant un boss", C.PoiDuringBoss, 0);
			Done += C.Run.GetState().GetOutcome() == EBSMatchOutcome::Victory ? 1 : 0;
		}
	}
	std::printf("  six graines : relève %d ennemis contre %d ; garde %d Élites de boss contre %d ; Failles %d contre %d\n", Foes[1], Foes[0], Guards[1], Guards[0], Rifts[1], Rifts[0]);
	BS_EQ("toutes les parties vont au bout", Done, 36);
	BS_TRUE("relève : un quart à la moitié d'ennemis en plus", Foes[1] > Foes[0] * 5 / 4 && Foes[1] < Foes[0] * 3 / 2);
	BS_EQ("sans l'épreuve, pas de garde", Guards[0], 0);
	BS_EQ("trois Élites par boss : deux d'escorte, un rappelé", Guards[1], 18);
	BS_TRUE("Failles au moins deux fois plus fréquentes", Rifts[1] >= Rifts[0] * 2 && Rifts[1] >= 30);
	BS_PASS;
}

BS_TEST(FBSMatchRunCoop, "BestSlayer.MatchRun.Coop")
{
	FMatchRunSim S;
	S.Players = 3;
	FBSMatchChoice Choice = MatchRunChoice(11);
	Choice.Team = EBSTeamMode::Coop;
	S.Begin(Choice);
	S.Play();
	BS_TRUE("victoire à trois", S.Run.GetState().GetOutcome() == EBSMatchOutcome::Victory);
	BS_TRUE("chacun a ses objets", S.Economy.Progress->Player(1)->Picked.Num() > 0 && S.Economy.Progress->Player(3)->Picked.Num() > 0);
	FMatchRunSim Solo;
	Solo.Begin(MatchRunChoice(11));
	Solo.Play();
	BS_TRUE("plus d'ennemis à trois", S.Spawned > Solo.Spawned);
	BS_PASS;
}

BS_TEST(FBSMatchRunKeyTaken, "BestSlayer.MatchRun.ToucheInteragir")
{
	// Loin de tout, [Interagir] appelle le Forgeron ; dès qu'une invite attend la touche, elle lui revient
	FMatchRunSim S;
	S.Begin(MatchRunChoice(20261222));
	S.Step();
	BS_TRUE("début de partie : aucune invite", S.Run.Prompt(1).IsEmpty());
	BS_FALSE("la touche est libre", S.Run.IsInteractTaken(1));
	BS_FALSE("joueur absent : jamais prise", S.Run.IsInteractTaken(4));
	int32 Taken = 0;
	int32 Free = 0;
	for (int32 i = 0; i < 60 * 3600 && !S.Run.GetState().IsOver(); ++i)
	{
		S.Step();
		const bool bAltar = S.Run.GetEvents().Active().Type == EBSMatchEventType::Altar;
		const bool bAsks = !S.Run.Prompt(1).IsEmpty() && (S.Run.PromptActs(1) || bAltar);
		BS_TRUE("prise si et seulement si une invite l'attend", S.Run.IsInteractTaken(1) == bAsks);
		Taken += S.Run.IsInteractTaken(1) ? 1 : 0;
		Free += S.Run.IsInteractTaken(1) ? 0 : 1;
	}
	BS_TRUE("les deux cas se présentent", Taken > 0 && Free > Taken);
	BS_PASS;
}

BS_TEST(FBSMatchRunResume, "BestSlayer.MatchRun.SuspendreEtReprendre")
{
	FMatchRunSim A;
	A.bInteract = false;
	BS_TRUE("la partie démarre", A.Begin(MatchRunChoice(20261222)));
	BS_TRUE("possible dès la préparation", A.Run.CanSuspend());
	A.Economy.Progress->AddXp(1, 60);
	A.Economy.Progress->Choose(1, A.Economy.Progress->OpenOffer(1, false, 2), 0);
	int32 Rerolled = A.Economy.Progress->OpenOffer(1, false, 3);
	A.Economy.Progress->Reroll(1, Rerolled);
	A.Economy.Progress->Choose(1, Rerolled, 1);
	// Un moment sans événement ni Faille (Godot ne les garde pas), juste au début de la pause, après un boss
	int32 InWave = 0;
	int32 WrongWhy = 0;
	int32 Guard = 0;
	do
	{
		const EBSMatchStage Before = A.Run.GetState().GetStage();
		A.Step();
		const EBSMatchStage Now = A.Run.GetState().GetStage();
		if (Now == EBSMatchStage::Wave || Now == EBSMatchStage::Boss) 
		{
			InWave += A.Run.CanSuspend() ? 1 : 0;
			const EBSSuspendBar Bar = A.Run.SuspendBar();
			WrongWhy += Bar == (Now == EBSMatchStage::Boss ? EBSSuspendBar::Boss : EBSSuspendBar::Wave) || Bar == EBSSuspendBar::HeroDown ? 0 : 1;
		}
		if (Before != Now && Now == EBSMatchStage::Break && A.Run.GetFlow().GetWave() >= 8 && A.Bosses.Num() > 0 && A.Enemies.Num() == 0
			&& !A.Run.GetEvents().IsActive() && !A.Run.GetRift().IsPortalOpen()) { break; }
	} while (++Guard < 60 * 3600);
	BS_TRUE("une pause trouvée", Guard < 60 * 3600);
	BS_EQ("jamais pendant une vague ou un boss", InWave, 0);
	BS_EQ("et la raison est la bonne", WrongWhy, 0);
	BS_TRUE("possible entre deux vagues", A.Run.CanSuspend());

	FBSRunSave Out;
	A.Run.FillSave(Out);
	A.Economy.Progress->FillSave(1, Out);
	FBSRunSave In;
	BS_TRUE("relue", BSRunSave::Decode(BSRunSave::Encode(Out), In));

	FMatchRunSim B;
	B.bInteract = false;
	FBSMatchChoice Again = MatchRunChoice(static_cast<uint64>(In.Seed));
	Again.FinalBoss = BSSaveJson::FromUtf8(In.FinalBoss);
	BS_TRUE("relancée", B.Begin(Again));
	int32 Taken = 0;
	int32 Levels = 0;
	B.Economy.Progress->Events.ItemTaken = [&Taken](int32, const FBSItemDef&) { ++Taken; };
	B.Economy.Progress->Events.LeveledUp = [&Levels](int32, int32) { ++Levels; };
	BS_TRUE("progression rendue", B.Economy.Progress->Resume(1, In));
	B.Run.Resume(In);

	const FBSPlayerProgress* Pa = A.Economy.Progress->Player(1);
	const FBSPlayerProgress* Pb = B.Economy.Progress->Player(1);
	BS_TRUE("dans la pause", B.Run.GetState().GetStage() == EBSMatchStage::Break);
	BS_EQ("même vague", B.Run.GetFlow().GetWave(), A.Run.GetFlow().GetWave());
	BS_EQ("même horloge", B.Run.GetState().GetTick(), A.Run.GetState().GetTick());
	BS_EQ("mêmes éliminations", B.Run.GetState().GetKills(), A.Run.GetState().GetKills());
	BS_EQ("même niveau", Pb->Level, Pa->Level);
	BS_EQ("objets rejoués, chacun annoncé", Taken, Pa->Picked.Num());
	BS_EQ("aucune offre de niveau en double", Levels, 0);
	BS_EQ("une relance dépensée", B.Economy.Progress->RerollsLeft(1), A.Economy.Progress->RerollsLeft(1));
	BS_EQ("même or", B.Economy.Amount(1, TEXT("gold")), A.Economy.Amount(1, TEXT("gold")));
	for (const FBSStatValue& S : A.Economy.Stats[0].All()) { BS_NEAR("même stat", B.Economy.Stats[0].Get(S.Def.Name), S.Get(), 0.0001f); }
	BS_TRUE("mêmes mutateurs", B.Economy.Progress->Mutators().Active().Num() == A.Economy.Progress->Mutators().Active().Num());

	// Reprise après le chargement : la même partie, au tirage près, jusqu'à la victoire
	A.Trace = B.Trace = 7;
	A.Run.TakeMatchEvents();
	B.Run.TakeMatchEvents();
	A.Bosses.Reset();
	const int32 WavesA = A.Waves;
	A.Play();
	B.Play();
	BS_TRUE("victoire", B.Run.GetState().GetOutcome() == EBSMatchOutcome::Victory);
	BS_EQ("mêmes vagues restantes", B.Waves, A.Waves - WavesA);
	BS_TRUE("mêmes boss", A.Bosses.Num() == B.Bosses.Num() && A.Bosses.Num() > 0 && A.Bosses[0] == B.Bosses[0]);
	BS_TRUE("mêmes ennemis, mêmes points, mêmes événements", A.Trace == B.Trace);
	BS_EQ("mêmes objets", Pb->Picked.Num(), Pa->Picked.Num());
	BS_FALSE("partie finie : plus de suspension", B.Run.SuspendBar() != EBSSuspendBar::Never);
	BS_PASS;
}

BS_TEST(FBSMatchRunChain, "BestSlayer.MatchRun.EpreuveSuspendueReprise")
{
	// La chaîne entière, comme le jeu : épreuves cochées au Banc, quelques vagues, suspension dans un fichier scellé, jeu
	// fermé, jeu rouvert, reprise. L'effet doit être là jusqu'à la victoire, compteurs entamés compris.
	const FString Chosen(TEXT("t_releve,t_derniers_mots,t_garde,t_face_cachee"));
	FMatchRunSim A;
	A.bInteract = false;
	A.Economy.bTuned = true;
	const FBSMatchChoice Choice = MatchRunChoice(20261225);
	BS_TRUE("la partie démarre", A.Begin(Choice));
	A.Economy.Progress->AddTrials(A.Economy.Data.Mutators.Trials(Chosen), Choice.Seed, Choice.Mode);
	A.Run.SetTwist(FBSMatchTwist::From(A.Economy.Progress->Mutators()));
	const FBSMatchTwist& Rules = A.Run.GetTwist();
	BS_TRUE("les quatre épreuves jouent", Rules.RelayEvery == 4 && Rules.LastWordEvery == 3 && Rules.GuardStart > 0 && A.Economy.Progress->Mutators().HasHook(TEXT("offer_face_down")));
	BS_NEAR("la place des gardes vient des données", Rules.GuardSide, static_cast<double>(BSHearthTestData::Tuned(TEXT("mutators.json")).NumberOr(TEXT("mutators.t_garde.hooks.boss_guard_side_m"), 0.f)), 1.0e-6);

	// Une pause où les deux comptes sont entamés
	FBSRunSave Kept;
	int32 Guard = 0;
	do
	{
		const EBSMatchStage Before = A.Run.GetState().GetStage();
		A.Step();
		if (Before == A.Run.GetState().GetStage() || !A.Run.CanSuspend() || A.Enemies.Num() > 0) { continue; }
		// Ni événement ni Faille ouverts : une reprise ne les rend pas, et la suite différerait pour cette raison-là
		if (A.Run.GetEvents().IsActive() || A.Run.GetRift().IsPortalOpen()) { continue; }
		Kept = FBSRunSave();
		A.Run.FillSave(Kept);
	} while ((Kept.RelayCount <= 0 || Kept.WordCount <= 0) && ++Guard < 60 * 3600);
	BS_TRUE("les deux comptes sont entamés", Kept.RelayCount > 0 && Kept.WordCount > 0 && A.Words > 0);
	A.Economy.Progress->FillSave(1, Kept);
	Kept.Hero = "severe";

	FBSMemoryDisk Disk;
	{
		FBSProfileStore Store(Disk, BSHearthTestData::Config());
		Store.Load();
		Store.BeginMatch(Kept.Seed, Kept.Mode, Kept.Hero);
		BS_TRUE("suspendue", Store.SaveSuspend(BSRunSave::Encode(Kept)));
		Store.Close();
	}
	FBSProfileStore Again(Disk, BSHearthTestData::Config());
	Again.Load();
	BS_TRUE("elle attend au retour", Again.HasSuspend());
	FBSRunSave Back;
	BS_TRUE("relue du fichier scellé", BSRunSave::Decode(Again.ReadSuspend(), Back));
	BS_TRUE("comptes gardés", Back.RelayCount == Kept.RelayCount && Back.WordCount == Kept.WordCount);
	BS_TRUE("reprise une fois", Again.StartSuspend() && !Again.HasSuspend());

	FMatchRunSim B;
	B.bInteract = false;
	B.Economy.bTuned = true;
	FBSMatchChoice Same = MatchRunChoice(static_cast<uint64>(Back.Seed));
	Same.FinalBoss = BSSaveJson::FromUtf8(Back.FinalBoss);
	BS_TRUE("relancée", B.Begin(Same));
	BS_TRUE("progression rendue", B.Economy.Progress->Resume(1, Back));
	const TArray<FBSMutatorDef>& Were = A.Economy.Progress->Mutators().Active();
	const TArray<FBSMutatorDef>& Are = B.Economy.Progress->Mutators().Active();
	BS_EQ("les épreuves reviennent avec elle", Are.Num(), Were.Num());
	for (int32 I = 0; I < Were.Num() && I < Are.Num(); ++I) { BS_TRUE("chacune", Are[I].Id == Were[I].Id); }
	BS_EQ("autant de poinçons en jeu", B.Economy.Progress->Mutators().Stamps(), A.Economy.Progress->Mutators().Stamps());
	// Même ordre que ABSMatchDirector : StartMutators, puis ResumeMatch
	B.Run.SetTwist(FBSMatchTwist::From(B.Economy.Progress->Mutators()));
	B.Run.Resume(Back);

	A.Trace = B.Trace = 7;
	A.Words = 0;
	A.Orders.Reset();
	const int32 SpawnedA = A.Spawned;
	A.Run.TakeMatchEvents();
	B.Run.TakeMatchEvents();
	A.Play();
	B.Play();
	BS_TRUE("finie", B.Run.GetState().IsOver());
	BS_TRUE("les morts parlent toujours", B.Words > 10);
	BS_EQ("autant de derniers mots qu'à l'original", B.Words, A.Words);
	BS_EQ("autant d'ennemis, relève et gardes comprises", B.Spawned, A.Spawned - SpawnedA);
	BS_TRUE("mêmes ennemis, mêmes places, mêmes instants", A.Trace == B.Trace);

	// Le contrôle : sans les épreuves, la suite n'est pas la même ; le test voit donc bien leur effet
	FMatchRunSim C;
	C.bInteract = false;
	C.Economy.bTuned = true;
	BS_TRUE("témoin", C.Begin(Same) && C.Economy.Progress->Resume(1, Back));
	C.Run.Resume(Back);
	C.Trace = 7;
	C.Run.TakeMatchEvents();
	C.Play();
	BS_TRUE("sans épreuve, moins d'ennemis et aucun dernier mot", C.Words == 0 && C.Spawned < B.Spawned && C.Trace != B.Trace);
	BS_PASS;
}

// --- Ton bourreau (BSNemesis) ---------------------------------------------------------------------------------------

namespace
{
	FBSNemesisPlan NemesisPlanOf(const TCHAR* Type, int32 Wave)
	{
		FBSNemesisPlan Plan;
		Plan.Stage = EBSNemesisStage::Waiting;
		Plan.TypeId = Type;
		Plan.Wave = Wave;
		Plan.Times = 1;
		Plan.Card = TEXT("oeil_chasseur");
		Plan.CardName = TEXT("Œil du Chasseur");
		Plan.Rarity = TEXT("super_rare");
		return Plan;
	}
}

BS_TEST(FBSMatchRunNemesis, "BestSlayer.Bourreau.UneSeulePlaceChangee")
{
	int32 Came = 0;
	int32 Late = 0;
	int32 MoreElites = 0;
	int32 WorstExtra = 0;
	for (uint64 Seed = 1; Seed <= 12; ++Seed)
	{
		// Même graine, avec et sans lui : autant d'ennemis, aux mêmes places, une seule arrivée différente
		FMatchRunSim With;
		FMatchRunSim Without;
		With.bInteract = Without.bInteract = false;
		With.Begin(MatchRunChoice(Seed));
		Without.Begin(MatchRunChoice(Seed));
		With.Run.SetNemesis(NemesisPlanOf(TEXT("tireur"), 5));
		With.Play();
		Without.Play();
		BS_EQ("autant d'ennemis", With.Spawned, Without.Spawned);
		BS_EQ("une seule fois", With.NemesisWaves.Num(), 1);
		BS_EQ("jamais sans plan", Without.NemesisWaves.Num(), 0);
		int32 Changed = 0;
		for (int32 I = 0; I < With.Arrivals.Num() && I < Without.Arrivals.Num(); ++I) 
		{
			const FMatchRunSim::FArrival& A = With.Arrivals[I];
			const FMatchRunSim::FArrival& B = Without.Arrivals[I];
			BS_TRUE("même place, même hasard", (A.At - B.At).Size() < 1.0e-9 && A.AISeed == B.AISeed);
			Changed += A.Type == B.Type && A.bElite == B.bElite ? 0 : 1;
		}
		BS_TRUE("mêmes tirages jusqu'au bout", With.Economy.Amount(1, TEXT("gold")) == Without.Economy.Amount(1, TEXT("gold")));
		BS_TRUE("au plus une arrivée différente", Changed <= 1);
		BS_EQ("autant de boss", With.Bosses.Num(), Without.Bosses.Num());
		if (With.NemesisWaves.Num() != 1) { continue; }
		++Came;
		BS_TRUE("jamais avant sa vague", With.NemesisWaves[0] >= 5);
		Late += With.NemesisWaves[0] > 5 ? 1 : 0;
		MoreElites += With.Elites - Without.Elites;
		WorstExtra = FMath::Max(WorstExtra, With.Elites - Without.Elites);
	}
	BS_EQ("à toutes les graines", Came, 12);
	BS_TRUE("une Élite de plus au grand maximum", WorstExtra <= 1);
	BS_TRUE("d'habitude il en remplace une", MoreElites < 12);
	BS_TRUE("vague spéciale ou de Faille : il attend la suivante", Late < 12);
	BS_PASS;
}

BS_TEST(FBSMatchRunNemesisUnlock, "BestSlayer.Bourreau.JamaisAvantSonHeure")
{
	// Un Tank n'existe pas avant sa vague : son retour attend
	FMatchRunSim S;
	S.bInteract = false;
	S.Begin(MatchRunChoice(9));
	S.Run.SetNemesis(NemesisPlanOf(TEXT("tank"), 3));
	S.Play();
	BS_EQ("il est venu", S.NemesisWaves.Num(), 1);
	BS_TRUE("pas avant le premier Tank", S.NemesisWaves.Num() == 1 && S.NemesisWaves[0] >= 6);
	// Un type que cette carte ne connaît pas ne bloque rien
	FMatchRunSim Odd;
	Odd.bInteract = false;
	Odd.Begin(MatchRunChoice(9));
	Odd.Run.SetNemesis(NemesisPlanOf(TEXT("inconnu"), 3));
	Odd.Play();
	BS_TRUE("type inconnu : la partie se joue sans lui", Odd.NemesisWaves.Num() == 0 && Odd.Run.GetState().GetOutcome() == EBSMatchOutcome::Victory);
	BS_PASS;
}

BS_TEST(FBSMatchRunNemesisShort, "BestSlayer.Bourreau.ModeCourt")
{
	// Mort tard dans une partie complète, puis huit vagues seulement : il vient quand même, à toutes les graines
	for (uint64 Seed = 1; Seed <= 24; ++Seed)
	{
		FMatchRunSim S;
		S.bInteract = false;
		S.Begin(MatchRunChoice(Seed, TEXT("tranche")));
		S.Run.SetNemesis(NemesisPlanOf(TEXT("tireur"), 10));
		S.Play();
		BS_EQ("il est venu", S.NemesisWaves.Num(), 1);
		BS_TRUE("vers la fin", S.NemesisWaves.Num() == 1 && S.NemesisWaves[0] >= 6 && S.NemesisWaves[0] <= 8);
	}
	FMatchRunSim Long;
	Long.Begin(MatchRunChoice(1));
	Long.Run.SetNemesis(NemesisPlanOf(TEXT("tireur"), 10));
	BS_EQ("partie complète : rien ne change", Long.Run.GetFlow().GetNemesis().Wave, 10);
	BS_PASS;
}

BS_TEST(FBSMatchRunNemesisSuspend, "BestSlayer.Bourreau.PartieSuspendue")
{
	// Suspendue avant, pendant puis après : jamais deux venues, jamais deux revanches
	for (int32 Case = 0; Case < 3; ++Case)
	{
		FMatchRunSim A;
		A.bInteract = false;
		A.Begin(MatchRunChoice(31));
		A.Run.SetNemesis(NemesisPlanOf(TEXT("faucheur"), 4));
		const int32 StopAfter = Case == 0 ? 2 : 8;
		bool bNear = false;
		int32 Guard = 0;
		do
		{
			A.Step();
			bNear = bNear || A.Run.GetFlow().IsNemesisNear();
			if (Case == 0) { BS_TRUE("il ne rôde pas avant l'heure", !A.Run.GetFlow().IsNemesisNear() || A.Run.GetFlow().GetWave() >= 3); }
		} while ((A.Run.GetFlow().GetWave() < StopAfter || !A.Run.CanSuspend() || A.Enemies.Num() > 0) && ++Guard < 60 * 3600);
		if (Case > 0)
		{
			BS_TRUE("annoncé à la pause", bNear);
			BS_EQ("sorti", A.NemesisWaves.Num(), 1);
			BS_FALSE("plus annoncé ensuite", A.Run.GetFlow().IsNemesisNear());
		}
		if (Case == 2)
		{
			BS_TRUE("vengé", A.Run.AvengeNemesis());
			BS_FALSE("une seule fois", A.Run.AvengeNemesis());
		}
		FBSRunSave Out;
		A.Run.FillSave(Out);
		A.Economy.Progress->FillSave(1, Out);
		FBSRunOfferSave Offer;
		Offer.MinRarity = TEXT("super_rare");
		Offer.Card = TEXT("oeil_chasseur");
		Out.Offers.Add(Offer);
		FBSRunSave In;
		BS_TRUE("relue", BSRunSave::Decode(BSRunSave::Encode(Out), In));
		BS_TRUE("l'offre garde sa carte", In.Offers.Num() == 1 && In.Offers[0].Card == TEXT("oeil_chasseur"));
		FMatchRunSim B;
		B.bInteract = false;
		B.Begin(MatchRunChoice(static_cast<uint64>(In.Seed)));
		B.Economy.Progress->Resume(1, In);
		B.Run.Resume(In);
		const FBSNemesisPlan& Kept = B.Run.GetFlow().GetNemesis();
		BS_TRUE("même plan", Kept.TypeId == TEXT("faucheur") && Kept.Card == TEXT("oeil_chasseur") && Kept.CardName == TEXT("Œil du Chasseur") && Kept.Rarity == TEXT("super_rare") && Kept.Times == 1);
		B.Play();
		BS_EQ("il ne vient qu'une fois en tout", A.NemesisWaves.Num() + B.NemesisWaves.Num(), 1);
		BS_EQ("la revanche ne se prend pas deux fois", B.Run.AvengeNemesis() ? 1 : 0, Case == 2 ? 0 : 1);
	}
	BS_PASS;
}
