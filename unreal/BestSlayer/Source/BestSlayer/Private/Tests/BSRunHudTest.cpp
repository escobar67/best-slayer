// Tests du HUD de partie, des cartes et de la fiche du héros (UI/Hud/).
// Cloud : bash unreal/tools/cloud-tests/run.sh interface. PC : BestSlayer.Interface.*
// Aperçus : BS_MENU_DUMP=<dossier> bash unreal/tools/cloud-tests/run.sh interface ; python3 unreal/tools/menu_previews.py <dossier>
#include "BSTestMacros.h"

#if defined(BS_CLOUD_TESTS) || WITH_DEV_AUTOMATION_TESTS

#include "UI/BSCardArt.h"
#include "BSTestPaint.h"
#include "UI/BSComfort.h"
#include "UI/Menus/BSKeyGlyph.h"
#include "Enemies/BSBestiaryLines.h"
#include "UI/Hud/BSMerchantScreen.h"
#include "UI/Hud/BSRunHudAnnounce.h"
#include "UI/Hud/BSExecutionSign.h"
#include "UI/Hud/BSRunHudBoss.h"
#include "UI/Hud/BSRunHudCaptions.h"
#include "UI/Hud/BSRunHudFill.h"
#include "UI/Hud/BSRunHudFocus.h"
#include "UI/Hud/BSRunHudGauges.h"
#include "UI/Hud/BSRunHudSheet.h"
#include "UI/Hud/BSRunHudSignals.h"
#include "UI/Hud/BSRunOfferReserve.h"
#include "UI/Menus/BSMenuCatalog.h"
#include "UI/Menus/BSMenuDraw.h"
#include "UI/Menus/BSMenuPause.h"
#include "UI/Menus/BSTextFit.h"

#include "BSCrowdField.h"
#include "BSCrowdMotion.h"
#include "BSLangueProbe.h"
#if defined(BS_CLOUD_TESTS)
#include "BSItemsJsonFixture.h"
#include "BSMenuFixture.h"
#include "BSProgressionJsonFixture.h"
#include "BSRunHudFixture.h"
#include <cstdio>
#include <cstdlib>
#else
#include "Data/BSDataTuning.h"
#include "Hero/Common/BSFlatJsonLoader.h"
#include "UI/Menus/BSMenuDataLoader.h"
#endif

namespace BSRunHudTestUtil
{
	/** Surface qui mesure avec les vraies largeurs de police (cloud) et note tout ce qui est dessiné. */
	class FRecorder : public IBSMenuCanvas
	{
	public:
		explicit FRecorder(float InWidth = 1920.f) : ScreenW(InWidth) {}
#if defined(BS_CLOUD_TESTS)
		virtual ~FRecorder() override { BSLangueProbe::Judge(Lines, ScreenW); }
#endif
		struct FLine
		{
			FString Text;
			float X = 0.f;
			float Y = 0.f;
			float W = 0.f;
			float Px = 0.f;
		};
		mutable int32 Calls = 0;
		TArray<FLine> Lines;
		TArray<FBSMenuRect> Pictures;
		TArray<FString> MissingImages;

		virtual float Width() const override { return ScreenW; }
		virtual float TextWidth(const FString& Text, const FBSMenuTextStyle& Style) const override
		{
#if defined(BS_CLOUD_TESTS) && !defined(BS_COMME_PC)
			const auto& Table = BSMenuFixture::Advances(static_cast<int>(Style.Font));
			float Sum = 0.f;
			const char* P = *Text;
			while (*P != 0)
			{
				unsigned Ch = static_cast<unsigned char>(*P++);
				const int Extra = Ch >= 0xF0 ? 3 : (Ch >= 0xE0 ? 2 : (Ch >= 0xC0 ? 1 : 0));
				Ch = Extra == 3 ? (Ch & 7u) : (Extra == 2 ? (Ch & 15u) : (Extra == 1 ? (Ch & 31u) : Ch));
				for (int I = 0; I < Extra && *P != 0; ++I)
				{
					Ch = (Ch << 6) | (static_cast<unsigned char>(*P++) & 63u);
				}
				const auto It = Table.find(Ch);
				Sum += (It != Table.end() ? static_cast<float>(It->second) : 600.f) + Style.Tracking;
			}
			return Sum * Style.Px / 1000.f;
#else
			return BSTestPaint::TextWidth(Text, Style);
#endif
		}
		virtual FBSMenuPoint ImageSize(const FString& Path) const override
		{
#if defined(BS_CLOUD_TESTS)
			const auto It = BSMenuFixture::Images().find(*Path);
			return It != BSMenuFixture::Images().end() ? FBSMenuPoint{static_cast<float>(It->second.W), static_cast<float>(It->second.H)} : FBSMenuPoint{};
#else
			return BSTestPaint::ImageSize(Path);
#endif
		}
		bool HasText(const FString& Part) const
		{
			for (const FLine& L : Lines)
			{
				if (L.Text.Contains(Part))
				{
					return true;
				}
			}
			return false;
		}
#if defined(BS_CLOUD_TESTS)
		std::string Dump;
		void Save(const char* Name) const
		{
			const char* Dir = std::getenv("BS_MENU_DUMP");
			const char* Tail = BSLangueProbe::DumpTail();
			if (Dir == nullptr || Tail == nullptr)
			{
				return;
			}
			if (FILE* F = std::fopen((std::string(Dir) + "/" + Name + Tail + ".jsonl").c_str(), "w"))
			{
				std::fprintf(F, "{\"w\":%.1f}\n%s", static_cast<double>(ScreenW), Dump.c_str());
				std::fclose(F);
			}
		}
#else
		void Save(const char*) const {}
#endif

	protected:
#if defined(BS_CLOUD_TESTS)
		static std::string N(float V) { char B[32]; std::snprintf(B, sizeof(B), "%.3f", static_cast<double>(V)); return B; }
		static std::string R4(const FBSMenuRect& R) { return "[" + N(R.X) + "," + N(R.Y) + "," + N(R.W) + "," + N(R.H) + "]"; }
		static std::string C4(const FBSMenuColor& C) { return "[" + N(C.R) + "," + N(C.G) + "," + N(C.B) + "," + N(C.A) + "]"; }
		static std::string Q(const FString& S)
		{
			std::string O = "\"";
			for (const char* P = *S; *P != 0; ++P)
			{
				if (*P == '"' || *P == '\\')
				{
					O += '\\';
				}
				O += *P;
			}
			return O + "\"";
		}
		void Put(const std::string& S) { Dump += "{" + S + "}\n"; ++Calls; }
#else
		void Put(const FString&) { ++Calls; }
#endif
		virtual void DrawBox(const FBSMenuRect& R, const FBSMenuColor& C) override
		{
#if defined(BS_CLOUD_TESTS)
			Put("\"k\":\"box\",\"r\":" + R4(R) + ",\"c\":" + C4(C));
#else
			Put(FString());
#endif
		}
		virtual void DrawGradient(const FBSMenuRect& R, bool bAlongX, const TArray<FBSMenuStop>& Stops) override
		{
#if defined(BS_CLOUD_TESTS)
			std::string S;
			for (const FBSMenuStop& St : Stops)
			{
				S += (S.empty() ? "" : ",") + ("[" + N(St.At) + "," + C4(St.Color) + "]");
			}
			Put("\"k\":\"grad\",\"r\":" + R4(R) + ",\"x\":" + (bAlongX ? "true" : "false") + ",\"s\":[" + S + "]");
#else
			Put(FString());
#endif
		}
		virtual void DrawImage(const FString& Path, const FBSMenuRect& R, const FBSMenuRect& Uv, const FBSMenuColor& Tint) override
		{
			if (ImageSize(Path).X <= 0.f)
			{
				MissingImages.Add(Path);
			}
			Pictures.Add(R);
#if defined(BS_CLOUD_TESTS)
			Put("\"k\":\"img\",\"p\":" + Q(Path) + ",\"r\":" + R4(R) + ",\"uv\":" + R4(Uv) + ",\"c\":" + C4(Tint));
#else
			Put(FString());
#endif
		}
		virtual void DrawTextLine(float X, float BaselineY, const FString& Text, const FBSMenuTextStyle& Style, float Scale) override
		{
			FLine L;
			L.Text = Text;
			L.W = TextWidth(Text, Style);
			L.X = Style.Align == EBSMenuAlign::Center ? X - L.W * 0.5f : (Style.Align == EBSMenuAlign::Right ? X - L.W : X);
			L.Y = BaselineY;
			L.Px = Style.Px;
			Lines.Add(L);
#if defined(BS_CLOUD_TESTS)
			Put("\"k\":\"text\",\"x\":" + N(X) + ",\"y\":" + N(BaselineY) + ",\"t\":" + Q(Text) + ",\"f\":" + std::to_string(static_cast<int>(Style.Font)) + ",\"px\":" + N(Style.Px)
				+ ",\"c\":" + C4(Style.Color) + ",\"a\":" + std::to_string(static_cast<int>(Style.Align)) + ",\"tr\":" + N(Style.Tracking) + ",\"sh\":" + N(Style.Shadow) + ",\"sc\":" + N(Scale));
#else
			Put(FString());
#endif
		}
		virtual void DrawGlow(const FBSMenuRect& R, float Spread, const FBSMenuColor& C) override
		{
#if defined(BS_CLOUD_TESTS)
			Put("\"k\":\"glow\",\"r\":" + R4(R) + ",\"d\":" + N(Spread) + ",\"c\":" + C4(C));
#else
			Put(FString());
#endif
		}
		virtual void DrawPoly(const TArray<FBSMenuPoint>& Points, const FBSMenuColor& C) override { Shape("poly", Points, 0.f, C); }
		virtual void DrawStroke(const TArray<FBSMenuPoint>& Points, float T, const FBSMenuColor& C) override { Shape("stroke", Points, T, C); }

	private:
#if defined(BS_CLOUD_TESTS)
		void Shape(const char* Kind, const TArray<FBSMenuPoint>& Points, float T, const FBSMenuColor& C)
		{
			std::string S;
			for (const FBSMenuPoint& P : Points) { S += (S.empty() ? "[" : ",[") + N(P.X) + "," + N(P.Y) + "]"; }
			Put(std::string("\"k\":\"") + Kind + "\",\"p\":[" + S + "],\"w\":" + N(T) + ",\"c\":" + C4(C));
		}
#else
		void Shape(const char*, const TArray<FBSMenuPoint>&, float, const FBSMenuColor&) { Put(FString()); }
#endif
		float ScreenW;
	};

	inline FBSMenuFiles LoadFiles()
	{
		FBSMenuFiles F;
#if defined(BS_CLOUD_TESTS)
		F.Po = FString(BSMenuFixture::Po());
		auto Fill = [](FBSFlatJson& Out, const std::string& Name)
		{
			const auto It = BSMenuFixture::Files().find(Name);
			if (It == BSMenuFixture::Files().end())
			{
				return;
			}
			for (const BSMenuFixture::FEntry& E : It->second)
			{
				if (E.Text != nullptr)
				{
					Out.AddText(FString(E.Key), FString(E.Text));
				}
				else
				{
					Out.AddNumber(FString(E.Key), E.Number);
				}
			}
		};
		Fill(F.Hud, "hud.json");
		Fill(F.Maps, "arena_maps.json");
		Fill(F.MapArt, "map_art.json");
		Fill(F.Waves, "arena_waves.json");
		Fill(F.Meta, "meta.json");
		Fill(F.Credits, "credits.json");
		for (const FString& Id : BSMenuCatalog::HeroIds())
		{
			FBSFlatJson J;
			Fill(J, "heroes/" + std::string(*Id) + ".json");
			F.Heroes.Add(J);
		}
#else
		TArray<FString> LoadErrors;
		BSMenuDataLoader::LoadFiles(F, LoadErrors);
#endif
		return F;
	}

	inline FBSFlatJson Json(const char* File)
	{
		FBSFlatJson Out;
#if defined(BS_CLOUD_TESTS)
		for (const auto& E : BSProgressionJsonFixture::Entries)
		{
			if (FString(E.File) == FString(File))
			{
				if (E.Text) { Out.AddText(E.Key, E.Text); } else { Out.AddNumber(E.Key, E.Number); }
			}
		}
		const auto Shared = BSMenuFixture::Files().find(File);
		if (Out.Entries.Num() == 0 && Shared != BSMenuFixture::Files().end())
		{
			for (const BSMenuFixture::FEntry& E : Shared->second)
			{
				if (E.Text) { Out.AddText(E.Key, E.Text); } else { Out.AddNumber(E.Key, E.Number); }
			}
		}
#else
		TArray<FString> LoadErrors;
		BSFlatJsonLoader::LoadDataFile(FString(ANSI_TO_TCHAR(File)), Out, LoadErrors);
#endif
		return Out;
	}

	inline FBSFlatJson TunedJson(const char* File)
	{
#if defined(BS_CLOUD_TESTS)
		FBSFlatJson Out;
		for (const auto& E : BSItemsJsonFixture::Entries)
		{
			if (FString(E.File) == FString(File)) { if (E.Text) { Out.AddText(E.Key, E.Text); } else { Out.AddNumber(E.Key, E.Number); } }
		}
		return Out;
#else
		// « reglages/ » nomme la version réglée au cloud ; ici le lecteur du jeu la pose lui-même
		const BSDataTuning::FScopedOn On;
		return Json(File + (FString(File).StartsWith(TEXT("reglages/")) ? 9 : 0));
#endif
	}

	inline FBSFlatJson CardArt()
	{
		FBSFlatJson Out;
#if defined(BS_CLOUD_TESTS)
		for (const auto& E : BSRunHudFixture::CardArtUnreal) { Out.AddText(E.Key, E.Text); }
#else
		const BSDataTuning::FScopedOn On;
		TArray<FString> LoadErrors;
		BSFlatJsonLoader::LoadDataFile(TEXT("../ui/cards/card_art.json"), Out, LoadErrors);
#endif
		return Out;
	}

	/** Tout ce qu'une partie charge, lu une fois. */
	struct FWorld
	{
		FBSMenuCatalog Menu;
		FBSMenuFiles Files;
		FBSProgressionData Data;
		FBSFlatJson Art;
		FBSTransformations Forms;
		TArray<FString> Errors;
		explicit FWorld(bool bTuned = false)
		{
			Files = LoadFiles();
			BSMenuCatalog::Build(Files, FBSMenuAvailability(), Menu, Errors);
			const FBSFlatJson Loot = bTuned ? TunedJson("reglages/loot_items.json") : Json("loot_items.json");
			Data.Load(Loot, bTuned ? TunedJson("reglages/progression.json") : Json("progression.json"), bTuned ? TunedJson("reglages/currencies.json") : Json("currencies.json"), Json("mutators.json"), Json("stats.json"), Errors);
			Forms.Load(Loot, Errors);
			Art = CardArt();
		}
		int32 HeroIndex(const FString& Id) const
		{
			const TArray<FString> Ids = BSMenuCatalog::HeroIds();
			for (int32 I = 0; I < Ids.Num(); ++I) { if (Ids[I] == Id) { return I; } }
			return 0;
		}
		FBSRunHudStatBook Book(const FString& Id) const
		{
			FBSRunHudStatBook B;
			B.Load(Id, Files.Heroes[HeroIndex(Id)], Data.Stats, 2.f, Menu.Texts);
			return B;
		}
	};
	/** Vrai : les écrans lisent les réglages d'Unreal (cloud seulement). */
	inline bool& Tuned() { static bool bOn = false; return bOn; }
	/** Le temps d'un test, lit les réglages d'Unreal. */
	struct FTunedScope
	{
		FTunedScope() { Tuned() = true; }
		~FTunedScope() { Tuned() = false; }
	};
	inline const FWorld& World()
	{
		static FWorld W;
		static FWorld WithTuning(true);
		static int32 Read = BSLangue::Revision();
		if (Read != BSLangue::Revision()) // relu quand la langue change
		{
			Read = BSLangue::Revision();
			W = FWorld();
			WithTuning = FWorld(true);
		}
		return Tuned() ? WithTuning : W;
	}

	/** Un joueur en partie avec ses objets. */
	struct FPlay
	{
		FBSRunProgression Run;
		FBSHeroStats Stats;
		FString Hero;
		FPlay(const FString& InHero, const TArray<FString>& ItemIds) : Run(World().Data), Hero(InHero)
		{
			Stats.LoadCatalog(World().Data.Stats);
			Run.Begin(1234u, TEXT("complete"));
			Run.SetMutators({});
			Run.AddPlayer(1, Hero);
			Run.AttachStats(1, &Stats);
			for (const FString& Id : ItemIds)
			{
				if (const FBSItemDef* D = World().Data.Items.Find(Id)) { Run.GiveItem(1, *D); }
			}
		}
		TArray<FBSRunHudStatRow> Rows() const
		{
			return World().Book(Hero).Rows(Stats, BSRunHudFill::Sources(Run.Player(1)->Picked, Run.Mutators(), World().Forms), Run.Player(1)->Specials.Count(TEXT("twin_boomerang")));
		}
	};

	inline const FBSRunHudStatRow* Row(const TArray<FBSRunHudStatRow>& Rows, const TCHAR* Key)
	{
		for (const FBSRunHudStatRow& R : Rows) { if (R.Key == FString(Key)) { return &R; } }
		return nullptr;
	}

	inline FBSOfferCard Card(const FBSItemDef& D, int32 Owned)
	{
		FBSOfferCard C;
		C.Id = D.Id;
		C.Name = BSLangue::Tr(D.Name); // comme FBSRunProgression
		C.Rarity = BSOfferMath::RarityFromId(D.Rarity);
		C.EffectLines.Add(BSLangue::ShowLines(D.Description));
		C.KitPiece = D.Kit;
		C.bHeroAugment = D.IsKitItem();
		C.Owned = Owned;
		for (const FBSItemStat& S : D.Stats) { C.Tokens.Add(S.Key); }
		return C;
	}

	/** Cartes choisies à la main, avec leurs valeurs avant et après. */
	inline FBSRunOfferView Offer(const FPlay& P, const TArray<FString>& Ids)
	{
		FBSRunOfferView V;
		const FBSRunHudStatBook Book = World().Book(P.Hero);
		for (const FString& Id : Ids)
		{
			const FBSItemDef* D = World().Data.Items.Find(Id);
			if (!D) { continue; }
			V.Cards.Add(Card(*D, P.Run.Player(1)->Inventory.Count(D->Id)));
			V.Extras.Add(BSRunHudFill::Extra(*P.Run.Player(1), *D, World().Art, Book, World().Data.Stats, World().Forms, &P.Stats));
			V.Lift.Add(V.Lift.Num() == 0 ? 1.f : 0.f);
		}
		V.Level = 7;
		V.BatchTotal = 2;
		V.Rerolls = 2;
		return V;
	}

	/** Trois équipiers : un sain, un blessé, un à terre. */
	inline TArray<FBSRunHudAlly> Team()
	{
		TArray<FBSRunHudAlly> Out;
		for (int32 I = 0; I < 3; ++I)
		{
			const FBSMenuHero& H = World().Menu.Heroes[I + 1];
			FBSRunHudAlly A;
			A.Slot = I + 2;
			A.Hero = H.Name;
			A.Art = H.Art;
			A.FaceUv = H.FaceUv;
			A.Ground = H.Ground;
			A.Color = H.Color;
			A.Level = 5 + I;
			A.Health = 0.8f - 0.3f * static_cast<float>(I);
			A.State = I == 2 ? EBSRunHudAlly::Down : EBSRunHudAlly::Up;
			A.Seconds = 8.f;
			A.Offers = I == 0 ? 1 : 0;
			Out.Add(A);
		}
		return Out;
	}
	inline FBSRunHudView HudView(const FPlay& P)
	{
		FBSRunHudView V;
		V.Level = 7;
		V.XpShare = 0.62f;
		V.Items = BSRunHudFill::Items(P.Run.Player(1)->Picked, World().Art);
		V.Resources = BSRunHudFill::Resources(P.Run.Player(1)->Wallet, World().Data.Wallet, {TEXT("gold"), TEXT("ferrite"), TEXT("bones")}, false);
		return V;
	}
	inline TArray<FBSRunHudSlot> Slots(const FString& Hero)
	{
		TArray<FBSRunHudSlot> Out;
		Out.AddDefaulted(3);
		const TCHAR* Keys[3] = {TEXT("Maj"), TEXT("Clic D"), TEXT("E")};
		for (int32 I = 0; I < 3; ++I)
		{
			Out[I].Key = Keys[I];
			Out[I].bShown = true;
			Out[I].Icon = World().Files.Hud.TextOr(I == 0 ? FString(TEXT("forged_hud.icons.dash")) : FString(TEXT("forged_hud.icons.")) + Hero + (I == 1 ? FString(TEXT(".skill")) : FString(TEXT(".ult"))), FString());
			Out[I].Icon = Out[I].Icon.Mid(FString(TEXT("res://assets/ui/")).Len(), 200);
		}
		Out[1].Ready = 0.4f;
		Out[1].Seconds = 2.3f;
		Out[2].bGauge = true;
		Out[2].Ready = 0.72f;
		return Out;
	}

#if defined(BS_CLOUD_TESTS)
	/** Réglages Unreal de hud.json, comme en jeu. */
	inline FBSFlatJson TunedHud()
	{
		FBSFlatJson Out;
		for (const auto& E : BSRunHudFixture::Hud) { if (E.Text) { Out.AddText(E.Key, E.Text); } else { Out.AddNumber(E.Key, E.Number); } }
		return Out;
	}
#endif

	inline const TArray<FString>& Build()
	{
		static const TArray<FString> B = {TEXT("lame_aiguisee"), TEXT("lame_aiguisee"), TEXT("puissance_rare"), TEXT("bottes_legeres"), TEXT("oeil_chasseur"), TEXT("frenesie"),
			TEXT("blade_count_epique"), TEXT("armure_rare"), TEXT("boomerang_jumeau"), TEXT("vitalite_legendaire"), TEXT("recharge_rare")};
		return B;
	}

	// Premier défaut d'un écran : image absente, texte non rempli ou hors de l'écran ; vide si tout va bien
	inline FString Fault(const FRecorder& C, const char* Name)
	{
		C.Save(Name);
		FString Out;
		if (C.MissingImages.Num() > 0) { Out = FString(TEXT("image absente : ")) + C.MissingImages[0]; }
		for (const FRecorder::FLine& L : C.Lines)
		{
			const bool bRaw = L.Text.Contains(TEXT("{")) || L.Text.Contains(TEXT("%s")) || L.Text.Contains(TEXT("%d"));
			if (Out.IsEmpty() && (bRaw || L.X < -1.f || L.X + L.W > C.Width() + 1.f)) { Out = FString(TEXT("texte : ")) + L.Text; }
		}
#if defined(BS_CLOUD_TESTS)
		if (!Out.IsEmpty()) { std::printf("  %s : %s\n", Name, *Out); }
#endif
		return Out;
	}
}

BS_TEST(FBSRunHudNumbersTest, "BestSlayer.Interface.FrenchNumbers")
{
	BS_TRUE("mult", BSRunHudFormat::Stat(TEXT("mult"), 1.2) == FString(TEXT("×1,20")));
	BS_TRUE("signe", BSRunHudFormat::Decimal(-1.5, 1) == FString(TEXT("−1,5")));
	BS_TRUE("nom", BSRunHudFormat::Named(TEXT("J{slot} à terre, {s} s"), {TEXT("slot"), TEXT("2"), TEXT("s"), TEXT("9")}) == FString(TEXT("J2 à terre, 9 s")));
	BS_NEAR("couleur", BSRunHudFill::Hex(TEXT("#ff8000")).R, 1.f, 0.001f);
	BS_PASS;
}

/** U10, U23 : chaque carte a son image, dans le dossier d'Unreal ; sans les réglages, celles du jeu Godot reviennent. */
BS_TEST(FBSRunHudCardArtTest, "BestSlayer.Interface.EveryCardHasItsOwnPicture")
{
	using namespace BSRunHudTestUtil;
#if defined(BS_CLOUD_TESTS)
	const FString Folder = TEXT("../../unreal/BestSlayer/Data/cards/");
	TArray<FString> Files;
	for (const char* const Name : BSRunHudFixture::CardFiles) { Files.Add(Folder + FString(Name)); }
	const FBSFlatJson Art = CardArt();
	const FBSFlatJson Loot = Json("loot_items.json");
	TArray<FString> Seen;
	const int32 Num = Loot.ArrayNum(TEXT("items"));
	BS_TRUE("des objets", Num > 60);
	for (int32 I = 0; I < Num; ++I)
	{
		const FString Id = Loot.TextOr(FBSFlatJson::Key(FBSFlatJson::Key(TEXT("items"), I), FString(TEXT("id"))), FString());
		FBSItemDef Def;
		Def.Id = Id;
		const FString Picture = BSRunHudArt::Emblem(Art, Def);
		BS_TRUE("image présente", Files.Contains(Picture));
		BS_FALSE("image à elle seule", Seen.Contains(Picture));
		Seen.Add(Picture);
	}
	for (const FString& Picture : BSRunHudArt::AllEmblems(Art)) { BS_TRUE("image lue d'avance présente", Files.Contains(Picture)); }

	// Uniques : une image par premier mot, l'accent compris
	FBSItemDef Unique;
	Unique.Rarity = TEXT("unique");
	Unique.Name = TEXT("Cœur de Vael");
	BS_TRUE("unique", BSRunHudArt::Emblem(Art, Unique) == Folder + FString(TEXT("emblem_unique_coeur.png")));
	Unique.Name = TEXT("Lamentation");
	BS_TRUE("mot inconnu", BSRunHudArt::Emblem(Art, Unique) == Folder + FString(TEXT("emblem_unique_sceau.png")));

	// Mutateurs : chacun la sienne, jusque dans la pause
	TArray<FString> Rules;
	for (const TCHAR* Id : {TEXT("gravite_lunaire"), TEXT("maree"), TEXT("t_derniere_chance")})
	{
		const FString Picture = BSCardArt::Mutator(Art, Id);
		BS_TRUE("mutateur présent", Files.Contains(Picture));
		BS_FALSE("mutateur à lui seul", Rules.Contains(Picture));
		Rules.Add(Picture);
	}

	// Sans les ajouts d'Unreal
	FBSFlatJson Godot;
	for (const auto& E : BSRunHudFixture::CardArt) { Godot.AddText(E.Key, E.Text); }
	FBSItemDef Fist;
	Fist.Id = TEXT("gant_surcharge");
	BS_TRUE("Godot", BSRunHudArt::Emblem(Godot, Fist) == FString(TEXT("cards/emblem_item_gant_surcharge.png")));
	BS_TRUE("Godot sans image de mutateur", BSCardArt::Mutator(Godot, TEXT("maree")).IsEmpty());
#endif
	BS_PASS;
}

BS_TEST(FBSRunHudRulesMovedTest, "BestSlayer.Interface.RulesMoved")
{
	using namespace BSRunHudTestUtil;
	TArray<FString> Seen;
	const FBSMutatorCatalog& All = World().Data.Mutators;
	BS_FALSE("rien au départ", BSRunHudFill::RulesMoved(FBSMutatorSet(), Seen));
	BS_TRUE("la liste arrive après le héros", BSRunHudFill::RulesMoved(FBSMutatorSet(All, {TEXT("cadence_folle")}), Seen));
	BS_FALSE("la même liste ne relance rien", BSRunHudFill::RulesMoved(FBSMutatorSet(All, {TEXT("cadence_folle")}), Seen));
	BS_TRUE("autre mutateur, même nombre", BSRunHudFill::RulesMoved(FBSMutatorSet(All, {TEXT("sang_chaud")}), Seen));
	BS_TRUE("partie finie", BSRunHudFill::RulesMoved(FBSMutatorSet(), Seen));
	BS_EQ("liste vidée", Seen.Num(), 0);
	BS_PASS;
}

BS_TEST(FBSRunHudFillTest, "BestSlayer.Interface.ItemsAndResources")
{
	using namespace BSRunHudTestUtil;
	BS_EQ("données", World().Errors.Num(), 0);
	FPlay P(TEXT("fantassin"), Build());
	const TArray<FBSRunHudItem> Items = BSRunHudFill::Items(P.Run.Player(1)->Picked, World().Art);
	BS_EQ("dix objets différents", Items.Num(), 10);
	BS_TRUE("le plus rare d'abord", Items[0].Id == FString(TEXT("vitalite_legendaire")));
	int32 Twice = 0;
	for (const FBSRunHudItem& I : Items)
	{
		BS_FALSE("emblème", I.Emblem.IsEmpty());
		if (I.Count == 2) { ++Twice; }
	}
	BS_EQ("un seul doublon", Twice, 1);

	const FBSWallet W;
	const TArray<FString> Always = {TEXT("gold")};
	BS_EQ("or montré même vide", BSRunHudFill::Resources(W, World().Data.Wallet, Always, false).Num(), 1);
	BS_EQ("tout sur la fiche", BSRunHudFill::Resources(W, World().Data.Wallet, Always, true).Num(), World().Data.Wallet.Resources.Num());
	BS_PASS;
}

BS_TEST(FBSRunHudStatsTest, "BestSlayer.Interface.StatsSaySources")
{
	using namespace BSRunHudTestUtil;
	FPlay P(TEXT("fantassin"), Build());
	const TArray<FBSRunHudStatRow> Rows = P.Rows();
	const FBSRunHudStatRow* Dmg = Row(Rows, TEXT("damage_mult"));
	BS_TRUE("ligne de dégâts", Dmg != nullptr);
	BS_TRUE("modifiée", Dmg->bChanged && Dmg->bBetter);
	BS_TRUE("deux sources au moins", Dmg->Parts.Num() >= 2);
	for (const FBSRunHudStatPart& Part : Dmg->Parts) { BS_FALSE("source nommée", Part.Name.Contains(TEXT("item:"))); }
	const FBSRunHudStatRow* Cd = Row(Rows, TEXT("skill_cooldown_mult"));
	BS_TRUE("recharge plus courte = mieux", Cd != nullptr && Cd->bChanged && Cd->bBetter);
	// Une lame de base, une Lame de renfort (stat) et un Boomerang Jumeau (effet spécial) : trois lames, deux sources
	const FBSRunHudStatRow* Blades = Row(Rows, TEXT("blade_count_add"));
	BS_TRUE("lames lancées", Blades != nullptr && Blades->Value == FString(TEXT("3")));
	BS_EQ("les deux augments cités", Blades->Parts.Num(), 2);
	const FBSRunOfferView Twin = Offer(P, {TEXT("boomerang_jumeau")});
	BS_EQ("le Jumeau dit son gain", Twin.Extras[0].Previews.Num(), 1);
	BS_TRUE("de trois à quatre", Twin.Extras[0].Previews[0].Before == FString(TEXT("3")) && Twin.Extras[0].Previews[0].After == FString(TEXT("4")));
	BS_PASS;
}

BS_TEST(FBSRunHudHeroBaseTest, "BestSlayer.Interface.SheetShowsHeroHealth")
{
	using namespace BSRunHudTestUtil;
	for (const FString& Hero : BSMenuCatalog::HeroIds())
	{
		FPlay P(Hero, {});
		const float Expected = World().Files.Heroes[World().HeroIndex(Hero)].NumberOr(TEXT("stats.max_health"), 100.f);
		const FBSHeroStats Seated = World().Book(Hero).Seated(P.Stats);
		BS_NEAR("PV du héros", Seated.Get(TEXT("max_health")), Expected, 0.01f);
		for (const FBSRunHudStatRow& R : P.Rows())
		{
			BS_FALSE("libellé", R.Label.IsEmpty() || R.Label.StartsWith(TEXT("sheet.")));
			BS_FALSE("rien de changé", R.bChanged);
		}
	}
	BS_PASS;
}

BS_TEST(FBSRunHudPreviewTest, "BestSlayer.Interface.CardBeforeAfter")
{
	using namespace BSRunHudTestUtil;
	FPlay P(TEXT("fantassin"), {TEXT("lame_aiguisee")});
	const FBSRunOfferView V = Offer(P, {TEXT("puissance_rare"), TEXT("recharge_rare"), TEXT("frenesie")});
	BS_EQ("trois cartes", V.Cards.Num(), 3);
	BS_EQ("une valeur", V.Extras[0].Previews.Num(), 1);
	BS_FALSE("change", V.Extras[0].Previews[0].Before == V.Extras[0].Previews[0].After);
	BS_TRUE("mieux", V.Extras[0].Previews[0].bBetter);
	BS_EQ("deux recharges", V.Extras[1].Previews.Num(), 2);
	BS_TRUE("transformation annoncée", V.Extras[0].Progress.Contains(TEXT("2/3")));
	// L'aperçu ne touche pas au héros
	const FBSRunOfferView Again = Offer(P, {TEXT("puissance_rare")});
	BS_TRUE("stable", Again.Extras[0].Previews[0].Before == V.Extras[0].Previews[0].Before);
	// La carte ne donne qu'un chiffre par gain : le vrai ; un effet sans ligne au tableau garde tout son texte
	const auto Says = [&P](const TCHAR* Id, const TCHAR* Words)
	{
		FRecorder C;
		BSRunOfferBoard::Paint(C, Offer(P, {Id}));
		for (const FRecorder::FLine& L : C.Lines) { if (L.Text.Contains(Words)) { return true; } }
		return false;
	};
	BS_FALSE("bonus annoncé en double", Says(TEXT("canalisation_commun"), TEXT("+30")));
	BS_TRUE("effet spécial gardé", Says(TEXT("recharge_legendaire"), TEXT("foudroie")));
	BS_TRUE("effet sans valeur gardé", Says(TEXT("vitalite_legendaire"), TEXT("onde")));
	BS_PASS;
}

BS_TEST(FBSRunHudLookTest, "BestSlayer.Interface.CardSaysWhatChanges")
{
	// Une carte qui achève ou rapproche une transformation dit en une phrase ce qui changera à l'écran
	using namespace BSRunHudTestUtil;
	const FTunedScope Tuning;
	int32 All = 0, Cut = 0;
	for (const FString& Hero : BSMenuCatalog::HeroIds())
	{
		FPlay P(Hero, {TEXT("puissance_commun"), TEXT("puissance_rare"), TEXT("canalisation_commun"), TEXT("canalisation_rare")});
		for (const FBSItemDef& Item : World().Data.Items.ItemsForHero(Hero))
		{
			const FBSRunOfferView V = Offer(P, {*Item.Id});
			if (V.Extras[0].Look.IsEmpty()) { continue; }
			FRecorder C;
			BSRunOfferBoard::Paint(C, V);
			++All;
			// D'un seul tenant, en gros corps, et jamais sur l'image (198 de haut en haut de la carte)
			const float Foot = BSRunOfferBoard::CardRect(C.Width(), 0, 1, 0.f).Y + 198.f;
			bool bSays = false, bClear = false;
			for (const FRecorder::FLine& L : C.Lines) { if (L.Text == V.Extras[0].Look) { bSays = L.Px >= 20.f; bClear = L.Y > Foot + 110.f; } }
			BS_TRUE("la carte dit ce qui changera à l'écran, lisible", bSays);
			BS_TRUE("sous le nom, pas sur l'image", bClear);
			// Un effet trop long pour la carte l'était déjà sans la phrase
			FBSRunOfferView Mute = V;
			Mute.Extras[0].Look = FString();
			FRecorder Bare;
			BSRunOfferBoard::Paint(Bare, Mute);
			const auto Short = [](const FRecorder& On) { for (const FRecorder::FLine& L : On.Lines) { if (L.Text.Contains(TEXT("voir dessous"))) { return true; } } return false; };
			Cut += Short(C) && !Short(Bare) ? 1 : 0;
		}
	}
	BS_TRUE("des cartes mènent à une transformation", All > 40);
	BS_EQ("la phrase ne chasse aucun effet de la carte", Cut, 0);
	// Les cas serrés, aux trois formats : rien ne déborde, avec la phrase dans le cadre de la jauge
	for (const float Width : {1440.f, 1920.f, 2520.f})
	{
		FPlay Dawn(TEXT("fantassin"), {TEXT("puissance_commun"), TEXT("canalisation_commun"), TEXT("canalisation_rare")});
		FBSRunOfferView V = Offer(Dawn, {TEXT("canalisation_super_rare"), TEXT("recall_rust_marks_epique"), TEXT("puissance_rare")});
		FRecorder C(Width);
		BSRunOfferBoard::Paint(C, V);
		BS_TRUE("offre lisible", Fault(C, Width < 1500.f ? "offre_builds_apres_4_3" : (Width > 2000.f ? "offre_builds_apres_21_9" : "offre_builds_apres")).IsEmpty());
		for (FBSRunOfferExtra& E : V.Extras) { E.Look = FString(); }
		FRecorder Old(Width);
		BSRunOfferBoard::Paint(Old, V);
		BS_TRUE("offre d'avant lisible", Fault(Old, Width < 1500.f ? "offre_builds_avant_4_3" : (Width > 2000.f ? "offre_builds_avant_21_9" : "offre_builds_avant")).IsEmpty());
	}
	BS_PASS;
}

BS_TEST(FBSRunHudTurningTest, "BestSlayer.Interface.OfferChangesPlay")
{
	// Dès le niveau 9, chaque offre a une carte à effet ; avant, rien ne change ; la même graine redonne les mêmes cartes
	using namespace BSRunHudTestUtil;
	const FTunedScope Tuning;
	const int32 From = World().Data.Offers.TurningFromLevel;
	BS_EQ("réglé au niveau 9", From, 9);
	int32 Before = 0;
	for (int32 Seed = 1; Seed <= 400; ++Seed)
	{
		for (const FString& Hero : BSMenuCatalog::HeroIds())
		{
			const TArray<FBSItemDef> Items = World().Data.Items.ItemsForHero(Hero);
			const auto Roll = [&](bool bTurning)
			{
				FBSRngStreams Streams;
				Streams.BeginMatch(static_cast<uint64>(Seed));
				FBSOfferRequest Ask;
				Ask.HeroId = Hero;
				Ask.bTurning = bTurning;
				Ask.Inventory.Add(TEXT("puissance_rare"));
				Ask.LockedItems = World().Data.Items.Find(TEXT("frenesie")) ? TArray<FString>{TEXT("frenesie")} : TArray<FString>();
				return BSLootOffer::RollChoices(World().Data.Items, World().Data.Offers, Streams, Ask, FBSUniqueMaker());
			};
			const TArray<FBSItemDef> Free = Roll(false), Kept = Roll(true), Again = Roll(true);
			const auto Turns = [](const TArray<FBSItemDef>& Cards) { for (const FBSItemDef& C : Cards) { if (BSLootOffer::ChangesPlay(C)) { return true; } } return false; };
			Before += Turns(Free) ? 0 : 1;
			BS_TRUE("une carte change la façon de jouer", Turns(Kept));
			BS_EQ("toujours trois cartes", Kept.Num(), 3);
			int32 Same = 0;
			for (int32 I = 0; I < 3; ++I)
			{
				BS_TRUE("même graine, mêmes cartes", Kept[I].Id == Again[I].Id);
				BS_FALSE("une carte non ouverte ne sort jamais", Kept[I].Id == FString(TEXT("frenesie")));
				Same += Kept[I].Id == Free[I].Id ? 1 : 0;
			}
			BS_TRUE("une seule carte cède sa place, et seulement s'il le faut", Same == (Turns(Free) ? 3 : 2));
			BS_FALSE("deux cartes identiques", Kept[0].Id == Kept[1].Id || Kept[1].Id == Kept[2].Id || Kept[0].Id == Kept[2].Id);
		}
	}
	BS_TRUE("sans la règle, des offres n'avaient que des pourcentages", Before > 0);
#ifdef BS_CLOUD_TESTS
	if (std::getenv("BS_FORMES")) { std::printf("offres sans carte à effet avant la règle : %d sur 1600\n", Before); }
#endif
	BS_PASS;
}

BS_TEST(FBSRunHudBoardTest, "BestSlayer.Interface.HudAnimates")
{
	using namespace BSRunHudTestUtil;
	FPlay P(TEXT("fantassin"), Build());
	FBSRunHudBoard B;
	B.Configure(FBSRunHudTuning(), World().Menu.Texts);
	FBSRunHudView V = HudView(P);
	B.Update(V, 0.016f);
	BS_EQ("départ sans rattrapage", B.ShownLevel(), 7);
	V.Level = 8;
	V.XpShare = 0.1f;
	B.Update(V, 0.016f);
	BS_EQ("la barre finit d'abord le niveau", B.ShownLevel(), 7);
	for (int32 I = 0; I < 180; ++I) { B.Update(V, 0.016f); }
	BS_EQ("niveau rattrapé", B.ShownLevel(), 8);
	BS_NEAR("part d'XP", B.ShownXp(), 0.1f, 0.02f);
	for (int32 I = 0; I < 5; ++I) { B.PushItem(V.Items[I]); }
	BS_TRUE("trois objets au plus", B.FeedCount() <= 3);
	for (int32 I = 0; I < 300; ++I) { B.Update(V, 0.016f); }
	BS_EQ("fil vidé", B.FeedCount(), 0);
	// La rangée d'objets : là au calme, effacée en combat, de retour à chaque gain
	BS_NEAR("au calme", B.ItemsShown(), 1.f, 0.001f);
	V.bFight = true;
	for (int32 I = 0; I < 300; ++I) { B.Update(V, 0.016f); }
	BS_NEAR("en combat", B.ItemsShown(), 0.f, 0.001f);
	V.Items[0].Count += 1;
	for (int32 I = 0; I < 30; ++I) { B.Update(V, 0.016f); }
	BS_NEAR("après un gain", B.ItemsShown(), 1.f, 0.001f);
	BS_PASS;
}

#ifdef BS_CLOUD_TESTS
BS_TEST(FBSRunHudLangueTest, "BestSlayer.Interface.HudWithoutLookups")
{
	using namespace BSRunHudTestUtil;
	if (BSCloud::Muted()) { return; } // rejeu en anglais : la langue y est déjà tenue
	const BSLangueProbe::FTongue English(EBSLangue::En);
	FPlay P(TEXT("fantassin"), Build());
	FBSRunHudBoard B;
	B.Configure(FBSRunHudTuning(), World().Menu.Texts);
	const FBSRunHudView V = HudView(P);
	FBSRunHudVitals Life;
	Life.Current = Life.Max = 180;
	const TArray<FBSRunHudSlot> Kit = Slots(TEXT("fantassin"));
	B.Update(V, 0.016f);
	B.PushItem(V.Items[0]);
	const auto Frame = [&]()
	{
		FRecorder C;
		B.Paint(C, 1.f, 1.f);
		BSRunHudGauges::PaintVitals(C, FBSRunHudGaugeLayout(), Life, 1.f, 1.f);
		BSRunHudGauges::PaintSlots(C, FBSRunHudGaugeLayout(), Kit, FBSRunHudCrescents(), 1.f, 1.f);
		C.Lines.Reset(); // déjà jugé par ScreensDrawClean
	};
	Frame();
	const int32 Seen = BSLangue::State().Lookups;
	for (int32 I = 0; I < 30; ++I) { B.Update(V, 0.016f); Frame(); }
	BS_EQ("HUD anglais redessiné sans une recherche", BSLangue::State().Lookups, Seen);
	BS_PASS;
}
#endif

BS_TEST(FBSRunHudReadableTest, "BestSlayer.Interface.HealthNumberReadable")
{
	// Contraste WCAG du chiffre sur sa plaque à 82 %, au pire devant un décor blanc : la barre n'est jamais dessous (U01)
	const auto Linear = [](float C) { return C <= 0.03928f ? C / 12.92f : FMath::Pow((C + 0.055f) / 1.055f, 2.4f); };
	const auto Luma = [&Linear](const FBSMenuColor& C) { return 0.2126f * Linear(C.R) + 0.7152f * Linear(C.G) + 0.0722f * Linear(C.B); };
	const FBSMenuColor N = BSRunHudGauges::NumberInk;
	const FBSMenuColor P = BSRunHudGauges::NumberPlate;
	constexpr float Veil = 0.72f;
	const FBSMenuColor Under{P.R * Veil + (1.f - Veil), P.G * Veil + (1.f - Veil), P.B * Veil + (1.f - Veil), 1.f};
	BS_TRUE("4,5 pour 1 même devant du blanc", (Luma(N) + 0.05f) / (Luma(Under) + 0.05f) >= 4.5f);
	for (const float Share : {1.f, 0.59f, 0.3f, 0.2f})
	{
		BSRunHudTestUtil::FRecorder C;
		FBSRunHudVitals V;
		V.Share = V.Trail = Share;
		V.Current = FMath::RoundToInt(180.f * Share);
		V.Max = 180;
		V.Fill = FBSMenuColor::Hex(0xE8DFC6u);
		const FBSRunHudGaugeLayout L;
		BSRunHudGauges::PaintVitals(C, L, V, 1.f, 1.f);
		for (const BSRunHudTestUtil::FRecorder::FLine& Line : C.Lines) { BS_TRUE("au-dessus de la lame", Line.Y < L.BladeY - 6.f); }
	}
	BS_PASS;
}

BS_TEST(FBSRunHudCrescentTest, "BestSlayer.Interface.CrescentLine")
{
	FBSRunHudCrescents V;
	BS_TRUE("autre héros : rien", BSRunHudGauges::CrescentLine(V).IsEmpty());
	V.Total = 3;
	V.Ready = 2;
	V.Next = 1;
	BS_TRUE("à lancer", BSRunHudGauges::CrescentLine(V) == FString(TEXT("Croissants à lancer 2 / 3")));
	V.Next = 2;
	BS_TRUE("finisher", BSRunHudGauges::CrescentLine(V).Contains(TEXT("Finisher prêt")));
	V.Next = -1;
	BS_TRUE("retour", BSRunHudGauges::CrescentLine(V).Contains(TEXT("en retour")));
	BS_PASS;
}

BS_TEST(FBSRunHudCleanTest, "BestSlayer.Interface.CleanItemText")
{
	BS_TRUE("moins typographique, % insécable", BSRunHudFormat::Clean(FString(TEXT("-22 % de recharge, porte-à-faux"))) == FString(TEXT("−22\u00A0% de recharge, porte-à-faux")));
	FBSOfferQueue Queue;
	Queue.Enqueue(EBSOfferKind::Level, 2);
	Queue.Enqueue(EBSOfferKind::Level, 3);
	Queue.OpenNext();
	Queue.Skip();
	BS_FALSE("offre sans carte abandonnée", Queue.IsOpen());
	BS_EQ("la suivante attend toujours", Queue.PendingCount(), 1);
	BS_PASS;
}

BS_TEST(FBSRunOfferReserveTest, "BestSlayer.Interface.OffersWaitForTheKey")
{
	// Suite d'une partie (décision D-06) : combat, chute d'un premier boss, puis de nouveau combat
	FBSRunOfferReserve Reserve;
	Reserve.bPlayer = true;
	bool bBossFall = false;
	BS_TRUE("un niveau gagné en plein combat attend", Reserve.Holds(bBossFall, false));
	BS_TRUE("une récompense aussi", Reserve.Holds(bBossFall, true));
	bBossFall = true;
	BS_FALSE("la touche ne coupe pas la chute du boss", Reserve.OpensOnDemand(bBossFall));
	bBossFall = false;
	BS_FALSE("la fin de la chute n'ouvre pas la réserve du joueur", Reserve.OpensAfterFall());
	BS_TRUE("après le premier boss, un niveau attend encore", Reserve.Holds(bBossFall, false));
	BS_TRUE("la touche ouvre", Reserve.OpensOnDemand(bBossFall));
	Reserve.bPlayer = false;
	BS_FALSE("réglage coupé : le niveau s'ouvre tout de suite", Reserve.Holds(false, false));
	BS_TRUE("sauf pendant la chute d'un boss", Reserve.Holds(true, false));
	BS_FALSE("la récompense du boss, elle, s'ouvre", Reserve.Holds(true, true));
	BS_TRUE("et la partie rend ce qu'elle retenait", Reserve.OpensAfterFall());
	BS_PASS;
}

BS_TEST(FBSRunFirstOffersTest, "BestSlayer.Interface.FirstCardsOpenAlone")
{
	using EBeat = FBSRunFirstOffers::EBeat;
	const auto Until = [](FBSRunFirstOffers& F, float S, int32 Waiting, bool bShown, bool bCalm)
	{
		EBeat Out = EBeat::None;
		for (int32 I = 0; I < FMath::RoundToInt(S * 60.f) && Out == EBeat::None; ++I) { Out = F.Tick(1.f / 60.f, Waiting, bShown, bCalm); }
		return Out;
	};
	FBSRunFirstOffers Off;
	BS_TRUE("sans réglage, rien ne change", Until(Off, 10.f, 3, false, true) == EBeat::None);
	FBSRunFirstOffers F;
	F.Openings = 2;
	BS_TRUE("jamais en pleine vague", Until(F, 30.f, 1, false, false) == EBeat::None);
	BS_TRUE("pas à la seconde où la vague finit", Until(F, 1.f, 1, false, true) == EBeat::None);
	BS_TRUE("au calme, le premier choix s'ouvre", Until(F, 0.5f, 1, false, true) == EBeat::Open);
	BS_TRUE("l'écran ouvert, rien d'autre", Until(F, 5.f, 0, true, true) == EBeat::None);
	BS_TRUE("un seul choix : pas encore d'explication", Until(F, 5.f, 0, false, true) == EBeat::None);
	BS_TRUE("deuxième pause, deuxième choix", Until(F, 2.f, 1, false, true) == EBeat::Open);
	Until(F, 5.f, 0, true, true);
	BS_TRUE("l'explication attend aussi le calme", Until(F, 5.f, 0, false, false) == EBeat::None);
	BS_TRUE("puis la réserve est expliquée", Until(F, 2.f, 1, false, true) == EBeat::Explain);
	BS_TRUE("une seule fois, et plus rien ne s'ouvre seul", F.IsOver() && Until(F, 10.f, 4, false, true) == EBeat::None);
	FBSRunFirstOffers Quick;
	Quick.Openings = 2;
	Until(Quick, 0.1f, 2, false, false);
	Until(Quick, 1.f, 0, true, false); // il a trouvé la touche tout seul, avec deux choix d'un coup
	BS_TRUE("la touche trouvée compte autant", Until(Quick, 2.f, 1, false, true) == EBeat::Explain);
	BS_PASS;
}

BS_TEST(FBSRunHudSignalsTest, "BestSlayer.Interface.TeamSignals")
{
	using namespace BSRunHudTestUtil;
	FBSRunHudSignalTuning T;
	T.Load(World().Files.Hud);
	BS_NEAR("durée lue dans hud.json", T.LifetimeS, World().Files.Hud.NumberOr(TEXT("team_signal.lifetime_s"), 0.f), 0.001f);
	BS_NEAR("plein au départ", T.AlphaAt(0.f), 1.f, 0.001f);
	BS_NEAR("éteint à la fin", T.AlphaAt(T.LifetimeS), 0.f, 0.001f);
	FBSRunHudSignalEye Eye;
	Eye.TanHalf = 1.f;
	FBSRunHudSignalMark M;
	M.Slot = 2;
	M.DistM = 7.4f;
	M.Name = FString(TEXT("Léa"));
	BS_TRUE("nom choisi, comme dans le salon", BSRunHudSignals::Caption(M, T).StartsWith(FString(TEXT("Léa"))));
	M.Name = FString();
	BS_TRUE("tout près : le joueur seul", BSRunHudSignals::Caption(M, T) == FString(TEXT("J2")));
	M.DistM = 14.2f;
	BS_TRUE("plus loin : la distance", BSRunHudSignals::Caption(M, T) == FString(TEXT("J2 · 14 m")));

	M.bMine = true;
	BS_TRUE("le mien", BSRunHudSignals::Caption(M, T) == FString(TEXT("Toi · 14 m")));
	M.bMine = false;

	Eye.bBossBar = false;
	Eye.bBanner = false;
	// Devant, à droite de l'axe : même projection que les barres des ennemis
	M.Anchor = FVector(1000.0, 500.0, 0.0);
	M.Feet = FVector(1000.0, 500.0, -300.0);
	TArray<FBSRunHudSignalSpot> S = BSRunHudSignals::Place({M}, T, Eye, 1920.f);
	BS_TRUE("à l'écran", S.Num() == 1 && !S[0].bOff && S[0].bFeet);
	BS_NEAR("X projeté", S[0].At.X, 1440.f, 0.5f);
	BS_NEAR("Y projeté", S[0].At.Y, 540.f, 0.5f);
	BS_NEAR("pied dessous", S[0].Feet.Y, 828.f, 0.5f);
	// Éteint : plus rien
	M.AgeS = T.LifetimeS;
	BS_TRUE("signal fini retiré", BSRunHudSignals::Place({M}, T, Eye, 1920.f).Num() == 0);
	M.AgeS = 1.f;
	// À gauche, hors de l'image : pastille à gauche, chevron vers la gauche
	M.Anchor = FVector(100.0, -2000.0, 0.0);
	M.Feet = M.Anchor - FVector(0.0, 0.0, 300.0);
	S = BSRunHudSignals::Place({M}, T, Eye, 1920.f);
	BS_TRUE("pastille à gauche", S[0].bOff && S[0].At.X < 400.f && S[0].Way.X < -0.9f);
	// Derrière : coin bas, au-dessus des compétences ; pile derrière, à droite
	M.Anchor = FVector(-1500.0, 0.0, 0.0);
	M.Feet = M.Anchor - FVector(0.0, 0.0, 300.0);
	S = BSRunHudSignals::Place({M}, T, Eye, 1920.f);
	BS_TRUE("derrière : coin bas droit", S[0].bOff && S[0].At.X > 1500.f && S[0].At.Y > 600.f && S[0].At.Y < 800.f && S[0].Way.Y > 0.9f);
	// Le tangage ne compte pas : caméra penchée vers le bas, cible au sol loin devant et trop haute pour l'image
	Eye.PitchDeg = -60.f;
	M.Anchor = FVector(500.0, 0.0, 1500.0);
	M.Feet = M.Anchor - FVector(0.0, 0.0, 300.0);
	S = BSRunHudSignals::Place({M}, T, Eye, 1920.f);
	BS_TRUE("devant reste en haut", S[0].bOff && S[0].Way.Y < -0.9f && S[0].At.Y < 400.f);
	Eye.PitchDeg = 0.f;
	// Quatre joueurs sur la même cible, puis quatre derrière : aucune marque sur une autre
	for (const bool bAway : {false, true})
	{
		TArray<FBSRunHudSignalMark> Four;
		for (int32 I = 0; I < 4; ++I)
		{
			M.Slot = I + 1;
			M.Kind = EBSRunHudSignal::Object;
			M.Anchor = bAway ? FVector(-1500.0, 200.0, 0.0) : FVector(1000.0, 0.0, -100.0);
			M.Feet = M.Anchor - FVector(0.0, 0.0, 300.0);
			Four.Add(M);
		}
		S = BSRunHudSignals::Place(Four, T, Eye, 1920.f);
		bool bClear = S.Num() == 4;
		for (int32 I = 0; I < S.Num(); ++I)
		{
			bClear = bClear && S[I].At.Y > 60.f && S[I].At.Y < 1020.f;
			for (int32 J = 0; J < I; ++J) { bClear = bClear && (FMath::Abs(S[I].At.Y - S[J].At.Y) > T.GlyphPx * 1.5f * 2.5f || FMath::Abs(S[I].At.X - S[J].At.X) > 100.f); }
		}
		BS_TRUE("marques et pastilles jamais l'une sur l'autre", bClear);
	}

	M.Kind = EBSRunHudSignal::Enemy;
	// Boss tout près : tête hors de l'image, corps visible
	M.Anchor = FVector(400.0, 0.0, 400.0);
	M.Feet = FVector(400.0, 0.0, -100.0);
	S = BSRunHudSignals::Place({M}, T, Eye, 1920.f);
	BS_TRUE("sans barre de boss : marque au bord, pas de pastille", !S[0].bOff && S[0].bFeet && S[0].At.Y > 0.f && S[0].At.Y < 80.f);
	// Barre de boss, annonce et viseur : quatre signaux sur le boss, rien ne se recouvre
	for (const float W : {1440.f, 1920.f, 2520.f})
	{
		for (int32 Case = 0; Case < 6; ++Case)
		{
			FBSRunHudSignalEye Busy = Eye;
			Busy.bBossBar = Case % 3 != 0;
			Busy.bBanner = Case % 3 != 1;
			TArray<FBSRunHudSignalMark> Four;
			for (int32 I = 0; I < 4; ++I)
			{
				FBSRunHudSignalMark X = M;
				X.Slot = I + 1;
				X.Id = I + 1;
				X.Kind = Case < 3 ? EBSRunHudSignal::Enemy : EBSRunHudSignal::Object; // un ennemi partage sa marque ; les objets s'empilent
				X.DistM = 14.f;
				X.Anchor = Case < 3 ? FVector(700.0, 0.0, 340.0) : FVector(1400.0, 0.0, 60.0); // tête sous la barre ; puis tout près du viseur
				X.Feet = X.Anchor - FVector(0.0, 0.0, Case < 3 ? 600.0 : 260.0);
				Four.Add(X);
			}
			const TArray<FBSRunHudSignalSpot> Spots = BSRunHudSignals::Place(Four, T, Busy, W);
			if (Case < 3) { BS_TRUE("une marque pour quatre joueurs", Spots[0].Lead < 0 && Spots[0].Mates == 3 && Spots[3].Lead == 0); }
			for (int32 I = 0; I < Spots.Num(); ++I)
			{
				if (Spots[I].Lead >= 0) { continue; }
				const FBSMenuRect R = BSRunHudSignals::Footprint(Spots[I], Four[I], T, W);
				bool bFree = R.X >= 0.f && R.Right() <= W && R.Y >= 0.f && R.Bottom() <= 1080.f;
				const auto Meets = [&R](const FBSMenuRect& O) { return R.X < O.Right() && O.X < R.Right() && R.Y < O.Bottom() && O.Y < R.Bottom(); };
				for (const FBSMenuRect& Zone : BSRunHudSignals::KeptClear(Busy, W)) { bFree = bFree && !Meets(Zone); }
				for (int32 J = 0; J < I; ++J) { bFree = bFree && !Meets(BSRunHudSignals::Footprint(Spots[J], Four[J], T, W)); }
				const FBSMenuRect Frame{Spots[I].Feet.X - 300.f, Spots[I].FrameTop, 600.f, 100.f};
				for (int32 Z = 1; Z < BSRunHudSignals::KeptClear(Busy, W).Num(); ++Z) { bFree = bFree && Frame.Y >= BSRunHudSignals::KeptClear(Busy, W)[Z].Bottom(); }
				BS_TRUE("ni sur la barre, ni sur l'annonce, ni sur le viseur, ni l'une sur l'autre", bFree);
			}
			if (Case != 2) { continue; }
			// Aperçu : barre, annonce et viseur au gabarit du HUD de combat
			FRecorder C(W);
			const float Mid = W * 0.5f;
			FBSBossBarModel Chief;
			Chief.Start({0.66f, 0.33f}, 1.f);
			Chief.SetStagger(62.f, 100.f);
			for (int32 I = 0; I < 200; ++I) { Chief.Update(600.f, 1000.f, 0.016f); }
			FBSRunHudBoss::From(BS_TR("Le Contremaître"), FBSHudTuning()).Paint(C, Chief, 1.f, 1.f, 1.f);
			FBSRunHudNewsQueue Queue;
			FBSRunHudNews News;
			News.Kind = EBSAnnounce::Phase;
			News.Title = TEXT("PHASE II");
			News.Sub = BS_TR("Le Contremaître");
			Queue.Say(News);
			Queue.Update(false, 0.f);
			Queue.Update(false, 0.7f);
			FBSMenuRect Plate;
			BSRunHudAnnounce::Paint(C, Queue, FBSRunHudBoss().Bottom(1.f) + 12.f, true, 1.f, false, &Plate);
			const FBSMenuRect Life = FBSRunHudBoss().Bar(W, 1.f);
			for (int32 I = 0; I < Spots.Num(); ++I)
			{
				if (Spots[I].Lead >= 0) { continue; }
				const FBSMenuRect R = BSRunHudSignals::Footprint(Spots[I], Four[I], T, W);
				for (const FBSMenuRect& O : {Life, Plate}) { BS_FALSE("ni sur la vraie barre, ni sur la vraie annonce", R.X < O.Right() && O.X < R.Right() && R.Y < O.Bottom() && O.Y < R.Bottom()); }
			}
			C.Box({Mid - 2.f, 538.f, 4.f, 4.f}, BSMenuTint::Ink);
			BSRunHudSignals::PaintSpots(C, Spots, Four, T, World().Menu.PlayerColors, Busy, 1.f, false);
			C.Save(W < 1500.f ? "hud_signaux_boss_4_3" : (W > 2000.f ? "hud_signaux_boss_21_9" : "hud_signaux_boss"));
		}
	}
	// Deux cibles se croisent pendant qu'une annonce passe : les marques glissent, sans jamais sauter
	{
		FBSRunHudSignalGlide Glide;
		TArray<FBSRunHudSignalSpot> Was;
		float Worst = 0.f;
		int32 Flips = 0;
		int32 Moved = 0;
		for (int32 Frame = 0; Frame < 240; ++Frame)
		{
			const double Across = -420.0 + 3.5 * static_cast<double>(Frame);
			TArray<FBSRunHudSignalMark> Two;
			for (int32 I = 0; I < 2; ++I)
			{
				FBSRunHudSignalMark X = M;
				X.Slot = I + 1;
				X.Id = 10 + I;
				X.DistM = 14.f;
				X.Anchor = FVector(1200.0, I == 0 ? Across : -Across, 330.0 + 10.0 * static_cast<double>(I));
				X.Feet = X.Anchor - FVector(0.0, 0.0, 300.0);
				Two.Add(X);
			}
			FBSRunHudSignalEye Busy = Eye;
			Busy.bBossBar = true;
			Busy.bBanner = Frame > 90 && Frame < 160;
			Glide.Update(Two, T, Busy, 1920.f, 1.f / 60.f);
			const TArray<FBSRunHudSignalSpot>& Now = Glide.GetSpots();
			for (int32 I = 0; I < Now.Num() && I < Was.Num(); ++I)
			{
				const float Dx = (Now[I].At.X - Now[I].Free.X) - (Was[I].At.X - Was[I].Free.X);
				const float Dy = (Now[I].At.Y - Now[I].Free.Y) - (Was[I].At.Y - Was[I].Free.Y);
				const float Step = FMath::Sqrt(Dx * Dx + Dy * Dy);
				Worst = FMath::Max(Worst, Step);
				Moved += Step > 1.f ? 1 : 0;
				Flips += Now[I].Side != Was[I].Side ? 1 : 0;
			}
			Was = Now;
		}
		BS_TRUE("jamais plus de 15 px par image", Worst <= 15.01f);
		BS_TRUE("les marques s'écartent bien", Moved > 5);
		BS_TRUE("le côté se garde", Flips <= 6);
	}
	// Une cible sort de l'image : sa marque rejoint la pastille en glissant
	{
		FBSRunHudSignalGlide Glide;
		FBSRunHudSignalMark X = M;
		X.Id = 5;
		X.Anchor = FVector(1000.0, 950.0, 0.0);
		X.Feet = X.Anchor - FVector(0.0, 0.0, 300.0);
		Glide.Update({X}, T, Eye, 1920.f, 1.f / 60.f);
		const float From = Glide.GetSpots()[0].At.X;
		X.Anchor.Y = 1100.0;
		X.Feet.Y = 1100.0;
		Glide.Update({X}, T, Eye, 1920.f, 1.f / 60.f);
		const float Next = Glide.GetSpots()[0].At.X;
		for (int32 I = 0; I < 30; ++I) { Glide.Update({X}, T, Eye, 1920.f, 1.f / 60.f); }
		const float Last = Glide.GetSpots()[0].At.X;
		BS_TRUE("part de l'ancienne place", Glide.GetSpots()[0].bOff && FMath::Abs(Next - From) < FMath::Abs(Last - From) * 0.5f);
		BS_NEAR("arrive à la nouvelle", Last, BSRunHudSignals::Place({X}, T, Eye, 1920.f)[0].At.X, 1.f);
	}
	M.Feet = FVector(1000.0, 500.0, -300.0);
	// Tout en haut de l'image : la pile descend au lieu de sortir
	{
		TArray<FBSRunHudSignalMark> Top;
		M.Anchor = FVector(1000.0, 0.0, 520.0);
		for (int32 I = 0; I < 4; ++I) { Top.Add(M); }
		bool bInside = true;
		for (const FBSRunHudSignalSpot& X : BSRunHudSignals::Place(Top, T, Eye, 1920.f)) { bInside = bInside && X.At.Y > 0.f; }
		BS_TRUE("pile dans l'image", bInside);
	}

	// Huit signaux derrière le héros : tous dans l'image, au-dessus des compétences, sans recouvrement
	{
		TArray<FBSRunHudSignalMark> Crowd;
		M.Anchor = FVector(-1500.0, 200.0, 0.0);
		M.Feet = M.Anchor - FVector(0.0, 0.0, 300.0);
		for (int32 I = 0; I < 8; ++I) { Crowd.Add(M); }
		const TArray<FBSRunHudSignalSpot> Spots = BSRunHudSignals::Place(Crowd, T, Eye, 1440.f);
		bool bFine = Spots.Num() == 8;
		for (int32 I = 0; I < Spots.Num(); ++I)
		{
			bFine = bFine && Spots[I].At.Y > 100.f && Spots[I].At.Y < 800.f && Spots[I].At.X > 60.f && Spots[I].At.X < 1380.f;
			for (int32 J = 0; J < I; ++J) { bFine = bFine && (FMath::Abs(Spots[I].At.X - Spots[J].At.X) > 70.f || FMath::Abs(Spots[I].At.Y - Spots[J].At.Y) > 70.f); }
		}
		BS_TRUE("foule de signaux rangée", bFine);
	}

	// Image : les trois genres, deux joueurs sur la même cible, deux pastilles
	const TArray<FBSMenuColor>& Colors = World().Menu.PlayerColors;
	for (const float W : {1440.f, 1920.f, 2520.f})
	{
		TArray<FBSRunHudSignalMark> All;
		const auto Add = [&All](int32 Player, EBSRunHudSignal Kind, const FVector& Top, float Down, float Dist)
		{
			FBSRunHudSignalMark X;
			X.Slot = Player;
			X.Kind = Kind;
			X.AgeS = 1.f;
			X.DistM = Dist;
			X.Anchor = Top;
			X.Feet = Top - FVector(0.0, 0.0, static_cast<double>(Down));
			All.Add(X);
		};
		Add(1, EBSRunHudSignal::Enemy, FVector(1200.0, -300.0, 60.0), 300.f, 14.f);
		Add(2, EBSRunHudSignal::Object, FVector(1500.0, 500.0, -20.0), 220.f, 17.f);
		Add(3, EBSRunHudSignal::Rally, FVector(1700.0, 60.0, 0.0), 240.f, 19.f);
		Add(4, EBSRunHudSignal::Enemy, FVector(1200.0, -300.0, 60.0), 300.f, 14.f);
		Add(1, EBSRunHudSignal::Rally, FVector(-900.0, 700.0, 0.0), 240.f, 12.f);
		Add(2, EBSRunHudSignal::Object, FVector(100.0, -1800.0, 0.0), 220.f, 18.f);
		Add(4, EBSRunHudSignal::Enemy, FVector(100.0, 1800.0, 0.0), 220.f, 18.f);
		FRecorder C(W);
		BSRunHudSignals::Paint(C, All, T, Colors, Eye, 1.f, false);
		C.Save(W < 1500.f ? "hud_signaux_4_3" : (W > 2000.f ? "hud_signaux_21_9" : "hud_signaux"));
		for (const FRecorder::FLine& L : C.Lines)
		{
			BS_TRUE("légende dans l'image et lisible", L.X >= 0.f && L.X + L.W <= W && L.Px >= 18.f);
		}
		BS_TRUE("chacun signé", C.HasText(TEXT("J1")) && C.HasText(TEXT("J2")) && C.HasText(TEXT("J3")) && C.HasText(TEXT("J4")));
	}
	BS_PASS;
}

BS_TEST(FBSRunHudScreensTest, "BestSlayer.Interface.ScreensDrawClean")
{
	using namespace BSRunHudTestUtil;
	FPlay P(TEXT("fantassin"), Build());
	for (const float W : {1920.f, 1440.f, 2520.f})
	{
		const bool bMain = W > 1900.f && W < 2000.f;
		FBSRunHudBoard B;
		B.Configure(FBSRunHudTuning(), World().Menu.Texts);
		FBSRunHudView V = HudView(P);
		V.Offers = 2;
		V.BossOffers = 1;
		V.Rerolls = 2;
		V.OfferKey = TEXT("C");
		V.Allies = Team();
		FBSRunHudFoe F;
		for (int32 I = 0; I < 4; ++I)
		{
			F.Key = static_cast<uint32>(I + 1);
			F.X = W * (0.3f + 0.13f * static_cast<float>(I));
			F.Y = 380.f + 30.f * static_cast<float>(I);
			F.Health = 0.9f - 0.2f * static_cast<float>(I);
			F.Near = 1.f - 0.15f * static_cast<float>(I);
			F.bElite = I == 1;
			F.Title = F.bElite ? BSLangue::Upper(BS_TR("Rapide") + TEXT(" · ") + BS_TR("Blindé")) : FString();
			F.Tint = FBSMenuColor::Hex(0x6FB8FFu);
			V.Foes.Add(F);
		}
		V.bFight = bMain; // image principale : en plein combat, sans la rangée d'objets
		B.Update(V, 0.016f);
		for (int32 I = 0; I < 300; ++I) { B.Update(V, 0.016f); }
		for (FBSRunHudFoe& X : V.Foes) { X.Health -= 0.12f; }
		for (int32 I = 0; I < 8; ++I) { B.Update(V, 0.016f); }
		B.PushItem(V.Items[0]);
		B.PushItem(V.Items[3]);
		B.PushOverflow(12);
		for (int32 I = 0; I < 40; ++I) { B.Update(V, 0.016f); }
		FRecorder C(W);
		B.PaintFoes(C, 1.f);
		B.Paint(C, 1.f, 1.f);
		FBSRunHudVitals Life;
		Life.Share = 0.53f;
		Life.Trail = 0.66f;
		Life.Current = 96;
		Life.Max = 180;
		Life.Fill = FBSMenuColor::Hex(0xE8DFC6u);
		Life.Lives = 3;
		Life.LivesLeft = 2;
		BSRunHudGauges::PaintVitals(C, FBSRunHudGaugeLayout(), Life, 1.f, 1.f);
		BSRunHudGauges::PaintSlots(C, FBSRunHudGaugeLayout(), Slots(TEXT("fantassin")), FBSRunHudCrescents(), 1.f, 1.f);
		BS_TRUE("écran propre", Fault(C, bMain ? "hub_partie_hud" : (W < 1900.f ? "hub_partie_hud_4_3" : "hub_partie_hud_21_9")).IsEmpty());

		FBSRunOfferView O = Offer(P, {TEXT("tranchant_de_retour"), TEXT("recharge_legendaire"), TEXT("canalisation_commun")});
		FRecorder C2(W);
		BSRunOfferBoard::Paint(C2, O);
		BS_TRUE("écran propre", Fault(C2, bMain ? "hub_partie_cartes" : (W < 1900.f ? "hub_partie_cartes_4_3" : "hub_partie_cartes_21_9")).IsEmpty());

		const FBSMenuHero& H = World().Menu.Heroes[0];
		FBSRunHudSheetView S;
		S.HeroName = H.Name;
		S.Role = H.Role;
		S.Art = H.Art;
		S.Cut = H.Cut;
		S.FaceUv = H.FaceUv;
		S.Ground = H.Ground;
		S.Color = H.Color;
		S.Level = 7;
		S.Xp = 31;
		S.XpNeeded = 50;
		S.Health = 96.f;
		S.MaxHealth = 180.f;
		S.Items = V.Items;
		S.Resources = BSRunHudFill::Resources(P.Run.Player(1)->Wallet, World().Data.Wallet, {}, true);
		S.Stats = P.Rows();
		S.Seed = TEXT("K7QF-92MD");
		S.Rerolls = 2;
		S.Key = TEXT("Tab");
		for (int32 I = 0; I < 3 && I < World().Data.Mutators.Mutators.Num(); ++I)
		{
			const FBSMutatorDef& M = World().Data.Mutators.Mutators[I];
			FBSRunHudMutator Line{BSLangue::Tr(M.Label), BSLangue::Tr(M.Description)};
			Line.Emblem = BSCardArt::Mutator(World().Art, M.Id);
			S.Mutators.Add(Line);
		}
		{
			// Une transformation posée sur le héros apparaît sur la fiche ; aucune avant cela
			BS_EQ("aucune transformation", BSRunHudFill::Gained(P.Stats, World().Data.Stats, World().Forms).Num(), 0);
			const FBSTransformationDef& Form = World().Forms.Families[0];
			FBSItemDef Worn;
			Worn.Id = Form.Id;
			Worn.Stats = Form.Stats;
			FBSHeroStats Changed = P.Stats;
			BSStatTools::ApplyItem(Changed, World().Data.Stats, Worn, Form.Source());
			S.Forms = BSRunHudFill::Gained(Changed, World().Data.Stats, World().Forms);
			BS_EQ("transformation gagnée", S.Forms.Num(), 1);
		}
		FRecorder C3(W);
		BSRunHudSheet::Paint(C3, S, 1.f, false);
		BS_TRUE("écran propre", Fault(C3, bMain ? "hub_partie_fiche" : (W < 1900.f ? "hub_partie_fiche_4_3" : "hub_partie_fiche_21_9")).IsEmpty());
		// Bourse pleine de six ressources : chaque usage reste écrit, comme dans Godot
		for (FBSRunHudResource& R : S.Resources) { R.Count = FMath::Max(R.Count, 7); }
		S.Resources[0].Count = 9999;
		TArray<FBSRunHudMutator> Two;
		Two.Add(S.Mutators[0]);
		Two.Add(S.Mutators[1]);
		S.Mutators = Two;
		// Cas le plus chargé : une ligne de défense de plus (Brèche) et une seconde transformation
		{
			FBSRunHudStatRow More;
			for (const FBSRunHudStatRow& R : S.Stats) { if (R.Group == EBSRunHudStatGroup::Defense && R.bChanged) { More = R; } }
			More.Label = BS_SAMPLE("Armure par la garde", "Guard armor");
			S.Stats.Add(More);
			const FBSRunHudMutator Second{BS_TR("Bourreau"), S.Forms[0].Effect, S.Forms[0].Color};
			S.Forms.Add(Second);
		}
		BS_EQ("six ressources", S.Resources.Num(), 6);
		FRecorder Full(W);
		BSRunHudSheet::Paint(Full, S, 1.f, false);
		BS_TRUE("fiche pleine propre", Fault(Full, bMain ? "hub_partie_fiche_pleine" : (W < 1900.f ? "hub_partie_fiche_pleine_4_3" : "hub_partie_fiche_pleine_21_9")).IsEmpty());
		// Bourse pleine : l'usage de l'or se tait en premier, celui des ressources rares reste
		for (const TCHAR* Word : {TEXT("Mutations"), TEXT("Transformations"), TEXT("Mutateurs"), TEXT("Ton héros en six chiffres")})
		{
			bool bSeen = false;
			for (const FRecorder::FLine& L : Full.Lines) { bSeen = bSeen || L.Text.Contains(Word) || L.Text.Contains(BSMenuFormat::Upper(Word)); }
			BS_TRUE("usage et notes tous écrits", bSeen);
		}
		BS_TRUE("les deux mutateurs", Full.HasText(Two[0].Name) && Full.HasText(Two[1].Name) && Full.HasText(S.Forms[0].Name) && Full.HasText(S.Forms[1].Name));
	}
	// La rangée d'objets et le repère des offres s'arrêtent avant les capacités, à toute largeur et toute taille de HUD
	for (const float W : {1440.f, 1920.f, 2520.f})
	{
		for (const float Zoom : {0.75f, 1.f, 1.25f})
		{
			FBSRunHudBoard B;
			B.Configure(FBSRunHudTuning(), World().Menu.Texts);
			FBSRunHudView V = HudView(P);
			V.Offers = 3;
			V.BossOffers = 2;
			V.Rerolls = 12;
			V.OfferKey = TEXT("Souris 4");
			for (int32 I = 0; I < 90; ++I) { B.Update(V, 1.f / 60.f); }
			FRecorder Row(W);
			B.Paint(Row, 1.f, Zoom);
			FRecorder Kit(W);
			BSRunHudGauges::PaintSlots(Kit, FBSRunHudGaugeLayout(), Slots(TEXT("fantassin")), FBSRunHudCrescents(), 1.f, Zoom);
			BS_TRUE("objets et cases dessinés", Row.Pictures.Num() > 0 && Kit.Pictures.Num() > 0);
			float Edge = W;
			for (const FBSMenuRect& R : Kit.Pictures) { Edge = FMath::Min(Edge, R.X); }
			float Reach = 0.f;
			for (const FBSMenuRect& R : Row.Pictures) { Reach = FMath::Max(Reach, R.Right()); }
			for (const FRecorder::FLine& L : Row.Lines)
			{
				Reach = FMath::Max(Reach, L.X + L.W);
				// Un signe gravé sur une touche peut descendre à 18 px ; une phrase, jamais sous 20
				BS_TRUE("texte d'au moins 20 px, même à 75 %", L.Px >= (L.Text.Len() > 2 ? 20.f : 18.f) - 0.01f);
			}
			for (const FRecorder::FLine& L : Kit.Lines) { BS_TRUE("cases et touches : 18 px au moins", L.Px >= 17.9f); }
			BS_TRUE("aucun recouvrement", Reach + 8.f < Edge);
			if (W < 1500.f && Zoom > 1.f)
			{
				BSRunHudGauges::PaintSlots(Row, FBSRunHudGaugeLayout(), Slots(TEXT("fantassin")), FBSRunHudCrescents(), 1.f, Zoom);
				BS_TRUE("écran propre", Fault(Row, "hub_partie_4_3_125").IsEmpty());
			}
		}
	}
	// La pause écrit les mêmes stats que la fiche, avec transformations et mutateurs
	{
		FBSMenuRun Now;
		const TArray<FBSRunHudStatRow> Rows = P.Rows();
		BSRunHudFill::Pause(Now, Rows, {FBSRunHudMutator{TEXT("Horloger"), TEXT("Recharges plus rapides.")}}, {FBSRunHudMutator{TEXT("Gravité lunaire"), TEXT("Sauts plus longs.")}});
		BS_EQ("trois stats", Now.Headline.Num(), 3);
		for (const FBSMenuStat& S : Now.Headline)
		{
			bool bSame = false;
			for (const FBSRunHudStatRow& R : Rows) { bSame = bSame || (R.Label == S.Label && R.Value == S.Value); }
			BS_TRUE("même libellé et même valeur", bSame);
		}
		BS_TRUE("transformation et mutateur", Now.Forms.Num() == 1 && Now.Mutators.Num() == 1);
		// Brûlée à la forge sans changer de niveau ni de nombre de cartes : la pause le dit, avec les mots de la fiche
		FBSItemDef Card;
		Card.Id = TEXT("carte_a");
		Card.Name = TEXT("Carte A");
		Card.Rarity = TEXT("rare");
		Card.Description = TEXT("Un bonus.");
		FBSItemDef Other = Card;
		Other.Id = TEXT("carte_b");
		const FBSFlatJson NoArt;
		Now.Picked = BSRunHudFill::Cards({Card, Other, Card}, NoArt);
		BS_TRUE("deux cases, la première en double", Now.Picked.Num() == 2 && Now.Picked[0].Count == 2);
		FBSForgeSnapshot Smith;
		Smith.Burned = {TEXT("carte_a"), TEXT("carte_b")};
		BSRunHudFill::MarkPause(Now, Smith);
		BS_TRUE("dit ce qui a brûlé", Now.Picked[0].Told() == FString(TEXT("1 sur 2 brûlée. Un bonus.")) && !Now.Picked[0].IsAsh() && Now.Picked[1].IsAsh());
		BS_TRUE("une fusion au même nombre de cartes se voit", BSRunHudFill::SignOf({Card, Card}) != BSRunHudFill::SignOf({Card, Other}));
	}
	// Rappel de lame : la case s'allume, sans barre de temps, et s'éteint avec lui
	{
		TArray<FBSRunHudSlot> Kit = Slots(TEXT("fantassin"));
		FRecorder Off;
		BSRunHudGauges::PaintSlots(Off, FBSRunHudGaugeLayout(), Kit, FBSRunHudCrescents(), 1.f, 1.f);
		BS_FALSE("éteint", Off.HasText(TEXT("Rappeler la lame")));
		Kit[1].Again = BS_TR("Rappeler la lame");
		Kit[1].AgainShare = -1.f;
		FRecorder On;
		BSRunHudGauges::PaintSlots(On, FBSRunHudGaugeLayout(), Kit, FBSRunHudCrescents(), 1.f, 1.f);
		BS_TRUE("mot lisible", On.HasText(TEXT("Rappeler la lame")) && !On.HasText(TEXT("0,0")));
		BS_TRUE("écran propre", Fault(On, "hub_partie_rappel").IsEmpty());
	}
	// Second appui de compétence, vie basse, croissants de Sévère ; HUD aux deux bornes de taille
	for (const float Zoom : {0.75f, 1.f, 1.25f})
	{
		FRecorder C;
		FBSRunHudVitals Low;
		Low.Share = 0.2f;
		Low.Trail = 0.34f;
		Low.Current = 36;
		Low.Max = 180;
		Low.bLow = true;
		Low.Fill = FBSMenuColor::Hex(0xE0331Fu);
		BSRunHudGauges::PaintVitals(C, FBSRunHudGaugeLayout(), Low, 1.f, Zoom);
		const bool bSevere = Zoom > 1.f;
		TArray<FBSRunHudSlot> Kit = Slots(bSevere ? TEXT("severe") : TEXT("breche"));
		FBSRunHudCrescents Moons;
		if (bSevere)
		{
			Moons.Total = 2;
			Moons.Next = 2;
		}
		else
		{
			Kit[1].Again = BS_TR("Lancer les remparts");
			Kit[1].AgainS = 0.94f;
			Kit[1].AgainShare = 0.7f;
		}
		Kit[2].Ready = 1.f;
		BSRunHudGauges::PaintSlots(C, FBSRunHudGaugeLayout(), Kit, Moons, 1.f, Zoom);
		BS_TRUE("écran propre", Fault(C, bSevere ? "hub_partie_jauges_125" : (Zoom < 1.f ? "hub_partie_jauges_75" : "hub_partie_jauges")).IsEmpty());
	}
	// Variantes : récompense de boss avec un Unique à la manette, plus de relance ; ouverture ; début de partie
	FBSRunOfferView U = Offer(P, {TEXT("recharge_legendaire"), TEXT("puissance_epique"), TEXT("blade_count_epique")});
	U.Cards[0].Rarity = EBSRarity::Unique;
	U.bBoss = true;
	U.bPad = true;
	U.Rerolls = 0;
	U.RerollDeniedAge = 0.2f;
	FRecorder C4;
	BSRunOfferBoard::Paint(C4, U);
	BS_TRUE("écran propre", Fault(C4, "hub_partie_cartes_boss").IsEmpty());
	U.SinceCards = 0.16f;
	U.SinceOpen = 0.2f;
	U.bUnlocked = false;
	U.LockShare = 0.4f;
	FRecorder C5;
	BSRunOfferBoard::Paint(C5, U);
	BS_TRUE("écran propre", Fault(C5, "hub_partie_cartes_entree").IsEmpty());
	BS_PASS;
}


BS_TEST(FBSRunHudFaceDownTest, "BestSlayer.Interface.FaceDownCards")
{
	using namespace BSRunHudTestUtil;
	// Épreuve « Face cachée » : une carte visible, marquée « Nouveau » ; des deux autres, la rareté et rien d'autre
	const FPlay P(TEXT("fantassin"), {TEXT("lame_aiguisee")});
	const TArray<FString> Ids = {TEXT("vitalite_epique"), TEXT("recharge_legendaire"), TEXT("puissance_epique")};
	FBSRunOfferView V = Offer(P, Ids);
	BS_EQ("trois cartes", V.Cards.Num(), 3);
	V.Extras[0].bNew = true;
	for (int32 I = 1; I < 3; ++I) { V.Extras[I].bFaceDown = true; }
	FRecorder C;
	BSRunOfferBoard::Paint(C, V);
	BS_TRUE("écran propre", Fault(C, "hub_partie_cartes_cachees").IsEmpty());
	BS_TRUE("la première se lit et porte sa marque", C.HasText(V.Cards[0].Name) && C.HasText(TEXT("Nouveau")));
	for (int32 I = 1; I < 3; ++I)
	{
		BS_FALSE("le nom reste caché", C.HasText(V.Cards[I].Name));
		for (const FString& Line : V.Cards[I].EffectLines) { BS_FALSE("l'effet aussi", C.HasText(Line)); }
	}
	BS_TRUE("on dit pourquoi", C.HasText(TEXT("Tu la verras en la prenant.")));

	// Prise, elle reste lisible 1,2 s au moins et rend la main en 1,5 s au plus ; un appui passe
	BS_TRUE("à lire : la carte cachée prise, pas les autres", BSRunOfferBoard::IsReveal(V.Extras, 1, false) && !BSRunOfferBoard::IsReveal(V.Extras, 0, false) && !BSRunOfferBoard::IsReveal(V.Extras, 1, true));
	int32 Full = 0;
	int32 Frames = 0;
	for (float Age = 0.f; Age < BSRunOfferBoard::ExitLength(true); Age += 1.f / 60.f)
	{
		++Frames;
		V.Exit = BSRunOfferBoard::ExitShare(Age, true);
		V.Chosen = 1;
		V.bReveal = true;
		FRecorder Frame;
		BSRunOfferBoard::Paint(Frame, V);
		Full += V.Exit <= 0.5501f && Frame.HasText(V.Cards[1].Name) ? 1 : 0;
		if (Frames == 40) { BS_TRUE("écran propre", Fault(Frame, "hub_partie_cartes_revelee").IsEmpty()); }
	}
	BS_TRUE("pleine et nommée 1,2 s au moins", Full >= 72);
	BS_TRUE("rien ne traîne au-delà de 1,5 s", Frames <= 91 && BSRunOfferBoard::ExitShare(BSRunOfferBoard::RevealS, true) >= 0.999f);
	BS_NEAR("un appui trop tôt, celui du choix, ne passe rien", BSRunOfferBoard::SkipReveal(0.1f, true), 0.1f, 0.f);
	BS_TRUE("un appui ensuite la fait partir en moins de 0,2 s", BSRunOfferBoard::RevealS - BSRunOfferBoard::SkipReveal(0.4f, true) < 0.2f && BSRunOfferBoard::ExitShare(BSRunOfferBoard::SkipReveal(0.4f, true), true) < 0.56f);
	BS_TRUE("une carte visible part comme avant", BSRunOfferBoard::ExitLength(false) == BSRunOfferBoard::ExitS && BSRunOfferBoard::SkipReveal(0.1f, false) == 0.1f);
	V.bReveal = false;

	// Prise, elle se montre ; celle d'un boss ne se cache jamais
	V.Exit = 0.3f;
	V.Chosen = 1;
	FRecorder Taken;
	BSRunOfferBoard::Paint(Taken, V);
	BS_TRUE("révélée à la prise", Taken.HasText(V.Cards[1].Name) && !Taken.HasText(V.Cards[2].Name));
	V.Exit = -1.f;
	V.Chosen = -1;
	V.bBoss = true;
	FRecorder Boss;
	BSRunOfferBoard::Paint(Boss, V);
	BS_TRUE("récompense de boss visible", Boss.HasText(V.Cards[1].Name) && Boss.HasText(V.Cards[2].Name));
	BS_PASS;
}

BS_TEST(FBSRunHudKeysTest, "BestSlayer.Interface.FirstMatchKeys")
{
	using namespace BSRunHudTestUtil;
	FPlay P(TEXT("fantassin"), {});
	bool bRemapped = false;
	const auto KeysOf = [&bRemapped](const TArray<FString>& Actions)
	{
		TArray<FString> Out;
		if (Actions.Contains(TEXT("move_forward"))) { Out.Add(TEXT("ZQSD")); }
		else if (Actions.Contains(TEXT("dash"))) { Out.Add(bRemapped ? TEXT("Ctrl") : TEXT("Maj")); }
		else { Out.Add(Actions.Contains(TEXT("jump")) ? TEXT("Espace") : (Actions.Contains(TEXT("attack")) ? TEXT("Clic G") : (Actions.Contains(TEXT("ultimate")) ? TEXT("E") : (Actions.Contains(TEXT("interact")) ? TEXT("F") : TEXT("Clic D"))))); }
		return Out;
	};
	const FBSFlatJson Lessons = Json("tutorial.json");
	for (const float W : {1440.f, 1920.f, 2520.f})
	{
		bRemapped = false;
		FBSRunHudBoard B;
		B.Configure(FBSRunHudTuning(), World().Menu.Texts);
		FBSRunHudView V = HudView(P);
		V.Keys = BSRunHudFill::KeyRows(Lessons, World().Menu.Texts, KeysOf);
		BS_EQ("sept gestes", V.Keys.Num(), 7);
		// Unreal en ajoute un, le verrouillage de cible (reglages/tutorial.json) : le panneau doit le loger aussi
		FBSRunHudKeyRow Lock;
		Lock.Label = BS_TR("Fixer une cible");
		Lock.Keys.Add(TEXT("A"));
		V.Keys.Add(Lock);
		B.Update(V, 0.1f);
		FRecorder Never(W);
		B.Paint(Never, 1.f, 1.f);
		BS_FALSE("quatrième partie : rien", Never.HasText(TEXT("Se déplacer")));
		B.ShowKeys(25.f, 0.6f, 96.f);
		B.Update(V, 1.f);
		FRecorder C(W);
		B.Paint(C, 1.f, 1.f);
		BS_TRUE("premières parties : montrée", C.HasText(TEXT("Se déplacer")) && C.HasText(TEXT("Maj")));
		BS_TRUE("aide lisible", Fault(C, W < 1500.f ? "hub_partie_aide_4_3" : (W > 2000.f ? "hub_partie_aide_21_9" : "hub_partie_aide")).IsEmpty());
		bRemapped = true;
		V.Keys = BSRunHudFill::KeyRows(Lessons, World().Menu.Texts, KeysOf);
		for (int32 I = 0; I < 20; ++I) { B.Update(V, 0.f); }
		FRecorder Now(W);
		B.Paint(Now, 1.f, 1.f);
		BS_TRUE("suit le réglage, et la pause ne la fait pas passer", Now.HasText(TEXT("Ctrl")) && !Now.HasText(TEXT("Maj")));
		for (int32 I = 0; I < 26; ++I) { B.Update(V, 1.f); }
		BS_NEAR("partie au bout de 25 s", B.KeysShown(), 0.f, 0.001f);
	}
	BS_PASS;
}

#if defined(BS_CLOUD_TESTS)
/** Cartes croisées et fiche forgée, avec les réglages d'Unreal : ce que le joueur lit au moment de choisir. */
BS_TEST(FBSRunHudBlendsTest, "BestSlayer.Interface.CrossedCardsReadBothFamilies")
{
	using namespace BSRunHudTestUtil;
	Tuned() = true;
	{
		FPlay P(TEXT("fantassin"), {TEXT("puissance_rare"), TEXT("frenesie"), TEXT("frenesie"), TEXT("armure_rare"), TEXT("lame_aiguisee")});
		const TArray<TArray<FString>> Hands = {{TEXT("cadence_de_guerre"), TEXT("poing_de_plomb"), TEXT("brise_sceau")},
			{TEXT("coeur_battant"), TEXT("grele_d_acier"), TEXT("surchauffe")}, {TEXT("coeur_reacteur_maudit"), TEXT("oeil_chasseur"), TEXT("aimant_rouille")}};
		for (int32 I = 0; I < Hands.Num(); ++I)
		{
			const FBSRunOfferView O = Offer(P, Hands[I]);
			BS_EQ("trois cartes", O.Cards.Num(), 3);
			FRecorder C(1920.f);
			BSRunOfferBoard::Paint(C, O);
			BS_TRUE("cartes lisibles", Fault(C, I == 0 ? "eco_offre_croisee" : (I == 1 ? "eco_offre_croisee_2" : "eco_offre_forte")).IsEmpty());
			if (I == 1)
			{
				// Une seule Cadence de moins : aucune transformation au bout, la carte compte les deux
				FPlay Q(TEXT("fantassin"), {TEXT("puissance_rare"), TEXT("frenesie")});
				BS_TRUE("les deux comptes", Offer(Q, {TEXT("cadence_de_guerre")}).Extras[0].Progress == FString(TEXT("Puissance 2/3  +  Cadence 2/3")));
			}
			if (I == 0)
			{
				BS_TRUE("la carte achève Cadence, elle le dit d'abord", O.Extras[0].bCompletes);
				BS_TRUE("les deux familles écrites", C.HasText(TEXT("PUISSANCE  +  ARMURE")));
			}
		}
		// La fiche dit ce que la forge a changé, à la suite des transformations
		const FBSMenuHero& H = World().Menu.Heroes[0];
		FBSRunHudSheetView S;
		S.HeroName = H.Name;
		S.Role = H.Role;
		S.Art = H.Art;
		S.Cut = H.Cut;
		S.FaceUv = H.FaceUv;
		S.Ground = H.Ground;
		S.Color = H.Color;
		// Une vraie forge sur ce vrai build : chaque nombre de la fiche vient de la partie
		TArray<FString> Bad;
		FBSForgeConfig Smithy;
		Smithy.Load(TunedJson("reglages/forge.json"), Bad);
		FBSItemStatMap Map;
		Map.Load(World().Data.Stats, Bad);
		FBSWallet Purse(World().Data.Wallet);
		for (const TCHAR* Id : {TEXT("gold"), TEXT("ferrite"), TEXT("bones"), TEXT("ash"), TEXT("rift_dust")}) { Purse.SetAmount(Id, 900); }
		FBSWeaponForge Forge(Smithy, Map, Purse);
		Forge.SetCatalog(&World().Data.Items);
		FBSHeroInventory Bag;
		Bag.Configure(Map, World().Forms, TEXT("fantassin"));
		for (const FBSItemDef& Def : P.Run.Player(1)->Picked) { Bag.Add(Def, P.Stats, true); }
		FBSForgeAccess Open;
		Open.bForgeInMatch = Open.bBetweenWaves = Open.bHeroAlive = true;
		for (const FBSForgeTrack& Track : Smithy.FindHero(TEXT("fantassin"))->Tracks) { Forge.Buy(Track.Action(), Open, TEXT("fantassin"), P.Stats); Forge.Buy(Track.Action(), Open, TEXT("fantassin"), P.Stats); }
		BS_TRUE("mutation", Forge.Buy(TEXT("contre_pied"), Open, TEXT("fantassin"), P.Stats) == EBSForgeRefusal::None);
		BS_TRUE("brûlé", Forge.Burn(TEXT("lame_aiguisee"), Open, Bag, P.Stats) == EBSForgeRefusal::None);
		const float Whole = World().Book(TEXT("fantassin")).Seated(P.Stats).Get(TEXT("max_health"));
		BS_TRUE("dette", Forge.Buy(TEXT("debt"), Open, TEXT("fantassin"), P.Stats) == EBSForgeRefusal::None);
		BS_NEAR("la dette ampute les PV max", World().Book(TEXT("fantassin")).Seated(P.Stats).Get(TEXT("max_health")), 0.88 * Whole, 0.6);
		while (P.Run.Player(1)->Level < 11) { P.Run.AddXp(1, 20); }
		S.Level = P.Run.Player(1)->Level;
		S.Xp = P.Run.Player(1)->Xp;
		S.XpNeeded = P.Run.XpNeeded(1);
		S.MaxHealth = World().Book(TEXT("fantassin")).Seated(P.Stats).Get(TEXT("max_health"));
		S.Health = static_cast<float>(FMath::RoundToInt(S.MaxHealth * 0.8f));
		FBSRunHudView Seen;
		Seen.Items = BSRunHudFill::Items(P.Run.Player(1)->Picked, World().Art);
		BSRunHudFill::MarkForge(Seen, Forge.Snapshot());
		S.Items = Seen.Items;
		for (const FBSResourceAmount& Held : {FBSResourceAmount{TEXT("gold"), 184}, FBSResourceAmount{TEXT("ferrite"), 3}, FBSResourceAmount{TEXT("bones"), 1}, FBSResourceAmount{TEXT("ash"), 2}, FBSResourceAmount{TEXT("rift_dust"), 1}}) { Purse.SetAmount(Held.Id, Held.Amount); }
		S.Resources = BSRunHudFill::Resources(Purse, World().Data.Wallet, {}, true);
		S.Stats = P.Rows();
		S.Rerolls = 3;
		S.Key = TEXT("Tab");
		S.Forms = BSRunHudFill::Gained(P.Stats, World().Data.Stats, World().Forms);
		BSRunHudFill::AddForge(S.Forms, Forge.Notes());
		FRecorder Page(1920.f);
		BSRunHudSheet::Paint(Page, S, 1.f, false);
		BS_TRUE("mutation, braise et dette sur la fiche", Page.HasText(TEXT("Contre-pied")) && Page.HasText(TEXT("Braise vive")) && Page.HasText(TEXT("Dette de la Faille")));
		BS_TRUE("fiche lisible", Fault(Page, "eco_fiche").IsEmpty());
		BS_NEAR("les PV de la fiche : dix niveaux gagnés, dette comprise", S.MaxHealth, 1.3 * 0.88 * Whole, 0.6);
		BS_TRUE("la carte brûlée le dit", Page.HasText(TEXT("Brûlée")));
		BS_TRUE("il reste une dette", Page.HasText(TEXT("1 restante")));
		BS_TRUE("la cendre et la poussière disent leur vrai usage", Page.HasText(TEXT("Brasier")) && Page.HasText(TEXT("un coup mortel")) && !Page.HasText(TEXT("Fusion d'objets")) && !Page.HasText(TEXT("Événements et pactes")));
		// La même partie en pause : la carte brûlée, la mutation, la braise et la dette, chacune avec son prix ; rien ne s'y achète
		{
			for (const float W : {1440.f, 1920.f, 2520.f})
			{
				for (const bool bLong : {false, true})
				{
					FBSMenuRun Now;
					Now.Hero = TEXT("fantassin");
					Now.Level = S.Level;
					Now.Wave = 11;
					Now.FinalWave = 20;
					Now.Time = 640.f;
					Now.Health = S.Health;
					Now.MaxHealth = S.MaxHealth;
					Now.Picked = BSRunHudFill::Cards(P.Run.Player(1)->Picked, World().Art);
					for (FBSMenuPicked& One : Now.Picked) { One.Name = BSLangue::Tr(One.Name); One.Description = BSLangue::ShowLines(One.Description); } // comme UBSMenuSubsystem
					if (!bLong)
					{
						// La carte brûlée seule : tout tient en clair
						TArray<FBSMenuPicked> Few;
						for (const FBSMenuPicked& One : Now.Picked) { if (One.Id == FString(TEXT("lame_aiguisee"))) { Few.Add(One); } }
						Now.Picked = Few;
					}
					else
					{
						for (int32 I = 0; I < 16; ++I) { FBSMenuPicked More = Now.Picked[0]; More.Id = FString(TEXT("double_")) + FString::FromInt(I); Now.Picked.Add(More); }
					}
					BSRunHudFill::Pause(Now, S.Stats, S.Forms, {});
					BSRunHudFill::MarkPause(Now, Forge.Snapshot());
					if (!bLong) { Now.Forms.Reset(); }
					BS_TRUE("forge à part", Now.Forge.Num() == Forge.Notes().Num() && Now.Forge.Num() == 3);
					BS_TRUE("la mutation et la dette ont un prix, la braise non", !Now.Forge[0].Toll.IsEmpty() && Now.Forge[1].Toll.IsEmpty() && !Now.Forge[2].Toll.IsEmpty());
					FBSMenuPause Pause(World().Menu, Now);
					Pause.Resize(W);
					for (int32 I = 0; I < 40; ++I) { Pause.Tick(1.f / 40.f); }
					const FString Name = FString(bLong ? TEXT("eco_pause_longue") : TEXT("eco_pause")) + (W < 1500.f ? TEXT("_4_3") : W > 2000.f ? TEXT("_21_9") : TEXT(""));
					if (!Pause.IsDense())
					{
						FRecorder Clear(W);
						Pause.Paint(Clear);
						for (const FBSMenuNote& N : Now.Forge) { BS_TRUE("nom et prix en clair", Clear.HasText(N.Name) && (N.Toll.IsEmpty() || Clear.HasText(N.Toll))); }
						BS_TRUE("la carte brûlée le dit en pause", Clear.HasText(TEXT("Brûlée")));
						BS_TRUE("pause lisible", Fault(Clear, TCHAR_TO_UTF8(*Name)).IsEmpty());
						continue;
					}
					BS_TRUE("seule la longue partie passe en liste, ou l'écran étroit", bLong || W < 1500.f);
					Pause.Input(EBSMenuInput::Right);
					int32 Seen3 = 0;
					bool bBurnt = false;
					for (int32 Guard = 0; Guard < 120; ++Guard)
					{
						FRecorder One(W);
						Pause.Paint(One);
						bBurnt = bBurnt || Pause.ChosenEffect().StartsWith(TEXT("Brûlée"));
						for (const FBSMenuNote& N : Now.Forge)
						{
							if (!(Pause.ChosenName() == N.Name)) { continue; }
							Seen3 |= N.Toll.IsEmpty() ? 1 : N.Kind == FString(TEXT("Mutation")) ? 2 : 4;
							BS_TRUE("le prix se lit sur la case choisie", One.HasText(TEXT("En échange")) == !N.Toll.IsEmpty() && (N.Toll.IsEmpty() || One.HasText(N.Toll)));
							BS_TRUE("liste lisible", Fault(One, TCHAR_TO_UTF8(*(N.Toll.IsEmpty() ? Name + TEXT("_braise") : Name))).IsEmpty());
						}
						const int32 Was = Pause.ChosenTile();
						Pause.Input(EBSMenuInput::Right);
						if (Pause.ChosenTile() != Was) { continue; }
						for (int32 K = 0; K < 3; ++K) { const int32 At = Pause.ChosenTile(); if (At % 2 == 0) { break; } Pause.Input(EBSMenuInput::Left); if (Pause.ChosenTile() == At) { break; } }
						if (!Pause.GetPage().FocusId().StartsWith(TEXT("tile:"))) { Pause.Input(EBSMenuInput::Right); }
						const int32 Row = Pause.ChosenTile();
						Pause.Input(EBSMenuInput::Down);
						if (Pause.ChosenTile() == Row) { break; }
					}
					BS_TRUE("mutation, braise et dette atteintes à la manette", Seen3 == 7);
					BS_TRUE("la carte brûlée le dit en pause", bBurnt);
				}
			}
			// Chaque mutation du jeu, deux par deux, avec l'autre dette : rien ne déborde, le prix se lit
			for (int32 I = 0; I + 1 < Smithy.Mutations.Num(); I += 2)
			{
				for (const float W : {1440.f, 1920.f})
				{
					FBSMenuRun Now;
					Now.Hero = TEXT("fantassin");
					for (int32 K = I; K < I + 2; ++K)
					{
						const FBSForgeMutation& M = Smithy.Mutations[K];
						Now.Forge.Add(FBSMenuNote{BSLangue::Tr(M.Label), BSLangue::Tr(M.Desc), FBSMenuColor::Hex(0xE8A25Au), FString(), BS_TR("Mutation"), M.Toll.IsEmpty() ? FString() : FString(BSLangue::Tr(M.Toll))});
					}
					FBSMenuPause Pause(World().Menu, Now);
					Pause.Resize(W);
					for (int32 F = 0; F < 40; ++F) { Pause.Tick(1.f / 40.f); }
					FRecorder One(W);
					if (Pause.IsDense()) { Pause.Input(EBSMenuInput::Right); }
					Pause.Paint(One);
					BS_TRUE("prix écrit", Now.Forge[0].Toll.IsEmpty() || One.HasText(Now.Forge[0].Toll));
					BS_TRUE("chaque mutation tient en pause", Fault(One, "eco_pause_mutations").IsEmpty());
				}
			}
		}
		// Le repère du HUD : une dette tenue, puis soldée
		for (const int32 Spent : {0, 1})
		{
			FBSForgeSnapshot Now = Forge.Snapshot();
			Now.DebtsSpent = Spent;
			Seen.Level = S.Level;
			Seen.XpShare = 0.4f;
			Seen.Resources = BSRunHudFill::Resources(Purse, World().Data.Wallet, {TEXT("gold")}, false);
			BSRunHudFill::MarkForge(Seen, Now);
			FBSRunHudBoard Board;
			for (int32 I = 0; I < 120; ++I) { Board.Update(Seen, 1.f / 60.f); }
			FRecorder Hud(1920.f);
			Board.Paint(Hud, 1.f, 1.f);
			BS_TRUE("repère au HUD", Hud.HasText(TEXT("soldée")) == (Spent == 1));
			BS_TRUE("HUD propre", Fault(Hud, Spent == 0 ? "eco_hud_dette" : "eco_hud_soldee").IsEmpty());
		}
	}
	Tuned() = false;
	BS_PASS;
}
#endif

BS_TEST(FBSRunHudStallTest, "BestSlayer.Interface.MerchantStall")
{
	using namespace BSRunHudTestUtil;
	FBSMerchantView V;
	V.Gold = 120;
	const TArray<FString> Ids = {TEXT("lame_aiguisee"), TEXT("vitalite_legendaire"), TEXT("frenesie")};
	for (int32 I = 0; I < 3; ++I)
	{
		const FBSItemDef* D = World().Data.Items.Find(Ids[I]);
		BS_TRUE("objet connu", D != nullptr);
		FBSMerchantRow R;
		R.Name = BSLangue::Tr(D->Name); // comme BSMerchantStage
		R.Rarity = D->Rarity;
		R.Description = BSLangue::ShowLines(D->Description);
		R.Emblem = BSRunHudFill::Item(*D, 1, World().Art).Emblem;
		R.Price = I == 0 ? 45 : (I == 1 ? 260 : 80);
		R.Discount = I == 0 ? 0.45 : 0.0;
		R.Curse = I == 2 ? FString(TEXT("−20 PV max")) : FString();
		R.Pitch = TEXT("Tombé d'un convoi. Personne n'a rien vu.");
		V.Rows.Add(R);
	}
	for (const float W : {1440.f, 1920.f, 2520.f})
	{
		FBSMerchantScreen S(World().Menu.Texts, V);
		S.Resize(W);
		S.Tick(0.05f);
		S.Input(EBSMenuInput::Accept);
		BS_FALSE("la touche qui ouvre n'achète rien", S.HasEvent(TEXT("buy")));
		for (int32 I = 0; I < 60; ++I) { S.Tick(1.f / 60.f); }
		FRecorder C(W);
		S.Paint(C);
		BS_TRUE("rareté écrite", C.HasText(BSMenuFormat::Upper(BSMenuRarity::Name(V.Rows[0].Rarity))));
		BS_TRUE("remise écrite", C.HasText(TEXT("−45 %")));
		BS_TRUE("inconvénient écrit", C.HasText(TEXT("Maudit : ")));
		BS_TRUE("manque dit", C.HasText(TEXT("Il manque 140 or")));
		BS_TRUE("étal lisible", Fault(C, W < 1500.f ? "hub_partie_etal_4_3" : (W > 2000.f ? "hub_partie_etal_21_9" : "hub_partie_etal")).IsEmpty());
		S.Input(EBSMenuInput::Accept);
		BS_TRUE("achat demandé", S.HasEvent(TEXT("buy")));
		FBSMerchantView After = V;
		After.Gold = 75;
		After.Rows[0].bSold = true;
		S.SetView(After);
		S.Answer(FString());
		FRecorder Sold(W);
		S.Paint(Sold);
		BS_TRUE("vendu", Sold.HasText(TEXT("Vendu")) && S.GetStatus() == FString(TEXT("Affaire conclue.")));
		BS_FALSE("le choix quitte l'article vendu", S.GetPage().FocusId() == FString(TEXT("buy.0")));
		S.Events.Reset();
		S.Input(EBSMenuInput::Accept);
		BS_FALSE("un double appui ne paie pas l'article suivant", S.HasEvent(TEXT("buy")));
		for (int32 I = 0; I < 30; ++I) { S.Tick(1.f / 60.f); }
		S.Input(EBSMenuInput::Back);
		BS_TRUE("sortie", S.HasEvent(TEXT("close")));
	}
	BS_TRUE("mot de la coop", BSMerchantWords::RarityAndDiscount(TEXT("super_rare"), 0.45) == FString(TEXT("Super rare  ·  −45 %")));
	BS_PASS;
}

#if defined(BS_CLOUD_TESTS)
/** I1 : à trente ennemis blessés, peu de barres, larges comme leur ennemi, jamais l'une sur l'autre ; les utiles d'abord. */
BS_TEST(FBSFoeBarsCrowdTest, "BestSlayer.Interface.CrowdBarsStayReadable")
{
	using namespace BSRunHudTestUtil;
	FBSFoeBarsTuning Old;
	FBSFoeBarsTuning Now;
	Now.Load(TunedHud());
	BS_TRUE("réglage lu", Now.Max > 3 && Now.Max <= 8);
	for (const float W : {1920.f, 1440.f, 2520.f})
	{
		TArray<FBSRunHudFoe> Foes = BSCrowdField::Foes(W);
		for (FBSRunHudFoe& F : Foes) { F.Title = F.bElite ? BSLangue::Upper(BS_TR("Rapide") + TEXT(" · ") + BS_TR("Blindé")) : FString(); }
		const FBSMenuPoint Sight{W * 0.5f, 540.f};
		FBSFoeBars Before;
		Before.Configure(Old);
		Before.Update(Foes, FBSMenuRect{}, Sight, 0.016f);
		BS_EQ("avant : une barre par ennemi", BSCrowdField::Shown(Before), 30);
		std::printf("  barres à %d px : avant %d qui se touchent sur 30\n", static_cast<int>(W), BSCrowdField::Touching(Before));
		BS_TRUE("avant : elles se recouvrent", BSCrowdField::Touching(Before) >= 10);

		// Un coup de zone touche tout le monde, le pire cas
		FBSFoeBars Bars;
		Bars.Configure(Now);
		Bars.Update(Foes, FBSMenuRect{}, Sight, 0.016f);
		BS_EQ("un balayage n'ouvre rien : les Élites seulement", BSCrowdField::Shown(Bars), 3 - (Foes[FBSFoeBars::Aimed(Foes, Sight, Now.AimPx)].bElite ? 0 : 1));
		for (int32 I = 0; I < 10; ++I) { Bars.Update(Foes, FBSMenuRect{}, Sight, 0.016f); }
		BS_EQ("blessés au loin, jamais frappés sous mes yeux : visé et Élites seulement", BSCrowdField::Shown(Bars), 3);
		for (FBSRunHudFoe& F : Foes) { F.Health -= 0.1f; }
		TArray<uint32> First;
		for (int32 I = 0; I < 60; ++I)
		{
			Bars.Update(Foes, FBSMenuRect{}, Sight, 1.f / 60.f);
			BS_EQ("aucune ne touche une autre", BSCrowdField::Touching(Bars), 0);
			for (const FBSFoeBars::FBar& B : Bars.All())
			{
				if (B.bPicked && I == 0) { First.Add(B.Foe.Key); }
				BS_TRUE("les mêmes barres d'une image à l'autre", I == 0 || !B.bPicked || First.Contains(B.Foe.Key));
			}
		}
		BS_TRUE("un petit nombre", BSCrowdField::Shown(Bars) >= 5 && BSCrowdField::Shown(Bars) <= Now.Max + Now.Spare);
		const int32 Aim = FBSFoeBars::Aimed(Foes, Sight, Now.AimPx);
		BS_TRUE("quelqu'un sous le viseur", Aim >= 0);
		for (const FBSFoeBars::FBar& B : Bars.All())
		{
			if (B.Foe.bElite || B.Foe.Key == Foes[Aim].Key) { BS_TRUE("Élites et ennemi visé gardent la leur", B.bPicked); }
			if (B.bPicked) { BS_TRUE("pas deux fois plus large que l'ennemi", Bars.Place(B).W <= FMath::Max(2.f * B.Foe.BodyW, Now.MinPx)); }
		}
		// Puis le calme : seuls restent le visé, les Élites et celui qui charge un coup
		Foes[3].bWindup = true;
		for (int32 I = 0; I < 200; ++I) { Bars.Update(Foes, FBSMenuRect{}, Sight, 1.f / 60.f); }
		int32 Left = 0;
		for (const FBSFoeBars::FBar& B : Bars.All())
		{
			Left += B.Fade > 0.f ? 1 : 0;
			if (B.Foe.Key == Foes[3].Key) { BS_TRUE("celui qui charge un coup", B.Fade > 0.f); }
		}
		BS_EQ("les autres s'effacent", Left, 4);
	}
	// Verrouillé, même loin du viseur
	TArray<FBSRunHudFoe> Two = BSCrowdField::Foes(1920.f);
	Two[8].bLocked = true;
	BS_EQ("la cible verrouillée passe avant", FBSFoeBars::Aimed(Two, {960.f, 540.f}, 14.f), 8);
	BS_PASS;
}
#endif

#if defined(BS_CLOUD_TESTS)
/** La même foule, en mouvement : une barre ne clignote pas, un coup qui se charge se voit toujours. */
BS_TEST(FBSFoeBarsMotionTest, "BestSlayer.Interface.CrowdBarsHoldStill")
{
	using namespace BSRunHudTestUtil;
	FBSFoeBarsTuning Now;
	Now.Load(TunedHud());
	struct FTry { const char* Name; float W; int32 Fps; double HitEveryS; };
	for (const FTry& T : {FTry{"16:9", 1920.f, 60, 0.45}, FTry{"4:3", 1440.f, 60, 0.45}, FTry{"21:9", 2520.f, 60, 0.45}, FTry{"16:9 rapide", 1920.f, 60, 0.35}, FTry{"16:9 à 30 images", 1920.f, 30, 0.45}, FTry{"16:9 à 144 images", 1920.f, 144, 0.45}})
	{
		const BSCrowdMotion::FSeen S = BSCrowdMotion::Watch(Now, T.W, T.Fps, 4, T.HitEveryS);
		BSCrowdMotion::Say(T.Name, S);
		BS_TRUE("aucune barre ne clignote", S.Flash <= 0.1 && S.Gap <= 0.1);
		BS_TRUE("aucun nom d'Élite ne clignote", S.NameFlash <= 0.05);
		BS_TRUE("un coup qui se charge a toujours sa barre ou sa marque", S.WindupNothing <= 0.0);
		BS_TRUE("les Élites gardent leur barre", S.EliteNoBar <= 0.02);
		BS_TRUE("elles se croisent à peine", S.Covered <= 0.06);
		BS_TRUE("un petit nombre", S.Mean <= 8.5);
	}
	// Quinze coups en même temps : plus que de places ; ceux qui restent sans barre portent la marque rouge
	FPlay P(TEXT("fantassin"), {});
	FBSRunHudBoard B;
	FBSRunHudTuning All;
	All.Foes = Now;
	B.Configure(All, World().Menu.Texts);
	FBSRunHudView V = HudView(P);
	V.Foes = BSCrowdField::Foes(1920.f);
	V.Reticle = {960.f, 540.f};
	for (int32 I = 0; I < V.Foes.Num(); I += 2) { V.Foes[I].bWindup = true; }
	for (int32 I = 0; I < 120; ++I) { B.Update(V, 1.f / 60.f); }
	int32 Marked = 0;
	for (const FBSFoeBars::FBar& Bar : B.FoeBars().All())
	{
		if (Bar.Foe.bWindup) { BS_TRUE("barre ou marque", Bar.bPicked || Bar.bMarked); }
		Marked += Bar.bMarked ? 1 : 0;
	}
	BS_TRUE("des marques prennent le relais", Marked > 0);
	FRecorder C(1920.f);
	B.PaintFoes(C, 1.f);
	C.Save("hud_coups_charges");
	BS_PASS;
}
#endif

BS_TEST(FBSRunHudFoeOverHeroTest, "BestSlayer.Interface.FoeBarClearsHero")
{
	using namespace BSRunHudTestUtil;
	FPlay P(TEXT("fantassin"), {});
	FBSRunHudBoard B;
	B.Configure(FBSRunHudTuning(), World().Menu.Texts);
	FBSRunHudView V = HudView(P);
	V.Hero = FBSMenuRect{900.f, 500.f, 120.f, 250.f};
	FBSRunHudFoe F;
	F.Key = 1;
	F.X = 960.f;
	F.Y = 560.f;
	F.Health = 0.5f;
	V.Foes.Add(F);
	F.Key = 2;
	F.X = 1400.f;
	V.Foes.Add(F);
	for (int32 I = 0; I < 30; ++I) { B.Update(V, 1.f / 60.f); }
	BS_NEAR("la barre sur le héros s'efface", B.FoeVeil(1), 0.1f, 0.001f);
	BS_NEAR("les autres restent pleines", B.FoeVeil(2), 1.f, 0.001f);
	V.Foes[0].X = 1200.f;
	B.Update(V, 1.f / 60.f);
	BS_TRUE("retour en fondu", B.FoeVeil(1) > 0.1f && B.FoeVeil(1) < 0.5f);
	for (int32 I = 0; I < 30; ++I) { B.Update(V, 1.f / 60.f); }
	BS_NEAR("puis pleine", B.FoeVeil(1), 1.f, 0.001f);
	V.Foes[0].X = 830.f; // la barre passe à côté, son nom d'Élite non
	V.Foes[0].bElite = true;
	V.Foes[0].Title = TEXT("RAPIDE - BLINDE - VOLATIL");
	for (int32 I = 0; I < 30; ++I) { B.Update(V, 1.f / 60.f); }
	BS_NEAR("le nom d'une Élite compte aussi", B.FoeVeil(1), 0.1f, 0.001f);
	V.Foes[0].X = 960.f;
	V.Hero = FBSMenuRect{};
	for (int32 I = 0; I < 30; ++I) { B.Update(V, 1.f / 60.f); }
	BS_NEAR("héros à terre : rien ne s'efface", B.FoeVeil(1), 1.f, 0.001f);

	// Place du fil d'objets : celle où il se dessine, à toute taille de HUD
	BS_NEAR("aucun objet", B.FeedBox(1920.f, 1.f).W, 0.f, 0.001f);
	B.PushItem(BSRunHudFill::Item(*World().Data.Items.Find(TEXT("frenesie")), 1, World().Art));
	for (const float Zoom : {0.75f, 1.f, 1.25f})
	{
		for (int32 I = 0; I < 5; ++I) { B.Update(V, 1.f / 60.f); }
		const FBSMenuRect Box = B.FeedBox(1920.f, Zoom);
		FRecorder C(1920.f);
		B.Paint(C, 1.f, Zoom);
		bool bInside = false;
		for (const FRecorder::FLine& L : C.Lines)
		{
			if (L.Text == World().Data.Items.Find(TEXT("frenesie"))->Name) { bInside = L.Y > Box.Y && L.Y < Box.Bottom() && L.X < Box.Right(); }
		}
		BS_TRUE("le nom est dans la zone", bInside);
	}
	BS_PASS;
}

#if defined(BS_CLOUD_TESTS)
/**
 * Images à juger (U7, U8) : trente ennemis, avec et sans boss, en 4:3, 16:10, 16:9 et 21:9, texte à 100 et à 150 %. Les mêmes
 * morceaux que le jeu, posés aux mêmes places, barre du boss comprise.
 */
BS_TEST(FBSRunHudScenesTest, "BestSlayer.Interface.ScenesStayClear")
{
	using namespace BSRunHudTestUtil;
	const FBSComfort Was = BSComfort::Get();
	FPlay P(TEXT("fantassin"), Build());
	FBSRunHudTuning Tuned;
	Tuned.Foes.Load(TunedHud());
	for (const float W : {1440.f, 1728.f, 1920.f, 2520.f})
	{
		for (const float TextScale : {1.f, 1.5f})
		{
			FBSComfort Now = Was;
			Now.TextScale = TextScale;
			BSComfort::Set(Now); // les touches dessinées et les plaques lisent le réglage
			for (int32 Scene = 0; Scene < 3; ++Scene) // foule, boss, boss à quatre joueurs
			{
				const bool bBoss = Scene > 0;
				const float Mid = W * 0.5f;
				FBSRunHudView V = HudView(P);
				V.bFight = true;
				V.Offers = 1;
				V.Rerolls = 2;
				V.OfferKey = TEXT("C");
				V.Debts = 2;
				V.DebtsLeft = bBoss ? 1 : 2;
				if (Scene == 2)
				{
					V.Allies = Team();
					BS_TRUE("la barre du boss s'arrête avant les alliés", FBSRunHudBoss().Bar(W, 1.f).X >= Tuned.Left - 6.f + 330.f);
				}
				V.Foes = BSCrowdField::Foes(W);
				for (FBSRunHudFoe& F : V.Foes)
				{
					if (F.bElite) { F.Title = BSLangue::Upper(F.Key % 2 == 0 ? BS_TR("Rapide") + TEXT(" · ") + BS_TR("Blindé") : BS_TR("Parasite")); }
				}
				V.Reticle = {Mid, 540.f};
				FBSRunHudNewsQueue Queue;
				FBSRunHudNews News;
				News.Kind = bBoss ? EBSAnnounce::Line : EBSAnnounce::Wave;
				News.Title = bBoss ? BS_SAMPLE("« Tu esquives toujours à gauche. »", "“You always dodge left.”") : BS_SAY("VAGUE %d", 7);
				News.Sub = bBoss ? FString() : BS_TR("Dernière vague avant le boss !");
				News.Color = BSMenuTint::Ink;
				Queue.Say(News);
				Queue.Update(false, 0.f);
				Queue.Update(false, 0.7f);
				// Les plaques du haut, comme FBSHudReading les relève : les barres d'ennemis passent dessous
				const float Top = bBoss ? FBSRunHudBoss().Bottom(1.f) + 12.f : 60.f;
				{
					const FBSMenuRect Life = FBSRunHudBoss().Bar(W, 1.f);
					FBSMenuRect Plate;
					FRecorder Draft(W);
					FBSTextFit::FMemory Kept;
					FBSTextFit::Run(Draft, TextScale, false, Kept, [&](IBSMenuCanvas& X) { BSRunHudAnnounce::Paint(X, Queue, Top, true, 1.f, false, &Plate); });
					BS_TRUE("plaque relevée", Plate.W > 200.f && Plate.Y >= Top - 0.1f);
					V.Shut = {FBSMenuRect{Life.X, 0.f, Life.W, Top}, Plate};
				}
				FBSRunHudBoard B;
				B.Configure(Tuned, World().Menu.Texts);
				for (int32 I = 0; I < 300; ++I) { B.Update(V, 0.016f); }
				// Un tournoiement vient de toucher les plus proches
				for (FBSRunHudFoe& F : V.Foes) { F.Health = FMath::Max(F.Health - (F.Near > 0.6f ? 0.14f : 0.f), 0.05f); }
				for (int32 I = 0; I < 20; ++I) { B.Update(V, 0.016f); }
				if (bBoss) { B.SetCalm(1.f, 0.25f); } // le boss frappe : le reste se tait

				for (const FBSFoeBars::FBar& One : B.FoeBars().All())
				{
					if (One.Fade <= 0.f) { continue; }
					const FBSMenuRect Mine = B.FoeBars().Place(One);
					const FBSMenuRect Said = B.FoeBars().NameRoom(One);
					for (const FBSMenuRect& S : V.Shut)
					{
						const auto Under = [&S](const FBSMenuRect& R) { return R.W > 0.f && R.X < S.Right() && S.X < R.Right() && R.Y < S.Bottom() - 1.f && S.Y < R.Bottom(); };
						BS_FALSE("aucune barre ni nom sous une plaque du HUD", Under(Mine) || Under(Said));
					}
					if (One.Foe.bElite) { BS_TRUE("l'Élite garde sa barre", One.bPicked); }
				}

				FBSRunHudVitals Life;
				Life.Share = bBoss ? 0.43f : 0.62f;
				Life.Trail = Life.Share + 0.1f;
				Life.Current = FMath::RoundToInt(180.f * Life.Share);
				Life.Max = 180;
				Life.Fill = bBoss ? FBSMenuColor::Hex(0xE8DFC6u) : BSRunHudGauges::Whole;
				Life.Heat = bBoss ? 4 : 2;
				Life.HeatMax = 4;
				if (bBoss)
				{
					Life.ShardFrom = Life.Trail;
					Life.ShardTo = Life.Share;
					Life.ShardAge = 0.14f;
				}
				FBSRunHudFocus Focus;
				for (int32 I = 0; I < 3; ++I) { Focus.SetIcon(I, Slots(TEXT("fantassin"))[I].Icon); }
				FBSRunHudBeat Beat;
				Beat.From = 2;
				Beat.To = 9;
				Beat.Since = 4;
				Beat.HeatMax = 4;
				Beat.Heat = Life.Heat;
				const float Before[3] = {0.3f, 0.9f, 0.72f};
				const float After[3] = {0.55f, bBoss ? 0.9f : 1.f, 0.72f};
				Focus.Update(Beat, Before, 0.05f);
				for (int32 I = 0; I < 6; ++I) { Focus.Update(Beat, After, 0.03f); }

				FBSRunHudCaptions Caps;
				Caps.Load(TArray<FBSRunHudCaptions::FWord>{{TEXT("a"), bBoss ? BS_TR("Le Contremaître charge") : BS_TR("Une mèche brûle"), 3}, {TEXT("b"), BS_TR("Un tir part"), 1}});
				Caps.Hear(TEXT("a"), bBoss ? FVector(800.0, 0.0, 0.0) : FVector(-100.0, -600.0, 0.0), true);
				if (!bBoss) { Caps.Hear(TEXT("b"), FVector(-700.0, 100.0, 0.0), true); }
				Caps.Update(0.4f);

				FBSRunHudGaugeLayout L;
				FRecorder C(W);
				B.PaintFoes(C, 1.f);
				const int32 OnFoes = C.Lines.Num(); // noms des Élites : au-dessus de leur tête, où qu'elle soit
				FBSTextFit::FMemory OnBoss;
				FBSTextFit::FMemory OnBoard;
				FBSTextFit::FMemory OnLife;
				FBSTextFit::FMemory OnKit;
				FBSTextFit::FMemory OnNews;
				FBSTextFit::Run(C, TextScale, false, OnBoard, [&](IBSMenuCanvas& X) { B.Paint(X, 1.f, 1.f); });
				FBSTextFit::Run(C, TextScale, false, OnLife, [&](IBSMenuCanvas& X) { BSRunHudGauges::PaintVitals(X, L, Life, 1.f, 1.f); });
				FBSTextFit::Run(C, TextScale, false, OnKit, [&](IBSMenuCanvas& X) { BSRunHudGauges::PaintSlots(X, L, Slots(TEXT("fantassin")), FBSRunHudCrescents(), 1.f, 1.f); });
				if (bBoss)
				{
					FBSBossBarModel Chief;
					Chief.Start({0.66f, 0.33f}, 1.f);
					Chief.SetStagger(62.f, 100.f);
					for (int32 I = 0; I < 200; ++I) { Chief.Update(430.f, 1000.f, 0.016f); }
					const FBSRunHudBoss Bar = FBSRunHudBoss::From(BS_SAMPLE("Le Contremaître", "The Foreman"), FBSHudTuning());
					FBSTextFit::Run(C, TextScale, false, OnBoss, [&](IBSMenuCanvas& X) { Bar.Paint(X, Chief, 1.f, 1.f, 1.f); });
				}
				FBSTextFit::Run(C, TextScale, false, OnNews, [&](IBSMenuCanvas& X) { BSRunHudAnnounce::Paint(X, Queue, Top, true, 1.f, false); });
				C.Box({Mid - 2.f, 538.f, 4.f, 4.f}, BSMenuTint::Ink);
				Focus.Paint(C, Mid, 540.f, 1.f, 1.f, false, false);
				const FBSMenuRect Room = BSRunHudGauges::Room(W, L, 1.f);
				{
					FBSRunHudZoom Big(C, TextScale, 0.f, 0.f);
					Caps.Paint(Big, Room.X / TextScale, (Room.Y - 6.f) / TextScale, FVector(0.0, 0.0, 0.0), 0.f, 1.f, 540.f / TextScale);
				}

				// Première rencontre d'un ennemi : sa phrase tient sur la ligne, sans toucher le reste du HUD
				for (const TCHAR* Kind : {TEXT("arpenteur"), TEXT("bourdon"), TEXT("glaneur")})
				{
					FBSRunHudNews Met;
					if (bBoss || !BSBestiaryLines::Line(Kind, Met.Title, Met.Sub)) { continue; }
					Met.Title = BSLangue::Tr(Met.Title);
					Met.Sub = BSLangue::Tr(Met.Sub);
					Met.Color = BSMenuTint::Ink;
					FBSRunHudNewsQueue One;
					One.Say(Met);
					One.Update(false, 0.f);
					One.Update(false, 0.7f);
					FRecorder R(W);
					FBSTextFit::FMemory Kept;
					FBSTextFit::FMemory Said;
					FBSTextFit::Run(R, TextScale, false, Kept, [&](IBSMenuCanvas& X) { B.Paint(X, 1.f, 1.f); });
					const int32 Board = R.Lines.Num();
					FBSTextFit::Run(R, TextScale, false, Said, [&](IBSMenuCanvas& X) { BSRunHudAnnounce::Paint(X, One, 60.f, true, 1.f, false); });
					BS_TRUE("la phrase est là", R.Lines.Num() > Board);
					BS_TRUE("rencontre : écran propre", Fault(R, "hud_rencontre").IsEmpty());
					for (int32 I = Board; I < R.Lines.Num(); ++I)
					{
						const FRecorder::FLine& Ours = R.Lines[I];
						for (int32 J = 0; J < Board; ++J)
						{
							const FRecorder::FLine& Other = R.Lines[J];
							BS_FALSE("la phrase ne touche rien", Ours.X < Other.X + Other.W && Other.X < Ours.X + Ours.W && Ours.Y - Ours.Px * 0.7f < Other.Y && Other.Y - Other.Px * 0.7f < Ours.Y);
						}
					}
				}

				const FString Name = FString(Scene == 2 ? TEXT("hud_coop_") : (bBoss ? TEXT("hud_boss_") : TEXT("hud_foule_"))) + FString::FromInt(FMath::RoundToInt(W)) + (TextScale > 1.f ? FString(TEXT("_150")) : FString());
				BS_TRUE("écran propre", Fault(C, TCHAR_TO_UTF8(*Name)).IsEmpty());
				// Le milieu reste au combat : autour du viseur, aucun texte ; sur le héros non plus
				const FBSMenuRect Aim{Mid - 260.f, 300.f, 520.f, 360.f};
				const FBSMenuRect Hero{Mid - 330.f, 430.f, 340.f, 500.f};
				for (int32 I = 0; I < C.Lines.Num(); ++I)
				{
					const FRecorder::FLine& One = C.Lines[I];
					BS_TRUE("plancher de 20 px", One.Px >= 19.9f);
					const FBSMenuRect R{One.X, One.Y - One.Px * 0.7f, One.W, One.Px * 0.75f};
					const auto Meets = [&R](const FBSMenuRect& O) { return R.X < O.Right() && O.X < R.Right() && R.Y < O.Bottom() && O.Y < R.Bottom(); };
					if (I >= OnFoes)
					{
						BS_FALSE("aucun texte au viseur", Meets(Aim));
						BS_FALSE("aucun texte sur le héros", Meets(Hero));
					}
					for (int32 J = 0; J < I; ++J)
					{
						const FRecorder::FLine& Two = C.Lines[J];
						const FBSMenuRect Q{Two.X, Two.Y - Two.Px * 0.7f, Two.W, Two.Px * 0.75f};
						if (Meets(Q))
						{
#if defined(BS_CLOUD_TESTS)
							std::printf("  %s : « %s » sur « %s »\n", *Name, *One.Text, *Two.Text);
#endif
							BS_TRUE("aucun texte sur un autre", false);
						}
					}
				}
			}
		}
	}
	BSComfort::Set(Was);
	BS_PASS;
}
#endif

BS_TEST(FBSRunHudKeptBladeTest, "BestSlayer.Interface.BladeKeptBetweenFrames")
{
	// Arrange : une surface qui garde les maillages au lieu de les découper
	using namespace BSRunHudTestUtil;
	class FKept : public FRecorder
	{
	public:
		TArray<FBSMenuMeshRef> Meshes;

	protected:
		virtual void DrawMesh(const FBSMenuMeshRef& M, const FBSMenuPlace&, float) override
		{
			++Calls;
			Meshes.Add(M);
		}
	};
	const FBSRunHudGaugeLayout L;
	const auto Life = [](float Share)
	{
		FBSRunHudVitals V;
		V.Share = Share;
		V.Trail = Share;
		V.Current = FMath::RoundToInt(100.f * Share);
		V.Max = 100;
		V.Fill = FBSMenuColor::Hex(0xE8DFC6u);
		return V;
	};
	FKept First;
	FKept Next;
	FKept Hurt;
	// Act
	BSRunHudGauges::PaintVitals(First, L, Life(1.f), 1.f, 1.f);
	BSRunHudGauges::PaintVitals(Next, L, Life(1.f), 1.f, 1.f);
	BSRunHudGauges::PaintVitals(Hurt, L, Life(0.6f), 1.f, 1.f);
	// Assert
	BS_TRUE("un seul maillage pour l'acier", First.Meshes.Num() == 1 && Next.Meshes.Num() == 1 && Hurt.Meshes.Num() == 1);
	BS_TRUE("vie inchangée : le même, sans recalcul", First.Meshes[0] == Next.Meshes[0]);
	BS_TRUE("vie changée : un autre", !(First.Meshes[0] == Hurt.Meshes[0]));
	BS_TRUE("peu de dessins par image", Next.Calls <= 30);
#if defined(BS_CLOUD_TESTS)
	std::printf("  lame : %d dessins par image\n", Next.Calls);
#endif
	// Le brossage va dans la pointe, sans jamais en sortir
	const float X1 = 960.f + L.Side + L.BladeW;
	float Far = 0.f;
	for (const FBSMenuPoint& P : First.Meshes[0]->Points) { Far = FMath::Max(Far, P.X); }
	BS_TRUE("jusqu'au bout de la pointe", Far > X1 - 3.f && Far <= X1 + 0.1f);
	BS_PASS;
}

BS_TEST(FBSRunHudLessonSlotTest, "BestSlayer.Interface.LessonWordUnderItsKey")
{
	// Arrange : la leçon attend l'esquive, seule plaque nommée
	using namespace BSRunHudTestUtil;
	const FBSComfort Was = BSComfort::Get();
	const FBSRunHudGaugeLayout L;
	for (const float TextScale : {1.f, 1.5f})
	{
		FBSComfort Now = Was;
		Now.TextScale = TextScale;
		BSComfort::Set(Now);
		for (int32 Asked = 0; Asked < 3; ++Asked)
		{
			TArray<FBSRunHudSlot> Kit = Slots(TEXT("fantassin"));
			// Des touches écrites, pour retrouver leur place
			const TCHAR* Names[] = {TEXT("F"), TEXT("G"), TEXT("H")};
			for (int32 I = 0; I < 3; ++I) { Kit[I].Key = Names[I]; }
			Kit[Asked].Again = BS_TR("Dash");
			Kit[Asked].AgainShare = -1.f;
			Kit[Asked].bLesson = true;
			FRecorder C;
			// Act
			BSRunHudGauges::PaintSlots(C, L, Kit, FBSRunHudCrescents(), 1.f, 1.f);
			// Assert : la touche la plus proche du mot est la sienne, et le mot reste sur l'écran
			float WordMid = -1.f;
			float WordY = 0.f;
			for (const FRecorder::FLine& T : C.Lines)
			{
				if (T.Text == FString(TEXT("Dash")))
				{
					WordMid = T.X + T.W * 0.5f;
					WordY = T.Y;
				}
			}
			int32 Near = -1;
			float Best = 1.e6f;
			for (int32 I = 0; I < 3; ++I)
			{
				for (const FRecorder::FLine& T : C.Lines)
				{
					const float Gap = FMath::Abs(T.X + T.W * 0.5f - WordMid);
					if (T.Text == Kit[I].Key && Gap < Best)
					{
						Best = Gap;
						Near = I;
					}
				}
			}
			BS_EQ("le mot est sous sa touche", Near, Asked);
			BS_TRUE("sur l'écran", WordMid > 0.f && WordY < 1076.f);
		}
	}
	BSComfort::Set(Was);
	BS_PASS;
}

BS_TEST(FBSRunHudBladeSheetTest, "BestSlayer.Interface.BladeAndTongs")
{
	// Arrange : la lame à trois vies, puis la pince aux trois tailles, avant l'impact et sur un clic juste
	using namespace BSRunHudTestUtil;
	const FBSRunHudGaugeLayout L;
	FBSHealthBarModel Model;
	Model.Update(100.f, 100.f, 0.016f);
	const FBSMenuColor Ivory = FBSMenuColor::Hex(0xE8DFC6u);
	const FBSMenuColor Low = FBSMenuColor::Hex(0xE0331Fu);
	FRecorder Blades(1920.f);
	const auto Draw = [&](float Top)
	{
		constexpr float K = 2.4f;
		FBSRunHudZoom Big(Blades, K, 330.f - (Blades.Width() / K * 0.5f + L.Side) * K, Top - L.BladeY * K);
		BSRunHudGauges::PaintVitals(Big, L, FBSRunHudVitals::From(Model, Ivory, Low), 1.f, 1.f);
	};
	// Act et Assert
	Draw(200.f);
	const FBSRunHudVitals Full = FBSRunHudVitals::From(Model, Ivory, Low);
	BS_TRUE("pleine : rien ne saute, rien ne rougeoie", Full.ShardAge > 100.f && Full.Ember == 0.f);
	Model.Update(76.f, 100.f, 0.016f);
	Model.Update(52.f, 100.f, 0.12f);
	const FBSRunHudVitals Hit = FBSRunHudVitals::From(Model, Ivory, Low);
	BS_TRUE("un coup net fait sauter la part perdue", Hit.ShardAge < 0.2f && FMath::Abs(Hit.ShardFrom - 0.76f) < 0.01f && FMath::Abs(Hit.ShardTo - 0.52f) < 0.01f);
	Draw(540.f);
	Model.Update(19.f, 100.f, 0.016f);
	for (int32 I = 0; I < 90; ++I) { Model.Update(19.f, 100.f, 0.016f); }
	const FBSRunHudVitals Worn = FBSRunHudVitals::From(Model, Ivory, Low);
	BS_TRUE("vie basse : braise, et l'éclat est retombé", Worn.Ember > 0.5f && Worn.ShardAge > 1.f);
	Draw(880.f);
	Blades.Save("hud_lame");

	FRecorder Tongs(1920.f);
	for (int32 Row = 0; Row < 2; ++Row)
	{
		for (int32 Col = 0; Col < 3; ++Col)
		{
			constexpr float K = 3.f;
			FBSRunHudZoom Big(Tongs, K, 640.f * static_cast<float>(Col), 540.f * static_cast<float>(Row));
			FBSLockSpot At;
			At.bOn = true;
			At.X = 106.f;
			At.Y = 72.f;
			At.R = 26.f + 18.f * static_cast<float>(Col);
			FBSRunHudFocus Focus;
			Focus.SetIcon(1, Slots(TEXT("fantassin"))[1].Icon);
			FBSRunHudBeat Beat;
			Beat.To = 9;
			Beat.From = 2;
			Beat.HeatMax = 4;
			const float Before[3] = {0.3f, 0.9f, 0.7f};
			const float After[3] = {0.55f, 1.f, 0.7f};
			if (Row == 0) { Beat.ToStrike = 6; }
			else { Beat.Since = 5; }
			Focus.Update(Beat, Before, 0.05f);
			for (int32 I = 0; I < 5; ++I) { Focus.Update(Beat, After, 0.03f); }
			if (Row == 1)
			{
				Beat.Heat = 1;
				Focus.Update(Beat, After, 0.03f);
			}
			const float Open = FBSLockMark::BeatOpening(At.R, Focus.JawAlpha(), Focus.Gap(), Focus.Loss(), false);
			BS_TRUE("la pince suit le rythme", Row == 0 ? Open > 0.4f : Open < 0.65f * FBSLockMark::BeatOpening(At.R, 1.f, 1.f, 0.f, false));
			for (const bool bLong : {false, true})
			{
				for (const float Rim : {6.f, FBSLockMark::RimPx, 0.f})
				{
					if (Rim > 5.f && Focus.Gain() <= 0.f) { continue; }
					const FBSLockMark::FJaw Jaw = FBSLockMark::Jaw(bLong, At.R, Open, Rim);
					const FBSMenuColor Tint = Rim > 5.f ? FBSMenuColor{1.f, 1.f, 1.f, 0.35f * Focus.Gain()}
						: (Rim > 0.f ? BSRunHudGauges::NumberPlate.WithA(FBSLockMark::RimAlpha) : FBSMenuColor{0.94f, 0.91f, 0.84f, 1.f});
					const auto On = [&At](const FVector2D& P) { return FBSMenuPoint{At.X + static_cast<float>(P.X), At.Y + static_cast<float>(P.Y)}; };
					for (int32 I = 0; I + 1 < Jaw.Inner.Num(); ++I) { Big.Poly({On(Jaw.Inner[I]), On(Jaw.Outer[I]), On(Jaw.Outer[I + 1]), On(Jaw.Inner[I + 1])}, Tint); }
				}
			}
			Focus.Paint(Big, At.X, At.Y, 1.f, 1.f, false, false, At);
			// Le point du jeu, avec son contour
			Big.Box({At.X - 3.5f, At.Y - 3.5f, 7.f, 7.f}, FBSMenuColor{0.f, 0.f, 0.f, 0.7f});
			Big.Box({At.X - 2.f, At.Y - 2.f, 4.f, 4.f}, BSMenuTint::Ink);
		}
	}
	Tongs.Save("hud_pince");
	BS_PASS;
}

BS_TEST(FBSRunHudKeySheetTest, "BestSlayer.Interface.KeySheet")
{
	// Arrange : les trois familles, en grand puis à la taille du jeu
	using namespace BSRunHudTestUtil;
	const TArray<FString> Desk = {TEXT("Clic gauche"), TEXT("Clic droit"), TEXT("Molette ↑"), TEXT("Souris 4"), TEXT("Maj"), TEXT("Espace"), TEXT("Tab"), TEXT("Échap"), TEXT("E"), TEXT("F"), TEXT("←"), TEXT("→")};
	const TArray<FString> Pad = {TEXT("A"), TEXT("B"), TEXT("X"), TEXT("Y"), TEXT("LB"), TEXT("RB"), TEXT("LT"), TEXT("RT"), TEXT("Stick G"), TEXT("R3"), TEXT("Croix ↑"), TEXT("Croix →"), TEXT("Vue"), TEXT("Start")};
	const FString Titles[] = {BS_SAMPLE("Clavier et souris", "Keyboard and mouse"), BS_SAMPLE("Xbox"), BS_SAMPLE("PlayStation"), BS_SAMPLE("Switch")};
	const FBSComfort Was = BSComfort::Get();
	FRecorder C(1920.f);
	C.Box({0.f, 0.f, 1920.f, 1080.f}, FBSMenuColor{0.045f, 0.055f, 0.07f, 1.f});
	// Act
	for (int32 Row = 0; Row < 4; ++Row)
	{
		FBSComfort Now = Was;
		Now.KeyArt = Row == 3 ? EBSKeyArt::Switch : (Row == 2 ? EBSKeyArt::PlayStation : EBSKeyArt::Xbox);
		BSComfort::Set(Now);
		const BSKeyGlyph::EPad Kind = Row == 0 ? BSKeyGlyph::EPad::No : BSKeyGlyph::EPad::Yes;
		const float Top = 80.f + 258.f * static_cast<float>(Row);
		C.Text(110.f, Top, FString(Titles[Row]), BSMenuDraw::Title(38.f));
		for (const float H : {76.f, 33.f})
		{
			float X = 110.f;
			for (const FString& Name : Row == 0 ? Desk : Pad)
			{
				const int32 First = C.Lines.Num();
				BSKeyGlyph::Draw(C, X, Top + (H > 50.f ? 90.f : 175.f), Name, H, 1.f, Kind);
				const float W = BSKeyGlyph::Width(C, Name, H, Kind);
				// Assert : la lettre tient dans sa touche et se lit à la taille du jeu
				for (int32 I = First; I < C.Lines.Num(); ++I)
				{
					BS_TRUE("lettre dans sa touche", C.Lines[I].X >= X - 0.5f && C.Lines[I].X + C.Lines[I].W <= X + W + 0.5f);
					BS_TRUE("lettre lisible", C.Lines[I].Px >= 18.f);
				}
				X += W + (H > 50.f ? 38.f : 22.f);
			}
			BS_TRUE("la rangée tient", X < 1920.f);
		}
	}
	BSComfort::Set(Was);
	C.Save("planche_touches");
	BS_PASS;
}

namespace BSRarityBlindUtil
{
	/** Clarté et teintes (CIE Lab) d'une couleur, vue avec tous les cônes (0), sans rouge (1) ou sans vert (2) (Machado 2009). */
	struct FLab { float L; float A; float B; };
	inline FLab See(const FBSMenuColor& C, int32 Kind)
	{
		static const float Seen[3][9] = {{1.f, 0.f, 0.f, 0.f, 1.f, 0.f, 0.f, 0.f, 1.f},
			{0.152286f, 1.052583f, -0.204868f, 0.114503f, 0.786281f, 0.099216f, -0.003882f, -0.048116f, 1.051998f},
			{0.367322f, 0.860646f, -0.227968f, 0.280085f, 0.672501f, 0.047413f, -0.011820f, 0.042940f, 0.968881f}};
		const auto Linear = [](float V) { return V <= 0.04045f ? V / 12.92f : FMath::Pow((V + 0.055f) / 1.055f, 2.4f); };
		const float In[3] = {Linear(C.R), Linear(C.G), Linear(C.B)};
		float O[3];
		for (int32 I = 0; I < 3; ++I) { O[I] = FMath::Clamp(Seen[Kind][I * 3] * In[0] + Seen[Kind][I * 3 + 1] * In[1] + Seen[Kind][I * 3 + 2] * In[2], 0.f, 1.f); }
		const auto Bend = [](float V) { return V > 0.008856f ? FMath::Pow(V, 1.f / 3.f) : 7.787f * V + 16.f / 116.f; };
		const float X = Bend((0.4124f * O[0] + 0.3576f * O[1] + 0.1805f * O[2]) / 0.95047f);
		const float Y = Bend(0.2126f * O[0] + 0.7152f * O[1] + 0.0722f * O[2]);
		const float Z = Bend((0.0193f * O[0] + 0.1192f * O[1] + 0.9505f * O[2]) / 1.08883f);
		return {116.f * Y - 16.f, 500.f * (X - Y), 200.f * (Y - Z)};
	}
	inline float Gap(const FBSMenuColor& One, const FBSMenuColor& Other, int32 Kind)
	{
		const FLab P = See(One, Kind);
		const FLab Q = See(Other, Kind);
		return FMath::Sqrt(FMath::Square(P.L - Q.L) + FMath::Square(P.A - Q.A) + FMath::Square(P.B - Q.B));
	}
	inline float Gap(const FString& One, const FString& Other, int32 Kind) { return Gap(BSMenuRarity::Color(One), BSMenuRarity::Color(Other), Kind); }
}

BS_TEST(FBSRarityBlindTest, "BestSlayer.Interface.RaretesDaltonisme")
{
	// Arrange / Act / Assert : Rare et Super rare, voisins dans chaque tirage, se séparent aussi sans rouge ou sans vert (7 avant)
	for (int32 Kind = 0; Kind < 3; ++Kind)
	{
		BS_TRUE("Rare et Super rare se distinguent", BSRarityBlindUtil::Gap(TEXT("rare"), TEXT("super_rare"), Kind) > 24.f);
		BS_TRUE("Super rare et Épique aussi", BSRarityBlindUtil::Gap(TEXT("super_rare"), TEXT("epique"), Kind) > 24.f);
		BS_TRUE("ni confondu avec Unique", BSRarityBlindUtil::Gap(TEXT("super_rare"), TEXT("unique"), Kind) > 24.f);
	}
	BS_PASS;
}

BS_TEST(FBSExecutionSignTest, "BestSlayer.Interface.SigneExecution")
{
	using namespace BSRunHudTestUtil;
	// Arrange : offerte de loin, à portée, et à portée sans mouvement
	FBSExecutionSign Sign;
	Sign.X = 960.f;
	Sign.Y = 420.f;
	Sign.AgeS = 0.75f;
	Sign.Key = TEXT("RT");
	BSKeyGlyph::SetPadShown(true);
	const auto Shown = [&Sign](bool bReach, bool bCalm)
	{
		FRecorder C(1920.f);
		Sign.bInReach = bReach;
		Sign.bCalm = bCalm;
		Sign.Paint(C);
		return C;
	};
	// Act / Assert
	const FRecorder Far = Shown(false, false);
	const FRecorder Near = Shown(true, false);
	BS_FALSE("de loin : le signe seul, sans touche", Far.HasText(TEXT("RT")));
	BS_TRUE("à portée : la touche d'attaque", Near.HasText(TEXT("RT")));
	BS_TRUE("ni phrase ni mot, la touche seulement", Near.Lines.Num() == 1 && Far.Lines.Num() == 0);
	BS_TRUE("la touche se lit de loin", Near.Lines[0].Px >= 28.f);
	const float Shut = Sign.Gap();
	Sign.AgeS = 0.5f;
	Sign.bCalm = false;
	BS_TRUE("les mâchoires battent", FMath::Abs(Sign.Gap() - Shut) > 5.f);
	Sign.bCalm = true;
	const float Still = Sign.Gap();
	Sign.AgeS = 0.75f;
	BS_NEAR("mouvements réduits : rien ne bat", Sign.Gap(), Still, 1e-4);
	// Le héros de dos, juste devant un petit boss : le signe et sa touche montent au-dessus de lui
	FBSExecutionSign Over = Sign;
	Over.ClearOf(980.f, 470.f);
	BS_TRUE("sa touche s'arrête au-dessus de la tête", Over.Y <= 470.f - 184.f && Over.Y > 200.f);
	FBSExecutionSign Beside = Sign;
	Beside.ClearOf(700.f, 470.f);
	BS_NEAR("héros à côté : il reste sur le torse", Beside.Y, 420.f, 1e-3);
	FBSExecutionSign Clear = Sign;
	Clear.ClearOf(960.f, 800.f);
	BS_NEAR("héros plus bas : il reste sur le torse", Clear.Y, 420.f, 1e-3);

	FRecorder Page(1920.f);
	for (int32 Row = 0; Row < 2; ++Row)
	{
		for (int32 Col = 0; Col < 3; ++Col)
		{
			FBSRunHudZoom Big(Page, 1.2f, 640.f * static_cast<float>(Col), 540.f * static_cast<float>(Row));
			FBSExecutionSign One;
			One.X = 266.f;
			One.Y = 170.f;
			One.AgeS = Col == 0 ? 0.08f : Col == 1 ? 0.25f : 0.5f;
			One.bInReach = Row == 1;
			One.Key = Col == 2 ? TEXT("RT") : TEXT("Clic gauche");
			BSKeyGlyph::SetPadShown(Col == 2);
			One.Paint(Big);
		}
	}
	BSKeyGlyph::SetPadShown(false);
	Page.Save("hud_execution");
	BS_PASS;
}

#endif
