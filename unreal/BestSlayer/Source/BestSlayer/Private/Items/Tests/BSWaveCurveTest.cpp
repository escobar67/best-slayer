#if defined(BS_CLOUD_TESTS)
// Courbe de difficulté des vagues (BestSlayer.CourbeVagues.*) : mesurée par le banc d'équilibre, aux trois difficultés. Au cloud seulement.
#pragma GCC optimize("O2")
#include "BSWaveCurveSim.h"

using namespace BSWaveCurveSim;

namespace
{
	struct FMeasured
	{
		/** Moyenne géométrique des quatre héros. */
		BSWaveCurve::FCurve All;
		BSWaveCurve::FCurve Of[4];
		double Minutes = 0.0, Final = 0.0, Level = 0.0, Gold = 0.0;
	};

	int32 CurveRuns() { const char* Asked = std::getenv("BS_COURBE"); return Asked ? FMath::Max(std::atoi(Asked), 1) : 0; }

	/** Case, comme dans Equilibre.Rapport : 0 données de Godot ; 1 sans rythme ; 2 lent ; 3 vif, en rythme. */
	FMeasured MeasureCurve(const TCHAR* Level, int32 Case, int32 Runs, bool bDense = false)
	{
		Difficulty() = Level;
		BSWaveRhythm::S() = BSWaveRhythm::FState();
		BSWaveRhythm::S().bOn = CurveRuns() > 0 || bDense;
		FMeasured Out;
		for (int32 I = 1; I <= BSWaveCurve::Waves; ++I) { Out.All.At[I] = {1.0, 1.0, 1.0, 1.0, 1}; }
		for (int32 H = 0; H < 4; ++H)
		{
			BSWaveCurve::Notes() = BSWaveCurve::FCurve();
			const FMeanOf M = Many(Heroes[H], Runs, Case > 0, Case == 2 ? UseSlow : UseFast, Case > 1);
			Out.Minutes += M.Of(M.Sum.Minutes) / 4.0;
			Out.Final += M.Of(M.Sum.BossS[2]) / 4.0;
			Out.Level += M.Of(M.Sum.Level) / 4.0;
			Out.Gold += M.Of(M.Sum.Gold) / 4.0;
			for (int32 I = 1; I <= BSWaveCurve::Waves; ++I)
			{
				BSWaveCurve::FPoint P = BSWaveCurve::Notes().At[I], &To = Out.All.At[I];
				for (double* V : {&P.Seconds, &P.Threat, &P.Alive, &P.Hits, &P.Blast, &P.Elite}) { *V /= FMath::Max(P.N, 1); }
				Out.Of[H].At[I] = P;
				To.Seconds *= std::pow(P.Seconds, 0.25); To.Threat *= std::pow(P.Threat, 0.25); To.Alive *= std::pow(P.Alive, 0.25); To.Hits *= std::pow(P.Hits, 0.25);
			}
		}
		if (CurveRuns() > 0)
		{
			std::printf("%s, joueur %d : %.1f min, boss final %.0f s, niveau %.1f, or restant %.0f\n", *FString(Level), Case, Out.Minutes, Out.Final, Out.Level, Out.Gold);
			BSWaveRhythm::Print("complete", BSWaveRhythm::S().Full, 20);
			BSWaveRhythm::Print("tranche", BSWaveRhythm::S().Short, 8);
			for (const auto& Row : {std::pair<const char*, double BSWaveCurve::FPoint::*>{"durée", &BSWaveCurve::FPoint::Seconds}, {"menace", &BSWaveCurve::FPoint::Threat}, {"debout", &BSWaveCurve::FPoint::Alive}, {"coups", &BSWaveCurve::FPoint::Hits}})
			{
				std::printf("  %-7s", Row.first);
				for (int32 I = 1; I <= BSWaveCurve::Waves; ++I) { std::printf(" %5.1f", Out.All.At[I].*Row.second); }
				std::printf("\n");
			}
			for (int32 H = 0; H < 4; ++H)
			{
				for (const auto& Row : {std::pair<const char*, double BSWaveCurve::FPoint::*>{"menace", &BSWaveCurve::FPoint::Threat}, {"pétard", &BSWaveCurve::FPoint::Blast}, {"pire", &BSWaveCurve::FPoint::Worst}, {"élite", &BSWaveCurve::FPoint::Elite}})
				{
					std::printf("  %s %-9s", Row.first, *FString(Heroes[H]));
					for (int32 I = 1; I <= BSWaveCurve::Waves; ++I) { std::printf(" %.2f", Out.Of[H].At[I].*Row.second); }
					std::printf("\n");
				}
			}
		}
		return Out;
	}
}

BS_TEST(FBSWaveCurveReport, "BestSlayer.CourbeVagues.Rapport")
{
	if (CurveRuns() == 0) { BS_PASS; }
	const char* const Only = std::getenv("BS_CAS");
	const char* const Lone = std::getenv("BS_DIFFICULTE");
	for (const TCHAR* Level : {TEXT("normal"), TEXT("difficile"), TEXT("cauchemar")})
	{
		if (Lone && FString(Level) != FString(Lone)) { continue; }
		for (int32 Case = 0; Case < 4; ++Case) { if (!Only || std::atoi(Only) == Case) { MeasureCurve(Level, Case, CurveRuns()); } }
	}
	BS_PASS;
}

namespace
{
	double Peak(const BSWaveCurve::FCurve& C, int32 From, int32 To)
	{
		double Top = 0.0;
		for (int32 I = From; I <= To; ++I) { Top = FMath::Max(Top, C.At[I].Threat); }
		return Top;
	}
	double Mean(const BSWaveCurve::FCurve& C, int32 From, int32 To)
	{
		double Sum = 0.0;
		for (int32 I = From; I <= To; ++I) { Sum += C.At[I].Threat; }
		return Sum / (To - From + 1);
	}
}

namespace
{
	/** Trois actes, coupés par les boss des vagues 8 et 16 : chacun monte, commence par un répit, et la fin vaut au moins le début (le joueur lent n'y arrive qu'à un dixième près). Huit parties par héros, graines fixes : garde contre une régression, pas une preuve (à trois, le tirage l'emporte). */
	void CheckActs(int32 Case)
	{
		const FMeasured M = MeasureCurve(TEXT("normal"), Case, 8);
		const FString Who = Case == 3 ? TEXT("vif") : TEXT("lent");
		const auto Say = [&Who](const char* What) { return std::string(*Who) + " : " + What; };
		const BSWaveCurve::FCurve& C = M.All;
		BS_TRUE(Say("l'acte 1 monte vers son boss").c_str(), Mean(C, 6, 8) > Mean(C, 2, 4) * 1.02);
		BS_TRUE(Say("l'acte 2 monte vers son boss").c_str(), Mean(C, 14, 16) > Mean(C, 9, 11) * 1.4);
		BS_TRUE(Say("l'acte 3 monte vers le boss final").c_str(), Mean(C, 19, 20) > Mean(C, 17, 18) * 1.09);
		BS_TRUE(Say("répit après le premier boss").c_str(), C.At[9].Threat < C.At[8].Threat * 0.85);
		BS_TRUE(Say("répit après le deuxième boss").c_str(), C.At[17].Threat < C.At[16].Threat * 0.85);
		BS_TRUE(Say("l'acte 2 culmine plus haut que l'acte 1").c_str(), Peak(C, 9, 16) > Peak(C, 2, 8) * 1.15);
		// La vague 1 se joue sans objet ni niveau : elle se compare à part
		BS_TRUE(Say("la fin tient le danger de l'acte 1 (joueur lent : à un dixième près)").c_str(), Peak(C, 17, 20) > Peak(C, 2, 8) * (Case == 3 ? 1.05 : 0.9));
		BS_TRUE(Say("la suite rejoint le danger de la première vague (joueur lent : à un vingtième près)").c_str(), Peak(C, 9, 20) > C.At[1].Threat * (Case == 3 ? 1.0 : 0.95));
		double Fewest = 1.e6;
		for (int32 I = 1; I <= BSWaveCurve::Waves; ++I) { Fewest = FMath::Min(Fewest, C.At[I].Hits); }
		BS_TRUE(Say("il faut au moins sept coups de Faucheur, à toute vague").c_str(), Fewest >= 7.0);
		const double Rift = World(true).Tables.Rift.DamageMult;
		for (int32 H = 0; H < 4; ++H)
		{
			double Worst = 0.0, Slog = 0.0;
			for (int32 I = 1; I <= BSWaveCurve::Waves; ++I) { Worst = FMath::Max(Worst, M.Of[H].At[I].Worst); Slog = FMath::Max(Slog, M.Of[H].At[I].Elite); }
			BS_TRUE(Say("un Pétard, même de Faille, ne tue pas d'un coup un héros à pleine vie").c_str(), Worst * Rift < 1.0);
			BS_TRUE(Say("une Élite tombe en moins de 18 s de coups, en moyenne").c_str(), Slog < 18.0);
		}
		BS_TRUE(Say("durée de la partie").c_str(), M.Minutes >= 12.0 && M.Minutes <= 25.0);
		BS_TRUE(Say("durée du boss final").c_str(), M.Final >= 110.0 && M.Final <= 210.0);
	}
}

BS_TEST(FBSWaveCurveActsFast, "BestSlayer.CourbeVagues.ActesVif") { CheckActs(3); BS_PASS; }
BS_TEST(FBSWaveCurveActsSlow, "BestSlayer.CourbeVagues.ActesLent") { CheckActs(2); BS_PASS; }

BS_TEST(FBSWaveCurveLevels, "BestSlayer.CourbeVagues.Difficultes")
{
	const FMeasured Easy = MeasureCurve(TEXT("normal"), 3, 6), Hard = MeasureCurve(TEXT("difficile"), 3, 6), Worst = MeasureCurve(TEXT("cauchemar"), 3, 6);
	for (const auto& Act : {std::pair<int32, int32>{1, 8}, {9, 16}, {17, 20}})
	{
		BS_TRUE("difficile dépasse normal dans chaque acte", Mean(Hard.All, Act.first, Act.second) > Mean(Easy.All, Act.first, Act.second) * 1.25);
		BS_TRUE("cauchemar dépasse difficile dans chaque acte", Mean(Worst.All, Act.first, Act.second) > Mean(Hard.All, Act.first, Act.second) * 1.2);
	}
	for (const FMeasured* M : {&Hard, &Worst})
	{
		BS_TRUE("l'acte 2 monte vers son boss", Mean(M->All, 14, 16) > Mean(M->All, 9, 11) * 1.2);
		BS_TRUE("la fin est en moyenne plus dure que les vagues 2 à 8", Mean(M->All, 17, 20) > Mean(M->All, 2, 8));
		BS_TRUE("joueur vif : 12 à 25 min, boss final 110 à 210 s", M->Minutes >= 12.0 && M->Minutes <= 25.0 && M->Final >= 110.0 && M->Final <= 210.0);
	}
	BS_PASS;
}

/** L'arène est pleine dès les premières secondes, dans les deux modes, sans dépasser 60 ennemis ; les pauses restent courtes. */
BS_TEST(FBSWaveCurveCrowd, "BestSlayer.CourbeVagues.Densite")
{
	for (const auto& Level : {std::pair<const TCHAR*, double>{TEXT("normal"), 10.0}, {TEXT("cauchemar"), 14.0}})
	{
		MeasureCurve(Level.first, 3, 3, true);
		for (const auto& Mode : {std::pair<const BSWaveRhythm::FTotal*, int32>{&BSWaveRhythm::S().Full, 20}, {&BSWaveRhythm::S().Short, 8}})
		{
			const BSWaveRhythm::FTotal& T = *Mode.first;
			for (int32 I = 1; I <= Mode.second; ++I)
			{
				BS_TRUE("cinq secondes après le départ d'une vague, l'arène est déjà pleine", T.At[I].Alive[0] / FMath::Max(T.At[I].N, 1) >= Level.second);
			}
			BS_TRUE("trois ennemis ou moins : moins de deux cinquièmes du temps", T.FewS < 0.4 * T.Open);
			BS_TRUE("pauses : moins de 15 % de la partie", T.Rest < 0.15 * T.Run);
			BS_TRUE("jamais plus de 60 ennemis", T.Most <= 60);
		}
	}
	BS_PASS;
}

/** Le Débordement garde la montée d'avant (reglages/arena_maps.json) : ses envois et son boss du centre sont réglés avec elle. */
BS_TEST(FBSWaveCurvePvp, "BestSlayer.CourbeVagues.Debordement")
{
	FBSFlatJson Maps;
	for (const BSWaveCurveMaps::FRow& R : BSWaveCurveMaps::Rows) { Maps.AddNumber(R.Key, R.Number); }
	const auto Tables = [&Maps](const TCHAR* Map, const TCHAR* Mode)
	{
		TArray<FString> Errors;
		FBSWaveSelection Pick;
		Pick.Difficulty = TEXT("normal");
		Pick.Map = Map;
		Pick.Mode = Mode;
		FBSWaveTables Out;
		FBSWaveTables::Build(Read("arena_waves.json", true), Read("enemies.json", true), Maps, Pick, Out, Errors);
		return Out;
	};
	const FBSWaveTables Duel = Tables(TEXT("debordement"), TEXT("debordement")), Solo = Tables(TEXT("fonderie"), TEXT("complete"));
	BS_NEAR("PV par vague", Duel.HealthGrowth, 0.62, 1.e-4);
	BS_NEAR("PV, fin de partie", Duel.HealthGrowthLate, 0.017, 1.e-4);
	BS_NEAR("dégâts par vague", Duel.DamageGrowth, 0.09, 1.e-4);
	// modes.<id>.rhythm n'existe que pour les deux parties solo et coop : budget (donc prix), foule et pauses du duel ne bougent pas
	BS_NEAR("budget du duel", Duel.BudgetBase, 12.0, 1.e-6);
	BS_NEAR("budget du duel, par vague", Duel.BudgetGrowth, 1.3, 1.e-6);
	BS_NEAR("budget du duel, fin", Duel.BudgetGrowthLate, 0.05, 1.e-6);
	BS_NEAR("foule du duel, début", Duel.MaxAliveStart, 6.0, 1.e-6);
	BS_NEAR("foule du duel, fin", Duel.MaxAliveEnd, 30.0, 1.e-6);
	BS_NEAR("pause du duel", Duel.BreakTime, 8.0, 1.e-6);
	BS_TRUE("aucun rythme propre au duel", Duel.Rhythm.RefillBelow == 0.0 && Duel.Rhythm.TailCount == 0 && BSWaveCompose::CrowdShare(20, Duel) == 1.0);
	BS_TRUE("la partie solo a le sien", Solo.BudgetBase > 2.0 * Duel.BudgetBase && Solo.BreakTime <= 0.5 * Duel.BreakTime);
	BS_TRUE("la partie solo suit sa propre courbe", Solo.DamageGrowth > Duel.DamageGrowth + 0.01 && Solo.HealthGrowth < Duel.HealthGrowth - 0.01);
	BS_PASS;
}
#endif
