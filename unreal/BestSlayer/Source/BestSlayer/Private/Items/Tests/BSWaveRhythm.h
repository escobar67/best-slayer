// Densité de l'arène, seconde par seconde. Inclus par $BS_OUT/BSWaveCurveSim.h (modules/courbe_vagues.fixture.sh), après BSWaveCurve.h.
// Le banc d'équilibre donne la puissance du héros à chaque vague ; ici le vrai FBSWaveFlow déroule la partie entière avec elle, en
// complète et en tranche rapide (puissance des vagues 1 à 8 de la partie complète : la rapide donne un peu plus de butin). Sans
// Faille, événement ni forge ouverte. Au cloud seulement.
namespace BSWaveRhythm
{
	constexpr int32 Samples = 5;
	constexpr double SampleAt[Samples] = {5.0, 10.0, 15.0, 25.0, 40.0};
	/** « Arène vide » : ce nombre d'ennemis ou moins. */
	constexpr int32 Few = 3;
	/** Cibles que le héros use en même temps. */
	constexpr int32 Targets = 6;
	/** Boss final de la tranche rapide : 60 à 90 s visées (arena_waves.json, _doc_final). */
	constexpr double ShortFinal = 75.0;

	struct FHeroAt { double Rate = 1.0, Ehp = 100.0, Walk = 4.0, Tier = 1.0; };
	struct FRow
	{
		double Alive[Samples] = {}, Empty[Samples] = {}, Seconds = 0.0, Rest = 0.0, Threat = 0.0, FewS = 0.0, Peak = 0.0, Xp = 0.0;
		int32 N = 0;
	};
	struct FTotal
	{
		FRow At[21];
		/** Hors boss : temps, temps à trois ennemis ou moins, temps de pause ; Run : partie entière. */
		double Open = 0.0, FewS = 0.0, Rest = 0.0, Run = 0.0, Threat = 0.0;
		int32 Most = 0, N = 0, Cut = 0;
	};
	struct FState { bool bOn = false; FHeroAt Hero[21]; FTotal Full, Short; };
	inline FState& S() { static FState One; return One; }

	inline void NoteHero(int32 Wave, double Rate, double Ehp, double Walk, double Tier) { S().Hero[Wave] = {Rate, Ehp, Walk, Tier}; }

	class FFlat : public IBSWaveGround
	{
		virtual bool IsFree(const FVector2D&) const override { return true; }
	};

	struct FFoe { double Health, Dps, Blast, Age, Xp; int32 Wave; };

	inline void Play(FTotal& To, const TCHAR* Mode, uint64 Seed, bool bTuned, const double* BossS)
	{
		TArray<FString> Errors;
		static std::map<std::string, std::pair<FBSWaveTables, FBSMatchConfig>> Known;
		const std::string Name = std::string(*FString(Mode)) + *Difficulty() + (bTuned ? "+" : "-");
		if (Known.find(Name) == Known.end())
		{
			FBSWaveSelection Pick;
			Pick.Difficulty = Difficulty();
			Pick.Mode = Mode;
			std::pair<FBSWaveTables, FBSMatchConfig> Made;
			const FBSFlatJson Json = Read("arena_waves.json", bTuned);
			FBSWaveTables::Build(Json, Read("enemies.json", bTuned), FBSFlatJson(), Pick, Made.first, Errors);
			Made.second.Load(Json, Mode, Difficulty(), Errors);
			Known[Name] = Made;
		}
		const FBSWaveTables& T = Known[Name].first;
		const FWorld& W = World(bTuned);
		FBSRngStreams Rng;
		Rng.SetAuthority(true);
		Rng.BeginMatch(Seed);
		FFlat Ground;
		FBSWaveInput In;
		In.Ground = &Ground;
		In.WavesRng = Rng.Stream(TEXT("waves"));
		In.SpawnsRng = Rng.Stream(TEXT("spawns"));
		In.LivingHeroes.Add(FVector2D(0.0, 0.0));
		FBSWaveFlow Flow;
		Flow.Begin(T);
		std::vector<FFoe> Here;
		constexpr double Dt = 1.0 / 60.0;
		double Clock = 0.0, Since = 0.0, BossLeft = 0.0, Chase = 0.0, Peak = 0.0;
		int32 Wave = 0, Next = Samples, Bosses = 0;
		for (int32 Tick = 0; Tick < 60 * 60 * 60 && Flow.GetStage() != EBSWaveStage::Over; ++Tick)
		{
			Clock += Dt;
			In.PaceSeconds = Clock;
			In.CrowdMinutes = BSMatchRules::ProgressMinutes(Clock, Flow.GetWave(), Known[Name].second.Mode);
			In.XpTier = W.Data.Xp.ValueTier(static_cast<float>(In.CrowdMinutes));
			const bool bBoss = Flow.GetStage() == EBSWaveStage::Boss;
			In.AliveTotal = static_cast<int32>(Here.size()) + (bBoss ? 1 : 0);
			In.AliveInWave = 0;
			for (const FFoe& F : Here) { In.AliveInWave += F.Wave == Flow.GetWave(); }
			TArray<FBSWaveEvent> Out;
			Flow.Step(Dt, In, Out);
			for (const FBSWaveEvent& E : Out)
			{
				if (E.Type == EBSWaveEventType::WaveStarted)
				{
					// Une vague suivante déjà partie : la précédente était finie à ces instants
					for (; Wave > 0 && Next < Samples; ++Next) { To.At[Wave].Empty[Next] += 1.0; }
					To.At[Wave].Peak += Peak;
					Peak = 0.0;
					Wave = E.Wave; Since = 0.0; Next = 0; Chase = S().Hero[Wave].Walk - BSWaveCurve::Reach;
					++To.At[Wave].N;
				}
				if (E.Type == EBSWaveEventType::StartMidBoss) { BossLeft = BossS[FMath::Min(Bosses++, 1)]; }
				if (E.Type == EBSWaveEventType::StartFinalBoss) { BossLeft = FString(Mode) == FString(TEXT("tranche")) ? ShortFinal : BossS[2]; }
				if (E.Type != EBSWaveEventType::GroupArrived) { continue; }
				for (const FBSWaveOrder& O : E.Orders)
				{
					const FString Type = FString(TEXT("types.")) + O.Entry.TypeId;
					const bool bElite = O.Entry.bElite;
					const double Hit = W.Enemies.NumberOr(Type + TEXT(".damage"), 0.f) * O.DamageScale * (bElite ? W.Enemies.NumberOr(TEXT("elite.damage_mult"), 1.5f) : 1.f);
					const double Every = BSWaveCurve::Cycle(O.Entry.TypeId);
					Here.push_back({W.Enemies.NumberOr(Type + TEXT(".health"), 20.f) * O.HealthScale * (bElite ? W.Enemies.NumberOr(TEXT("elite.health_mult"), 5.f) : 1.f),
						Every > 0.0 ? Hit / Every : 0.0, O.Entry.TypeId == FString(TEXT("petard")) ? Hit : 0.0, 0.0,
						W.Enemies.NumberOr(Type + TEXT(".xp"), 1.f) * O.XpScale * O.Share * (bElite ? W.Enemies.NumberOr(TEXT("elite.xp_mult"), 8.f) : 1.f), Wave});
				}
			}
			Since += Dt;
			FRow& Row = To.At[FMath::Max(Wave, 1)];
			const FHeroAt& Hero = S().Hero[FMath::Max(Wave, 1)];
			const bool bFight = Flow.GetStage() == EBSWaveStage::Boss;
			// Les plus anciens d'abord, à plusieurs à la fois ; plus la foule est dense, plus un coup en touche
			int32 Near = 0;
			for (FFoe& F : Here) { F.Age += Dt; Near += F.Age >= BSWaveCurve::Reach; }
			double Hurt = 0.0;
			for (const FFoe& F : Here) { Hurt += F.Age >= BSWaveCurve::Reach ? F.Dps * Dt : 0.0; }
			if (Near > 0 && Here.size() <= static_cast<size_t>(Few) && Chase > 0.0) { Chase -= Dt; } // les derniers sont loin : il faut aller les chercher
			else if (Near > 0)
			{
				const double Dense = std::pow(static_cast<double>(Near) / 9.0, 0.35);
				double Left = Hero.Rate * Dense * Dt * (bFight ? 0.35 : 1.0);
				int32 Hits = FMath::Min(Near, Targets);
				for (FFoe& F : Here)
				{
					if (Hits <= 0) { break; }
					if (F.Age < BSWaveCurve::Reach) { continue; }
					const double Take = FMath::Min(Left / Hits, F.Health);
					F.Health -= Take;
					Left -= Take;
					--Hits;
					if (F.Health <= 1.e-6) { Hurt += 0.5 * F.Blast; Row.Xp += F.Xp; }
				}
				Here.erase(std::remove_if(Here.begin(), Here.end(), [](const FFoe& F) { return F.Health <= 1.e-6; }), Here.end());
			}
			const int32 Alive = static_cast<int32>(Here.size());
			To.Most = FMath::Max(To.Most, Alive + (bFight ? 1 : 0));
			To.Run += Dt;
			To.Threat += Hurt / Hero.Ehp;
			Row.Threat += Hurt / Hero.Ehp;
			if (Wave > 0 && Next < Samples && Since >= SampleAt[Next])
			{
				if (bFight) { Next = Samples; }
				else { Row.Alive[Next] += Alive; Row.Empty[Next] += Alive <= Few || Flow.GetStage() != EBSWaveStage::Wave || Flow.GetWave() != Wave; ++Next; }
			}
			if (bFight)
			{
				BossLeft -= Dt;
				if (BossLeft <= 0.0) { TArray<FBSWaveEvent> Done; Flow.NotifyBossDefeated(Done); Next = Samples; }
				continue;
			}
			To.Open += Dt;
			To.FewS += Alive <= Few ? Dt : 0.0;
			if (Flow.GetStage() == EBSWaveStage::Wave) { Row.Seconds += Dt; Row.FewS += Alive <= Few ? Dt : 0.0; Peak = FMath::Max(Peak, static_cast<double>(Alive)); }
			else { To.Rest += Dt; Row.Rest += Dt; }
		}
		To.At[Wave].Peak += Peak;
		++To.N;
	}

	inline void Finish(uint64 Seed, bool bTuned, const double* BossS)
	{
		if (!S().bOn) { return; }
		Play(S().Full, TEXT("complete"), Seed, bTuned, BossS);
		Play(S().Short, TEXT("tranche"), Seed, bTuned, BossS);
	}

	inline void Print(const char* Name, const FTotal& T, int32 Waves)
	{
		std::printf("  %s : %.1f min, pauses %.0f %% de la partie, %.0f %% du temps hors boss à %d ennemis ou moins, menace %.1f barres (%.2f par min), au plus %d vivants\n", Name, T.Run / T.N / 60.0,
			100.0 * T.Rest / T.Run, 100.0 * T.FewS / T.Open, Few, T.Threat / T.N, T.Threat / (T.Run / 60.0), T.Most);
		const auto Line = [&](const char* What, const auto& Get) { std::printf("    %-14s", What); for (int32 I = 1; I <= Waves; ++I) { std::printf(" %5.1f", Get(T.At[I]) / FMath::Max(T.At[I].N, 1)); } std::printf("\n"); };
		for (int32 K = 0; K < Samples; ++K) { Line((std::string("vivants a ") + std::to_string(static_cast<int>(SampleAt[K])) + "s").c_str(), [K](const FRow& R) { return R.Alive[K]; }); }
		Line("vide a 25s %", [](const FRow& R) { return 100.0 * R.Empty[3]; });
		Line("duree", [](const FRow& R) { return R.Seconds; });
		Line("dont <=3", [](const FRow& R) { return R.FewS; });
		Line("menace", [](const FRow& R) { return R.Threat; });
		Line("xp", [](const FRow& R) { return R.Xp; });
		Line("plus haut", [](const FRow& R) { return R.Peak; });
	}
}
