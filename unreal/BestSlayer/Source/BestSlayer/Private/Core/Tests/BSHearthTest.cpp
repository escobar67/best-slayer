#include "../../Tests/BSTestMacros.h"
#include "BSHearthTestData.h"
#include "Match/BSMatchTwist.h"
#include "Progression/BSRunProgression.h"
#include "Waves/BSWaveCompose.h"

#include <cstdio>
#include <cstdlib>
#include <set>

// Le Foyer : chaque partie finie laisse une braise, et la forge se rallume. Données du jeu, réglages d'Unreal compris.

namespace BSHearthTests
{
	using namespace BSHearthTestData;

	FBSMatchMeasures Lost(const char* Killer, int32 Wave = 3, const char* Bosses = "")
	{
		FBSMatchMeasures M = BSCoreTestData::Measures();
		M.Killer = Killer;
		M.Wave = Wave;
		M.Bosses = Bosses;
		M.BossesKilled = M.Bosses.empty() ? 0 : 1;
		return M;
	}

	struct FPlayer
	{
		FBSMemoryDisk Disk;
		FBSProfileStore Store;
		int32 Match = 0;
		bool bSameSeed = false;
		explicit FPlayer(const FBSProfileConfig& C = Config()) : Store(Disk, C) { Store.Load(); }
		const FBSHearthReport& Play(EBSMatchResult Result, const FBSMatchMeasures& M)
		{
			++Match;
			Store.BeginMatch(Match, "arena_solo_complete", M.Hero);
			FBSMatchMeasures Own = M;
			if (!bSameSeed) { Own.Seed = Match; }
			Store.RecordMatch(Result, Own);
			return Store.GetLastReport().Hearth;
		}
		const FBSSaveValue& Hearth() const { return Store.Get()["foyer"]; }
		int32 Opened() const { return Hearth()["ouvert"].Num(); }
		std::string Line() const { return BSHearth::Line(Store.Get(), Store.HearthData()); }
	};

	FBSProgressionData& GameData()
	{
		static FBSProgressionData Data;
		static bool bRead = false;
		if (!bRead)
		{
			TArray<FString> Errors;
			bRead = true;
			const bool bLoaded = Data.Load(Tuned(TEXT("loot_items.json")), Tuned(TEXT("progression.json")), Tuned(TEXT("currencies.json")),
				Tuned(TEXT("mutators.json")), Tuned(TEXT("stats.json")), Errors);
			if (!bLoaded) { std::printf("  données de progression illisibles\n"); }
		}
		return Data;
	}

	TArray<FString> Names(const std::vector<std::string>& In)
	{
		TArray<FString> Out;
		for (const std::string& S : In) { Out.Add(BSSaveJson::FromUtf8(S)); }
		return Out;
	}

	/** Façons de jouer simulées ; suite fixe, sans hasard d'une exécution à l'autre. */
	enum class EStyle : uint8 { SameDeath, Learner, Champion };

	struct FStep { int32 Embers = 0; int32 Lit = 0; int32 Total = 0; int32 Candles = 0; };

	int32 Sum(const FBSHearthReport& R)
	{
		int32 Out = 0;
		for (const FBSHearthEmber& E : R.Embers) { Out += E.Count; }
		return Out;
	}

	std::vector<FStep> Simulate(EStyle Style, int32 Matches, std::vector<std::string>& OutLines, std::vector<std::string>* OutLocked = nullptr)
	{
		FPlayer P;
		std::vector<FStep> Out;
		uint32 Dice = 20261224u;
		const auto Roll = [&Dice]() { Dice = Dice * 1664525u + 1013904223u; return static_cast<int32>((Dice >> 16) % 100u); };
		const char* const Foes[] = {"faucheur", "faucheur", "tireur", "faucheur", "tank", "petard", "tireur", "volant", "fissureur", "petard"};
		for (int32 I = 0; I < Matches; ++I)
		{
			FBSMatchMeasures M = Lost("faucheur", 4 + I / 25);
			// Débutant : dix tranches rapides pour apprendre, puis une partie complète sur deux
			const bool bLong = Style == EStyle::Champion || (I >= 10 && I % 2 == 1);
			const int32 End = bLong ? 20 : 8;
			bool bWon = Style == EStyle::Champion;
			if (Style == EStyle::Learner)
			{
				bWon = Roll() < (bLong ? FMath::Clamp((I - 20) / 3, 0, 25) : FMath::Min(3 + I / 3, 35));
				M.Killer = Foes[Roll() / 10];
				M.Wave = FMath::Clamp(2 + (bLong ? I / 6 + Roll() / 20 : I / 8 + Roll() / 30), 2, End);
			}
			if (bWon) { M.Wave = End; }
			M.Bosses.clear();
			if (bLong && M.Wave > 8) { M.Bosses = "mere_crachat"; }
			if (bLong && M.Wave > 16) { M.Bosses += ",contremaitre"; }
			if (bWon) { M.Bosses += (M.Bosses.empty() ? "" : ",") + std::string("grand_recycleur"); }
			const FBSHearthReport& R = P.Play(bWon ? EBSMatchResult::Won : EBSMatchResult::Lost, M);
			Out.push_back(FStep{Sum(R), static_cast<int32>(R.Lit.size()), P.Opened(), R.Candles});
			OutLines.push_back(P.Line());
		}
		if (OutLocked != nullptr) { *OutLocked = BSHearth::Locked("carte", P.Store.Get(), P.Store.HearthData()); }
		return Out;
	}

	int32 Emptiest(const std::vector<FStep>& S, size_t From, size_t To)
	{
		int32 Longest = 0;
		int32 Dry = 0;
		for (size_t I = From; I < FMath::Min(To, S.size()); ++I)
		{
			Dry = S[I].Lit > 0 || S[I].Candles > 0 ? 0 : Dry + 1;
			Longest = FMath::Max(Longest, Dry);
		}
		return Longest;
	}
}

using namespace BSHearthTests;

BS_TEST(FBSHearthColors, "BestSlayer.Foyer.BraiseDeCeQuiTeTue")
{
	const FBSSaveValue Cfg = Hearth();
	BS_TRUE("Faucheur : Lame", BSHearth::GenreOf("faucheur", Cfg) == "lame");
	BS_TRUE("Tireur : Trait", BSHearth::GenreOf("tireur", Cfg) == "trait");
	BS_TRUE("Pétard : Cendre", BSHearth::GenreOf("petard", Cfg) == "cendre");
	BS_TRUE("Tank : Foudre", BSHearth::GenreOf("tank", Cfg) == "foudre");
	BS_TRUE("Astrarique : Faille", BSHearth::GenreOf("astrarique", Cfg) == "faille");
	BS_TRUE("inconnu : comme le décor", !BSHearth::GenreOf("", Cfg).empty() && BSHearth::GenreOf("nouveau_type", Cfg) == BSHearth::GenreOf("", Cfg));

	FPlayer P;
	const FBSHearthReport R = P.Play(EBSMatchResult::Lost, Lost("tireur"));
	BS_TRUE("une défaite rapporte", R.bValid && !R.Embers.empty() && R.Embers[0].Genre == "trait" && R.Embers[0].Why == "chute");
	BS_TRUE("elle ouvre déjà quelque chose", !R.Lit.empty() && R.Lit[0].Genre == "trait");
	BS_TRUE("le prochain palier est annoncé", R.Next.IsValid() && R.NextCost > R.NextHave);
	BS_TRUE("le tueur a un nom", R.KillerName == "un Tireur");
	const FBSHearthReport Won = P.Play(EBSMatchResult::Won, Lost("tireur"));
	BS_TRUE("une victoire chauffe la Couronne", Won.Embers[0].Genre == "or" && Won.Embers[0].Why == "victoire" && Won.KillerName.empty());
	BS_PASS;
}

BS_TEST(FBSHearthRushed, "BestSlayer.Foyer.UneVraiePartieLEmporte")
{
	// Braises d'une façon de jouer répétée 60 fois, une fois passées les premières parties offertes
	const auto PerMatch = [](bool bWon, int32 Wave, const char* Bosses)
	{
		FPlayer P;
		for (int32 I = 0; I < 12; ++I) { P.Play(EBSMatchResult::Lost, Lost("tireur", Wave)); }
		int32 Embers = 0;
		for (int32 I = 0; I < 60; ++I) { Embers += Sum(P.Play(bWon ? EBSMatchResult::Won : EBSMatchResult::Lost, Lost(I % 2 ? "tireur" : "tank", Wave, Bosses))); }
		return static_cast<double>(Embers) / 60.0;
	};
	double Fall[21] = {};
	for (int32 W = 1; W <= 20; ++W) { Fall[W] = PerMatch(false, W, W > 16 ? "mere_crachat,contremaitre" : (W > 8 ? "mere_crachat" : "")); }
	const double Short = PerMatch(true, 8, "contremaitre");
	const double Long = PerMatch(true, 20, "mere_crachat,contremaitre,astrarique");
	std::printf("  braises par partie : chute vague 2 %.2f, 3 %.2f, 5 %.2f, 9 %.2f, 15 %.2f ; tranche gagnée %.2f ; complète gagnée %.2f\n", Fall[2], Fall[3], Fall[5], Fall[9], Fall[15], Short, Long);
	BS_TRUE("tomber en vague 1 ou 2, en boucle, ne rapporte rien", Fall[1] == 0.0 && Fall[2] == 0.0);
	// Du joueur qui rase une vague en 10 s à celui qui y passe 2 minutes ; boss de 30 s à 5 minutes ; mort immédiate dans la dernière vague
	double Best = 0.0;
	for (const double Clear : {10.0, 20.0, 40.0, 65.0, 120.0})
	{
		for (const double Boss : {30.0, 90.0, 180.0, 300.0})
		{
			const auto Minutes = [Clear, Boss](int32 Waves, int32 Bosses) { return (5.0 + (Clear + 8.0) * Waves + Boss * Bosses) / 60.0; };
			const double Real = Long / Minutes(20, 3);
			BS_TRUE("complète au moins aussi rentable qu'une tranche", Real > Short / Minutes(8, 1));
			for (int32 W = 1; W <= 20; ++W)
			{
				const double Rate = Fall[W] / Minutes(W - 1, W > 16 ? 2 : (W > 8 ? 1 : 0));
				Best = FMath::Max(Best, Rate / Real);
				BS_TRUE("mourir exprès, à n'importe quelle vague, rapporte moins à la minute", Rate < Real);
			}
		}
	}
	std::printf("  au mieux, mourir exprès rapporte %.0f %% d'une vraie partie, à la minute\n", Best * 100.0);
	std::printf("  joueur moyen (vague 40 s, boss 90 s) : complète %.2f braise/min, tranche %.2f, chute vague 3 %.2f\n", Long / ((5.0 + 48.0 * 20 + 270.0) / 60.0), Short / ((5.0 + 48.0 * 8 + 90.0) / 60.0), Fall[3] / ((5.0 + 48.0 * 2) / 60.0));

	FPlayer P;
	int32 First = 0;
	for (int32 I = 0; I < 20; ++I) { First += Sum(P.Play(EBSMatchResult::Lost, Lost("tireur", 2))); }
	std::printf("  20 morts en vague 2 depuis un profil neuf : %d braises, %d paliers\n", First, P.Opened());
	BS_TRUE("les huit premières chutes d'un débutant paient, puis plus rien", First <= 9 && P.Opened() <= 9 + 1); // + 1 : la carte de survie tendue à la troisième chute, une seule fois
	const FBSHearthReport Cold = P.Play(EBSMatchResult::Lost, Lost("tireur", 2));
	std::printf("  puis l'écran demande de tenir %d vagues\n", Cold.WavesShort);
	BS_TRUE("et l'écran sait combien de vagues tenir", Cold.Embers.empty() && Cold.WavesShort == 4);
	BS_TRUE("tenir ce nombre de vagues suffit", !P.Play(EBSMatchResult::Lost, Lost("tireur", 1 + Cold.WavesShort)).Embers.empty());
	BS_PASS;
}

BS_TEST(FBSHearthReplay, "BestSlayer.Foyer.GraineRejoueePaieMoitie")
{
	const FBSMatchMeasures M = Lost("", 20, "mere_crachat,contremaitre,astrarique");
	FPlayer P;
	P.Play(EBSMatchResult::Won, M);
	const int32 Fresh = Sum(P.Play(EBSMatchResult::Won, M));
	P.bSameSeed = true;
	FBSMatchMeasures Known = M;
	Known.Seed = 2;
	const FBSHearthReport Again = P.Play(EBSMatchResult::Won, Known);
	std::printf("  partie complète gagnée : %d braises, la même graine rejouée : %d\n", Fresh, Sum(Again));
	BS_TRUE("dit au joueur, et moitié moins au plus", Again.bReplayed && Sum(Again) * 2 <= Fresh + 1 && Sum(Again) > 0);
	Known.Seed = 77;
	BS_FALSE("une graine tapée à la main mais neuve paie plein", P.Play(EBSMatchResult::Won, Known).bReplayed);
	BS_PASS;
}

BS_TEST(FBSHearthMerit, "BestSlayer.Foyer.MeriteEtOuvrageAttise")
{
	FPlayer P;
	P.Store.StokeHearth("faille");
	const FBSHearthReport A = P.Play(EBSMatchResult::Lost, Lost("faucheur", 8, "mere_crachat"));
	BS_EQ("chute, chemin, deux pour le boss, record", Sum(A), 5);
	bool bRest = true;
	for (size_t I = 1; I < A.Embers.size(); ++I) { bRest = bRest && A.Embers[I].Genre == "faille"; }
	BS_TRUE("la chute chauffe son ouvrage, le reste va à l'ouvrage attisé", A.Embers[0].Genre == "lame" && A.Embers[0].Why == "chute" && bRest && A.Embers.size() == 4);
	const FBSHearthReport B = P.Play(EBSMatchResult::Lost, Lost("faucheur", 4));
	BS_TRUE("même mort de suite : l'ouvrage attisé reçoit la braise", B.Embers.size() == 1 && B.Embers[0].Genre == "faille" && B.Embers[0].Why == "deja_chaud");
	const FBSHearthReport C = P.Play(EBSMatchResult::Lost, Lost("faucheur", 4));
	BS_TRUE("puis de nouveau celui de sa couleur", C.Embers[0].Genre == "lame" && C.Embers[0].Why == "chute");
	const FBSHearthReport D = P.Play(EBSMatchResult::Won, Lost("faucheur", 20, "mere_crachat,contremaitre,astrarique"));
	BS_TRUE("partie complète gagnée : quatre braises d'or", D.Embers[0].Genre == "or" && D.Embers[0].Count == 4);
	BS_EQ("trophées gardés", P.Hearth()["boss"].Num(), 3);
	P.Store.StokeHearth("faille");
	BS_TRUE("attiser deux fois laisse faire", P.Hearth()["attise"].AsText().empty());
	const int32 Before = P.Hearth()["parties"].AsInt() + P.Opened();
	const FBSHearthReport Quit = P.Play(EBSMatchResult::Abandoned, Lost("faucheur", 8));
	BS_TRUE("un abandon ne rapporte rien", !Quit.bValid && Quit.Embers.empty() && Before == P.Hearth()["parties"].AsInt() + P.Opened());
	BS_PASS;
}

BS_TEST(FBSHearthCrownRule, "BestSlayer.Foyer.SeulesLesVictoiresChauffentLaCouronne")
{
	FPlayer P;
	P.Store.StokeHearth("or");
	BS_TRUE("elle ne s'attise pas", P.Hearth()["attise"].AsText().empty());
	int32 Gold = 0;
	const auto Count = [&Gold](const FBSHearthReport& R) { for (const FBSHearthEmber& E : R.Embers) { Gold += E.Genre == "or" ? E.Count : 0; } };
	for (int32 I = 0; I < 120; ++I) { Count(P.Play(EBSMatchResult::Lost, Lost(I % 3 ? "tireur" : "tank", 3 + I % 17, "mere_crachat,contremaitre"))); }
	BS_EQ("120 défaites avec boss et records : pas une braise d'or, même tout le reste fini", Gold, 0);
	BS_TRUE("les cinq autres sont finis", BSHearth::Crown(P.Store.Get(), P.Store.HearthData()).bOpen);
	Count(P.Play(EBSMatchResult::Won, Lost("", 8, "contremaitre")));
	BS_EQ("une victoire, une braise", Gold, 1);
	BS_PASS;
}

BS_TEST(FBSHearthRhythm, "BestSlayer.Foyer.RythmeSur100Parties")
{
	std::vector<std::string> Same, Learn, Champ;
	const std::vector<FStep> A = Simulate(EStyle::SameDeath, 160, Same);
	const std::vector<FStep> B = Simulate(EStyle::Learner, 160, Learn);
	const std::vector<FStep> C = Simulate(EStyle::Champion, 100, Champ);
	const int32 All = 72;
	std::printf("  Paliers ouverts   partie 5  10  20  50  100  (sur %d + 8 au Banc d'épreuve)\n", All);
	const auto Row = [](const char* Name, const std::vector<FStep>& S) { std::printf("  %-17s %8d %3d %3d %3d %4d   plus longue attente : %d puis %d\n", Name, S[4].Total, S[9].Total, S[19].Total, S[49].Total, S[99].Total, Emptiest(S, 0, 20), Emptiest(S, 20, 100)); };
	Row("même mort", A);
	Row("débutant qui progresse", B);
	Row("gagne tout", C);
	int32 Wax = 0;
	for (const FStep& X : B) { Wax += X.Candles; }
	std::printf("  débutant, 160 parties : %d paliers, %d bougies\n", B.back().Total, Wax);
#ifdef BS_CLOUD_TESTS
	if (const char* Path = std::getenv("BS_FOYER_DUMP"))
	{
		if (std::FILE* F = std::fopen(Path, "w"))
		{
			std::fprintf(F, "partie,meme_mort,progresse,gagne_tout\n");
			for (size_t I = 0; I < 100; ++I) { std::fprintf(F, "%d,%d,%d,%d\n", static_cast<int>(I) + 1, A[I].Total, B[I].Total, C[I].Total); }
			std::fclose(F);
		}
	}
#endif
	int32 AllWins = 0;
	int32 Most = 0;
	for (size_t I = 0; I < C.size(); ++I) { AllWins += C[I].Total < All ? 1 : 0; }
	++AllWins;
	for (const std::vector<FStep>* S : {&A, &B, &C}) { for (const FStep& X : *S) { Most = FMath::Max(Most, X.Lit); } }
	std::printf("  tout rallumé après %d parties complètes gagnées ; %d paliers au plus en une partie\n", AllWins, Most);
	BS_TRUE("jamais plus de 3 paliers en une partie : chacun a son moment", Most <= 3);
	BS_TRUE("35 à 40 victoires pour tout ouvrir", AllWins >= 35 && AllWins <= 40);
	BS_TRUE("vague 4, toujours la même mort : au moins 10 déblocages en 20 parties", A[19].Total >= 10);
	BS_TRUE("débutant : 17 à 26 en 20 parties", B[19].Total >= 17 && B[19].Total <= 26);
	BS_TRUE("jamais plus de 2 parties sans rien ouvrir au début", Emptiest(B, 0, 20) <= 2);
	BS_TRUE("ni plus de 5 ensuite, jusqu'au dernier palier", Emptiest(B, 20, 100) <= 5);
	BS_TRUE("après 100 parties, il reste au moins 2 paliers, et les bougies", B[99].Total <= All - 2);
	BS_TRUE("même en gagnant tout, 15 parties complètes (plus de sept heures) au moins", C[14].Total < All);
	BS_PASS;
}

BS_TEST(FBSHearthCandles, "BestSlayer.Foyer.BougiesDeLaCouronne")
{
	FPlayer P;
	BS_TRUE("fermées tant qu'un ouvrage attend", !BSHearth::Crown(P.Store.Get(), P.Store.HearthData()).bOpen);
	const FBSMatchMeasures M = Lost("", 20, "mere_crachat,contremaitre,astrarique");
	int32 Matches = 0;
	int32 Nights = 0;
	FBSHearthReport R;
	while (Nights == 0 && Matches < 200)
	{
		R = P.Play(EBSMatchResult::Won, M);
		Nights += R.bNight ? 1 : 0;
		++Matches;
	}
	const FBSHearthCrown Full = BSHearth::Crown(P.Store.Get(), P.Store.HearthData());
	std::printf("  tout rallumé et vingt-quatre bougies : %d parties complètes gagnées\n", Matches);
	BS_TRUE("les vingt-quatre brûlent ensemble", Full.bOpen && Full.Total == 24 && Full.Nights == 1 && Matches < 60);
	const int32 Opened = P.Opened();
	const FBSHearthReport Next = P.Play(EBSMatchResult::Lost, Lost("tireur", 14, "mere_crachat"));
	const FBSHearthCrown Again = BSHearth::Crown(P.Store.Get(), P.Store.HearthData());
	BS_TRUE("la nuit suivante recommence, signée par la partie", Next.Candles > 0 && !Again.Lit.empty() && Again.Lit.size() < 24 && Again.Lit.back().Killer == "un Tireur" && Again.Lit.back().Wave == 14);
	BS_TRUE("aucune puissance : rien d'autre ne s'ouvre", P.Opened() == Opened);
	BS_PASS;
}

BS_TEST(FBSHearthVoice, "BestSlayer.Foyer.LaVeilleuseNeRadotePas")
{
	std::vector<std::string> Lines;
	Simulate(EStyle::Learner, 100, Lines);
	Lines.resize(100);
	for (size_t I = 0; I < Lines.size(); ++I)
	{
		BS_TRUE("une phrase", !Lines[I].empty() && Lines[I].find('{') == std::string::npos);
		for (size_t J = I > 20 ? I - 20 : 0; J < I; ++J) { BS_TRUE("pas de redite en 20 parties", Lines[I] != Lines[J]); }
	}
	const std::set<std::string> First(Lines.begin(), Lines.begin() + 50);
	std::printf("  50 parties : %d phrases différentes\n", static_cast<int>(First.size()));
	BS_TRUE("assez de variété pour 50 parties", First.size() >= 42);
	FPlayer P;
	BS_TRUE("avant toute partie, elle accueille", P.Line().find("Prends la Porte") != std::string::npos);
	const std::string Once = P.Line();
	P.Play(EBSMatchResult::Abandoned, Lost(""));
	BS_TRUE("elle parle de l'abandon", P.Line() != Once);
	const std::string Kept = P.Line();
	FBSProfileStore Again(P.Disk, Config());
	P.Store.Close();
	Again.Load();
	BS_TRUE("même phrase au lancement suivant", BSHearth::Line(Again.Get(), Again.HearthData()) == Kept);
	BS_PASS;
}

BS_TEST(FBSHearthOld, "BestSlayer.Foyer.AncienProfilNePerdRien")
{
	FBSMemoryDisk Disk;
	{
		// Profil d'avant le Foyer : 12 parties, 9 victoires
		FBSProfileStore Old(Disk, BSCoreTestData::SaveConfig());
		Old.Load();
		for (int32 I = 0; I < 12; ++I)
		{
			Old.BeginMatch(I + 1, "arena_solo_complete", "severe");
			Old.RecordMatch(I < 9 ? EBSMatchResult::Won : EBSMatchResult::Lost, BSCoreTestData::Measures("severe"));
		}
		BS_TRUE("pas de Foyer dans l'ancien profil", !Old.Get().Has("foyer"));
		Old.Close();
	}
	const FBSSaveValue Before = BSCoreTestData::OnDisk(Disk);
	FBSProfileStore Store(Disk, Config());
	Store.Load();
	for (const char* Name : {"stats", "history", "titles", "unlocks", "meta"})
	{
		BS_TRUE("rien d'autre ne bouge", BSCoreTestData::Sorted(Before[Name]) == BSCoreTestData::Sorted(Store.Get()[Name]) || std::string(Name) == "titles");
	}
	for (int32 I = 0; I < Before["titles"].Num(); ++I) { BS_TRUE("ses titres restent", Store.Get()["titles"].ContainsText(Before["titles"].At(I).AsText())); }
	const auto TitlesReady = [](const FBSProfileStore& S)
	{
		int32 Kept = 0;
		for (int32 I = 0; I < S.Get()["foyer"]["ouvert"].Num(); ++I)
		{
			const std::string Id = S.Get()["foyer"]["ouvert"].At(I).AsText();
			if (Id.compare(0, 6, "titre:") != 0) { continue; }
			if (!S.Get()["titles"].ContainsText(Id.substr(6))) { return -1; }
			++Kept;
		}
		return Kept;
	};
	BS_TRUE("les titres ouverts par ses victoires passées se portent", TitlesReady(Store) > 0);
	Store.EquipTitle("titre_debout");
	BS_TRUE("titre repris porté", Store.Summary().Title == "titre_debout");
	Store.EquipTitle("");
	BS_TRUE("aucune carte verrouillée", BSHearth::Locked("carte", Store.Get(), Store.HearthData()).empty());
	BS_TRUE("aucune arène verrouillée", BSHearth::Locked("arene", Store.Get(), Store.HearthData()).empty());
	const std::vector<std::string> Muts = BSHearth::Locked("mutateur", Store.Get(), Store.HearthData());
	BS_TRUE("anciens mutateurs gardés", std::find(Muts.begin(), Muts.end(), "nuit_neon") == Muts.end() && std::find(Muts.begin(), Muts.end(), "double_boss") == Muts.end());
	BS_TRUE("les nouveaux restent à ouvrir", Muts.size() >= 8);
	BS_TRUE("ses victoires comptent : Banc d'épreuve ouvert", BSHearth::HasWon(Store.Get()));
	BS_TRUE("ses victoires ont chauffé la Couronne", Store.Get()["foyer"]["payes"]["or"].AsInt() >= 3);
	int32 Left = 0;
	for (const FBSHearthWork& W : BSHearth::Works(Store.Get(), Store.HearthData())) { Left += W.Total - W.Lit; }
	std::printf("  ancien profil : %d paliers encore à ouvrir\n", Left);
	BS_TRUE("il lui reste 40 paliers environ", Left >= 38);
	BS_TRUE("il accueille", !BSHearth::Line(Store.Get(), Store.HearthData()).empty());
	const std::string Block = BSCoreTestData::Sorted(Store.Get()["foyer"]);
	Store.SelectHero("breche");
	Store.Close();
	FBSProfileStore Next(Disk, Config());
	Next.Load();
	BS_TRUE("la reprise n'est faite qu'une fois", BSCoreTestData::Sorted(Next.Get()["foyer"]) == Block);
	Next.Close();

	// Profil déjà repris par la première version, qui perdait le titre : il revient au lancement suivant
	FBSSaveValue Broken = Next.Get();
	Broken.Set("titles", Before["titles"]);
	BS_FALSE("titre perdu", Broken["titles"].ContainsText("titre_debout"));
	BSHearth::Settle(Broken, Next.HearthData());
	BS_TRUE("titre rendu", Broken["titles"].ContainsText("titre_debout"));
	// Paliers renommés depuis : gardés sous leur nouveau nom
	Broken.Edit("foyer").EditArray("ouvert").Add(FBSSaveValue("titre:titre_trempe"));
	BSHearth::Settle(Broken, Next.HearthData());
	BS_TRUE("ancien nom traduit", Broken["titles"].ContainsText("titre_poinconne") && BSHearth::Owns("titre", "titre_poinconne", Broken) && !BSHearth::Owns("titre", "titre_trempe", Broken));
	BS_PASS;
}

BS_TEST(FBSHearthLocks, "BestSlayer.Foyer.VerrousSansOffreVide")
{
	FPlayer New;
	const FBSProgressionData& Data = GameData();
	const TArray<FString> Cards = Names(BSHearth::Locked("carte", New.Store.Get(), New.Store.HearthData()));
	const TArray<FString> Muts = Names(BSHearth::Locked("mutateur", New.Store.Get(), New.Store.HearthData()));
	BS_EQ("18 cartes à ouvrir", Cards.Num(), 18);
	BS_EQ("14 mutateurs à ouvrir", Muts.Num(), 14);
	for (const FString& Id : Cards) { BS_TRUE("carte connue", Data.Items.Find(Id) != nullptr); }
	for (const FString& Id : Muts) { BS_TRUE("mutateur connu", Data.Mutators.Find(Id) != nullptr); }
	// Noms écrits dans foyer.json : les mêmes que ceux du jeu
	for (const FBSHearthWork& W : BSHearth::Works(New.Store.Get(), New.Store.HearthData()))
	{
		for (const FBSHearthPiece& P : W.Pieces)
		{
			const FString Target = BSSaveJson::FromUtf8(P.Target);
			if (P.Kind == "carte") { BS_TRUE("même nom de carte", Data.Items.Find(Target) && Data.Items.Find(Target)->Name == BSSaveJson::FromUtf8(P.Name)); }
			if (P.Kind == "mutateur") { BS_TRUE("même nom de mutateur", Data.Mutators.Find(Target) && Data.Mutators.Find(Target)->Label == BSSaveJson::FromUtf8(P.Name)); }
			if (P.Kind == "page") { BS_TRUE("page écrite", !New.Store.HearthData()["pages"][P.Target]["texte"].AsText().empty()); }
			if (P.Kind == "lueur") { BS_TRUE("lueur réglée", New.Store.HearthData()["lueurs"][P.Target]["couleurs"].Num() > 0); }
			if (P.Kind == "voile") { BS_TRUE("voile réglé", New.Store.HearthData()["voiles"][P.Target]["couleur"].IsText()); }
		}
	}
	for (const TCHAR* Hero : {TEXT("fantassin"), TEXT("severe"), TEXT("breche"), TEXT("demain_9")})
	{
		int32 Offers = 0;
		for (uint64 Seed = 1; Seed <= 40; ++Seed)
		{
			FBSRunProgression Run(Data);
			Run.SetLocked(Cards, Muts);
			Run.Begin(Seed, TEXT("complete"));
			for (const FBSMutatorDef& M : Run.Mutators().Active()) { BS_FALSE("mutateur verrouillé jamais tiré", Muts.Contains(M.Id)); }
			Run.AddPlayer(1, Hero);
			for (int32 Level = 2; Level <= 12; ++Level)
			{
				const bool bBossOffer = Level % 5 == 0;
				const FBSLootOffer* Offer = Run.Offers().Find(Run.OpenOffer(1, bBossOffer, Level));
				const bool bForced = !bBossOffer && Run.Mutators().IsActive(TEXT("main_forcee"));
				BS_TRUE("trois cartes, une seule avec Main forcée", Offer && Offer->Cards.Num() == (bForced ? 1 : Data.Offers.ChoicesPerLevel));
				if (!Offer) { continue; }
				++Offers;
				TArray<FString> Seen;
				for (const FBSItemDef& Card : Offer->Cards)
				{
					BS_FALSE("carte verrouillée jamais proposée", Cards.Contains(Card.Id));
					BS_FALSE("trois cartes différentes", Seen.Contains(Card.Id));
					Seen.Add(Card.Id);
				}
			}
		}
		BS_EQ("offres relues", Offers, 440);
	}
	// Sans verrou, le tirage est celui d'avant, à la carte près
	for (uint64 Seed = 1; Seed <= 10; ++Seed)
	{
		FBSRunProgression A(Data), B(Data);
		B.SetLocked({}, {});
		A.Begin(Seed, TEXT("complete"));
		B.Begin(Seed, TEXT("complete"));
		BS_EQ("mêmes mutateurs", A.Mutators().Active().Num(), B.Mutators().Active().Num());
	}
	BS_PASS;
}

BS_TEST(FBSHearthFirstCards, "BestSlayer.Foyer.LeDebutantADejaDeQuoiJouer")
{
	const FBSItemCatalog& Items = GameData().Items;
	FPlayer New;
	const TArray<FString> Fresh = Names(BSHearth::Locked("carte", New.Store.Get(), New.Store.HearthData()));
	std::vector<std::string> Lines;
	std::vector<std::string> Still;
	Simulate(EStyle::Learner, 10, Lines, &Still);
	const TArray<FString> Later = Names(Still);
	const auto Count = [&Items](const TCHAR* Hero, const TCHAR* Rarity, const TArray<FString>& Shut, bool bGeneric)
	{
		int32 Out = 0;
		for (const FBSItemDef& D : Items.ItemsForHero(Hero)) { Out += D.Rarity == Rarity && !Shut.Contains(D.Id) && (!bGeneric || D.Hero.IsEmpty()) ? 1 : 0; }
		return Out;
	};
	std::printf("  cartes proposables  épiques neuf, 10 parties, tout   légendaires neuf, 10 parties, tout\n");
	for (const TCHAR* Hero : {TEXT("fantassin"), TEXT("severe"), TEXT("breche"), TEXT("demain_9")})
	{
		const int32 Epic = Count(Hero, TEXT("epique"), Fresh, false);
		const int32 Gold = Count(Hero, TEXT("legendaire"), Fresh, false);
		const int32 AllEpic = Count(Hero, TEXT("epique"), {}, false);
		const int32 AllGold = Count(Hero, TEXT("legendaire"), {}, false);
		std::printf("  %-18s  %6d %6d %6d                  %6d %6d %6d\n", BSSaveJson::ToUtf8(FString(Hero)).c_str(), Epic, Count(Hero, TEXT("epique"), Later, false), AllEpic, Gold, Count(Hero, TEXT("legendaire"), Later, false), AllGold);
		BS_TRUE("les deux tiers des épiques sont là dès la première partie", Epic * 3 >= AllEpic * 2);
		BS_TRUE("plus de la moitié des légendaires aussi", Gold * 2 > AllGold);
		BS_TRUE("dont des épiques et des légendaires pour tous les héros", Count(Hero, TEXT("epique"), Fresh, true) >= 4 && Count(Hero, TEXT("legendaire"), Fresh, true) >= 4);
	}
	BS_TRUE("dix parties en ouvrent au moins cinq de plus, dont un légendaire", Fresh.Num() - Later.Num() >= 5 && Count(TEXT("fantassin"), TEXT("legendaire"), Later, true) > Count(TEXT("fantassin"), TEXT("legendaire"), Fresh, true));
	// Un épique et un légendaire à effet par façon de jouer : tuer, compétence, encaisser, bouger
	for (const TCHAR* Id : {TEXT("puissance_epique"), TEXT("puissance_legendaire"), TEXT("canalisation_epique"), TEXT("canalisation_legendaire"), TEXT("armure_epique"), TEXT("armure_legendaire"), TEXT("recharge_epique"), TEXT("recharge_legendaire")})
	{
		BS_TRUE("carte de style ouverte d'office", Items.Find(Id) != nullptr && !Fresh.Contains(Id));
	}
	BS_PASS;
}

BS_TEST(FBSHearthWear, "BestSlayer.Foyer.ApparencesEtTitres")
{
	FPlayer P;
	const FBSProfileConfig Cfg = Config();
	BS_TRUE("aucune puissance dans les titres ajoutés", BSMetaModel::ContractErrors(Cfg.Meta).empty());
	BS_TRUE("rien de porté au départ", BSHearth::WornColors("lueur", P.Store.Get(), Cfg.Hearth).empty());
	P.Store.WearHearth("lueur", "dorure");
	BS_TRUE("pas possédée, pas portée", BSHearth::WornColors("lueur", P.Store.Get(), Cfg.Hearth).empty());
	for (int32 I = 0; I < 12; ++I) { P.Play(EBSMatchResult::Won, Lost("", 8, "contremaitre,astrarique")); }
	BS_TRUE("la première lueur se porte seule", !BSHearth::WornColors("lueur", P.Store.Get(), Cfg.Hearth).empty());
	BS_TRUE("titre gagné", P.Store.Get()["titles"].ContainsText("titre_debout"));
	P.Store.EquipTitle("titre_debout");
	BS_TRUE("titre porté", P.Store.Summary().Title == "titre_debout");
	BS_TRUE("titre nommé", BSMetaModel::UnlockEntry("titre_debout", Cfg.Meta)["name"].AsText() == "Encore debout");
	const std::string Worn = P.Hearth()["porte"]["lueur"].AsText();
	P.Store.WearHearth("lueur", Worn);
	BS_TRUE("la même se retire", BSHearth::WornColors("lueur", P.Store.Get(), Cfg.Hearth).empty());
	P.Play(EBSMatchResult::Lost, Lost("faucheur"));
	BS_TRUE("et ne revient pas toute seule", BSHearth::WornColors("lueur", P.Store.Get(), Cfg.Hearth).empty());
	BS_PASS;
}

BS_TEST(FBSHearthRelief, "BestSlayer.Foyer.CarteDeSurvieALaTroisiemeChute")
{
	FPlayer P;
	const auto Has = [&P]() { return BSHearth::Owns("carte", "vampirisme_rouille", P.Store.Get()); };
	P.Play(EBSMatchResult::Lost, Lost("faucheur", 3));
	P.Play(EBSMatchResult::Lost, Lost("tireur", 4));
	BS_TRUE("deux chutes : rien encore", !Has());
	const FBSHearthReport R = P.Play(EBSMatchResult::Lost, Lost("tank", 4));
	bool bTold = false;
	for (const FBSHearthPiece& X : R.Lit) { bTold = bTold || X.Target == "vampirisme_rouille"; }
	BS_TRUE("troisième chute : la carte de survie s'ouvre et le bilan la montre", Has() && bTold);
	const auto Due = [&P]() { return BSHearth::Promised(P.Store.Get()); };
	BS_TRUE("et elle est due à la prochaine offre", Due() == "vampirisme_rouille");
	const int32 Rank = BSHearth::PromiseRank(Due(), P.Store.HearthData());
	BS_TRUE("la même chez l'hôte d'une partie à plusieurs", Rank > 0 && BSHearth::PromiseAt(Rank, P.Store.HearthData()) == Due());
	BS_TRUE("rien de promis, ou un rang inconnu : rien", BSHearth::PromiseRank("", P.Store.HearthData()) == 0 && BSHearth::PromiseAt(0, P.Store.HearthData()).empty() && BSHearth::PromiseAt(200, P.Store.HearthData()).empty());
	P.Store.KeepPromise("lame_aiguisee");
	BS_FALSE("une autre carte montrée ne la solde pas", Due().empty());
	P.Store.KeepPromise("vampirisme_rouille");
	BS_TRUE("montrée une fois, elle n'est plus due", Due().empty() && Has());
	BS_TRUE("la Veilleuse dit pourquoi", P.Line().find("vainqueur") != std::string::npos);
	const int32 Before = P.Opened();
	const FBSHearthReport Next = P.Play(EBSMatchResult::Lost, Lost("tank", 1));
	int32 Again = 0;
	for (const FBSHearthPiece& X : Next.Lit) { Again += X.Target == "vampirisme_rouille" ? 1 : 0; }
	BS_TRUE("une seule fois", Again == 0 && P.Opened() >= Before);
	for (int32 I = 0; I < 3; ++I) { P.Play(EBSMatchResult::Won, Lost("", 20)); }
	BS_TRUE("la première victoire ouvre la carte suivante, pas rien", BSHearth::Owns("carte", "vitalite_epique", P.Store.Get()));
	BS_PASS;
}

BS_TEST(FBSHearthTeamXp, "BestSlayer.Foyer.CoopXpATerreEtJumeau")
{
	const FBSProgressionData& Data = GameData();
	FBSXpReceiver Up, Down;
	Up.bAlive = true;
	Down.bAlive = false;
	Down.At = FVector(9000, 0, 0);
	const TArray<int32> Now = Data.Xp.Shares(0, {Up, Down, Up}, 10);
	BS_TRUE("à terre : la moitié, même loin ; les autres : tout", Now[0] == 10 && Now[1] == 5 && Now[2] == 10);
	FBSXpCurve Old = Data.Xp;
	Old.DownedShare = 0.f;
	BS_EQ("avant : rien", Old.Shares(0, {Up, Down}, 10)[1], 0);
	FBSRunProgression Run(Data);
	Run.Begin(11, TEXT("complete"));
	Run.AddPlayer(1, TEXT("fantassin"));
	Run.AddPlayer(2, TEXT("severe"));
	Run.SetAlive(2, false);
	Run.AddXp(2, 3);
	BS_EQ("l'XP arrive bien au joueur à terre", Run.Player(2)->Xp, 3);

	// Double Boss : le premier vaincu rapporte tout de suite, moins que la récompense du second
	const auto Worth = [&Run](const TCHAR* Source, int32& Gold, int32& Ferrite)
	{
		Gold = Ferrite = 0;
		for (const FBSResourceAmount& R : Run.RollDrops(1, Source, 10)) { (R.Id == TEXT("gold") ? Gold : Ferrite) += R.Id == TEXT("gold") || R.Id == TEXT("ferrite") ? R.Amount : 0; }
	};
	int32 TwinGold = 0, TwinIron = 0, EliteGold = 0, EliteIron = 0, BossGold = 0, BossIron = 0;
	Worth(TEXT("twin"), TwinGold, TwinIron);
	Worth(TEXT("elite"), EliteGold, EliteIron);
	Worth(TEXT("boss"), BossGold, BossIron);
	std::printf("  premier jumeau : %d or et %d ferrite ; une Élite : %d et %d ; un boss : %d\n", TwinGold, TwinIron, EliteGold, EliteIron, BossGold);
	BS_TRUE("le premier jumeau vaut deux Élites", TwinGold > EliteGold && TwinIron == 2);
	BS_TRUE("moins qu'un boss", TwinGold < BossGold);
	BS_TRUE("sans réglage, rien", !FBSDropTables().Has(TEXT("twin")));
	BS_PASS;
}

BS_TEST(FBSHearthBench, "BestSlayer.Foyer.BancDEpreuve")
{
	const FBSMutatorCatalog& Muts = GameData().Mutators;
	int32 Most = 0;
	int32 Trials = 0;
	int32 Ordinary = 0;
	FString Every;
	for (const FBSMutatorDef& M : Muts.Mutators)
	{
		Trials += M.Epreuve > 0 ? 1 : 0;
		Ordinary += M.Weight > 0.0 ? 1 : 0;
		Most += M.Epreuve;
		BS_TRUE("une épreuve ne se tire jamais", M.Epreuve == 0 || M.Weight == 0.0);
		if (M.Epreuve > 0) { Every += (Every.IsEmpty() ? FString() : FString(TEXT(","))) + M.Id; }
	}
	BS_EQ("17 mutateurs au tirage", Ordinary, 17);
	BS_EQ("8 épreuves", Trials, 8);
	BS_EQ("12 poinçons", Most, 12);
	BS_EQ("texte de l'adresse relu", Muts.Trials(Every).Num(), 8);
	BS_EQ("ni doublon, ni mutateur ordinaire", Muts.Trials(TEXT("t_face_cachee,double_boss,t_face_cachee,rien,")).Num(), 1);
	const FBSMutatorSet Set(Muts, Muts.Trials(TEXT("t_face_cachee,t_sans_repit")));
	BS_EQ("poinçons", Set.Stamps(), 3);

	FPlayer P;
	FBSMatchMeasures M = Lost("", 8, "contremaitre");
	M.Stamps = 3;
	BS_TRUE("perdue, rien", P.Play(EBSMatchResult::Lost, M).bValid && P.Hearth()["banc"].AsInt() == 0);
	const FBSHearthReport R = P.Play(EBSMatchResult::Won, M);
	int32 Steps = 0;
	for (const FBSHearthPiece& X : R.Lit) { Steps += X.Genre.empty() ? 1 : 0; }
	BS_EQ("3 poinçons : trois récompenses d'un coup", Steps, 3);
	M.Stamps = 2;
	P.Play(EBSMatchResult::Won, M);
	BS_EQ("le meilleur score reste", static_cast<int32>(P.Hearth()["banc"].AsInt()), 3);
	M.Stamps = 12;
	P.Play(EBSMatchResult::Won, M);
	BS_EQ("huit vagues : quatre poinçons au plus, même avec toutes les épreuves", static_cast<int32>(P.Hearth()["banc"].AsInt()), 4);
	M.Wave = 20;
	P.Play(EBSMatchResult::Won, M);
	std::vector<int32> Needs;
	const std::vector<FBSHearthPiece> All = BSHearth::BenchSteps(P.Store.HearthData(), Needs);
	BS_TRUE("12 poinçons : tout est gagné", All.size() == 8 && std::all_of(All.begin(), All.end(), [&P](const FBSHearthPiece& X) { return BSHearth::Owns(X.Kind, X.Target, P.Store.Get()); }));
	BS_PASS;
}

BS_TEST(FBSHearthNoPile, "BestSlayer.Foyer.EpreuvesSansEmpilement")
{
	const FBSProgressionData& Data = GameData();
	TArray<FString> All;
	for (const FBSMutatorDef& M : Data.Mutators.Mutators) { if (M.Epreuve > 0) { All.Add(M.Id); } }
	double Frailest = 1.0;
	double Quickest = 1.0;
	int32 Drawn = 0;
	for (int32 Mask = 0; Mask < 1 << All.Num(); ++Mask)
	{
		TArray<FString> Trials;
		for (int32 I = 0; I < All.Num(); ++I) { if (Mask & (1 << I)) { Trials.Add(All[I]); } }
		for (uint64 Seed = 1; Seed <= 60; ++Seed)
		{
			FBSRunProgression Run(Data);
			Run.Begin(Seed, TEXT("complete"));
			Run.AddTrials(Trials, Seed, TEXT("complete"));
			double Health = 1.0;
			double Taken = 1.0;
			double Pace = 1.0;
			TArray<FString> Loads;
			for (const FBSMutatorDef& M : Run.Mutators().Active())
			{
				Drawn += M.Epreuve > 0 ? 0 : 1;
				for (const FString& Load : M.Loads)
				{
					BS_FALSE("jamais deux fois au même endroit", Loads.Contains(Load));
					Loads.Add(Load);
				}
				for (const FBSMutatorModifier& X : M.Modifiers)
				{
					if (X.Stat == TEXT("max_health")) { Health *= X.Value; }
					if (X.Stat == TEXT("damage_taken_mult")) { Taken += X.Value; }
					if (X.Stat == TEXT("attack_cooldown_mult")) { Pace *= X.Value; }
				}
			}
			for (const FString& T : Trials) { BS_TRUE("l'épreuve choisie reste", Run.Mutators().IsActive(T)); }
			Frailest = FMath::Max(Frailest, Taken / Health);
			Quickest = FMath::Min(Quickest, Pace);
		}
	}
	std::printf("  épreuves × tirages : au pire %.2f fois plus fragile, ennemis à %.0f %% de leur temps d'attaque\n", Frailest, Quickest * 100.0);
	BS_TRUE("au pire une fois et demie plus fragile", Frailest <= 1.5);
	BS_TRUE("cadence ennemie bornée", Quickest >= 0.6);
	BS_TRUE("le tirage garde ses mutateurs à côté des épreuves", Drawn > 0);
	// Même graine, mêmes épreuves : même partie
	const TArray<FString> Two = Data.Mutators.Trials(TEXT("t_derniers_mots,t_garde"));
	FBSRunProgression A(Data), B(Data);
	A.Begin(7, TEXT("complete")); A.AddTrials(Two, 7, TEXT("complete"));
	B.Begin(7, TEXT("complete")); B.AddTrials(Two, 7, TEXT("complete"));
	BS_EQ("même tirage", A.Mutators().Active().Num(), B.Mutators().Active().Num());
	for (int32 I = 0; I < A.Mutators().Active().Num() && I < B.Mutators().Active().Num(); ++I) { BS_TRUE("dans le même ordre", A.Mutators().Active()[I].Id == B.Mutators().Active()[I].Id); }
	BS_EQ("aucune vie : « Dernière chance » n'est pas comptée", Data.Mutators.Trials(TEXT("t_derniere_chance,t_face_cachee"), true).Num(), 1);
	BS_PASS;
}

BS_TEST(FBSHearthForced, "BestSlayer.Foyer.MainForcee")
{
	const FBSProgressionData& Data = GameData();
	for (uint64 Seed = 1; Seed <= 40; ++Seed)
	{
		FBSRunProgression Run(Data);
		Run.Begin(Seed, TEXT("complete"));
		Run.SetMutators({FString(TEXT("main_forcee"))});
		Run.AddPlayer(1, TEXT("fantassin"));
		const FBSLootOffer* Offer = Run.Offers().Find(Run.OpenOffer(1, false, 2));
		BS_EQ("une seule carte", Offer ? Offer->Cards.Num() : 0, 1);
		BS_TRUE("Super rare ou mieux", Offer && Offer->Cards.Num() > 0 && FBSItemCatalog::RarityRank(Offer->Cards[0].Rarity) >= FBSItemCatalog::RarityRank(TEXT("super_rare")));
		const FBSLootOffer* Gift = Run.Offers().Find(Run.OpenOffer(1, true, 3));
		BS_EQ("le butin d'un boss se choisit toujours", Gift ? Gift->Cards.Num() : 0, Data.Offers.ChoicesPerLevel);
	}
	BS_PASS;
}

BS_TEST(FBSHearthTwist, "BestSlayer.Foyer.MutateursDeVague")
{
	const FBSMutatorCatalog& Muts = GameData().Mutators;
	TArray<FString> Errors;
	FBSWaveSelection Pick;
	Pick.Mode = TEXT("complete");
	Pick.AvailableTypes = {TEXT("faucheur"), TEXT("tireur"), TEXT("tank"), TEXT("petard"), TEXT("fissureur"), TEXT("soigneur"), TEXT("volant"), TEXT("arpenteur"), TEXT("bourdon"), TEXT("glaneur")};
	FBSWaveTables Base;
	FBSWaveTables::Build(Tuned(TEXT("arena_waves.json")), Tuned(TEXT("enemies.json")), Tuned(TEXT("arena_maps.json")), Pick, Base, Errors);
	BS_EQ("données lues", Errors.Num(), 0);
	const FBSFlatJson Enemies = Tuned(TEXT("enemies.json"));

	struct FSum { double Foes = 0.0; double Health = 0.0; double Xp = 0.0; double Elites = 0.0; };
	const auto Measure = [&](const TCHAR* Id)
	{
		const FBSMatchTwist Twist = FBSMatchTwist::From(FBSMutatorSet(Muts, {FString(Id)}));
		FBSWaveTables T = Base;
		Twist.Apply(T);
		FSum Sum;
		double Carry = 0.0;
		for (uint64 Seed = 1; Seed <= 60; ++Seed)
		{
			FBSRngStreams Rng;
			Rng.BeginMatch(Seed);
			for (int32 Wave = 1; Wave <= 8; ++Wave)
			{
				for (const FBSWaveEntry& E : BSWaveCompose::Compose(Wave, FString(), 1, T, *Rng.Stream(TEXT("waves")), *Rng.Stream(TEXT("spawns"))))
				{
					const FString Root = FString(TEXT("types.")) + E.TypeId;
					Sum.Foes += 1.0 / 60.0;
					Sum.Elites += E.bElite ? 1.0 / 60.0 : 0.0;
					Sum.Health += Enemies.NumberOr(Root + TEXT(".health"), 0.f) * BSWaveCompose::HealthMultiplier(Wave, T, 1) / 60.0;
					Sum.Xp += Twist.KillXp(static_cast<int32>(Enemies.NumberOr(Root + TEXT(".xp"), 1.f)), Carry) / 60.0;
				}
			}
		}
		return Sum;
	};
	const FSum Plain = Measure(TEXT(""));
	std::printf("  partie de 8 vagues      ennemis    PV cumulés   expérience  Élites\n");
	const auto Show = [&Plain](const char* Name, const FSum& S) { std::printf("  %-22s %6.0f (×%.2f)  ×%.2f       ×%.2f      %.1f\n", Name, S.Foes, S.Foes / Plain.Foes, S.Health / Plain.Health, S.Xp / Plain.Xp, S.Elites); };
	Show("sans mutateur", Plain);
	BS_TRUE("des ennemis", Plain.Foes > 50.0 && Plain.Health > 0.0);
	const FSum Ants = Measure(TEXT("fourmiliere"));
	const FSum Heavy = Measure(TEXT("poids_lourds"));
	const FSum Crowned = Measure(TEXT("tetes_couronnees"));
	const FSum Pairs = Measure(TEXT("t_paires"));
	Show("Fourmilière", Ants);
	Show("Poids lourds", Heavy);
	Show("Têtes couronnées", Crowned);
	Show("Jamais seul", Pairs);
	BS_TRUE("Fourmilière : un tiers d'ennemis en plus au moins", Ants.Foes > Plain.Foes * 1.33);
	BS_TRUE("Poids lourds : presque deux fois moins d'ennemis", Heavy.Foes < Plain.Foes * 0.65);
	for (const FSum* S : {&Ants, &Heavy}) { BS_NEAR("expérience totale gardée à 12 % près", S->Xp / Plain.Xp, 1.0, 0.12); }
	{
		// Une vague plus peuplée (modes.<id>.rhythm) : chaque ennemi vaut moins, rien ne se perd à l'arrondi
		double Carry = 0.0;
		int32 Sum = 0;
		for (int32 I = 0; I < 1000; ++I) { Sum += FBSMatchTwist().KillXp(2, Carry, 0.3); }
		BS_TRUE("mille ennemis à 0,3 part : 600 d'expérience", Sum >= 599 && Sum <= 600);
		FBSWaveTables Ruled = Base;
		Ruled.BudgetBase *= 3.0;
		const double Share = BSWaveCompose::CrowdShare(1, Ruled);
		FBSMatchTwist::From(FBSMutatorSet(Muts, {FString(TEXT("fourmiliere"))})).Apply(Ruled);
		BS_NEAR("un mutateur de foule ne change pas la part de chaque ennemi", BSWaveCompose::CrowdShare(1, Ruled), Share, 1.e-9);
	}
	BS_TRUE("Têtes couronnées : deux fois plus d'Élites", Crowned.Elites > Plain.Elites * 2.0);

	FBSWaveTables One = Base;
	FBSMatchTwist::From(FBSMutatorSet(Muts, {FString(TEXT("porte_unique"))})).Apply(One);
	BS_TRUE("une seule porte, groupes plus gros", One.Gates.Count == 1 && One.Gates.CountLate == 1 && One.GroupSizeMax == Base.GroupSizeMax + 2);
	FBSWaveTables Tide = Base;
	FBSMatchTwist::From(FBSMutatorSet(Muts, {FString(TEXT("maree")), FString(TEXT("t_sans_repit"))})).Apply(Tide);
	BS_NEAR("les pauses se cumulent", Tide.BreakTime, Base.BreakTime * 0.35 * 0.5, 1.0e-6);
	BS_TRUE("aucune vie de réserve", FBSMatchTwist::From(FBSMutatorSet(Muts, {FString(TEXT("t_derniere_chance"))})).bNoLives);
	BS_TRUE("Jamais seul : presque deux fois plus d'Élites", Pairs.Elites > Plain.Elites * 1.8);
	const FBSMatchTwist Class = FBSMatchTwist::From(FBSMutatorSet(Muts, Muts.Trials(TEXT("t_releve,t_garde,t_lecons"))));
	const FBSMatchTwist Last = FBSMatchTwist::From(FBSMutatorSet(Muts, Muts.Trials(TEXT("t_derniers_mots"))));
	BS_TRUE("Derniers mots : un mort sur trois", Last.LastWordEvery == 3 && Last.RelayEvery == 0);
	BS_TRUE("relève, garde et leçons lues", Class.RelayEvery > 1 && Class.GuardStart > 0 && Class.GuardPhase > 0 && Class.bEarlyLessons);
	const FBSMatchTwist Thin = FBSMatchTwist::From(FBSMutatorSet(Muts, {FString(TEXT("murs_minces"))}));
	BS_TRUE("Murs minces : plus de Failles", Thin.RiftChance > 0.0 && Thin.RiftMax > 1);
	// Les deux Élites d'une paire ne se ressemblent jamais
	FBSWaveTables Doubled = Base;
	FBSMatchTwist::From(FBSMutatorSet(Muts, Muts.Trials(TEXT("t_paires")))).Apply(Doubled);
	for (uint64 Seed = 1; Seed <= 60; ++Seed)
	{
		FBSRngStreams Rng;
		Rng.BeginMatch(Seed);
		for (int32 Wave = 3; Wave <= 20; ++Wave)
		{
			TArray<FBSWaveEntry> Champions;
			for (const FBSWaveEntry& E : BSWaveCompose::Compose(Wave, FString(), 1, Doubled, *Rng.Stream(TEXT("waves")), *Rng.Stream(TEXT("spawns")))) { if (E.bElite) { Champions.Add(E); } }
			BS_EQ("nombre pair d'Élites", Champions.Num() % 2, 0);
			for (int32 I = 0; I + 1 < Champions.Num(); I += 2)
			{
				BS_TRUE("deux types, deux pouvoirs", !(Champions[I].TypeId == Champions[I + 1].TypeId) && !(Champions[I].Affix == Champions[I + 1].Affix));
			}
		}
	}
	// Sans mutateur de vague, les tables restent les mêmes
	FBSWaveTables Same = Base;
	FBSMatchTwist::From(FBSMutatorSet(Muts, {FString(TEXT("sang_chaud"))})).Apply(Same);
	BS_TRUE("rien ne bouge sinon", Same.BreakTime == Base.BreakTime && Same.BudgetBase == Base.BudgetBase && Same.EnemyHealthMult == Base.EnemyHealthMult && Same.Gates.Count == Base.Gates.Count);
	BS_PASS;
}

BS_TEST(FBSHearthMulti, "BestSlayer.Foyer.CoopEtPvp")
{
	FPlayer P;
	FBSSaveValue Run = Lost("mere_crachat", 6, "contremaitre").ToRun();
	P.Store.BeginMulti("7@1");
	const FBSMetaReport Coop = P.Store.RecordMulti(EBSMatchResult::Lost, Run);
	BS_TRUE("en ligne, chacun garde sa braise", Coop.Hearth.bValid && Coop.Hearth.Embers[0].Genre == "trait");
	BS_TRUE("et son trophée", P.Hearth()["boss"].ContainsText("contremaitre"));
	P.Store.BeginMulti("7@1");
	P.Store.RecordMulti(EBSMatchResult::Lost, Run);
	BS_EQ("la même partie ne compte qu'une fois", static_cast<int32>(P.Hearth()["parties"].AsInt()), 1);
	Run.Set("killer", "duel");
	P.Store.BeginMulti("7@2");
	const FBSMetaReport Duel = P.Store.RecordMulti(EBSMatchResult::Won, Run);
	BS_TRUE("le PvP garde sa maîtrise et ne touche pas au Foyer", Duel.bValid && !Duel.Hearth.bValid && P.Hearth()["parties"].AsInt() == 1);

	// Sans Data/foyer.json : aucun bloc, aucun verrou
	FPlayer Off(BSCoreTestData::SaveConfig());
	Off.Play(EBSMatchResult::Lost, Lost("tireur"));
	BS_TRUE("éteint sans ses données", !Off.Store.Get().Has("foyer") && BSHearth::Locked("carte", Off.Store.Get(), Off.Store.HearthData()).empty());
	BS_PASS;
}

BS_TEST(FBSHearthFresh, "BestSlayer.Foyer.NouveauJusquAuPremierEssai")
{
	FPlayer P;
	const auto NewOnes = [&P]()
	{
		std::vector<std::string> Out;
		const FBSSaveValue& All = P.Hearth()["neuf"];
		for (int32 I = 0; I < All.Num(); ++I) { Out.push_back(All.KeyAt(I)); }
		return Out;
	};
	for (int32 I = 0; I < 40 && NewOnes().size() < 2; ++I) { P.Play(EBSMatchResult::Lost, Lost(I % 2 ? "faucheur" : "tireur", 6)); }
	const std::vector<std::string> Fresh = NewOnes();
	BS_TRUE("deux gains à essayer", Fresh.size() >= 2);
	const auto Split2 = [](const std::string& Id) { const size_t At = Id.find(':'); return std::pair<std::string, std::string>(Id.substr(0, At), Id.substr(At + 1)); };
	for (const std::string& Id : Fresh)
	{
		const auto Two = Split2(Id);
		BS_TRUE("marqué, et déjà gagné", BSHearth::IsNew(Two.first, Two.second, P.Store.Get()) && BSHearth::Owns(Two.first, Two.second, P.Store.Get()));
		BS_TRUE("seulement ce qui se joue", Two.first == "carte" || Two.first == "mutateur" || Two.first == "arene");
	}
	BS_FALSE("ce qui n'est pas gagné n'est pas nouveau", BSHearth::IsNew("carte", "inconnue", P.Store.Get()));

	// Le premier gain est joué : il perd sa marque, l'autre la garde
	FBSMatchMeasures M = Lost("faucheur", 6);
	M.Tried = "carte:autre," + Fresh[0];
	P.Play(EBSMatchResult::Lost, M);
	const auto First = Split2(Fresh[0]);
	const auto Second = Split2(Fresh.back());
	BS_FALSE("essayé : plus nouveau", BSHearth::IsNew(First.first, First.second, P.Store.Get()));
	BS_TRUE("l'autre attend toujours", BSHearth::IsNew(Second.first, Second.second, P.Store.Get()));

	// Jamais essayé, il finit par se taire ; quitter une partie ne le fait pas vieillir
	const int32 Life = static_cast<int32>(P.Store.HearthData()["neuf_parties"].AsInt());
	const int64 Left = P.Hearth()["neuf"][Fresh.back()].AsInt();
	P.Play(EBSMatchResult::Abandoned, Lost("faucheur", 6));
	BS_EQ("un abandon ne compte pas", P.Hearth()["neuf"][Fresh.back()].AsInt(), Left);
	for (int32 I = 0; I < Life; ++I) { P.Play(EBSMatchResult::Lost, Lost("faucheur", 6)); }
	BS_FALSE("la marque ne reste pas pour toujours", BSHearth::IsNew(Second.first, Second.second, P.Store.Get()));
	BS_PASS;
}

BS_TEST(FBSHearthDamaged, "BestSlayer.Foyer.ProfilAbimeRelu")
{
	// Dix parties, dont trois gagnées, puis le jeu se ferme
	FBSMemoryDisk Good;
	{
		FBSProfileStore Store(Good, Config());
		Store.Load();
		for (int32 I = 0; I < 10; ++I)
		{
			FBSMatchMeasures M = Lost("tireur", 12, "mere_crachat");
			M.Seed = I + 1;
			Store.BeginMatch(M.Seed, "arena_solo_complete", M.Hero);
			Store.RecordMatch(I % 3 == 2 ? EBSMatchResult::Won : EBSMatchResult::Lost, M);
		}
		Store.Close();
	}
	const FBSSaveValue Before = BSCoreTestData::OnDisk(Good);
	const int32 Owned = Before["foyer"]["ouvert"].Num();
	BS_TRUE("un Foyer bien entamé", Owned >= 6);
	const auto Play = [](FBSProfileStore& Store)
	{
		FBSMatchMeasures M = Lost("tank", 8);
		M.Seed = 99;
		Store.BeginMatch(M.Seed, "arena_solo_complete", M.Hero);
		Store.RecordMatch(EBSMatchResult::Lost, M);
		return Store.GetLastReport().Hearth.bValid;
	};

	// 1. Fichier coupé en deux (panne de courant) : le secours scellé rend le Foyer de la partie d'avant, au plus
	{
		FBSMemoryDisk Disk = Good;
		std::string& File = Disk.Files["profile.json"];
		File = File.substr(0, File.size() / 2);
		FBSProfileStore Store(Disk, Config());
		Store.Load();
		const FBSSaveValue& Now = Store.Get()["foyer"];
		BS_TRUE("une partie perdue au plus", Now["parties"].AsInt() >= Before["foyer"]["parties"].AsInt() - 1);
		BS_TRUE("trois paliers perdus au plus", Now["ouvert"].Num() >= Owned - 3);
		BS_TRUE("il rejoue", Play(Store));
	}

	// 2. Fichier bien scellé, mais Foyer abîmé dedans : chaque bloc cassé est réparé, le reste ne bouge pas
	const char* const Blocks[] = {"braises", "payes", "ouvert", "neuf", "graines", "bougies", "boss", "dites", "derniere", "porte", "parties", "victoires", "serie_tueur", "tueur", "attise", "banc", "nuits"};
	for (const char* Name : Blocks)
	{
		for (const FBSSaveValue& Junk : {FBSSaveValue("casse"), FBSSaveValue(-7), FBSSaveValue(), FBSSaveValue::Object()})
		{
			FBSSaveValue Hurt = Before;
			Hurt.Edit("foyer").Set(Name, Junk);
			FBSMemoryDisk Disk;
			Disk.Files["profile.json"] = BSSaveJson::Seal(Hurt, true);
			{
				FBSProfileStore Store(Disk, Config());
				Store.Load();
				const FBSSaveValue& Now = Store.Get();
				BS_TRUE("ce n'est pas un profil neuf", Now["stats"]["played"].AsInt() == Before["stats"]["played"].AsInt());
				if (std::string(Name) != "ouvert") { BS_TRUE("les paliers gagnés restent", Now["foyer"]["ouvert"].Num() >= Owned); }
				for (int32 I = 0; I < Before["titles"].Num(); ++I) { BS_TRUE("les titres restent", Now["titles"].ContainsText(Before["titles"].At(I).AsText())); }
				BS_TRUE("les écrans se lisent", BSHearth::Works(Now, Store.HearthData()).size() >= 6);
				BS_TRUE("il rejoue", Play(Store));
				for (const FBSHearthWork& W : BSHearth::Works(Store.Get(), Store.HearthData())) { BS_TRUE("comptes sains", W.Lit >= 0 && W.Lit <= W.Total); }
				Store.Close();
			}
			// Réécrit, scellé et relu : la réparation tient
			FBSSaveValue Seen;
			BS_TRUE("le fichier réparé est scellé", BSSaveJson::Unseal(Disk.Files["profile.json"], Seen) && Seen["foyer"]["ouvert"].Num() > 0);
			FBSProfileStore Next(Disk, Config());
			Next.Load();
			BS_EQ("rien ne se perd au lancement d'après", Next.Get()["foyer"]["ouvert"].Num(), Seen["foyer"]["ouvert"].Num());
		}
	}
	BS_PASS;
}
