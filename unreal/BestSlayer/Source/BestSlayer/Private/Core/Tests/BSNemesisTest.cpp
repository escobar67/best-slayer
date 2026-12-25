#include "../../Tests/BSTestMacros.h"
#include "BSHearthTestData.h"
#include "Core/BSNemesis.h"
#include "Core/BSRunSave.h"
#include "Enemies/BSNemesisFx.h"
#include "Enemies/BSNemesisLines.h"
#include "Progression/BSRunProgression.h"

// Ton bourreau : la place au profil, la carte prise et celle rendue. Données du jeu, réglages d'Unreal compris.

namespace BSNemesisTests
{
	using namespace BSHearthTestData;

	FBSSaveValue Rules() { return Hearth()[BSNemesis::Key]; }

	FBSMatchMeasures DeathBy(const char* Killer, int32 Wave, const char* Card = "oeil_chasseur")
	{
		FBSMatchMeasures M = BSCoreTestData::Measures();
		M.Killer = Killer;
		M.Wave = Wave;
		M.Stake = Card;
		M.StakeName = "Œil du Chasseur";
		M.StakeRarity = "super_rare";
		return M;
	}

	/** Un joueur et son profil ; le disque survit à une relance du jeu. */
	struct FRival
	{
		FBSMemoryDisk Disk;
		FBSProfileStore Store;
		int32 Match = 0;
		FRival() : Store(Disk, Config()) { Store.Load(); }
		const FBSHearthReport& Play(EBSMatchResult Result, FBSMatchMeasures M, const char* Mode = "arena_solo_complete")
		{
			M.Seed = ++Match;
			Store.BeginMatch(Match, Mode, M.Hero);
			Store.RecordMatch(Result, M);
			return Store.GetLastReport().Hearth;
		}
	};

	FBSProgressionData& Cards()
	{
		static FBSProgressionData Data;
		static TArray<FString> Errors;
		static const bool bRead = Data.Load(Tuned(TEXT("loot_items.json")), Tuned(TEXT("progression.json")), Tuned(TEXT("currencies.json")),
			Tuned(TEXT("mutators.json")), Tuned(TEXT("stats.json")), Errors);
		return bRead ? Data : Data;
	}
}

using namespace BSNemesisTests;

BS_TEST(FBSNemesisPlace, "BestSlayer.Bourreau.LaPlaceAuProfil")
{
	BS_TRUE("réglé", BSNemesis::IsOn(Rules()));
	FRival P;
	BS_TRUE("personne au début", P.Store.NemesisPlan().Stage == EBSNemesisStage::None);
	const FBSHearthReport First = P.Play(EBSMatchResult::Lost, DeathBy("tireur", 9));
	BS_TRUE("le bilan le dit", First.Stolen == "Œil du Chasseur" && First.Beaten == 1);
	FBSNemesisPlan Plan = P.Store.NemesisPlan();
	BS_TRUE("il attend", Plan.IsWaiting() && Plan.TypeId == TEXT("tireur") && Plan.Card == TEXT("oeil_chasseur"));
	BS_EQ("mort vague 9, retour vague 5", Plan.Wave, 5);

	// Une victoire sans l'avoir croisé, un boss, le décor : il garde sa place
	P.Play(EBSMatchResult::Won, DeathBy("", 20));
	P.Play(EBSMatchResult::Lost, DeathBy("contremaitre", 17));
	P.Play(EBSMatchResult::Lost, DeathBy("", 12));
	P.Play(EBSMatchResult::Lost, DeathBy("tank", 2));
	P.Play(EBSMatchResult::Lost, DeathBy("tank", 9, ""));
	FBSMatchMeasures Typed = DeathBy("tank", 9);
	Typed.bOffBook = true;
	BS_TRUE("graine saisie : rien au bilan", P.Play(EBSMatchResult::Lost, Typed).Stolen.empty());
	BS_TRUE("toujours le même", P.Store.NemesisPlan().TypeId == TEXT("tireur") && P.Store.NemesisPlan().Times == 1);

	// Il gagne encore : même carte, compte à deux, même si la partie avait une autre carte à prendre
	FBSMatchMeasures Again = DeathBy("tireur", 6, "frenesie");
	Again.bByNemesis = true;
	BS_EQ("deux fois", P.Play(EBSMatchResult::Lost, Again).Beaten, 2);
	Plan = P.Store.NemesisPlan();
	BS_TRUE("la carte n'a pas changé", Plan.Card == TEXT("oeil_chasseur") && Plan.Times == 2 && Plan.Wave == 5);

	// Un autre prend la place
	BS_EQ("un nouveau repart à un", P.Play(EBSMatchResult::Lost, DeathBy("volant", 14, "frenesie")).Beaten, 1);
	BS_TRUE("sa carte à lui", P.Store.NemesisPlan().Card == TEXT("frenesie") && P.Store.NemesisPlan().Wave == 7);

	// Jeu fermé puis rouvert ; tué, la place se vide pour de bon
	P.Store.Close();
	FBSProfileStore Next(P.Disk, Config());
	Next.Load();
	BS_TRUE("il attend encore après une relance", Next.NemesisPlan().TypeId == TEXT("volant"));
	FBSNemesisPlan Other = Next.NemesisPlan();
	Other.Card = TEXT("lame_aiguisee");
	Next.AvengeNemesis(Other);
	BS_TRUE("tuer l'ancien ne vide pas la place du nouveau", Next.NemesisPlan().IsWaiting());
	Next.AvengeNemesis(Next.NemesisPlan());
	BS_TRUE("vengé", Next.NemesisPlan().Stage == EBSNemesisStage::None);
	Next.Close();
	FBSProfileStore Last(P.Disk, Config());
	Last.Load();
	BS_TRUE("et rien ne revient à la partie suivante", Last.NemesisPlan().Stage == EBSNemesisStage::None);
	BS_PASS;
}

BS_TEST(FBSNemesisBounds, "BestSlayer.Bourreau.VagueDeRetour")
{
	const FBSSaveValue Cfg = Rules();
	BS_EQ("jamais avant 5", BSNemesis::ReturnWave(3, Cfg), 5);
	BS_EQ("arrondi au-dessus", BSNemesis::ReturnWave(13, Cfg), 7);
	BS_EQ("jamais après 10", BSNemesis::ReturnWave(40, Cfg), 10);
	// Sans le réglage, rien ne bouge
	FBSSaveValue Profile = FBSSaveValue::Object();
	BS_FALSE("éteint", BSNemesis::Fall(Profile, {"tireur", "severe", 9, "frenesie", "Frénésie", "rare", false}, FBSSaveValue()));
	BS_FALSE("profil intact", Profile.Has(BSNemesis::Key));
	BS_TRUE("pas de plan", BSNemesis::Plan(Profile, FBSSaveValue()).Stage == EBSNemesisStage::None);
	// Place abîmée ou d'une version à venir : ignorée
	FBSSaveValue Odd = FBSSaveValue::Object();
	Odd.Set(BSNemesis::Key, "abîmé");
	BS_TRUE("illisible : personne", BSNemesis::Plan(Odd, Cfg).Stage == EBSNemesisStage::None);
	BS_TRUE("et la place se reprend", BSNemesis::Fall(Odd, {"tireur", "severe", 9, "frenesie", "Frénésie", "rare", false}, Cfg) && BSNemesis::Plan(Odd, Cfg).IsWaiting());
	BS_PASS;
}

BS_TEST(FBSNemesisCard, "BestSlayer.Bourreau.LaCartePrise")
{
	const FBSSaveValue Cfg = Rules();
	const FBSItemCatalog& All = Cards().Items;
	const auto Hand = [&All](std::initializer_list<const TCHAR*> Ids)
	{
		TArray<FBSItemDef> Out;
		for (const TCHAR* Id : Ids) { if (const FBSItemDef* One = All.Find(Id)) { Out.Add(*One); } }
		return Out;
	};
	const auto Taken = [&Cfg](const TArray<FBSItemDef>& Picked) { const FBSItemDef* One = BSNemesis::PickCard(Picked, Cfg); return One ? One->Id : FString(); };
	BS_TRUE("rien en main, rien de pris", Taken({}).IsEmpty());
	BS_TRUE("la plus rare", Taken(Hand({TEXT("frenesie"), TEXT("oeil_chasseur"), TEXT("lame_aiguisee")})) == TEXT("oeil_chasseur"));
	BS_TRUE("à égalité, la dernière prise", Taken(Hand({TEXT("frenesie"), TEXT("reflexes_vifs")})) == TEXT("reflexes_vifs"));
	BS_TRUE("jamais celle d'un seul héros", Taken(Hand({TEXT("lame_aiguisee"), TEXT("boomerang_jumeau")})) == TEXT("lame_aiguisee"));
	int32 Allowed = 0;
	for (const FBSItemDef& Card : All.Items)
	{
		TArray<FBSItemDef> One;
		One.Add(Card);
		if (Taken(One).IsEmpty()) { continue; }
		++Allowed;
		BS_TRUE("jamais au-dessus de super rare, ni Unique, ni mélange", Card.RarityRank() <= FBSItemCatalog::RarityRank(TEXT("super_rare")) && !Card.IsUnique() && !Card.IsBlend());
	}
	BS_TRUE("assez de cartes à prendre pour que ça change", Allowed >= 12);
	BS_PASS;
}

BS_TEST(FBSNemesisOffer, "BestSlayer.Bourreau.LaCarteRendue")
{
	for (uint64 Seed = 1; Seed <= 40; ++Seed)
	{
		FBSRunProgression Run(Cards());
		Run.Begin(Seed, TEXT("complete"));
		Run.AddPlayer(1, TEXT("severe"));
		const FString Card = Seed % 2 == 0 ? TEXT("lame_aiguisee") : TEXT("oeil_chasseur");
		const FString Rarity = Cards().Items.Find(Card)->Rarity;
		const int32 Id = Run.OpenOffer(1, true, 0, Rarity, Card);
		const FBSLootOffer* Offer = Run.Offers().Find(Id);
		BS_TRUE("une offre", Offer != nullptr);
		if (!Offer) { continue; }
		BS_EQ("trois cartes", Offer->Cards.Num(), 3);
		int32 Mine = 0;
		for (const FBSItemDef& One : Offer->Cards) { Mine += One.Id == Card ? 1 : 0; }
		BS_EQ("la tienne, une fois", Mine, 1);
		for (int32 Turn = 0; Turn < 2; ++Turn)
		{
			// L'écran la désigne, elle seule, avant comme après une relance
			int32 Marked = 0;
			for (const FBSOfferCard& Seen : Run.Cards(Id))
			{
				BS_TRUE("offre de revanche", Seen.bPayback);
				BS_TRUE("le repère est sur la bonne carte", Seen.bYours == (Seen.Id == Card));
				Marked += Seen.bYours ? 1 : 0;
			}
			BS_EQ("un seul repère", Marked, 1);
			if (Turn == 0) { BS_TRUE("relance", Run.Reroll(1, Id) == EBSOfferRefusal::None); }
		}
	}
	// Carte retirée du jeu depuis : une offre ordinaire, sans erreur
	FBSRunProgression Run(Cards());
	Run.Begin(3, TEXT("complete"));
	Run.AddPlayer(1, TEXT("severe"));
	BS_TRUE("carte disparue : l'offre s'ouvre quand même", Run.OpenOffer(1, true, 0, TEXT("rare"), TEXT("carte_retiree")) > 0);
	const int32 Plain = Run.OpenOffer(1, true, 0, TEXT("rare"));
	for (const FBSOfferCard& Seen : Run.Cards(Plain)) { BS_FALSE("une offre ordinaire ne porte aucun repère", Seen.bPayback || Seen.bYours); }
	BS_PASS;
}

BS_TEST(FBSNemesisOwnDice, "BestSlayer.Bourreau.HasardAPart")
{
	// La revanche et sa relance ne changent aucune carte des offres d'après, ni celles d'une relance
	const auto After = [](uint64 Seed, bool bPayback, int32 Turns)
	{
		FBSRunProgression Run(Cards());
		Run.Begin(Seed, TEXT("complete"));
		Run.AddPlayer(1, TEXT("severe"));
		Run.RerollState().SetRemaining(1, 9);
		if (bPayback)
		{
			const int32 Id = Run.OpenOffer(1, true, 0, TEXT("super_rare"), TEXT("oeil_chasseur"));
			for (int32 Turn = 0; Turn < Turns; ++Turn) { Run.Reroll(1, Id); }
		}
		FString Out;
		for (int32 Level = 2; Level < 12; ++Level)
		{
			const int32 Id = Run.OpenOffer(1, Level % 4 == 0, Level);
			for (const FBSItemDef& One : Run.Offers().Find(Id)->Cards) { Out += One.Id + TEXT(" "); }
			if (Level == 5)
			{
				Run.Reroll(1, Id);
				for (const FBSItemDef& One : Run.Offers().Find(Id)->Cards) { Out += One.Id + TEXT(" "); }
			}
		}
		return Out;
	};
	for (uint64 Seed = 1; Seed <= 12; ++Seed)
	{
		const FString Plain = After(Seed, false, 0);
		BS_TRUE("mêmes cartes ensuite", !Plain.IsEmpty() && Plain == After(Seed, true, 0) && Plain == After(Seed, true, 2));
	}
	// Suspendue entre deux relances, puis relue du disque : les mêmes cartes que sans coupure
	const auto Broken = [](uint64 Seed, bool bCut)
	{
		FBSRunProgression First(Cards());
		First.Begin(Seed, TEXT("complete"));
		First.AddPlayer(1, TEXT("severe"));
		First.RerollState().SetRemaining(1, 9);
		const auto Open = [](FBSRunProgression& Run) { return Run.OpenOffer(1, true, 0, TEXT("super_rare"), TEXT("oeil_chasseur")); };
		First.Reroll(1, Open(First));
		FBSRunProgression Second(Cards());
		if (bCut)
		{
			FBSRunSave Out, In;
			First.FillSave(1, Out);
			if (!BSRunSave::Decode(BSRunSave::Encode(Out), In)) { return FString(); }
			Second.Begin(Seed + 1000, TEXT("complete"));
			Second.AddPlayer(1, TEXT("severe"));
			Second.Resume(1, In);
			Second.RerollState().SetRemaining(1, 8);
		}
		FBSRunProgression& Run = bCut ? Second : First;
		FString Said;
		const int32 Back = Open(Run);
		const int32 Plain = Run.OpenOffer(1, false, 3);
		for (const int32 Id : {Back, Plain})
		{
			for (int32 Turn = 0; Turn < 2; ++Turn)
			{
				for (const FBSItemDef& One : Run.Offers().Find(Id)->Cards) { Said += One.Id + TEXT(" "); }
				if (Turn == 0) { Run.Reroll(1, Id); }
			}
		}
		return Said;
	};
	for (uint64 Seed = 1; Seed <= 12; ++Seed)
	{
		const FString Whole = Broken(Seed, false);
		BS_TRUE("reprise : même revanche, même relance, mêmes offres", !Whole.IsEmpty() && Whole == Broken(Seed, true));
	}
	BS_PASS;
}

BS_TEST(FBSNemesisWords, "BestSlayer.Bourreau.CeQuIlDit")
{
	const FBSSaveValue Cfg = Rules();
	for (int32 I = 0; I < Cfg["types"].Num(); ++I)
	{
		FBSNemesisPlan Plan;
		Plan.TypeId = BSSaveJson::FromUtf8(Cfg["types"].At(I).AsText());
		Plan.CardName = TEXT("Frénésie");
		Plan.Times = 1 + I % 2;
		FString Rule;
		BS_TRUE("chaque type qui peut prendre la place a un nom", BSNemesisLines::Prowls(Plan, Rule).Contains(BSNemesisLines::ShortName(Plan.TypeId)));
		BS_TRUE("et la pause dit la carte", Rule.Contains(TEXT("Frénésie")) && Rule.Contains(TEXT("fois")) == (Plan.Times > 1));
		BS_TRUE("l'annonce aussi", BSLangue::Show(BSNemesisLines::Arrives(Plan)).Contains(TEXT("Frénésie")));
		BS_TRUE("et son départ", BSLangue::Show(BSNemesisLines::Escapes(Plan)).Contains(TEXT("Frénésie")));
	}
	FBSNemesisPlan Odd;
	Odd.TypeId = TEXT("tank");
	Odd.CardName = TEXT("Frénésie");
	FString Rule;
	// Seul nouveau de la vague : une ligne à lui, et comment le battre plutôt que la carte
	BS_TRUE("seul nouveau", BSNemesisLines::Prowls(Odd, Rule, TEXT("tank")).Contains(TEXT("Tank")) && Rule.Contains(TEXT("passe dans son dos")) && !Rule.Contains(TEXT("Frénésie")));
	BS_TRUE("un autre est nouveau : il redit la carte", !BSNemesisLines::Prowls(Odd, Rule, TEXT("volant")).IsEmpty() && Rule.Contains(TEXT("Frénésie")));
	BS_TRUE("carte au maximum : on ne promet pas de la reprendre", !BSLangue::Show(BSNemesisLines::Avenged(Odd, true)).Contains(TEXT("Reprends")));
	Odd.TypeId = TEXT("inconnu");
	BS_TRUE("type sans nom : la pause se tait", BSNemesisLines::Prowls(Odd, Rule).IsEmpty() && Rule.IsEmpty());
	BS_PASS;
}

BS_TEST(FBSNemesisPicture, "BestSlayer.Bourreau.LaCarteVolee")
{
	const BSEnemyFx::FView View{FVector(-600.0, 0.0, 300.0), 2.5f, 4.f};
	const FVector Head(0.0, 0.0, 200.0), Hero(-300.0, 40.0, 110.0);
	const auto Sound = [](const FBSVfxMesh& M)
	{
		for (const FVector& V : M.Vertices) { if (!(V.Size() < 1.0e5)) { return false; } }
		return true;
	};
	// En l'air au-dessus de l'étiquette, et en retard sur qui marche
	const FVector Still = BSNemesisFx::Aloft(Head, FVector::ZeroVector, 0.f);
	BS_TRUE("au-dessus de l'étiquette (45 cm, 26 de haut)", Still.Z - BSNemesisFx::HalfHeightCm - Head.Z > 45.0 + 13.0);
	BS_TRUE("elle traîne derrière", BSNemesisFx::Aloft(Head, FVector(400.0, 0.0, 0.0), 0.f).X < -20.0 && BSNemesisFx::Aloft(Head, FVector(9000.0, 0.0, 0.0), 0.f).X > -60.0);
	FBSVfxMesh Glow, Dust;
	BSNemesisFx::Held(Glow, Dust, Still, Head, BSNemesisFx::PlainTint(), View);
	BS_TRUE("tenue : dessinée, sans point perdu", Glow.Vertices.Num() > 60 && Dust.Vertices.Num() > 0 && Sound(Glow) && Sound(Dust));
	for (float Age = 0.f; Age < BSNemesisFx::FlightS; Age += 0.05f)
	{
		FBSVfxMesh G, D;
		BSNemesisFx::Freed(G, D, Still, Hero, Age, BSNemesisFx::PlainTint(), View);
		BS_TRUE("rendue : dessinée à chaque instant du vol", G.Vertices.Num() > 0 && Sound(G) && Sound(D));
	}
	FBSVfxMesh Done, Shade;
	BSNemesisFx::Freed(Done, Shade, Still, Hero, BSNemesisFx::FlightS, BSNemesisFx::PlainTint(), View);
	BS_EQ("arrivée : plus rien en l'air", Done.Vertices.Num() + Shade.Vertices.Num(), 0);
	BS_PASS;
}
