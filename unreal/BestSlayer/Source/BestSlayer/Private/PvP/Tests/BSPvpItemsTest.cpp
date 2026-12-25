// Cartes et objets de duel du Débordement : offre, plafonds, effets, clés lues, et poids de chaque objet dans un duel simulé.

#include "../../Tests/BSTestMacros.h"

#if defined(BS_CLOUD_TESTS) || WITH_DEV_AUTOMATION_TESTS

#ifdef BS_CLOUD_TESTS
#include "BSPvpMatchUtil.h"
#include "BSPvpRecorder.h"
#include "PvP/BSPvpHud.h"
#include "PvP/BSPvpOfferBand.h"
#endif
#include "BSPvpSettingsKit.h"
#include "Progression/BSGameRng.h"
#include "Progression/BSPvpCards.h"
#include "PvP/BSPvpItems.h"
#include "PvP/BSPvpMatchState.h"

namespace BSPvpItemsKit
{
	/** Monde de papier : retient ce que les objets demandent. */
	class FHost : public IBSPvpItemsHost
	{
	public:
		struct FBonus { int32 Slot = 0; FString Item; FString Stat; float Value = 1.f; };
		TArray<FBonus> Bonuses;
		TArray<FString> Told;
		float Healed[5] = {};
		int32 Gold = 0, Purses = 0, Reaped = 0, ReapedHero = 0, Bounces = 0, Pushed = 0;
		float LastBounce = 0.f;
		float Tenacity = 1.f;

		virtual void HealBy(int32 Slot, float Amount) override { Healed[Slot] += Amount; }
		virtual void SetBonus(int32 Slot, const FString& Item, const FString& Stat, EBSStatLayer Layer, float Value) override
		{
			ClearBonus(Slot, Item);
			FBonus& B = Bonuses.AddDefaulted_GetRef();
			B.Slot = Slot;
			B.Item = Item;
			B.Stat = Stat;
			B.Value = Value;
		}
		virtual void ClearBonus(int32 Slot, const FString& Item) override { Bonuses.RemoveAll([Slot, &Item](const FBonus& B) { return B.Slot == Slot && B.Item == Item; }); }
		virtual bool Reap(int32 Slot, uint64 Target) override { ++Reaped; return true; }
		virtual bool ReapHero(int32 Slot, int32 Victim) override { ReapedHero = Victim; return true; }
		virtual void BounceFrom(int32 Slot, uint64 Target, float RangeM, float Damage) override { ++Bounces; LastBounce = Damage; }
		virtual void PushMonsters(int32 Slot, float RadiusM, float SpeedMS) override {}
		virtual void PushHero(int32 Slot, const FVector2D& From, float SpeedMS) override { ++Pushed; }
		virtual void DropPurse(int32 Slot, int32 InGold, const FVector2D& At) override { Gold += InGold; ++Purses; }
		virtual float SlowScale(int32 Slot) const override { return Tenacity; }
		virtual void Tell(int32 Slot, const FString& Item, const FString& Moment, int32 Other, float Seconds) override { Told.Add(Item + FString(TEXT(":")) + Moment); }

		float Of(int32 Slot, const TCHAR* Stat) const
		{
			float V = 1.f;
			for (const FBonus& B : Bonuses) { if (B.Slot == Slot && B.Stat == Stat) { V *= B.Value; } }
			return V;
		}
		int32 Said(const TCHAR* Line) const
		{
			int32 N = 0;
			for (const FString& T : Told) { N += T == Line ? 1 : 0; }
			return N;
		}
	};

	/** Quatre héros, avancés pas à pas. */
	struct FStage
	{
		FHost Host;
		FBSPvpItems Items{FBSPvpItemsConfig::Load(BSPvpTestData::TunedItems()), Host};
		TArray<FBSPvpItemBody> Bodies;
		int32 Tick = 0;

		FStage()
		{
			for (int32 Slot = 1; Slot <= 4; ++Slot)
			{
				FBSPvpItemBody& B = Bodies.AddDefaulted_GetRef();
				B.Slot = Slot;
				B.Team = BSPvpTeams::ForSlot(Slot);
				B.At = FVector2D(Slot * 10.0, 0.0);
				B.BaseSpeedMS = 7.f;
			}
			Run(1);
		}
		FBSPvpItemBody& Of(int32 Slot) { return Bodies[Slot - 1]; }
		void Run(int32 Steps) { for (int32 I = 0; I < Steps; ++I) { Items.Step(++Tick, Bodies); } }
		void RunS(float Seconds) { Run(FMath::RoundToInt(Seconds * 60.f)); }
		void Hurt(int32 Slot, float Damage)
		{
			const float Left = Items.Absorb(Slot, Damage);
			Of(Slot).Health = FMath::Max(Of(Slot).Health - Left, 0.f);
			Items.OnHurt(Slot, Damage, Of(Slot).Health, false);
		}
	};

	inline FBSPvpCards Cards()
	{
		FBSPvpCards C;
		TArray<FString> Errors;
		C.Load(BSPvpTestData::TunedItems(), Errors);
		return C;
	}

	/**
	 * Duel au contact avec un objet chez Mine : temps mis par le porteur pour tuer, et par l'autre pour le tuer. Chacun joue
	 * la rotation de son héros, six coups sur dix au but ; aucun déplacement, donc les objets de vitesse n'y pèsent rien.
	 * bBouts : par reprises de 5 s, séparées de 4 s sans coup, comme quand les deux se croisent ; sinon d'une traite.
	 */
	inline float Lead(const char* Mine, const char* Theirs, const TCHAR* Item, bool bBouts, const FBSPvpCombatConfig& C, const FBSPvpMatchConfig& M)
	{
		using namespace BSPvpSettingsKit;
		const char* Ids[2] = {Mine, Theirs};
		float Fell[2] = {99.f, 99.f};
		for (int32 Dying = 0; Dying < 2; ++Dying)
		{
			// Dying perd des PV ; l'autre frappe et ne meurt jamais, pour mesurer les deux temps à part
			FStage S;
			if (Item) { S.Items.Take(1, Item); }
			const FBuild B;
			const TArray<FBlow> Blows[2] = {Rotation(Ids[0], B), Rotation(Ids[1], B)};
			int32 At[2] = {0, 0};
			float Max[2] = {}, Left[2] = {};
			FBSPvpDuelVictim Victims[2];
			for (int32 I = 0; I < 2; ++I)
			{
				Max[I] = Left[I] = Num(BSPvpTestData::Hero(Ids[I]), TEXT("stats.max_health"));
				S.Of(I + 1).MaxHealth = S.Of(I + 1).Health = Max[I];
				S.Of(I + 1).At = FVector2D(I * 1.5, 0.0);
			}
			int32 Fight = 0; // horloge des coups : arrêtée entre deux reprises
			for (int32 T = 0; T < 5400 && Fell[Dying] > 90.f; ++T)
			{
				const bool bOn = !bBouts || T % 540 >= 240;
				S.Of(1).bActing = S.Of(2).bActing = bOn;
				Fight += bOn ? 1 : 0;
				for (int32 From = 0; From < 2; ++From)
				{
					const int32 To = 1 - From;
					for (; At[From] < Blows[From].Num() && Blows[From][At[From]].Tick <= Fight; ++At[From])
					{
						const FBlow& Blow = Blows[From][At[From]];
						if (At[From] % 5 == 1 || At[From] % 5 == 3) { continue; } // quatre coups sur dix à côté
						FBSPvpDuelHit Hit;
						Hit.AttackerSlot = From + 1;
						Hit.AttackerHero = FString(Ids[From]);
						Hit.VictimHero = FString(Ids[To]);
						Hit.Tag = Blow.Tag;
						const float Armor = Num(BSPvpTestData::Hero(Ids[To]), TEXT("stats.armor")) * S.Host.Of(To + 1, TEXT("armor"));
						Hit.PveDamage = BSPvpDuel::Incoming(Blow.Base * S.Host.Of(To + 1, TEXT("damage_taken_mult")), Armor, Blow.bPhysical, Max[To], 0.f, C);
						Hit.PveDamage *= S.Items.DuelFactor(From + 1, To + 1);
						const float Damage = Victims[To].Take(Hit, Max[To], T, 60, C, M).Damage;
						if (Damage <= 0.f) { continue; }
						S.Items.OnDuel(From + 1, To + 1);
						const float Passed = S.Items.Absorb(To + 1, Damage);
						Left[To] -= Passed;
						if (To != Dying) { Left[To] = FMath::Max(Left[To], Max[To] * 0.5f); }
						S.Of(To + 1).Health = FMath::Max(Left[To], 0.f);
						S.Items.OnHurt(To + 1, Damage, FMath::Max(Left[To], 0.f), false);
						S.Items.OnHit(From + 1, static_cast<uint64>(To + 1), EBSPvpPrey::Hero, Blow.Tag, FString(Blow.Tag).Contains(TEXT("ult")), Damage, Left[To] / Max[To]);
					}
				}
				const float HealedWas[2] = {S.Host.Healed[1], S.Host.Healed[2]};
				S.Run(1);
				for (int32 I = 0; I < 2; ++I)
				{
					Left[I] = FMath::Min(Left[I] + S.Host.Healed[I + 1] - HealedWas[I], Max[I]);
					S.Of(I + 1).Health = FMath::Max(Left[I], 0.f);
				}
				if (S.Host.ReapedHero == Dying + 1) { Left[Dying] = 0.f; }
				S.Host.ReapedHero = 0;
				if (Left[Dying] <= 0.f) { Fell[Dying] = static_cast<float>(T) / 60.f; }
			}
		}
		return Fell[0] / Fell[1];
	}
}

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
		BS_TRUE("en une phrase", S.Answer.Len() <= 80);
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
	BS_NEAR("l'adversaire traversé : −20 %", S.Host.Of(2, TEXT("move_speed_mult")), 0.8, 1e-4);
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

	BSPvpItemsKit::FStage H;
	H.Items.Take(1, TEXT("sabots_foudre"));
	H.Of(1).SpeedMS = 7.f;
	H.RunS(2.9f);
	BS_NEAR("pas encore", H.Host.Of(1, TEXT("dash_speed_mult")), 1.0, 1e-4);
	H.RunS(0.2f);
	BS_NEAR("3 s de course : le dash double", H.Host.Of(1, TEXT("dash_speed_mult")), 2.0, 1e-4);
	H.Of(1).bDashing = true;
	H.Run(10);
	BS_NEAR("tout le long du dash", H.Host.Of(1, TEXT("dash_speed_mult")), 2.0, 1e-4);
	H.Of(1).bDashing = false;
	H.Run(1);
	BS_NEAR("un seul dash", H.Host.Of(1, TEXT("dash_speed_mult")), 1.0, 1e-4);
	H.RunS(3.1f);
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
	BS_NEAR("lui", G.Host.Of(1, TEXT("move_speed_mult")), 1.15, 1e-4);
	BS_NEAR("son allié, une seule fois", G.Host.Of(3, TEXT("move_speed_mult")), 1.15, 1e-4);
	BS_NEAR("pas l'adversaire", G.Host.Of(2, TEXT("move_speed_mult")), 1.0, 1e-4);
	G.RunS(8.1f);
	BS_NEAR("8 s", G.Host.Of(1, TEXT("move_speed_mult")), 1.0, 1e-4);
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
	BS_NEAR("+10 % contre un héros", B.Items.DuelFactor(1, 2), 1.1, 1e-4);
	B.Hurt(1, 1.f);
	B.Run(1);
	BS_NEAR("touché : tout tombe", B.Host.Of(1, TEXT("damage_mult")), 1.0, 1e-4);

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
	BS_EQ("chez l'adversaire : une sur deux", S.Host.Purses, 25);

	BSPvpItemsKit::FStage R;
	R.Items.Take(1, TEXT("relais_foule"));
	for (FBSPvpItemBody& B : R.Bodies) { B.Health = 40.f; }
	R.Of(1).At = FVector2D(0.0, 0.0);
	R.Of(3).At = FVector2D(5.0, 0.0);
	R.Run(1);
	R.Items.OnKill(1, EBSPvpPrey::Elite, FVector2D(2.0, 0.0), 1, false);
	BS_NEAR("Élite au contact : 4 %", R.Host.Healed[1], 4.0, 1e-3);
	BS_NEAR("l'allié proche en a la moitié", R.Host.Healed[3], 2.0, 1e-3);
	R.Items.OnKill(1, EBSPvpPrey::Elite, FVector2D(9.0, 0.0), 1, false);
	BS_NEAR("à distance : rien", R.Host.Healed[1], 4.0, 1e-3);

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
	BS_EQ("un seul héros à 3,5 m", G.Host.Pushed, 1);
	BS_NEAR("armure fendue", G.Host.Of(2, TEXT("armor")), 0.7, 1e-4);
	G.RunS(3.1f);
	BS_NEAR("3 s", G.Host.Of(2, TEXT("armor")), 1.0, 1e-4);
	for (int32 I = 0; I < 3; ++I) { G.Hurt(1, 5.f); }
	G.Run(1);
	BS_EQ("pas avant 6 s", G.Host.Said(TEXT("garde_brisee:wave")), 1);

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
	const FBSPvpHudConfig Cfg = FBSPvpHudConfig::Load(BSPvpTestData::Hud());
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
	// Les vraies cartes dans la bande, trois par trois
	const auto CardOf = [](const FBSItemDef& Item)
	{
		FBSOfferCard C;
		C.Id = Item.Id;
		C.Name = Item.Name;
		C.Rarity = static_cast<EBSRarity>(Item.RarityRank());
		C.EffectLines.Add(Item.Description);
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
			Extra.Emblem = FString(TEXT("cards/emblem_item_")) + All[At + K].Item.Id + TEXT(".png");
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
	const FBSPvpCombatConfig C = BSPvpConfig::LoadCombat(BSPvpTestData::TunedPvp());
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
	BS_PASS;
}
#endif

#endif
