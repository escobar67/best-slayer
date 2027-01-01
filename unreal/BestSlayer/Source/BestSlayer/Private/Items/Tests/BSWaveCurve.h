// Courbe de difficulté vague par vague. Inclus par $BS_OUT/BSWaveCurveSim.h (modules/courbe_vagues.fixture.sh), à l'intérieur du banc
// d'équilibre : FWorld, FPower et FBSWaveEntry viennent de lui. Au cloud seulement.
namespace BSWaveCurve
{
	constexpr int32 Waves = 20;
	/**
	 * Une vague. Seconds : sa durée. Threat : barres de vie que la foule enlèverait à un héros qui n'esquive aucun coup ; elle compare
	 * des vagues entre elles, ce n'est pas un taux de mort. Alive : ennemis debout en moyenne. Hits : coups de Faucheur pour user la vie,
	 * vol de vie, esquive et étourdissements des objets compris. Blast : part de la barre qu'un Pétard enlève d'un coup, sans rien de tout cela ;
	 * Worst : la même, pour la partie la plus fragile. Elite : secondes pour abattre l'Élite la plus solide de la vague,
	 * sans son armure ni son bouclier, au débit du héros sur une seule cible.
	 */
	struct FPoint { double Seconds = 0.0, Threat = 0.0, Alive = 0.0, Hits = 0.0, Blast = 0.0, Worst = 0.0, Elite = 0.0; int32 N = 0; };
	struct FCurve { FPoint At[Waves + 1]; };
	inline FCurve& Notes() { static FCurve All; return All; }

	/** Arrivée au contact (s). */
	constexpr double Reach = 1.5;

	/** Un coup toutes les combien de secondes : préparation, coup, reprise et approche, recopiés à la main de enemies.json (à reprendre s'il change). 0 : ne frappe pas en boucle. */
	inline double Cycle(const FString& Id)
	{
		static const std::map<std::string, double> Known = {{"faucheur", 2.5}, {"tireur", 3.4}, {"petard", 0.0}, {"tank", 3.0}, {"fissureur", 4.5},
			{"soigneur", 0.0}, {"volant", 5.5}, {"arpenteur", 3.7}, {"bourdon", 2.8}, {"glaneur", 2.9}};
		const auto It = Known.find(std::string(*Id));
		return It == Known.end() ? 3.0 : It->second;
	}

	/** Joue une vague : les groupes arrivent, le héros tue les plus anciens d'abord, tous ceux qui sont debout frappent. */
	inline FPoint Play(int32 Wave, const TArray<FBSWaveEntry>& Queue, const FWorld& W, double Ehp, double Rate, int32 Cap)
	{
		struct FFoe { double Health, Dps, Blast; };
		std::vector<FFoe> Wait, Here;
		const double Tough = BSWaveCompose::HealthMultiplier(Wave, W.Tables), Hurt = BSWaveCompose::DamageMultiplier(Wave, W.Tables);
		const double Soft = BSWaveCompose::CrowdHealth(Wave, W.Tables), Light = BSWaveCompose::CrowdDamage(Wave, W.Tables);
		for (const FBSWaveEntry& E : Queue)
		{
			const FString Type = FString(TEXT("types.")) + E.TypeId;
			const double Hit = W.Enemies.NumberOr(Type + TEXT(".damage"), 0.f) * Hurt * (E.bElite ? W.Enemies.NumberOr(TEXT("elite.damage_mult"), 1.5f) : Light);
			const double Every = Cycle(E.TypeId);
			Wait.push_back({W.Enemies.NumberOr(Type + TEXT(".health"), 20.f) * Tough * (E.bElite ? W.Enemies.NumberOr(TEXT("elite.health_mult"), 5.f) * W.Tables.Rhythm.EliteHealth : Soft),
				Every > 0.0 ? Hit / Every : 0.0, E.TypeId == FString(TEXT("petard")) ? Hit : 0.0});
		}
		FPoint P;
		P.N = 1;
		P.Hits = Ehp / (W.Enemies.NumberOr(TEXT("types.faucheur.damage"), 15.f) * Hurt * Light);
		constexpr double Step = 0.05;
		size_t Next = 0;
		double Sum = 0.0, Wait0 = 0.0, T = 0.0;
		for (; T < 300.0 && (Next < Wait.size() || !Here.empty()); T += Step)
		{
			Wait0 -= Step;
			if (Wait0 <= 0.0)
			{
				for (int32 I = 0; I < W.Tables.GroupSizeMax && Next < Wait.size() && static_cast<int32>(Here.size()) < Cap; ++I) { Here.push_back(Wait[Next++]); }
				Wait0 = static_cast<double>(Here.size()) < W.Tables.Rhythm.RefillBelow * Cap ? W.Tables.Rhythm.RefillInterval : W.Tables.GroupInterval;
			}
			double Left = T < Reach ? 0.0 : Rate * Step;
			while (Left > 0.0 && !Here.empty())
			{
				const double Take = FMath::Min(Left, Here.front().Health);
				Here.front().Health -= Take;
				Left -= Take;
				if (Here.front().Health > 1.e-9) { break; }
				Sum += 0.5 * Here.front().Blast; // un Pétard sur deux explose sur le héros
				Here.erase(Here.begin());
			}
			for (const FFoe& F : Here) { Sum += F.Dps * Step; }
			P.Alive += static_cast<double>(Here.size()) * Step;
		}
		P.Seconds = T;
		P.Alive /= FMath::Max(T, Step);
		P.Threat = Sum / Ehp;
		return P;
	}

	inline void Note(int32 Wave, const TArray<FBSWaveEntry>& Queue, const FWorld& W, const FPower& P, double Rate, int32 Cap, double Last)
	{
		const FPoint One = Play(Wave, Queue, W, P.Ehp, Rate, Cap);
		FPoint& To = Notes().At[Wave];
		To.Seconds += Last; To.Threat += One.Threat; To.Alive += One.Alive; To.Hits += One.Hits; ++To.N;
		const double Blast = W.Enemies.NumberOr(TEXT("types.petard.damage"), 30.f) * BSWaveCompose::DamageMultiplier(Wave, W.Tables) * BSWaveCompose::CrowdDamage(Wave, W.Tables) / FMath::Max(P.Bar, 1.0);
		To.Blast += Blast;
		To.Worst = FMath::Max(To.Worst, Blast);
		double Toughest = W.Enemies.NumberOr(TEXT("types.faucheur.health"), 30.f);
		for (const auto& Big : {std::pair<const TCHAR*, int32>{TEXT("tank"), 6}, {TEXT("bourdon"), 10}})
		{
			if (Wave >= Big.second) { Toughest = FMath::Max(Toughest, static_cast<double>(W.Enemies.NumberOr(FString(TEXT("types.")) + Big.first + TEXT(".health"), 0.f))); }
		}
		To.Elite += Toughest * W.Enemies.NumberOr(TEXT("elite.health_mult"), 5.f) * BSWaveCompose::HealthMultiplier(Wave, W.Tables) * W.Tables.Rhythm.EliteHealth / FMath::Max(P.Boss * UseBoss, 1.0);
	}
}
