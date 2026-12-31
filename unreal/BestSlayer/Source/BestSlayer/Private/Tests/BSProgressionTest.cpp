// Tests de Progression/ (hasard, objets, offres, XP, portefeuille, butin, mutateurs, partie complète).
// Cloud : bash unreal/tools/cloud-tests/run.sh progression. PC : BestSlayer.Progression.*
#include "BSTestMacros.h"
#include "Core/BSLangue.h"

#if defined(BS_CLOUD_TESTS) || WITH_DEV_AUTOMATION_TESTS

#include "BSProgressionGolden.h"
#include "Progression/BSPickupLook.h"
#include "Progression/BSPickupMath.h"
#include "Progression/BSProgressionNum.h"
#include "Progression/BSRunProgression.h"

#ifdef BS_CLOUD_TESTS
#include "BSProgressionJsonFixture.h"
#else
#include "Hero/Common/BSFlatJsonLoader.h"
#endif

// L'expression vérifiée sert de libellé
#define BSP_EQ(A, B) BS_EQ(#A, A, B)
#define BSP_NEAR(A, B, Tol) BS_NEAR(#A, A, B, Tol)
#define BSP_TRUE(X) BS_TRUE(#X, X)
#define BSP_FALSE(X) BS_FALSE(#X, X)

namespace BSProgressionTestUtil
{
	/** Dix-millièmes → « 1.2727 ». */
	FString FourDecimals(int32 TenThousandths)
	{
		const int32 Low = TenThousandths % 10000;
		const TCHAR* Zeros = Low < 10 ? TEXT("000") : (Low < 100 ? TEXT("00") : (Low < 1000 ? TEXT("0") : TEXT("")));
		return FString::FromInt(TenThousandths / 10000) + TEXT(".") + Zeros + FString::FromInt(Low);
	}

	FBSFlatJson Read(const char* File)
	{
		FBSFlatJson Out;
#ifdef BS_CLOUD_TESTS
		for (const auto& E : BSProgressionJsonFixture::Entries)
		{
			if (FString(E.File) == FString(File))
			{
				if (E.Text) { Out.AddText(E.Key, E.Text); } else { Out.AddNumber(E.Key, E.Number); }
			}
		}
#else
		TArray<FString> Errors;
		BSFlatJsonLoader::LoadDataFile(FString(ANSI_TO_TCHAR(File)), Out, Errors);
#endif
		return Out;
	}

	/** Vraies données du jeu, lues une fois. */
	const FBSProgressionData& Data()
	{
		static FBSProgressionData D;
		static bool bLoaded = false;
		if (!bLoaded)
		{
			TArray<FString> Errors;
			bLoaded = D.Load(Read("loot_items.json"), Read("progression.json"), Read("currencies.json"), Read("mutators.json"),
				Read("stats.json"), Errors);
		}
		return D;
	}

	FBSHeroStats Stats()
	{
		FBSHeroStats S;
		S.LoadCatalog(Data().Stats);
		return S;
	}

	/** Unique d'essai : le vrai générateur vient d'Items/. */
	FBSItemDef FakeUnique(FBSGameRng&, const FBSUniqueRequest& R, TArray<FString>& Used)
	{
		FBSItemDef U;
		U.Id = FString(TEXT("unique:")) + FString::FromInt(R.Slot) + TEXT(":") + FString::FromInt(R.Number);
		U.Rarity = TEXT("unique");
		U.MaxStacks = 1;
		Used.Add(U.Id);
		return U;
	}

	FString Ids(const TArray<FBSItemDef>& Cards)
	{
		FString Out;
		for (const FBSItemDef& C : Cards) { Out = Out.IsEmpty() ? C.Id : Out + TEXT(",") + C.Id; }
		return Out;
	}

	FBSItemDef Item(const FString& Id, const FString& Rarity, const FString& Family = FString(), int32 MaxStacks = 0)
	{
		FBSItemDef I;
		I.Id = Id;
		I.Rarity = Rarity;
		I.Family = Family;
		I.MaxStacks = MaxStacks;
		return I;
	}

	FBSResourceAmount Res(const FString& Id, int32 Amount)
	{
		FBSResourceAmount R;
		R.Id = Id;
		R.Amount = Amount;
		return R;
	}
}

BS_TEST(FBSProgressionDataTest, "BestSlayer.Progression.RealDataLoads")
{
	using namespace BSProgressionTestUtil;
	FBSProgressionData D;
	TArray<FString> Errors;
	const bool bOk = D.Load(Read("loot_items.json"), Read("progression.json"), Read("currencies.json"), Read("mutators.json"), Read("stats.json"), Errors);
	BSP_TRUE(bOk);
	BSP_EQ(Errors.Num(), 0);
	BSP_TRUE(D.Items.Items.Num() > 50);
	BSP_EQ(D.Items.Rarities.Num(), 6);
	BSP_EQ(D.Wallet.Resources.Num(), 6);
	BSP_EQ(D.Mutators.Mutators.Num(), 5);
	// Chaque stat d'objet vise une vraie stat : une carte ne peut pas être sans effet par faute de frappe
	const FBSHeroStats S = Stats();
	for (const FBSItemDef& I : D.Items.Items)
	{
		for (const FBSItemStat& St : I.Stats) { BSP_TRUE(S.Has(BSStatTools::TargetStat(D.Stats, St.Key))); }
	}
	// Fichier vide : des erreurs nommées, jamais un plantage
	FBSProgressionData Bad;
	TArray<FString> BadErrors;
	BSP_FALSE(Bad.Load(FBSFlatJson(), FBSFlatJson(), FBSFlatJson(), FBSFlatJson(), FBSFlatJson(), BadErrors));
	BSP_TRUE(BadErrors.Num() >= 5);
	BS_PASS;
}

BS_TEST(FBSProgressionRngTest, "BestSlayer.Progression.RngMatchesGodot")
{
	FBSGameRng R(12345);
	BSP_TRUE(R.Next() == 1321476956u);
	BSP_TRUE(R.Next() == 17539747u);
	BSP_TRUE(R.Next() == 3348728241u);
	BSP_TRUE(FBSRngStreams::DeriveSeed(42, TEXT("loot"), 1) == static_cast<uint64>(-7067540130081286209LL));
	BSP_TRUE(FBSRngStreams::DeriveSeed(static_cast<uint64>(-7), TEXT("mutators"), 0) == static_cast<uint64>(-1174054109636759346LL));
	// Aucun flux hors partie, sans autorité, de nom inconnu ou d'emplacement invalide
	FBSRngStreams S;
	BSP_TRUE(S.Stream(TEXT("arena")) == nullptr);
	S.BeginMatch(1);
	BSP_TRUE(S.Stream(TEXT("arena")) != nullptr);
	BSP_TRUE(S.Stream(TEXT("inconnu")) == nullptr);
	BSP_TRUE(S.Stream(TEXT("loot:11")) == nullptr);
	S.SetAuthority(false);
	BSP_TRUE(S.Stream(TEXT("arena")) == nullptr);
	BS_PASS;
}

BS_TEST(FBSProgressionRngSnapshotTest, "BestSlayer.Progression.RngSnapshotResumes")
{
	FBSRngStreams A;
	A.BeginMatch(9);
	A.Stream(TEXT("loot"), 2)->Next();
	const FBSRngSnapshot Snap = A.Snapshot();
	const uint32 Next = A.Stream(TEXT("loot"), 2)->Next();
	FBSRngStreams B;
	B.Restore(Snap);
	BSP_TRUE(B.Stream(TEXT("loot"), 2)->Next() == Next);
	// Un flux ne décale jamais l'autre
	FBSRngStreams C;
	C.BeginMatch(9);
	for (int32 i = 0; i < 50; ++i) { C.Stream(TEXT("drops"), 1)->Next(); }
	C.Stream(TEXT("loot"), 2)->Next();
	BSP_TRUE(C.Stream(TEXT("loot"), 2)->Next() == Next);
	BS_PASS;
}

BS_TEST(FBSProgressionGoldenRunsTest, "BestSlayer.Progression.GoldenRuns")
{
	using namespace BSProgressionTestUtil;
	// 16 parties de 24 offres : mêmes cartes, dans le même ordre, que le vrai Godot (règle : progression.golden.gd)
	for (const BSProgressionGolden::FRun& G : BSProgressionGolden::Runs)
	{
		FBSHeroStats S = Stats();
		if (G.Seed == 42) { S.AddModifier(TEXT("luck"), EBSStatLayer::Flat, 0.3f, TEXT("essai")); }
		FBSRunProgression Run(Data());
		Run.MakeUnique = FakeUnique;
		Run.Begin(static_cast<uint64>(G.Seed), TEXT("debordement"));
		BSP_TRUE(Run.AddPlayer(1, G.Hero));
		Run.AttachStats(1, &S);
		FString All;
		for (int32 n = 0; n < 24; ++n)
		{
			const int32 Offer = Run.OpenOffer(1, n % 6 == 5);
			All = All + (n > 0 ? TEXT(";") : TEXT("")) + Ids(Run.Offers().Find(Offer)->Cards);
			if (n % 7 == 3)
			{
				BSP_TRUE(Run.Reroll(1, Offer) == EBSOfferRefusal::None);
				All = All + TEXT(";") + Ids(Run.Offers().Find(Offer)->Cards);
			}
			Run.Choose(1, Offer, n % 3);
		}
		BSP_TRUE(All == FString(G.Offers));
		// Mêmes stats à la fin, au dix-millième près (« nom=valeur » séparés par des virgules)
		const FString Expected = FString(TEXT(",")) + G.Stats + TEXT(",");
		int32 Checked = 0;
		for (const TCHAR* Name : {TEXT("max_health"), TEXT("damage_mult"), TEXT("move_speed_mult"), TEXT("crit_chance"), TEXT("luck")})
		{
			const int32 Wanted = BSProgressionNum::Round(static_cast<double>(S.Get(Name)) * 10000.0);
			for (const int32 Nudge : {-1, 0, 1})
			{
				if (Expected.Contains(FString(TEXT(",")) + Name + TEXT("=") + FourDecimals(Wanted + Nudge) + TEXT(","))) { ++Checked; }
			}
		}
		BSP_EQ(Checked, 5);
	}
	BS_PASS;
}

BS_TEST(FBSProgressionGoldenDropsTest, "BestSlayer.Progression.GoldenDrops")
{
	using namespace BSProgressionTestUtil;
	FBSRngStreams Rng;
	Rng.BeginMatch(42);
	for (const BSProgressionGolden::FDrop& G : BSProgressionGolden::Drops)
	{
		FBSDropContext C;
		C.Wave = G.Wave;
		C.Affix = G.Affix;
		C.Luck = G.Luck;
		C.Divisor = Data().Drops.Divisor(G.Source, G.Heroes, 0.6);
		FString Out;
		for (const FBSResourceAmount& A : Data().Drops.Roll(G.Source, C, Rng.Stream(TEXT("drops:2"))))
		{
			Out = Out + (Out.IsEmpty() ? TEXT("") : TEXT(",")) + A.Id + TEXT("=") + FString::FromInt(A.Amount);
		}
		BSP_TRUE(Out == FString(G.Gains));
	}
	BS_PASS;
}

BS_TEST(FBSProgressionGoldenMutatorsTest, "BestSlayer.Progression.GoldenMutators")
{
	using namespace BSProgressionTestUtil;
	for (const BSProgressionGolden::FDraw& G : BSProgressionGolden::Draws)
	{
		FBSRngStreams Rng;
		Rng.BeginMatch(static_cast<uint64>(G.Seed));
		const TArray<FString> Drawn = Data().Mutators.Draw(G.Mode, *Rng.Stream(TEXT("mutators")));
		FString Out;
		for (const FString& Id : Drawn) { Out = Out.IsEmpty() ? Id : Out + TEXT(",") + Id; }
		BSP_TRUE(Out == FString(G.Ids));
	}
	BS_PASS;
}

BS_TEST(FBSProgressionRarityWeightsTest, "BestSlayer.Progression.RarityWeights")
{
	using namespace BSProgressionTestUtil;
	TArray<FBSRarityDef> R;
	for (const double W : {55.0, 28.0, 10.0, 5.0, 1.8, 0.2})
	{
		FBSRarityDef D;
		D.Weight = W;
		R.Add(D);
	}
	const TArray<int32> None = BSLootOffer::RarityWeights(R, 0.0);
	BSP_EQ(None[0], 550);
	BSP_EQ(None[5], 2);
	const TArray<int32> Full = BSLootOffer::RarityWeights(R, 5.0);   // Chance bornée à 1
	BSP_EQ(Full[0], 550);
	BSP_EQ(Full[1], 560);
	BSP_EQ(Full[5], 12);
	const TArray<int32> Boss = BSLootOffer::RarityWeights(R, 0.0, 3);
	BSP_EQ(Boss[2], 0);
	BSP_EQ(Boss[3], 50);
	BS_PASS;
}

BS_TEST(FBSProgressionAvailabilityTest, "BestSlayer.Progression.OfferLimitsAndFamilies")
{
	using namespace BSProgressionTestUtil;
	const TArray<FBSItemDef> Items = {Item(TEXT("a"), TEXT("commun"), TEXT("force")), Item(TEXT("b"), TEXT("rare"), TEXT("force")),
		Item(TEXT("c"), TEXT("commun")), Item(TEXT("d"), TEXT("commun"), FString(), 1)};
	FBSInventory Owned;
	Owned.Add(TEXT("d"));
	BSP_EQ(BSLootOffer::Available(Items, Owned, {}).Num(), 3);              // « d » au maximum
	const TArray<int32> Left = BSLootOffer::Available(Items, Owned, {TEXT("a")});
	BSP_EQ(Left.Num(), 1);                                                  // « b » : même famille que « a »
	BSP_TRUE(Items[Left[0]].Id == TEXT("c"));
	// Catalogue épuisé : offre courte, sans doublon ni boucle sans fin
	FBSGameRng Rng(3);
	const TArray<FString> Offer = BSLootOffer::Generate(Rng, {10, 10, 0, 0, 0, 0}, Items, Owned, 3, nullptr);
	BSP_EQ(Offer.Num(), 2);
	BS_PASS;
}

BS_TEST(FBSProgressionKitCardTest, "BestSlayer.Progression.KitCardReplacesSameRarity")
{
	using namespace BSProgressionTestUtil;
	FBSItemDef Kit = Item(TEXT("kit"), TEXT("rare"));
	Kit.Hero = TEXT("severe");
	Kit.Kit = TEXT("skill");
	const TArray<FBSItemDef> Items = {Item(TEXT("a"), TEXT("commun")), Item(TEXT("b"), TEXT("rare")), Item(TEXT("c"), TEXT("commun")), Kit};
	const TArray<FString> Offer = {TEXT("a"), TEXT("b"), TEXT("c")};
	FBSGameRng Rng(5);
	const TArray<FString> Out = BSLootOffer::EnsureKitCard(Rng, Offer, Items, FBSInventory(), 1.0);
	BSP_TRUE(Out[0] == TEXT("a") && Out[1] == TEXT("kit") && Out[2] == TEXT("c"));
	// Déjà un augment, ou chance nulle : rien ne bouge et aucun hasard n'est consommé
	const uint64 Before = Rng.GetState();
	BSP_TRUE(BSLootOffer::EnsureKitCard(Rng, Out, Items, FBSInventory(), 1.0)[1] == TEXT("kit"));
	BSP_TRUE(BSLootOffer::EnsureKitCard(Rng, Offer, Items, FBSInventory(), 0.0)[1] == TEXT("b"));
	BSP_TRUE(Rng.GetState() == Before);
	BS_PASS;
}

BS_TEST(FBSProgressionPityTest, "BestSlayer.Progression.PityGivesGoodCard")
{
	using namespace BSProgressionTestUtil;
	const TArray<FBSItemDef> Items = {Item(TEXT("a"), TEXT("commun")), Item(TEXT("b"), TEXT("commun")), Item(TEXT("c"), TEXT("commun")), Item(TEXT("r"), TEXT("rare"))};
	const TArray<FString> Poor = {TEXT("a"), TEXT("b"), TEXT("c")};
	FBSGameRng Rng(5);
	const uint64 Before = Rng.GetState();
	BSP_FALSE(BSLootOffer::HasGoodCard(BSLootOffer::ApplyPity(Rng, Poor, Items, FBSInventory(), 2, 3), Items));
	BSP_FALSE(BSLootOffer::HasGoodCard(BSLootOffer::ApplyPity(Rng, Poor, Items, FBSInventory(), 9, 0), Items));
	BSP_TRUE(Rng.GetState() == Before);
	const TArray<FString> Saved = BSLootOffer::ApplyPity(Rng, Poor, Items, FBSInventory(), 3, 3);
	BSP_TRUE(BSLootOffer::HasGoodCard(Saved, Items));
	BSP_EQ(Saved.Num(), 3);
	BS_PASS;
}

BS_TEST(FBSProgressionNoUniqueTest, "BestSlayer.Progression.OffersWithoutUniqueGenerator")
{
	using namespace BSProgressionTestUtil;
	FBSRunProgression Run(Data());
	Run.Begin(11, TEXT("complete"));
	Run.AddPlayer(1, TEXT("severe"));
	for (int32 n = 0; n < 200; ++n)
	{
		const FBSLootOffer* O = Run.Offers().Find(Run.OpenOffer(1, true));
		BSP_TRUE(O != nullptr && O->Cards.Num() == 3);
		for (const FBSItemDef& C : O->Cards)
		{
			// Récompense de boss : au moins épique, jamais une carte vide, jamais l'augment d'un autre héros
			BSP_TRUE(C.IsValid() && !C.Name.IsEmpty() && !C.IsUnique());
			BSP_TRUE(C.RarityRank() >= 3 || C.Id == Data().Items.FallbackItem);
			BSP_TRUE(C.Hero.IsEmpty() || C.Hero == TEXT("severe"));
		}
	}
	BS_PASS;
}

BS_TEST(FBSProgressionRewardFloorTest, "BestSlayer.Progression.RewardKeepsItsMinimumRarity")
{
	using namespace BSProgressionTestUtil;
	FBSRunProgression Run(Data());
	Run.Begin(23, TEXT("complete"));
	Run.AddPlayer(1, TEXT("severe"));
	int32 RareSeen = 0;
	const auto Holds = [&Run, &RareSeen](int32 OfferId, int32 Floor)
	{
		const FBSLootOffer* O = Run.Offers().Find(OfferId);
		if (!O || !O->bBoss || O->Cards.Num() != 3) { return false; }
		for (const FBSItemDef& C : O->Cards)
		{
			RareSeen += Floor == 1 && C.RarityRank() == 1 ? 1 : 0;
			if (C.RarityRank() < Floor && C.Id != Data().Items.FallbackItem) { return false; }
		}
		return true;
	};
	BSP_EQ(FBSItemCatalog::RarityRank(TEXT("rare")), 1);
	for (int32 n = 0; n < 60; ++n)
	{
		// Faille : « rare » ou mieux, relance comprise ; sans précision, une récompense reste épique
		Run.RerollState().SetRemaining(1, 3);
		const int32 Rift = Run.OpenOffer(1, true, 0, TEXT("rare"));
		BSP_TRUE(Holds(Rift, 1));
		BSP_TRUE(Run.Reroll(1, Rift) == EBSOfferRefusal::None);
		BSP_TRUE(Holds(Rift, 1));
		const int32 Epic = Run.OpenOffer(1, true);
		BSP_TRUE(Holds(Epic, 3));
		BSP_TRUE(Run.Reroll(1, Epic) == EBSOfferRefusal::None);
		BSP_TRUE(Holds(Epic, 3));
	}
	BSP_TRUE(RareSeen > 60);   // la rareté du bas est bien proposée, pas seulement permise
	BSP_EQ(Run.Player(1)->PityMisses, 0);   // une récompense ne touche pas la protection contre la malchance

	// En réserve, une carte devenue invalide est remplacée sans descendre sous la rareté de l'offre
	int32 Limited = 0;
	int32 Replaced = 0;
	for (uint64 Seed = 1; Seed <= 40; ++Seed)
	{
		FBSRunProgression Later(Data());
		Later.Begin(Seed, TEXT("complete"));
		Later.AddPlayer(1, TEXT("severe"));
		const int32 Held = Later.OpenOffer(1, true, 0, TEXT("rare"));
		const FBSItemDef Maxed = Later.Offers().Find(Held)->Cards[0];
		if (Maxed.MaxStacks <= 0) { continue; }   // exemplaires sans limite : jamais invalide
		++Limited;
		for (int32 k = 0; k < 20 && Later.GiveItem(1, Maxed); ++k) {}
		Later.RefreshOffer(1, Held);
		const TArray<FBSItemDef>& Cards = Later.Offers().Find(Held)->Cards;
		Replaced += Cards.Num() == 3 && Cards[0].Id != Maxed.Id ? 1 : 0;
		for (const FBSItemDef& C : Cards) { BSP_TRUE(C.RarityRank() >= 1 || C.Id == Data().Items.FallbackItem); }
	}
	BSP_TRUE(Limited > 5);
	BSP_EQ(Replaced, Limited);
	BS_PASS;
}

BS_TEST(FBSProgressionPromiseTest, "BestSlayer.Progression.PromisedCardIsInTheFirstOffer")
{
	using namespace BSProgressionTestUtil;
	const FString Due = TEXT("vampirisme_rouille");
	const auto Has = [&Due](const FBSLootOffer* O) { return O && O->Cards.ContainsByPredicate([&Due](const FBSItemDef& C) { return C.Id == Due; }); };
	int32 Before = 0, After = 0, SameNext = 0, Doubles = 0, Rift = 0;
	for (uint64 Seed = 1; Seed <= 200; ++Seed)
	{
		FBSRunProgression Plain(Data()), Run(Data());
		for (FBSRunProgression* One : {&Plain, &Run})
		{
			One->Begin(Seed, TEXT("complete"));
			One->AddPlayer(1, TEXT("severe"));
			One->AddPlayer(2, TEXT("breche"));
		}
		Run.Promise(2, Due); // un invité, à son emplacement
		if (Seed % 2 == 0)
		{
			// Un coffre épique d'abord : elle n'y a pas sa place, elle attend l'offre suivante
			Plain.OpenOffer(2, true);
			Rift += Has(Run.Offers().Find(Run.OpenOffer(2, true))) ? 1 : 0;
		}
		const FBSLootOffer* Old = Plain.Offers().Find(Plain.OpenOffer(2, false, 2));
		Before += Has(Old) ? 1 : 0;
		const FBSLootOffer* First = Run.Offers().Find(Run.OpenOffer(2, false, 2));
		After += Has(First) ? 1 : 0;
		BSP_EQ(First->Cards.Num(), Old->Cards.Num());
		for (int32 A = 0; A < First->Cards.Num(); ++A)
		{
			for (int32 B = A + 1; B < First->Cards.Num(); ++B) { Doubles += !First->Cards[A].Family.IsEmpty() && First->Cards[A].Family == First->Cards[B].Family ? 1 : 0; }
		}
		// Une seule fois, et le hasard n'a pas bougé : l'offre d'après est celle de la même graine sans promesse
		const FBSLootOffer* PlainNext = Plain.Offers().Find(Plain.OpenOffer(2, false, 3));
		const FBSLootOffer* Next = Run.Offers().Find(Run.OpenOffer(2, false, 3));
		bool bSame = PlainNext->Cards.Num() == Next->Cards.Num();
		for (int32 I = 0; bSame && I < Next->Cards.Num(); ++I) { bSame = Next->Cards[I].Id == PlainNext->Cards[I].Id; }
		SameNext += bSame ? 1 : 0;
		BSP_TRUE(Run.Player(1)->Promised.IsEmpty() && Run.Player(2)->Promised.IsEmpty());
	}
	BSP_TRUE(Before < 40);     // avant : ouverte, mais presque jamais là
	BSP_EQ(After, 200);        // après : toujours
	BSP_EQ(Rift, 0);
	BSP_EQ(Doubles, 0);
	BSP_TRUE(SameNext >= 195); // seule la protection contre la malchance peut différer
	BS_PASS;
}

BS_TEST(FBSProgressionUniqueLimitTest, "BestSlayer.Progression.UniqueLimitPerMatch")
{
	using namespace BSProgressionTestUtil;
	FBSProgressionData D = Data();
	D.Items.UniqueMaxPerMatch = 1;
	for (FBSRarityDef& R : D.Items.Rarities) { R.Weight = R.Id == TEXT("unique") ? 1.0 : 0.0; }
	FBSRunProgression Run(D);
	Run.MakeUnique = FakeUnique;
	Run.Begin(4, TEXT("complete"));
	Run.AddPlayer(2, TEXT("breche"));
	const int32 First = Run.OpenOffer(2, false);
	BSP_TRUE(Run.Offers().Find(First)->Cards[0].Id == TEXT("unique:2:1"));
	BSP_TRUE(Run.Choose(2, First, 0).IsOk());
	const int32 Second = Run.OpenOffer(2, false);
	BSP_TRUE(Run.Offers().Find(Second)->Cards[0].Id == D.Items.FallbackItem);   // limite atteinte
	BS_PASS;
}

BS_TEST(FBSProgressionLootShareTest, "BestSlayer.Progression.LootSharedByWavePlayers")
{
	using namespace BSProgressionTestUtil;
	const FBSProgressionData D = Data();
	// Or de 200 ennemis pour le joueur 1 ; Share : joueurs de la vague en cours (−1 : non précisé)
	const auto Gold = [&D](int32 Players, int32 Share)
	{
		FBSRunProgression Run(D);
		Run.Begin(9, TEXT("complete"));
		for (int32 Slot = 1; Slot <= Players; ++Slot) { Run.AddPlayer(Slot, TEXT("severe")); }
		if (Share >= 0) { Run.ShareLootBy(Share); }
		int32 Sum = 0;
		for (int32 I = 0; I < 200; ++I) { Sum += BSResources::Get(Run.RollDrops(1, TEXT("normal"), 5), TEXT("gold")); }
		return Sum;
	};
	const int32 Solo = Gold(1, -1);
	BSP_TRUE(Gold(2, -1) < Solo);
	BSP_EQ(Gold(2, 2), Gold(2, -1));
	BSP_EQ(Gold(2, 1), Solo);          // l'autre est coupé : la vague est passée à un joueur, l'or aussi
	BSP_EQ(Gold(2, 0), Gold(2, -1));   // avant la première vague
	BSP_EQ(Gold(1, 4), Solo);
	BS_PASS;
}

BS_TEST(FBSProgressionLedgerTest, "BestSlayer.Progression.LedgerAcceptsOnce")
{
	using namespace BSProgressionTestUtil;
	FBSOfferLedger L;
	const TArray<FBSItemDef> Cards = {Item(TEXT("a"), TEXT("commun")), Item(TEXT("b"), TEXT("rare"))};
	const int32 Lvl2 = L.Register(1, Cards, false, 2);
	const int32 Boss = L.Register(1, Cards, true);
	const int32 Lvl3 = L.Register(1, Cards, false, 3);
	const TArray<int32> Q = L.Queue(1);
	BSP_EQ(Q.Num(), 3);
	BSP_TRUE(Q[0] == Boss && Q[1] == Lvl2 && Q[2] == Lvl3);
	BSP_TRUE(L.Choose(2, Lvl2, 0).Refusal == EBSOfferRefusal::WrongSlot);
	BSP_TRUE(L.Choose(1, 99, 0).Refusal == EBSOfferRefusal::UnknownOffer);
	BSP_TRUE(L.Choose(1, Lvl2, 2).Refusal == EBSOfferRefusal::BadIndex);
	BSP_TRUE(L.Choose(1, Lvl2, 1).Item.Id == TEXT("b"));
	BSP_TRUE(L.Choose(1, Lvl2, 1).Refusal == EBSOfferRefusal::AlreadyResolved);
	BSP_FALSE(L.Replace(1, Lvl2, Cards));
	BSP_EQ(L.OpenCount(1), 2);
	BSP_EQ(L.OpenCount(1, true), 1);
	L.CancelAll();
	BSP_EQ(L.OpenCount(1), 0);
	BS_PASS;
}

BS_TEST(FBSProgressionRerollTest, "BestSlayer.Progression.Rerolls")
{
	FBSRerollState R;
	R.Reset(2);
	BSP_EQ(R.GrantBonus(1, 5, 2), 2);
	BSP_EQ(R.Remaining(1), 4);
	BSP_EQ(R.Remaining(1, false), 2);
	BSP_TRUE(R.Consume(1));
	BSP_EQ(R.Bonus(1), 1);                 // la gratuite d'abord
	BSP_TRUE(R.Consume(1, false));
	BSP_EQ(R.Bonus(1), 1);                 // récompense de boss : la gratuite ne compte pas
	BSP_TRUE(R.Consume(1, false));
	BSP_FALSE(R.Consume(1, false));
	BSP_EQ(R.Remaining(2), 2);             // l'autre joueur n'a rien dépensé
	R.SetRemaining(1, 9);
	BSP_EQ(R.Remaining(1), 2);
	BS_PASS;
}

BS_TEST(FBSProgressionXpTest, "BestSlayer.Progression.XpCurve")
{
	using namespace BSProgressionTestUtil;
	const FBSXpCurve& C = Data().Xp;
	BSP_EQ(C.Cost(1), 4);
	BSP_EQ(C.Cost(5), 12);
	BSP_EQ(C.Cost(6), 21);
	BSP_EQ(C.Cumulative(2), 10);
	const FBSXpGain Two = C.Add(1, 0, 11);
	BSP_EQ(Two.Level, 3);
	BSP_EQ(Two.Xp, 1);
	BSP_EQ(Two.LevelsGained, 2);
	const FBSXpGain Top = C.Add(29, 0, 1000000);
	BSP_EQ(Top.Level, 30);
	BSP_EQ(Top.Xp, 0);
	BSP_NEAR(C.ValueTier(9.9f), 1.f, 1e-6);
	BSP_NEAR(C.ValueTier(10.f), 1.5f, 1e-6);
	BSP_NEAR(C.ValueTier(60.f), 2.f, 1e-6);
	BS_PASS;
}

BS_TEST(FBSProgressionXpShareTest, "BestSlayer.Progression.XpShare")
{
	using namespace BSProgressionTestUtil;
	TArray<FBSXpReceiver> H;
	for (const double X : {0.0, 1500.0, 1501.0, 100.0})
	{
		FBSXpReceiver R;
		R.At = FVector(X, 0, X * 10.0);     // la hauteur ne compte pas
		H.Add(R);
	}
	H[3].bAlive = false;
	const TArray<int32> S = Data().Xp.Shares(0, H, 5);
	BSP_EQ(S[0], 5);
	BSP_EQ(S[1], 5);
	BSP_EQ(S[2], 0);
	BSP_EQ(S[3], 0);
	BSP_EQ(Data().Xp.Shares(9, H, 5)[0], 0);
	BS_PASS;
}

BS_TEST(FBSProgressionWalletTest, "BestSlayer.Progression.Wallet")
{
	using namespace BSProgressionTestUtil;
	FBSWallet W(Data().Wallet);
	BSP_EQ(W.Amount(TEXT("gold")), 40);
	BSP_EQ(W.Amount(TEXT("ferrite")), 1);
	FString Why;
	BSP_FALSE(W.Spend({Res(TEXT("gold"), 64), Res(TEXT("ferrite"), 2)}, &Why));
	BSP_TRUE(BSLangue::Show(Why) == TEXT("Il manque 24 or et 1 ferrite"));
	BSP_EQ(W.Amount(TEXT("gold")), 40);      // tout ou rien
	BSP_TRUE(W.Spend({Res(TEXT("gold"), 40)}, &Why));
	BSP_EQ(W.Amount(TEXT("gold")), 0);
	const TArray<FBSResourceAmount> Over = W.Earn({Res(TEXT("gold"), 10030), Res(TEXT("inconnu"), 5), Res(TEXT("ash"), -4)});
	BSP_EQ(W.Amount(TEXT("gold")), 9999);
	BSP_EQ(BSResources::Get(Over, TEXT("gold")), 31);
	BSP_EQ(W.OverflowXp(Over), 2);           // 31 × 0,05 arrondi au supérieur
	BSP_EQ(W.Earned(TEXT("gold")), 9999);
	const FBSWallet::FSnapshot Snap = W.Snapshot();
	W.Clear();
	BSP_EQ(W.Amount(TEXT("gold")), 0);
	W.Restore(Snap);
	BSP_EQ(W.Amount(TEXT("gold")), 9999);
	BS_PASS;
}

BS_TEST(FBSProgressionDropsTest, "BestSlayer.Progression.DropTables")
{
	using namespace BSProgressionTestUtil;
	const FBSDropTables& D = Data().Drops;
	BSP_EQ(D.GoldFor(12.0, 5), 15);
	BSP_EQ(D.GoldFor(1.0, 0), 1);
	BSP_NEAR(D.MaterialChance(0.042, 0.0), 0.042, 1e-9);
	BSP_NEAR(D.MaterialChance(2.0, 0.0), 1.0, 1e-9);
	BSP_TRUE(D.IsShortWaveRewarded(4));
	BSP_FALSE(D.IsShortWaveRewarded(5));
	BSP_NEAR(D.Divisor(TEXT("normal"), 4, 0.6), 2.8, 1e-9);
	BSP_NEAR(D.Divisor(TEXT("boss"), 4, 0.6), 1.0, 1e-9);
	BSP_NEAR(D.Divisor(TEXT("normal"), 1, 0.6), 1.0, 1e-9);
	BSP_EQ(FBSDropTables::Divided(5, 2.0, nullptr), 2);
	// L'arrondi au hasard garde la bonne moyenne : 2 ÷ 2,8 = 0,714
	FBSGameRng Rng(8);
	int32 Sum = 0;
	for (int32 i = 0; i < 20000; ++i) { Sum += FBSDropTables::Divided(2, 2.8, &Rng); }
	BSP_NEAR(Sum / 20000.0, 2.0 / 2.8, 0.015);
	BSP_EQ(D.Roll(TEXT("inconnue"), FBSDropContext(), &Rng).Num(), 0);
	BS_PASS;
}

BS_TEST(FBSProgressionMutatorRulesTest, "BestSlayer.Progression.MutatorRules")
{
	using namespace BSProgressionTestUtil;
	const FBSMutatorCatalog& C = Data().Mutators;
	BSP_TRUE(C.AreIncompatible(TEXT("double_boss"), TEXT("sang_chaud")));
	BSP_FALSE(C.CanAdd({TEXT("double_boss")}, TEXT("sang_chaud")));
	BSP_FALSE(C.CanAdd({TEXT("double_boss")}, TEXT("nuit_neon")));       // menace 3 > 2
	BSP_TRUE(C.CanAdd({TEXT("double_boss")}, TEXT("gravite_lunaire")));  // 2 − 1
	BSP_FALSE(C.CanAdd({}, TEXT("inconnu")));
	FBSGameRng Rng(1);
	const uint64 Before = Rng.GetState();
	BSP_EQ(C.Draw(TEXT("debordement"), Rng).Num(), 0);
	BSP_TRUE(Rng.GetState() == Before);
	BS_PASS;
}

BS_TEST(FBSProgressionMutatorSetTest, "BestSlayer.Progression.MutatorEffects")
{
	using namespace BSProgressionTestUtil;
	const FBSMutatorSet Set(Data().Mutators, {TEXT("cadence_folle"), TEXT("sang_chaud"), TEXT("inconnu"), TEXT("sang_chaud")});
	BSP_EQ(Set.Active().Num(), 2);
	FBSHeroStats S = Stats();
	const float Before = S.Get(TEXT("damage_taken_mult"));
	BSP_EQ(Set.ApplyTo(S, EBSMutatorSide::Players), 3);
	BSP_EQ(Set.ApplyTo(S, EBSMutatorSide::Players), 3);                  // rejouable sans doubler
	BSP_NEAR(S.Get(TEXT("skill_cooldown_mult")), 0.6f, 1e-5);
	BSP_NEAR(S.Get(TEXT("damage_taken_mult")), Before * 1.5f, 1e-5);
	Set.RemoveFrom(S);
	BSP_NEAR(S.Get(TEXT("skill_cooldown_mult")), 1.f, 1e-5);
	const FBSEnemyMutation E = Set.EnemyEffect(Stats());
	BSP_NEAR(E.AttackCooldownMult, 0.6f, 1e-5);
	BSP_NEAR(E.HealthMult, 1.f, 1e-5);
	BSP_NEAR(Set.Hook(TEXT("on_kill_heal_pct")), 0.02, 1e-9);
	BSP_FALSE(Set.HasHook(TEXT("boss_count")));
	BSP_NEAR(FBSMutatorSet::KillHeal(99.f, 100.f, 0.02f), 100.f, 1e-5);
	BSP_NEAR(FBSMutatorSet::KillHeal(0.f, 100.f, 0.02f), 0.f, 1e-5);     // jamais sur un mort
	BS_PASS;
}

BS_TEST(FBSProgressionStatToolsTest, "BestSlayer.Progression.StatTools")
{
	using namespace BSProgressionTestUtil;
	FBSHeroStats S = Stats();
	FBSTimedModifiers T;
	BSP_TRUE(T.Add(S, TEXT("damage_mult"), EBSStatLayer::Mult, 1.5f, TEXT("rage"), 2));
	BSP_TRUE(T.Add(S, TEXT("damage_mult"), EBSStatLayer::Mult, 1.2f, TEXT("rage"), 3));
	BSP_FALSE(T.Add(S, TEXT("damage_mult"), EBSStatLayer::Mult, 1.2f, TEXT("rage"), 0));
	BSP_FALSE(T.Add(S, TEXT("inconnue"), EBSStatLayer::Mult, 1.2f, TEXT("rage"), 5));
	BSP_NEAR(S.Get(TEXT("damage_mult")), 1.8f, 1e-5);
	BSP_EQ(T.Tick(S), 0);
	BSP_EQ(T.Tick(S), 1);
	BSP_NEAR(S.Get(TEXT("damage_mult")), 1.2f, 1e-5);
	BSP_EQ(T.TicksLeft(TEXT("rage")), 1);
	T.RemoveSource(S, TEXT("rage"));
	BSP_NEAR(S.Get(TEXT("damage_mult")), 1.f, 1e-5);
	BSP_EQ(T.Num(), 0);

	BSP_NEAR(BSStatTools::ArmorReduction(100.f), 0.5f, 1e-6);
	BSP_NEAR(BSStatTools::ArmorReduction(9999.f), 0.6f, 1e-6);
	BSP_NEAR(BSStatTools::ArmorReduction(-10.f), 0.f, 1e-6);
	BSP_NEAR(BSStatTools::EffectiveHealth(100.f, 50.f), 150.f, 1e-4);
	BSP_NEAR(BSStatTools::ExpectedDamage(10.f, 0.5f, 2.f), 15.f, 1e-5);
	BSP_NEAR(BSStatTools::ApplyMaxHealthChange(50.f, 100.f, 120.f).Current, 70.f, 1e-5);
	BSP_NEAR(BSStatTools::ApplyMaxHealthChange(50.f, 100.f, 40.f).Current, 40.f, 1e-5);
	BSP_NEAR(BSStatTools::ApplyMaxHealthChange(50.f, 100.f, 0.f).Current, 1.f, 1e-5);
	BS_PASS;
}

BS_TEST(FBSProgressionCappedKitTest, "BestSlayer.Progression.CappedKitCardsAreHidden")
{
	using namespace BSProgressionTestUtil;
	FBSHeroStats S = Stats();
	BSP_FALSE(BSLootOffer::CappedKitStats(Data().Items, TEXT("severe"), S, Data().Stats).Contains(TEXT("crescent_count_add")));
	S.AddModifier(TEXT("crescent_count_add"), EBSStatLayer::Flat, 50.f, TEXT("essai"));
	BSP_TRUE(BSLootOffer::CappedKitStats(Data().Items, TEXT("severe"), S, Data().Stats).Contains(TEXT("crescent_count_add")));
	BSP_FALSE(BSLootOffer::CappedKitStats(Data().Items, TEXT("breche"), S, Data().Stats).Contains(TEXT("crescent_count_add")));
	BS_PASS;
}

BS_TEST(FBSProgressionRunTest, "BestSlayer.Progression.RunLevelsOffersAndRespawn")
{
	using namespace BSProgressionTestUtil;
	FBSHeroStats S = Stats();
	FBSRunProgression Run(Data());
	TArray<int32> Levels;
	int32 Taken = 0;
	Run.Events.LeveledUp = [&Levels, &Run](int32 Slot, int32 L) { Levels.Add(L); Run.OpenOffer(Slot, false, L); };
	Run.Events.ItemTaken = [&Taken](int32, const FBSItemDef&) { ++Taken; };
	BSP_FALSE(Run.AddPlayer(1, TEXT("severe")));                          // pas de partie
	Run.Begin(77, TEXT("debordement"));
	BSP_TRUE(Run.AddPlayer(1, TEXT("severe")));
	BSP_FALSE(Run.AddPlayer(1, TEXT("breche")));
	BSP_FALSE(Run.AddPlayer(11, TEXT("breche")));
	Run.AttachStats(1, &S);
	const float Health = S.Get(TEXT("max_health"));
	BSP_EQ(Run.AddXp(1, 11), 2);
	BSP_TRUE(Levels.Num() == 2 && Levels[0] == 2 && Levels[1] == 3);
	BSP_NEAR(S.Get(TEXT("max_health")), Health + 6.f, 1e-3);
	Run.SetAlive(1, false);
	BSP_EQ(Run.AddXp(1, 500), 0);                                         // mort : aucune XP
	Run.SetAlive(1, true);
	const TArray<int32> Queue = Run.Offers().Queue(1);
	BSP_EQ(Queue.Num(), 2);
	const TArray<FBSOfferCard> Cards = Run.Cards(Queue[0]);
	BSP_EQ(Cards.Num(), 3);
	BSP_TRUE(!Cards[0].Name.IsEmpty() && Cards[0].EffectLines.Num() > 0);
	BSP_TRUE(Run.Choose(1, Queue[0], 0).IsOk());
	BSP_TRUE(Run.Choose(1, Queue[1], 1).IsOk());
	BSP_TRUE(Run.Choose(1, Queue[1], 1).Refusal == EBSOfferRefusal::AlreadyResolved);
	BSP_EQ(Taken, 2);
	// Réapparition avec un héros neuf : mêmes stats qu'avant, et rebrancher ne double rien
	FBSHeroStats Fresh = Stats();
	Run.AttachStats(1, &Fresh);
	Run.AttachStats(1, &Fresh);
	for (const FBSStatValue& V : S.All()) { BSP_NEAR(Fresh.Get(V.Def.Name), V.Get(), 1e-4); }
	Run.AttachStats(1, nullptr);
	Run.End();
	BSP_EQ(Run.AddXp(1, 5), 0);
	BSP_EQ(Run.OpenOffer(1, false), -1);
	BS_PASS;
}

BS_TEST(FBSProgressionRefreshTest, "BestSlayer.Progression.ReservedOfferStaysValid")
{
	using namespace BSProgressionTestUtil;
	FBSRunProgression Run(Data());
	Run.Begin(5, TEXT("debordement"));
	Run.AddPlayer(1, TEXT("fantassin"));
	bool bTested = false;
	for (int32 n = 0; n < 200 && !bTested; ++n)
	{
		const int32 Offer = Run.OpenOffer(1, false);
		for (const FBSItemDef& C : TArray<FBSItemDef>(Run.Offers().Find(Offer)->Cards))
		{
			if (C.MaxStacks <= 0) { continue; }
			while (Run.GiveItem(1, C)) {}
			BSP_TRUE(Run.Choose(1, Offer, 0).Refusal == EBSOfferRefusal::Maxed || !(Run.Offers().Find(Offer)->Cards[0].Id == C.Id));
			if (Run.Offers().Find(Offer)->bResolved) { break; }
			const int32 Rerolls = Run.RerollsLeft(1);
			Run.RefreshOffer(1, Offer);
			const TArray<FBSItemDef>& Now = Run.Offers().Find(Offer)->Cards;
			BSP_EQ(Now.Num(), 3);
			for (const FBSItemDef& Card : Now) { BSP_FALSE(BSLootOffer::IsMaxed(Card, Run.Player(1)->Inventory)); }
			BSP_EQ(Run.RerollsLeft(1), Rerolls);
			bTested = true;
			break;
		}
	}
	BSP_TRUE(bTested);
	BS_PASS;
}

BS_TEST(FBSProgressionEconomyTest, "BestSlayer.Progression.RunEconomy")
{
	using namespace BSProgressionTestUtil;
	FBSRunProgression Run(Data());
	Run.Begin(5, TEXT("tranche"));
	Run.AddPlayer(1, TEXT("fantassin"));
	const FBSGrantResult G = Run.Grant(1, {Res(TEXT("gold"), 10059)});
	BSP_TRUE(G.bOk);
	BSP_EQ(G.Xp, 5);                                                      // 100 or de trop × 0,05
	BSP_EQ(Run.Player(1)->Level, 2);
	FString Why;
	BSP_TRUE(Run.Spend(1, {Res(TEXT("gold"), 99)}, &Why));
	BSP_EQ(Run.Player(1)->Wallet.Amount(TEXT("gold")), 9900);
	BSP_TRUE(Run.RollDrops(1, TEXT("boss"), 4).Num() >= 4);
	Run.Rng.SetAuthority(false);                                         // un client ne crédite et ne tire rien
	BSP_FALSE(Run.Grant(1, {Res(TEXT("gold"), 1)}).bOk);
	BSP_EQ(Run.RollDrops(1, TEXT("boss"), 4).Num(), 0);
	BSP_EQ(Run.OpenOffer(1, false), -1);
	Run.Rng.SetAuthority(true);
	Run.End();
	BSP_FALSE(Run.Spend(1, {Res(TEXT("gold"), 1)}, &Why));
	BSP_TRUE(Why == TEXT("La partie est terminée"));
	BS_PASS;
}

BS_TEST(FBSProgressionLootPartyTest, "BestSlayer.Progression.LootSharedByTeam")
{
	using namespace BSProgressionTestUtil;
	// Débordement : quatre combattants, mais un ennemi ne paie que les deux de sa moitié
	const auto Rolled = [](int32 Players, int32 Party)
	{
		FBSRunProgression Run(Data());
		Run.Begin(5, TEXT("debordement"));
		for (int32 Slot = 1; Slot <= Players; ++Slot) { Run.AddPlayer(Slot, TEXT("fantassin")); }
		Run.ShareLootBy(Party);
		int32 Sum = 0;
		for (int32 I = 0; I < 200; ++I)
		{
			for (const FBSResourceAmount& R : Run.RollDrops(1, TEXT("normal"), 3)) { Sum += R.Amount; }
		}
		return Sum;
	};
	BSP_EQ(Rolled(4, 2), Rolled(2, 0));
	BSP_TRUE(Rolled(4, 2) > Rolled(4, 0));
	BS_PASS;
}

BS_TEST(FBSProgressionPreviewTest, "BestSlayer.Progression.CardPreview")
{
	using namespace BSProgressionTestUtil;
	FBSHeroStats S = Stats();
	const FBSItemDef* I = Data().Items.Find(TEXT("lame_aiguisee"));
	BSP_TRUE(I != nullptr);
	const TArray<FBSStatDelta> D = BSStatTools::Preview(S, Data().Stats, *I);
	BSP_EQ(D.Num(), 1);
	BSP_TRUE(D[0].Stat == TEXT("damage_mult"));
	BSP_NEAR(D[0].Before, S.Get(TEXT("damage_mult")), 1e-6);              // le héros n'a pas changé
	BSP_TRUE(D[0].After > D[0].Before);
	BS_PASS;
}

BS_TEST(FBSProgressionStripTest, "BestSlayer.Progression.RestartLeavesNoBonus")
{
	using namespace BSProgressionTestUtil;
	FBSHeroStats S = Stats();
	const float Health = S.Get(TEXT("max_health"));
	const float Damage = S.Get(TEXT("damage_mult"));
	const float Speed = S.Get(TEXT("move_speed_mult"));
	FBSRunProgression Run(Data());
	Run.Begin(42, TEXT("tranche"));
	BSP_TRUE(Run.AddPlayer(1, TEXT("severe")));
	Run.AttachStats(1, &S);
	BSP_TRUE(Run.AddXp(1, 60) > 0);
	for (int32 n = 0; n < 12; ++n) { Run.Choose(1, Run.OpenOffer(1, false), n % 3); }
	BSP_TRUE(S.Get(TEXT("max_health")) > Health);
	Run.StripStats();
	BSP_NEAR(S.Get(TEXT("max_health")), Health, 1e-4);
	BSP_NEAR(S.Get(TEXT("damage_mult")), Damage, 1e-4);
	BSP_NEAR(S.Get(TEXT("move_speed_mult")), Speed, 1e-4);
	BSP_TRUE(Run.Player(1)->Stats == nullptr);
	BS_PASS;
}

BS_TEST(FBSProgressionMerchantStockTest, "BestSlayer.Progression.MerchantStock")
{
	using namespace BSProgressionTestUtil;
	FBSRunProgression Run(Data());
	Run.Begin(7, TEXT("tranche"));
	BSP_TRUE(Run.AddPlayer(1, TEXT("severe")));
	FBSGameRng& Stream = *Run.Rng.Stream(TEXT("events"));
	for (int32 n = 0; n < 40; ++n)
	{
		const TArray<FBSItemDef> Stock = Run.RollStock(1, Stream, 3, TEXT("rare"));
		BSP_EQ(Stock.Num(), 3);
		for (const FBSItemDef& Item : Stock)
		{
			BSP_TRUE(Item.RarityRank() >= 1 && !Item.IsUnique());
			BSP_TRUE(Item.Hero.IsEmpty() || Item.Hero == TEXT("severe"));
		}
	}
	BSP_EQ(Run.RollStock(2, Stream, 3, TEXT("rare")).Num(), 0);
	BS_PASS;
}

BS_TEST(FBSProgressionPickupTest, "BestSlayer.Progression.PickupMotion")
{
	// 30, 60 et 144 images par seconde : la gemme arrive toujours, sans tourner autour du héros
	for (const float Fps : {30.f, 60.f, 144.f})
	{
		FBSMagnet M;
		FVector At(290, 0, 60);
		const FVector Hero(0, 0, 90);
		bool bGot = false;
		float Time = 0.f;
		for (; Time < 2.f && !bGot; Time += 1.f / Fps) { bGot = M.Step(At, Hero, 300.f, 1.f / Fps); }
		BSP_TRUE(bGot);
		BSP_NEAR(Time, 0.33, 0.06);
	}
	FBSMagnet Far;
	FVector Still(400, 0, 0);
	BSP_FALSE(Far.Step(Still, FVector(0, 0, 0), 300.f, 0.1f));
	BSP_NEAR(Still.X, 400.0, 1e-9);
	Far.bPulled = true;                                                  // fin de vague : attirée de partout
	Far.Step(Still, FVector(0, 0, 0), 300.f, 0.1f);
	BSP_TRUE(Still.X < 400.0);

	TArray<FBSPickupHero> H;
	for (const double X : {100.0, 500.0}) { FBSPickupHero P; P.At = FVector(X, 0, 0); H.Add(P); }
	BSP_EQ(BSPickupMath::NearestHero(FVector::ZeroVector, H), 0);
	H[0].bAlive = false;
	BSP_EQ(BSPickupMath::NearestHero(FVector::ZeroVector, H), 1);
	H[1].bAlive = false;
	BSP_EQ(BSPickupMath::NearestHero(FVector::ZeroVector, H), 0);
	BSP_EQ(BSPickupMath::NearestHero(FVector::ZeroVector, {}), -1);

	TArray<FBSGroundLot> Lots;
	for (const double X : {200.0, 900.0, 600.0}) { FBSGroundLot L; L.At = FVector(X, 0, 0); L.bCompatible = X > 300.0; Lots.Add(L); }
	BSP_EQ(BSPickupMath::MergeTarget(FVector::ZeroVector, Lots, 250.f, 60), -1);
	BSP_EQ(BSPickupMath::MergeTarget(FVector::ZeroVector, Lots, 700.f, 60), 2);
	BSP_EQ(BSPickupMath::MergeTarget(FVector::ZeroVector, Lots, 250.f, 3), 2);     // sol saturé : le plus proche
	BSP_NEAR((BSPickupMath::Scatter(FVector(10, 20, 5), 1, 90.f) - FVector(10, 20, 5)).Size(), 90.0, 0.01);
	BS_PASS;
}

BS_TEST(FBSProgressionPickupLookTest, "BestSlayer.Progression.PickupLook")
{
	// Rien tant que le corps tombe, puis l'éclat pousse et se stabilise à sa taille
	BSP_NEAR(BSPickupLook::Reveal(0.5f, 0.9f, 0.35f), 0.0, 1e-6);
	BSP_TRUE(BSPickupLook::Reveal(1.15f, 0.9f, 0.35f) > 0.8f);
	BSP_NEAR(BSPickupLook::Reveal(2.f, 0.9f, 0.35f), 1.0, 1e-5);

	const FBSPickupTuning Tuning;
	TArray<EBSPickupShape> Met;
	const TCHAR* const Ids[] = {TEXT("gold"), TEXT("ferrite"), TEXT("ash"), TEXT("sap"), TEXT("bones"), TEXT("rift_dust")};
	for (const TCHAR* Id : Ids)
	{
		FBSResourceDef Def;
		Def.Id = Id;
		Def.Color = TEXT("#808080");
		Def.bRare = Def.Id == TEXT("bones") || Def.Id == TEXT("rift_dust");
		const bool bFloats = Def.Id == TEXT("rift_dust");                // l'os est couché : il repose au sol
		const FBSPickupModel M = FBSPickupModel::ForLoot(Def, 1, Tuning);
		BSP_FALSE(Met.Contains(M.Shape));                                // une forme par ressource
		Met.Add(M.Shape);
		BSP_EQ(M.bHover, bFloats);
		BSP_EQ(M.bRare, Def.bRare);
		const FBSPickupFacets F = FBSPickupFacets::Make(M.Shape, M.Pieces);
		BSP_TRUE(F.Points.Num() > 0 && F.Points.Num() / 3 <= 300);
		BSP_EQ(F.Shades.Num(), F.Points.Num());
		BSP_EQ(F.Normals.Num(), F.Points.Num());
		// Posé, jamais enfoncé : le point le plus bas touche le sol, ou plane au-dessus
		const float Rest = BSPickupLook::RestCm(M, F.Bottom, 10.f);
		BSP_NEAR(Rest + F.Bottom * M.SizeCm, bFloats ? 10.0 : 0.0, 1e-3);
		BSP_FALSE(M.PaintKey(false) == M.PaintKey(true));
	}
	// L'éclat d'XP reste petit, même gros : il ne cache plus le corps
	BSP_TRUE(FBSPickupModel::ForXp(100, Tuning).SizeCm <= 24.01f);
	BSP_TRUE(FBSPickupModel::ForXp(1, Tuning).SizeCm < 15.f);
	// Un lot d'or qui vaut plus montre plus de pièces
	FBSResourceDef Gold;
	Gold.Id = TEXT("gold");
	Gold.Color = TEXT("#ffc94d");
	BSP_TRUE(FBSPickupModel::ForLoot(Gold, 30, Tuning).Pieces > FBSPickupModel::ForLoot(Gold, 2, Tuning).Pieces);
	const FBSPickupFacets Pile = FBSPickupFacets::Make(EBSPickupShape::Coins, 7);
	BSP_TRUE(Pile.Points.Num() > FBSPickupFacets::Make(EBSPickupShape::Coins, 2).Points.Num() * 3);
	BSP_TRUE(Pile.Points.Num() / 3 <= 1000);
	// Éclat convexe : chaque facette regarde dehors et ses trois sommets tournent dans le sens d'Unreal
	const FBSPickupFacets Gem = FBSPickupFacets::Make(EBSPickupShape::Gem);
	for (int32 i = 0; i < Gem.Indices.Num(); i += 3)
	{
		const FVector& A = Gem.Points[Gem.Indices[i]];
		const FVector& B = Gem.Points[Gem.Indices[i + 1]];
		const FVector& C = Gem.Points[Gem.Indices[i + 2]];
		const FVector& N = Gem.Normals[Gem.Indices[i]];
		BSP_TRUE(FVector::DotProduct(N, A + B + C) > 0.0);
		BSP_TRUE(FVector::DotProduct(FVector::CrossProduct(B - A, C - A), N) < 0.0);
	}
	BS_PASS;
}

BS_TEST(FBSProgressionPickupFlightTest, "BestSlayer.Progression.PickupFlight")
{
	const FVector From(300, 0, 45), Side(300, 75, 70), Chest(0, 0, 90);
	const float Dt = 1.f / 60.f;
	// Attiré au sol : pas de saut au départ, et il arrive à la poitrine
	FBSPickupFlight Lying;
	Lying.Leave(From);
	BSP_NEAR((Lying.At - From).Size(), 0.0, 1e-6);
	bool bThere = Lying.Step(Dt, Chest);
	BSP_FALSE(bThere);
	BSP_TRUE((Lying.At - From).Size() < 15.0);
	int32 Ticks = 1;
	while (!bThere && Ticks < 300) { bThere = Lying.Step(Dt, Chest); ++Ticks; }
	BSP_NEAR((Lying.At - Chest).Size(), 0.0, 1e-3);
	BSP_NEAR(static_cast<float>(Ticks) * Dt, FBSPickupFlight::FlyS, 0.03);
	// Attiré avant d'être vu : invisible pendant l'attente, plein une fois à côté du corps, puis le vol, sans saut
	FBSPickupFlight Early;
	Early.Burst(From, Side, 0.3f);
	for (int32 i = 0; i < 17; ++i) { Early.Step(Dt, Chest); }
	BSP_NEAR(Early.Show, 0.0, 1e-6);
	bThere = false;
	bool bSeen = false;
	double Jump = 0.0;
	Ticks = 17;
	while (!bThere && Ticks < 300)
	{
		const FVector Was = Early.At;
		const bool bWasFlying = Early.bFlying;
		bThere = Early.Step(Dt, Chest);
		if (!Early.bFlying) { bSeen = bSeen || (Early.Show > 0.95f && (Early.At - Side).Size() < 12.0); }
		if (Early.bFlying && !bWasFlying) { Jump = (Early.At - Was).Size(); }
		++Ticks;
	}
	BSP_TRUE(bSeen);
	BSP_TRUE(bThere);
	BSP_TRUE(Jump < 15.0);
	BSP_NEAR(static_cast<float>(Ticks) * Dt, 0.3f + FBSPickupFlight::PopS + FBSPickupFlight::HangS + FBSPickupFlight::FlyS, 0.05);
	// Départ retenu : il attend au sol, entier
	FBSPickupFlight Later;
	Later.Leave(From, 0.2f);
	for (int32 i = 0; i < 10; ++i) { Later.Step(Dt, Chest); }
	BSP_NEAR((Later.At - From).Size(), 0.0, 1e-6);
	BSP_NEAR(Later.Show, 1.0, 1e-6);
	BSP_FALSE(Later.bFlying);
	// Tout le sol part en fin de vague : de loin le vol dure plus, sans traîner
	FBSPickupFlight Far;
	Far.Leave(FVector(5000, 0, 0));
	Ticks = 0;
	while (!Far.Step(Dt, Chest) && Ticks < 300) { ++Ticks; }
	BSP_NEAR(static_cast<float>(Ticks) * Dt, FBSPickupFlight::FlyMaxS, 0.04);
	BS_PASS;
}

BS_TEST(FBSProgressionDescribeTest, "BestSlayer.Progression.UniqueText")
{
	using namespace BSProgressionTestUtil;
	FBSItemStat A;
	A.Key = TEXT("damage_mult");
	A.Value = 0.15;
	const FString Text = Data().Items.Describe({A}, FString());
	BSP_TRUE(Text.StartsWith(TEXT("+15 % ")));
	A.Key = TEXT("damage_mult_x");
	A.Value = 1.25;
	BSP_TRUE(Data().Items.Describe({A}, FString()).StartsWith(TEXT("×1,25 ")));
	BS_PASS;
}

#undef BSP_EQ
#undef BSP_NEAR
#undef BSP_TRUE
#undef BSP_FALSE

#endif
