// Cartes et objets de duel du Débordement : offre, plafonds, effets, clés lues, et poids de chaque objet dans un duel simulé.

#include "../../Tests/BSTestMacros.h"

#if defined(BS_CLOUD_TESTS) || WITH_DEV_AUTOMATION_TESTS

#ifdef BS_CLOUD_TESTS
#include "BSPvpMatchUtil.h"
#include "BSPvpRecorder.h"
#include "PvP/BSPvpHud.h"
#include "PvP/BSPvpOfferBand.h"
#endif
#include "BSPvpItemsField.h"
#include "Core/BSLangue.h"
#include "Progression/BSGameRng.h"

BS_TEST(FBSPvpCardsOfferTest, "BestSlayer.PvP.CartesOffre")
{
	const FBSPvpCards C = BSPvpItemsKit::Cards();
	BS_TRUE("cartes allumées par les réglages d'Unreal", C.bOn);
	BS_EQ("quinze objets de duel", C.GetSpecials().Num(), 15);
	FBSGameRng Rng(4242);
	int32 Rare[3] = {}, Seen = 0;
	TArray<FString> Kinds;
	for (int32 I = 0; I < 3000; ++I)
	{
		FBSPvpOfferRequest Ask;
		Ask.TeamSize = 1 + I % 2;
		bool bSpecial = false;
		const TArray<FBSItemDef> Offer = C.Roll(Rng, FBSInventory(), TArray<FBSItemDef>(), Ask, bSpecial);
		BS_EQ("trois cartes", Offer.Num(), 3);
		const auto SlotOf = [&C](const FString& Id) { for (const FBSPvpCards::FBase& B : C.GetBase()) { if (B.Item.Id == Id) { return B.bAttack ? 1 : 2; } } return 0; };
		BS_EQ("la première attaque", SlotOf(Offer[0].Id), 1);
		BS_EQ("la deuxième défend", SlotOf(Offer[1].Id), 2);
		BS_FALSE("la troisième est spéciale", Offer[2].Special.IsEmpty() || !bSpecial);
		BS_FALSE("un objet d'équipe ne sort pas en 1 contre 1", Ask.TeamSize < 2 && Offer[2].Special == TEXT("bouclier_dernier_coup"));
		if (!Kinds.Contains(Offer[2].Special)) { Kinds.Add(Offer[2].Special); }
		for (int32 K = 0; K < 2; ++K) { ++Rare[Offer[K].RarityRank()]; ++Seen; }
	}
	BS_EQ("les quinze sortent", Kinds.Num(), 15);
	BS_NEAR("raretés 50 / 35 / 15", static_cast<float>(Rare[0]) / static_cast<float>(Seen), 0.5, 0.03);
	BS_NEAR("super rares", static_cast<float>(Rare[2]) / static_cast<float>(Seen), 0.15, 0.02);
	for (const FBSPvpCards::FSpecial& S : C.GetSpecials())
	{
		BS_FALSE("chaque objet dit sa parade", S.Answer.IsEmpty());
		BS_TRUE("en une phrase", S.Answer.Len() <= 110);
		BS_FALSE("et ce qu'il fait", S.Item.Description.IsEmpty());
	}
	// Mauvaise série : la carte d'attaque monte d'un cran
	FBSPvpOfferRequest Unlucky;
	Unlucky.PityAfter = 3;
	Unlucky.PityMisses = 3;
	for (int32 I = 0; I < 200; ++I)
	{
		bool bSpecial = false;
		BS_TRUE("au moins rare", C.Roll(Rng, FBSInventory(), TArray<FBSItemDef>(), Unlucky, bSpecial)[0].RarityRank() >= 1);
	}
	BS_PASS;
}

BS_TEST(FBSPvpCardsCapTest, "BestSlayer.PvP.CartesPlafonds")
{
	const FBSPvpCards C = BSPvpItemsKit::Cards();
	const FBSItemDef* Power = nullptr;
	for (const FBSPvpCards::FBase& B : C.GetBase())
	{
		if (B.Item.HasStat(TEXT("damage_mult")) && (!Power || B.Item.RarityRank() > Power->RarityRank())) { Power = &B.Item; }
	}
	BS_TRUE("une carte de dégâts", Power != nullptr);
	TArray<FBSItemDef> Picked;
	float Sum = 0.f;
	for (int32 I = 0; I < 20; ++I)
	{
		const FBSItemDef Got = C.Clamp(*Power, Picked);
		Picked.Add(Got);
		for (const FBSItemStat& S : Got.Stats) { Sum += S.Key == TEXT("damage_mult") ? static_cast<float>(S.Value) : 0.f; }
	}
	BS_NEAR("+90 % de dégâts au plus, quel que soit le nombre de cartes", Sum, 0.9, 1e-3);
	FBSGameRng Rng(7);
	for (int32 I = 0; I < 300; ++I)
	{
		bool bSpecial = false;
		for (const FBSItemDef& Card : C.Roll(Rng, FBSInventory(), Picked, FBSPvpOfferRequest(), bSpecial))
		{
			BS_FALSE("une stat au plafond n'est plus proposée", Card.HasStat(TEXT("damage_mult")));
		}
	}
	// Toutes les spéciales prises : une carte de base les remplace, d'un cran plus haute à la deuxième fois
	FBSInventory Full;
	for (const FBSPvpCards::FSpecial& S : C.GetSpecials()) { Full.Add(S.Item.Id, S.Item.MaxStacks); }
	FBSPvpOfferRequest Late;
	Late.SpecialMisses = 1;
	for (int32 I = 0; I < 100; ++I)
	{
		bool bSpecial = true;
		const TArray<FBSItemDef> Offer = C.Roll(Rng, Full, TArray<FBSItemDef>(), Late, bSpecial);
		BS_TRUE("trois cartes quand même", Offer.Num() == 3 && !bSpecial && Offer[2].Special.IsEmpty());
		BS_TRUE("au moins rare", Offer[2].RarityRank() >= 1);
		BS_FALSE("sans doublon", Offer[2].Id == Offer[0].Id || Offer[2].Id == Offer[1].Id);
	}
	BS_PASS;
}

BS_TEST(FBSPvpItemsReadTest, "BestSlayer.PvP.ObjetsTousLus")
{
	using namespace BSPvpSettingsKit;
	const FSpy Json(BSPvpTestData::TunedItems());
	FBSPvpCards C;
	TArray<FString> Errors;
	C.Load(Json, Errors);
	BS_EQ("catalogue sain", Errors.Num(), 0);
	FBSPvpItemsConfig::Load(Json);
	const FWaived Known[] = {
		{TEXT("schema_version"), TEXT("format du fichier Godot")},
		{TEXT("rules.p_bouclier."), TEXT("vrai par construction : le bouclier s'applique après le plafond du duel")},
		{TEXT("rules.p_soins_objets.wound_"), TEXT("la blessure entre héros du combat (heal_wound) réduit déjà tout soin")}};
	const FString Never[] = {TEXT(".points"), TEXT(".status")}; // notes de conception de l'audit, sans effet en jeu
	TArray<FString> All;
	for (const TCHAR* const Root : {TEXT("rules"), TEXT("items"), TEXT("offer"), TEXT("base_caps"), TEXT("base_cards")}) { Leaves(BSPvpTestData::TunedItems(), Root, All); }
	BS_TRUE("le fichier est bien parcouru", All.Num() > 250);
	FString Dead;
	for (const FString& Key : All)
	{
		bool bFine = Json.Asked.Contains(Key);
		for (const FWaived& W : Known) { bFine = bFine || Key.StartsWith(W.Prefix); }
		for (const FString& End : Never) { bFine = bFine || Key.EndsWith(End); }
		// Un objet écarté garde ses réglages d'origine, éteints par enabled
		if (!bFine && Key.StartsWith(TEXT("items.")))
		{
			const FString Id = Key.Mid(6, Key.Len() - 6);
			for (const TCHAR* const Off : {TEXT("armure_colere."), TEXT("cape_fumee."), TEXT("chaine_poids."), TEXT("marchand_breche.")}) { bFine = bFine || Id.StartsWith(Off); }
		}
		if (!bFine) { Dead = Dead + TEXT(" ") + Key; }
	}
	Tell("sans lecteur", Dead);
	BS_TRUE("aucune clé de pvp_items.json sans lecteur", Dead.IsEmpty());
	BS_PASS;
}

BS_TEST(FBSPvpItemsShieldTest, "BestSlayer.PvP.ObjetsBoucliers")
{
	BSPvpItemsKit::FStage S;
	S.Items.Take(1, TEXT("bouclier_rancune"));
	S.Hurt(1, 2.f);
	BS_NEAR("un coup sous 3 % ne lève rien", S.Items.ShieldOf(1), 0.0, 1e-4);
	S.Hurt(1, 20.f);
	BS_NEAR("un gros coup : 10 % des PV max", S.Items.ShieldOf(1), 10.0, 1e-3);
	BS_NEAR("il arrête ce qu'il peut", S.Items.Absorb(1, 14.f), 4.0, 1e-3);
	S.Hurt(1, 20.f);
	BS_NEAR("pas deux fois en 10 s", S.Items.ShieldOf(1), 0.0, 1e-4);
	S.RunS(10.1f);
	S.Of(1).Health = 100.f;
	S.Hurt(1, 20.f);
	S.RunS(4.1f);
	BS_NEAR("il tombe après 4 s", S.Items.ShieldOf(1), 0.0, 1e-4);

	BSPvpItemsKit::FStage T;
	T.Items.Take(1, TEXT("bouclier_dernier_coup"));
	T.Of(1).At = T.Of(3).At = FVector2D(0.0, 0.0);
	T.Run(1);
	T.Items.OnHeroDown(2);
	BS_NEAR("la chute d'un adversaire ne compte pas", T.Items.ShieldOf(1), 0.0, 1e-4);
	T.Items.OnHeroDown(3);
	BS_NEAR("celle d'un allié proche : 25 %", T.Items.ShieldOf(1), 25.0, 1e-3);
	T.RunS(21.f);
	T.Of(3).At = FVector2D(20.0, 0.0);
	T.Run(1);
	T.Items.OnHeroDown(3);
	BS_NEAR("trop loin : rien", T.Items.ShieldOf(1), 0.0, 1e-4);

	// Écorce refaite : on la gagne en cessant de frapper, un petit coup de héros la casse
	BSPvpItemsKit::FStage B;
	B.Items.Take(2, TEXT("ecorce_vive"));
	B.Of(2).bActing = true;
	B.RunS(5.f);
	BS_NEAR("tant qu'il frappe, rien", B.Items.DuelFactor(1, 2), 1.0, 1e-4);
	B.Of(2).bActing = false;
	B.RunS(3.1f);
	BS_EQ("elle s'allume et le dit", B.Host.Said(TEXT("ecorce_vive:bark")), 1);
	BS_NEAR("le premier coup de héros, moitié moins fort", B.Items.DuelFactor(1, 2), 0.5, 1e-4);
	BS_NEAR("le suivant entier", B.Items.DuelFactor(1, 2), 1.0, 1e-4);
	BS_PASS;
}

BS_TEST(FBSPvpItemsMoveTest, "BestSlayer.PvP.ObjetsVitesse")
{
	BSPvpItemsKit::FStage S;
	S.Items.Take(1, TEXT("pas_fossoyeur"));
	S.Of(1).At = FVector2D(0.0, 0.0);
	S.Of(2).At = FVector2D(3.0, 0.5);
	S.Of(3).At = FVector2D(2.0, 0.0);
	S.Of(4).At = FVector2D(3.0, 6.0);
	S.Run(1);
	S.Of(2).FeetM = 1.2f;
	S.Of(1).bDashing = true;
	S.Of(1).At = FVector2D(5.0, 0.0);
	S.Run(1);
	BS_NEAR("il a sauté : rien", S.Host.Of(2, TEXT("move_speed_mult")), 1.0, 1e-4);
	S.Of(1).bDashing = false;
	S.Of(1).At = FVector2D(0.0, 0.0);
	S.Of(2).FeetM = 0.f;
	S.Run(1);
	S.Of(1).bDashing = true;
	S.Of(1).At = FVector2D(5.0, 0.0);
	S.Run(1);
	BS_NEAR("l'adversaire traversé : −25 %", S.Host.Of(2, TEXT("move_speed_mult")), 0.75, 1e-4);
	BS_NEAR("le coup d'un autre ne profite de rien", S.Items.DuelFactor(3, 2), 1.0, 1e-4);
	BS_NEAR("son prochain coup : +30 %", S.Items.DuelFactor(1, 2), 1.3, 1e-4);
	BS_NEAR("un seul coup", S.Items.DuelFactor(1, 2), 1.0, 1e-4);
	BS_NEAR("un allié traversé, rien", S.Host.Of(3, TEXT("move_speed_mult")), 1.0, 1e-4);
	BS_NEAR("un adversaire à côté, rien", S.Host.Of(4, TEXT("move_speed_mult")), 1.0, 1e-4);
	S.RunS(1.25f);
	BS_NEAR("il retrouve ses jambes en 1,2 s", S.Host.Of(2, TEXT("move_speed_mult")), 1.0, 1e-4);
	S.Of(1).bDashing = false;
	S.Run(1);
	S.Of(1).bDashing = true;
	S.Of(1).At = FVector2D(0.0, 0.0);
	S.Run(1);
	BS_NEAR("puis 2 s de répit : pas de lenteur en boucle", S.Host.Of(2, TEXT("move_speed_mult")), 1.0, 1e-4);
	BS_NEAR("ni de coup renforcé", S.Items.DuelFactor(1, 2), 1.0, 1e-4);

	BSPvpItemsKit::FStage H;
	H.Items.Take(1, TEXT("sabots_foudre"));
	H.Of(1).SpeedMS = 7.f;
	H.RunS(2.9f);
	BS_NEAR("pas encore", H.Host.Of(1, TEXT("dash_speed_mult")), 1.0, 1e-4);
	H.RunS(0.2f);
	BS_NEAR("3 s de course : un dash de 4 m en fait 8", H.Host.Of(1, TEXT("dash_speed_mult")), 2.0, 1e-4);
	H.Of(1).bDashing = true;
	H.Run(10);
	BS_NEAR("tout le long du dash", H.Host.Of(1, TEXT("dash_speed_mult")), 2.0, 1e-4);
	{
		// Quatre mètres pour tous : Brèche n'est plus la dernière servie
		BSPvpItemsKit::FStage Short;
		Short.Items.Take(1, TEXT("sabots_foudre"));
		Short.Of(1).SpeedMS = 7.f;
		Short.Of(1).DashM = 1.9f;
		Short.RunS(3.1f);
		BS_NEAR("dash court : +4 m aussi", 1.9f * Short.Host.Of(1, TEXT("dash_speed_mult")), 5.9, 1e-3);
	}
	H.Of(1).bDashing = false;
	H.Run(1);
	BS_NEAR("un seul dash", H.Host.Of(1, TEXT("dash_speed_mult")), 1.0, 1e-4);
	// Un joueur qui court dashe toutes les secondes : le dash suspend la course, il ne l'efface plus
	for (int32 I = 0; I < 2; ++I)
	{
		H.RunS(1.f);
		H.Of(1).bDashing = true;
		H.Run(9);
		H.Of(1).bDashing = false;
	}
	H.RunS(1.1f);
	BS_NEAR("3 s de course coupées de dashs : chargés", H.Host.Of(1, TEXT("dash_speed_mult")), 2.0, 1e-4);
	H.Hurt(1, 1.f);
	BS_NEAR("un coup reçu et la course repart de zéro", H.Host.Of(1, TEXT("dash_speed_mult")), 1.0, 1e-4);

	BSPvpItemsKit::FStage L;
	L.Items.Take(1, TEXT("dernier_elan"));
	L.Of(1).Health = 20.f;
	L.Run(1);
	BS_NEAR("sous 25 % : +25 %", L.Host.Of(1, TEXT("move_speed_mult")), 1.25, 1e-4);
	L.Items.OnDuel(2, 1);
	L.Run(1);
	BS_NEAR("touché par un héros : +15 %", L.Host.Of(1, TEXT("move_speed_mult")), 1.15, 1e-4);
	L.Of(1).Health = 80.f;
	L.RunS(2.1f);
	BS_NEAR("remis : fini", L.Host.Of(1, TEXT("move_speed_mult")), 1.0, 1e-4);

	BSPvpItemsKit::FStage G;
	G.Items.Take(1, TEXT("sablier_fele"));
	G.Items.Take(3, TEXT("sablier_fele"));
	G.Items.OnBreachOpened();
	BS_NEAR("lui", G.Host.Of(1, TEXT("move_speed_mult")), 1.25, 1e-4);
	BS_NEAR("son allié, une seule fois", G.Host.Of(3, TEXT("move_speed_mult")), 1.25, 1e-4);
	BS_NEAR("pas l'adversaire", G.Host.Of(2, TEXT("move_speed_mult")), 1.0, 1e-4);
	G.RunS(10.1f);
	BS_NEAR("10 s", G.Host.Of(1, TEXT("move_speed_mult")), 1.0, 1e-4);
	BS_PASS;
}

BS_TEST(FBSPvpItemsStrikeTest, "BestSlayer.PvP.ObjetsAttaque")
{
	const FBSPvpItemsConfig Cfg = FBSPvpItemsConfig::Load(BSPvpTestData::TunedItems());
	BSPvpItemsKit::FStage S;
	S.Items.Take(1, TEXT("coup_de_grace"));
	S.Items.OnHit(1, 90, EBSPvpPrey::Monster, TEXT("combo"), false, 5.f, 0.09f);
	S.Items.OnHit(1, 91, EBSPvpPrey::Monster, TEXT("combo"), false, 5.f, 0.11f);
	S.Items.OnHit(1, 92, EBSPvpPrey::Elite, TEXT("combo"), false, 5.f, 0.06f);
	S.Items.OnHit(1, 93, EBSPvpPrey::Boss, TEXT("combo"), false, 5.f, 0.01f);
	S.Run(1);
	BS_EQ("un seul était mûr", S.Host.Reaped, 1);
	S.Of(2).Health = 9.f;
	S.Items.OnDuel(1, 2);
	S.Run(1);
	BS_EQ("héros à 9 % : debout", S.Host.ReapedHero, 0);
	S.Of(2).Health = 7.f;
	S.Run(1);
	BS_EQ("sans nouveau coup, rien", S.Host.ReapedHero, 0);
	S.Items.OnDuel(1, 2);
	S.Run(1);
	BS_EQ("à 7 % : achevé", S.Host.ReapedHero, 2);

	BSPvpItemsKit::FStage B;
	B.Items.Take(1, TEXT("pari_combat"));
	for (int32 I = 0; I < 15; ++I)
	{
		B.Items.OnHit(1, 90, EBSPvpPrey::Monster, TEXT("combo"), false, 5.f, 1.f);
		B.Items.OnHit(1, 91, EBSPvpPrey::Monster, TEXT("combo"), false, 5.f, 1.f);
		B.Run(1);
		if (I == 3) { BS_NEAR("quatre coups, même sur deux cibles : +8 %", B.Host.Of(1, TEXT("damage_mult")), 1.08, 1e-4); }
	}
	BS_NEAR("+20 % au plus", B.Host.Of(1, TEXT("damage_mult")), 1.2, 1e-4);
	BS_NEAR("+15 % contre un héros", B.Items.DuelFactor(1, 2), 1.15, 1e-4);
	B.Hurt(1, 1.f);
	B.Run(1);
	BS_NEAR("touché : un cran de moins", B.Host.Of(1, TEXT("damage_mult")), 1.18, 1e-4);
	for (int32 I = 0; I < 9; ++I) { B.Hurt(1, 1.f); }
	B.Run(1);
	BS_NEAR("touché souvent : plus rien", B.Host.Of(1, TEXT("damage_mult")), 1.0, 1e-4);

	BSPvpItemsKit::FStage P;
	P.Items.Take(1, TEXT("pacte_sang"));
	BS_NEAR("+10 % subis", P.Host.Of(1, TEXT("damage_taken_mult")), 1.1, 1e-4);
	P.Of(1).Health = 50.f;
	P.Items.OnHit(1, 90, EBSPvpPrey::Monster, TEXT("combo"), false, 50.f, 1.f);
	P.Run(1);
	BS_NEAR("50 dégâts rendent 2 PV", P.Host.Healed[1], 2.0, 1e-3);
	for (int32 I = 0; I < 30; ++I) { P.Items.OnHit(1, 90, EBSPvpPrey::Monster, TEXT("combo"), false, 200.f, 1.f); P.Run(1); }
	BS_TRUE("jamais plus de 5 % par seconde", P.Host.Healed[1] <= 5.001f);

	BSPvpItemsKit::FStage V;
	V.Items.Take(1, TEXT("competence_voisine"));
	for (int32 I = 0; I < 6; ++I) { V.Items.OnHit(1, 90, EBSPvpPrey::Monster, TEXT("braise"), false, 40.f, 1.f); }
	V.Items.OnHit(1, 90, EBSPvpPrey::Monster, TEXT("combo"), false, 40.f, 1.f);
	V.Run(1);
	BS_EQ("quatre rebonds par lancer, aucun sur le combo", V.Host.Bounces, 4);
	BS_NEAR("20 % du coup", V.Host.LastBounce, 8.0, 1e-3);
	V.RunS(1.1f);
	V.Items.OnHit(1, 90, EBSPvpPrey::Monster, TEXT("braise"), false, 40.f, 1.f);
	V.Run(1);
	BS_EQ("le lancer suivant repart", V.Host.Bounces, 5);

	BS_NEAR("ultime : trois monstres", FBSPvpItems::SealShare(3, 0, Cfg.Seal), 0.14, 1e-5);
	BS_NEAR("un monstre et deux héros", FBSPvpItems::SealShare(1, 2, Cfg.Seal), 0.2, 1e-5);
	BSPvpItemsKit::FStage U;
	U.Items.Take(1, TEXT("sceau_ultime"));
	U.Of(1).Health = 40.f;
	U.Items.OnHit(1, 2, EBSPvpPrey::Hero, TEXT("blade_ult"), true, 10.f, 0.8f);
	U.RunS(2.f);
	BS_NEAR("un héros touché : 10 % rendus, 5 % par seconde", U.Host.Healed[1], 10.0, 1e-2);
	// La carte promet 20 % : le plafond de 5 % par seconde retient, il ne supprime pas
	BSPvpItemsKit::FStage W;
	W.Items.Take(1, TEXT("sceau_ultime"));
	W.Of(1).Health = 40.f;
	W.Items.OnHit(1, 2, EBSPvpPrey::Hero, TEXT("blade_ult"), true, 10.f, 0.8f);
	W.Items.OnHit(1, 4, EBSPvpPrey::Hero, TEXT("blade_ult"), true, 10.f, 0.8f);
	for (uint64 K = 90; K < 96; ++K) { W.Items.OnHit(1, K, EBSPvpPrey::Monster, TEXT("blade_ult"), true, 10.f, 0.8f); }
	W.RunS(2.5f);
	BS_NEAR("à la fin de la fenêtre : 15 %", W.Host.Healed[1], 15.0, 1e-2);
	W.RunS(1.f);
	BS_NEAR("puis le reste : 20 % rendus", W.Host.Healed[1], 20.0, 1e-2);
	W.RunS(10.f);
	BS_NEAR("et rien de plus", W.Host.Healed[1], 20.0, 1e-2);
	BS_PASS;
}

BS_TEST(FBSPvpItemsTeamTest, "BestSlayer.PvP.ObjetsOrEtEquipe")
{
	const FBSPvpItemsConfig Cfg = FBSPvpItemsConfig::Load(BSPvpTestData::TunedItems());
	BS_EQ("vague 10", FBSPvpItems::PurseGold(10, false, Cfg.Purse), 3);
	BS_EQ("Élite", FBSPvpItems::PurseGold(10, true, Cfg.Purse), 17);
	BSPvpItemsKit::FStage S;
	S.Items.Take(1, TEXT("poche_profonde"));
	for (int32 I = 0; I < 40; ++I) { S.Items.OnKill(1, EBSPvpPrey::Monster, FVector2D(0.0, 0.0), 1, false); }
	BS_EQ("chez soi : une bourse sur huit", S.Host.Purses, 5);
	for (int32 I = 0; I < 40; ++I) { S.Items.OnKill(1, EBSPvpPrey::Monster, FVector2D(0.0, 0.0), 1, true); }
	BS_EQ("chez l'adversaire : une sur quatre", S.Host.Purses, 15);

	BSPvpItemsKit::FStage R;
	R.Items.Take(1, TEXT("relais_foule"));
	for (FBSPvpItemBody& B : R.Bodies) { B.Health = 40.f; }
	R.Of(1).At = FVector2D(0.0, 0.0);
	R.Of(3).At = FVector2D(5.0, 0.0);
	R.Run(1);
	R.Items.OnKill(1, EBSPvpPrey::Elite, FVector2D(2.0, 0.0), 1, false);
	BS_NEAR("Élite au contact : 4 %", R.Host.Healed[1], 4.0, 1e-3);
	BS_NEAR("l'allié proche en a la moitié", R.Host.Healed[3], 2.0, 1e-3);
	R.RunS(1.1f);
	R.Items.OnKill(1, EBSPvpPrey::Elite, FVector2D(9.0, 0.0), 1, false);
	R.RunS(1.1f);
	BS_NEAR("à distance : un tiers de moins", R.Host.Healed[1], 6.68, 1e-2);

	BSPvpItemsKit::FStage G;
	G.Items.Take(1, TEXT("garde_brisee"));
	G.Of(1).At = FVector2D(0.0, 0.0);
	G.Of(2).At = FVector2D(3.0, 0.0);
	G.Of(4).At = FVector2D(4.0, 0.0);
	G.Run(1);
	for (int32 I = 0; I < 2; ++I) { G.Hurt(1, 5.f); G.Run(20); }
	BS_EQ("deux coups : rien", G.Host.Said(TEXT("garde_brisee:wave")), 0);
	G.Hurt(1, 5.f);
	G.Run(1);
	BS_EQ("le troisième part en onde", G.Host.Said(TEXT("garde_brisee:wave")), 1);
	BS_TRUE("un seul héros à 3,5 m : garde ouverte, geste coupé, 5 % de ses PV", G.Host.Broken.Num() == 1 && G.Host.Broken[0].Slot == 2 && FMath::Abs(G.Host.Broken[0].Damage - 5.f) < 1e-3f);
	BS_NEAR("armure fendue", G.Host.Of(2, TEXT("armor")), 0.7, 1e-4);
	G.RunS(3.1f);
	BS_NEAR("3 s", G.Host.Of(2, TEXT("armor")), 1.0, 1e-4);
	for (int32 I = 0; I < 3; ++I) { G.Hurt(1, 5.f); }
	G.Run(1);
	BS_EQ("pas avant 6 s", G.Host.Said(TEXT("garde_brisee:wave")), 1);
	G.Host.Dodges = 2;
	G.RunS(4.f);
	for (int32 I = 0; I < 3; ++I) { G.Hurt(1, 5.f); }
	G.Run(1);
	BS_EQ("la deuxième onde part", G.Host.Said(TEXT("garde_brisee:wave")), 2);
	BS_TRUE("esquivée : armure entière, et personne ne dit le contraire", G.Host.Broken.Num() == 1 && G.Host.Of(2, TEXT("armor")) == 1.f && G.Host.Said(TEXT("garde_brisee:cut")) == 1);

	// La mort rend tout : aucun bonus ne survit au porteur
	BSPvpItemsKit::FStage D;
	for (const TCHAR* const Id : {TEXT("sablier_fele"), TEXT("pari_combat"), TEXT("sabots_foudre"), TEXT("dernier_elan"), TEXT("bouclier_rancune")}) { D.Items.Take(1, Id); }
	D.Of(1).SpeedMS = 7.f;
	D.RunS(3.1f);
	D.Items.OnBreachOpened();
	D.Items.OnHit(1, 90, EBSPvpPrey::Monster, TEXT("combo"), false, 5.f, 1.f);
	D.Of(1).Health = 20.f;
	D.Run(1);
	BS_TRUE("il en avait", D.Host.Bonuses.Num() >= 4);
	D.Of(1).Health = 0.f;
	D.Of(1).bAlive = false;
	D.Run(1);
	BS_EQ("mort : plus rien sur lui", D.Host.Bonuses.FindByPredicate([](const BSPvpItemsKit::FHost::FBonus& B) { return B.Slot == 1; }) == nullptr ? 0 : 1, 0);
	BS_PASS;
}

#ifdef BS_CLOUD_TESTS
BS_TEST(FBSPvpItemsTellTest, "BestSlayer.PvP.ObjetsLisibles")
{
	const FBSPvpCards Cards = BSPvpItemsKit::Cards();
	BSPvpMatchUtil::FWorld World(BSPvpMatchUtil::Setup(0.f));
	const FBSPvpHudConfig Cfg = FBSPvpHudConfig::Load(BSPvpTestData::TunedHud());
	FBSPvpHudFrame Frame;
	Frame.Players.Add({1, TEXT("Fantassin"), false, {}});
	Frame.Players.Add({2, TEXT("Demain-9"), true, {1240.f, 470.f}});
	Frame.Cards = &Cards;
	const auto Fault = [](const BSPvpRec::FCanvas& C) { return !C.Outside().IsEmpty() ? C.Outside() : (!C.RawKey().IsEmpty() ? C.RawKey() : (C.Missing.Num() > 0 ? C.Missing[0] : C.Overlap())); };
	const auto Say = [](EBSPvpEventType Type, int32 Slot, const FString& Item, const TCHAR* Moment, int32 Other)
	{
		FBSPvpEvent E;
		E.Type = Type;
		E.Slot = Slot;
		E.Team = BSPvpTeams::ForSlot(Slot);
		E.Id = Other;
		E.Kind = Item;
		E.Text = Moment;
		return E;
	};
	const auto Zone = [](const FBSPvpHud& Hud, const TCHAR* Name, const FString& Part)
	{
		for (const FBSPvpFeed::FEntry& E : Hud.Feed.Lines(Name)) { if (E.Title.Contains(Part) || E.Sub.Contains(Part)) { return true; } }
		return false;
	};
	for (const FBSPvpCards::FSpecial& S : Cards.GetSpecials())
	{
		FBSPvpHud Hud(Cfg, BSPvpRec::Texts(), FBSMenuColor::Hex(0x4FB8FF), FBSMenuColor::Hex(0xFF5A4A), TArray<FString>());
		Hud.Update(BSPvpMatchUtil::Dt, World.Match, {Say(EBSPvpEventType::ItemTaken, 1, S.Item.Special, TEXT(""), 0)}, Frame);
		BS_FALSE("rien sur sa propre carte", Zone(Hud, TEXT("guide"), S.Answer));
		Hud.Feed.Clear();
		Hud.Update(BSPvpMatchUtil::Dt, World.Match, {Say(EBSPvpEventType::ItemTaken, 2, S.Item.Special, TEXT(""), 0)}, Frame);
		BS_TRUE("la parade, avec le nom de l'objet et de qui l'a pris", Zone(Hud, TEXT("guide"), S.Answer) && Zone(Hud, TEXT("guide"), S.Item.Name) && Zone(Hud, TEXT("guide"), TEXT("Demain-9")));
		for (int32 I = 0; I < 24; ++I) { Hud.Update(BSPvpMatchUtil::Dt, World.Match, TArray<FBSPvpEvent>(), Frame); }
		if (S.Item.Special == TEXT("pas_fossoyeur")) { Hud.Update(BSPvpMatchUtil::Dt, World.Match, {Say(EBSPvpEventType::ItemMoment, 2, S.Item.Special, TEXT("slow"), 1), Say(EBSPvpEventType::ItemMoment, 2, TEXT("garde_brisee"), TEXT("cut"), 1)}, Frame); }
		for (int32 I = 0; I < 24; ++I) { Hud.Update(BSPvpMatchUtil::Dt, World.Match, TArray<FBSPvpEvent>(), Frame); }
		if (S.Item.Special == TEXT("pas_fossoyeur")) { BS_TRUE("la victime lit qui l'alourdit", Zone(Hud, TEXT("feed"), TEXT("Demain-9 t’alourdit"))); }
		for (const float W : {1920.f, 1440.f, 2520.f})
		{
			BSPvpRec::FCanvas C(W);
			BSPvpHudView::Draw(C, Hud);
			if (S.Item.Special == TEXT("pas_fossoyeur") && W < 2000.f) { C.Save(W == 1920.f ? "objet_adverse" : "objet_adverse_4_3"); }
			const FString Bad = Fault(C);
			if (!Bad.IsEmpty()) { std::printf("        %s @%d : %s\n", *S.Item.Special, static_cast<int>(W), *Bad); }
			BS_TRUE("rien hors cadre ni superposé", Bad.IsEmpty());
			BS_TRUE("phrase entière à l'écran", C.HasText(*S.Answer.Mid(0, 12)));
		}
	}
	// La liste tenue ouverte : les objets d'en face, avec leurs parades, même après une reprise
	{
		FBSPvpHudFrame Four = Frame;
		Four.Players.Add({3, TEXT("Brèche"), false, {}});
		Four.Players.Add({4, TEXT("Sévère"), false, {}});
		for (const int32 Held : {0, 1, 3, 15})
		{
			FBSPvpHud Hud(Cfg, BSPvpRec::Texts(), FBSMenuColor::Hex(0xBCD0E6), FBSMenuColor::Hex(0xE8A25A), TArray<FString>());
			TArray<FBSPvpEvent> Back;
			const auto Recall = [&](int32 Slot, const FString& Item, int32 Count)
			{
				FBSPvpEvent E = Say(EBSPvpEventType::ItemTaken, Slot, Item, TEXT(""), 0);
				E.bOn = true;
				E.Count = Count;
				Back.Add(E);
			};
			for (int32 I = 0; I < Held; ++I) { Recall(I % 2 == 0 ? 2 : 4, Cards.GetSpecials()[I].Item.Special, I == 2 ? 2 : 1); }
			if (Held > 0) { Recall(4, Cards.GetSpecials()[0].Item.Special, 1); }
			Recall(1, TEXT("pacte_sang"), 1);
			Hud.Update(BSPvpMatchUtil::Dt, World.Match, Back, Four);
			Hud.Update(BSPvpMatchUtil::Dt, World.Match, Back, Four); // deux images du monde : rien ne compte double
			BS_TRUE("un rappel ne parle pas à l'écran", Hud.Feed.Lines(TEXT("guide")).Num() == 0 && Hud.FoeItemsAmount == 0.f);
			BS_EQ("une ligne par objet adverse", Hud.FoeItems.Num(), Held);
			if (Held > 0) { BS_TRUE("deux porteurs, une seule parade", Hud.FoeItems[0].Who.Contains(TEXT("Demain-9")) && Hud.FoeItems[0].Who.Contains(TEXT("Sévère"))); }
			if (Held > 2) { BS_TRUE("deux exemplaires", Hud.FoeItems[2].Who.Contains(TEXT("×2"))); }
			Four.bFoeItems = true;
			for (int32 I = 0; I < 12; ++I) { Hud.Update(BSPvpMatchUtil::Dt, World.Match, TArray<FBSPvpEvent>(), Four); }
			Four.bFoeItems = false;
			for (const float W : {1920.f, 1440.f, 2520.f})
			{
				BSPvpRec::FCanvas C(W);
				BSPvpHudView::Draw(C, Hud);
				if (W < 2000.f && Held > 1) { C.Save((std::string("objets_adverses_") + std::to_string(Held) + (W < 1900.f ? "_4_3" : "")).c_str()); }
				const FString Bad = Fault(C);
				if (!Bad.IsEmpty()) { std::printf("        liste de %d @%d : %s\n", Held, static_cast<int>(W), *Bad); }
				BS_TRUE("liste lisible", Bad.IsEmpty() && C.HasText(TEXT("Objets adverses")));
				for (const FBSPvpHud::FFoeItem& It : Hud.FoeItems) { BS_TRUE("nom et parade", C.HasText(*It.Name) && C.HasText(*It.Answer.Mid(0, 12))); }
				BS_TRUE("au-dessus de la vie du héros", BSPvpHudView::FoeItemsRect(W, Hud).Bottom() < 900.f);
			}
		}
	}
	{
		// Liste tenue pendant une alerte, menu d'envois ouvert : l'alerte se lit par-dessus, et aucune touche n'envoie
		FBSPvpMatch& Match = World.Match;
		FBSPvpHud Hud(Cfg, BSPvpRec::Texts(), FBSMenuColor::Hex(0xBCD0E6), FBSMenuColor::Hex(0xE8A25A), TArray<FString>());
		TArray<FBSPvpEvent> Taken;
		for (int32 I = 0; I < 15; ++I) { Taken.Add(Say(EBSPvpEventType::ItemTaken, 2, Cards.GetSpecials()[I].Item.Special, TEXT(""), 0)); Taken.Last().bOn = true; }
		FBSPvpHudFrame Held = Frame;
		Hud.Update(BSPvpMatchUtil::Dt, Match, Taken, Held);
		Hud.OpenMenu(true);
		Held.bFoeItems = true;
		Hud.Feed.Push(TEXT("sudden"), BSPvpRec::Texts().Get(TEXT("pvp.msg.sudden")), BSPvpRec::Texts().Get(TEXT("pvp.msg.sudden_sub")), EBSPvpTone::Alert);
		for (int32 I = 0; I < 45; ++I) { Hud.Update(BSPvpMatchUtil::Dt, Match, TArray<FBSPvpEvent>(), Held); }
		BSPvpRec::FCanvas C(1920.f);
		BSPvpHudView::Draw(C, Hud);
		C.Save("objets_adverses_alerte");
		BS_TRUE("alerte dessinée après la liste", C.HasText(*BSPvpRec::Texts().Get(TEXT("pvp.msg.sudden"))) && C.HasText(TEXT("Objets adverses")) && C.Outside().IsEmpty());
		Match.TakeEvents();
		const float Purse = Match.RancuneOf(EBSPvpTeam::Rouge);
		Hud.SendIndex(Match, 0);
		Hud.SendSelected(Match);
		Hud.Update(BSPvpMatchUtil::Dt, Match, Match.TakeEvents(), Held);
		BS_TRUE("liste ouverte : ni chiffre ni Entrée", Hud.IsListing() && Match.RancuneOf(EBSPvpTeam::Rouge) == Purse && Hud.Feed.Lines(TEXT("refusal")).Num() == 0);
		Held.bFoeItems = false;
		for (int32 I = 0; I < 30; ++I) { Hud.Update(BSPvpMatchUtil::Dt, Match, TArray<FBSPvpEvent>(), Held); }
		Hud.OpenMenu(true);
		Hud.SendIndex(Match, 0);
		Hud.Update(BSPvpMatchUtil::Dt, Match, Match.TakeEvents(), Held);
		BS_TRUE("liste fermée : la touche répond à nouveau", !Hud.IsListing() && (Match.RancuneOf(EBSPvpTeam::Rouge) < Purse || Hud.Feed.Lines(TEXT("refusal")).Num() > 0));
	}
	// Les vraies cartes dans la bande, trois par trois
	const auto CardOf = [](const FBSItemDef& Item)
	{
		FBSOfferCard C;
		C.Id = Item.Id;
		C.Name = BSLangue::Tr(Item.Name); // comme en jeu (FBSRunProgression)
		C.Rarity = static_cast<EBSRarity>(Item.RarityRank());
		C.EffectLines.Add(BSLangue::ShowLines(Item.Description));
		return C;
	};
	const TArray<FBSPvpCards::FSpecial>& All = Cards.GetSpecials();
	for (int32 At = 0; At < All.Num(); At += 3)
	{
		FBSPvpBandOffer Offer;
		Offer.Id = At + 1;
		Offer.Level = 6;
		Offer.Rerolls = 1;
		for (int32 K = 0; K < 3; ++K)
		{
			Offer.Cards.Add(CardOf(All[At + K].Item));
			FBSRunOfferExtra Extra;
			Extra.Emblem = All[At + K].Item.Emblem;
			Offer.Extras.Add(Extra);
		}
		FBSPvpOfferBand Band(FBSPvpBandConfig::Load(BSPvpTestData::Progression(), FBSHudTuning()), BSPvpRec::Texts());
		Band.Open(Offer, false);
		for (int32 I = 0; I < 90; ++I) { Band.Tick(1.f / 60.f, 0.f, false); }
		for (const float W : {1920.f, 1440.f, 2520.f})
		{
			BSPvpRec::FCanvas C(W);
			Band.Draw(C, Cfg.Pal, false);
			if (W == 1920.f) { C.Save((std::string("cartes_duel_") + std::to_string(At / 3 + 1)).c_str()); }
			const FString Bad = Fault(C);
			if (!Bad.IsEmpty()) { std::printf("        cartes %d @%d : %s\n", At / 3 + 1, static_cast<int>(W), *Bad); }
			BS_TRUE("cartes lisibles", Bad.IsEmpty());
		}
	}
	BS_PASS;
}

BS_TEST(FBSPvpItemsBalanceTest, "BestSlayer.PvP.ObjetsEquilibre")
{
	FBSPvpCombatConfig C = BSPvpConfig::LoadCombat(BSPvpTestData::TunedPvp());
	// Le banc d'objets joue les kits de Godot : il garde les correctifs réglés pour eux (ceux d'Unreal : BestSlayer.PvP.DuelQuatreHeros)
	C.HeroDamageDealt = BSPvpTestData::Combat().HeroDamageDealt;
	C.HeroDamageTaken = BSPvpTestData::Combat().HeroDamageTaken;
	const FBSPvpMatchConfig M = BSPvpTestData::Match();
	const char* Heroes[] = {"fantassin", "severe", "demain_9", "breche"};
	const auto Mean = [&](const TCHAR* Item, bool bBouts)
	{
		float Product = 1.f;
		for (const char* A : Heroes) { for (const char* B : Heroes) { Product *= BSPvpItemsKit::Lead(A, B, Item, bBouts, C, M); } }
		return FMath::Pow(Product, 1.f / 16.f);
	};
	const float Base = Mean(nullptr, false), BaseBouts = Mean(nullptr, true);
	float Best = 0.f;
	const FBSPvpCards Sheet = BSPvpItemsKit::Cards();
	for (const FBSPvpCards::FSpecial& S : Sheet.GetSpecials())
	{
		const float Gain = Mean(*S.Item.Special, false) / Base;
		const float Bouts = Mean(*S.Item.Special, true) / BaseBouts;
		std::printf("        %-24s %-11s d'une traite x%.2f, par reprises x%.2f\n", *S.Item.Special, *S.Item.Rarity, Gain, Bouts);
		Best = FMath::Max(Best, FMath::Max(Gain, Bouts));
		// Le Pacte se paie en duel et se rembourse sur la foule : c'est le seul
		const float Floor = S.Item.Special == TEXT("pacte_sang") ? 0.9f : 0.98f;
		BS_TRUE("aucun objet ne dessert son porteur", Gain > Floor && Bouts > Floor);
	}
	BS_TRUE("aucun objet ne décide seul d'un duel", Best < 1.35f);

	// Avec distance, dash, foule et ultimes : chaque objet doit peser, et peser pour plus d'un héros
	float HealOf[4];
	const auto Row = [&](const TCHAR* Item, float (&Lead)[4], float& Gold, float& Healed)
	{
		float All = 1.f;
		Gold = Healed = 0.f;
		for (int32 A = 0; A < 4; ++A)
		{
			float Product = 1.f;
			HealOf[A] = 0.f;
			for (const char* B : Heroes)
			{
				const BSPvpItemsField::FScore Got = BSPvpItemsField::Play(Heroes[A], B, Item, C, M);
				Product *= Got.Lead;
				Gold += Got.GoldPerMin / 16.f;
				Healed += Got.HealPerMin / 16.f;
				HealOf[A] += 100.f * Got.HealPerMin / (4.f * BSPvpSettingsKit::Num(BSPvpTestData::Hero(Heroes[A]), TEXT("stats.max_health")));
			}
			Lead[A] = FMath::Pow(Product, 0.25f);
			All *= Lead[A];
		}
		return FMath::Pow(All, 0.25f);
	};
	float Bare[4], Gold = 0.f, Healed = 0.f;
	const float FieldBase = Row(nullptr, Bare, Gold, Healed);
	std::printf("        avec distance et foule            Fantassin Sévère Demain-9 Brèche | moyenne | or/min PV/min\n");
	for (const FBSPvpCards::FSpecial& S : Sheet.GetSpecials())
	{
		float Lead[4];
		const float All = Row(*S.Item.Special, Lead, Gold, Healed) / FieldBase;
		std::printf("        %-24s %-11s", *S.Item.Special, *S.Item.Rarity);
		for (int32 A = 0; A < 4; ++A) { std::printf(" x%.2f", Lead[A] / Bare[A]); }
		std::printf(" | x%.2f | %.0f or, %.0f PV\n", All, Gold, Healed);
		const FString& Id = S.Item.Special;
		const float Low = FMath::Min(FMath::Min(Lead[0] / Bare[0], Lead[1] / Bare[1]), FMath::Min(Lead[2] / Bare[2], Lead[3] / Bare[3]));
		BS_TRUE("sur le terrain non plus, aucun objet ne décide seul", All < 1.2f);
		BS_TRUE("ni ne dessert son porteur", Low > 0.97f);
		if (Id == TEXT("garde_brisee")) { BS_TRUE("Garde brisée pèse pour chaque héros", Low > 1.03f && All > 1.07f); }
		if (Id == TEXT("pas_fossoyeur")) { BS_TRUE("Pas du fossoyeur pèse pour chaque héros", Low > 1.03f); }
		if (Id == TEXT("sablier_fele")) { BS_TRUE("Sablier pèse", All > 1.03f); }
		if (Id == TEXT("pari_combat")) { BS_TRUE("Pari pèse pour chaque héros, mêlée comprise", Low > 1.015f); }
		if (Id == TEXT("relais_foule"))
		{
			std::printf("        Relais, %% des PV rendus par minute : Fantassin %.0f, Sévère %.0f, Demain-9 %.0f, Brèche %.0f\n", HealOf[0], HealOf[1], HealOf[2], HealOf[3]);
			BS_TRUE("Relais : Sévère, qui tue de loin, touche au moins les deux tiers", HealOf[1] > 0.6f * HealOf[0]);
		}
	}
	// Poursuite et fuite : ce que valent les objets que le duel sur place ne voit pas
	const auto Races = [&](const TCHAR* Item, bool bFlees, float GapM, float Health, int32& OutWon)
	{
		float Sum = 0.f;
		OutWon = 0;
		for (const char* A : Heroes)
		{
			for (const char* B : Heroes)
			{
				const BSPvpItemsField::FRun R = BSPvpItemsField::Race(A, B, Item, bFlees, GapM, Health, C, M);
				const float Got = bFlees ? R.LivedS : R.ReachedS;
				Sum += Got / 16.f;
				OutWon += (Got >= BSPvpItemsField::FRun::Limit) == bFlees ? 1 : 0;
			}
		}
		return Sum;
	};
	// Seize face-à-face ; dernière colonne : ceux que l'objet doit au moins retourner
	struct FCourse { const TCHAR* Item; const char* Name; bool bFlees; float GapM, Health; int32 AtLeast; };
	for (const FCourse& K : {FCourse{TEXT("dernier_elan"), "Dernier élan, fuite du contact à 24 % des PV", true, 1.5f, 0.24f, 2},
		FCourse{TEXT("dernier_elan"), "Dernier élan, poursuite de 8 m à 24 % des PV", false, 8.f, 0.24f, 3},
		FCourse{TEXT("sabots_foudre"), "Sabots, poursuite de 8 m", false, 8.f, 1.f, 3},
		FCourse{TEXT("sabots_foudre"), "Sabots, poursuite de 14 m", false, 14.f, 1.f, 1},
		FCourse{TEXT("ecorce_vive"), "Écorce, fuite du contact à 24 % des PV", true, 1.5f, 0.24f, 1}})
	{
		int32 Won[2] = {};
		const float Took[2] = {Races(nullptr, K.bFlees, K.GapM, K.Health, Won[0]), Races(K.Item, K.bFlees, K.GapM, K.Health, Won[1])};
		std::printf("        %s : %.1f s -> %.1f s, %d -> %d réussies sur 16\n", K.Name, Took[0], Took[1], Won[0], Won[1]);
		BS_TRUE(K.Name, Won[1] >= Won[0] + K.AtLeast);
	}
	// Sabots : ce que le dash gagne en plus, pour chaque héros (avant : la longueur de son dash, une seconde fois)
	std::printf("        Sabots, mètres en plus par dash :");
	for (const char* A : Heroes)
	{
		BSPvpItemsKit::FStage Run;
		Run.Items.Take(1, TEXT("sabots_foudre"));
		const float DashM = BSPvpItemsField::Make(A).DashM;
		Run.Of(1).DashM = DashM;
		Run.Of(1).SpeedMS = 7.f;
		Run.RunS(3.1f);
		const float More = DashM * (Run.Host.Of(1, TEXT("dash_speed_mult")) - 1.f);
		std::printf(" %s %.1f -> %.1f", A, DashM, More);
		BS_NEAR("Sabots : autant pour tous", More, 4.0, 0.01);
	}
	std::printf("\n");
	BS_PASS;
}
#endif

#endif
