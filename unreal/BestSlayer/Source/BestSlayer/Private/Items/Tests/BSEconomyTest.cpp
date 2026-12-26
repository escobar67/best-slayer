// Économie de la partie (BestSlayer.Economie.*) : cartes croisées, gestes, mutations, Brasier, dette et relance, avec les
// réglages d'Unreal. Au cloud seulement : le PC joue ses tests avec les données de Godot (Data/reglages/README.md).

#include "../../Tests/BSTestMacros.h"

#ifdef BS_CLOUD_TESTS

#include "../../Hub/Tests/BSForgeTestCanvas.h"
#include "../../Hub/Tests/BSForgeTestData.h"
#include "BSItemArenaDouble.h"
#include "Hub/BSForgeScreen.h"
#include "Items/BSItemFeed.h"
#include "Progression/BSLootOffer.h"

#include <cstdio>
#include <cstdlib>

#ifndef BS_SAME
#define BS_SAME(What, A, B) BS_TRUE(What, (A) == (B))
#endif

namespace BSEconomyTestUtil
{
	using FArena = BSItemEffectsTestUtil::FArenaDouble;
	using BSForgeTestUtil::FForgeRun;
	const TCHAR* const Heroes[4] = {TEXT("fantassin"), TEXT("breche"), TEXT("severe"), TEXT("demain_9")};

	/** Une demi-vague jouée au cordeau : attaques, finisher, étiquettes du kit, compétence, dash, coups reçus, éliminations. */
	void PlayHalfWave(FArena& A)
	{
		const auto Run = [&A](int32 Ticks)
		{
			for (int32 I = 0; I < Ticks; ++I)
			{
				++A.Tick;
				A.Effects.Tick();
			}
		};
		for (int32 Round = 0; Round < 3; ++Round)
		{
			A.Effects.OnSkillUsed();
			for (const TCHAR* Tag : {TEXT("blade"), TEXT("remparts"), TEXT("detonation_braise"), TEXT("retour_marque")})
			{
				A.Effects.OnKitHit(1, FVector(3, 0, 0), Tag);
				Run(6);
			}
			for (int32 I = 0; I < 7; ++I)
			{
				A.Effects.OnAttackHits(1, FVector(2, 0, 0));
				Run(9);
			}
			A.Effects.OnFinisher(FVector(2, 0, 0));
			Run(30);
			A.Hurt(8.f, 1);
			Run(20);
			A.Hurt(8.f, 1);
			A.Effects.OnFinisher(FVector(2, 0, 0));
			A.Effects.OnDashStart(FVector(0, 0, 0));
			Run(12);
			A.Effects.OnDashEnd(FVector(0, 0, 0), FVector(4, 0, 0));
			for (int32 I = 0; I < 4; ++I)
			{
				A.Effects.OnKill(900 + static_cast<uint64>(I), FVector(3, 1, 0), FString(TEXT("attack")));
				A.Effects.OnAttackHits(1, FVector(2, 0, 0));
				Run(10);
			}
			Run(90);
		}
	}

	/** Ce qu'un effet a changé à cette demi-vague. */
	struct FOutcome
	{
		float Damage = 0.f;
		float Moved = 0.f;
		float Stunned = 0.f;
		float Life = 0.f;
		float Cuts = 0.f;
		int32 Resets = 0;
		int32 Fired = 0;
	};
	FOutcome Judge(const FString& Special, float Health = 100.f)
	{
		FArena A(true);
		A.Health = Health;
		A.MaxHealth = 200.f;
		A.Armor = 40.f;
		for (const FVector& P : {FVector(2, 0, 0), FVector(3, 1, 0), FVector(-2, 1, 0), FVector(5, 0, 0), FVector(1, 4, 0), FVector(3, -3, 0)})
		{
			A.AddFoe(P.X, P.Y, 100000.f);
		}
		if (!Special.IsEmpty()) { A.Wear(*Special); }
		PlayHalfWave(A);
		FOutcome Out;
		for (const FArena::FHitLog& L : A.Log)
		{
			Out.Damage += L.Hit.Damage;
			Out.Moved += L.Hit.Knockback;
			Out.Stunned += L.Hit.StunSeconds;
		}
		Out.Life = A.Health;
		Out.Cuts = A.SkillCut + A.DashCut;
		Out.Resets = A.DashResets;
		Out.Fired = A.Effects.GetMoves().Fired;
		return Out;
	}
	bool Differs(const FOutcome& A, const FOutcome& B)
	{
		return A.Damage > B.Damage + 1.f || A.Life > B.Life + 0.5f || A.Cuts > B.Cuts + 0.1f || A.Resets > B.Resets || A.Stunned > B.Stunned + 0.1f;
	}

	void MaxWeapon(FForgeRun& R)
	{
		const FBSForgeHero* Hero = R.Data.Items.Forge.FindHero(R.Session.GetHeroId());
		for (const FBSForgeTrack& T : Hero->Tracks)
		{
			for (int32 I = 0; I < T.MaxRank && R.Session.GetForge().WeaponRank() < R.Data.Items.Forge.MaxRank; ++I)
			{
				R.Purse.SetAmount(TEXT("gold"), 5000);
				R.Purse.SetAmount(TEXT("ferrite"), 99);
				R.Buy(*T.Action());
			}
		}
	}
}

using namespace BSEconomyTestUtil;

// --- Cartes --------------------------------------------------------------------------------------------------------------

BS_TEST(FBSEconomyLadder, "BestSlayer.Economie.Cartes.UneRareteNeMontreJamaisMoins")
{
	const BSItemsTestData::FShipped S(true);
	BS_EQ("données lisibles", S.Errors.Num(), 0);
	int32 Compared = 0;
	for (const FBSItemDef& Low : S.Data.Catalog.Items)
	{
		if (!Low.Hero.IsEmpty() || Low.IsBlend() || Low.Family.IsEmpty()) { continue; }
		for (const FBSItemDef& High : S.Data.Catalog.Items)
		{
			if (!High.Hero.IsEmpty() || High.IsBlend() || High.Family != Low.Family || High.RarityRank() <= Low.RarityRank()) { continue; }
			for (const FBSItemStat& L : Low.Stats)
			{
				for (const FBSItemStat& H : High.Stats)
				{
					if (!(L.Key == H.Key) || L.Value * H.Value <= 0.0) { continue; }
					++Compared;
					if (FMath::Abs(H.Value) + 1e-6 < FMath::Abs(L.Value))
					{
						std::printf("   %s %.3f < %s %.3f\n", *High.Id, H.Value, *Low.Id, L.Value);
						BS_TRUE("la carte plus rare montre un chiffre au moins égal", false);
					}
				}
			}
		}
	}
	BS_TRUE("des dizaines de paires comparées", Compared >= 24);
	const FBSItemDef Heart = S.Item(TEXT("coeur_reacteur_maudit"));
	const FBSItemDef Eye = S.Item(TEXT("oeil_chasseur"));
	double Mult = 0.0;
	double Life = 0.0;
	for (const FBSItemStat& One : Heart.Stats)
	{
		if (One.Key == TEXT("damage_mult")) { Mult = One.Value; }
		if (One.Key == TEXT("damage_mult_x")) { Mult = One.Value - 1.0; }
		if (One.Key == TEXT("max_health_x")) { Life = One.Value; }
	}
	BS_NEAR("Cœur : +35 % de dégâts", Mult, 0.35, 1e-6);
	BS_NEAR("Cœur : −25 % de PV max", Life, 0.75, 1e-6);
	BS_EQ("Œil : deux exemplaires au plus", Eye.MaxStacks, 2);
	BS_PASS;
}

BS_TEST(FBSEconomyBlends, "BestSlayer.Economie.Cartes.CroiseesQuandLesDeuxFamillesSontLa")
{
	const BSItemsTestData::FShipped S(true);
	const BSItemsTestData::FShipped Godot;
	int32 Blends = 0;
	TArray<FString> Pairs;
	for (const FBSItemDef& Item : S.Data.Catalog.Items)
	{
		if (!Item.IsBlend()) { continue; }
		++Blends;
		BS_FALSE("deux familles différentes", Item.Family == Item.With);
		BS_FALSE("un geste à elle", Item.Special.IsEmpty());
		BS_TRUE("un texte", Item.Description.Len() > 10);
		const FString Pair = Item.Family < Item.With ? Item.Family + Item.With : Item.With + Item.Family;
		BS_FALSE("paire unique", Pairs.Contains(Pair));
		Pairs.Add(Pair);
		TArray<FBSItemDef> Offer = {Item};
		FBSInventory Owned;
		BSLootOffer::DropUnreadyBlends(Offer, S.Data.Catalog, Owned);
		BS_EQ("sans rien : absente", Offer.Num(), 0);
		const auto FirstOf = [&S](const FString& Family)
		{
			for (const FBSItemDef& One : S.Data.Catalog.Items) { if (One.Family == Family && One.With.IsEmpty() && One.Hero.IsEmpty()) { return One.Id; } }
			return FString();
		};
		Owned.Add(FirstOf(Item.Family));
		Offer = {Item};
		BSLootOffer::DropUnreadyBlends(Offer, S.Data.Catalog, Owned);
		BS_EQ("une famille : toujours absente", Offer.Num(), 0);
		Owned.Add(FirstOf(Item.With));
		Offer = {Item};
		BSLootOffer::DropUnreadyBlends(Offer, S.Data.Catalog, Owned);
		BS_EQ("les deux : proposée", Offer.Num(), 1);
	}
	BS_EQ("12 cartes croisées", Blends, 12);
	for (const FBSItemDef& Item : Godot.Data.Catalog.Items) { BS_FALSE("aucune chez Godot", Item.IsBlend()); }
	BS_PASS;
}

BS_TEST(FBSEconomyGestures, "BestSlayer.Economie.Gestes.ChacunChangeLaPartie")
{
	const BSItemsTestData::FShipped S(true);
	const TArray<FBSItemGesture>& All = S.Data.Effects.Gestures;
	const FOutcome Bare = Judge(FString());
	const FOutcome Weak = Judge(FString(), 60.f);
	int32 Changed = 0;
	for (const FBSItemGesture& G : All)
	{
		const bool bLow = G.BelowHealth > 0.f;
		const FOutcome With = Judge(G.Id, bLow ? 60.f : 100.f);
		if (std::getenv("BS_ECONOMIE_TABLE") != nullptr)
		{
			std::printf("   %-28s partis %3d  dégâts %6.0f  étourdi %4.1f s  vie %+5.1f  recharge −%.1f s  dash rendu %d\n", *G.Id, With.Fired, With.Damage,
				With.Stunned, With.Life - (bLow ? Weak : Bare).Life, With.Cuts, With.Resets);
		}
		const bool bDid = Differs(With, bLow ? Weak : Bare);
		if (!bDid) { std::printf("   %s : aucun effet mesuré\n", *G.Id); }
		BS_TRUE("le geste change la demi-vague", bDid);
		Changed += bDid ? 1 : 0;
	}
	BS_TRUE("cartes, mutations et braises", Changed >= 24 + 6 + 12);
	BS_PASS;
}

BS_TEST(FBSEconomyEveryCardSpecial, "BestSlayer.Economie.Gestes.AucunNomDansLeVide")
{
	const BSItemsTestData::FShipped S(true);
	const auto Known = [&S](const FString& Id)
	{
		for (const FBSItemGesture& G : S.Data.Effects.Gestures) { if (G.Id == Id) { return true; } }
		return false;
	};
	for (const FBSItemDef& Item : S.Data.Catalog.Items)
	{
		if (FBSItemGesture::IsGestureTag(Item.Special)) { BS_TRUE("la carte porte un geste écrit", Known(Item.Special)); }
	}
	for (const FBSForgeMutation& M : S.Data.Forge.Mutations)
	{
		if (!M.Hero.IsEmpty()) { BS_TRUE("la mutation porte un geste écrit", Known(M.Special)); }
	}
	BS_EQ("une braise par famille", S.Data.Forge.Embers.Num(), 6);
	for (const FBSTextPair& E : S.Data.Forge.Embers) { BS_TRUE("la braise porte un geste écrit", Known(E.Value)); }
	BS_PASS;
}

BS_TEST(FBSEconomyMagnet, "BestSlayer.Economie.Gestes.AimantTireLesEnnemis")
{
	FArena A(true);
	A.Wear(TEXT("geste_aimant"));
	const uint64 Foe = A.AddFoe(4.0, 0.0);
	// Chaque frappe en touche dix : les frappes comptent, pas les ennemis
	for (int32 I = 0; I < 8; ++I)
	{
		for (int32 K = 0; K < 10; ++K) { A.Effects.OnAttackHits(1, FVector(2, 0, 0), false, I + 1); }
		A.Tick += 10;
	}
	BS_EQ("pas avant 9 coups", A.Hits(TEXT("geste_aimant")), 0);
	A.Effects.OnAttackHits(10, FVector(2, 0, 0), false, 9);
	BS_EQ("au neuvième", A.Hits(TEXT("geste_aimant"), Foe), 1);
	// Le recul part de derrière la cible : il la ramène vers le héros
	BS_TRUE("le recul la ramène", A.Log[0].Hit.From.X > 4.0);
	BS_PASS;
}

// --- Forge : mutations -----------------------------------------------------------------------------------------------------

BS_TEST(FBSEconomyMutations, "BestSlayer.Economie.Mutations.SixParHerosDeuxParPartie")
{
	for (const TCHAR* Hero : Heroes)
	{
		FForgeRun R(Hero, true);
		R.Give(5000, 99, 9, 0);
		FBSForgeSheet Sheet = R.Build();
		BS_EQ("six mutations", Sheet.Mutations.Num(), 6);
		for (int32 I = 0; I < 6; I += 2) { BS_SAME("rangées par paires", Sheet.Mutations[I].Pair, Sheet.Mutations[I + 1].Pair); }
		for (const FBSForgeSheetRow& Row : Sheet.Mutations)
		{
			BS_FALSE("fermée sous +2", Row.CanBuy());
			BS_TRUE("mais lisible : une phrase courte", Row.Desc.Len() > 15 && Row.Desc.Len() <= 95);
		}
		BS_FALSE("achat refusé", R.Buy(*Sheet.Mutations[0].Action).bOk);
		MaxWeapon(R);
		R.Give(5000, 99, 9, 0);
		const FString First = Sheet.Mutations[0].Action;
		const FString Twin = Sheet.Mutations[1].Action;
		const FString Second = Sheet.Mutations[2].Action;
		const FString Third = Sheet.Mutations[4].Action;
		BS_TRUE("première prise", R.Buy(*First).bOk);
		BS_TRUE("l'autre voie se ferme", R.Buy(*Twin).Reason == EBSForgeRefusal::PathClosed);
		BS_TRUE("deuxième paire ouverte", R.Buy(*Second).bOk);
		BS_TRUE("pas de troisième", R.Buy(*Third).Reason == EBSForgeRefusal::MutationMax);
		BS_FALSE("les anciennes ne sont plus vendues", R.Buy(TEXT("tranchant")).bOk);
		const TArray<FString>& Gifts = R.Session.GetForge().Snapshot().Gifts;
		BS_EQ("deux effets donnés au héros", Gifts.Num(), 2);
		BS_SAME("le bon geste", Gifts[0], FString(TEXT("geste_")) + First);
		for (const TCHAR* Other : Heroes)
		{
			if (FString(Other) == Hero) { continue; }
			FForgeRun O(Other, true);
			MaxWeapon(O);
			O.Give(5000, 99, 9, 0);
			BS_FALSE("un autre héros ne peut pas la prendre", O.Buy(*First).bOk);
		}
	}
	BS_PASS;
}

BS_TEST(FBSEconomyMutationsRestore, "BestSlayer.Economie.Mutations.RepriseEtTriche")
{
	FForgeRun R(TEXT("fantassin"), true);
	MaxWeapon(R);
	R.Give(5000, 99, 9, 0);
	R.Buy(TEXT("lame_fendue"));
	FBSForgeSnapshot Kept = R.Session.GetForge().Snapshot();
	Kept.Mutations.Add(TEXT("lame_aimant"));
	Kept.Mutations.Add(TEXT("contre_pied"));
	Kept.Gifts.Add(TEXT("last_breath"));
	FForgeRun Again(TEXT("fantassin"), true);
	Again.Session.Restore(Kept, Again.Stats);
	const FBSForgeSnapshot& Back = Again.Session.GetForge().Snapshot();
	BS_TRUE("la paire reste exclusive", Back.Mutations.Contains(TEXT("lame_fendue")) && !Back.Mutations.Contains(TEXT("lame_aimant")));
	BS_FALSE("un effet étranger à la forge ne passe pas", Back.Gifts.Contains(TEXT("last_breath")));
	BS_TRUE("le geste acheté revient", Back.Gifts.Contains(TEXT("geste_lame_fendue")));
	BS_PASS;
}

BS_TEST(FBSEconomyBasic, "BestSlayer.Economie.Mutations.LeDebordementGardeLesSiennes")
{
	FForgeRun R(TEXT("severe"), true);
	R.Session.SetBasic(true);
	MaxWeapon(R);
	R.Give(5000, 99, 9, 0);
	R.Purse.SetAmount(TEXT("rift_dust"), 9);
	R.Purse.SetAmount(TEXT("ash"), 9);
	R.Take(TEXT("lame_aiguisee"));
	const FBSForgeSheet Sheet = R.Build();
	BS_EQ("pas d'onglet", Sheet.Mutations.Num(), 0);
	int32 Old = 0;
	for (const FBSForgeSheetRow& Row : Sheet.Rows)
	{
		Old += Row.Kind == EBSForgeRowKind::Mutation ? 1 : 0;
		BS_FALSE("ni dette ni relance", Row.Kind == EBSForgeRowKind::Debt || Row.Kind == EBSForgeRowKind::Reroll);
	}
	BS_EQ("Tranchant et Résonance", Old, 2);
	BS_TRUE("Tranchant se vend", R.Buy(TEXT("tranchant")).bOk);
	BS_FALSE("pas de dette", R.Buy(TEXT("debt")).bOk);
	BS_FALSE("pas de relance", R.Buy(TEXT("reroll")).bOk);
	BS_FALSE("rien ne brûle", R.Buy(TEXT("burn:lame_aiguisee")).bOk);
	BS_PASS;
}

// --- Forge : Brasier, dette, relance ---------------------------------------------------------------------------------------

BS_TEST(FBSEconomyBurn, "BestSlayer.Economie.Brasier.UnObjetContreUneBraise")
{
	FForgeRun R(TEXT("fantassin"), true);
	R.Take(TEXT("lame_aiguisee"));
	R.Take(TEXT("puissance_rare"));
	const float Armed = R.Stats.Get(TEXT("damage_mult"));
	R.Purse.SetAmount(TEXT("ash"), 1);
	BS_TRUE("1 cendre ne suffit pas", R.Buy(TEXT("burn:puissance_rare")).Reason == EBSForgeRefusal::Cost);
	R.Purse.SetAmount(TEXT("ash"), 5);
	BS_TRUE("brûlé", R.Buy(TEXT("burn:puissance_rare")).bOk);
	BS_EQ("2 cendres dépensées", R.Purse.Amount(TEXT("ash")), 3);
	const FBSForgeSnapshot State = R.Session.GetForge().Snapshot();
	BS_TRUE("son effet part", State.Gifts.Contains(TEXT("-geste_coup_de_grace")));
	BS_TRUE("la braise de Puissance arrive", State.Gifts.Contains(TEXT("geste_braise_puissance")));
	FForgeRun Bare(TEXT("fantassin"), true);
	Bare.Take(TEXT("lame_aiguisee"));
	BS_TRUE("ses bonus partent", R.Stats.Get(TEXT("damage_mult")) < Armed);
	BS_NEAR("exactement ceux de l'objet", R.Stats.Get(TEXT("damage_mult")), Bare.Stats.Get(TEXT("damage_mult")), 1e-4);
	BS_TRUE("une seule fois", R.Buy(TEXT("burn:puissance_rare")).Reason == EBSForgeRefusal::Burned);
	BS_TRUE("le deuxième coûte 3", R.Buy(TEXT("burn:lame_aiguisee")).bOk && R.Purse.Amount(TEXT("ash")) == 0);
	R.Take(TEXT("puissance_legendaire"));
	R.Purse.SetAmount(TEXT("ash"), 9);
	BS_TRUE("un légendaire ne brûle pas", R.Buy(TEXT("burn:puissance_legendaire")).Reason == EBSForgeRefusal::NotBurnable);
	FForgeRun Again(TEXT("fantassin"), true);
	Again.Take(TEXT("lame_aiguisee"));
	Again.Take(TEXT("puissance_rare"));
	Again.Session.Restore(State, Again.Stats);
	BS_NEAR("reprise : mêmes stats", Again.Stats.Get(TEXT("damage_mult")), Bare.Stats.Get(TEXT("damage_mult")), 1e-4);
	FBSItemSpecials Early;
	Early.Drop(TEXT("x"));
	Early.Add(TEXT("x"));
	BS_EQ("retiré avant d'arriver : rien ne reste", Early.Count(TEXT("x")), 0);
	BS_PASS;
}

BS_TEST(FBSEconomyDebt, "BestSlayer.Economie.Dette.UneMortEffaceeContreDesPv")
{
	FForgeRun R(TEXT("breche"), true);
	const float Full = R.Stats.Get(TEXT("max_health"));
	R.Purse.SetAmount(TEXT("rift_dust"), 8);
	BS_TRUE("signée", R.Buy(TEXT("debt")).bOk);
	BS_EQ("3 poussières", R.Purse.Amount(TEXT("rift_dust")), 5);
	BS_NEAR("12 % des PV max tout de suite", R.Stats.Get(TEXT("max_health")), Full * 0.88f, 0.6);
	R.Purse.SetAmount(TEXT("rift_dust"), 50);
	BS_TRUE("pas de deuxième", R.Buy(TEXT("debt")).Reason == EBSForgeRefusal::DebtMax);
	BS_TRUE("l'autre dette se ferme", R.Buy(TEXT("pact")).Reason == EBSForgeRefusal::PathClosed);

	FArena A(true);
	A.Wear(TEXT("dette_faille"));
	A.Wear(TEXT("last_breath"));
	const uint64 Foe = A.AddFoe(3.0, 0.0);
	A.Health = 10.f;
	BS_FALSE("la cape d'abord", A.Hurt(50.f));
	BS_EQ("dette intacte", A.Effects.GetState().DebtsUsed, 0);
	A.Health = 10.f;
	BS_FALSE("puis la dette", A.Hurt(50.f));
	BS_NEAR("relevé à 1 PV + 35 %", A.Health, 36.0, 0.1);
	BS_EQ("tout recule", A.Hits(TEXT("dette_faille"), Foe), 1);
	const FBSItemEffectsState Kept = A.Effects.SaveState();
	BS_EQ("la suspension s'en souvient", Kept.DebtsUsed, 1);
	A.Health = 10.f;
	BS_TRUE("une dette ne sert qu'une fois", A.Hurt(50.f));
	BS_NEAR("mort", A.Health, 0.0, 1e-4);
	const auto& Forge = R.Session.GetForge();
	const auto Says = [&Forge](int32 Spent) { const TArray<FBSForgeNote> All = Forge.Notes(Spent); return All[All.Num() - 1].Effect; };
	BS_TRUE("la fiche compte ce qui reste", Says(0).Contains(TEXT("1 restante")) && Says(1).Contains(TEXT("Soldée")));
	BS_PASS;
}

BS_TEST(FBSEconomyShadow, "BestSlayer.Economie.Dette.LOmbreOuLaVie")
{
	FForgeRun R(TEXT("severe"), true);
	const float Full = R.Stats.Get(TEXT("max_health"));
	const float Bare = R.Stats.Get(TEXT("damage_mult"));
	R.Purse.SetAmount(TEXT("rift_dust"), 8);
	BS_TRUE("signée", R.Buy(TEXT("pact")).bOk && R.Purse.Amount(TEXT("rift_dust")) == 5);
	BS_NEAR("15 % des PV max", R.Stats.Get(TEXT("max_health")), Full * 0.85f, 0.6);
	BS_NEAR("12 % de dégâts", R.Stats.Get(TEXT("damage_mult")), Bare * 1.12f, 1e-3);
	BS_TRUE("la Dette de la Faille se ferme", R.Buy(TEXT("debt")).Reason == EBSForgeRefusal::PathClosed);
	BS_TRUE("une seule fois", R.Buy(TEXT("pact")).Reason == EBSForgeRefusal::DebtMax);
	const FBSForgeSnapshot Kept = R.Session.GetForge().Snapshot();
	BS_TRUE("un geste donné au héros", Kept.Gifts.Contains(TEXT("geste_dette_ombre")) && Kept.Debts == 0);
	FForgeRun Again(TEXT("severe"), true);
	Again.Session.Restore(Kept, Again.Stats);
	BS_NEAR("la reprise la garde", Again.Stats.Get(TEXT("max_health")), Full * 0.85f, 0.6);
	BS_TRUE("et l'autre reste fermée", Again.Session.GetForge().HasPact());
	int32 Debts = 0;
	for (const FBSForgeSheetRow& Row : R.Build().Rows) { Debts += Row.Kind == EBSForgeRowKind::Debt ? 1 : 0; }
	BS_EQ("deux offres à l'écran", Debts, 2);
	const TArray<FBSForgeNote> Notes = R.Session.GetForge().Notes();
	BS_TRUE("la fiche dit le prix", Notes[Notes.Num() - 1].Told().Contains(TEXT("−15 % de PV max")));
	BS_PASS;
}

BS_TEST(FBSEconomyTolls, "BestSlayer.Economie.Mutations.UneContrepartieVisible")
{
	for (const TCHAR* Hero : Heroes)
	{
		FForgeRun R(Hero, true);
		MaxWeapon(R);
		R.Give(5000, 99, 9, 0);
		for (const FBSForgeSheetRow& Row : R.Build().Mutations)
		{
			BS_TRUE("écrite sur la ligne et dans la fiche", Row.Toll.Len() > 8 && Row.Toll.Len() <= 30 && Row.Note.Contains(*Row.Toll) && !Row.Line.bValid);
			FForgeRun One(Hero, true);
			MaxWeapon(One);
			One.Give(5000, 99, 9, 0);
			One.Stats.Find(TEXT("armor"))->Def.Base = 40.f; // la fiche du héros, absente de ce banc
			const auto Sum = [](const FBSHeroStats& St)
			{
				TArray<float> Out;
				for (const TCHAR* K : {TEXT("max_health"), TEXT("armor"), TEXT("attack_speed_mult"), TEXT("damage_mult"), TEXT("move_speed_mult"), TEXT("skill_damage_mult"), TEXT("sword_reach_mult"), TEXT("dash_cooldown_mult"), TEXT("skill_cooldown_mult"), TEXT("damage_taken_mult")}) { Out.Add(St.Get(K)); }
				return Out;
			};
			const TArray<float> Before = Sum(One.Stats);
			BS_TRUE("prise", One.Buy(*Row.Action).bOk);
			const TArray<float> After = Sum(One.Stats);
			int32 Lost = 0;
			for (int32 I = 0; I < Before.Num(); ++I) { Lost += (I < 7 ? After[I] < Before[I] - 1e-4f : After[I] > Before[I] + 1e-4f) ? 1 : 0; }
			BS_EQ("une seule stat baisse", Lost, 1);
		}
	}
	// Les derniers rangs coûtent plus : finir l'arme ou prendre la deuxième mutation
	const FForgeRun Any(TEXT("severe"), true);
	const FBSForgeConfig& Rules = Any.Data.Items.Forge;
	int32 Weapon = 0;
	for (int32 Rank = 0; Rank < Rules.MaxRank; ++Rank) { Weapon += Rules.RankCost(Rank)[0].Amount; }
	BS_TRUE("arme finie et deux mutations : hors de prix", Weapon + Rules.MutationGolds[0] + Rules.MutationGolds[1] > 1400);
	BS_PASS;
}

BS_TEST(FBSEconomyGrowth, "BestSlayer.Economie.Gestes.MontentAvecLaVague")
{
	const auto Shot = [](int32 Wave)
	{
		FArena A(true);
		A.Wave = Wave;
		A.Wear(TEXT("geste_croix"));
		A.AddFoe(2.0, 0.0);
		A.Effects.OnSkillUsed();
		A.Effects.OnAttackHits(1, FVector(2, 0, 0), false, 1);
		return A.Log.Num() > 0 ? A.Log[0].Hit.Damage : 0.f;
	};
	BS_NEAR("vague 1 : le chiffre écrit", Shot(1), 40.0, 1e-3);
	BS_NEAR("hors partie aussi", Shot(0), 40.0, 1e-3);
	BS_NEAR("vague 20 : +76 %", Shot(20), 70.4, 1e-2);
	const auto Pressed = [](const TCHAR* Hero, float& Dash)
	{
		FArena A(true);
		A.HeroName = Hero;
		A.Wear(TEXT("geste_pressee"));
		A.AddFoe(2.0, 0.0);
		for (int32 I = 1; I <= 8; ++I) { A.Effects.OnAttackHits(1, FVector(2, 0, 0), false, I); }
		Dash = A.DashCut;
		return A.SkillCut;
	};
	float Dash = 0.f;
	BS_NEAR("Lame pressée : la compétence", Pressed(TEXT("severe"), Dash), 0.6, 1e-4);
	BS_NEAR("pas le dash", Dash, 0.0, 1e-4);
	BS_NEAR("Demain-9 : pas la compétence", Pressed(TEXT("demain_9"), Dash), 0.0, 1e-4);
	BS_NEAR("mais le dash", Dash, 0.3, 1e-4);
	BS_PASS;
}

BS_TEST(FBSEconomyReroll, "BestSlayer.Economie.Relance.OrSansFond")
{
	struct FCountTill : BSForgeTestUtil::FTestTill
	{
		using FTestTill::FTestTill;
		int32 Given = 0;
		virtual void GrantReroll() override { ++Given; }
	};
	FForgeRun R(TEXT("demain_9"), true);
	R.Give(5000, 0, 0, 0);
	BS_TRUE("arme +4 d'abord", R.Buy(TEXT("reroll")).Reason == EBSForgeRefusal::WeaponUnfinished);
	R.Give(5000, 99, 0, 0);
	int32 Rank = 0;
	while (Rank < 4)
	{
		for (const FBSForgeSheetRow& Row : R.Build().Rows)
		{
			if (Row.Kind == EBSForgeRowKind::Track && Row.CanBuy() && Rank < 4 && R.Buy(*Row.Action).bOk) { ++Rank; }
		}
	}
	R.Purse.SetAmount(TEXT("gold"), 5000);
	FCountTill Till(R.Purse);
	int32 Last = 0;
	for (int32 I = 0; I < 6; ++I)
	{
		const int32 Before = R.Purse.Amount(TEXT("gold"));
		BS_TRUE("vendue", R.Session.Ask(TEXT("reroll"), R.Access, R.Stats, Till).bOk);
		const int32 Price = Before - R.Purse.Amount(TEXT("gold"));
		BS_TRUE("toujours plus chère", Price > Last);
		Last = Price;
	}
	BS_EQ("six relances données", Till.Given, 6);
	BS_EQ("498 or dépensés", 5000 - R.Purse.Amount(TEXT("gold")), 498);
	BS_PASS;
}

// --- Écran -----------------------------------------------------------------------------------------------------------------

BS_TEST(FBSEconomyScreen, "BestSlayer.Economie.Ecran.TroisOnglets")
{
	FForgeRun R(TEXT("fantassin"), true);
	R.Give(500, 9, 2, 4);
	R.Purse.SetAmount(TEXT("ash"), 4);
	R.Take(TEXT("lame_aiguisee"));
	FBSForgeScreen S(R.Data.Texts, R.Build());
	S.Resize(1920.f);
	for (int32 I = 0; I < 30; ++I) { S.Tick(1.f / 60.f); }
	S.Input(EBSMenuInput::NextTab);
	BS_TRUE("Mutations", S.IsOnMutations() && !S.IsOnItems());
	BS_TRUE("une mutation choisie", S.SelectedRow() != nullptr && S.SelectedRow()->Kind == EBSForgeRowKind::Mutation);
	S.Events.Reset();
	S.Input(EBSMenuInput::Accept);
	BS_TRUE("arme trop basse : refus local", S.Events.IsEmpty());
	S.Input(EBSMenuInput::NextTab);
	BS_TRUE("Objets", S.IsOnItems());
	S.Input(EBSMenuInput::Up);
	BS_TRUE("le Brasier ferme la liste", S.SelectedRow()->Kind == EBSForgeRowKind::Burn);
	const FBSForgeSheetRow Doomed = *S.SelectedRow();
	BS_TRUE("la perte est chiffrée avant de brûler", Doomed.Line.bValid && !Doomed.Line.Before.IsEmpty() && !(Doomed.Line.Before == Doomed.Line.After));
	BS_TRUE("la règle dit ce qui reste", Doomed.Note.Contains(TEXT("perd ses bonus")) && Doomed.Note.Contains(TEXT("transformations")));
	const auto Wait = [&S](int32 Ticks) { for (int32 I = 0; I < Ticks; ++I) { S.Tick(1.f / 60.f); } };
	S.Input(EBSMenuInput::Accept);
	Wait(20);
	S.Release();
	Wait(60);
	BS_TRUE("un appui bref ne brûle rien", S.Events.IsEmpty());
	S.Input(EBSMenuInput::Accept);
	Wait(20);
	S.Input(EBSMenuInput::Up);
	Wait(60);
	BS_TRUE("changer de ligne arrête le feu", S.Events.IsEmpty());
	S.Input(EBSMenuInput::Down);
	const FBSMenuItem* Button = S.GetPage().Find(TEXT("pay"));
	BS_TRUE("le bouton", Button != nullptr && S.SelectedRow()->Kind == EBSForgeRowKind::Burn);
	const FBSMenuPoint On{Button->Rect.X + 30.f, Button->Rect.Y + 20.f};
	S.PointerMove(On);
	S.PointerDown(On);
	Wait(20);
	S.PointerMove({5.f, 5.f});
	Wait(60);
	BS_TRUE("quitter le bouton à la souris arrête le feu", S.Events.IsEmpty());
	S.PointerUp();
	S.Input(EBSMenuInput::Accept);
	Wait(60);
	BS_TRUE("tenu jusqu'au bout : achat demandé, une seule fois", S.Events.Num() == 1);
	BS_SAME("à la bonne ligne", S.Events[0].Arg, FString(TEXT("burn:lame_aiguisee")));
	S.Release();
	S.Input(EBSMenuInput::NextTab);
	BS_TRUE("retour à l'arme", !S.IsOnItems() && !S.IsOnMutations());
	BS_PASS;
}

BS_TEST(FBSEconomyPreviews, "BestSlayer.Economie.Ecran.Apercus")
{
	using namespace BSForgeTestUtil;
	for (const TCHAR* Hero : Heroes)
	{
		FForgeRun R(Hero, true);
		MaxWeapon(R);
		R.Give(640, 7, 3, 2);
		R.Purse.SetAmount(TEXT("ash"), 5);
		R.Purse.SetAmount(TEXT("rift_dust"), 4);
		for (const TCHAR* Id : {TEXT("puissance_rare"), TEXT("cadence_rare"), TEXT("armure_rare"), TEXT("vitalite_rare"), TEXT("poing_de_plomb")}) { R.Take(Id); }
		R.Buy(*R.Build().Mutations[0].Action);
		for (const TCHAR* Tab : {TEXT("arme"), TEXT("mutations"), TEXT("objets")})
		{
			FBSForgeScreen S(R.Data.Texts, R.Build());
			S.Resize(1920.f);
			for (int32 I = 0; I < 20; ++I) { S.Tick(1.f / 60.f); }
			const int32 Steps = FString(Tab) == TEXT("arme") ? 0 : FString(Tab) == TEXT("mutations") ? 1 : 2;
			for (int32 I = 0; I < Steps; ++I) { S.Input(EBSMenuInput::NextTab); }
			S.Input(EBSMenuInput::Up);
			if (Steps == 0) { S.Input(EBSMenuInput::Up); }
			if (Steps == 1) { S.Input(EBSMenuInput::Up); S.Input(EBSMenuInput::Up); }
			for (int32 I = 0; I < 60; ++I) { S.Tick(1.f / 60.f); }
			// Le Brasier, touche tenue à mi-chemin : le feu gagne le bouton
			if (Steps == 2) { S.Input(EBSMenuInput::Accept); for (int32 I = 0; I < 30; ++I) { S.Tick(1.f / 60.f); } }
			BSForgeTestUtil::FForgeRecorder C(1920.f);
			S.Paint(C);
			BS_TRUE("l'écran se peint", C.Calls > 50);
			for (const FBSForgeSheetRow& Row : R.Build().Rows)
			{
				if (Steps == 0 && Row.Kind == EBSForgeRowKind::Track && Row.bDone && Row.Line.bValid) { BS_TRUE("voie maîtrisée : le nombre dit ce qu'il mesure", C.HasText(Row.Line.Label + TEXT(" ") + Row.Line.Before)); }
			}
			C.Save(*(FString(TEXT("eco_")) + Hero + TEXT("_") + Tab));
		}
	}
	BS_PASS;
}

#endif
