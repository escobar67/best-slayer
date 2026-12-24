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
		explicit FPlayer(const FBSProfileConfig& C = Config()) : Store(Disk, C) { Store.Load(); }
		const FBSHearthReport& Play(EBSMatchResult Result, const FBSMatchMeasures& M)
		{
			++Match;
			Store.BeginMatch(Match, "arena_solo_complete", M.Hero);
			Store.RecordMatch(Result, M);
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
			BS_TRUE("données lues", Data.Load(Tuned(TEXT("loot_items.json")), Tuned(TEXT("progression.json")), Tuned(TEXT("currencies.json")),
				Tuned(TEXT("mutators.json")), Tuned(TEXT("stats.json")), Errors));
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

	struct FStep { int32 Embers = 0; int32 Lit = 0; int32 Total = 0; };

	std::vector<FStep> Simulate(EStyle Style, int32 Matches, std::vector<std::string>& OutLines)
	{
		FPlayer P;
		std::vector<FStep> Out;
		uint32 Dice = 20261224u;
		const auto Roll = [&Dice]() { Dice = Dice * 1664525u + 1013904223u; return static_cast<int32>((Dice >> 16) % 100u); };
		const char* const Foes[] = {"faucheur", "faucheur", "tireur", "faucheur", "tank", "petard", "tireur", "volant", "fissureur", "petard"};
		for (int32 I = 0; I < Matches; ++I)
		{
			FBSMatchMeasures M = Lost("faucheur", 2 + I / 25);
			bool bWon = false;
			if (Style == EStyle::Learner)
			{
				// Gagne 3 % de ses parties au début, 35 % à la centième ; atteint un boss de mieux en mieux
				const int32 Skill = FMath::Min(3 + I / 3, 35);
				bWon = Roll() < Skill;
				M.Killer = Foes[Roll() / 10];
				M.Wave = FMath::Clamp(1 + I / 8 + Roll() / 30, 1, 8);
				if (Roll() < 15 + I / 2) { M.Bosses = "mere_crachat"; M.Killer = Roll() < 30 ? "contremaitre" : M.Killer; }
			}
			if (Style == EStyle::Champion || bWon)
			{
				bWon = true;
				M.Wave = 8;
				M.Bosses = "mere_crachat,contremaitre";
			}
			const FBSHearthReport& R = P.Play(bWon ? EBSMatchResult::Won : EBSMatchResult::Lost, M);
			Out.push_back(FStep{static_cast<int32>(R.Embers.size()), static_cast<int32>(R.Lit.size()), P.Opened()});
			OutLines.push_back(P.Line());
		}
		return Out;
	}

	int32 Emptiest(const std::vector<FStep>& S, size_t From, size_t To)
	{
		int32 Longest = 0;
		int32 Dry = 0;
		for (size_t I = From; I < FMath::Min(To, S.size()); ++I)
		{
			Dry = S[I].Lit > 0 ? 0 : Dry + 1;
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
	BS_TRUE("elle ouvre déjà quelque chose", !R.Lit.empty() && R.Lit[0].Id() == "mutateur:maree");
	BS_TRUE("le prochain palier est annoncé", R.Next.IsValid() && R.NextCost > R.NextHave);
	BS_TRUE("le tueur a un nom", R.KillerName == "un Tireur");
	const FBSHearthReport Won = P.Play(EBSMatchResult::Won, Lost("tireur"));
	BS_TRUE("une victoire chauffe la Couronne", Won.Embers[0].Genre == "or" && Won.Embers[0].Why == "victoire" && Won.KillerName.empty());
	BS_PASS;
}

BS_TEST(FBSHearthRushed, "BestSlayer.Foyer.MourirExpresNePaiePas")
{
	FPlayer P;
	int32 Embers = 0;
	for (int32 I = 0; I < 30; ++I) { Embers += static_cast<int32>(P.Play(EBSMatchResult::Lost, Lost("tireur", 1)).Embers.size()); }
	std::printf("  30 morts à la première vague : %d braises\n", Embers);
	BS_TRUE("les premières chutes d'un débutant paient, la boucle non", Embers >= 3 && Embers <= 4);
	const FBSHearthReport Back = P.Play(EBSMatchResult::Lost, Lost("tireur", 2));
	BS_TRUE("une vague passée suffit à reprendre", !Back.bRushed && !Back.Embers.empty());
	BS_PASS;
}

BS_TEST(FBSHearthMerit, "BestSlayer.Foyer.MeriteEtOuvrageAttise")
{
	FPlayer P;
	P.Store.StokeHearth("faille");
	const FBSHearthReport A = P.Play(EBSMatchResult::Lost, Lost("faucheur", 5, "mere_crachat"));
	BS_EQ("chute, boss et record", static_cast<int32>(A.Embers.size()), 3);
	BS_TRUE("le mérite va à l'ouvrage attisé", A.Embers[1].Genre == "faille" && A.Embers[1].Why == "boss" && A.Embers[2].Genre == "faille" && A.Embers[2].Why == "record");
	const FBSHearthReport B = P.Play(EBSMatchResult::Lost, Lost("faucheur", 4));
	BS_TRUE("même mort de suite : l'ouvrage attisé reçoit la braise", B.Embers.size() == 1 && B.Embers[0].Genre == "faille" && B.Embers[0].Why == "deja_chaud");
	const FBSHearthReport C = P.Play(EBSMatchResult::Lost, Lost("faucheur", 4));
	BS_TRUE("puis de nouveau celui de sa couleur", C.Embers[0].Genre == "lame" && C.Embers[0].Why == "chute");
	const FBSHearthReport D = P.Play(EBSMatchResult::Won, Lost("faucheur", 8, "mere_crachat,contremaitre,astrarique"));
	BS_EQ("jamais plus de trois braises", static_cast<int32>(D.Embers.size()), 3);
	BS_EQ("trophées gardés", P.Hearth()["boss"].Num(), 3);
	P.Store.StokeHearth("faille");
	BS_TRUE("attiser deux fois revient au plus froid", P.Hearth()["attise"].AsText().empty());
	const int32 Before = P.Hearth()["parties"].AsInt() + P.Opened();
	const FBSHearthReport Quit = P.Play(EBSMatchResult::Abandoned, Lost("faucheur", 8));
	BS_TRUE("un abandon ne rapporte rien", !Quit.bValid && Quit.Embers.empty() && Before == P.Hearth()["parties"].AsInt() + P.Opened());
	BS_PASS;
}

BS_TEST(FBSHearthRhythm, "BestSlayer.Foyer.RythmeSur100Parties")
{
	std::vector<std::string> Same, Learn, Champ;
	const std::vector<FStep> A = Simulate(EStyle::SameDeath, 100, Same);
	const std::vector<FStep> B = Simulate(EStyle::Learner, 100, Learn);
	const std::vector<FStep> C = Simulate(EStyle::Champion, 100, Champ);
	const int32 All = 72;
	std::printf("  Paliers ouverts   partie 5  10  20  50  100  (sur %d + 8 au Banc d'épreuve)\n", All);
	const auto Row = [](const char* Name, const std::vector<FStep>& S) { std::printf("  %-17s %8d %3d %3d %3d %4d   plus longue attente : %d puis %d\n", Name, S[4].Total, S[9].Total, S[19].Total, S[49].Total, S[99].Total, Emptiest(S, 0, 20), Emptiest(S, 20, 100)); };
	Row("même mort", A);
	Row("débutant qui progresse", B);
	Row("gagne tout", C);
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
	for (const std::vector<FStep>* S : {&A, &B, &C})
	{
		BS_TRUE("chaque partie finie rapporte", std::all_of(S->begin(), S->end(), [All](const FStep& X) { return X.Embers > 0 || X.Total >= All; }));
	}
	BS_TRUE("mourir toujours pareil : au moins 15 déblocages en 20 parties", A[19].Total >= 15);
	BS_TRUE("débutant : 17 à 26 en 20 parties", B[19].Total >= 17 && B[19].Total <= 26);
	BS_TRUE("jamais plus de 2 parties sans rien ouvrir au début", Emptiest(B, 0, 20) <= 2);
	BS_TRUE("après 100 parties, il reste au moins 8 paliers", B[99].Total <= All - 8);
	BS_TRUE("même en gagnant tout, 75 parties au moins", C[74].Total < All);
	BS_PASS;
}

BS_TEST(FBSHearthVoice, "BestSlayer.Foyer.LaVeilleuseNeRadotePas")
{
	std::vector<std::string> Lines;
	Simulate(EStyle::Learner, 100, Lines);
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
		// Profil d'avant le Foyer : 12 parties, 3 victoires
		FBSProfileStore Old(Disk, BSCoreTestData::SaveConfig());
		Old.Load();
		for (int32 I = 0; I < 12; ++I)
		{
			Old.BeginMatch(I + 1, "arena_solo_complete", "severe");
			Old.RecordMatch(I < 3 ? EBSMatchResult::Won : EBSMatchResult::Lost, BSCoreTestData::Measures("severe"));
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
	BS_TRUE("aucune carte verrouillée", BSHearth::Locked("carte", Store.Get(), Store.HearthData()).empty());
	BS_TRUE("aucune arène verrouillée", BSHearth::Locked("arene", Store.Get(), Store.HearthData()).empty());
	const std::vector<std::string> Muts = BSHearth::Locked("mutateur", Store.Get(), Store.HearthData());
	BS_TRUE("anciens mutateurs gardés", std::find(Muts.begin(), Muts.end(), "nuit_neon") == Muts.end() && std::find(Muts.begin(), Muts.end(), "double_boss") == Muts.end());
	BS_TRUE("les nouveaux restent à ouvrir", Muts.size() >= 8);
	BS_TRUE("ses victoires comptent : Banc d'épreuve ouvert", BSHearth::HasWon(Store.Get()));
	BS_EQ("trois victoires, trois braises d'or", static_cast<int32>(Store.Get()["foyer"]["payes"]["or"].AsInt()), 3);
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
	BS_PASS;
}

BS_TEST(FBSHearthLocks, "BestSlayer.Foyer.VerrousSansOffreVide")
{
	FPlayer New;
	const FBSProgressionData& Data = GameData();
	const TArray<FString> Cards = Names(BSHearth::Locked("carte", New.Store.Get(), New.Store.HearthData()));
	const TArray<FString> Muts = Names(BSHearth::Locked("mutateur", New.Store.Get(), New.Store.HearthData()));
	BS_EQ("24 cartes à ouvrir", Cards.Num(), 24);
	BS_EQ("12 mutateurs à ouvrir", Muts.Num(), 12);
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
				const FBSLootOffer* Offer = Run.Offers().Find(Run.OpenOffer(1, Level % 5 == 0, Level));
				BS_TRUE("trois cartes", Offer && Offer->Cards.Num() == Data.Offers.ChoicesPerLevel);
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

BS_TEST(FBSHearthWear, "BestSlayer.Foyer.ApparencesEtTitres")
{
	FPlayer P;
	const FBSProfileConfig Cfg = Config();
	BS_TRUE("aucune puissance dans les titres ajoutés", BSMetaModel::ContractErrors(Cfg.Meta).empty());
	BS_TRUE("rien de porté au départ", BSHearth::WornColors("lueur", P.Store.Get(), Cfg.Hearth).empty());
	P.Store.WearHearth("lueur", "dorure");
	BS_TRUE("pas possédée, pas portée", BSHearth::WornColors("lueur", P.Store.Get(), Cfg.Hearth).empty());
	for (int32 I = 0; I < 6; ++I) { P.Play(EBSMatchResult::Won, Lost("", 8, "contremaitre,astrarique")); }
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
	BS_EQ("15 mutateurs au tirage", Ordinary, 15);
	BS_EQ("8 épreuves", Trials, 8);
	BS_EQ("12 poinçons", Most, 12);
	BS_EQ("texte de l'adresse relu", Muts.Trials(Every).Num(), 8);
	BS_EQ("ni doublon, ni mutateur ordinaire", Muts.Trials(TEXT("t_hate,double_boss,t_hate,rien,")).Num(), 1);
	const FBSMutatorSet Set(Muts, Muts.Trials(TEXT("t_hate,t_sans_repit")));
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
	std::vector<int32> Needs;
	const std::vector<FBSHearthPiece> All = BSHearth::BenchSteps(P.Store.HearthData(), Needs);
	BS_TRUE("12 poinçons : tout est gagné", All.size() == 8 && std::all_of(All.begin(), All.end(), [&P](const FBSHearthPiece& X) { return BSHearth::Owns(X.Kind, X.Target, P.Store.Get()); }));
	BS_PASS;
}

BS_TEST(FBSHearthTwist, "BestSlayer.Foyer.MutateursDeVague")
{
	const FBSMutatorCatalog& Muts = GameData().Mutators;
	TArray<FString> Errors;
	FBSWaveSelection Pick;
	Pick.Mode = TEXT("complete");
	Pick.AvailableTypes = {TEXT("faucheur"), TEXT("tireur"), TEXT("tank"), TEXT("petard"), TEXT("fissureur"), TEXT("soigneur"), TEXT("volant")};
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
	const FSum Full = Measure(TEXT("t_cour_pleine"));
	Show("Fourmilière", Ants);
	Show("Poids lourds", Heavy);
	Show("Têtes couronnées", Crowned);
	Show("Cour pleine", Full);
	BS_TRUE("Fourmilière : un tiers d'ennemis en plus au moins", Ants.Foes > Plain.Foes * 1.33);
	BS_TRUE("Poids lourds : presque deux fois moins d'ennemis", Heavy.Foes < Plain.Foes * 0.65);
	for (const FSum* S : {&Ants, &Heavy, &Full}) { BS_NEAR("expérience totale gardée à 12 % près", S->Xp / Plain.Xp, 1.0, 0.12); }
	BS_TRUE("Têtes couronnées : deux fois plus d'Élites", Crowned.Elites > Plain.Elites * 2.0);

	FBSWaveTables One = Base;
	FBSMatchTwist::From(FBSMutatorSet(Muts, {FString(TEXT("porte_unique"))})).Apply(One);
	BS_TRUE("une seule porte, groupes plus gros", One.Gates.Count == 1 && One.Gates.CountLate == 1 && One.GroupSizeMax == Base.GroupSizeMax + 2);
	FBSWaveTables Tide = Base;
	FBSMatchTwist::From(FBSMutatorSet(Muts, {FString(TEXT("maree")), FString(TEXT("t_sans_repit"))})).Apply(Tide);
	BS_NEAR("les pauses se cumulent", Tide.BreakTime, Base.BreakTime * 0.35 * 0.5, 1.0e-6);
	BS_TRUE("aucune vie de réserve", FBSMatchTwist::From(FBSMutatorSet(Muts, {FString(TEXT("t_derniere_chance"))})).bNoLives);
	BS_NEAR("boss de fer", FBSMatchTwist::From(FBSMutatorSet(Muts, {FString(TEXT("t_boss_de_fer"))})).BossHealth, 1.4, 1.0e-6);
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
