// Tests d'Items/ : budget, Uniques, transformations, renforts, forge, inventaire, contre les vraies données et le vrai Godot.
// Unreal : UnrealEditor-Cmd.exe "<abs>/BestSlayer.uproject" -ExecCmds="Automation RunTests BestSlayer.Items; Quit" -unattended -nullrhi
// Cloud (logique pure, sans Unreal) : bash unreal/tools/cloud-tests/run.sh items

#include "../../Tests/BSTestMacros.h"
#include "Core/BSLangue.h"

#if defined(BS_CLOUD_TESTS) || WITH_DEV_AUTOMATION_TESTS

#include "BSItemsGodotGolden.h"
#include "BSItemsTestData.h"
#include "Progression/BSProgressionNum.h"

#include <cmath>

namespace BSItemsTestUtil
{
	/** « 1.20 », comme le « %.2f » du script de référence. */
	inline FString Hundredths(double V)
	{
		const int32 Cents = BSProgressionNum::Round(std::fabs(V) * 100.0);
		return FString(V < 0.0 ? TEXT("-") : TEXT("")) + FString::FromInt(Cents / 100) + TEXT(".")
			+ FString::FromInt(Cents / 10 % 10) + FString::FromInt(Cents % 10);
	}

	inline FString StatsText(const TArray<FBSItemStat>& Stats)
	{
		FString Out;
		for (const FBSItemStat& S : Stats) { Out = Out + S.Key + TEXT("=") + Hundredths(S.Value) + TEXT(";"); }
		return Out;
	}

	inline FString Join(const TArray<FString>& Parts, const TCHAR* Separator)
	{
		FString Out;
		for (int32 i = 0; i < Parts.Num(); ++i) { Out = i == 0 ? Parts[i] : Out + Separator + Parts[i]; }
		return Out;
	}

	inline FString OneLine(const FString& Text)
	{
		FString Out;
		int32 From = 0;
		for (int32 i = 0; i <= Text.Len(); ++i)
		{
			if (i == Text.Len() || (*Text)[i] == TEXT('\n'))
			{
				Out = (From == 0 ? Out : Out + TEXT("/")) + Text.Mid(From, i - From);
				From = i + 1;
			}
		}
		return Out;
	}

	inline FBSItemDef Simple(const TCHAR* Id, const TCHAR* Family, const TCHAR* Hero = TEXT(""), const TCHAR* Kit = TEXT(""))
	{
		FBSItemDef D;
		D.Id = Id;
		D.Rarity = TEXT("commun");
		D.Family = Family;
		D.Hero = Hero;
		D.Kit = Kit;
		return D;
	}

	/** Une partie de forge : portefeuille, stats, inventaire et forge d'un héros. */
	struct FShop
	{
		BSItemsTestData::FShipped Shipped;
		FBSWallet Wallet;
		FBSHeroStats Stats;
		FBSHeroInventory Items;
		FBSWeaponForge Forge;
		FBSForgeAccess Open;
		FString Hero;

		explicit FShop(const TCHAR* InHero)
			: Wallet(Shipped.WalletConfig), Stats(Shipped.FreshStats()), Forge(Shipped.Data.Forge, Shipped.Data.StatMap, Wallet), Hero(InHero)
		{
			Items.Configure(Shipped.Data.StatMap, Shipped.Data.Transformations, Hero);
		}
		void Rich()
		{
			for (const TCHAR* Id : {TEXT("gold"), TEXT("ferrite"), TEXT("bones"), TEXT("sap")}) { Wallet.SetAmount(Id, 9999); }
		}
		EBSForgeRefusal Buy(const FString& Action) { return Forge.Buy(Action, Open, Hero, Stats); }
		FString Track(int32 Index) const { return Forge.GetConfig().FindHero(Hero)->Tracks[Index].Action(); }
	};
}

BS_TEST(FBSItemsDataLoad, "BestSlayer.Items.Data.LoadsShippedFiles")
{
	const BSItemsTestData::FShipped S;
	BS_EQ("aucune erreur de données", S.Errors.Num(), 0);
	BS_EQ("6 familles", S.Data.Transformations.Families.Num(), 6);
	BS_EQ("4 éveils", S.Data.Transformations.Awakenings.Num(), 4);
	BS_EQ("4 héros à la forge", S.Data.Forge.Heroes.Num(), 4);
	BS_EQ("10 renforts", S.Data.Forge.Enchants.List.Num(), 10);
	BS_TRUE("couleur lue dans les données", S.Data.Effects.Color(TEXT("kill_burst")) == TEXT("#ff7a1f"));

	BS_EQ("6 raretés ont leur retour de prise", S.Data.PickupFx.Num(), 6);
	for (const FBSItemDef& Item : S.Data.Catalog.Items) { BS_TRUE("retour de prise", S.Data.FindPickupFx(Item.Rarity) != nullptr); }

	// Chaque stat d'objet, de transformation, de voie, de mutation et de renfort existe vraiment sur le héros
	FBSHeroStats Stats = S.FreshStats();
	TArray<FString> Unknown;
	for (const FBSItemDef& Item : S.Data.Catalog.Items) { S.Data.StatMap.Apply(Stats, Item.Stats, TEXT("t"), 1, &Unknown); }
	for (const FBSTransformationDef& T : S.Data.Transformations.Families) { S.Data.StatMap.Apply(Stats, T.Stats, TEXT("t"), 1, &Unknown); }
	for (const FBSTransformationDef& T : S.Data.Transformations.Awakenings) { S.Data.StatMap.Apply(Stats, T.Stats, TEXT("t"), 1, &Unknown); }
	for (const FBSForgeHero& H : S.Data.Forge.Heroes)
	{
		for (const FBSForgeTrack& T : H.Tracks) { S.Data.StatMap.Apply(Stats, T.Stats, TEXT("t"), 1, &Unknown); }
	}
	for (const FBSForgeMutation& M : S.Data.Forge.Mutations) { S.Data.StatMap.Apply(Stats, M.Stats, TEXT("t"), 1, &Unknown); }
	for (const FBSEnchantDef& E : S.Data.Forge.Enchants.List) { S.Data.StatMap.Apply(Stats, E.Stats, TEXT("t"), 1, &Unknown); }
	BS_EQ("aucune stat inconnue", Unknown.Num(), 0);
	BS_PASS;
}

BS_TEST(FBSItemsDataMissing, "BestSlayer.Items.Data.NamesMissingKeys")
{
	const FBSFlatJson Empty;
	FBSItemsData Data;
	TArray<FString> Errors;
	BS_FALSE("fichiers vides refusés", Data.Load(Empty, Empty, Empty, Errors));
	bool bNamed = false;
	for (const FString& E : Errors) { bNamed = bNamed || E.Contains(TEXT("special_params.kill_burst.radius")); }
	BS_TRUE("la clé absente est nommée", bNamed);
	BS_PASS;
}

BS_TEST(FBSItemsBudgetGolden, "BestSlayer.Items.Budget.MatchesGodot")
{
	const BSItemsTestData::FShipped S;
	int32 Count = 0;
	for (const BSItemsGodotGolden::FBudgetLine& G : BSItemsGodotGolden::Budgets)
	{
		const FBSItemDef Item = S.Item(G.Id);
		BS_TRUE("objet connu", Item.IsValid());
		BS_NEAR("points", S.Data.Budget.Points(Item), G.Points, 2e-6);
		BS_NEAR("écart", S.Data.Budget.Deviation(Item), G.Deviation, 2e-6);
		BS_EQ("dans le budget", S.Data.Budget.WithinBudget(Item), G.bWithin);
		++Count;
	}
	BS_EQ("tout le catalogue comparé", Count, S.Data.Catalog.Items.Num());
	BS_PASS;
}

BS_TEST(FBSItemsBudgetRules, "BestSlayer.Items.Budget.PointRules")
{
	const BSItemsTestData::FShipped S;
	const FBSItemBudget& B = S.Data.Budget;
	BS_NEAR("0,15 de dégâts = 1 point", B.StatPoints(TEXT("damage_mult"), 0.15), 1.0, 1e-9);
	BS_NEAR("recharge × 0,8 = un gain de 2", B.StatPoints(TEXT("skill_cooldown_mult_x"), 0.8), 2.0, 1e-9);
	BS_NEAR("malus compté à moitié", B.StatPoints(TEXT("damage_mult"), -0.15), -0.5, 1e-9);
	BS_NEAR("clé inconnue", B.StatPoints(TEXT("inconnue"), 5.0), 0.0, 1e-9);
	BS_NEAR("inverse de la couche mult", B.StatPoints(TEXT("max_health_x"), B.MultForPoints(TEXT("max_health_x"), 3.0)), 3.0, 1e-9);
	BS_PASS;
}

BS_TEST(FBSItemsUniqueGolden, "BestSlayer.Items.Unique.MatchesGodot")
{
	const BSItemsTestData::FShipped S;
	FBSGameRng Rng;
	FBSUniqueState State;
	FString Hero;
	int32 Seed = -1;
	int32 Count = 0;
	for (const BSItemsGodotGolden::FUniqueLine& G : BSItemsGodotGolden::Uniques)
	{
		if (!(Hero == G.Hero) || Seed != G.Seed)
		{
			Hero = G.Hero;
			Seed = G.Seed;
			Rng.SetSeed(static_cast<uint64>(Seed));
			State = FBSUniqueState();
		}
		const FBSItemDef U = S.Data.Uniques.Next(Rng, 1, State, Hero, TArray<FString>());
		BS_TRUE("identifiant", U.Id == G.Id);
		BS_TRUE("nom", U.Name == G.Name);
		BS_TRUE("effet", U.Special == G.Special);
		BS_TRUE("stats", BSItemsTestUtil::StatsText(U.Stats) == G.Stats);
		BS_EQ("budget", U.Budget, G.Budget);
		BS_TRUE("description", BSItemsTestUtil::OneLine(U.Description) == G.Description);
		BS_TRUE("jamais au-dessus du budget", S.Data.Budget.Points(U) <= U.Budget + 1e-6);
		++Count;
	}
	BS_EQ("références lues", Count, 166);
	BS_PASS;
}

BS_TEST(FBSItemsUniqueRules, "BestSlayer.Items.Unique.BlockedEffectsAndNames")
{
	const BSItemsTestData::FShipped S;
	FBSGameRng Rng(5);
	FBSUniqueState State;
	TArray<FString> Blocked;
	Blocked.Add(TEXT("unique_guard_burst"));
	const FBSItemDef Bare = S.Data.Uniques.Next(Rng, 2, State, TEXT("breche"), Blocked);
	BS_TRUE("effet déjà au maximum : aucun effet", Bare.Special.IsEmpty());
	BS_EQ("deux stats quand même", Bare.Stats.Num(), 2);
	BS_FALSE("deux stats différentes", S.Data.StatMap.StatOf(Bare.Stats[0].Key) == S.Data.StatMap.StatOf(Bare.Stats[1].Key));
	BS_TRUE("élision", FBSUniqueGenerator::ComposeName(TEXT("Lame"), TEXT("Étoile")) == TEXT("Lame d'Étoile"));
	BS_TRUE("h muet", FBSUniqueGenerator::ComposeName(TEXT("Lame"), TEXT("Hélios")) == TEXT("Lame d'Hélios"));
	BS_TRUE("du", FBSUniqueGenerator::ComposeName(TEXT("Lame"), TEXT("le Forgeron")) == TEXT("Lame du Forgeron"));
	BS_TRUE("des", FBSUniqueGenerator::ComposeName(TEXT("Lame"), TEXT("les Cendres")) == TEXT("Lame des Cendres"));
	BS_TRUE("de", FBSUniqueGenerator::ComposeName(TEXT("Lame"), TEXT("la Faille")) == TEXT("Lame de la Faille"));
	BS_PASS;
}

BS_TEST(FBSItemsTransfoFamilies, "BestSlayer.Items.Transformations.FamilyAndAwakening")
{
	using BSItemsTestUtil::Simple;
	const BSItemsTestData::FShipped S;
	FBSHeroStats Stats = S.FreshStats();
	FBSHeroInventory Inv;
	Inv.Configure(S.Data.StatMap, S.Data.Transformations, TEXT("fantassin"));
	const float ArmorBefore = Stats.Get(TEXT("armor"));
	BS_EQ("1er exemplaire", Inv.Add(Simple(TEXT("a"), TEXT("armure")), Stats).Gained.Num(), 0);
	BS_TRUE("carte à 2/3", BSLangue::Show(Inv.CardProgress(Simple(TEXT("a"), TEXT("armure"))).Text) == TEXT("Armure 2/3 → Bastion"));
	Inv.Add(Simple(TEXT("b"), TEXT("armure")), Stats);
	const FBSTransformationProgress Last = Inv.CardProgress(Simple(TEXT("a"), TEXT("armure")));
	BS_TRUE("carte qui déclenche", BSLangue::Show(Last.Text) == TEXT("Armure 3/3 → TRANSFORMATION : Bastion !") && Last.bCompletes);
	const FBSItemPickup Third = Inv.Add(Simple(TEXT("a"), TEXT("armure")), Stats);
	BS_EQ("gagnée au 3e", Third.Gained.Num(), 1);
	BS_NEAR("ses stats sont posées", Stats.Get(TEXT("armor")) - ArmorBefore, 10.0, 1e-4);
	BS_EQ("son effet est porté", Inv.Specials().Count(TEXT("bulwark_pulse")), 1);
	BS_EQ("une seule fois par partie", Inv.Add(Simple(TEXT("a"), TEXT("armure")), Stats).Gained.Num(), 0);
	BS_TRUE("carte déjà gagnée", BSLangue::Show(Inv.CardProgress(Simple(TEXT("a"), TEXT("armure"))).Text) == TEXT("Bastion ✓"));

	// Éveil : trois augments différents de CE héros
	const TCHAR* H = TEXT("fantassin");
	Inv.Add(Simple(TEXT("k1"), TEXT("blade_count"), H, TEXT("skill")), Stats);
	Inv.Add(Simple(TEXT("k1"), TEXT("blade_count"), H, TEXT("skill")), Stats);
	Inv.Add(Simple(TEXT("k9"), TEXT("ram"), TEXT("breche"), TEXT("attack")), Stats);
	BS_EQ("doublons et autres héros ignorés", FBSTransformations::KitCount(Inv.Picked(), H), 1);
	Inv.Add(Simple(TEXT("k2"), TEXT("x"), H, TEXT("skill")), Stats);
	BS_FALSE("un doublon ne promet pas l'Éveil", Inv.CardProgress(Simple(TEXT("k1"), TEXT("x"), H, TEXT("skill"))).bCompletes);
	BS_TRUE("un nouvel augment le promet", Inv.CardProgress(Simple(TEXT("k3"), TEXT("x"), H, TEXT("skill"))).bCompletes);
	const FBSItemPickup Awake = Inv.Add(Simple(TEXT("k3"), TEXT("x"), H, TEXT("skill")), Stats);
	BS_TRUE("Éveil gagné", Awake.Gained.Num() == 1 && Awake.Gained[0].Id == TEXT("lame_de_l_aube"));
	BS_TRUE("objet sans famille : rien à écrire", Inv.CardProgress(Simple(TEXT("z"), TEXT(""))).Text.IsEmpty());
	BS_PASS;
}

BS_TEST(FBSItemsInventoryRestore, "BestSlayer.Items.Inventory.ClearAndRestore")
{
	const BSItemsTestData::FShipped S;
	const FBSHeroStats Fresh = S.FreshStats();
	FBSHeroStats Stats = Fresh;
	FBSHeroInventory Inv;
	Inv.Configure(S.Data.StatMap, S.Data.Transformations, TEXT("severe"));
	for (int32 i = 0; i < 3; ++i) { Inv.Add(S.Item(TEXT("coeur_robuste")), Stats); }
	Inv.Add(S.Item(TEXT("lame_aiguisee")), Stats);
	const float Health = Stats.Get(TEXT("max_health"));
	const float Damage = Stats.Get(TEXT("damage_mult"));
	BS_NEAR("3 × 20 PV + Colosse", Health - Fresh.Get(TEXT("max_health")), 90.0, 1e-3);
	BS_NEAR("taille du Colosse", Inv.BodyScale(), 1.06, 1e-5);
	BS_EQ("3 exemplaires", Inv.Counts().Count(TEXT("coeur_robuste")), 3);

	Inv.Restore(Inv.Picked(), Stats);
	BS_NEAR("reprise : mêmes PV", Stats.Get(TEXT("max_health")), Health, 1e-4);
	BS_NEAR("reprise : mêmes dégâts", Stats.Get(TEXT("damage_mult")), Damage, 1e-6);
	BS_NEAR("reprise : même taille", Inv.BodyScale(), 1.06, 1e-5);
	BS_EQ("reprise : une transformation", Inv.Transformations().Num(), 1);

	// Progression/ a déjà posé les stats des objets : même total, jamais deux fois
	FBSHeroStats Shared = Fresh;
	FBSHeroInventory Late;
	Late.Configure(S.Data.StatMap, S.Data.Transformations, TEXT("severe"));
	for (const FBSItemDef& Item : Inv.Picked())
	{
		S.Data.StatMap.Apply(Shared, Item.Stats, FBSHeroInventory::Source(Item.Id));
		Late.Add(Item, Shared, true);
	}
	BS_NEAR("stats déjà posées : mêmes PV", Shared.Get(TEXT("max_health")), Health, 1e-4);
	BS_NEAR("stats déjà posées : mêmes dégâts", Shared.Get(TEXT("damage_mult")), Damage, 1e-6);

	Inv.Clear(Stats);
	BS_NEAR("vidé : PV de départ", Stats.Get(TEXT("max_health")), Fresh.Get(TEXT("max_health")), 1e-4);
	BS_EQ("vidé : aucun effet", Inv.Specials().Count(TEXT("vampire_kill")), 0);
	BS_NEAR("PV max qui monte : PV rendus", FBSItemStatMap::HealthAfterMaxChange(50.f, 100.f, 120.f), 70.0, 1e-5);
	BS_NEAR("PV max qui baisse : plafonnés", FBSItemStatMap::HealthAfterMaxChange(100.f, 120.f, 80.f), 80.0, 1e-5);
	BS_PASS;
}

BS_TEST(FBSItemsEnchantGolden, "BestSlayer.Items.Enchant.DrawMatchesGodot")
{
	const BSItemsTestData::FShipped S;
	const FBSEnchantments& E = S.Data.Forge.Enchants;
	for (const BSItemsGodotGolden::FEnchantLine& G : BSItemsGodotGolden::Enchants)
	{
		FBSGameRng Rng(static_cast<uint64>(G.Seed));
		BS_TRUE("1er tirage", BSItemsTestUtil::Join(E.Draw(Rng, TEXT("")), TEXT(",")) == G.First);
		BS_TRUE("2e tirage", BSItemsTestUtil::Join(E.Draw(Rng, TEXT("inconnue")), TEXT(",")) == G.Second);
	}
	FBSGameRng Rng(9);
	const uint64 Before = Rng.GetState();
	BS_TRUE("famille : ordre des données", BSItemsTestUtil::Join(E.Draw(Rng, TEXT("puissance")), TEXT(",")) == TEXT("fil_astre,oeil_faille,braise"));
	BS_TRUE("famille : aucun tirage", Rng.GetState() == Before);
	BS_PASS;
}

BS_TEST(FBSItemsForgeGolden, "BestSlayer.Items.Forge.MatchesGodot")
{
	const BSItemsTestData::FShipped S;
	for (const BSItemsGodotGolden::FCostLine& G : BSItemsGodotGolden::Costs)
	{
		const TArray<FBSResourceAmount> Cost = S.Data.Forge.RankCost(G.Rank);
		BS_EQ("or", BSResources::Get(Cost, TEXT("gold")), G.Gold);
		BS_EQ("ferrite", BSResources::Get(Cost, TEXT("ferrite")), G.Ferrite);
	}
	for (const TCHAR* Hero : {TEXT("fantassin"), TEXT("breche"), TEXT("severe"), TEXT("demain_9")})
	{
		BSItemsTestUtil::FShop Shop(Hero);
		Shop.Wallet.SetAmount(TEXT("gold"), 9999);
		Shop.Wallet.SetAmount(TEXT("ferrite"), 99);
		Shop.Wallet.SetAmount(TEXT("bones"), 99);
		for (int32 i = 0; i < 3; ++i) { BS_TRUE("voie achetée", Shop.Buy(Shop.Track(i)) == EBSForgeRefusal::None); }
		BS_TRUE("1re mutation", Shop.Buy(TEXT("tranchant")) == EBSForgeRefusal::None);
		BS_TRUE("4e rang", Shop.Buy(Shop.Track(0)) == EBSForgeRefusal::None);
		BS_TRUE("2e mutation", Shop.Buy(TEXT("resonance")) == EBSForgeRefusal::None);
		FBSForgeSnapshot Saved = Shop.Forge.Snapshot();
		Saved.Enchants.Add({TEXT("lame_aiguisee"), TEXT("braise"), TEXT("commun")});
		Saved.Enchants.Add({TEXT("x"), TEXT("seve_vive"), TEXT("rare")});
		Shop.Forge.Restore(Saved);
		Shop.Forge.Apply(Shop.Stats, Hero);
		Shop.Forge.Apply(Shop.Stats, Hero);
		for (const BSItemsGodotGolden::FForgeLine& G : BSItemsGodotGolden::Forges)
		{
			if (!(FString(G.Hero) == Hero)) { continue; }
			BS_EQ("rang de l'arme", Shop.Forge.WeaponRank(), G.Rank);
			BS_EQ("or restant", Shop.Wallet.Amount(TEXT("gold")), G.Gold);
			BS_EQ("ferrite restante", Shop.Wallet.Amount(TEXT("ferrite")), G.Ferrite);
			BS_EQ("os restants", Shop.Wallet.Amount(TEXT("bones")), G.Bones);
			BS_NEAR("stat du héros", Shop.Stats.Get(G.Stat), G.Value, 2e-5);
		}
	}
	BS_PASS;
}

BS_TEST(FBSItemsForgeRefusals, "BestSlayer.Items.Forge.RefusalsAndCaps")
{
	BSItemsTestUtil::FShop Shop(TEXT("fantassin"));
	BS_TRUE("inconnu", Shop.Buy(TEXT("track:croissant")) == EBSForgeRefusal::Unknown);
	BS_TRUE("mutation avant le rang 2", Shop.Buy(TEXT("tranchant")) == EBSForgeRefusal::RankRequired);
	BS_TRUE("texte du rang", Shop.Forge.RefusalText(EBSForgeRefusal::RankRequired, {}) == TEXT("Arme +2 requise"));
	BS_TRUE("1er rang avec la dotation de départ", Shop.Buy(Shop.Track(0)) == EBSForgeRefusal::None);
	BS_TRUE("plus un sou", Shop.Buy(Shop.Track(0)) == EBSForgeRefusal::Cost);
	BS_TRUE("le manque est chiffré", Shop.Forge.RefusalText(EBSForgeRefusal::Cost, Shop.Forge.CostOf(Shop.Track(0))) == TEXT("Il manque 56 or et 2 ferrite"));
	BS_EQ("un refus ne coûte rien", Shop.Forge.WeaponRank(), 1);

	Shop.Rich();
	Shop.Buy(Shop.Track(0));
	Shop.Buy(Shop.Track(0));
	BS_TRUE("voie pleine", Shop.Buy(Shop.Track(0)) == EBSForgeRefusal::TrackMax);
	Shop.Buy(TEXT("tranchant"));
	BS_TRUE("mutation déjà active", Shop.Buy(TEXT("tranchant")) == EBSForgeRefusal::MutationActive);
	BS_TRUE("2e mutation au rang 4", Shop.Buy(TEXT("resonance")) == EBSForgeRefusal::RankRequired);
	for (int32 i = 0; i < 3; ++i) { Shop.Buy(Shop.Track(1)); }
	Shop.Wallet.SetAmount(TEXT("gold"), 9999);
	Shop.Buy(Shop.Track(2));
	BS_EQ("rang maximal", Shop.Forge.WeaponRank(), 7);
	BS_TRUE("arme pleine", Shop.Buy(Shop.Track(2)) == EBSForgeRefusal::MaxRank);

	FBSForgeAccess Closed = Shop.Open;
	Closed.bBetweenWaves = false;
	BS_TRUE("fermée pendant une vague", Shop.Forge.Buy(TEXT("resonance"), Closed, Shop.Hero, Shop.Stats) == EBSForgeRefusal::Unavailable);
	Closed = Shop.Open;
	Closed.bOfferOpen = true;
	BS_FALSE("solo : une offre ouverte ferme la forge", Closed.IsOpen());
	Closed.bSolo = false;
	BS_TRUE("coop : non", Closed.IsOpen());

	// Une stat au plafond : l'achat ne changerait rien
	Shop.Stats.AddModifier(TEXT("skill_cooldown_mult"), EBSStatLayer::Mult, 0.01f, TEXT("test"));
	BS_TRUE("recharge au plancher : sans effet", Shop.Buy(TEXT("resonance")) == EBSForgeRefusal::NoEffect);
	BS_PASS;
}

BS_TEST(FBSItemsForgeEnchant, "BestSlayer.Items.Forge.EnchantFlow")
{
	BSItemsTestUtil::FShop Shop(TEXT("fantassin"));
	FBSGameRng Rng(3);
	const FString Heart = TEXT("coeur_robuste");
	BS_EQ("pouvoir non détenu : rien", Shop.Forge.EnchantChoices(Heart, Shop.Items, &Rng).Num(), 0);
	Shop.Items.Add(Shop.Shipped.Item(TEXT("coeur_robuste")), Shop.Stats);
	Shop.Items.Add(Shop.Shipped.Item(TEXT("bottes_legeres")), Shop.Stats);
	BS_TRUE("pas encore proposé", Shop.Forge.EnchantRefusal(Heart, TEXT("seve_vive"), Shop.Open, Shop.Items) == EBSForgeRefusal::EnchantNotOffered);
	BS_TRUE("propositions de la famille", BSItemsTestUtil::Join(Shop.Forge.EnchantChoices(Heart, Shop.Items, &Rng), TEXT(",")) == TEXT("seve_vive,acier_rouille,vif_argent"));
	const FString Boots = BSItemsTestUtil::Join(Shop.Forge.EnchantChoices(TEXT("bottes_legeres"), Shop.Items, &Rng), TEXT(","));
	const uint64 After = Rng.GetState();
	BS_TRUE("rouvrir ne relance pas", BSItemsTestUtil::Join(Shop.Forge.EnchantChoices(TEXT("bottes_legeres"), Shop.Items, &Rng), TEXT(",")) == Boots);
	BS_TRUE("aucun tirage de plus", Rng.GetState() == After);
	BS_TRUE("sans sève", Shop.Forge.BuyEnchant(Heart, TEXT("seve_vive"), Shop.Open, Shop.Items, Shop.Stats) == EBSForgeRefusal::Cost);

	Shop.Rich();
	const float Before = Shop.Stats.Get(TEXT("max_health"));
	const int32 Sap = Shop.Wallet.Amount(TEXT("sap"));
	BS_TRUE("posé", Shop.Forge.BuyEnchant(Heart, TEXT("seve_vive"), Shop.Open, Shop.Items, Shop.Stats) == EBSForgeRefusal::None);
	BS_NEAR("+25 PV", Shop.Stats.Get(TEXT("max_health")) - Before, 25.0, 1e-3);
	BS_EQ("une sève", Sap - Shop.Wallet.Amount(TEXT("sap")), 1);
	BS_TRUE("un seul par pouvoir", Shop.Forge.BuyEnchant(Heart, TEXT("seve_vive"), Shop.Open, Shop.Items, Shop.Stats) == EBSForgeRefusal::Enchanted);
	BS_EQ("plus de proposition", Shop.Forge.EnchantChoices(Heart, Shop.Items, &Rng).Num(), 0);
	Shop.Buy(Shop.Track(0));
	BS_NEAR("un achat ne repose pas le bonus", Shop.Stats.Get(TEXT("max_health")) - Before, 25.0, 1e-3);

	const TArray<FBSForgeItemRow> Rows = Shop.Forge.EnchantRows(Shop.Items);
	BS_EQ("deux pouvoirs listés", Rows.Num(), 2);
	BS_TRUE("bonus affiché", Rows[0].EnchantLabel == TEXT("Plus de PV") && Rows[1].EnchantId.IsEmpty());

	// Suspension : bonus et propositions gardés, données inconnues écartées
	FBSForgeSnapshot Saved = Shop.Forge.Snapshot();
	Saved.Enchants.Add({TEXT("vieux"), TEXT("bonus_disparu"), TEXT("commun")});
	Saved.Mutations.Add(TEXT("mutation_disparue"));
	Saved.Tracks.Add({TEXT("lame"), 40});
	Shop.Forge.Restore(Saved);
	BS_EQ("rangs bornés", Shop.Forge.WeaponRank(), 7);
	BS_TRUE("bonus gardé", Shop.Forge.FindEnchant(Heart) != nullptr);
	BS_TRUE("bonus disparu écarté", Shop.Forge.FindEnchant(TEXT("vieux")) == nullptr);
	BS_EQ("mutation disparue écartée", Shop.Forge.Mutations().Num(), 0);
	BS_TRUE("proposition gardée", BSItemsTestUtil::Join(Shop.Forge.EnchantChoices(TEXT("bottes_legeres"), Shop.Items, nullptr), TEXT(",")) == Boots);
	BS_PASS;
}

#endif
