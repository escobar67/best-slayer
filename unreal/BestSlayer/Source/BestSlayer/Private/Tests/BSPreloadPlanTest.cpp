// Préchargement d'une partie (Loading/BSPreloadPlan) et images de cartes. Cloud : unreal/tools/cloud-tests/run.sh livrable.

#include "BSTestMacros.h"
#include "Loading/BSPreloadPlan.h"
#include "UI/BSCardArt.h"
#include "UI/Hud/BSRunHudStats.h"
#include "UI/Menus/BSMenuLoading.h"

#if defined(BS_CLOUD_TESTS)
#include "BSLivrableFixture.h"
#include <cstdio>
#endif

namespace BSPreloadPlanTestKit
{
	const TCHAR* const Everything[] = {
		TEXT("/Game/BestSlayer/Models/characters/chr_a/SK_a"), TEXT("/Game/BestSlayer/Models/characters/chr_b/SK_b"),
		TEXT("/Game/BestSlayer/Models/weapons/wpn_a/SM_a"), TEXT("/Game/BestSlayer/Models/enemies/ene_demain/SK_demain"),
		TEXT("/Game/BestSlayer/Models/enemies/ene_demain/Animations/attaque"), TEXT("/Game/BestSlayer/Audio/sfx/coup"),
		TEXT("/Game/BestSlayer/Arena/Un/Sol"), TEXT("/Game/BestSlayer/Arena/Deux/Sol"), TEXT("/Game/BestSlayer/Arena/Hub/Banc")};

	TArray<FString> All()
	{
		TArray<FString> Out;
		for (const TCHAR* One : Everything) { Out.Add(FString(One)); }
		return Out;
	}

	FBSFlatJson Json()
	{
		FBSFlatJson J;
		J.AddText(TEXT("toujours.0"), TEXT("Models/enemies/"));
		J.AddText(TEXT("toujours.1"), TEXT("Audio/"));
		J.AddText(TEXT("arenes.un.0"), TEXT("Arena/Un/"));
		J.AddText(TEXT("arenes.deux.0"), TEXT("Arena/"));
		J.AddText(TEXT("hors_partie.0"), TEXT("Arena/Hub/"));
		return J;
	}

	TArray<FBSPreloadHero> Heroes()
	{
		FBSPreloadHero A;
		A.Id = TEXT("a");
		A.Folders = {FString(TEXT("Models/characters/chr_a/")), FString(TEXT("Models/weapons/wpn_a/"))};
		FBSPreloadHero B;
		B.Id = TEXT("b");
		B.Folders = {FString(TEXT("Models/characters/chr_b/"))};
		return {A, B};
	}

	FBSPreloadRun Run(const TCHAR* Hero, const TCHAR* Arena)
	{
		FBSPreloadRun R;
		if (Hero != nullptr) { R.Heroes.Add(FString(Hero)); }
		R.Arena = Arena;
		return R;
	}
}

BS_TEST(FBSPreloadChooseTest, "BestSlayer.Livrable.Preload.Choose")
{
	using namespace BSPreloadPlanTestKit;
	FBSPreloadRules Rules;
	TArray<FString> Errors;
	BS_TRUE("les règles se lisent", Rules.Load(Json(), {FString(TEXT("un")), FString(TEXT("deux"))}, Errors) && Errors.Num() == 0);
	const TArray<FString> Solo = Rules.Choose(All(), Run(TEXT("a"), TEXT("un")), Heroes());
	BS_EQ("seul : son héros, son arme, les ennemis, les sons, son arène", Solo.Num(), 6);
	BS_TRUE("le héros d'abord", Solo[0] == FString(Everything[0]) && Solo[1] == FString(Everything[2]));
	BS_TRUE("un ennemi ajouté dans le dossier entre sans toucher au code", Solo.Contains(FString(Everything[3])) && Solo.Contains(FString(Everything[4])));
	BS_FALSE("ni l'autre héros, ni l'autre arène", Solo.Contains(FString(Everything[1])) || Solo.Contains(FString(Everything[7])));
	const TArray<FString> Team = Rules.Choose(All(), Run(nullptr, TEXT("deux")), Heroes());
	BS_TRUE("à plusieurs : tous les héros", Team.Contains(FString(Everything[0])) && Team.Contains(FString(Everything[1])));
	BS_FALSE("le hub reste dehors même si un début plus large le couvre", Team.Contains(FString(Everything[8])));
	BS_EQ("aucun doublon : deux débuts qui se recouvrent", Team.Num(), 8);

	Errors.Reset();
	Rules.Load(Json(), {FString(TEXT("un")), FString(TEXT("trois"))}, Errors);
	BS_EQ("une arène neuve sans ligne est dénoncée", Errors.Num(), 1);
	BS_PASS;
}

BS_TEST(FBSPreloadGateTest, "BestSlayer.Livrable.Preload.Gate")
{
	FBSPreloadGate Gate;
	BS_FALSE("rien à charger : on n'attend pas", Gate.Holds(60.f));
	Gate.Total = 4;
	Gate.Done = 3;
	BS_TRUE("il manque un modèle : on attend", Gate.Holds(60.f));
	BS_NEAR("avancement vrai", Gate.Share(), 0.75f, 1e-5f);
	Gate.Waited = 60.f;
	BS_FALSE("jamais plus que le délai : un disque malade n'enferme pas le joueur", Gate.Holds(60.f));
	Gate.Waited = 1.f;
	Gate.Done = 4;
	BS_FALSE("tout est là", Gate.Holds(60.f));
	BS_PASS;
}

BS_TEST(FBSPreloadVeilTest, "BestSlayer.Livrable.Preload.Veil")
{
	// Même passage, avec et sans chargement : le voile reste tant qu'il manque quelque chose, puis se lève
	const auto Lifts = [](double ReadyAt)
	{
		FBSMenuPassage Pass;
		FBSMenuLoadCard Card;
		Card.bShowNow = true;
		Pass.Start(Card, 0.0);
		double Now = 0.0;
		bool bArrived = false;
		while (Now < 80.0)
		{
			Now += 1.0 / 60.0;
			Pass.Hold(Now < ReadyAt, Now < ReadyAt ? 0.5f : -1.f);
			if (Pass.Tick(Now) && !bArrived)
			{
				bArrived = true;
				Pass.Arrive(Now);
			}
			if (Pass.GetStage() == FBSMenuPassage::EStage::Reveal) { return Now; }
		}
		return -1.0;
	};
	const double Quick = Lifts(0.0);
	const double Slow = Lifts(12.0);
	BS_TRUE("rien à attendre : le passage reste court", Quick > 0.0 && Quick < 6.0);
	BS_TRUE("chargement de 12 s : levé juste après, pas avant", Slow >= 12.0 && Slow < 14.0);
	BS_PASS;
}

#if defined(BS_CLOUD_TESTS)
namespace BSPreloadPlanTestKit
{
	template <typename T>
	FBSFlatJson FromFixture(const T& Table)
	{
		FBSFlatJson J;
		for (const auto& E : Table) { if (E.Text != nullptr) { J.AddText(E.Key, E.Text); } else { J.AddNumber(E.Key, E.Number); } }
		return J;
	}
}

BS_TEST(FBSPreloadCoverageTest, "BestSlayer.Livrable.Preload.Coverage")
{
	using namespace BSPreloadPlanTestKit;
	FBSPreloadRules Rules;
	TArray<FString> Errors;
	TArray<FString> Arenas;
	for (const char* Id : BSLivrableFixture::Arenas) { Arenas.Add(FString(Id)); }
	BS_TRUE("prechargement.json couvre chaque arène", Rules.Load(FromFixture(BSLivrableFixture::Preload), Arenas, Errors) && Errors.Num() == 0);
	TArray<FBSPreloadHero> Real;
	for (const auto& Row : BSLivrableFixture::HeroFolders)
	{
		FBSPreloadHero* Known = nullptr;
		for (FBSPreloadHero& H : Real) { if (H.Id == FString(Row.Name)) { Known = &H; } }
		if (Known == nullptr) { FBSPreloadHero H; H.Id = Row.Name; Real.Add(H); Known = &Real[Real.Num() - 1]; }
		Known->Folders.Add(FString(Row.Where));
	}
	BS_EQ("quatre héros", Real.Num(), 4);
	TArray<FString> Names;
	for (const auto& One : BSLivrableFixture::Named) { if (FString(One.Name).StartsWith(FBSPreloadRules::Root())) { Names.Add(FString(One.Name)); } }

	// Chaque partie possible : ce qu'elle n'a pas chargé appartient à un autre héros, à une autre arène, ou au hub
	int32 Late = 0;
	TArray<FString> Ever;
	for (const FString& Arena : Arenas)
	{
		for (const FBSPreloadHero& Hero : Real)
		{
			FBSPreloadRun One;
			One.Heroes.Add(Hero.Id);
			One.Arena = Arena;
			const TArray<FString> Got = Rules.Choose(Names, One, Real);
			for (const FString& Name : Got) { if (!Ever.Contains(Name)) { Ever.Add(Name); } }
			for (const FString& Name : Names)
			{
				const bool bShared = Name.Contains(TEXT("/Models/enemies/")) || Name.Contains(TEXT("/Models/bosses/")) || Name.Contains(TEXT("/Audio/"))
					|| Name.Contains(TEXT("/Vfx/")) || Name.Contains(TEXT("/BestSlayer/Materials/"));
				bool bMine = false;
				for (const FString& Folder : Hero.Folders) { bMine = bMine || Name.StartsWith(FString(FBSPreloadRules::Root()) + Folder); }
				if ((bShared || bMine) && !Got.Contains(Name)) { ++Late; std::printf("        en retard (%s, %s) : %s\n", *Hero.Id, *Arena, *Name); }
			}
		}
	}
	BS_EQ("ennemis, boss, sons, effets et héros choisi : tous prêts avant chaque partie", Late, 0);
	int32 Forgotten = 0;
	for (const auto& One : BSLivrableFixture::Named)
	{
		const FString Name(One.Name);
		if (!Name.StartsWith(FBSPreloadRules::Root()) || Ever.Contains(Name) || Rules.IsOutsideRun(Name)) { continue; }
		++Forgotten;
		std::printf("        aucune partie ne charge %s (nommé par %s) : l'ajouter à prechargement.json\n", One.Name, One.Where);
	}
	BS_EQ("aucun asset nommé n'est oublié", Forgotten, 0);
	std::printf("        %d assets nommés, %d arènes, %d héros\n", Names.Num(), Arenas.Num(), Real.Num());
	BS_PASS;
}

BS_TEST(FBSCardArtAheadTest, "BestSlayer.Livrable.Cards.ArtAhead")
{
	using namespace BSPreloadPlanTestKit;
	const FBSFlatJson Art = FromFixture(BSLivrableFixture::CardArt);
	const TArray<FString> Ahead = BSRunHudArt::AllEmblems(Art);
	// Tout objet que la table peut illustrer, plus les cas de repli
	int32 Late = 0;
	const auto Check = [&](const FBSItemDef& Item) { if (!Ahead.Contains(BSRunHudArt::Emblem(Art, Item))) { ++Late; std::printf("        pas préparée : %s\n", *BSRunHudArt::Emblem(Art, Item)); } };
	FBSItemDef Plain;
	Check(Plain);
	for (const FBSFlatJson::FEntry& E : Art.Entries)
	{
		FBSItemDef Item;
		if (E.Key.StartsWith(TEXT("items."))) { Item.Id = E.Key.Mid(6, 99); Check(Item); }
		if (E.Key.StartsWith(TEXT("families."))) { Item.Family = E.Key.Mid(9, 99); Check(Item); }
		if (E.Key.StartsWith(TEXT("heroes.")))
		{
			Item.Hero = E.Key.Mid(7, 99);
			Check(Item);
			for (const TCHAR* Kit : {TEXT("attack"), TEXT("skill"), TEXT("ultimate"), TEXT("passive")}) { Item.Kit = Kit; Check(Item); }
		}
	}
	BS_EQ("aucune carte ne lit son image en s'ouvrant", Late, 0);
	BS_TRUE("la liste reste celle des cartes", Ahead.Num() > 50 && Ahead.Num() < 90);
	std::printf("        %d images de cartes prêtes avant la première offre\n", Ahead.Num());
	BS_PASS;
}

BS_TEST(FBSCardArtByModeTest, "BestSlayer.Livrable.Cards.ArtByMode")
{
	using namespace BSPreloadPlanTestKit;
	const FBSFlatJson Art = FromFixture(BSLivrableFixture::OwnArt);
	const FBSFlatJson Loot = FromFixture(BSLivrableFixture::Loot);
	const TArray<FString> Whole = BSRunHudArt::AllEmblems(Art, &Loot);
	const TArray<FString> Duel = BSRunHudArt::AllEmblems(Art, &Loot, BSRunHudArt::EFor::Duel);
	// Tous les mutateurs : aucun ne se lit pour la première fois à l'écran
	int32 Mutators = 0;
	for (const FBSFlatJson::FEntry& E : Art.Entries)
	{
		if (!E.Key.StartsWith(TEXT("mutators."))) { continue; }
		++Mutators;
		const FString Picture = BSCardArt::Mutator(Art, E.Key.Mid(9, 99));
		BS_TRUE("mutateur préparé", Whole.Contains(Picture));
		BS_FALSE("pas de mutateur en duel", Duel.Contains(Picture));
	}
	BS_TRUE("les mutateurs du jeu", Mutators > 20);
	for (const TCHAR* Hero : {TEXT("fantassin"), TEXT("severe"), TEXT("breche"), TEXT("demain_9")})
	{
		const TArray<FString> Run = BSRunHudArt::AllEmblems(Art, &Loot, BSRunHudArt::EFor::Run, FString(Hero));
		int32 Late = 0;
		for (int32 I = 0; I < Loot.ArrayNum(TEXT("items")); ++I)
		{
			const FString Row = FBSFlatJson::Key(TEXT("items"), I);
			FBSItemDef Item;
			Item.Id = Loot.TextOr(FBSFlatJson::Key(Row, FString(TEXT("id"))), FString());
			Item.Hero = Loot.TextOr(FBSFlatJson::Key(Row, FString(TEXT("hero"))), FString());
			Item.Emblem = Loot.TextOr(FBSFlatJson::Key(Row, FString(TEXT("emblem"))), FString());
			if ((Item.Hero.IsEmpty() || Item.Hero == FString(Hero)) && !Run.Contains(BSRunHudArt::Emblem(Art, Item))) { ++Late; }
		}
		BS_EQ("toute carte de ce héros est prête", Late, 0);
		BS_TRUE("les autres héros et le PvP n'occupent pas la mémoire", Run.Num() * 10 < Whole.Num() * 7);
		std::printf("        %s : %d images sur %d\n", *FString(Hero), Run.Num(), Whole.Num());
	}
	BS_PASS;
}
#endif
