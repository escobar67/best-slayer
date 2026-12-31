// Cartes du Débordement comparées au jeu Godot : chaque suite de BSCartesGolden.h (offres tirées par pvp_items.gd sur le
// vrai pvp_items.json, écrites par unreal/tools/cloud-tests/modules/cartes_golden.golden.gd) est rejouée en C++ sur le même
// fichier et le même flux de hasard. Même graine = mêmes cartes, mêmes raretés, mêmes prises rognées aux plafonds.
// Couvre aussi trois règles chiffrées d'objets (Sceau de l'ultime, Poche profonde, Coup de grâce).
// Unreal : UnrealEditor-Cmd.exe "<abs>/BestSlayer.uproject" -ExecCmds="Automation RunTests BestSlayer.CartesGolden; Quit" -unattended -nullrhi
// Cloud (logique pure, sans Unreal) : bash unreal/tools/cloud-tests/run.sh cartes_golden

#include "../../Tests/BSTestMacros.h"

#if defined(BS_CLOUD_TESTS) || WITH_DEV_AUTOMATION_TESTS

#include "BSCartesGolden.h"
#include "BSPvpTestData.h"
#include "Progression/BSGameRng.h"
#include "Progression/BSPvpCards.h"
#include "PvP/BSPvpEnd.h"
#include "PvP/BSPvpItems.h"
#include "PvP/BSPvpLobby.h"

#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <string>

namespace BSCartesGoldenUtil
{
	inline FString Str(const char* S)
	{
#ifdef BS_CLOUD_TESTS
		return FString(S);
#else
		return FString(UTF8_TO_TCHAR(S));
#endif
	}

	inline std::string Utf8(const FString& S)
	{
#ifdef BS_CLOUD_TESTS
		return std::string(*S);
#else
		return std::string(TCHAR_TO_UTF8(*S));
#endif
	}

	inline std::string Num(double V)
	{
		char Buf[48];
		std::snprintf(Buf, sizeof(Buf), "%.6f", V);
		return Buf;
	}

	/** Id de carte tel que Godot l'écrit : une spéciale garde son nom de données, sans « _pvp ». */
	inline std::string CardId(const FBSItemDef& Card) { return Utf8(Card.Special.IsEmpty() ? Card.Id : Card.Special); }

	/** Rejoue une suite comme le générateur ; renvoie le texte des 30 offres. */
	inline std::string Replay(const FBSPvpCards& Cards, const BSCartesGolden::FRun& Run)
	{
		const long long Seed = std::strtoll(Run.Seed, nullptr, 10);
		FBSGameRng Rng(static_cast<uint64>(Seed));
		FBSInventory Owned;
		if (Run.Full)
		{
			for (const FBSPvpCards::FSpecial& S : Cards.GetSpecials()) { Owned.Add(S.Item.Id, S.Item.MaxStacks); }
		}
		TArray<FBSItemDef> Picked;
		FBSPvpOfferRequest Ask;
		Ask.TeamSize = Run.TeamSize;
		Ask.KitChance = Run.KitChance;
		Ask.PityAfter = Run.PityAfter;
		for (const auto& K : BSCartesGolden::Kit)
		{
			FBSItemDef Kit;
			Kit.Id = Str(K[0]);
			Kit.Rarity = Str(K[1]);
			Ask.KitItems.Add(Kit);
		}
		std::string Out;
		for (int32 N = 0; N < 30; ++N)
		{
			bool bSpecial = false;
			const TArray<FBSItemDef> Offer = Cards.Roll(Rng, Owned, Picked, Ask, bSpecial);
			std::string Text;
			for (int32 I = 0; I < Offer.Num(); ++I)
			{
				Text += (I > 0 ? "," : "") + CardId(Offer[I]) + "/" + Utf8(Offer[I].Rarity);
			}
			Text += bSpecial ? "*|" : "|";
			if (Offer.Num() > 0)
			{
				const FBSItemDef& Card = Offer[static_cast<int32>((N + (Seed < 0 ? -Seed : Seed)) % Offer.Num())];
				bool bBase = false;
				for (const FBSPvpCards::FBase& B : Cards.GetBase()) { bBase = bBase || B.Item.Id == Card.Id; }
				if (bBase)
				{
					FBSItemDef Took = Cards.Clamp(Card, Picked);
					Picked.Add(Took);
					Took.Stats.Sort([](const FBSItemStat& A, const FBSItemStat& B) { return A.Key < B.Key; });
					Text += CardId(Card) + "=";
					for (int32 S = 0; S < Took.Stats.Num(); ++S)
					{
						Text += (S > 0 ? "," : "") + Utf8(Took.Stats[S].Key) + ":" + Num(Took.Stats[S].Value);
					}
				}
				else if (!Card.Special.IsEmpty())
				{
					Owned.Add(Card.Id);
					Text += "+" + CardId(Card);
				}
				else
				{
					Text += "kit";
				}
			}
			Out += (N > 0 ? ";" : "") + Text;
			Ask.PityMisses = Offer.Num() > 0 && Offer[0].Rarity == TEXT("commun") ? Ask.PityMisses + 1 : 0;
			Ask.SpecialMisses = bSpecial ? 0 : Ask.SpecialMisses + 1;
		}
		return Out;
	}

	inline TArray<FString> List(const char* S)
	{
		TArray<FString> Out;
		std::string Cur;
		for (const char* P = S; ; ++P)
		{
			if (*P == ',' || *P == '\0')
			{
				if (!Cur.empty()) { Out.Add(Str(Cur.c_str())); }
				Cur.clear();
				if (*P == '\0') { break; }
			}
			else
			{
				Cur += *P;
			}
		}
		return Out;
	}

	/** Première offre qui diffère, pour un message lisible. */
	inline std::string FirstGap(const std::string& Got, const std::string& Want)
	{
		size_t A = 0;
		size_t B = 0;
		int32 N = 0;
		while (true)
		{
			const size_t EA = Got.find(';', A);
			const size_t EB = Want.find(';', B);
			const std::string G = Got.substr(A, EA == std::string::npos ? std::string::npos : EA - A);
			const std::string W = Want.substr(B, EB == std::string::npos ? std::string::npos : EB - B);
			if (G != W)
			{
				return "offre " + std::to_string(N) + " : C++ « " + G.substr(0, 220) + " » ≠ Godot « " + W.substr(0, 220) + " »";
			}
			if (EA == std::string::npos || EB == std::string::npos)
			{
				return "longueurs différentes";
			}
			A = EA + 1;
			B = EB + 1;
			++N;
		}
	}
}

#ifdef BS_CLOUD_TESTS
#define BS_CARTES_FAIL(Buf) BSCloud::Fail("cas Godot", Buf)
#else
#define BS_CARTES_FAIL(Buf) AddError(FString(UTF8_TO_TCHAR(Buf)))
#endif

BS_TEST(FBSCartesGoldenOffersTest, "BestSlayer.CartesGolden.LevelOffersAndCapsMatchGodot")
{
	using namespace BSCartesGoldenUtil;
	// Arrange : pvp_items.json tel que Godot le lit (sans les réglages d'Unreal)
	FBSPvpCards Cards;
	TArray<FString> Errors;
	const bool bRead = Cards.Load(BSPvpTestData::Items(), Errors);
	BS_TRUE("pvp_items.json lu", bRead);

	// Act + Assert : chaque suite de 30 offres, carte par carte
	int32 Failures = 0;
	int32 Runs = 0;
	for (const BSCartesGolden::FRun& Run : BSCartesGolden::Runs)
	{
		const std::string Got = Replay(Cards, Run);
		if (Got != Run.Offers && ++Failures <= 12)
		{
			char Buf[700];
			std::snprintf(Buf, sizeof(Buf), "graine %s, équipe %d, kit %.2f, malchance %d : %s", Run.Seed, Run.TeamSize, Run.KitChance,
				Run.PityAfter, FirstGap(Got, Run.Offers).c_str());
			BS_CARTES_FAIL(Buf);
		}
		++Runs;
	}
	BS_EQ("suites rejouées", Runs, 54);
	BS_EQ("aucun écart avec Godot (offres de niveau du Débordement)", Failures, 0);
	BS_PASS;
}

BS_TEST(FBSCartesGoldenRulesTest, "BestSlayer.CartesGolden.ItemRulesMatchGodot")
{
	// Arrange : réglages des objets lus dans le même fichier
	const FBSPvpItemsConfig Cfg = FBSPvpItemsConfig::Load(BSPvpTestData::Items());
	static const EBSPvpPrey Preys[] = {EBSPvpPrey::Monster, EBSPvpPrey::Elite, EBSPvpPrey::Boss, EBSPvpPrey::Hero};

	// Act + Assert
	int32 Failures = 0;
	int32 Checked = 0;
	for (const BSCartesGolden::FRule& R : BSCartesGolden::Rules)
	{
		double Got = 0.0;
		const int32 A = static_cast<int32>(R.A);
		const int32 B = static_cast<int32>(R.B);
		if (std::strcmp(R.Fn, "seal") == 0) { Got = FBSPvpItems::SealShare(A, B, Cfg.Seal); }
		else if (std::strcmp(R.Fn, "purse") == 0) { Got = FBSPvpItems::PurseGold(A, B != 0, Cfg.Purse); }
		else if (std::strcmp(R.Fn, "reap") == 0) { Got = FBSPvpItems::ReapBelow(Preys[A], Cfg.Reap); }
		else { Got = -12345.0; }
		const double Tol = 1e-5;
		if ((Got - R.Out > Tol || R.Out - Got > Tol) && ++Failures <= 20)
		{
			char Buf[200];
			std::snprintf(Buf, sizeof(Buf), "%s(%g, %g) : C++ %g ≠ Godot %g", R.Fn, R.A, R.B, Got, R.Out);
			BS_CARTES_FAIL(Buf);
		}
		++Checked;
	}
	BS_TRUE("des cas comparés", Checked > 150);
	BS_EQ("aucun écart avec Godot (Sceau, Poche profonde, Coup de grâce)", Failures, 0);
	BS_PASS;
}

BS_TEST(FBSCartesGoldenLobbyTest, "BestSlayer.CartesGolden.LobbyBotsAndChoicesMatchGodot")
{
	using namespace BSCartesGoldenUtil;
	// Arrange : choix des quatre emplacements, liste des héros et graine écrits dans chaque cas
	int32 Failures = 0;
	int32 Checked = 0;

	// Act + Assert : bots « aléatoire » tirés d'après la graine (même graine, mêmes héros dans les deux jeux)
	for (const BSCartesGolden::FLobby& L : BSCartesGolden::Lobbies)
	{
		const TArray<FBSPvpSeat> Seats = BSPvpLobbyModel::Resolve(List(L.Choices), static_cast<int64>(std::strtoll(L.Seed, nullptr, 10)), List(L.Heroes));
		std::string Got;
		for (int32 I = 0; I < Seats.Num(); ++I) { Got += (I > 0 ? "," : "") + Utf8(Seats[I].HeroId); }
		if (Got != L.Roster && ++Failures <= 20)
		{
			char Buf[400];
			std::snprintf(Buf, sizeof(Buf), "salon graine %s, héros %s, choix %s : C++ %s ≠ Godot %s", L.Seed, L.Heroes, L.Choices, Got.c_str(), L.Roster);
			BS_CARTES_FAIL(Buf);
		}
		++Checked;
	}
	// Choix qui défilent
	for (const BSCartesGolden::FCycle& C : BSCartesGolden::Cycles)
	{
		const std::string Got = Utf8(BSPvpLobbyModel::Cycle(Str(C.Current), C.Slot, C.Step, List(C.Heroes), List(C.Playable)));
		if (Got != C.Out && ++Failures <= 20)
		{
			char Buf[300];
			std::snprintf(Buf, sizeof(Buf), "défilement « %s », emplacement %d, pas %d, jouables %s : C++ %s ≠ Godot %s", C.Current, C.Slot, C.Step,
				C.Playable, Got.c_str(), C.Out);
			BS_CARTES_FAIL(Buf);
		}
		++Checked;
	}
	BS_TRUE("des cas comparés", Checked > 1200);
	BS_EQ("aucun écart avec Godot (salon du Débordement)", Failures, 0);
	BS_PASS;
}

BS_TEST(FBSCartesGoldenEndTest, "BestSlayer.CartesGolden.EndScreenMatchesGodot")
{
	using namespace BSCartesGoldenUtil;
	// Arrange
	static const EBSPvpEndResult Results[] = {EBSPvpEndResult::Won, EBSPvpEndResult::Lost, EBSPvpEndResult::Draw};
	int32 Failures = 0;
	int32 Checked = 0;
	char Buf[300];

	// Act + Assert : pourcentages des Fanaux
	for (const BSCartesGolden::FFanal& F : BSCartesGolden::Fanals)
	{
		FString A;
		FString B;
		BSPvpEndModel::FanalTexts(static_cast<float>(F.A), static_cast<float>(F.B), A, B);
		if ((Utf8(A) != F.OutA || Utf8(B) != F.OutB) && ++Failures <= 20)
		{
			std::snprintf(Buf, sizeof(Buf), "Fanaux %g / %g : C++ %s / %s ≠ Godot %s / %s", F.A, F.B, Utf8(A).c_str(), Utf8(B).c_str(), F.OutA, F.OutB);
			BS_CARTES_FAIL(Buf);
		}
		++Checked;
	}
	// Raison et titre
	for (const BSCartesGolden::FReason& R : BSCartesGolden::Reasons)
	{
		const std::string Key = Utf8(BSPvpEndModel::ReasonKey(Results[R.Result], Str(R.Reason)));
		const std::string Title = Utf8(BSPvpEndModel::TitleKey(Results[R.Result]));
		if ((Key != R.Key || Title != R.Title) && ++Failures <= 20)
		{
			std::snprintf(Buf, sizeof(Buf), "raison %d « %s » : C++ %s, %s ≠ Godot %s, %s", R.Result, R.Reason, Key.c_str(), Title.c_str(), R.Key, R.Title);
			BS_CARTES_FAIL(Buf);
		}
		++Checked;
	}
	// Résultat vu du poste
	for (const BSCartesGolden::FResult& R : BSCartesGolden::Results)
	{
		const EBSPvpWinner W = std::strcmp(R.Winner, "rouge") == 0 ? EBSPvpWinner::Rouge : (std::strcmp(R.Winner, "bleu") == 0 ? EBSPvpWinner::Bleu : EBSPvpWinner::Nul);
		const EBSPvpTeam L = std::strcmp(R.Local, "rouge") == 0 ? EBSPvpTeam::Rouge : EBSPvpTeam::Bleu;
		const int32 Got = static_cast<int32>(BSPvpEndModel::ResultFor(W, L));
		if (Got != R.Result && ++Failures <= 20)
		{
			std::snprintf(Buf, sizeof(Buf), "résultat gagnant « %s », poste %s : C++ %d ≠ Godot %d", R.Winner, R.Local, Got, R.Result);
			BS_CARTES_FAIL(Buf);
		}
		++Checked;
	}
	// Meilleures valeurs du tableau (colonnes dans l'ordre de Godot, qui est celui d'EBSPvpEndColumn)
	for (const BSCartesGolden::FBest& Row : BSCartesGolden::Bests)
	{
		TArray<FBSPvpEndPlayer> Players;
		for (int32 P = 0; P < 4; ++P)
		{
			FBSPvpEndPlayer& Pl = Players.AddDefaulted_GetRef();
			Pl.Slot = P + 1;
			for (int32 Col = 0; Col < FBSPvpEndPlayer::Columns; ++Col) { Pl.Values[Col] = Row.Values[P][Col]; }
		}
		BSPvpEndModel::MarkBest(Players);
		for (int32 Col = 0; Col < FBSPvpEndPlayer::Columns; ++Col)
		{
			bool bSame = true;
			for (const FBSPvpEndPlayer& Pl : Players)
			{
				bSame = bSame && Pl.bBest[Col] == (Row.Best[Col] >= 0 && Pl.Values[Col] == Row.Best[Col]);
			}
			if (!bSame && ++Failures <= 20)
			{
				std::snprintf(Buf, sizeof(Buf), "meilleure valeur, colonne %d : Godot %d, C++ marque autre chose", Col, Row.Best[Col]);
				BS_CARTES_FAIL(Buf);
			}
		}
		++Checked;
	}
	BS_TRUE("des cas comparés", Checked > 500);
	BS_EQ("aucun écart avec Godot (écran de fin du Débordement)", Failures, 0);
	BS_PASS;
}

#undef BS_CARTES_FAIL

#endif
