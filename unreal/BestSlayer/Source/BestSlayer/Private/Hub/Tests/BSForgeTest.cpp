// Tests de la forge en jeu : fiche, achats, renforts, transformations, écran (navigation, textes qui tiennent, images).
// Unreal : UnrealEditor-Cmd.exe "<abs>/BestSlayer.uproject" -ExecCmds="Automation RunTests BestSlayer.Forge; Quit" -unattended -nullrhi
// Cloud : bash unreal/tools/cloud-tests/run.sh hub_forge
// Aperçus : BS_MENU_DUMP=<dossier> bash unreal/tools/cloud-tests/run.sh hub_forge ; python3 unreal/tools/menu_previews.py <dossier> <sortie>

#include "../../Tests/BSTestMacros.h"

#if defined(BS_CLOUD_TESTS) || WITH_DEV_AUTOMATION_TESTS

#include "BSForgeTestCanvas.h"
#include "BSForgeTestData.h"
#include "Hub/BSForgeNotice.h"
#include "Hub/BSForgeScreen.h"
#include "Hub/BSHubMoves.h"
#include "Hub/BSHubPractice.h"
#include "Hub/BSHubTourStops.h"

/** BS_EQ compare des nombres ; ceci compare des textes. */
#define BS_SAME(What, A, B) BS_TRUE(What, (A) == (B))

using namespace BSForgeTestUtil;

namespace BSForgeTestUtil
{
	inline const FBSForgeSheetRow* FindRow(const FBSForgeSheet& S, const TCHAR* Action)
	{
		for (const FBSForgeSheetRow& R : S.Rows)
		{
			if (R.Action == Action) { return &R; }
		}
		return nullptr;
	}
	/** Laisse l'écran se poser, puis le dessine. */
	inline void Settle(FBSForgeScreen& S, float Seconds)
	{
		for (float T = 0.f; T < Seconds; T += 1.f / 60.f) { S.Tick(1.f / 60.f); }
	}
	inline FString FirstEvent(FBSForgeScreen& S, FString& OutArg)
	{
		if (S.Events.IsEmpty()) { return FString(); }
		const FBSMenuEvent E = S.Events[0];
		S.Events.Reset();
		OutArg = E.Arg;
		return E.Id;
	}
}

BS_TEST(FBSForgeSheetNumbersTest, "BestSlayer.Forge.Nombres")
{
	BS_SAME("entier", FString(BSForgeSheetModel::Digits(32.0)), FString(TEXT("32")));
	BS_SAME("virgule", FString(BSForgeSheetModel::Digits(7.8)), FString(TEXT("7,8")));
	BS_SAME("zéro intercalé", FString(BSForgeSheetModel::Digits(3.08)), FString(TEXT("3,08")));
	BS_SAME("négatif", FString(BSForgeSheetModel::Digits(-0.25)), FString(TEXT("−0,25")));
	BS_SAME("jamais −0", FString(BSForgeSheetModel::Digits(-0.001)), FString(TEXT("0")));
	const FBSForgeShown A = BSForgeSheetModel::Show(TEXT("mult"), 1.0);
	const FBSForgeShown B = BSForgeSheetModel::Show(TEXT("mult"), 1.25);
	BS_SAME("multiplicateur", B.Text, FString(TEXT("×1,25")));
	BS_SAME("écart entre multiplicateurs, en part du gain", BSForgeSheetModel::Delta(A, B), FString(TEXT("+25\u00A0%")));
	BS_TRUE("sans gain, pas d'écart", BSForgeSheetModel::Delta(B, B).IsEmpty());
	BS_PASS;
}

BS_TEST(FBSForgeTrackTest, "BestSlayer.Forge.AchatVoie")
{
	FForgeRun R(TEXT("fantassin"));
	R.Give(100, 3, 0, 0);
	const FBSForgeSheet Before = R.Build();
	const FBSForgeSheetRow* Row = FindRow(Before, TEXT("track:rallonge"));
	BS_TRUE("la voie est là", Row != nullptr);
	BS_TRUE("achetable", Row->CanBuy());
	BS_TRUE("l'écran annonce une portée", Row->Line.bValid && !(Row->Line.Before == Row->Line.After));
	BS_EQ("prix en deux ressources", Row->Cost.Num(), 2);
	const float Reach = R.Stats.Get(TEXT("sword_reach_mult"));
	const FBSForgeAnswer A = R.Buy(TEXT("track:rallonge"));
	BS_TRUE("acheté", A.bOk);
	BS_EQ("or retiré de la bourse de la partie", R.Purse.Amount(TEXT("gold")), 60);
	BS_EQ("ferrite retirée", R.Purse.Amount(TEXT("ferrite")), 2);
	BS_TRUE("la stat du héros monte", R.Stats.Get(TEXT("sword_reach_mult")) > Reach + 0.05f);
	const FBSForgeSheet After = R.Build();
	BS_EQ("rang d'arme", After.WeaponRank, 1);
	BS_SAME("« avant » est l'ancien « après »", FindRow(After, TEXT("track:rallonge"))->Line.Before, Row->Line.After);
	BS_FALSE("trop cher ensuite", FindRow(After, TEXT("track:rallonge"))->CanBuy() && R.Purse.Amount(TEXT("gold")) < 56);
	BS_PASS;
}

BS_TEST(FBSForgeRefusalTest, "BestSlayer.Forge.Refus")
{
	FForgeRun R(TEXT("fantassin"));
	R.Give(10, 0, 0, 0);
	const FBSForgeAnswer Poor = R.Buy(TEXT("track:rallonge"));
	BS_FALSE("sans argent", Poor.bOk);
	BS_FALSE("le motif est écrit", Poor.Text.IsEmpty());
	BS_EQ("rien n'est pris", R.Purse.Amount(TEXT("gold")), 10);
	BS_TRUE("le prix manquant est signalé", FindRow(R.Build(), TEXT("track:rallonge"))->Cost[0].IsMissing());
	R.Give(500, 20, 5, 5);
	R.Access.bBetweenWaves = false;
	BS_FALSE("fermée pendant une vague", R.Buy(TEXT("track:rallonge")).bOk);
	R.Access.bBetweenWaves = true;
	const FBSForgeAnswer Blade = R.Buy(TEXT("track:lame"));
	BS_TRUE("la voie de la lame boomerang se vend", Blade.bOk);
	BS_TRUE("et la bourse baisse", R.Purse.Amount(TEXT("gold")) < 500);
	BS_FALSE("action inconnue", R.Buy(TEXT("n'importe quoi")).bOk);
	BS_PASS;
}

BS_TEST(FBSForgeMutationTest, "BestSlayer.Forge.Mutations")
{
	FForgeRun R(TEXT("severe"));
	R.Give(900, 20, 9, 0);
	FBSForgeSheet S = R.Build();
	BS_TRUE("verrouillées au début", S.Rows.Last().Kind == EBSForgeRowKind::Locked);
	BS_FALSE("une ligne verrouillée ne se paie pas", S.Rows.Last().CanBuy());
	const FString First = S.Rows[0].Action;
	BS_TRUE("rang 1", R.Buy(*First).bOk);
	BS_TRUE("rang 2", R.Buy(*First).bOk);
	S = R.Build();
	BS_TRUE("ouvertes au rang 2", FindRow(S, TEXT("tranchant")) != nullptr);
	const float Speed = R.Stats.Get(TEXT("attack_speed_mult"));
	BS_TRUE("mutation achetée", R.Buy(TEXT("tranchant")).bOk);
	BS_TRUE("cadence plus haute", R.Stats.Get(TEXT("attack_speed_mult")) > Speed);
	S = R.Build();
	BS_TRUE("active", FindRow(S, TEXT("tranchant"))->bDone);
	const FBSForgeSheetRow* Second = FindRow(S, TEXT("resonance"));
	BS_TRUE("la seconde attend le rang 4, et la ligne le sait", !Second->CanBuy() && Second->bBarred && !Second->Refusal.IsEmpty());
	{
		FBSForgeScreen Screen(ForgeData().Texts, S);
		Screen.Resize(1920.f);
		Settle(Screen, 1.f);
		FForgeRecorder C(1920.f);
		Screen.Paint(C);
		BS_TRUE("la liste affiche la règle, pas un avant → après", C.HasText(Second->Refusal) && !C.HasText(Second->Line.Before + TEXT("  →  ") + Second->Line.After));
	}
	// Arme au rang maximal : plus de prochain rang, donc plus de prix réclamé
	R.Give(90000, 900, 900, 0);
	for (int32 Pass = 0; Pass < 40; ++Pass)
	{
		for (const FBSForgeSheetRow& Row : R.Build().Rows)
		{
			if (Row.Kind == EBSForgeRowKind::Track && Row.CanBuy()) { R.Buy(*Row.Action); }
		}
	}
	S = R.Build();
	BS_EQ("arme au bout", S.WeaponRank, S.WeaponMax);
	int32 Closed = 0;
	for (const FBSForgeSheetRow& Row : S.Rows)
	{
		if (Row.Kind != EBSForgeRowKind::Track || Row.bDone) { continue; }
		++Closed;
		BS_TRUE("voie fermée sans prix", Row.bBarred && Row.Cost.Num() == 0 && !Row.Refusal.IsEmpty());
	}
	BS_TRUE("il reste des voies incomplètes", Closed > 0);
	BS_PASS;
}

BS_TEST(FBSForgeEnchantTest, "BestSlayer.Forge.Renforts")
{
	FForgeRun R(TEXT("fantassin"));
	R.Give(0, 0, 0, 3);
	R.Take(TEXT("lame_aiguisee"));
	R.Take(TEXT("vitalite_rare"));
	const FBSForgeSheet S = R.Build();
	BS_EQ("deux objets", S.Items.Num(), 2);
	BS_EQ("trois propositions", S.Items[0].Rows.Num(), 3);
	const FBSForgeSheet Again = R.Build();
	for (int32 I = 0; I < 3; ++I) { BS_SAME("rouvrir ne relance pas", Again.Items[0].Rows[I].Action, S.Items[0].Rows[I].Action); }
	const FBSForgeSheetRow* Pick = nullptr;
	for (const FBSForgeSheetRow& Row : S.Items[0].Rows)
	{
		BS_FALSE("chaque bonus a son image", Row.Art.IsEmpty());
		if (Pick == nullptr && Row.CanBuy()) { Pick = &Row; }
	}
	BS_TRUE("un bonus au moins est utile", Pick != nullptr);
	BS_TRUE("posé", R.Enchant(S.Items[0].Id, Pick->Action).bOk);
	BS_TRUE("sève retirée", R.Purse.Amount(TEXT("sap")) < 3);
	const FBSForgeSheet Done = R.Build();
	BS_TRUE("l'objet garde son bonus", Done.Items[0].bEnchanted && Done.Items[0].Rows.Num() == 1);
	BS_FALSE("un seul bonus par objet", R.Enchant(S.Items[0].Id, Pick->Action).bOk);
	BS_EQ("l'écran passe à l'objet suivant", Done.PickItem(FString()), 1);
	BS_PASS;
}

BS_TEST(FBSForgeSharedItemsTest, "BestSlayer.Forge.TransformationUneSeuleFois")
{
	// La partie et la forge entendent toutes deux « objet pris » : la troisième pièce d'une famille ne compte qu'une fois
	FForgeRun R(TEXT("fantassin"));
	FBSHeroStats Alone = R.Shipped.FreshStats();
	FBSHeroInventory Only;
	Only.Configure(ForgeData().Items.StatMap, ForgeData().Items.Transformations, TEXT("fantassin"));
	int32 Gained = 0;
	int32 Expected = 0;
	for (const TCHAR* Id : {TEXT("lame_aiguisee"), TEXT("puissance_rare"), TEXT("puissance_super_rare"), TEXT("puissance_epique")})
	{
		Gained += R.Take(Id);
		const FBSItemDef Item = R.Shipped.Item(Id);
		ForgeData().Items.StatMap.Apply(Alone, Item.Stats, FString(TEXT("item:")) + Id);
		Expected += Only.Add(Item, Alone, true).Gained.Num();
	}
	BS_TRUE("une transformation gagnée", Gained > 0 && Gained == Expected);
	for (const TCHAR* Stat : {TEXT("damage_mult"), TEXT("attack_speed_mult"), TEXT("max_health"), TEXT("armor"), TEXT("crit_chance")})
	{
		BS_NEAR("aucune stat doublée", R.Stats.Get(Stat), Alone.Get(Stat), 0.0001f);
	}
	BS_EQ("la forge connaît tous les objets", R.Build().Items.Num(), 4);
	BS_PASS;
}

BS_TEST(FBSForgeReattachTest, "BestSlayer.Forge.Reapparition")
{
	FForgeRun R(TEXT("severe"));
	R.Give(900, 20, 9, 9);
	const FString First = R.Build().Rows[0].Action;
	BS_TRUE("rang 1", R.Buy(*First).bOk);
	BS_TRUE("rang 2", R.Buy(*First).bOk);
	BS_TRUE("mutation", R.Buy(TEXT("tranchant")).bOk);
	int32 Gained = 0;
	for (const TCHAR* Id : {TEXT("lame_aiguisee"), TEXT("puissance_rare"), TEXT("puissance_super_rare"), TEXT("puissance_epique")}) { Gained += R.Take(Id); }
	const float Speed = R.Stats.Get(TEXT("attack_speed_mult"));
	const FBSWallet::FSnapshot Money = R.Purse.Snapshot();
	FBSHeroStats Fresh = R.Shipped.FreshStats();
	R.Session.Reattach(Fresh);
	BS_NEAR("la forge revient", Fresh.Get(TEXT("attack_speed_mult")), Speed, 0.0001f);
	R.Session.Reattach(Fresh);
	BS_NEAR("jamais deux fois", Fresh.Get(TEXT("attack_speed_mult")), Speed, 0.0001f);
	BS_EQ("rien n'est racheté", R.Purse.Amount(TEXT("gold")), Money.Amounts[0].Amount);
	BS_EQ("transformations suivies", R.Session.GetItems().Transformations().Num(), Gained);
	BS_PASS;
}

BS_TEST(FBSForgeResumeTest, "BestSlayer.Forge.PartieReprise")
{
	// Forger, suspendre, reprendre : mêmes rangs, mutation, renfort, propositions et stats, sans rien repayer
	const TCHAR* Bag[] = {TEXT("lame_aiguisee"), TEXT("vitalite_rare"), TEXT("puissance_rare"), TEXT("puissance_super_rare"), TEXT("puissance_epique")};
	FForgeRun Before(TEXT("fantassin"));
	Before.Give(900, 20, 9, 9);
	for (const TCHAR* Id : Bag) { Before.Take(Id); }
	const FString Track = Before.Build().Rows[0].Action;
	BS_TRUE("rang 1", Before.Buy(*Track).bOk);
	BS_TRUE("rang 2", Before.Buy(*Track).bOk);
	FString Mutation;
	for (const FBSForgeSheetRow& Row : Before.Build().Rows)
	{
		if (Mutation.IsEmpty() && Row.Kind != EBSForgeRowKind::Track && Row.CanBuy()) { Mutation = Row.Action; }
	}
	BS_TRUE("une mutation s'achète", !Mutation.IsEmpty() && Before.Buy(*Mutation).bOk);
	const FBSForgeSheet Offers = Before.Build();
	FString Bonus;
	for (const FBSForgeSheetRow& Row : Offers.Items[0].Rows)
	{
		if (Bonus.IsEmpty() && Row.CanBuy()) { Bonus = Row.Action; }
	}
	BS_TRUE("un renfort est posé", !Bonus.IsEmpty() && Before.Enchant(Offers.Items[0].Id, Bonus).bOk);
	const FBSForgeSnapshot Saved = Before.Session.GetForge().Snapshot();

	FForgeRun After(TEXT("fantassin"));
	for (const TCHAR* Id : Bag) { After.Take(Id); }
	After.Purse.Restore(Before.Purse.Snapshot());
	After.Session.Restore(Saved, After.Stats);
	for (int32 Pass = 0; Pass < 2; ++Pass)
	{
		for (const FBSStatValue& Stat : Before.Stats.All())
		{
			BS_NEAR("chaque stat retrouvée, une seule fois", After.Stats.Get(Stat.Def.Name), Stat.Get(), 0.0001f);
		}
		After.Session.Reattach(After.Stats);
	}
	BS_EQ("même or", After.Purse.Amount(TEXT("gold")), Before.Purse.Amount(TEXT("gold")));
	const FBSForgeSheet A = Before.Build();
	const FBSForgeSheet B = After.Build();
	BS_EQ("même rang d'arme", B.WeaponRank, A.WeaponRank);
	BS_EQ("mêmes lignes", B.Rows.Num(), A.Rows.Num());
	for (int32 I = 0; I < A.Rows.Num(); ++I)
	{
		BS_TRUE("même état de ligne", B.Rows[I].Action == A.Rows[I].Action && B.Rows[I].bDone == A.Rows[I].bDone && B.Rows[I].CanBuy() == A.Rows[I].CanBuy());
	}
	BS_EQ("mêmes objets", B.Items.Num(), A.Items.Num());
	for (int32 I = 0; I < A.Items.Num(); ++I)
	{
		BS_TRUE("même renfort", B.Items[I].Id == A.Items[I].Id && B.Items[I].bEnchanted == A.Items[I].bEnchanted && B.Items[I].Rows.Num() == A.Items[I].Rows.Num());
		for (int32 J = 0; J < A.Items[I].Rows.Num(); ++J)
		{
			BS_SAME("la reprise ne relance pas les propositions", B.Items[I].Rows[J].Action, A.Items[I].Rows[J].Action);
		}
	}
	BS_FALSE("la mutation ne se rachète pas", After.Buy(*Mutation).bOk);
	BS_PASS;
}

BS_TEST(FBSForgePayFirstTest, "BestSlayer.Forge.PaiementRefuse")
{
	// La bourse affichée suffit, mais l'encaissement échoue : rang, stats, renfort et bourse restent tels quels
	FForgeRun R(TEXT("fantassin"));
	R.Give(500, 9, 2, 4);
	R.Take(TEXT("lame_aiguisee"));
	const FBSForgeSheet Before = R.Build();
	const FString Track = Before.Rows[0].Action;
	const FString Item = Before.Items[0].Id;
	const FString Bonus = Before.Items[0].Rows[0].Action;
	const FString TrackBefore = Before.Rows[0].Line.Before;
	const FString BonusBefore = Before.Items[0].Rows[0].Line.Before;
	FTestTill Broken(R.Purse);
	Broken.bRefuse = true;
	for (const FString& Order : {Track, Item + TEXT("|") + Bonus})
	{
		const FBSForgeAnswer A = R.Session.Ask(Order, R.Access, R.Stats, Broken);
		BS_FALSE("achat refusé", A.bOk);
		BS_TRUE("motif : le prix", A.Reason == EBSForgeRefusal::Cost);
		BS_TRUE("rien de payé", A.Paid.IsEmpty());
	}
	const FBSForgeSheet After = R.Build();
	BS_EQ("rang intact", After.WeaponRank, 0);
	BS_SAME("stat de l'arme intacte", After.Rows[0].Line.Before, TrackBefore);
	BS_FALSE("aucun renfort posé", After.Items[0].bEnchanted);
	BS_SAME("stat du renfort intacte", After.Items[0].Rows[0].Line.Before, BonusBefore);
	BS_EQ("or intact", R.Purse.Amount(TEXT("gold")), 500);
	BS_EQ("sève intacte", R.Purse.Amount(TEXT("sap")), 4);
	BS_TRUE("la même demande passe ensuite", R.Buy(*Track).bOk);
	BS_PASS;
}

BS_TEST(FBSForgeRepaintTest, "BestSlayer.Forge.PageRelueEnPayant")
{
	// Un écran prévenu du paiement redemande la page avant que le rang soit posé : l'achat payé doit quand même aboutir
	struct FNosyTill : FTestTill
	{
		FForgeRun& Run;
		explicit FNosyTill(FForgeRun& In) : FTestTill(In.Purse), Run(In) {}
		virtual bool Pay(const TArray<FBSResourceAmount>& Price) override
		{
			const bool bPaid = FTestTill::Pay(Price);
			Run.Build();
			return bPaid;
		}
	};
	FForgeRun R(TEXT("fantassin"));
	R.Give(500, 9, 2, 4);
	const FString Track = R.Build().Rows[0].Action;
	int32 Cost = 0;
	for (const FBSForgeCost& C : R.Build().Rows[0].Cost) { Cost = Cost == 0 ? C.Need : Cost; }
	R.Purse.Spend({{TEXT("gold"), 500 - Cost}}); // juste de quoi payer une fois
	FNosyTill Till(R);
	BS_TRUE("achat payé et posé", R.Session.Ask(Track, R.Access, R.Stats, Till).bOk);
	BS_EQ("rang monté", R.Build().WeaponRank, 1);
	BS_EQ("payé une fois", R.Purse.Amount(TEXT("gold")), 0);
	BS_PASS;
}

BS_TEST(FBSForgeRequestTest, "BestSlayer.Forge.Demandes")
{
	FString Item;
	FString Bonus;
	BS_TRUE("renfort", FBSForgeSession::ReadEnchant(TEXT("lame|foudre"), Item, Bonus) && Item == TEXT("lame") && Bonus == TEXT("foudre"));
	for (const TCHAR* Bad : {TEXT(""), TEXT("|"), TEXT("a|"), TEXT("|b"), TEXT("a|b|c"), TEXT("track:a")})
	{
		BS_FALSE("pas un renfort bien formé", FBSForgeSession::ReadEnchant(Bad, Item, Bonus));
	}
	// Venue du réseau, une demande tordue est refusée sans rien prendre
	FForgeRun R(TEXT("fantassin"));
	R.Give(500, 9, 2, 4);
	for (const TCHAR* Bad : {TEXT(""), TEXT("a|b|c"), TEXT("lame_aiguisee|foudre")}) { BS_FALSE("refusée", R.Buy(Bad).bOk); }
	BS_EQ("or intact", R.Purse.Amount(TEXT("gold")), 500);
	BS_PASS;
}

BS_TEST(FBSForgeNoticeTest, "BestSlayer.Forge.Abordable")
{
	FForgeRun R(TEXT("breche"));
	R.Give(0, 0, 0, 0);
	BS_FALSE("bourse vide", R.Session.CanAffordSomething(R.Access, R.Stats, R.Purse));
	R.Give(40, 1, 0, 0);
	BS_TRUE("premier rang payable", R.Session.CanAffordSomething(R.Access, R.Stats, R.Purse));
	R.Access.bBetweenWaves = false;
	BS_FALSE("jamais pendant une vague", R.Session.CanAffordSomething(R.Access, R.Stats, R.Purse));
	BS_PASS;
}

BS_TEST(FBSForgeScreenInputTest, "BestSlayer.Forge.Ecran.Commandes")
{
	FForgeRun R(TEXT("fantassin"));
	R.Give(500, 9, 2, 4);
	R.Take(TEXT("lame_aiguisee"));
	R.Take(TEXT("vitalite_rare"));
	FBSForgeScreen S(ForgeData().Texts, R.Build());
	S.Resize(1920.f);
	FString Arg;
	S.Input(EBSMenuInput::Accept);
	BS_TRUE("la touche d'ouverture n'achète pas", S.Events.IsEmpty());
	Settle(S, 0.4f);
	BS_SAME("première voie choisie", S.SelectedRow()->Action, FString(TEXT("track:rallonge")));
	S.Input(EBSMenuInput::Accept);
	BS_SAME("achat demandé", FirstEvent(S, Arg), FString(TEXT("forge_buy")));
	BS_SAME("bonne voie", Arg, FString(TEXT("track:rallonge")));
	S.Input(EBSMenuInput::Up);
	BS_TRUE("la liste boucle", S.SelectedRow()->Kind == EBSForgeRowKind::Locked);
	S.Input(EBSMenuInput::Accept);
	BS_TRUE("ligne verrouillée : refus local", S.Events.IsEmpty());
	BS_TRUE("le refus s'entend", S.Sounds.Contains(EBSMenuSound::Refuse));
	S.Input(EBSMenuInput::NextTab);
	BS_TRUE("onglet Objets", S.IsOnItems());
	const FString One = S.ShownItem()->Id;
	S.Input(EBSMenuInput::Right);
	BS_FALSE("objet suivant", S.ShownItem()->Id == One);
	S.Input(EBSMenuInput::Right);
	BS_SAME("les objets bouclent", S.ShownItem()->Id, One);
	S.Input(EBSMenuInput::PrevTab);
	BS_TRUE("retour à la même ligne", S.SelectedRow()->Kind == EBSForgeRowKind::Locked);
	S.Events.Reset();
	S.Input(EBSMenuInput::Back);
	BS_SAME("Échap ferme", FirstEvent(S, Arg), FString(TEXT("close")));
	BS_PASS;
}

BS_TEST(FBSForgeScreenMouseTest, "BestSlayer.Forge.Ecran.Souris")
{
	FForgeRun R(TEXT("severe"));
	R.Give(500, 9, 2, 4);
	FBSForgeScreen S(ForgeData().Texts, R.Build());
	S.Resize(1920.f);
	Settle(S, 0.4f);
	S.PointerMove({300.f, 290.f});
	S.PointerMove({300.f, 430.f});
	BS_SAME("survoler ne change pas la fiche", S.SelectedRow()->Action, S.GetSheet().Rows[0].Action);
	S.PointerDown({300.f, 430.f});
	S.PointerUp();
	BS_SAME("un clic choisit", S.SelectedRow()->Action, S.GetSheet().Rows[1].Action);
	BS_TRUE("et ne paie jamais", S.Events.IsEmpty());
	S.Tick(0.05f);
	const FBSMenuItem* Pay = S.GetPage().Find(TEXT("pay"));
	BS_TRUE("le bouton existe", Pay != nullptr);
	S.PointerMove({Pay->Rect.X + 30.f, Pay->Rect.Y + 20.f});
	S.PointerDown({Pay->Rect.X + 30.f, Pay->Rect.Y + 20.f});
	BS_EQ("le bouton paie", S.Events.Num(), 1);
	BS_PASS;
}

BS_TEST(FBSForgeScreenLayoutTest, "BestSlayer.Forge.Ecran.MiseEnPage")
{
	// 4:3, 16:10, 16:9, 21:9 ; quatre héros ; bourse garnie ; tout doit tenir et chaque image exister
	for (const float W : {1440.f, 1728.f, 1920.f, 2520.f})
	{
		for (const TCHAR* Hero : {TEXT("fantassin"), TEXT("severe"), TEXT("demain_9"), TEXT("breche")})
		{
			FForgeRun R(Hero);
			R.Give(99999, 9999, 999, 999);
			for (const TCHAR* Id : {TEXT("coeur_reacteur_maudit"), TEXT("cape_dernier_souffle"), TEXT("lame_aiguisee")}) { R.Take(Id); }
			const FString First = R.Build().Rows[0].Action;
			R.Buy(*First);
			R.Buy(*First);
			FBSForgeScreen S(ForgeData().Texts, R.Build());
			S.Resize(W);
			for (int32 Tab = 0; Tab < 2; ++Tab)
			{
				for (int32 K = 0; K < 6; ++K)
				{
					Settle(S, 0.3f);
					FForgeRecorder C(W);
					S.Paint(C);
					BS_EQ("aucune image absente", C.MissingImages.Num(), 0);
					for (const FForgeRecorder::FLine& L : C.Lines)
					{
						BS_TRUE("texte dans l'écran", L.X >= -1.f && L.X + L.W <= W + 1.f && L.Y <= 1080.f);
						BS_FALSE("aucune clé brute", L.Text.StartsWith(TEXT("forge.")) || L.Text.StartsWith(TEXT("FORGE.")) || L.Text.StartsWith(TEXT("sheet.")));
					}
					S.Input(EBSMenuInput::Down);
				}
				S.Input(EBSMenuInput::NextTab);
			}
		}
	}
	// Six crans pour Sévère : ils ne touchent jamais le nom de la voie, même en 4:3
	for (const float W : {1440.f, 1920.f})
	{
		FForgeRun R(TEXT("severe"));
		const FBSForgeSheet Sheet = R.Build();
		FBSForgeScreen S(ForgeData().Texts, R.Build());
		S.Resize(W);
		Settle(S, 1.f);
		FForgeRecorder C(W);
		S.Paint(C);
		int32 Checked = 0;
		int32 Tracks = 0;
		for (const FBSForgeSheetRow& Row : Sheet.Rows)
		{
			if (Row.Kind != EBSForgeRowKind::Track) { continue; }
			++Tracks;
			const FString Rank = FString::FromInt(Row.Rank) + TEXT(" / ") + FString::FromInt(Row.Max);
			for (const FForgeRecorder::FLine& L : C.Lines)
			{
				if (!(L.Text == Row.Label)) { continue; }
				for (const FForgeRecorder::FLine& K : C.Lines)
				{
					if (K.Text == Rank && FMath::Abs(K.Y - L.Y) < 40.f && L.X < K.X)
					{
						BS_TRUE("nom de voie à gauche des crans", L.X + L.W <= K.X + K.W - 4.f - ((Row.Max > 4 ? 21.f : 28.f) * static_cast<float>(Row.Max) - 6.f));
						++Checked;
					}
				}
			}
		}
		BS_EQ("chaque nom de voie écrit en entier", Checked, Tracks);
	}
	BS_PASS;
}

BS_TEST(FBSForgeScreenPreviewTest, "BestSlayer.Forge.Ecran.Apercus")
{
	const auto Shot = [](FBSForgeScreen& S, float W, const char* Name)
	{
		FForgeRecorder C(W);
		S.Paint(C);
		C.Save(Name);
		return C.Calls;
	};
	{
		FForgeRun R(TEXT("fantassin"));
		R.Give(248, 5, 1, 2);
		for (const TCHAR* Id : {TEXT("lame_aiguisee"), TEXT("reflexes_vifs"), TEXT("cape_dernier_souffle")}) { R.Take(Id); }
		R.Buy(TEXT("track:rallonge"));
		FBSForgeScreen S(ForgeData().Texts, R.Build());
		S.Resize(1920.f);
		Settle(S, 1.f);
		BS_TRUE("dessine", Shot(S, 1920.f, "forge-arme") > 100);
		const FBSForgeAnswer A = R.Buy(TEXT("track:rallonge"));
		S.Refresh(R.Build());
		S.Answer(A.Text, A.bOk);
		Settle(S, 0.14f);
		Shot(S, 1920.f, "forge-frappe");
		Settle(S, 1.f);
		S.Input(EBSMenuInput::Down);
		Settle(S, 0.5f);
		S.Input(EBSMenuInput::Accept);
		Settle(S, 0.4f);
		Shot(S, 1920.f, "forge-refus");
		S.Input(EBSMenuInput::NextTab);
		Settle(S, 0.6f);
		Shot(S, 1920.f, "forge-objets");
		FBSForgeScreen Pad(ForgeData().Texts, R.Build());
		Pad.Env.bPad = true;
		Pad.Resize(1440.f);
		Settle(Pad, 1.f);
		Shot(Pad, 1440.f, "forge-4-3-manette");
	}
	for (const TCHAR* Hero : {TEXT("severe"), TEXT("demain_9"), TEXT("breche")})
	{
		FForgeRun R(Hero);
		R.Give(640, 12, 3, 0);
		const FString First = R.Build().Rows[0].Action;
		R.Buy(*First);
		R.Buy(*First);
		R.Buy(TEXT("tranchant"));
		FBSForgeScreen S(ForgeData().Texts, R.Build());
		S.Resize(1920.f);
		Settle(S, 2.3f);
#ifdef BS_CLOUD_TESTS
		Shot(S, 1920.f, (std::string("forge-") + Hero).c_str());
#endif
		S.Input(EBSMenuInput::NextTab);
		Settle(S, 0.5f);
		FForgeRecorder C(1920.f);
		S.Paint(C);
		BS_TRUE("onglet vide expliqué", C.HasText(ForgeData().Texts.Get(R.Build().ItemsHint()).Mid(0, 12)));
	}
	BS_PASS;
}

BS_TEST(FBSForgeUnlockTest, "BestSlayer.Forge.Ecran.MutationsOuvertes")
{
	FForgeRun R(TEXT("severe"));
	R.Give(900, 20, 9, 0);
	const FString First = R.Build().Rows[0].Action;
	FBSForgeScreen S(ForgeData().Texts, R.Build());
	S.Resize(1920.f);
	Settle(S, 1.f);
	const auto Forge = [&](const FString& What)
	{
		const FBSForgeAnswer A = R.Buy(*What);
		S.Refresh(R.Build());
		S.Answer(A.Text, A.bOk);
		return S.JustUnlocked();
	};
	BS_FALSE("rang 1 : rien ne s'ouvre", Forge(First));
	Settle(S, 1.f);
	BS_TRUE("rang 2 : les mutations s'ouvrent", Forge(First));
	Settle(S, 0.35f);
	{
		FForgeRecorder C(1920.f);
		S.Paint(C);
		C.Save("forge-ouverture");
	}
	Settle(S, 0.65f);
	BS_FALSE("l'annonce ne se répète pas", S.JustUnlocked());
	BS_FALSE("ni au rang suivant", Forge(R.Build().Rows[1].Action));
	BS_PASS;
}

// --- Avis entre les vagues, onde d'entraînement ------------------------------------------------------------------------

BS_TEST(FBSForgePlateTest, "BestSlayer.Forge.Avis")
{
	using namespace BSForgeTestUtil;
	FBSForgeNotice N;
	N.Tick(1.f);
	BS_FALSE("rien pendant une vague", N.IsShown());
	N.bWanted = true;
	N.bCanPay = true;
	for (int32 I = 0; I < 20; ++I) { N.Tick(0.05f); }
	BS_TRUE("visible entre les vagues", N.IsShown());
	const auto Shot = [&N](float W, const char* Name)
	{
		FForgeRecorder C(W);
		N.Paint(C, ForgeData().Texts);
		C.Save(Name);
		const FBSMenuRect R = N.Rect(C, ForgeData().Texts);
		return R.X >= 0.f && R.Right() <= W && R.Y > 130.f && C.HasText(ForgeData().Texts.Get(TEXT("forge.available")));
	};
	BS_TRUE("clavier, dans l'écran, sous la série", Shot(1920.f, "avis-forge"));
	N.bPad = true;
	N.bCanPay = false;
	BS_TRUE("manette en 4:3", Shot(1440.f, "avis-forge-manette"));
	N.bWanted = false;
	N.Tick(1.f);
	BS_FALSE("effacé quand la vague part", N.IsShown());
	BS_PASS;
}

BS_TEST(FBSForgeCallTest, "BestSlayer.Forge.AppelPendantLaVague")
{
	FBSForgeCall Call;
	BS_FALSE("rien demandé, rien ne s'ouvre", Call.Take(true, false));
	const FString Yes = Call.Press();
	BS_FALSE("pas pendant la vague", Call.Take(false, false));
	BS_FALSE("ni par-dessus un choix de cartes", Call.Take(true, true));
	BS_TRUE("dès que la forge accepte", Call.Take(true, false));
	BS_FALSE("une seule fois", Call.Take(true, false));
	Call.Press();
	const FString No = Call.Press();
	BS_TRUE("un deuxième appui annule, et le dit autrement", !No.IsEmpty() && !Yes.IsEmpty() && !(No == Yes));
	BS_FALSE("annulé", Call.Take(true, false));
	BS_PASS;
}

BS_TEST(FBSForgeInteractTest, "BestSlayer.Forge.Ecran.TouchePourFermer")
{
	using namespace BSForgeTestUtil;
	FForgeRun R(TEXT("fantassin"));
	FBSForgeScreen S(ForgeData().Texts, R.Build());
	S.Resize(1920.f);
	S.Input(EBSMenuInput::Interact);
	BS_FALSE("l'appui qui ouvre ne referme pas", S.HasEvent(TEXT("close")));
	S.Tick(0.4f);
	S.Input(EBSMenuInput::Interact);
	BS_TRUE("la même touche referme", S.HasEvent(TEXT("close")));
	BS_TRUE("et la partie attend qu'elle remonte", S.IsClosedByInteract());
	FBSForgeScreen Esc(ForgeData().Texts, R.Build());
	Esc.Resize(1920.f);
	Esc.Tick(0.4f);
	Esc.Input(EBSMenuInput::Back);
	BS_TRUE("Échap ferme aussi", Esc.HasEvent(TEXT("close")));
	BS_FALSE("sans bloquer la touche", Esc.IsClosedByInteract());
	BS_PASS;
}

BS_TEST(FBSHubPracticeTest, "BestSlayer.Hub.OndeEntrainement")
{
	using EBeat = FBSHubPractice::EBeat;
	FBSHubPractice P;
	const float Dt = 0.01f;
	float At = 0.f;
	float FirstWindup = -1.f;
	float FirstHit = -1.f;
	float SecondHit = -1.f;
	bool bGuard = true;
	int32 Missed = 0;
	for (int32 I = 0; I < 1000; ++I)
	{
		At = static_cast<float>(I + 1) * Dt;
		const EBeat Beat = P.Tick(Dt, true, bGuard);
		if (Beat == EBeat::Windup && FirstWindup < 0.f) { FirstWindup = At; }
		if (Beat == EBeat::Blocked) { (FirstHit < 0.f ? FirstHit : SecondHit) = At; }
		if (SecondHit > 0.f) { bGuard = false; }
		if (Beat == EBeat::Missed) { ++Missed; }
	}
	BS_NEAR("première onde", FirstWindup, FBSHubPractice::FirstS, 0.03f);
	BS_NEAR("élan", FirstHit - FirstWindup, FBSHubPractice::WindupS, 0.03f);
	BS_NEAR("rythme", SecondHit - FirstHit, FBSHubPractice::RestS + FBSHubPractice::WindupS, 0.05f);
	BS_TRUE("sans garde, l'onde passe sans blesser", Missed >= 1);
	P.Tick(Dt, false, false);
	BS_NEAR("loin : l'élan retombe", P.Windup(), 0.f, 1e-6f);
	BS_PASS;
}

/** hub.gd > _record_training_hit : reprise, finisher de plongée, tranche et percée au rappel. */
BS_TEST(FBSForgeGuestMirrorTest, "BestSlayer.Forge.GuestMirror")
{
	// En ligne : l'hôte paie et tire, l'invité rejoue l'état reçu sur ses propres stats, sans rien tirer
	FForgeRun Host(TEXT("fantassin"));
	FForgeRun Guest(TEXT("fantassin"));
	Host.Access.bSolo = Guest.Access.bSolo = false;
	Host.Give(5000, 90, 90, 90);
	TArray<FBSItemDef> Picked;
	const auto Take = [&](const TCHAR* Id)
	{
		const FBSItemDef Item = Host.Shipped.Item(Id);
		for (FForgeRun* R : { &Host, &Guest })
		{
			ForgeData().Items.StatMap.Apply(R->Stats, Item.Stats, FString(TEXT("item:")) + Id);
			R->Match.Add(Item, R->Stats, true);
		}
		Picked.Add(Item);
		Host.Session.NoteAll(Picked);
	};
	const auto Follow = [&]
	{
		Guest.Purse.Restore(Host.Purse.Snapshot());
		Guest.Session.NoteAll(Picked);
		Guest.Session.Restore(Host.Session.GetForge().Snapshot(), Guest.Stats);
		return Guest.Session.Build(Guest.Access, Guest.Stats, Guest.Purse, nullptr);
	};
	Take(TEXT("lame_aiguisee"));
	int32 Bought = 0;
	int32 Enchanted = 0;
	for (int32 Turn = 0; Turn < 12; ++Turn)
	{
		if (Turn == 4) { Take(TEXT("vitalite_rare")); }
		Host.Build();
		const FBSForgeSheet Seen = Follow();
		FString Request;
		for (const FBSForgeSheetRow& Row : Seen.Rows)
		{
			if (Request.IsEmpty() && Row.CanBuy()) { Request = Row.Action; }
		}
		for (const FBSForgeSheetItem& Item : Seen.Items)
		{
			BS_TRUE("les propositions de l'hôte arrivent", Item.Rows.Num() > 0);
			for (const FBSForgeSheetRow& Row : Item.Rows)
			{
				if (Turn % 3 == 1 && Row.CanBuy()) { Request = Item.Id + TEXT("|") + Row.Action; }
			}
		}
		if (Request.IsEmpty()) { break; }
		const FBSForgeAnswer Answer = Host.Buy(*Request);
		BS_TRUE("ce que l'invité voit achetable l'est chez l'hôte", Answer.bOk);
		(Request.Contains(TEXT("|")) ? Enchanted : Bought) += 1;
		Follow();
		BS_SAME("même phrase des deux côtés", Guest.Session.Told(Request, Answer.Reason).Text, Answer.Text);
		for (const FBSStatValue& Stat : Host.Stats.All())
		{
			BS_NEAR("mêmes stats, posées une seule fois", Guest.Stats.Get(Stat.Def.Name), Stat.Get(), 0.0001f);
		}
	}
	BS_TRUE("rangs et renforts essayés", Bought >= 3 && Enchanted == 2);
	Host.Access.bBetweenWaves = false;
	const FBSForgeAnswer Late = Host.Buy(TEXT("tranchant"));
	BS_TRUE("trop tard : la vague court", !Late.bOk && Late.Reason == EBSForgeRefusal::Unavailable && Late.Paid.Num() == 0);
	BS_SAME("le refus se dit pareil", Guest.Session.Told(TEXT("tranchant"), Late.Reason).Text, Late.Text);
	BS_PASS;
}

BS_TEST(FBSHubMovesTest, "BestSlayer.Hub.Enchainements")
{
	const FString Combo(TEXT("combo"));
	const FString Finisher(TEXT("finisher"));
	const FString Rush(TEXT("dash_attack"));
	const FString Plunge(TEXT("plunge"));
	FBSHubMoves M;
	BS_EQ("coup simple", M.Read(Combo, false, 0.5f).Num(), 0);
	BS_EQ("percée seule", M.Read(Rush, false, 1.f).Num(), 0);
	TArray<FString> Out = M.Read(Combo, false, 1.6f);
	BS_TRUE("reprise après percée", Out.Num() == 1 && Out[0] == FString(TEXT("dash")));
	BS_EQ("la reprise ne compte qu'une fois", M.Read(Combo, false, 1.9f).Num(), 0);
	M.Read(Rush, false, 3.f);
	BS_EQ("trop tard", M.Read(Combo, false, 3.f + FBSHubMoves::LinkS + 0.1f).Num(), 0);
	M.Read(Plunge, false, 5.f);
	Out = M.Read(Finisher, false, 5.7f);
	BS_TRUE("finisher après plongée", Out.Num() == 1 && Out[0] == FString(TEXT("plunge_finisher")));
	Out = M.Read(Combo, true, 8.f);
	BS_TRUE("tranche au rappel", Out.Num() == 1 && Out[0] == FString(TEXT("return_cut")));
	Out = M.Read(Rush, true, 9.f);
	BS_TRUE("percée au rappel", Out.Num() == 1 && Out[0] == FString(TEXT("return_dash")));
	BS_PASS;
}

BS_TEST(FBSHubTourTest, "BestSlayer.Hub.Tour")
{
	const TArray<BSHubTour::FStop>& Stops = BSHubTour::Stops();
	BS_TRUE("vue de jeu d'abord", Stops.Num() >= 5 && Stops[0].bGameView && !Stops[0].bNoShadow);
	BS_TRUE("ombres coupées en dernier", Stops.Last().bNoShadow);
	int32 Strikes = 0;
	for (int32 I = 0; I < Stops.Num(); ++I)
	{
		Strikes += Stops[I].bStrike ? 1 : 0;
		BS_TRUE("une vue regarde quelque part", Stops[I].bGameView || (Stops[I].Target - Stops[I].Eye).Size() > 1.f);
		for (int32 J = 0; J < I; ++J) { BS_FALSE("noms de fichiers distincts", FString(Stops[I].Name) == FString(Stops[J].Name)); }
	}
	BS_EQ("un seul coup", Strikes, 1);
	BS_EQ("aucune image", BSHubTour::Measure({}).Count, 0);
	TArray<float> Ms;
	for (int32 I = 0; I < 100; ++I) { Ms.Add(I == 40 ? 30.f : 10.f); }
	const BSHubTour::FFrames F = BSHubTour::Measure(Ms);
	BS_NEAR("moyenne", F.MeanMs, 10.2f, 0.001f);
	BS_NEAR("1 % les plus lentes", F.P99Ms, 30.f, 0.001f);
	BS_NEAR("pire", F.WorstMs, 30.f, 0.001f);
	BS_PASS;
}

#endif
