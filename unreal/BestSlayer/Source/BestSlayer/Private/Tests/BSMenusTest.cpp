// Tests des menus (UI/Menus/) : textes, catalogue, graine, navigation, accueil, pause, fin de partie, options, hub.
// Unreal : UnrealEditor-Cmd.exe "<abs>/BestSlayer.uproject" -ExecCmds="Automation RunTests BestSlayer.Menus; Quit" -unattended -nullrhi
// Cloud : bash unreal/tools/cloud-tests/run.sh menus
// Aperçus : BS_MENU_DUMP=<dossier> bash unreal/tools/cloud-tests/run.sh menus ; python3 unreal/tools/menu_previews.py <dossier>

#include "BSTestMacros.h"

#if defined(BS_CLOUD_TESTS) || WITH_DEV_AUTOMATION_TESTS

#include "Core/BSCoreMenuBridge.h"
#include "UI/BSComfort.h"
#include "UI/Menus/BSMenuEnd.h"
#include "UI/Menus/BSMenuHearth.h"
#include "UI/Menus/BSMenuHome.h"
#include "UI/Menus/BSMenuDraw.h"
#include "UI/Menus/BSMenuHub.h"
#include "Hub/BSHubNightLook.h"
#include "UI/Menus/BSMenuHubLayout.h"
#include "UI/Menus/BSMenuHubParts.h"
#include "UI/Menus/BSMenuLoading.h"
#include "Net/BSNetCode.h"
#include "UI/Menus/BSMenuAddress.h"
#include "UI/Menus/BSMenuOnline.h"
#include "UI/Menus/BSMenuOptions.h"
#include "UI/Menus/BSMenuPause.h"
#include "UI/Menus/BSMenuSeed.h"
#include "UI/Menus/BSMenuTravel.h"

#include "BSLangueProbe.h"
#include "BSTestPaint.h"
#if defined(BS_CLOUD_TESTS)
#include "BSMenuFixture.h"
#include <cstdio>
#include <cstdlib>
#else
#include "Data/BSDataTuning.h"
#include "Misc/FileHelper.h"
#include "Misc/Paths.h"
#include "UI/Menus/BSMenuDataLoader.h"
#endif

namespace BSMenusTestUtil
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
		struct FPicture
		{
			FString Path;
			FBSMenuRect Rect;
		};
		TArray<FLine> Lines;
		TArray<FPicture> Pictures;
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
			Pictures.Add(FPicture{Path, R});
			if (ImageSize(Path).X <= 0.f)
			{
				MissingImages.Add(Path);
			}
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
			auto It = BSMenuFixture::Files().find(Name);
#ifdef BS_COMME_PC
			if (const auto Tuned = BSMenuFixture::Files().find("pc/" + Name); Tuned != BSMenuFixture::Files().end()) { It = Tuned; }
#endif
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
		Fill(F.Alpha, "alpha.json");
		Fill(F.Items, "loot_items.json");
		Fill(F.Mutators, "mutators.json");
		Fill(F.CardArt, "card_art.json");
		FBSFlatJson Manifest;
		Fill(Manifest, "data_manifest.json");
		F.DataVersion = Manifest.IntOr(TEXT("data_version"), 0);
		for (const std::vector<const char*>& Text : BSMenuFixture::Licenses())
		{
			TArray<FString> Lines;
			for (const char* Line : Text) { Lines.Add(FString(Line)); }
			F.LicenseTexts.Add(Lines);
		}
		for (const FString& Id : BSMenuCatalog::HeroIds())
		{
			FBSFlatJson J;
			Fill(J, "heroes/" + std::string(*Id) + ".json");
			F.Heroes.Add(J);
		}
#else
		const BSDataTuning::FScopedOn On; // comme le jeu : cartes et mutateurs du Foyer viennent des réglages
		TArray<FString> LoadErrors;
		BSMenuDataLoader::LoadFiles(F, LoadErrors);
#endif
		return F;
	}

	/** Catalogue du jeu Unreal : la partie courte (Fantassin, La Fonderie), le reste « bientôt ». */
	inline const FBSMenuCatalog& Slice()
	{
		static FBSMenuCatalog Catalog;
		static int32 Built = 0; // comme en jeu : les noms se relisent quand la langue change (UBSMenuSubsystem::Reword)
		if (Built != BSLangue::Revision())
		{
			Built = BSLangue::Revision();
			TArray<FString> Errors;
			BSMenuCatalog::Build(LoadFiles(), BSMenuCatalog::ShortRun(), Catalog, Errors);
		}
		return Catalog;
	}
	/** Catalogue complet : tout est jouable. */
	inline const FBSMenuCatalog& Full()
	{
		static FBSMenuCatalog Catalog;
		static int32 Built = 0;
		if (Built != BSLangue::Revision())
		{
			Built = BSLangue::Revision();
			TArray<FString> Errors;
			BSMenuCatalog::Build(LoadFiles(), FBSMenuAvailability(), Catalog, Errors);
		}
		return Catalog;
	}

	inline FBSMenuProfile Profile()
	{
		FBSMenuProfile P;
		P.Games = 23;
		P.Victories = 9;
		P.Defeats = 12;
		P.Abandons = 2;
		P.Kills = 4218;
		P.BestLevel = 14;
		P.BestTime = 724.f;
		P.ShortTime = 311.f;
		P.ShortPace = 0.8f;
		P.Pm = 610;
		P.Recent = {BS_PACK("%s  ·  %s  ·  %s", BS_N("Victoire"), BS_TR("Le Fantassin Consumé"), TEXT("12:04")), BS_PACK("%s  ·  %s  ·  %s", BS_N("Défaite"), BS_TR("Le Fantassin Consumé"), TEXT("08:41")), BS_PACK("%s  ·  %s  ·  %s", BS_N("Victoire"), BS_TR("Le Fantassin Consumé"), TEXT("13:20"))};
		P.RecentInfo = {FString(TEXT("23/12/2026  ·  ")) + BS_SAY("niv. %d", 14), FString(TEXT("22/12/2026  ·  ")) + BS_SAY("niv. %d", 9), FString(TEXT("20/12/2026  ·  ")) + BS_SAY("niv. %d", 13)};
		P.Damage = 1284310;
		P.Played = 14520.0;
		P.Title = BS_TR("Recrue de la Cour");
		P.bHasTitles = true;
		P.Unlocks = {BS_SAY("titre « %s »", BS_TR("Sans filet")), BS_SAY("héros %s", TEXT("Demain-9")), BS_SAY("titre « %s »", BS_TR("Recrue de la Cour"))};
		P.Objectives = {{TEXT("win_fantassin"), BS_TR("Gagner avec le Fantassin"), 40}, {TEXT("streak_30"), BS_TR("Enchaîner une série de 30 éliminations"), 25}, {TEXT("boss_fast"), BS_TR("Vaincre un boss en moins de 60 s"), 30}};
		P.Heroes = {{BS_TR("Le Fantassin Consumé"), 14, 6, 724.f, 1.f, 14, 311.f, 0.8f}, {BS_TR("Brèche"), 5, 2, 801.f, 0.7f, 12}, {BS_TR("Demain-9"), 3, 1, 955.f, 1.f, 11, 402.f}, {BS_TR("Sévère"), 1, 0, 0.f, 1.f, 6}};
		P.RecentRuns.Add(FBSMenuLaunch());
		P.RecentRuns.Add(FBSMenuLaunch());
		P.RecentRuns[0].SeedText = BSMenuSeed::Encode(481516);
		P.RecentRuns[0].Hero = TEXT("fantassin");
		P.RecentRuns[1].SeedText = BSMenuSeed::Encode(2342);
		P.Last.Hero = TEXT("fantassin");
		P.Last.Map = TEXT("fonderie");
		return P;
	}

	inline FBSMenuPicked Pick(const TCHAR* Id, const FString& Name, const TCHAR* Rarity, const FString& Text, const TCHAR* Emblem, bool bAugment = false, const TCHAR* Special = TEXT(""))
	{
		FBSMenuPicked P;
		P.Id = Id;
		P.Name = Name;
		P.Rarity = Rarity;
		P.Description = Text;
		P.Emblem = Emblem;
		P.bAugment = bAugment;
		P.Special = Special;
		return P;
	}
	inline TArray<FBSMenuPicked> Loot()
	{
		return {Pick(TEXT("lame"), BS_SAMPLE("Lame affûtée", "Honed Blade"), TEXT("commun"), BS_SAMPLE("+12 % de dégâts", "+12% damage"), TEXT("../../unreal/BestSlayer/Data/cards/emblem_lame_affutee.png")),
			Pick(TEXT("aimant"), BS_SAMPLE("Aimant de récolte", "Harvest Magnet"), TEXT("rare"), BS_SAMPLE("Ramasse l'or de plus loin", "Picks up gold from farther away"), TEXT("../../unreal/BestSlayer/Data/cards/emblem_aimant_rouille.png")),
			Pick(TEXT("arc"), BS_SAMPLE("Arc de foudre", "Lightning Arc"), TEXT("legendaire"), BS_SAMPLE("Le finisher frappe trois ennemis proches", "The finisher hits three nearby enemies"), TEXT("../../unreal/BestSlayer/Data/cards/emblem_gant_surcharge.png"), false, TEXT("chain_lightning")),
			Pick(TEXT("moulinet"), BS_SAMPLE("Moulinet élargi", "Wider Whirl"), TEXT("epique"), BS_SAMPLE("Le Moulinet touche 25 % plus loin.", "Whirl reaches 25% farther."), TEXT("../../unreal/BestSlayer/Data/cards/emblem_tempete_elargie.png"), true),
			Pick(TEXT("rappel"), BS_SAMPLE("Rappel vif", "Swift Recall"), TEXT("rare"), BS_SAMPLE("La lame revient plus vite et recharge la percée.", "The blade returns faster and recharges the thrust."), TEXT("../../unreal/BestSlayer/Data/cards/emblem_boomerang_jumeau.png"), true)};
	}
	inline FBSMenuRun Run()
	{
		FBSMenuRun R;
		R.Hero = TEXT("fantassin");
		R.Level = 7;
		R.Wave = 2;
		R.FinalWave = 3;
		R.Time = 312.f;
		R.Health = 84.f;
		R.MaxHealth = 120.f;
		R.Headline = {{BS_TR("Dégâts"), BS_SAMPLE("×1,12", "×1.12"), 1}, {BS_TR("Vitesse de déplacement"), TEXT("7 m/s"), 0}, {BS_TR("Recharge de compétence"), BS_SAMPLE("2,87 s", "2.87 s"), 1}};
		R.Mutators = {{BS_TR("Gravité Lunaire"), BS_TR("Sauts et dash plus longs, chutes lentes."), FBSMenuColor::Hex(0xBE8CFF), TEXT("../../unreal/BestSlayer/Data/cards/emblem_mut_gravite_lunaire.png")}};
		R.Kills = 96;
		R.Dealt = 18432;
		R.Picked = Loot();
		return R;
	}
	inline FBSMenuEndRun End(bool bWon)
	{
		FBSMenuEndRun E;
		E.bWon = bWon;
		E.Boss = TEXT("Le Contremaître");
		E.Cause = bWon ? FString() : FString(BS_SAMPLE("Tombé face au Contremaître", "Fell to the Foreman"));
		E.Hero = TEXT("fantassin");
		E.Map = TEXT("fonderie");
		E.Wave = 3;
		E.FinalWave = 3;
		E.Level = 9;
		E.Time = 642.f;
		E.Kills = 143;
		E.Damage = 48210;
		E.ByTag = {{TEXT("attack_1"), 14000}, {TEXT("finisher"), 11800}, {TEXT("dash_attack"), 9200}, {TEXT("plunge"), 6100}, {TEXT("moulinet"), 5110}, {TEXT("chain_lightning"), 2000}};
		E.Picked = Loot();
		E.Mastery.bKnown = true;
		E.Mastery.Gained = bWon ? 70 : 40;
		E.Mastery.PmBefore = 610;
		E.Mastery.Record = {!bWon, bWon, bWon ? 642.f : 311.f, 1.f};
		if (bWon && Slice().Objectives.Num() > 0)
		{
			E.Mastery.Done.Add(Slice().Objectives[0]);
		}
		return E;
	}

	/** Fait passer le temps à 60 images par seconde. */
	inline void Wait(FBSMenuScreen& S, float Seconds)
	{
		for (int32 I = 0; I < FMath::CeilToInt(Seconds * 60.f); ++I)
		{
			S.Tick(1.f / 60.f);
		}
	}

	/** Défauts de mise en page de l'écran posé : texte trop petit, hors de l'écran ou coupé par « … », image absente. */
	inline FString Flaws(const FRecorder& R)
	{
		for (const FRecorder::FLine& L : R.Lines)
		{
			if (L.Px < 17.99f)
			{
				return FString(TEXT("trop petit : ")) + L.Text;
			}
			if (L.X < 0.f || L.X + L.W > R.Width() + 0.5f)
			{
				return FString(TEXT("hors écran : ")) + L.Text;
			}
#if defined(BS_CLOUD_TESTS)
			// Attentes écrites avec « … » dans fr.po : pas une coupure
			const bool bWaiting = L.Text == Full().T(TEXT("lobby.state.choosing")) || L.Text == Full().T(TEXT("net.status.loading")) || L.Text == BS_TR("Lancement…") || L.Text == BS_TR("Retour à l'accueil…") || L.Text.StartsWith(TEXT("Connexion à"));
			if (L.Text.EndsWith(TEXT("…")) && !bWaiting)
			{
				return FString(TEXT("coupé : ")) + L.Text;
			}
#endif
			// Une clé brute (« pause.resume ») à l'écran : texte manquant dans fr.po
			if (L.Text.Contains(TEXT(".")) && !L.Text.Contains(TEXT(" ")) && !L.Text.EndsWith(TEXT(".")) && !L.Text.Contains(TEXT(":")) && L.Text.Len() > 8)
			{
				return FString(TEXT("clé sans texte : ")) + L.Text;
			}
		}
		return R.MissingImages.Num() > 0 ? FString(TEXT("image absente : ")) + R.MissingImages[0] : FString();
	}

	/** Pause : ouvre « Quitter… », où sont rangées les sorties. */
	inline void OpenExits(FBSMenuPause& Pause)
	{
		for (int32 I = 0; I < 12 && Pause.GetPage().FocusId() != FString(TEXT("leave")); ++I) { Pause.Input(EBSMenuInput::Down); }
		Pause.Input(EBSMenuInput::Accept);
	}

	inline FString PaintFlaws(FBSMenuScreen& S, const char* Name, float Width = 1920.f)
	{
		FRecorder R(Width);
		S.Paint(R);
		R.Save(Name);
		FString Flaw = Flaws(R);
		if (Flaw.IsEmpty())
		{
			// Le même écran, textes réglés à 150 % : rien de coupé, rien hors de l'écran, et les petits textes ont grandi
			const FBSComfort Was = BSComfort::Get();
			FBSComfort Now = Was;
			Now.TextScale = BSComfort::TextMax;
			BSComfort::Set(Now);
			S.Resize(Width);
			FRecorder Far(Width);
			S.Paint(Far);
			BSComfort::Set(Was);
			S.Resize(Width);
			Far.Save(TCHAR_TO_UTF8(*(FString(Name) + FString(TEXT("_150")))));
			Flaw = Flaws(Far);
			const auto Mean = [](const FRecorder& One)
			{
				float Sum = 0.f;
				for (const FRecorder::FLine& L : One.Lines) { Sum += L.Px / static_cast<float>(One.Lines.Num()); }
				return Sum;
			};
			if (!Flaw.IsEmpty()) { Flaw = FString(TEXT("à 150 %, ")) + Flaw; }
			else if (R.Lines.Num() > 0 && Mean(Far) < Mean(R) * 1.03f) { Flaw = FString(TEXT("les textes ne grandissent pas")); }
		}
#if defined(BS_CLOUD_TESTS)
		if (!Flaw.IsEmpty())
		{
			std::printf("  %s : %s\n", Name, *Flaw);
		}
#endif
		return Flaw;
	}
}

BS_TEST(FBSMenusTextsTest, "BestSlayer.Menus.Textes")
{
	FBSMenuTexts T;
	FBSMenuTexts Quotes;
	Quotes.ParsePo(FString(TEXT("msgid \"a.b\"\nmsgstr \"L'arme de l’hôte\"\n")));
	BS_TRUE("une seule sorte d'apostrophe à l'écran", Quotes.Get(TEXT("a.b")) == FString(TEXT("L’arme de l’hôte")));
	T.ParsePo(FString(TEXT("msgid \"\"\nmsgstr \"entête\"\n\nmsgid \"a.b\"\nmsgstr \"Vague %d sur %d\"\n\nmsgid \"a.long\"\nmsgstr \"\"\n\"Une \"\n\"suite\"\n\nmsgid \"Mot simple\"\nmsgstr \"x\"\n")));
	BS_EQ("entrées à points", T.Num(), 2);
	BS_TRUE("arguments", T.Format(TEXT("a.b"), {TEXT("2"), TEXT("3")}) == FString(TEXT("Vague 2 sur 3")));
	BS_TRUE("msgstr sur plusieurs lignes", T.Get(TEXT("a.long")) == FString(TEXT("Une suite")));
	BS_TRUE("clé absente rendue telle quelle", T.Get(TEXT("z.z")) == FString(TEXT("z.z")));
	BS_TRUE("milliers", BSMenuFormat::GroupDigits(294271) == FString(TEXT("294\u00A0271")));
	BS_TRUE("horloge", BSMenuFormat::Clock(754.f) == FString(TEXT("12:34")));
	BS_TRUE("horloge avec heures", BSMenuFormat::Clock(3723.f) == FString(TEXT("1:02:03")));
	BS_TRUE("part minuscule", BSMenuFormat::Share(0.002f).StartsWith(TEXT("<")));
	BS_TRUE("majuscules accentuées", BSMenuFormat::Upper(TEXT("Le Contremaître")) == FString(TEXT("LE CONTREMAÎTRE")));
	BS_PASS;
}

BS_TEST(FBSMenusCatalogTest, "BestSlayer.Menus.Catalogue")
{
	using namespace BSMenusTestUtil;
	FBSMenuCatalog C;
	TArray<FString> Errors;
	BS_TRUE("catalogue construit", BSMenuCatalog::Build(LoadFiles(), FBSMenuAvailability(), C, Errors));
	BS_EQ("aucune erreur", Errors.Num(), 0);
	BS_EQ("quatre héros", C.Heroes.Num(), 4);
	for (const FBSMenuHero& H : C.Heroes)
	{
		BS_FALSE("nom", H.Name.IsEmpty());
		BS_FALSE("rôle", H.Role.IsEmpty());
		BS_TRUE("illustration", H.Art.Len() > 0);
		BS_TRUE("kit", H.Kit.Num() >= 4);
		BS_TRUE("combos", H.Combos.Num() > 0);
		BS_FALSE("jouable", H.bLocked);
	}
#if defined(BS_CLOUD_TESTS)
	// La fiche dit ce que le héros fait vraiment : aucun pouvoir actif annoncé « à venir », et ses chiffres viennent des réglages
	{
		const auto Rule = [](const char* Hero, const char* Key)
		{
			for (const BSMenuFixture::FEntry& E : BSMenuFixture::Files().at(std::string("regles/") + Hero + ".json"))
			{
				if (std::string(E.Key) == Key) { return E.Number; }
			}
			return -1.f;
		};
		const auto Told = [&C](const TCHAR* Hero, const TCHAR* Piece) { return C.T(FString(TEXT("hero.")) + Hero + TEXT(".") + Piece); };
		for (const FString& Id : BSMenuCatalog::HeroIds())
		{
			for (const TCHAR* Piece : {TEXT("attack"), TEXT("skill"), TEXT("passive"), TEXT("ultimate")})
			{
				const FString Line = Told(*Id, Piece);
				BS_FALSE("pouvoir actif jamais dit « à venir »", Line.Contains(TEXT("venir :")) || Line.Contains(TEXT("pas encore")) || Line.Contains(TEXT("Coming soon")) || Line.Contains(TEXT("not in the game")));
			}
		}
		const auto Says = [&Rule, &Told](const TCHAR* Hero, const TCHAR* Piece, const char* Key, float Scale, const TCHAR* Before)
		{
			return Told(Hero, Piece).Contains(FString(Before) + FString::FromInt(FMath::RoundToInt(Rule(Hero, Key) * Scale)));
		};
		BS_TRUE("Sévère : braises au plus", Says(TEXT("severe"), TEXT("passive"), "passive.braise.max_stacks", 1.f, TEXT(" ")));
		BS_TRUE("Sévère : dégâts par braise", Says(TEXT("severe"), TEXT("passive"), "passive.braise.damage_per_stack", 1.f, TEXT("+")));
		BS_TRUE("Sévère : pulsations du Sceau", Says(TEXT("severe"), TEXT("skill"), "skill.pulses", 1.f, TEXT(" ")));
		BS_TRUE("Brèche : dégâts tirés de l'armure", Says(TEXT("breche"), TEXT("passive"), "passive.armor_damage_cap", 100.f, TEXT("+")));
		BS_TRUE("Demain-9 : appuis de l'ultime", Told(TEXT("demain_9"), TEXT("ultimate")).StartsWith(FString::FromInt(FMath::RoundToInt(Rule("demain_9", "ultimate.strikes")))));
	}
#endif
	BS_TRUE("cartes", C.Maps.Num() >= 2);
	bool bTime = false;
	for (int32 I = 0; I < C.Maps.Num(); ++I)
	{
		for (int32 J = 0; J < I; ++J) { BS_TRUE("deux cartes, deux noms", !(C.Maps[I].Label == C.Maps[J].Label)); }
		bTime = bTime || C.Maps[I].Label == FString(TEXT("Cour des Astres · jour"));
	}
	BS_TRUE("l'heure distingue les deux Cours", bTime);
	BS_TRUE("difficultés", C.Difficulties.Num() >= 3);
	BS_TRUE("crédits", C.Credits.Num() > 0);
	BS_TRUE("rang 0", C.RankFor(0) == 0);
	BS_TRUE("rang 1 à 100 PM", C.RankFor(100) == 1 && C.RankFor(99) == 0);
	// Partie courte : seul ce qui existe dans Unreal est ouvert
	const FBSMenuCatalog& S = Slice();
	BS_FALSE("Fantassin jouable", S.Hero(TEXT("fantassin"))->bLocked);
	BS_TRUE("Sévère verrouillée", S.Hero(TEXT("severe"))->bLocked);
	BS_FALSE("motif du verrou", S.Hero(TEXT("severe"))->LockText.IsEmpty());
	BS_FALSE("La Fonderie ouverte", S.Map(TEXT("fonderie"))->bLocked);
	BS_PASS;
}

BS_TEST(FBSMenusTravelTest, "BestSlayer.Menus.Lancement")
{
	using namespace BSMenusTestUtil;
	// Partie complète : quatre héros, deux modes, les arènes construites dans Unreal
	FBSMenuCatalog Full;
	TArray<FString> Errors;
	const TArray<FString> Maps = {FString(TEXT("fonderie")), FString(TEXT("radome"))};
	BS_TRUE("catalogue complet", BSMenuCatalog::Build(LoadFiles(), BSMenuCatalog::FullGame(Maps), Full, Errors));
	for (const FBSMenuHero& H : Full.Heroes)
	{
		BS_FALSE("héros ouvert", H.bLocked);
	}
	BS_FALSE("Radôme ouvert", Full.Map(TEXT("radome"))->bLocked);
	BS_TRUE("Cour verrouillée", Full.Map(TEXT("cour"))->bLocked);
	FBSMenuCatalog WithCour;
	const TArray<FString> CourMaps = {FString(TEXT("cour")), FString(TEXT("cour_jour")), FString(TEXT("fonderie"))};
	BS_TRUE("catalogue avec la Cour", BSMenuCatalog::Build(LoadFiles(), BSMenuCatalog::FullGame(CourMaps), WithCour, Errors));
	BS_FALSE("Cour ouverte", WithCour.Map(TEXT("cour"))->bLocked);
	BS_FALSE("Cour de jour ouverte", WithCour.Map(TEXT("cour_jour"))->bLocked);
	// L'accueil retombe sur une arène ouverte et un mode de la partie complète, même après une partie courte
	FBSMenuProfile Last;
	Last.Last.Hero = TEXT("severe");
	Last.Last.Mode = TEXT("mini");
	Last.Last.Map = TEXT("cour");
	const FBSMenuHome Home(Full, Last);
	BS_TRUE("dernier héros gardé", Home.GetLaunch().Hero == FString(TEXT("severe")));
	BS_TRUE("arène ouverte", Maps.Contains(Home.GetLaunch().Map));
	BS_TRUE("mode du jeu", Home.GetLaunch().Mode == FString(TEXT("complete")));

	// L'accueil propose l'observatoire, comme Godot, sauf dans la partie courte
	FBSMenuHome CourtHome(Full, Last);
	CourtHome.Resize(1920.f);
	BS_TRUE("entrée de l'observatoire", CourtHome.GetPage().Find(TEXT("court")) != nullptr);
	FBSMenuAvailability Published = BSMenuCatalog::FullGame(Maps);
	BSMenuCatalog::HideTestEntries(Published);
	FBSMenuCatalog Store;
	BS_TRUE("catalogue publié", BSMenuCatalog::Build(LoadFiles(), Published, Store, Errors));
	FBSMenuHome StoreHome(Store, Last);
	StoreHome.Resize(1920.f);
	BS_TRUE("version publiée : ni observatoire ni Entraînement", StoreHome.GetPage().Find(TEXT("court")) == nullptr && StoreHome.GetPage().Find(TEXT("practice")) == nullptr);
	BS_TRUE("absente de la partie courte", BSMenuCatalog::ShortRun(3).HiddenEntries.Contains(TEXT("court")));
	BS_TRUE("adresse de l'observatoire", BSMenuTravel::CourtOptions(TEXT("severe"))
		== FString(TEXT("game=/Script/BestSlayer.BSPracticeGameMode?BSHero=severe?BSMap=astres_morts?BSBoss=astrarique")));

	FBSMenuLaunch L;
	L.Hero = TEXT("severe");
	L.Map = TEXT("radome");
	L.Mode = TEXT("tranche");
	L.Difficulty = TEXT("normal");
	BS_TRUE("adresse de la partie", BSMenuTravel::Options(L)
		== FString(TEXT("game=/Script/BestSlayer.BSMatchGameMode?BSHero=severe?BSMode=tranche?BSMap=radome?BSDifficulty=normal")));
	L.Seed = 42;
	BS_TRUE("graine écrite", BSMenuTravel::Options(L).EndsWith(FString(TEXT("?BSSeed=")) + FString::FromInt(BSMenuSeed::ToRunSeed(42))));
	const FString Resumed = BSMenuTravel::ResumeOptions(L);
	BS_TRUE("reprise : la graine vient de la partie", Resumed.EndsWith(TEXT("?BSResume=1")) && !Resumed.Contains(TEXT("BSSeed")) && Resumed.Contains(TEXT("BSHero=severe?")));
	L.Mode = TEXT("mini");
	BS_TRUE("partie courte : son mode de jeu, sans option", BSMenuTravel::Options(L) == FString(TEXT("game=/Script/BestSlayer.BSGameMode")));
	BS_PASS;
}

#ifdef BS_CLOUD_TESTS
BS_TEST(FBSMenusRecordEnglishTest, "BestSlayer.Menus.RecordParLongueurEnAnglais")
{
	const BSLangueProbe::FTongue Mine(EBSLangue::En);
	BS_TRUE("nouveau, courte", BSMenuEndModel::RecordText({true, true, 311.f, 1.f}) == FString(TEXT("New best time in a short run")));
	BS_TRUE("nouveau, complète", BSMenuEndModel::RecordText({false, true, 724.f, 1.f}) == FString(TEXT("New best time in a full run")));
	BS_TRUE("à battre, courte", BSMenuEndModel::RecordText({true, false, 311.f, 1.f}) == FString(TEXT("Best time in a short run: 5:11")));
	BS_TRUE("à battre, complète", BSMenuEndModel::RecordText({false, false, 724.f, 1.f}) == FString(TEXT("Best time in a full run: 12:04")));
	BS_PASS;
}
#endif

BS_TEST(FBSMenusSeedTest, "BestSlayer.Menus.Graine")
{
	BS_TRUE("vide = au hasard", BSMenuSeed::Parse(TEXT("  ")).bOk && BSMenuSeed::Parse(TEXT("")).Master == 0);
	const int64 Values[] = {1, 42, 20261108, 1234567890123LL, -7};
	for (const int64 V : Values)
	{
		const FBSMenuSeedResult R = BSMenuSeed::Parse(BSMenuSeed::Encode(V));
		BS_TRUE("aller-retour", R.bOk && R.Master == V);
	}
	// Mêmes codes que le jeu Godot (tests/unit/rng/fixtures/seed_codes.json)
	BS_TRUE("code de 0", BSMenuSeed::Encode(0) == FString(TEXT("BS-00000-00000-000N")));
	BS_TRUE("code de 1", BSMenuSeed::Encode(1) == FString(TEXT("BS-00000-00000-001F")));
	BS_TRUE("code de -1", BSMenuSeed::Encode(-1) == FString(TEXT("BS-FZZZZ-ZZZZZ-ZZZ2")));
	BS_TRUE("code de 0x0123456789ABCDEF", BSMenuSeed::Encode(0x0123456789ABCDEFLL) == FString(TEXT("BS-028T5-CY4TQ-KFFN")));
	// Un caractère changé : refusé, jamais une autre partie en silence
	const FString Code = BSMenuSeed::Encode(20261108);
	const FString Bad = Code.Mid(0, 3) + FString(Code.Mid(3, 1) == FString(TEXT("7")) ? TEXT("8") : TEXT("7")) + Code.Mid(4, 64);
	BS_FALSE("code abîmé refusé", BSMenuSeed::Parse(Bad).bOk);
	BS_TRUE("mot libre : même mot, même graine", BSMenuSeed::Parse(TEXT("volcan")).Master == BSMenuSeed::Parse(TEXT("volcan")).Master && BSMenuSeed::Parse(TEXT("volcan")).Master != 0);
	BS_TRUE("graine de partie jamais nulle", BSMenuSeed::ToRunSeed(0) != 0 && BSMenuSeed::ToRunSeed(int64(1) << 32) != 0);
	BS_PASS;
}

BS_TEST(FBSMenusNavigationTest, "BestSlayer.Menus.Navigation")
{
	auto Make = [](const TCHAR* Id, float X, float Y)
	{
		FBSMenuItem I;
		I.Id = Id;
		I.Rect = {X, Y, 100.f, 40.f};
		return I;
	};
	FBSMenuPage P;
	P.Set({Make(TEXT("a"), 0.f, 0.f), Make(TEXT("b"), 0.f, 60.f), Make(TEXT("c"), 200.f, 60.f)}, TEXT("a"));
	BS_TRUE("bas", P.Move(EBSMenuInput::Down) && P.FocusId() == FString(TEXT("b")));
	BS_TRUE("droite", P.Move(EBSMenuInput::Right) && P.FocusId() == FString(TEXT("c")));
	BS_FALSE("rien plus à droite", P.Move(EBSMenuInput::Right));
	BS_TRUE("gauche", P.Move(EBSMenuInput::Left) && P.FocusId() == FString(TEXT("b")));
	BS_TRUE("reboucle en bas", P.Move(EBSMenuInput::Down) && P.FocusId() == FString(TEXT("a")));
	P.SetFocus(TEXT("c"));
	P.Set({Make(TEXT("a"), 0.f, 0.f), Make(TEXT("c"), 0.f, 60.f)}, TEXT("a"));
	BS_TRUE("focus gardé après reconstruction", P.FocusId() == FString(TEXT("c")));
	BS_EQ("sous le pointeur", P.At({50.f, 80.f}), 1);
	BS_EQ("dans le vide", P.At({500.f, 80.f}), -1);
	BS_PASS;
}

BS_TEST(FBSMenusHomeTest, "BestSlayer.Menus.Accueil")
{
	using namespace BSMenusTestUtil;
	for (const float W : {1440.f, 1920.f, 2520.f})
	{
		FBSMenuHome Home(Slice(), Profile());
		Home.Resize(W);
		Wait(Home, 2.f);
		BS_TRUE("accueil lisible", PaintFlaws(Home, W < 1500.f ? "accueil_4_3" : (W > 2000.f ? "accueil_21_9" : "accueil"), W).IsEmpty());
		Home.Input(EBSMenuInput::Accept);
		BS_TRUE("Jouer ouvre le choix du héros", Home.GetPhase() == EBSMenuHomePhase::Hero);
		Wait(Home, 1.f);
		BS_TRUE("choix du héros lisible", PaintFlaws(Home, W < 1500.f ? "heros_4_3" : (W > 2000.f ? "heros_21_9" : "heros"), W).IsEmpty());
		Home.Input(EBSMenuInput::Accept);
		BS_TRUE("puis les réglages", Home.GetPhase() == EBSMenuHomePhase::Setup);
		Wait(Home, 1.f);
		BS_TRUE("réglages lisibles", PaintFlaws(Home, W < 1500.f ? "reglages_4_3" : (W > 2000.f ? "reglages_21_9" : "reglages"), W).IsEmpty());
		BS_TRUE("le focus attend sur Lancer", Home.GetPage().FocusId() == FString(TEXT("launch")));
		Home.Input(EBSMenuInput::Accept);
		BS_FALSE("fondu avant le lancement", Home.HasEvent(TEXT("launch")));
		Wait(Home, 1.f);
		BS_TRUE("partie lancée", Home.HasEvent(TEXT("launch")));
		BS_TRUE("avec le Fantassin sur La Fonderie", Home.GetLaunch().Hero == FString(TEXT("fantassin")) && Home.GetLaunch().Map == FString(TEXT("fonderie")));
	}
	// Une partie suspendue n'est jamais écrasée d'un appui distrait
	FBSMenuProfile Kept = Profile();
	Kept.Suspended = BS_TR("Le Fantassin Consumé") + TEXT("  ·  ") + BS_SAY("niveau %d", 14) + TEXT("  ·  ") + BS_SAY("vague %d", 12);
	Kept.SuspendedMap = TEXT("fonderie");
	Kept.SuspendedDifficulty = TEXT("difficile");
	FBSMenuHome Back(Slice(), Kept);
	Back.Resize(1920.f);
	Wait(Back, 2.f);
	BS_TRUE("la reprise passe devant", Back.GetPage().FocusId() == FString(TEXT("resume")));
	BS_TRUE("accueil avec reprise lisible", PaintFlaws(Back, "accueil_reprise").IsEmpty());
	Back.Input(EBSMenuInput::Accept);
	Wait(Back, 1.f);
	BS_TRUE("reprise demandée", Back.HasEvent(TEXT("resume")));
	{
		// Partie d'une ancienne version : expliquée sans clic, ni proposée ni confirmée
		FBSMenuProfile Old = Kept;
		Old.SuspendedWhy = BS_TR("Jeu mis à jour : perdue, sans abandon compté");
		FBSMenuHome Stale(Slice(), Old);
		Stale.Resize(1920.f);
		Wait(Stale, 2.f);
		BS_TRUE("jouer passe devant", Stale.GetPage().FocusId() == FString(TEXT("play")) && !Stale.GetPage().Find(TEXT("resume"))->bEnabled);
		BS_TRUE("accueil périmé lisible", PaintFlaws(Stale, "accueil_reprise_perimee").IsEmpty());
		Old.SuspendedWhy = BS_TR("Fichier abîmé : perdue, comptée en abandon");
		FBSMenuHome Broken(Slice(), Old);
		Broken.Resize(1920.f);
		Wait(Broken, 2.f);
		BS_TRUE("fichier abîmé lisible", PaintFlaws(Broken, "accueil_reprise_abimee").IsEmpty());
	}
	FBSMenuHome Warn(Slice(), Kept, EBSMenuHomePhase::Hero);
	Warn.Resize(1920.f);
	Wait(Warn, 0.5f);
	Warn.Input(EBSMenuInput::Accept);
	Wait(Warn, 0.8f);
	Warn.Input(EBSMenuInput::Accept);
	BS_TRUE("confirmation ouverte", Warn.GetConfirm().bOpen);
	Wait(Warn, 0.5f);
	BS_TRUE("confirmation lisible", PaintFlaws(Warn, "confirmation").IsEmpty());
	Warn.Input(EBSMenuInput::Accept);
	Wait(Warn, 1.f);
	BS_FALSE("un appui distrait ne lance rien", Warn.HasEvent(TEXT("launch")));
	// Première visite : les sous-titres de sons se proposent dès l'accueil, puis disparaissent avec la première partie
	FBSMenuProfile First = Profile();
	BS_TRUE("rien à proposer à un habitué", FBSMenuHome(Slice(), First).GetPage().Find(TEXT("captions")) == nullptr);
	First.bOfferCaptions = true;
	FBSMenuHome Offer(Slice(), First);
	Offer.Resize(1920.f);
	Offer.StartOn(TEXT("captions"));
	Wait(Offer, 0.5f);
	const FBSMenuItem* Say = Offer.GetPage().Find(TEXT("captions"));
	BS_TRUE("proposés, éteints", Say != nullptr && Say->Label.EndsWith(TEXT("non")));
	BS_TRUE("accueil lisible avec la proposition", PaintFlaws(Offer, "accueil, sous-titres proposés").IsEmpty());
	for (int32 I = 0; I < 12 && Offer.GetPage().FocusId() != FString(TEXT("captions")); ++I) { Offer.Input(EBSMenuInput::Down); }
	Offer.Input(EBSMenuInput::Accept);
	BS_TRUE("un appui les allume", Offer.HasEvent(TEXT("captions")) && Offer.GetPage().Find(TEXT("captions"))->Label.EndsWith(TEXT("oui")));
	BS_TRUE("sans perdre sa place", Offer.GetPage().FocusId() == FString(TEXT("captions")));
	// Retour à l'accueil : le focus revient sur Jouer, un Retour de plus ne quitte pas le jeu
	FBSMenuHome Main(Slice(), Profile());
	Main.Resize(1920.f);
	Main.Input(EBSMenuInput::Accept);
	Main.Input(EBSMenuInput::Back);
	BS_TRUE("retour sur Jouer", Main.GetPhase() == EBSMenuHomePhase::Main && Main.GetPage().FocusId() == FString(TEXT("play")));
	Main.Input(EBSMenuInput::Back);
	BS_FALSE("ne quitte pas", Main.HasEvent(TEXT("quit")));
	BS_PASS;
}

BS_TEST(FBSMenusVersusTest, "BestSlayer.Menus.Debordement")
{
	using namespace BSMenusTestUtil;
	const FString Versus(TEXT("versus"));
	const FString Rule = Full().T(TEXT("menu.debordement_hint"));
	const auto Says = [&Rule](const FBSMenuHome& Home, float W)
	{
		FRecorder Drawn(W);
		Home.Paint(Drawn);
		for (const FRecorder::FLine& L : Drawn.Lines)
		{
			if (L.Text == Rule) { return true; }
		}
		return false;
	};
	for (const float W : {1440.f, 1920.f, 2520.f})
	{
		// Clavier et manette : juste sous « Lancer une partie », au même rang ; la règle se lit avant d'entrer
		for (const bool bPad : {false, true})
		{
			FBSMenuHome Home(Full(), Profile());
			Home.Env.bPad = bPad;
			Home.Resize(W);
			Wait(Home, 2.f);
			const FBSMenuItem* Row = Home.GetPage().Find(Versus);
			BS_TRUE("entrée présente", Row != nullptr);
			BS_TRUE("rang d'une entrée principale", Row->Kind == EBSMenuItemKind::Entry && Row->Rect.H == Home.GetPage().Find(TEXT("play"))->Rect.H);
			BS_FALSE("règle tue ailleurs", Says(Home, W));
			Home.Input(EBSMenuInput::Down);
			BS_TRUE("un cran sous Lancer", Home.GetPage().FocusId() == Versus);
			Wait(Home, 0.5f);
			BS_TRUE("règle dite", Says(Home, W));
			BS_TRUE("écran lisible", PaintFlaws(Home, W < 1500.f ? "accueil_debordement_4_3" : (W > 2000.f ? "accueil_debordement_21_9" : (bPad ? "accueil_debordement_manette" : "accueil_debordement")), W).IsEmpty());
			Home.Input(EBSMenuInput::Accept);
			BS_TRUE("salon demandé, une fois", Home.Events.Num() == 1 && Home.HasEvent(Versus));
			BS_TRUE("sans choix de héros solo", Home.GetPhase() == EBSMenuHomePhase::Main);
			Home.Input(EBSMenuInput::Up);
			BS_TRUE("retour sur Lancer", Home.GetPage().FocusId() == FString(TEXT("play")));
		}
		// Souris : survol puis clic
		FBSMenuHome Mouse(Full(), Profile());
		Mouse.Resize(W);
		Wait(Mouse, 2.f);
		Mouse.PointerMove({4.f, 4.f});
		const FBSMenuRect R = Mouse.GetPage().Find(Versus)->Rect;
		const FBSMenuPoint Middle{R.X + R.W * 0.5f, R.Y + R.H * 0.5f};
		Mouse.PointerMove(Middle);
		BS_TRUE("survol", Mouse.GetPage().FocusId() == Versus && Says(Mouse, W));
		Mouse.PointerDown(Middle);
		BS_TRUE("clic", Mouse.Events.Num() == 1 && Mouse.HasEvent(Versus));
	}
	// Retour du salon : le focus est là où le joueur l'avait laissé, même avec une partie suspendue ou un premier profil
	FBSMenuProfile Kept = Profile();
	Kept.Suspended = BS_TR("Le Fantassin Consumé") + TEXT("  ·  ") + BS_SAY("niveau %d", 14) + TEXT("  ·  ") + BS_SAY("vague %d", 12);
	Kept.SuspendedMap = TEXT("fonderie");
	Kept.SuspendedDifficulty = TEXT("difficile");
	for (const FBSMenuProfile& P : {Profile(), Kept, FBSMenuProfile()})
	{
		FBSMenuHome Back(Full(), P);
		Back.StartOn(Versus);
		Back.Resize(1920.f);
		BS_TRUE("retour sur le Débordement", Back.GetPage().FocusId() == Versus);
		Wait(Back, 2.f);
		BS_TRUE("toutes les entrées tiennent", PaintFlaws(Back, P.Suspended.IsEmpty() ? "accueil_debordement_retour" : "accueil_debordement_reprise").IsEmpty());
		Back.Input(EBSMenuInput::Up);
		Back.Resize(1440.f);
		BS_FALSE("le focus de retour ne sert qu'une fois", Back.GetPage().FocusId() == Versus);
	}
	// Partie courte : pas d'entrée, et un focus demandé qui n'existe pas est ignoré
	FBSMenuHome Short(Slice(), Profile());
	Short.StartOn(Versus);
	Short.Resize(1920.f);
	BS_TRUE("cachée dans la partie courte", Short.GetPage().Find(Versus) == nullptr && Short.GetPage().FocusId() == FString(TEXT("play")));
	BS_TRUE("adresse du mode", BSMenuTravel::VersusOptions() == FString(TEXT("game=/Script/BestSlayer.BSPvpGameMode")));
	BS_PASS;
}

BS_TEST(FBSMenusHeroesTest, "BestSlayer.Menus.Roster")
{
	using namespace BSMenusTestUtil;
	const char* Names[] = {"roster_1", "roster_2", "roster_3", "roster_4"};
	FBSMenuHome Home(Full(), Profile(), EBSMenuHomePhase::Hero);
	Home.Resize(1920.f);
	for (int32 I = 0; I < Full().Heroes.Num(); ++I)
	{
		Wait(Home, 1.f);
		BS_TRUE("fiche du héros entière", PaintFlaws(Home, Names[I]).IsEmpty());
		Home.Input(EBSMenuInput::Down);
	}
	// 4:3, 16:10 : le portrait tient entre la liste et la fiche, sans passer sous un texte ni un bord de carte
	for (const float W : {1440.f, 1600.f, 1728.f, 1920.f})
	{
		FBSMenuHome Narrow(Full(), Profile(), EBSMenuHomePhase::Hero);
		Narrow.Resize(W);
		for (int32 I = 0; I < Full().Heroes.Num(); ++I)
		{
			Wait(Narrow, 1.f);
			FRecorder R(W);
			Narrow.Paint(R);
			if (W < 1500.f) { R.Save(I == 0 ? "roster_4_3_1" : (I == 1 ? "roster_4_3_2" : (I == 2 ? "roster_4_3_3" : "roster_4_3_4"))); }
			if (W > 1700.f && W < 1800.f && I == 0) { R.Save("roster_16_10"); }
			BS_TRUE("fiche entière en écran étroit", Flaws(R).IsEmpty());
			float List = 0.f;
			for (const FBSMenuItem& It : Narrow.GetPage().Items)
			{
				if (It.Id.StartsWith(TEXT("hero:"))) { List = FMath::Max(List, It.Rect.Right()); }
			}
			const FRecorder::FPicture& P = R.Pictures[0];
			const float Feather = 0.09f * P.Rect.W;
			BS_TRUE("portrait à droite de la liste", P.Rect.X + Feather >= List - 0.5f);
			BS_TRUE("portrait à gauche des textes de la fiche", P.Rect.Right() - Feather <= Narrow.GetPage().Find(TEXT("choose"))->Rect.X + 0.5f);
			BS_TRUE("portrait encore grand", P.Rect.H > 700.f);
			Narrow.Input(EBSMenuInput::Down);
		}
	}
	Home.Input(EBSMenuInput::Back);
	BS_TRUE("ouvert depuis le hub : Retour ferme", Home.HasEvent(TEXT("close")));
	// Un héros verrouillé se regarde mais ne se choisit pas
	FBSMenuHome Locked(Slice(), Profile(), EBSMenuHomePhase::Hero);
	Locked.Resize(1920.f);
	Wait(Locked, 0.5f);
	Locked.Input(EBSMenuInput::Down);
	Wait(Locked, 0.6f);
	BS_TRUE("verrou lisible", PaintFlaws(Locked, "heros_verrouille").IsEmpty());
	Locked.Input(EBSMenuInput::Accept);
	BS_TRUE("choix refusé", Locked.GetPhase() == EBSMenuHomePhase::Hero);
	BS_TRUE("son de refus", Locked.Sounds.Contains(EBSMenuSound::Refuse));
	BS_PASS;
}

BS_TEST(FBSMenusPassageTest, "BestSlayer.Menus.Passage")
{
	using namespace BSMenusTestUtil;
	FBSMenuLoadTuning Tuning;
	Tuning.Load(LoadFiles().Hud);
	BS_NEAR("durée lue dans hud.json", Tuning.FadeOutS, 0.45f, 0.001f);
	const double Image = 1.0 / 60.0;
	// Une image du jeu à la fois : jamais de saut du voile, hors blocage du chargement
	const auto Play = [&](FBSMenuPassage& P, double& Now, double BlockS, float& OutJump, bool& bCard, double& OutTotal)
	{
		OutJump = 0.f;
		bCard = false;
		const double From = Now;
		float Last = 0.f;
		for (int32 I = 0; I < 3000 && P.IsActive(); ++I)
		{
			if (P.Tick(Now))
			{
				// Le jeu se bloque : un autre fil continue de dessiner avec les mêmes fonctions
				const double End = Now + BlockS;
				for (; Now < End; Now += Image) { OutJump = FMath::Max(OutJump, FMath::Abs(P.Veil(Now) - Last)); bCard |= P.CardAlpha(Now) > 0.5f; }
				P.Arrive(Now);
			}
			OutJump = FMath::Max(OutJump, FMath::Abs(P.Veil(Now) - Last));
			Last = P.Veil(Now);
			bCard |= P.CardAlpha(Now) > 0.5f;
			Now += Image;
		}
		OutTotal = Now - From;
	};
	double Now = 1000.0;
	float Jump = 0.f;
	bool bCard = false;
	double Total = 0.0;
	FBSMenuPassage Short;
	Short.Tuning = Tuning;
	Short.Start(FBSMenuLoadCard(), Now);
	Play(Short, Now, 0.6, Jump, bCard, Total);
	BS_TRUE("chargement court : un simple fondu", !Short.IsActive() && !bCard && Jump < 0.2f);
	BS_TRUE("sans attente ajoutée", Total < 0.6 + 0.2 + 0.45 + 0.2);
	FBSMenuPassage Long;
	Long.Tuning = Tuning;
	Long.Start(FBSMenuLoadCard(), Now);
	Play(Long, Now, 1.4, Jump, bCard, Total);
	BS_TRUE("plus d'une seconde : écran de chargement, lisible", !Long.IsActive() && bCard && Jump < 0.2f && Total >= 0.2 + 1.0 + 1.6);
	// Une demande pendant le départ est ignorée ; une carte qui ne s'ouvre pas rend la main
	FBSMenuPassage Lost;
	Lost.Tuning = Tuning;
	Lost.Start(FBSMenuLoadCard(), Now);
	int32 Opened = 0;
	for (int32 I = 0; I < 900; ++I)
	{
		if (I == 5) { Lost.Start(FBSMenuLoadCard(), Now); }
		Opened += Lost.Tick(Now) ? 1 : 0;
		Now += Image;
	}
	BS_EQ("ouverte une seule fois", Opened, 1);
	BS_FALSE("jamais bloqué dans le noir", Lost.IsActive());

	TArray<int32> Quick;
	for (int32 Roll = 0; Roll < Tuning.TipCount; ++Roll)
	{
		const int32 No = BSMenuLoading::QuickTip(Full().Texts, Tuning.TipCount, Roll);
#if defined(BS_CLOUD_TESTS)
		std::printf("  astuce %d : %d signes\n", No, BSMenuLoading::TipLine(Full().Texts, TEXT("tip"), No).Len());
#endif
		if (!Quick.Contains(No)) { Quick.Add(No); }
	}
	BS_TRUE("plusieurs astuces courtes", Quick.Num() >= 2);
	// La Frappe au rebond s'explique au chargement, en un coup d'œil, et aucune astuce n'affiche sa clé
	BS_EQ("astuce du rebond, tirée dès que le réglage d'Unreal l'ajoute", BSMenuLoading::QuickTip(Full().Texts, BSMenuLoading::ReboundTip, BSMenuLoading::ReboundTip - 1), BSMenuLoading::ReboundTip);
	BS_EQ("astuce du verrouillage, courte aussi", BSMenuLoading::QuickTip(Full().Texts, BSMenuLoading::LockTip, BSMenuLoading::LockTip - 1), BSMenuLoading::LockTip);
	for (int32 No = 1; No <= BSMenuLoading::LastTip; ++No)
	{
		BS_TRUE("astuce des ennemis lisible d'un coup d'œil", No < BSMenuLoading::FoeTip || BSMenuLoading::TipLine(Full().Texts, TEXT("tip"), No).Len() <= 80);
		BS_FALSE("texte, pas une clé", BSMenuLoading::TipLine(Full().Texts, TEXT("tip"), No).StartsWith(TEXT("loading.")) || BSMenuLoading::TipLine(Full().Texts, TEXT("quip"), No).StartsWith(TEXT("loading.")));
	}

	FBSMenuLaunch Launch;
	Launch.Map = Full().DefaultMap;
	Launch.Mode = Full().DefaultMode;
	Launch.Difficulty = Full().DefaultDifficulty;
	for (const float W : {1440.f, 1920.f, 2520.f})
	{
		FBSMenuPassage P;
		P.Tuning = Tuning;
		FBSMenuLoadCard Card = BSMenuLoading::ForLaunch(Full(), Launch, TEXT("severe"));
		Card.bShowNow = true;
		for (int32 First = 1; First <= Tuning.TipCount; ++First)
		{
			P = FBSMenuPassage();
			P.Tuning = Tuning;
			Card.FirstTip = First;
			P.Start(Card, 0.0);
			P.Tick(1.0);
			P.Tick(1.1);
			FRecorder R(W);
			P.Paint(R, Full().Texts, 1.2);
			if (First == 3) { R.Save(W < 1500.f ? "chargement_4_3" : (W > 2000.f ? "chargement_21_9" : "chargement")); }
			const FString Flaw = Flaws(R);
#if defined(BS_CLOUD_TESTS)
			if (!Flaw.IsEmpty()) { std::printf("  chargement %d : %s\n", First, *Flaw); }
#endif
			BS_TRUE("écran de chargement lisible", Flaw.IsEmpty() && R.HasText(Card.Title));
			for (const FRecorder::FLine& L : R.Lines) { BS_TRUE("rien sous le bas de l'écran", L.Y < 1060.f); }
		}
		// Une astuce d'ennemi amène son portrait (le compte d'astuces vient des réglages d'Unreal)
		P = FBSMenuPassage();
		P.Tuning = Tuning;
		P.Tuning.TipCount = BSMenuLoading::LastTip;
		Card.FirstTip = BSMenuLoading::FoeTip + 5;
		P.Start(Card, 0.0);
		P.Tick(1.0);
		P.Tick(1.1);
		FRecorder Foe(W);
		P.Paint(Foe, Full().Texts, 1.2);
		Foe.Save(W < 1500.f ? "chargement_ennemi_4_3" : (W > 2000.f ? "chargement_ennemi_21_9" : "chargement_ennemi"));
		BS_TRUE("l'ennemi de l'astuce est là, sans rien couvrir", Flaws(Foe).IsEmpty() && !BSMenuLoading::FoeOf(BSMenuLoading::FoeTip + 5).IsEmpty());
		// La leçon de ce qui a fini la dernière partie passe la première, puis les astuces reprennent
		Card.LastFoe = TEXT("grand_recycleur");
		P = FBSMenuPassage();
		P.Tuning = Tuning;
		P.Start(Card, 0.0);
		P.Tick(1.0);
		P.Tick(1.1);
		FRecorder Lesson(W);
		P.Paint(Lesson, Full().Texts, 1.2);
		Lesson.Save(W < 1500.f ? "chargement_lecon_4_3" : (W > 2000.f ? "chargement_lecon_21_9" : "chargement_lecon"));
		BS_TRUE("la leçon s'affiche", Flaws(Lesson).IsEmpty() && Lesson.HasText(TEXT("Le Grand Recycleur a fini ta dernière partie.")));
		float Alpha = 0.f;
		const int32 After = P.Tip(1.2 + static_cast<double>(Tuning.TipSeconds), Alpha);
		BS_TRUE("ensuite une astuce ordinaire", After >= 1 && After <= Tuning.TipCount);
		Card.LastFoe = FString();
	}
	BS_PASS;
}

namespace BSMenusTestUtil
{
	inline bool ShowsText(const FBSMenuScreen& S, const TCHAR* Text)
	{
		FRecorder R;
		S.Paint(R);
		for (const FRecorder::FLine& L : R.Lines)
		{
#ifdef BS_CLOUD_TESTS
			if (L.Text.Contains(Text)) { return true; }
#else
			if (L.Text.Contains(Text, ESearchCase::CaseSensitive)) { return true; } // « Ensemble » n'est pas « Rejouer ensemble »
#endif
		}
		return false;
	}
}

BS_TEST(FBSMenusOnlineTest, "BestSlayer.Menus.CoopEnLigne")
{
	using namespace BSMenusTestUtil;
	// Textes : arguments nommés, bilan de fin de partie, motif inconnu
	const FBSMenuTexts& Texts = Full().Texts;
	FBSMenuOnlineNotice Note;
	Note.Key = TEXT("refuse.full");
	Note.Args = {{TEXT("host"), TEXT("4")}};
	BS_TRUE("argument posé", BSMenuOnline::NoticeText(Texts, Note).Contains(TEXT("4 joueurs")));
	BS_TRUE("refus = échec", BSMenuOnline::IsFailure(Note));
	Note.Key = TEXT("notice.host_left");
	Note.Args = {{TEXT("wave"), TEXT("4")}, {TEXT("kills"), TEXT("88")}, {TEXT("pm"), TEXT("35")}};
	BS_TRUE("bilan de la partie quittée", BSMenuOnline::NoticeText(Texts, Note).Contains(TEXT("88 éliminations")));
	Note.Key = TEXT("notice.match_over");
	Note.Args = {{TEXT("result"), TEXT("won")}};
	BS_TRUE("résultat traduit", BSMenuOnline::NoticeText(Texts, Note).Contains(TEXT("victoire")));
	BS_TRUE("fin de partie : pas un échec", !BSMenuOnline::IsFailure(Note));
	Note.Key = TEXT("refuse.motif_du_futur");
	BS_TRUE("motif inconnu : phrase quand même", BSMenuOnline::NoticeText(Texts, Note).Contains(TEXT("Refusé")));
	BS_TRUE("quatre couleurs de joueur", Full().PlayerColors.Num() == 4);

	// Accueil : l'entrée n'existe que si la partie en ligne est possible
	FBSMenuHome Way(Full(), Profile());
	Way.Resize(1920.f);
	BS_TRUE("entrée de l'accueil", Way.GetPage().Find(TEXT("online")) != nullptr);
	Way.Input(EBSMenuInput::Down);
	Way.Input(EBSMenuInput::Down); // après le Débordement
	Way.Input(EBSMenuInput::Accept);
	BS_TRUE("porte demandée", Way.HasEvent(TEXT("online")));
	FBSMenuHome Alone(Slice(), Profile());
	Alone.Resize(1920.f);
	BS_TRUE("cachée dans la partie courte", Alone.GetPage().Find(TEXT("online")) == nullptr);

	// Porte : ouvrir, adresse vide, saisie, connexion, échec
	FBSMenuOnline Door(Full(), FBSMenuOnlineView());
	Door.Resize(1920.f);
	Wait(Door, 1.f);
	BS_TRUE("porte propre", PaintFlaws(Door, "coop_porte").IsEmpty());
	BS_TRUE("ouvrir d'abord", Door.GetPage().FocusId() == FString(TEXT("host")));
	Door.Input(EBSMenuInput::Accept);
	BS_TRUE("demande d'ouverture", Door.HasEvent(TEXT("online.host")));
	const int32 Sent = Door.Events.Num();
	Door.Input(EBSMenuInput::Accept);
	BS_TRUE("second appui sans effet", Door.Events.Num() == Sent);
	Door.Input(EBSMenuInput::Back);
	BS_TRUE("Échap annule l'ouverture sans fermer", Door.HasEvent(TEXT("online.leave")) && !Door.HasEvent(TEXT("close")));
	Door.Input(EBSMenuInput::Accept);
	FBSMenuOnlineView Busy;
	Busy.Notice.Key = TEXT("status.host_failed");
	Busy.Notice.Serial = 1;
	Door.SetView(Busy);
	Door.Input(EBSMenuInput::Accept);
	Busy.Notice.Serial = 2;
	Door.SetView(Busy);
	const int32 Before = Door.Events.Num();
	Door.Input(EBSMenuInput::Accept);
	BS_TRUE("même échec deux fois : la main revient aussitôt", Door.Events.Num() == Before + 1);
	Wait(Door, 2.1f);
	BS_TRUE("silence du réseau : dit à l'écran", PaintFlaws(Door, "coop_silence").IsEmpty() && ShowsText(Door, TEXT("Pas de réponse")));
	Door.Events.Reset();
	Door.Input(EBSMenuInput::Down);
	Door.Pasted(TEXT("10.0.0.9"));
	BS_TRUE("coller sur le champ : adresse prête, sans ouvrir la saisie", !Door.IsTyping() && Door.GetAddress() == FString(TEXT("10.0.0.9")) && Door.GetPage().FocusId() == FString(TEXT("join")));
	Door.Input(EBSMenuInput::Accept);
	BS_TRUE("ouverture muette annulée avant de rejoindre", Door.Events.Num() == 2 && Door.Events[0].Id == FString(TEXT("online.leave")) && Door.Events[1].Id == FString(TEXT("online.join")));
	Busy.Notice.Serial = 3;
	Door.SetView(Busy);
	Door.SetView(FBSMenuOnlineView());
	Door.Input(EBSMenuInput::Up);
	Door.Input(EBSMenuInput::Accept);
	BS_TRUE("saisie rouverte", Door.IsTyping());
	while (Door.IsTyping() && !Door.GetAddress().IsEmpty()) { Door.Input(EBSMenuInput::Erase); }
	Door.Input(EBSMenuInput::Back);
	Door.Input(EBSMenuInput::Up);
	Door.Events.Reset();
	Door.Input(EBSMenuInput::Down);
	BS_TRUE("champ sous l'entrée", Door.GetPage().FocusId() == FString(TEXT("address")));
	Door.Input(EBSMenuInput::Down);
	Door.Input(EBSMenuInput::Accept);
	BS_TRUE("adresse vide : rien n'est demandé", !Door.HasEvent(TEXT("online.join")) && Door.GetPage().FocusId() == FString(TEXT("address")));
	Wait(Door, 0.4f);
	BS_TRUE("message d'adresse vide", PaintFlaws(Door, "coop_porte_vide").IsEmpty());
	Door.Input(EBSMenuInput::Accept);
	BS_TRUE("saisie ouverte", Door.IsTyping());
	Door.Typed(TEXT("192"));
	Door.PointerMove({5.f, 5.f});
	Door.PointerMove({200.f, 370.f});
	BS_TRUE("survoler ne coupe pas la saisie", Door.IsTyping() && Door.GetPage().FocusId() == FString(TEXT("address")));
	Door.Pasted(TEXT("Rejoins-moi : 82.64.10.7:24680 !\r\n"));
	BS_TRUE("adresse tirée de la phrase", Door.GetAddress() == FString(TEXT("82.64.10.7:24680")) && !Door.IsTyping());
	BS_TRUE("collée, elle ne se montre pas", !ShowsText(Door, TEXT("82.64.10.7")) && Door.GetPage().Find(TEXT("show")) != nullptr);
	BS_TRUE("adresse masquée propre", PaintFlaws(Door, "coop_porte_masquee").IsEmpty());
	Door.Pasted(TEXT("Salut, on joue ce soir ?"));
	BS_TRUE("texte sans adresse : rien ne change", Door.GetAddress() == FString(TEXT("82.64.10.7:24680")));
	Door.Input(EBSMenuInput::Up);
	Door.Pasted(TEXT("Salut, on joue ce soir ?"));
	BS_TRUE("texte sans adresse : refusé et dit", Door.GetAddress() == FString(TEXT("82.64.10.7:24680")) && ShowsText(Door, TEXT("ni code ni adresse")));
	Door.Pasted(TEXT("82.64.10.7:99999"));
	BS_TRUE("port impossible : dit tout de suite", ShowsText(Door, TEXT("Port invalide")));
	const int32 Quiet = Door.Events.Num();
	Door.Input(EBSMenuInput::Down);
	Door.Input(EBSMenuInput::Accept);
	BS_TRUE("rien n'est demandé, et l'adresse publique ne se montre pas", Door.Events.Num() == Quiet && !Door.IsTyping() && ShowsText(Door, TEXT("Port invalide")) && !ShowsText(Door, TEXT("82.64")));
	Door.Input(EBSMenuInput::Accept);
	Door.Input(EBSMenuInput::Erase);
	BS_TRUE("corrigé : l'avis s'efface", !ShowsText(Door, TEXT("Port invalide")));
	Door.Pasted(TEXT("82.64.10.7:24680"));
	const FBSMenuRect Eye = Door.GetPage().Find(TEXT("show"))->Rect;
	Door.PointerDown({Eye.X + 5.f, Eye.Y + 5.f});
	BS_TRUE("montrée à la demande", ShowsText(Door, TEXT("82.64.10.7")));
	Door.PointerDown({Eye.X + 5.f, Eye.Y + 5.f});
	BS_TRUE("masquée de nouveau", !ShowsText(Door, TEXT("82.64.10.7")));
	Door.Input(EBSMenuInput::Down);
	BS_TRUE("connexion sous le champ", Door.GetPage().FocusId() == FString(TEXT("join")));
	Door.Input(EBSMenuInput::Accept);
	BS_TRUE("entrée : connexion", Door.HasEvent(TEXT("online.join")) && !Door.IsTyping());
	BS_TRUE("adresse transmise", Door.Events[Door.Events.Num() - 1].Arg == FString(TEXT("82.64.10.7:24680")));
	FBSMenuOnlineView Joining;
	Joining.Stage = EBSMenuOnlineStage::Joining;
	Door.SetView(Joining);
	Wait(Door, 0.7f);
	BS_TRUE("connexion en cours propre", PaintFlaws(Door, "coop_connexion").IsEmpty());
	BS_TRUE("connexion sans adresse publique", !ShowsText(Door, TEXT("82.64")) && ShowsText(Door, TEXT("Connexion à l'hôte")));
	BS_TRUE("on peut annuler", Door.GetPage().FocusId() == FString(TEXT("leave")));
	Door.Input(EBSMenuInput::Back);
	BS_TRUE("retour annule la connexion", Door.HasEvent(TEXT("online.leave")) && !Door.HasEvent(TEXT("close")));
	FBSMenuOnlineView Failed;
	Failed.Notice.Key = TEXT("fail.connect_timeout");
	Door.SetView(Failed);
	Wait(Door, 0.4f);
	BS_TRUE("adresse gardée après l'échec", Door.GetAddress() == FString(TEXT("82.64.10.7:24680")));
	for (const float W : {1440.f, 1920.f, 2520.f})
	{
		Door.Resize(W);
		BS_TRUE("échec lisible", PaintFlaws(Door, W < 1500.f ? "coop_echec_4_3" : (W > 2000.f ? "coop_echec_21_9" : "coop_echec"), W).IsEmpty());
	}
	Door.Resize(1920.f);
	BS_TRUE("échec affiché", ShowsText(Door, TEXT("L’hôte ne répond pas")));
	BS_TRUE("échec sans adresse publique", !ShowsText(Door, TEXT("82.64")));
	Door.Input(EBSMenuInput::Accept);
	BS_TRUE("nouvel essai : l'ancien échec s'efface", !ShowsText(Door, TEXT("L’hôte ne répond pas")) && ShowsText(Door, TEXT("Connexion…")));
	Failed.Notice.Serial = 1;
	Door.SetView(Failed);
	BS_TRUE("nouvel échec affiché", ShowsText(Door, TEXT("L’hôte ne répond pas")));
	Door.Input(EBSMenuInput::Back);
	BS_TRUE("retour ferme la porte", Door.HasEvent(TEXT("close")));

	// Manette : l'adresse se compose au pavé
	FBSMenuOnline Pad(Full(), FBSMenuOnlineView());
	Pad.Env.bPad = true;
	Pad.Resize(1920.f);
	Pad.Input(EBSMenuInput::Down);
	Pad.Input(EBSMenuInput::Accept);
	BS_TRUE("pavé ouvert sur les signes d'un code", Pad.GetPage().FocusId() == FString(TEXT("key:2")) && Pad.GetPage().Find(TEXT("key:Z")) != nullptr && Pad.GetPage().Find(TEXT("key:0")) == nullptr);
	{
		const FBSMenuRect Other = Pad.GetPage().Find(TEXT("page"))->Rect;
		Pad.PointerDown({Other.X + 5.f, Other.Y + 5.f});
		Pad.Env.bPad = true;
		Pad.Input(EBSMenuInput::Left);
		for (int32 I = 0; I < 3 && !(Pad.GetPage().FocusId() == FString(TEXT("key:1"))); ++I) { Pad.Input(EBSMenuInput::Left); }
	}
	BS_TRUE("page des adresses, sur le 1", Pad.GetPage().FocusId() == FString(TEXT("key:1")));
	Pad.Input(EBSMenuInput::Accept);
	Pad.Input(EBSMenuInput::Right);
	Pad.Input(EBSMenuInput::Accept);
	Pad.Input(EBSMenuInput::Down);
	Pad.Input(EBSMenuInput::Down);
	Pad.Input(EBSMenuInput::Down);
	Pad.Input(EBSMenuInput::Accept);
	BS_TRUE("chiffres au pavé", Pad.GetAddress() == FString(TEXT("120")));
	Pad.Input(EBSMenuInput::Details);
	BS_TRUE("Y efface", Pad.GetAddress() == FString(TEXT("12")));
	Wait(Pad, 0.6f);
	BS_TRUE("pavé propre", PaintFlaws(Pad, "coop_pave").IsEmpty());
	Pad.Input(EBSMenuInput::Right);
	Pad.Input(EBSMenuInput::Right);
	BS_TRUE("colonne de droite du pavé atteinte", Pad.GetPage().FocusId() == FString(TEXT("join")));
	Pad.Input(EBSMenuInput::Up);
	BS_TRUE("effacer au-dessus", Pad.GetPage().FocusId() == FString(TEXT("erase")));
	Pad.Input(EBSMenuInput::Up);
	Pad.Input(EBSMenuInput::Accept);
	BS_TRUE("tout effacer", Pad.GetAddress().IsEmpty() && Pad.IsTyping());
	Pad.Input(EBSMenuInput::Up);
	Pad.Input(EBSMenuInput::Accept);
	BS_TRUE("coller demandé", Pad.HasEvent(TEXT("paste")));
	Pad.Input(EBSMenuInput::Up);
	Pad.Input(EBSMenuInput::Accept);
	BS_TRUE("page de lettres et de crochets", Pad.GetPage().Find(TEXT("key:a")) != nullptr && Pad.GetPage().Find(TEXT("key:[")) != nullptr);
	{
		// Chaque touche du pavé s'atteint à la croix
		TArray<FString> Seen;
		Seen.Add(Pad.GetPage().FocusId());
		const EBSMenuInput Ways[] = {EBSMenuInput::Up, EBSMenuInput::Down, EBSMenuInput::Left, EBSMenuInput::Right};
		for (int32 At = 0; At < Seen.Num(); ++At)
		{
			for (const EBSMenuInput Step : Ways)
			{
				FBSMenuPage Try = Pad.GetPage();
				Try.Focus = Try.IndexOf(Seen[At]);
				if (Try.Move(Step) && !Seen.Contains(Try.FocusId())) { Seen.Add(Try.FocusId()); }
			}
		}
		BS_EQ("tout le pavé s'atteint", Seen.Num(), Pad.GetPage().Items.Num());
	}
	Wait(Pad, 0.3f);
	BS_TRUE("pavé de lettres propre", PaintFlaws(Pad, "coop_pave_lettres").IsEmpty());
	Pad.Input(EBSMenuInput::Back);
	BS_TRUE("B ferme le pavé, pas l'écran", !Pad.IsTyping() && !Pad.HasEvent(TEXT("close")));

	// Nom : facultatif, envoyé une fois à la fin de la saisie, avant de rejoindre
	FBSMenuOnline Named(Full(), FBSMenuOnlineView());
	Named.Resize(1920.f);
	Named.Input(EBSMenuInput::Up);
	BS_TRUE("champ du nom au-dessus", Named.GetPage().FocusId() == FString(TEXT("name")));
	Named.Input(EBSMenuInput::Accept);
	for (const TCHAR* Letter : {TEXT(" "), TEXT("L"), TEXT("e"), TEXT("o"), TEXT(" "), TEXT(" "), TEXT("B"), TEXT(" ")}) { Named.Typed(Letter); }
	BS_TRUE("rien d'envoyé en cours de saisie", !Named.HasEvent(TEXT("online.name")));
	Named.Input(EBSMenuInput::Accept);
	BS_TRUE("nom nettoyé et envoyé", Named.Events.Num() == 1 && Named.Events[0].Id == FString(TEXT("online.name")) && Named.Events[0].Arg == BS_SAMPLE("Leo B"));
	Named.Input(EBSMenuInput::Accept);
	Named.Input(EBSMenuInput::Accept);
	BS_EQ("nom inchangé : rien ne repart", Named.Events.Num(), 1);
	BS_EQ("24 caractères au plus", BSMenuOnline::CleanName(TEXT("abcdefghijklmnopqrstuvwxyz0123")).Len(), 24);
	BS_TRUE("ni accolade ni saut de ligne", BSMenuOnline::CleanName(TEXT("a{b}\nc")) == FString(TEXT("ab c")));
	Named.Env.bPad = true;
	Named.Input(EBSMenuInput::Accept);
	BS_TRUE("pavé du nom : lettres d'abord", Named.GetPage().FocusId().StartsWith(TEXT("key:a")));
	Wait(Named, 0.4f);
	BS_TRUE("pavé du nom propre", PaintFlaws(Named, "coop_pave_nom").IsEmpty());
	BS_PASS;
}

BS_TEST(FBSMenusAddressTest, "BestSlayer.Menus.Adresse")
{
	const auto Good = [](const TCHAR* Text) { return BSMenuAddress::Fault(FString(Text)).IsEmpty(); };
	BS_TRUE("adresses usuelles", Good(TEXT("192.168.1.20")) && Good(TEXT("192.168.1.20:24680")) && Good(TEXT("PC-SALON")) && Good(TEXT("jeu.exemple.fr:24680")) && Good(TEXT("localhost")));
	BS_TRUE("IPv6", Good(TEXT("2001:db8::1")) && Good(TEXT("[2001:db8::1]:24680")) && Good(TEXT("::1")) && Good(TEXT("fe80::1%12")) && Good(TEXT("1:2:3:4:5:6:7:8")));
	for (const TCHAR* Text : {TEXT("300.1.1.1"), TEXT("1.2.3"), TEXT("a b"), TEXT("[2001:db8::1"), TEXT("[2001:db8::1]24680"), TEXT("1::2::3"), TEXT("12:30:45"), TEXT("-pc"), TEXT("é"), TEXT(":24680"), TEXT("[pc]:24680")})
	{
		BS_TRUE("adresse illisible", BSMenuAddress::Fault(FString(Text)) == FString(TEXT("fail.bad_address")));
	}
	for (const TCHAR* Text : {TEXT("82.64.10.7:99999"), TEXT("82.64.10.7:80"), TEXT("82.64.10.7:2a"), TEXT("pc:123456")})
	{
		BS_TRUE("port invalide", BSMenuAddress::Fault(FString(Text)) == FString(TEXT("fail.bad_port")));
	}
	BS_TRUE("vide", BSMenuAddress::Fault(FString()) == FString(TEXT("fail.empty")));
	const auto From = [](const TCHAR* Text, const TCHAR* Want) { return BSMenuAddress::Find(FString(Text)) == FString(Want); };
	BS_TRUE("phrase autour", From(TEXT("Viens (82.64.10.7:24680), vite."), TEXT("82.64.10.7:24680")) && From(TEXT("C'est « 10.0.0.9 »."), TEXT("10.0.0.9")));
	BS_TRUE("lien", From(TEXT("http://82.64.10.7:24680/"), TEXT("82.64.10.7:24680")));
	BS_TRUE("IPv6 dans une phrase", From(TEXT("adresse [2001:db8::1]:24680 merci"), TEXT("[2001:db8::1]:24680")) && From(TEXT("2001:db8::"), TEXT("2001:db8::")));
	BS_TRUE("nom avec port", From(TEXT("hôte : jeu.exemple.fr:24680"), TEXT("jeu.exemple.fr:24680")) && From(TEXT("PC-SALON:24680"), TEXT("PC-SALON:24680")));
	BS_TRUE("port hors limites gardé pour être dit", From(TEXT("82.64.10.7:99999"), TEXT("82.64.10.7:99999")));
	for (const TCHAR* Text : {TEXT("Bonjour"), TEXT("on joue à 20:30 ?"), TEXT("moi@exemple.fr"), TEXT("..."), TEXT(""), TEXT("rdv:2030 ce soir")})
	{
		BS_TRUE("aucune adresse", BSMenuAddress::Find(FString(Text)).IsEmpty());
	}
	FString Long;
	for (int32 I = 0; I < 200; ++I) { Long = Long + FString(TEXT("a")); }
	BS_TRUE("200 caractères : refusés", BSMenuAddress::Find(Long).IsEmpty() && BSMenuAddress::Find(Long + FString(TEXT(":24680"))).IsEmpty());
	BS_TRUE("publiques", BSMenuAddress::IsPublic(TEXT("82.64.10.7:24680")) && BSMenuAddress::IsPublic(TEXT("2a01:e0a::1")) && BSMenuAddress::IsPublic(TEXT("jeu.exemple.fr")) && BSMenuAddress::IsPublic(TEXT("82.64.10.7:99999")));
	for (const TCHAR* Text : {TEXT("192.168.1.20:24680"), TEXT("10.0.0.1"), TEXT("172.20.0.4"), TEXT("100.94.12.7"), TEXT("127.0.0.1"), TEXT("PC-SALON"), TEXT("fd7a::1"), TEXT("[fe80::1]:24680"), TEXT("::1"), TEXT("")})
	{
		BS_TRUE("privées : en clair", !BSMenuAddress::IsPublic(FString(Text)));
	}
	BS_PASS;
}

namespace BSMenusTestUtil
{
	inline FBSMenuOnlineView Lobby(bool bHost, int32 Players)
	{
		const TCHAR* Heroes[] = {TEXT("fantassin"), TEXT("severe"), TEXT("demain_9"), TEXT("breche")};
		FBSMenuOnlineView V;
		V.Stage = EBSMenuOnlineStage::Lobby;
		V.bHost = bHost;
		V.MySlot = bHost ? 1 : 2;
		for (int32 I = 0; I < Players; ++I)
		{
			FBSMenuOnlinePlayer P;
			P.Slot = I + 1;
			P.Hero = Full().HeroIndex(FString(Heroes[I])) >= 0 ? FString(Heroes[I]) : Full().Heroes[I % Full().Heroes.Num()].Id;
			P.bReady = I == 0 || I == 2;
			V.Players.Add(P);
		}
		V.Mode = Full().DefaultMode;
		V.Difficulty = Full().DefaultDifficulty;
		V.Map = Full().Maps[0].Id;
		V.Modes = {TEXT("complete"), TEXT("tranche")};
		V.Addresses = {{TEXT("192.168.1.20"), EBSMenuOnlineReach::Local, BSNetCode::Make(TEXT("192.168.1.20"), 0)}, {TEXT("100.94.12.7"), EBSMenuOnlineReach::Tunnel, BSNetCode::Make(TEXT("100.94.12.7"), 0)},
			{TEXT("82.64.10.7"), EBSMenuOnlineReach::Public, BSNetCode::Make(TEXT("82.64.10.7"), 0)}};
		V.Nat = TEXT("cgnat");
		V.PingMs = 38;
		return V;
	}
	inline FString LastArg(const FBSMenuScreen& S, const TCHAR* Id)
	{
		FString Out = TEXT("(rien)");
		for (const FBSMenuEvent& E : S.Events)
		{
			if (E.Id == FString(Id)) { Out = E.Arg; }
		}
		return Out;
	}
}

BS_TEST(FBSMenusCodeTest, "BestSlayer.Menus.CodeEtSalonsVoisins")
{
	using namespace BSMenusTestUtil;
	const FString Code = BSNetCode::Make(TEXT("82.64.10.7"), 0);
	const FString Raw = Code.Replace(TEXT("-"), TEXT(""));
	// Clavier : minuscules, sans tiret, à la suite
	FBSMenuOnline Door(Full(), FBSMenuOnlineView());
	Door.Resize(1920.f);
	Wait(Door, 0.6f);
	Door.Input(EBSMenuInput::Down);
	Door.Input(EBSMenuInput::Accept);
	for (int32 I = 0; I < Raw.Len(); ++I) { Door.Typed(Raw.Mid(I, 1).ToLower()); }
	BS_TRUE("écrit en majuscules avec son tiret", ShowsText(Door, *Code) && PaintFlaws(Door, "coop_code_tape").IsEmpty());
	Door.Input(EBSMenuInput::Accept);
	BS_TRUE("code envoyé", LastArg(Door, TEXT("online.join")) == Raw.ToLower());
	Wait(Door, 2.1f);
	Door.Events.Reset();
	Door.Pasted(FString(TEXT("Mon salon : ")) + Code + TEXT(" !"));
	BS_TRUE("collé d'un message", Door.GetAddress() == Code && Door.GetPage().FocusId() == FString(TEXT("join")));
	// Deux signes inversés : dit avant tout appel
	const FString Twisted = Raw.Mid(1, 1) + Raw.Mid(0, 1) + Raw.Mid(2, 6);
	Door.Input(EBSMenuInput::Up);
	Door.Pasted(Twisted);
	BS_TRUE("faute vue sur place", ShowsText(Door, TEXT("deux inversés")) && !Door.HasEvent(TEXT("online.join")));
	Door.Pasted(TEXT("K7OP-4R2X"));
	BS_TRUE("O refusé, avec la raison", ShowsText(Door, TEXT("ni 0, ni 1")));

	// Invité : le code d'Internet qu'il a écrit contient l'adresse de son ami, il se cache comme elle
	for (const TCHAR* Ip : {TEXT("82.64.10.7"), TEXT("192.168.1.20")})
	{
		const bool bSecret = BSMenuAddress::IsPublic(FString(Ip));
		const FString Given = BSNetCode::Make(FString(Ip), 1);
		BS_TRUE("le code vaut son adresse", BSMenuAddress::IsPublic(Given) == bSecret && BSMenuAddress::IsPublic(Given.Replace(TEXT("-"), TEXT("")).ToLower()) == bSecret);
		FBSMenuOnline Guest(Full(), FBSMenuOnlineView());
		Guest.Resize(1920.f);
		Wait(Guest, 0.6f);
		Guest.Input(EBSMenuInput::Down);
		Guest.Pasted(Given);
		Wait(Guest, 0.6f);
		BS_TRUE("posé : masqué s'il mène à Internet", ShowsText(Guest, *Given) == !bSecret && ShowsText(Guest, TEXT("••••-••••")) == bSecret);
		BS_TRUE("dessin", PaintFlaws(Guest, bSecret ? "coop_code_masque" : "coop_code_clair").IsEmpty());
		Guest.Input(EBSMenuInput::Accept);
		FBSMenuOnlineView Going;
		Going.Stage = EBSMenuOnlineStage::Joining;
		Guest.SetView(Going);
		Wait(Guest, 0.6f);
		BS_TRUE("pendant la connexion aussi", ShowsText(Guest, *Given) == !bSecret && ShowsText(Guest, TEXT("••••-••••")) == bSecret && PaintFlaws(Guest, bSecret ? "coop_connexion_masquee" : "coop_connexion_claire").IsEmpty());
	}
	BS_TRUE("code mal recopié : masqué", BSMenuAddress::IsPublic(TEXT("K7OP-4R2X")));
	for (const TCHAR* Both : {TEXT("gamespc2"), TEXT("nasb-maze")}) { BS_TRUE("nom de PC, ou code à un signe près : essayé, mais masqué", BSMenuAddress::Fault(Both).IsEmpty() && BSMenuAddress::IsPublic(Both)); }
	{
		// Un signe faux dans chaque code d'Internet, avec ou sans tiret : jamais en clair
		int32 Tried = 0, Clear = 0;
		const FString Signs = BSNetCode::Alphabet();
		for (int32 I = 0; I < 3000; ++I)
		{
			const FString Good = BSNetCode::Make(FString(TEXT("82.")) + FString::FromInt(I * 7 % 256) + TEXT(".") + FString::FromInt(I * 31 % 256) + TEXT(".") + FString::FromInt(I % 254 + 1), 0).Replace(TEXT("-"), TEXT(""));
			const int32 At = I % 8;
			const FString Sign = Signs.Mid(I * 13 % Signs.Len(), 1);
			if (Good.Mid(At, 1) == Sign) { continue; }
			const FString Wrong = Good.Mid(0, At) + Sign + Good.Mid(At + 1, 7);
			Tried += 1;
			Clear += BSMenuAddress::IsPublic(Wrong.ToLower()) && BSMenuAddress::IsPublic(Wrong.Mid(0, 4) + TEXT("-") + Wrong.Mid(4, 4)) ? 0 : 1;
		}
		BS_TRUE("des milliers de codes faux", Tried > 2500);
		BS_EQ("aucun affiché en clair", Clear, 0);
		BS_TRUE("échec : les deux raisons sont dites", BSMenuOnline::NoticeText(Full().Texts, {TEXT("fail.name_silent"), {}, 1}).Contains(TEXT("ou code mal recopié")));
	}

	// Manette : huit appuis, puis Se connecter sous le pouce
	FBSMenuOnline Pad(Full(), FBSMenuOnlineView());
	Pad.Env.bPad = true;
	Pad.Resize(1920.f);
	Pad.Input(EBSMenuInput::Down);
	Pad.Input(EBSMenuInput::Accept);
	Wait(Pad, 0.6f);
	for (int32 I = 0; I < Raw.Len(); ++I)
	{
		const FBSMenuRect K = Pad.GetPage().Find(FString(TEXT("key:")) + Raw.Mid(I, 1))->Rect;
		Pad.PointerDown({K.X + 4.f, K.Y + 4.f});
		Pad.Env.bPad = true;
	}
	BS_TRUE("code complet : le focus va à la connexion", Pad.GetPage().FocusId() == FString(TEXT("join")) && PaintFlaws(Pad, "coop_code_pave").IsEmpty());

	// Au pavé de code, « nasbmaze » est un code faux : dit sur place, et masqué une fois la saisie fermée
	FBSMenuOnline Slip(Full(), FBSMenuOnlineView());
	Slip.Env.bPad = true;
	Slip.Resize(1920.f);
	Slip.Input(EBSMenuInput::Down);
	Slip.Input(EBSMenuInput::Accept);
	Wait(Slip, 0.6f);
	const FString Nas = TEXT("NASBMAZE");
	for (int32 I = 0; I < Nas.Len(); ++I)
	{
		const FBSMenuRect K = Slip.GetPage().Find(FString(TEXT("key:")) + Nas.Mid(I, 1))->Rect;
		Slip.PointerDown({K.X + 4.f, K.Y + 4.f});
		Slip.Env.bPad = true;
	}
	const FBSMenuRect Go = Slip.GetPage().Find(TEXT("join"))->Rect;
	Slip.PointerDown({Go.X + 4.f, Go.Y + 4.f});
	Slip.Env.bPad = true;
	BS_TRUE("au pavé : toujours un code", ShowsText(Slip, TEXT("deux inversés")) && !Slip.HasEvent(TEXT("online.join")));
	Slip.Input(EBSMenuInput::Back);
	Wait(Slip, 0.6f);
	BS_TRUE("et il se cache", ShowsText(Slip, TEXT("••••-••••")) && !ShowsText(Slip, TEXT("NASB")));

	// Même réseau : rien à taper
	FBSMenuOnlineView V;
	V.bSearching = true;
	FBSMenuOnline Home(Full(), V);
	Home.Resize(1920.f);
	Wait(Home, 0.6f);
	BS_TRUE("personne : c'est dit", ShowsText(Home, TEXT("Aucun pour l'instant")) && PaintFlaws(Home, "coop_voisins_aucun").IsEmpty());
	const TCHAR* const Whys[] = {TEXT(""), TEXT(""), TEXT("full"), TEXT("playing"), TEXT("old_me")};
	const FString Names[] = {TEXT("Camille des Trois Forges"), TEXT(""), BS_SAMPLE("Léa"), TEXT("MMMMMMMMMMMMWWWWWWWWWWWW"), BS_SAMPLE("Noé")};
	for (int32 I = 0; I < 5; ++I)
	{
		FBSMenuOnlineFound Row;
		Row.Address = FString(TEXT("192.168.1.2")) + FString::FromInt(I) + TEXT(":24680");
		Row.Name = Names[I];
		Row.Mode = Full().DefaultMode;
		Row.Players = I == 2 ? 4 : 2;
		Row.Why = Whys[I];
		V.Found.Add(Row);
	}
	V.ResumeS = 42;
	V.ResumeAddress = TEXT("192.168.1.30:24680");
	Home.SetView(V);
	for (const float W : {1440.f, 1920.f, 2520.f})
	{
		Home.Resize(W);
		Wait(Home, 0.3f);
		BS_TRUE("salons voisins propres", PaintFlaws(Home, W < 1500.f ? "coop_voisins_4_3" : (W > 2000.f ? "coop_voisins_21_9" : "coop_voisins"), W).IsEmpty());
	}
	Home.Resize(1920.f);
	{
		// Tout s'atteint à la croix, la colonne de droite comprise
		TArray<FString> Seen;
		Seen.Add(Home.GetPage().FocusId());
		for (int32 At = 0; At < Seen.Num(); ++At)
		{
			for (const EBSMenuInput Step : {EBSMenuInput::Up, EBSMenuInput::Down, EBSMenuInput::Left, EBSMenuInput::Right})
			{
				FBSMenuPage Try = Home.GetPage();
				Try.Focus = Try.IndexOf(Seen[At]);
				if (Try.Move(Step) && !Seen.Contains(Try.FocusId())) { Seen.Add(Try.FocusId()); }
			}
		}
		BS_EQ("tout s'atteint à la manette", Seen.Num(), Home.GetPage().Items.Num());
	}
	const auto Press = [&Home](const TCHAR* Id)
	{
		const FBSMenuRect R = Home.GetPage().Find(Id)->Rect;
		Home.PointerMove({R.X + 9.f, R.Y + 9.f});
		Home.PointerDown({R.X + 9.f, R.Y + 9.f});
	};
	Press(TEXT("found:192.168.1.24:24680"));
	BS_TRUE("autre version : qui doit se mettre à jour", !Home.HasEvent(TEXT("online.join")) && ShowsText(Home, TEXT("plus ancien que celui de Noé")));
	Press(TEXT("found:192.168.1.20:24680"));
	BS_TRUE("un appui : rejoint", LastArg(Home, TEXT("online.join")) == FString(TEXT("192.168.1.20:24680")));
	Wait(Home, 2.1f);
	Press(TEXT("resume"));
	BS_TRUE("place gardée : reprise sans code", LastArg(Home, TEXT("online.join")) == FString(TEXT("192.168.1.30:24680")));

	FBSMenuOnlineNotice Old;
	Old.Key = TEXT("refuse.protocol");
	Old.Args = {{TEXT("guest"), TEXT("110")}, {TEXT("host"), TEXT("113")}};
	BS_TRUE("version : à l'invité de mettre à jour", BSMenuOnline::NoticeText(Full().Texts, Old).Contains(TEXT("Ton jeu est plus ancien")));
	Old.Args[0].Value = TEXT("114");
	BS_TRUE("version : à l'hôte de mettre à jour", BSMenuOnline::NoticeText(Full().Texts, Old).Contains(TEXT("jeu de l'hôte est plus ancien")));
	BS_PASS;
}

BS_TEST(FBSMenusLobbyOrderTest, "BestSlayer.Menus.SalonDesordre")
{
	using namespace BSMenusTestUtil;
	FBSMenuOnlineView V = Lobby(true, 2);
	FBSMenuOnline S(Full(), V);
	S.Resize(1920.f);
	Wait(S, 1.f);
	const FString First = S.CurrentHero().Id;
	S.Input(EBSMenuInput::Down);
	Wait(S, 0.3f);
	const FString Second = LastArg(S, TEXT("online.hero"));
	S.Input(EBSMenuInput::Up);
	Wait(S, 0.3f);
	BS_TRUE("aller et retour demandés", !(Second == First) && LastArg(S, TEXT("online.hero")) == First);
	V.PingMs = 50;
	S.SetView(V); // vue sans rapport, encore au premier héros
	V.Players[0].Hero = Second;
	S.SetView(V); // réponse à la première demande
	BS_TRUE("la réponse dépassée ne change pas le héros montré", S.CurrentHero().Id == First);
	V.Players[0].Hero = First;
	S.SetView(V);
	V.Players[0].Hero = Second;
	S.SetView(V);
	BS_TRUE("demandes réglées : un choix venu de l'hôte s'affiche", S.CurrentHero().Id == Second);
	// Départ : une seule demande, et l'écran le dit
	V.Players.RemoveAt(1);
	S.SetView(V);
	S.Input(EBSMenuInput::Back);
	S.Input(EBSMenuInput::Back);
	int32 Leaves = 0;
	for (const FBSMenuEvent& E : S.Events) { Leaves += E.Id == FString(TEXT("online.leave")) ? 1 : 0; }
	BS_TRUE("départ demandé une fois", Leaves == 1 && ShowsText(S, TEXT("Départ…")));
	BS_PASS;
}

#if defined(BS_CLOUD_TESTS)
BS_TEST(FBSMenusLobbyTagsTest, "BestSlayer.Menus.JoueursSansNom")
{
	using namespace BSMenusTestUtil;
	const auto Tags = [](const char* Letter)
	{
		FBSMenuOnlineView V = Lobby(true, 4);
		V.Modes.Add(TEXT("debordement"));
		V.Mode = TEXT("debordement");
		V.Map = TEXT("debordement");
		FBSMenuOnline Host(Full(), V);
		Host.Resize(1920.f);
		Wait(Host, 1.f);
		Host.Input(EBSMenuInput::Accept);
		Wait(Host, 0.8f);
		int32 Seen = 0;
		for (int32 Slot = 1; Slot <= 4; ++Slot) { Seen += ShowsText(Host, *(FString(Letter) + FString::FromInt(Slot))) ? 1 : 0; }
		return Seen;
	};
	if (!BSLangue::IsFrench()) { BS_PASS; }
	BS_EQ("français : J1 à J4", Tags("J"), 4);
	BS_EQ("et pas de P", Tags("P"), 0);
	const BSLangueProbe::FTongue Mine(EBSLangue::En);
	BS_EQ("anglais : P1 à P4", Tags("P"), 4);
	BS_EQ("et plus aucun J", Tags("J"), 0);
	BS_PASS;
}
#endif

BS_TEST(FBSMenusLobbyVersusTest, "BestSlayer.Menus.SalonDebordement")
{
	using namespace BSMenusTestUtil;
	FBSMenuOnlineView V = Lobby(true, 3);
	V.Modes.Add(TEXT("debordement"));
	FBSMenuOnline Host(Full(), V);
	Host.Resize(1920.f);
	Wait(Host, 1.f);
	Host.Input(EBSMenuInput::Accept);
	BS_TRUE("étape équipe", Host.IsOnTeam());
	BS_FALSE("les places restent libres en coop", ShowsText(Host, TEXT("Place libre, tenue par un bot")));
	V.Mode = TEXT("debordement");
	V.Map = TEXT("debordement");
	Host.SetView(V);
	Wait(Host, 0.8f);
	BS_TRUE("mode, difficulté et carte nommés", ShowsText(Host, *Full().Versus.Label) && ShowsText(Host, *Full().VersusLevel.Label) && ShowsText(Host, *Full().VersusMap.Label));
	BS_TRUE("bots annoncés", ShowsText(Host, TEXT("Place libre, tenue par un bot")));
	for (const float W : {1440.f, 1920.f, 2520.f})
	{
		Host.Resize(W);
		BS_TRUE("salon propre", PaintFlaws(Host, W < 1500.f ? "duel_salon_4_3" : (W > 2000.f ? "duel_salon_21_9" : "duel_salon"), W).IsEmpty());
	}
	BS_PASS;
}

BS_TEST(FBSMenusLobbyTest, "BestSlayer.Menus.Salon")
{
	using namespace BSMenusTestUtil;
	// Hôte : héros, puis équipe
	FBSMenuOnlineView V = Lobby(true, 1);
	FBSMenuOnline Host(Full(), V);
	Host.Resize(1920.f);
	Wait(Host, 1.f);
	BS_TRUE("le héros d'abord", !Host.IsOnTeam());
	BS_TRUE("rien annoncé sans bouger", !Host.HasEvent(TEXT("online.hero")));
	V = Lobby(true, 4);
	Host.SetView(V);
	BS_TRUE("arrivée : un son", Host.Sounds.Contains(EBSMenuSound::Open));
	Wait(Host, 0.6f);
	for (const float W : {1440.f, 1920.f, 2520.f})
	{
		Host.Resize(W);
		BS_TRUE("choix du héros propre", PaintFlaws(Host, W < 1500.f ? "coop_heros_4_3" : (W > 2000.f ? "coop_heros_21_9" : "coop_heros"), W).IsEmpty());
	}
	Host.Resize(1920.f);
	// Un défilement rapide n'annonce que le héros sur lequel il s'arrête
	Host.Input(EBSMenuInput::Down);
	Host.Input(EBSMenuInput::Down);
	Wait(Host, 0.1f);
	BS_TRUE("pas encore annoncé", !Host.HasEvent(TEXT("online.hero")));
	Wait(Host, 0.3f);
	BS_TRUE("héros annoncé", LastArg(Host, TEXT("online.hero")) == Host.CurrentHero().Id);
	const FString Watched = Host.CurrentHero().Id;
	// Une réponse en retard (l'ancien héros) ne ramène pas la liste ; la bonne la confirme
	Host.SetView(V);
	BS_TRUE("réponse en retard ignorée", Host.CurrentHero().Id == Watched);
	Host.Input(EBSMenuInput::Accept);
	BS_TRUE("étape équipe", Host.IsOnTeam() && Host.CurrentHero().Id == Watched);
	V.Players[0].Hero = Watched;
	Host.SetView(V);
	Wait(Host, 0.8f);
	BS_TRUE("bouton en attente, expliqué", Host.GetPage().FocusId() == FString(TEXT("start")) && !Host.GetPage().Focused()->bEnabled);
	Host.Input(EBSMenuInput::Accept);
	BS_TRUE("pas de départ sans les autres", !Host.HasEvent(TEXT("online.start")));
	for (const float W : {1440.f, 1920.f, 2520.f})
	{
		Host.Resize(W);
		BS_TRUE("équipe propre", PaintFlaws(Host, W < 1500.f ? "coop_equipe_4_3" : (W > 2000.f ? "coop_equipe_21_9" : "coop_equipe"), W).IsEmpty());
	}
	Host.Resize(1920.f);
	// Tout s'atteint à la manette
	TArray<FString> Seen;
	Host.Input(EBSMenuInput::Left); // les réglages sont à gauche du code
	for (int32 I = 0; I < 6 && !(Host.GetPage().FocusId() == FString(TEXT("mode"))); ++I)
	{
		Seen.Add(Host.GetPage().FocusId());
		Host.Input(EBSMenuInput::Up);
	}
	BS_TRUE("réglages atteints en montant", Seen.Contains(FString(TEXT("map"))) && Seen.Contains(FString(TEXT("difficulty"))));
	BS_TRUE("jusqu'au mode", Host.GetPage().FocusId() == FString(TEXT("mode")));
	Host.Input(EBSMenuInput::Right);
	const FString Mode = LastArg(Host, TEXT("online.mode"));
	BS_TRUE("mode en ligne seulement", !(Mode == V.Mode) && V.Modes.Contains(Mode));
	BS_TRUE("le réseau décide : rien ne change avant sa réponse", Host.GetView().Mode == V.Mode);
	// Adresses : la publique reste masquée jusqu'à l'appui, puis se copie en clair
	auto Shows = [&Host](const TCHAR* Text)
	{
		FRecorder R;
		Host.Paint(R);
		for (const FRecorder::FLine& L : R.Lines)
		{
			if (L.Text.Contains(Text)) { return true; }
		}
		return false;
	};
	const FString Near = V.Addresses[0].Code;
	const FString Far = V.Addresses[2].Code;
	BS_TRUE("un code, plus d'adresse", !Shows(TEXT("192.168")));
	BS_TRUE("un seul code, sans vocabulaire de réseau", Host.GetPage().Find(TEXT("address:0")) == nullptr && !Shows(TEXT("Tailscale")));
	const FBSMenuRect Why = Host.GetPage().Find(TEXT("help"))->Rect;
	Host.PointerDown({Why.X + 9.f, Why.Y + 9.f});
	BS_TRUE("Internet impossible : dit derrière « Ça ne marche pas ? », sans promettre", Shows(TEXT("Par Internet, impossible")) && Shows(TEXT("Tailscale")));
	BS_TRUE("tous les codes, à la demande", Shows(*Near) && PaintFlaws(Host, "coop_equipe_aide").IsEmpty());
	BS_TRUE("code d'Internet masqué", !Shows(*Far) && !Shows(TEXT("82.64")));
	V.Nat = TEXT("open");
	Host.SetView(V);
	const FBSMenuRect Public = Host.GetPage().Find(TEXT("address:2"))->Rect;
	Host.PointerMove({Public.X + 5.f, Public.Y + 5.f});
	Host.PointerDown({Public.X + 5.f, Public.Y + 5.f});
	BS_TRUE("adresse copiée", LastArg(Host, TEXT("copy")) == Far);
	Wait(Host, 0.2f);
	BS_TRUE("à dicter : pas tant qu'il est masqué", !Shows(TEXT("À dicter")) && Shows(TEXT("adresse de ta box")));
	BS_TRUE("copie confirmée", Shows(TEXT("Code copié")) && PaintFlaws(Host, "coop_equipe_copie").IsEmpty());
	BS_TRUE("copier ne montre rien", !Shows(*Far));
	Host.PointerDown({Host.GetPage().Find(TEXT("show"))->Rect.X + 9.f, Host.GetPage().Find(TEXT("show"))->Rect.Y + 9.f});
	Wait(Host, 0.3f);
	BS_TRUE("montrée par son propre bouton", Shows(*Far) && PaintFlaws(Host, "coop_equipe_montree").IsEmpty());
	Host.Resize(1440.f);
	BS_TRUE("montrée en 4:3", PaintFlaws(Host, "coop_equipe_montree_4_3", 1440.f).IsEmpty());
	Host.Resize(1920.f);
	const FBSMenuRect Told = Host.GetPage().Find(TEXT("address:2"))->Rect;
	Host.PointerMove({Told.X + 5.f, Told.Y + 5.f});
	Wait(Host, 0.3f);
	BS_TRUE("épelé pour le téléphone", Shows(TEXT("À dicter")) && PaintFlaws(Host, "coop_equipe_dicter").IsEmpty());
	Host.PointerDown({Host.GetPage().Find(TEXT("show"))->Rect.X + 9.f, Host.GetPage().Find(TEXT("show"))->Rect.Y + 9.f});
	BS_TRUE("masqué de nouveau", !Shows(*Far));
	// Noms, puis retrait d'un absent : question, demande unique, place rendue
	const FString People[] = {BS_SAMPLE("Juan"), BS_SAMPLE("MMMMMMMMMMMMWWWWWWWWWWWW"), BS_SAMPLE("Camille des Trois Forges"), TEXT("")};
	for (int32 I = 0; I < 4; ++I) { V.Players[I].Name = People[I]; }
	Host.SetView(V);
	for (const float W : {1440.f, 1920.f, 2520.f})
	{
		Host.Resize(W);
		Wait(Host, 0.6f);
		BS_TRUE("noms longs propres", PaintFlaws(Host, W < 1500.f ? "coop_noms_4_3" : (W > 2000.f ? "coop_noms_21_9" : "coop_noms"), W).IsEmpty());
		BS_TRUE("nom de 24 lettres entier", Shows(TEXT("Camille des Trois Forges")) && Shows(TEXT("MMMMMMMMMMMM")) && Shows(TEXT("WWWWWWWWWWWW")) && Shows(TEXT("J4")));
	}
	Host.Resize(1920.f);
	BS_TRUE("sa propre ligne ne se retire pas", Host.GetPage().Find(TEXT("player:1")) == nullptr);
	const FBSMenuRect Away = Host.GetPage().Find(TEXT("player:3"))->Rect;
	Host.PointerMove({Away.X + 40.f, Away.Y + 30.f});
	Wait(Host, 0.3f);
	BS_TRUE("la ligne dit ce qu'elle fait", Shows(TEXT("Retirer du salon")));
	Host.PointerDown({Away.X + 40.f, Away.Y + 30.f});
	Wait(Host, 0.3f);
	BS_TRUE("question avant de retirer", Host.GetConfirm().bOpen && !Host.HasEvent(TEXT("online.kick")) && PaintFlaws(Host, "coop_retirer").IsEmpty());
	Host.Input(EBSMenuInput::Accept);
	BS_TRUE("Annuler d'office", !Host.HasEvent(TEXT("online.kick")));
	Host.PointerDown({Away.X + 40.f, Away.Y + 30.f});
	Host.Input(EBSMenuInput::Left);
	if (Host.GetConfirm().Page.FocusId() == FString(TEXT("no"))) { Host.Input(EBSMenuInput::Right); }
	Host.Input(EBSMenuInput::Accept);
	BS_TRUE("retrait demandé, salon gardé", LastArg(Host, TEXT("online.kick")) == FString(TEXT("3")) && !Host.HasEvent(TEXT("online.leave")));
	BS_TRUE("pas deux fois", Host.GetPage().Find(TEXT("player:3")) == nullptr && Shows(TEXT("Retrait…")));
	const FBSMenuOnlinePlayer Third = V.Players[2];
	V.Players.RemoveAt(2);
	Host.SetView(V);
	BS_TRUE("place rendue, sans avis inutile", Shows(TEXT("Place libre")) && !Shows(TEXT("est parti")));
	V.Players.Add(Third);
	Host.SetView(V);
	Host.PointerDown({Away.X + 40.f, Away.Y + 30.f});
	V.Players.RemoveAt(3);
	Host.SetView(V);
	BS_TRUE("parti pendant la question : elle se ferme, et c'est dit", !Host.GetConfirm().bOpen && Shows(TEXT("Camille des Trois Forges est parti.")));
	Wait(Host, 8.5f);
	BS_TRUE("avis effacé après huit secondes", !Shows(TEXT("est parti")));
	V.Players.Add(Third);
	for (FBSMenuOnlinePlayer& P : V.Players) { P.Name = FString(); }
	V.Nat = TEXT("cgnat");
	Host.SetView(V);
	BS_TRUE("Internet injoignable : rien à copier", !Host.GetPage().Find(TEXT("address:2"))->bEnabled && Shows(TEXT("injoignable")));
	// Tous prêts
	for (FBSMenuOnlinePlayer& P : V.Players) { P.bReady = true; }
	V.bCanStart = true;
	V.Nat = TEXT("open");
	Host.SetView(V);
	V.Players[1].Hero = TEXT("breche");
	Host.SetView(V);
	BS_TRUE("prêt des autres : un son", Host.Sounds.Contains(EBSMenuSound::HeroLock));
	Wait(Host, 0.8f);
	BS_TRUE("équipe prête propre", PaintFlaws(Host, "coop_prets").IsEmpty());
	const FBSMenuRect Go = Host.GetPage().Find(TEXT("start"))->Rect;
	Host.PointerDown({Go.X + 5.f, Go.Y + 5.f});
	BS_TRUE("départ demandé", Host.HasEvent(TEXT("online.start")));
	const int32 Starts = Host.Events.Num();
	Host.PointerDown({Go.X + 5.f, Go.Y + 5.f});
	BS_TRUE("double clic : un seul départ", Host.Events.Num() == Starts);
	Wait(Host, 2.1f);
	// Beaucoup de cartes réseau : chaque portée garde sa place
	V.Addresses = {{TEXT("10.0.0.2:24680"), EBSMenuOnlineReach::Local}, {TEXT("10.0.0.3:24680"), EBSMenuOnlineReach::Local}, {TEXT("10.0.0.4:24680"), EBSMenuOnlineReach::Local}, {TEXT("100.94.12.7:24680"), EBSMenuOnlineReach::Tunnel}, {TEXT("82.64.10.7:24680"), EBSMenuOnlineReach::Public}};
	Host.SetView(V);
	BS_TRUE("une adresse par portée", Host.GetPage().Find(TEXT("address:3")) != nullptr && Host.GetPage().Find(TEXT("address:4")) != nullptr);
	// Retour : héros, puis question avant de renvoyer tout le monde
	Host.Input(EBSMenuInput::Back);
	BS_TRUE("retour au héros", !Host.IsOnTeam() && !Host.HasEvent(TEXT("online.leave")));
	Host.Input(EBSMenuInput::Back);
	BS_TRUE("question avant de fermer le salon", Host.GetConfirm().bOpen && !Host.HasEvent(TEXT("online.leave")));
	Wait(Host, 0.5f);
	BS_TRUE("question propre", PaintFlaws(Host, "coop_quitter").IsEmpty());
	V.Stage = EBSMenuOnlineStage::Loading;
	Host.SetView(V);
	BS_TRUE("chargement : équipe à l'écran", Host.IsOnTeam());

	// Invité : le prêt passe par l'hôte
	V = Lobby(false, 3);
	FBSMenuOnline Guest(Full(), V);
	Guest.Resize(1920.f);
	Wait(Guest, 0.8f);
	BS_TRUE("mon héros montré", Guest.CurrentHero().Id == V.Players[1].Hero);
	// Aller et retour plus rapide que l'hôte : le héros verrouillé est bien celui à l'écran
	Guest.Input(EBSMenuInput::Down);
	Wait(Guest, 0.3f);
	Guest.Input(EBSMenuInput::Up);
	Guest.Input(EBSMenuInput::Accept);
	BS_TRUE("dernier héros redemandé avant le prêt", LastArg(Guest, TEXT("online.hero")) == V.Players[1].Hero);
	int32 AtHero = -1;
	int32 AtReady = -1;
	for (int32 I = 0; I < Guest.Events.Num(); ++I)
	{
		if (Guest.Events[I].Id == FString(TEXT("online.hero"))) { AtHero = I; }
		if (Guest.Events[I].Id == FString(TEXT("online.ready"))) { AtReady = I; }
	}
	BS_TRUE("héros avant prêt", AtHero >= 0 && AtHero < AtReady);
	Guest.Input(EBSMenuInput::Down);
	BS_TRUE("liste bloquée en attendant la réponse", Guest.CurrentHero().Id == V.Players[1].Hero);
	Wait(Guest, 2.2f);
	Guest.Events.Reset();
	Guest.Input(EBSMenuInput::Accept);
	BS_TRUE("prêt demandé", LastArg(Guest, TEXT("online.ready")) == FString(TEXT("1")));
	BS_TRUE("l'étape attend l'hôte", !Guest.IsOnTeam());
	V.Players[1].bReady = true;
	Guest.SetView(V);
	BS_TRUE("étape équipe", Guest.IsOnTeam());
	Guest.Input(EBSMenuInput::Accept);
	BS_TRUE("double appui sans effet", LastArg(Guest, TEXT("online.ready")) == FString(TEXT("1")));
	Wait(Guest, 0.8f);
	BS_TRUE("attente propre", PaintFlaws(Guest, "coop_invite").IsEmpty());
	BS_TRUE("réglages de l'hôte en lecture seule", Guest.GetPage().Find(TEXT("mode")) == nullptr);
	V.Map = Full().Maps[1].Id;
	Guest.Sounds.Reset();
	Guest.SetView(V);
	BS_TRUE("carte changée : un son", Guest.Sounds.Contains(EBSMenuSound::Mode));
	Wait(Guest, 2.1f);
	BS_TRUE("dit encore après deux secondes", ShowsText(Guest, TEXT("L'hôte a changé la carte.")) && PaintFlaws(Guest, "coop_carte_changee").IsEmpty());
	Wait(Guest, 2.5f);
	BS_TRUE("puis la carte s'explique de nouveau", !ShowsText(Guest, TEXT("L'hôte a changé")));
	Guest.Input(EBSMenuInput::Accept);
	BS_TRUE("plus prêt", LastArg(Guest, TEXT("online.ready")) == FString(TEXT("0")));
	V.Players[1].bReady = false;
	Guest.SetView(V);
	BS_TRUE("retour au choix", !Guest.IsOnTeam());
	V.Stage = EBSMenuOnlineStage::Loading;
	V.PingMs = 180;
	Guest.SetView(V);
	Wait(Guest, 0.8f);
	BS_TRUE("chargement propre", PaintFlaws(Guest, "coop_chargement").IsEmpty());
	V.Stage = EBSMenuOnlineStage::Lobby;
	Guest.SetView(V);
	BS_TRUE("lancement annulé : l'invité pas prêt retrouve son choix", !Guest.IsOnTeam());
	// Retour d'une partie : tout le monde revalide
	V = Lobby(false, 3);
	V.Notice.Key = TEXT("status.back_in_lobby");
	FBSMenuOnline Again(Full(), V);
	Again.Resize(1920.f);
	Wait(Again, 0.8f);
	BS_TRUE("retour au salon propre", PaintFlaws(Again, "coop_retour").IsEmpty());
	V.Notice.Key = TEXT("notice.start_timeout");
	Again.SetView(V);
	Wait(Again, 0.3f);
	BS_TRUE("avis visible au salon", PaintFlaws(Again, "coop_avis_salon").IsEmpty());
	// L'hôte ferme : retour à la porte, avec la raison
	V = FBSMenuOnlineView();
	V.Notice.Key = TEXT("notice.host_left");
	Again.SetView(V);
	Wait(Again, 0.5f);
	BS_TRUE("porte et raison", !Again.IsOnTeam() && Again.GetPage().Find(TEXT("host")) != nullptr && PaintFlaws(Again, "coop_hote_parti").IsEmpty());
	BS_PASS;
}

BS_TEST(FBSMenusReconnectTest, "BestSlayer.Menus.Reconnexion")
{
	using namespace BSMenusTestUtil;
	FBSMenuReconnect S(Full().Texts);
	S.Resize(1920.f);
	S.SetSeconds(30.f);
	S.Input(EBSMenuInput::Back);
	BS_TRUE("appui de combat ignoré", !S.GetConfirm().bOpen);
	Wait(S, 1.5f);
	BS_EQ("secondes arrondies au-dessus", S.ShownSeconds(), 29);
	S.SetSeconds(18.2f);
	BS_EQ("le réseau recale le temps", S.ShownSeconds(), 19);
	BS_TRUE("écran propre", PaintFlaws(S, "reconnexion").IsEmpty());
	S.Input(EBSMenuInput::Back);
	BS_TRUE("question d'abord", S.GetConfirm().bOpen && !S.HasEvent(TEXT("online.give_up")));
	Wait(S, 0.4f);
	BS_TRUE("question propre", PaintFlaws(S, "reconnexion_quitter").IsEmpty());
	S.Input(EBSMenuInput::Accept);
	BS_TRUE("Attendre par défaut", !S.GetConfirm().bOpen && !S.HasEvent(TEXT("online.give_up")));
	S.Input(EBSMenuInput::Back);
	Wait(S, 0.4f);
	S.Input(EBSMenuInput::Left);
	if (S.GetConfirm().Page.FocusId() == FString(TEXT("no"))) { S.Input(EBSMenuInput::Right); }
	S.Input(EBSMenuInput::Accept);
	BS_TRUE("abandon confirmé", S.HasEvent(TEXT("online.give_up")));
	S.Events.Reset();
	S.Input(EBSMenuInput::Back);
	S.Input(EBSMenuInput::Accept);
	BS_TRUE("départ demandé une fois", S.Events.Num() == 0 && !S.GetConfirm().bOpen);
	S.Fail(Full().T(TEXT("net.notice.host_left")));
	Wait(S, 0.1f);
	BS_TRUE("départ voulu : accueil tout de suite", S.HasEvent(TEXT("home")));

	// Hôte parti : la raison, puis l'accueil, en moins de trois secondes et une seule fois
	FBSMenuReconnect Gone(Full().Texts);
	Gone.Resize(1920.f);
	Gone.SetSeconds(30.f);
	Wait(Gone, 1.f);
	Gone.Input(EBSMenuInput::Back);
	Gone.Fail(Full().T(TEXT("net.notice.host_left")), true);
	Wait(Gone, 0.3f);
	BS_TRUE("raison à l'écran, question fermée", !Gone.GetConfirm().bOpen && ShowsText(Gone, *Full().T(TEXT("net.notice.host_left"))) && PaintFlaws(Gone, "reconnexion_finie").IsEmpty());
	BS_TRUE("départ de l'hôte : pas une panne", ShowsText(Gone, TEXT("Partie terminée")) && !ShowsText(Gone, TEXT("Connexion perdue")));
	BS_TRUE("le temps de lire", !Gone.HasEvent(TEXT("home")));
	Gone.Input(EBSMenuInput::Accept);
	Wait(Gone, 2.4f);
	BS_TRUE("retour demandé une fois", Gone.Events.Num() == 1 && Gone.Events[0].Id == FString(TEXT("home")));

	// Délai passé sans nouvelle du réseau : l'écran ne reste jamais sans issue
	FBSMenuReconnect Late(Full().Texts);
	Late.Resize(1920.f);
	Late.SetSeconds(2.f);
	Wait(Late, 2.2f);
	BS_TRUE("encore une chance", Late.Events.Num() == 0);
	Wait(Late, 2.7f);
	BS_EQ("jamais négatif", Late.ShownSeconds(), 0);
	BS_TRUE("place rendue, puis accueil", Late.Events.Num() == 2 && Late.Events[0].Id == FString(TEXT("online.give_up")) && Late.Events[1].Id == FString(TEXT("home")));

	// Retour de la liaison : un mot, puis plus rien
	for (const float At : {0.05f, 0.4f, 1.2f})
	{
		FRecorder R;
		BSMenuOnline::PaintBack(R, At, false);
		BS_TRUE("« Reconnecté » passe et s'efface", R.HasText(TEXT("Reconnecté")) == (At < 1.f));
		if (At > 0.3f && At < 1.f) { R.Save("hub_reconnecte"); }
	}
	BS_PASS;
}

BS_TEST(FBSMenuAwayTest, "BestSlayer.Menus.Absence")
{
	using namespace BSMenusTestUtil;
	for (const float W : {1440.f, 1920.f})
	{
		for (const FString& Why : {BS_TR("Tu as quitté la fenêtre : la partie t'attend."), BS_TR("Ta manette s'est coupée : la partie t'attend.")})
		{
			FBSMenuRun Run;
			Run.Hero = TEXT("fantassin");
			Run.Wave = 7;
			Run.FinalWave = 15;
			Run.Health = 86.f;
			Run.MaxHealth = 120.f;
			Run.Away = Why;
			FBSMenuPause Pause(Full(), Run);
			Pause.Resize(W);
			Pause.Tick(1.f);
			BS_TRUE("la pause dit pourquoi", PaintFlaws(Pause, W < 1500.f ? "pause_absence_4_3" : "pause_absence", W).IsEmpty() && ShowsText(Pause, TEXT("la partie t'attend")));
		}
	}
	const FString Said = BS_TR("Manette coupée : joue au clavier");
	for (const float At : {0.4f, 3.3f})
	{
		FRecorder R;
		BSMenuOnline::PaintNote(R, At, Said, false);
		BS_TRUE("le mot passe et s'efface", R.HasText(*Said) == (At < BSMenuOnline::NoteS));
		if (At < 1.f) { R.Save("note_manette"); }
	}
	BS_PASS;
}

BS_TEST(FBSMenusReportTest, "BestSlayer.Menus.SignalerUnBug")
{
	using namespace BSMenusTestUtil;
	FBSFlatJson Alpha;
	Alpha.AddText(TEXT("version"), TEXT("0.2.0"));
	Alpha.AddNumber(TEXT("build"), 4.f);
	Alpha.AddText(TEXT("bug_report_version_param"), TEXT("entry.1 a"));
	BS_TRUE("sans adresse, rien", BSMenuCatalog::BugUrl(Alpha, 9).IsEmpty());
	for (const TCHAR* Bad : {TEXT("file:///c:/x.exe"), TEXT("http://exemple.fr"), TEXT("calc.exe")})
	{
		FBSFlatJson Wrong = Alpha;
		Wrong.AddText(TEXT("bug_report_url"), Bad);
		BS_TRUE("page web sûre seulement", BSMenuCatalog::BugUrl(Wrong, 9).IsEmpty());
	}
	FBSFlatJson Good = Alpha;
	Good.AddText(TEXT("bug_report_url"), TEXT("https://exemple.fr/f"));
	BS_TRUE("version en paramètre", BSMenuCatalog::BugUrl(Good, 9) == FString(TEXT("https://exemple.fr/f?entry.1%20a=0.2.0-b4-d9")));
	FBSFlatJson More = Alpha;
	More.AddText(TEXT("bug_report_url"), TEXT("https://exemple.fr/f?a=1"));
	BS_TRUE("ajoutée aux autres paramètres", BSMenuCatalog::BugUrl(More, 9) == FString(TEXT("https://exemple.fr/f?a=1&entry.1%20a=0.2.0-b4-d9")));

	const auto PressReport = [](FBSMenuScreen& S)
	{
		const FBSMenuItem* It = S.GetPage().Find(TEXT("bug"));
		if (It == nullptr) { return false; }
		S.PointerDown(FBSMenuPoint{It->Rect.X + 10.f, It->Rect.Y + 10.f});
		return S.HasEvent(TEXT("bug"));
	};
	FBSMenuHome Home(Slice(), Profile());
	Home.Resize(1920.f);
	Wait(Home, 1.f);
	BS_TRUE("bouton à l'accueil", PressReport(Home));
	FBSMenuPause Pause(Slice(), Run());
	Pause.Resize(1920.f);
	Wait(Pause, 1.f);
	BS_TRUE("bouton en pause", PressReport(Pause));
	// Sans adresse, le bouton n'existe pas ; un fichier abîmé est nommé à l'accueil, qui s'ouvre quand même
	FBSMenuFiles Broken = LoadFiles();
	Broken.Alpha = FBSFlatJson();
	Broken.Meta = FBSFlatJson();
	Broken.Damaged = {TEXT("meta.json"), TEXT("alpha.json")};
	FBSMenuCatalog Hurt;
	TArray<FString> Errors;
	BS_TRUE("catalogue debout", BSMenuCatalog::Build(Broken, BSMenuCatalog::ShortRun(), Hurt, Errors));
	BS_TRUE("fichiers nommés", Hurt.DataNotice.Contains(TEXT("meta.json, alpha.json")));
	BS_TRUE("rien quand tout va bien", Slice().DataNotice.IsEmpty() && !Slice().Version.IsEmpty() && !Slice().BugUrl.IsEmpty());
	for (const float W : {1440.f, 1920.f})
	{
		FBSMenuHome Warned(Hurt, Profile());
		Warned.Resize(W);
		Wait(Warned, 2.f);
		BS_TRUE("pas de bouton", Warned.GetPage().Find(TEXT("bug")) == nullptr);
		BS_TRUE("avis lisible", PaintFlaws(Warned, W < 1500.f ? "accueil_abime_4_3" : "accueil_abime", W).IsEmpty());
	}
	FBSMenuPause Quiet(Hurt, Run());
	Quiet.Resize(1920.f);
	BS_TRUE("ni en pause", Quiet.GetPage().Find(TEXT("bug")) == nullptr);
	BS_PASS;
}

BS_TEST(FBSMenusPauseTest, "BestSlayer.Menus.Pause")
{
	using namespace BSMenusTestUtil;
	for (const float W : {1440.f, 1920.f, 2520.f})
	{
		FBSMenuPause Pause(Slice(), Run());
		Pause.Resize(W);
		Wait(Pause, 1.f);
		BS_TRUE("pause lisible", PaintFlaws(Pause, W < 1500.f ? "pause_4_3" : (W > 2000.f ? "pause_21_9" : "pause"), W).IsEmpty());
		Pause.Input(EBSMenuInput::Details);
		Wait(Pause, 0.5f);
		BS_TRUE("combos lisibles", PaintFlaws(Pause, W < 1500.f ? "pause_combos_4_3" : (W > 2000.f ? "pause_combos_21_9" : "pause_combos"), W).IsEmpty());
		Pause.Input(EBSMenuInput::Back);
		BS_FALSE("Retour ferme d'abord les combos", Pause.HasEvent(TEXT("resume")));
		Pause.Input(EBSMenuInput::Back);
		BS_TRUE("puis reprend la partie", Pause.HasEvent(TEXT("resume")));
	}
	// Suspendre : proposé tout de suite entre deux vagues, annoncé pour la fin de la vague pendant un combat
	for (const bool bNow : {true, false})
	{
		FBSMenuRun Held = Run();
		Held.bSuspendExists = true;
		Held.bSuspendNow = bNow;
		Held.SuspendWhy = bNow ? TEXT("") : BS_TR("Disponible une fois le boss vaincu");
		FBSMenuPause Pause(Slice(), Held);
		Pause.Resize(1920.f);
		Wait(Pause, 1.f);
		const FBSMenuItem* Item = Pause.GetPage().Find(TEXT("suspend"));
		BS_TRUE("ligne présente", Item != nullptr && Item->bEnabled == bNow);
		{
			// La dernière entrée ne touche pas « Cette partie », et tout tient au-dessus du bas de l'écran
			FRecorder Low;
			Pause.Paint(Low);
			const FBSMenuItem* Last = Pause.GetPage().Find(TEXT("leave"));
			float Title = 0.f;
			for (const FRecorder::FLine& L : Low.Lines) { if (L.Text.Contains(TEXT("CETTE PARTIE"))) { Title = L.Y; } }
			BS_TRUE("bloc de la partie sous le menu", Last != nullptr && Title > Last->Rect.Bottom() + 20.f && Title < 830.f);
		}
		BS_TRUE("pause avec suspension lisible", PaintFlaws(Pause, bNow ? "pause_suspendre" : "pause_suspendre_plus_tard").IsEmpty());
		if (!bNow) { continue; }
		Held.SuspendLoss = BS_SAY("La reprise ne rendra pas « %s » ni « %s ». Ta partie, elle, est gardée.", BS_TR("Marchand Louche"), BS_TR("Portail de la Faille"));
		FBSMenuPause Risk(Slice(), Held);
		Risk.Resize(1920.f);
		for (int32 I = 0; I < 3; ++I) { Risk.Input(EBSMenuInput::Down); }
		Risk.Input(EBSMenuInput::Accept);
		Wait(Risk, 0.6f);
		BS_TRUE("perte annoncée", Risk.GetConfirm().bOpen && !Risk.HasEvent(TEXT("suspend")));
		BS_TRUE("annonce lisible", PaintFlaws(Risk, "pause_suspendre_perte").IsEmpty());
	}
	{
		// Touches changées par le joueur : les combos les écrivent, plus celles d'origine
		FBSMenuRun Mine = Run();
		Mine.AttackKey[0] = TEXT("K");
		FBSMenuPause Pause(Slice(), Mine);
		Pause.Input(EBSMenuInput::Details);
		Wait(Pause, 1.f);
		FRecorder R;
		Pause.Paint(R);
		BS_TRUE("combos aux touches du joueur", R.HasText(TEXT("K")) && !R.HasText(TEXT("Clic G")));
	}
	// Longue partie : 20 objets, 8 augments, transformations et mutateurs ; chaque nom et chaque effet se lit
	for (const float W : {1440.f, 1920.f, 2520.f})
	{
		FBSMenuRun Long = Run();
		Long.Picked.Reset();
		const TCHAR* Tiers[] = {TEXT("commun"), TEXT("rare"), TEXT("super_rare"), TEXT("epique"), TEXT("legendaire"), TEXT("unique")};
		const TArray<FBSMenuPicked> Some = Loot();
		for (int32 I = 0; I < 28; ++I)
		{
			FBSMenuPicked Item = Some[I % 3];
			Item.bAugment = I >= 20;
			Item.Id = FString(TEXT("objet_")) + FString::FromInt(I);
			Item.Name = FString(I % 4 == 0 ? BS_SAMPLE("Cape du Dernier Souffle ", "Cape of the Last Breath ") : BS_SAMPLE("Lame de renfort ", "Backup Blade ")) + FString::FromInt(I);
			Item.Rarity = Tiers[(I * 5) % 6];
			Item.Description = FString::FromInt(I) + BS_SAMPLE(" : ton dash foudroie et étourdit les ennemis que tu traverses, et rend 5 % de PV si l'un d'eux tombe avant la fin.", ": your dash shocks and stuns the enemies you pass through, and restores 5% HP if one of them dies before it ends.");
			Item.Count = I % 5 == 0 ? 3 : 1;
			Long.Picked.Add(Item);
		}
		Long.Forms = {{BS_TR("Horloger"), BS_SAMPLE("Tes recharges tournent 15 % plus vite.", "Your cooldowns run 15% faster."), FBSMenuColor::Hex(0x9FD8D2)}, {BS_TR("Lame de l'Aube"), BS_SAMPLE("Le finisher projette une onde qui traverse les ennemis.", "The finisher sends out a wave that pierces enemies."), FBSMenuColor::Hex(0x6FA8FF)}};
		// La forge a ses cases aussi : deux mutations et l'autre dette
		for (const FString& Toll : {FString(BS_SAMPLE("dash 20 % plus lent", "dash 20% slower")), FString(BS_SAMPLE("−7 % de PV max", "−7% max HP")), FString()})
		{
			Long.Forge.Add(FBSMenuNote{BS_SAMPLE("Gemme de renfort ", "Backup Gem ") + FString::FromInt(Long.Forge.Num()), BS_SAMPLE("Ton coup final ouvre une faille qui blesse tout ce qui la traverse.", "Your finisher opens a rift that hurts everything crossing it."), FBSMenuColor::Hex(0xE8A25A), FString(), BS_TR("Mutation"), Toll});
		}
		FBSMenuPause Full(Slice(), Long);
		Full.Resize(W);
		BS_TRUE("liste dense", Full.IsDense());
		Wait(Full, 1.f);
		Full.Input(EBSMenuInput::Up);
		BS_TRUE("haut et bas restent dans le menu", Full.GetPage().FocusId() == FString(TEXT("leave")));
		Full.Input(EBSMenuInput::Right);
		TArray<int32> Read;
		// À la manette : chaque rangée de gauche à droite, jusqu'en bas
		for (int32 Guard = 0; Guard < 200; ++Guard)
		{
			const int32 Here = Full.ChosenTile();
			if (!Read.Contains(Here))
			{
				Read.Add(Here);
				FRecorder C(W);
				Full.Paint(C);
				// L'effet est coupé en lignes : recollées, elles redonnent la phrase entière
				FString Joined;
				for (const FRecorder::FLine& Line : C.Lines)
				{
					if (Line.Y > 930.f && Line.Y < 1000.f && Line.X > 600.f) { Joined = Joined.IsEmpty() ? Line.Text : Joined + FString(TEXT(" ")) + Line.Text; }
				}
				BS_TRUE("nom lisible", C.HasText(Full.ChosenName()));
				BS_TRUE("effet écrit en entier", Joined == Full.ChosenEffect());
			}
			Full.Input(EBSMenuInput::Right);
			if (Full.ChosenTile() != Here) { continue; }
			for (int32 K = 0; K < 3; ++K)
			{
				const int32 Was = Full.ChosenTile();
				Full.Input(EBSMenuInput::Left);
				if (Full.ChosenTile() == Was) { break; }
			}
			if (Full.GetPage().FocusId().StartsWith(TEXT("tile:")) == false) { Full.Input(EBSMenuInput::Right); }
			const int32 Row = Full.ChosenTile();
			Full.Input(EBSMenuInput::Down);
			if (Full.ChosenTile() == Row) { break; }
		}
		BS_TRUE("toutes les cases se lisent à la manette", Read.Num() == 28 + 3 + 2 + 1);
		Wait(Full, 0.5f);
		BS_TRUE("bas de la longue liste propre", PaintFlaws(Full, W < 1500.f ? "pause_longue_4_3" : (W > 2000.f ? "pause_longue_21_9" : "pause_longue"), W).IsEmpty());
		// À la souris : la molette remonte jusqu'à la première case, le survol la choisit
		for (int32 I = 0; I < 40; ++I) { Full.Wheel(1.f); }
		const FBSMenuItem* First = Full.GetPage().Find(TEXT("tile:0"));
		BS_TRUE("la molette ramène en haut", First != nullptr);
		if (First)
		{
			const FBSMenuPoint At{First->Rect.X + 20.f, First->Rect.Y + 10.f};
			Full.PointerMove({5.f, 5.f});
			Full.PointerMove(At);
			BS_TRUE("le survol choisit", Full.ChosenTile() == 0);
			Full.PointerDown(At);
			BS_TRUE("un clic sur un objet ne quitte rien", Full.Events.Num() == 0);
		}
		BS_TRUE("haut de la longue liste propre", PaintFlaws(Full, W < 1500.f ? "pause_longue_haut_4_3" : "pause_longue_haut", W).IsEmpty());
		// La molette descend jusqu'au bout, focus dans la liste compris
		for (int32 I = 0; I < 40; ++I) { Full.Wheel(-1.f); }
		BS_TRUE("la molette descend jusqu'en bas", Full.GetPage().Find(TEXT("tile:33")) != nullptr);
		BS_TRUE("le détail suit la molette", Full.GetPage().FocusId() == FString(TEXT("tile:")) + FString::FromInt(Full.ChosenTile()));
		// Changer de résolution garde la case choisie à l'écran et sous le focus
		const int32 Kept = Full.ChosenTile();
		for (const float Other : {1440.f, 1920.f, W})
		{
			Full.Resize(Other);
			BS_TRUE("case gardée", Full.ChosenTile() == Kept && Full.GetPage().FocusId() == FString(TEXT("tile:")) + FString::FromInt(Kept));
		}
		Full.Input(EBSMenuInput::Details);
		Full.Input(EBSMenuInput::Details);
		BS_TRUE("les combos rendent la case choisie", Full.GetPage().FocusId() == FString(TEXT("tile:")) + FString::FromInt(Kept));
		Full.Input(EBSMenuInput::Details);
		BS_FALSE("combos ouverts : les cases s'effacent", Full.GetPage().Find(TEXT("tile:0")) != nullptr);
	}
	// En ligne : la partie continue, rien ne se suspend, et chaque sortie prévient le réseau une fois
	for (const bool bHost : {true, false})
	{
		FBSMenuRun Net = Run();
		Net.bOnline = true;
		Net.bHost = bHost;
		Net.bSuspendExists = true;
		Net.bSuspendNow = true;
		for (const TCHAR* Exit : {TEXT("home"), TEXT("quit")})
		{
			FBSMenuPause Pause(Slice(), Net);
			Pause.Resize(1920.f);
			Wait(Pause, 1.f);
			BS_TRUE("ni suspendre, ni abandon, ni hub", Pause.GetPage().Find(TEXT("suspend")) == nullptr && Pause.GetPage().Find(TEXT("abandon")) == nullptr && Pause.GetPage().Find(TEXT("hub")) == nullptr);
			BS_TRUE("dit que la partie continue", ShowsText(Pause, TEXT("La partie continue")) && PaintFlaws(Pause, "pause_en_ligne").IsEmpty());
			OpenExits(Pause);
			while (!(Pause.GetPage().FocusId() == FString(Exit))) { Pause.Input(EBSMenuInput::Down); }
			Pause.Input(EBSMenuInput::Accept);
			Wait(Pause, 0.3f);
			BS_TRUE("question d'abord", Pause.GetConfirm().bOpen && Pause.Events.Num() == 0 && PaintFlaws(Pause, bHost ? "pause_en_ligne_hote" : "pause_en_ligne_invite").IsEmpty());
			Pause.Input(EBSMenuInput::Left);
			if (Pause.GetConfirm().Page.FocusId() == FString(TEXT("no"))) { Pause.Input(EBSMenuInput::Right); }
			Pause.Input(EBSMenuInput::Accept);
			BS_TRUE("réseau prévenu une fois, puis sortie", Pause.Events.Num() == 2 && Pause.Events[0].Id == FString(TEXT("online.leave")) && Pause.Events[1].Id == FString(Exit));
		}
	}
	FBSMenuPause P(Slice(), Run());
	BS_FALSE("quelques objets : tout en clair", P.IsDense());
	P.Resize(1920.f);
	BS_TRUE("aucune sortie à côté d'Options", P.GetPage().Find(TEXT("abandon")) == nullptr && P.GetPage().Find(TEXT("quit")) == nullptr);
	OpenExits(P);
	Wait(P, 1.f);
	BS_TRUE("les quatre sorties, lisibles", PaintFlaws(P, "pause_quitter").IsEmpty() && P.GetPage().Find(TEXT("home")) != nullptr && P.GetPage().Find(TEXT("quit")) != nullptr);
	BS_TRUE("le curseur se pose sur Retour", P.GetPage().FocusId() == FString(TEXT("stay")));
	P.Input(EBSMenuInput::Back);
	BS_TRUE("Retour rend le menu, pas la partie", P.GetPage().FocusId() == FString(TEXT("leave")) && P.Events.Num() == 0);
	OpenExits(P);
	while (P.GetPage().FocusId() != FString(TEXT("abandon")))
	{
		P.Input(EBSMenuInput::Down);
	}
	P.Input(EBSMenuInput::Accept);
	BS_TRUE("abandonner se confirme", P.GetConfirm().bOpen);
	P.Input(EBSMenuInput::Accept);
	BS_FALSE("Non par défaut", P.HasEvent(TEXT("abandon")));
	P.Input(EBSMenuInput::Accept);
	P.Input(EBSMenuInput::Left);
	const bool bYes = P.GetConfirm().Page.FocusId() != FString(TEXT("no"));
	if (!bYes)
	{
		P.Input(EBSMenuInput::Right);
	}
	P.Input(EBSMenuInput::Accept);
	BS_TRUE("oui abandonne", P.HasEvent(TEXT("abandon")));
	BS_PASS;
}

BS_TEST(FBSMenusEndTest, "BestSlayer.Menus.FinDePartie")
{
	using namespace BSMenusTestUtil;
	for (const bool bWon : {true, false})
	{
		for (const float W : {1440.f, 1920.f, 2520.f})
		{
			FBSMenuEnd EndScreen(Slice(), End(bWon));
			EndScreen.Resize(W);
			// Le joueur martèle encore l'attaque : rien ne part avant le calme
			EndScreen.Tick(1.f / 60.f);
			EndScreen.Input(EBSMenuInput::Accept);
			BS_FALSE("verrou de départ", EndScreen.IsReady() || EndScreen.HasEvent(TEXT("replay")));
			Wait(EndScreen, 5.f);
			BS_TRUE("prêt", EndScreen.IsReady());
			const char* Name = bWon ? (W < 1500.f ? "victoire_4_3" : (W > 2000.f ? "victoire_21_9" : "victoire")) : (W < 1500.f ? "defaite_4_3" : (W > 2000.f ? "defaite_21_9" : "defaite"));
			BS_TRUE("écran de fin lisible", PaintFlaws(EndScreen, Name, W).IsEmpty());
			EndScreen.Input(EBSMenuInput::Accept);
			BS_TRUE("Rejouer", EndScreen.HasEvent(TEXT("replay")));
		}
	}
	// Le record annoncé est celui de la longueur jouée, victoire ou défaite, aux trois largeurs
	for (const float W : {1440.f, 1920.f, 2520.f})
	{
		for (int32 I = 0; I < 8; ++I)
		{
			const bool bWon = (I & 1) != 0;
			const bool bShort = (I & 2) != 0;
			const bool bNew = (I & 4) != 0;
			FBSMenuEndRun Run = End(bWon);
			Run.Mastery.Record = {bShort, bNew, 311.f, 0.8f};
			FBSMenuEnd Told(Slice(), Run);
			Told.Resize(W);
			Wait(Told, 5.f);
			const TCHAR* const Want = bNew ? (bShort ? TEXT("Nouveau record en partie courte") : TEXT("Nouveau record en partie complète"))
				: (bShort ? TEXT("Record en partie courte : 5:11 à 80 %") : TEXT("Record en partie complète : 5:11 à 80 %"));
			BS_TRUE("record de sa longueur, lisible", PaintFlaws(Told, (std::string("fin_record_") + std::to_string(I)).c_str(), W).IsEmpty() && ShowsText(Told, Want));
		}
	}
	BS_TRUE("aucun record : rien n'est écrit", BSMenuEndModel::RecordText(FBSMenuRunRecord()).IsEmpty());
	// Le lieu suit l'arène de la partie : chaque arène du jeu a son image de victoire et de défaite, sans défaut de texte dessus
	for (const FBSMenuChoice& Arena : Full().Maps)
	{
		for (const bool bWon : {true, false})
		{
			FBSMenuEndRun Run = End(bWon);
			Run.Map = Arena.Id;
			FBSMenuEnd There(Full(), Run);
			There.Resize(1920.f);
			Wait(There, 5.f);
			const FString Place = BSMenuEndModel::PlaceFile(Full(), Arena.Id, bWon);
			BS_TRUE("son arène, pas une autre", Place.Contains(FString(TEXT("fin_")) + Arena.Id + FString(TEXT("_"))));
			BS_TRUE("fin lisible sur chaque arène", PaintFlaws(There, (std::string("fin_") + TCHAR_TO_UTF8(*Arena.Id) + (bWon ? "_victoire" : "_defaite")).c_str()).IsEmpty());
		}
	}
	BS_TRUE("arène inconnue : la Fonderie", BSMenuEndModel::PlaceFile(Full(), TEXT("nulle_part"), true) == FString(TEXT("fin_fonderie_victoire.jpg")));
	// En ligne : l'équipe rejoue ensemble ; partir prévient le réseau une fois, l'hôte confirme
	for (const bool bHost : {true, false})
	{
		FBSMenuEndRun Net = End(true);
		Net.bOnline = true;
		Net.bHost = bHost;
		FBSMenuEnd Team(Slice(), Net);
		Team.Resize(1440.f);
		Wait(Team, 5.f);
		BS_TRUE("rejouer ensemble", ShowsText(Team, TEXT("Rejouer ensemble")) && PaintFlaws(Team, "fin_en_ligne_4_3", 1440.f).IsEmpty());
		Team.Input(EBSMenuInput::Accept);
		BS_TRUE("rejouer garde la liaison", Team.Events.Num() == 1 && Team.Events[0].Id == FString(TEXT("replay")));
		Team.Events.Reset();
		FBSMenuEnd Alone(Slice(), Net);
		Alone.Resize(1920.f);
		Wait(Alone, 5.f);
		Alone.Input(EBSMenuInput::Back);
		Alone.Events.Reset();
		Alone.GoOffline();
		BS_TRUE("session finie pendant le bilan : plus d'équipe à quitter", !Alone.GetConfirm().bOpen && !ShowsText(Alone, TEXT("Rejouer ensemble")));
		Alone.Input(EBSMenuInput::Back);
		BS_TRUE("aucun départ envoyé", !Alone.HasEvent(TEXT("online.leave")) && Alone.Events.Num() == 1);
		Team.Input(EBSMenuInput::Back);
		BS_TRUE("l'hôte confirme", Team.GetConfirm().bOpen == bHost && (Team.Events.Num() == 0) == bHost);
		if (bHost)
		{
			Team.Input(EBSMenuInput::Left);
			if (Team.GetConfirm().Page.FocusId() == FString(TEXT("no"))) { Team.Input(EBSMenuInput::Right); }
			Team.Input(EBSMenuInput::Accept);
		}
		BS_TRUE("réseau prévenu une fois, puis accueil", Team.Events.Num() == 2 && Team.Events[0].Id == FString(TEXT("online.leave")) && Team.Events[1].Id == FString(TEXT("home")));
	}
	// Clavier posé, manette prise : la pastille du bouton change aussitôt, le focus reste
	FBSMenuEnd Swap(Slice(), End(true));
	Swap.Resize(1920.f);
	Wait(Swap, 5.f);
	Swap.Input(EBSMenuInput::Right);
	const FString Held = Swap.GetPage().FocusId();
	BS_TRUE("clavier", Swap.GetPage().Find(TEXT("replay"))->Tag == FString(TEXT("Entrée")));
	Swap.Env.bPad = true;
	Swap.Tick(1.f / 60.f);
	BS_TRUE("manette", Swap.GetPage().Find(TEXT("replay"))->Tag == FString(TEXT("A")));
	BS_TRUE("focus gardé", Swap.GetPage().FocusId() == Held);
	// Dégâts : les coups inconnus du kit finissent dans « autres », la somme des parts fait 1
	const TArray<FBSMenuSource> Rows = BSMenuEndModel::Sources(Slice(), End(true));
	float Sum = 0.f;
	for (const FBSMenuSource& S : Rows)
	{
		Sum += S.Share;
	}
	BS_NEAR("parts", Sum, 1.f, 0.01);
	BS_TRUE("du plus fort au plus faible", Rows.Num() > 1 && Rows[0].Damage >= Rows[1].Damage);
	BS_PASS;
}

BS_TEST(FBSMenusOptionsTest, "BestSlayer.Menus.Options")
{
	using namespace BSMenusTestUtil;
	FBSMenuSettings Broken;
	Broken.Master = 9.f;
	Broken.HudScale = -2.f;
	Broken.Colorblind = 12;
	const FBSMenuSettings Fixed = BSMenuOptions::Clamp(Broken);
	BS_NEAR("volume borné", Fixed.Master, 1.f, 1e-4);
	BS_TRUE("HUD borné", Fixed.HudScale > 0.4f);
	// Bornes de hud.json, les mêmes que le HUD de la partie : aucun cran ne reste sans effet
	BSMenuOptions::SetHudBounds(LoadFiles().Hud);
	BS_NEAR("taille au plus bas", Fixed.HudScale, 0.75f, 1e-4);
	Broken.HudScale = 9.f;
	Broken.HudOpacity = 0.f;
	BS_NEAR("taille au plus haut", BSMenuOptions::Clamp(Broken).HudScale, 1.25f, 1e-4);
	BS_NEAR("opacité au plus bas", BSMenuOptions::Clamp(Broken).HudOpacity, 0.5f, 1e-4);
	BS_TRUE("chaque réglage s'explique", !BSMenuOptions::HelpOf(TEXT("reserve")).IsEmpty() && BSMenuOptions::HelpOf(TEXT("close")).IsEmpty());
	BS_TRUE("daltonien borné", Fixed.Colorblind >= 0 && Fixed.Colorblind <= 3);
	FBSMenuOptionsScreen S(Slice().Texts, FBSMenuSettings(), true, false);
	S.Resize(1920.f);
	const char* Names[] = {"options_jeu", "options_ecran", "options_graphismes", "options_audio", "options_confort", "options_commandes"};
	for (int32 I = 0; I < 6; ++I)
	{
		Wait(S, 0.5f);
		BS_EQ("onglet", S.GetTab(), I);
		if (I < 4)
		{
			S.Input(EBSMenuInput::Down);
			Wait(S, 0.3f);
		}
		BS_TRUE("onglet lisible", PaintFlaws(S, Names[I]).IsEmpty());
		for (const FBSMenuItem& A : S.GetPage().Items)
		{
			BS_TRUE("ligne au-dessus de l'aide", A.Rect.Bottom() < 905.f || A.Id == FString(TEXT("close")) || A.Id == FString(TEXT("defaults")) || A.Id == FString(TEXT("default_keys")));
		}
		S.Input(EBSMenuInput::NextTab);
	}
	S.Input(EBSMenuInput::Back);
	BS_TRUE("fermer", S.HasEvent(TEXT("close")));
	BS_PASS;
}

BS_TEST(FBSMenusVideoTest, "BestSlayer.Menus.Video")
{
	using namespace BSMenusTestUtil;
	for (const float W : {1440.f, 1920.f, 2520.f})
	{
		const bool bMain = W > 1900.f && W < 2000.f;
		FBSMenuOptionsScreen S(Slice().Texts, FBSMenuSettings(), true, !bMain);
		FBSMenuMachine Pc;
		Pc.WindowLines = {0, 720, 900, 1080};
		Pc.Bench = BS_SAY("Carte : %d. Processeur : %d. Une RTX 3070 fait environ 500.", 312, 184);
		Pc.ForProfile = [](const FBSMenuSettings& Old, int32 Profile)
		{
			FBSMenuSettings New = Old;
			New.Profile = Profile;
			New.Quality = Profile == 2 ? 3 : 2;
			New.bHardwareRays = Profile != 1;
			return New;
		};
		S.SetMachine(Pc);
		S.Resize(W);
		const auto Row = [&S](const TCHAR* Id) { return S.GetPage().Find(Id); };
		for (int32 Tab = 0; Tab < 3; ++Tab)
		{
		if (Tab > 0) { S.Input(EBSMenuInput::NextTab); }
		Wait(S, 0.6f);
		for (const FBSMenuItem& A : S.GetPage().Items)
		{
			if (!A.Id.StartsWith(TEXT("tab:")) && !(A.Id == FString(TEXT("close"))) && !(A.Id == FString(TEXT("defaults")))) { BS_FALSE("chaque ligne s'explique", BSMenuOptions::HelpOf(A.Id).IsEmpty()); }
			BS_TRUE("au-dessus de l'aide", A.Rect.Bottom() < 905.f || A.Id == FString(TEXT("close")) || A.Id == FString(TEXT("defaults")));
			for (const FBSMenuItem& B : S.GetPage().Items)
			{
				if (!(A.Id == B.Id)) { BS_FALSE("deux lignes séparées", A.Rect.X < B.Rect.Right() && B.Rect.X < A.Rect.Right() && A.Rect.Y < B.Rect.Bottom() && B.Rect.Y < A.Rect.Bottom()); }
			}
		}
		// Bas, bas, bas… : toute la page se lit à la manette, d'une colonne à l'autre
		TArray<FString> Seen;
		for (int32 I = 0; I < 40; ++I)
		{
			S.Input(EBSMenuInput::Down);
			if (!Seen.Contains(S.GetPage().FocusId())) { Seen.Add(S.GetPage().FocusId()); }
		}
		for (const FBSMenuItem& A : S.GetPage().Items) { if (A.bEnabled && !A.Id.StartsWith(TEXT("tab:"))) { BS_TRUE("ligne atteinte", Seen.Contains(A.Id)); } }
		for (int32 I = 0; I < 40 && !S.GetPage().FocusId().StartsWith(TEXT("tab:")); ++I) { S.Input(EBSMenuInput::Up); }
		BS_TRUE("et l'on remonte aux onglets", S.GetPage().FocusId().StartsWith(TEXT("tab:")));
		if (Tab == 1)
		{
			BS_TRUE("plein écran fenêtré : pas de taille à choisir", !Row(TEXT("window_size"))->bEnabled);
			BS_TRUE("page écran propre", PaintFlaws(S, W < 1500.f ? "options_ecran_4_3" : (bMain ? "options_ecran_pc" : "options_ecran_21_9"), W).IsEmpty());
			Pc.bWindow = false;
			S.SetMachine(Pc);
			BS_TRUE("dans l'éditeur : sa fenêtre n'est pas la nôtre", !Row(TEXT("window"))->bEnabled && !Row(TEXT("window_size"))->bEnabled && Row(TEXT("fps"))->bEnabled);
			BS_TRUE("page de l'éditeur propre", PaintFlaws(S, "options_ecran_editeur", W).IsEmpty());
			Pc.bWindow = true;
			S.SetMachine(Pc);
		}
		}

		S.Input(EBSMenuInput::Down);
		BS_TRUE("la première ligne est le profil", S.GetPage().FocusId() == FString(TEXT("profile")));
		S.Input(EBSMenuInput::Right);
		S.Input(EBSMenuInput::Right);
		BS_TRUE("60 images/s : sans rayons matériels", S.GetSettings().Profile == 1 && !S.GetSettings().bHardwareRays);
		Wait(S, 0.4f);
		BS_TRUE("page vidéo propre", PaintFlaws(S, W < 1500.f ? "options_video_4_3" : (bMain ? "options_video_pc" : "options_video_21_9"), W).IsEmpty());
		while (!(S.GetPage().FocusId() == FString(TEXT("rays")))) { S.Input(EBSMenuInput::Down); }
		S.Input(EBSMenuInput::Right);
		BS_TRUE("un réglage touché : profil personnalisé", S.GetSettings().Profile == 3 && S.GetSettings().bHardwareRays && Row(TEXT("profile"))->Value == FString(TEXT("Personnalisée")));
		Pc.bRays = false;
		S.SetMachine(Pc);
		BS_TRUE("carte sans rayons : dit et grisé", !Row(TEXT("rays"))->bEnabled && Row(TEXT("rays"))->Value.Contains(TEXT("Non pris en charge")));
	}
	FBSMenuOptionsScreen Fresh(Slice().Texts, FBSMenuSettings(), true, false);
	Fresh.Resize(1920.f);
	Fresh.Input(EBSMenuInput::NextTab);
	Fresh.Input(EBSMenuInput::NextTab);
	BS_TRUE("PC inconnu : aucun profil promis", Fresh.GetPage().Find(TEXT("profile")) == nullptr && Fresh.GetPage().Find(TEXT("measure")) == nullptr);
	BS_PASS;
}

/** Chaque ligne d'image, de son et de conduite change bien son réglage : aucune n'est décorative. */
BS_TEST(FBSMenusOptionsRowsTest, "BestSlayer.Menus.OptionsLignes")
{
	using namespace BSMenusTestUtil;
	struct FRow { int32 Tab; const TCHAR* Id; bool (*Moved)(const FBSMenuSettings&, const FBSMenuSettings&); };
	const FRow Rows[] = {
		{0, TEXT("vertical"), [](const FBSMenuSettings& A, const FBSMenuSettings& B) { return A.VerticalLook != B.VerticalLook; }},
		{0, TEXT("invert_x"), [](const FBSMenuSettings& A, const FBSMenuSettings& B) { return A.bInvertX != B.bInvertX; }},
		{0, TEXT("dead_zone"), [](const FBSMenuSettings& A, const FBSMenuSettings& B) { return A.StickDeadZone != B.StickDeadZone; }},
		{1, TEXT("brightness"), [](const FBSMenuSettings& A, const FBSMenuSettings& B) { return A.Brightness != B.Brightness; }},
		{1, TEXT("show_fps"), [](const FBSMenuSettings& A, const FBSMenuSettings& B) { return A.bShowFps != B.bShowFps; }},
		{1, TEXT("sharpness"), [](const FBSMenuSettings& A, const FBSMenuSettings& B) { return A.Sharpness != B.Sharpness; }},
		{2, TEXT("textures"), [](const FBSMenuSettings& A, const FBSMenuSettings& B) { return A.Textures != B.Textures; }},
		{2, TEXT("distance"), [](const FBSMenuSettings& A, const FBSMenuSettings& B) { return A.ViewDistance != B.ViewDistance; }},
		{2, TEXT("gi"), [](const FBSMenuSettings& A, const FBSMenuSettings& B) { return A.GlobalLight != B.GlobalLight; }},
		{2, TEXT("reflections"), [](const FBSMenuSettings& A, const FBSMenuSettings& B) { return A.Reflections != B.Reflections; }},
		{2, TEXT("blur"), [](const FBSMenuSettings& A, const FBSMenuSettings& B) { return A.bMotionBlur != B.bMotionBlur; }},
		{3, TEXT("background"), [](const FBSMenuSettings& A, const FBSMenuSettings& B) { return A.bBackgroundSound != B.bBackgroundSound; }},
	};
	for (const FRow& R : Rows)
	{
		FBSMenuOptionsScreen S(Slice().Texts, FBSMenuSettings(), true, false);
		S.Resize(1920.f);
		for (int32 I = 0; I < R.Tab; ++I) { S.Input(EBSMenuInput::NextTab); }
		BS_TRUE("ligne présente", S.GetPage().Find(R.Id) != nullptr);
		for (int32 I = 0; I < 40 && !(S.GetPage().FocusId() == FString(R.Id)); ++I) { S.Input(EBSMenuInput::Down); }
		BS_TRUE("ligne atteinte", S.GetPage().FocusId() == FString(R.Id));
		S.Input(EBSMenuInput::Right);
		BS_TRUE("réglage changé", R.Moved(S.GetSettings(), FBSMenuSettings()));
		if (R.Tab == 1 && FString(R.Id) == FString(TEXT("brightness"))) { Wait(S, 0.4f); BS_TRUE("témoins propres", PaintFlaws(S, "options_ecran_clair").IsEmpty()); }
	}
	BS_PASS;
}

BS_TEST(FBSMenusOptionsDefaultsTest, "BestSlayer.Menus.OptionsDefautDeLaPage")
{
	using namespace BSMenusTestUtil;
	FBSMenuSettings Mine;
	Mine.MouseSensitivity = 2.f;
	Mine.Music = 0.2f;
	Mine.Brightness = 1.3f;
	Mine.TextScale = 1.2f;
	Mine.Language = 1;
	const auto Restore = [&](int32 Tab)
	{
		FBSMenuOptionsScreen S(Slice().Texts, Mine, true, true);
		S.Resize(1920.f);
		for (int32 I = 0; I < Tab; ++I) { S.Input(EBSMenuInput::NextTab); }
		const FBSMenuRect R = S.GetPage().Find(TEXT("defaults"))->Rect;
		BS_TRUE("sur la partie : un tiers du jeu reste visible", S.GetPage().Find(TEXT("close"))->Rect.Right() < 1920.f * 0.67f);
		S.Input(EBSMenuInput::Down);
		Wait(S, 1.f);
		const char* Names[] = {"options_partie_jeu", "options_partie_ecran", "options_partie_graphismes", "options_partie_audio", "options_partie_confort"};
		BS_TRUE("page sur la partie propre", PaintFlaws(S, Names[Tab]).IsEmpty());
		S.PointerDown({R.X + 10.f, R.Y + 10.f});
		S.PointerUp();
		Wait(S, 0.4f);
		if (S.GetConfirm().bOpen) { S.Input(EBSMenuInput::Left); S.Input(EBSMenuInput::Accept); }
		Wait(S, 0.2f);
		return S.GetSettings();
	};
	const FBSMenuSettings Play = Restore(0);
	BS_TRUE("Jeu : la souris seule revient", Play.MouseSensitivity == 1.f && Play.Music == 0.2f && Play.Brightness == 1.3f && Play.TextScale == 1.2f);
	const FBSMenuSettings Screen = Restore(1);
	BS_TRUE("Écran : la luminosité seule revient", Screen.Brightness == 1.f && Screen.MouseSensitivity == 2.f);
	BS_TRUE("Graphismes : la luminosité reste", Restore(2).Brightness == 1.3f);
	BS_NEAR("Audio : la musique revient", Restore(3).Music, FBSMenuSettings().Music, 1e-5);
	const FBSMenuSettings Comfort = Restore(4);
	BS_TRUE("Confort : la langue reste", Comfort.TextScale == 1.f && Comfort.Language == 1);
	BS_PASS;
}

BS_TEST(FBSMenusKeysTest, "BestSlayer.Menus.Touches")
{
	using namespace BSMenusTestUtil;
	FBSMemoryDisk Disk;
	FBSSettingsStore Store(Disk);
	Store.Load();
	for (const float W : {1440.f, 1920.f, 2520.f})
	{
		Store.Reset(EBSSettingsPart::Bindings);
		const bool bMain = W > 1900.f && W < 2000.f;
		FBSMenuOptionsScreen S(Slice().Texts, FBSMenuSettings(), true, bMain);
		S.Keys = std::make_unique<FBSMenuKeyEditor>(Store, []() { return FBSKeyLayout::Azerty(); });
		S.Resize(W);
		S.Input(EBSMenuInput::PrevTab);
		BS_EQ("page des commandes", S.GetTab(), 5);
		Wait(S, 0.6f);
		const auto Label = [&S](const TCHAR* Id) { const FBSMenuItem* It = S.GetPage().Find(Id); return It != nullptr ? It->Label : FString(); };
		BS_TRUE("clavier AZERTY", Label(TEXT("key:move_forward")) == FString(TEXT("Z")));
		// Rien ne se chevauche, tout tient au-dessus de l'aide
		for (const FBSMenuItem& A : S.GetPage().Items)
		{
			if (A.Kind == EBSMenuItemKind::Custom) { BS_TRUE("dans le cadre", A.Rect.Bottom() < 900.f && A.Rect.Y > 250.f && A.Rect.X > 0.f && A.Rect.Right() < W); }
			for (const FBSMenuItem& B : S.GetPage().Items)
			{
				if (!(A.Id == B.Id)) { BS_FALSE("deux éléments séparés", A.Rect.X < B.Rect.Right() && B.Rect.X < A.Rect.Right() && A.Rect.Y < B.Rect.Bottom() && B.Rect.Y < A.Rect.Bottom()); }
			}
		}
		// Toutes les cases s'atteignent à la manette
		const int32 Total = S.GetPage().Items.Num();
		TArray<FString> Seen;
		Seen.Add(S.GetPage().FocusId());
		const EBSMenuInput Ways[] = {EBSMenuInput::Up, EBSMenuInput::Down, EBSMenuInput::Left, EBSMenuInput::Right};
		for (int32 At = 0; At < Seen.Num(); ++At)
		{
			for (const EBSMenuInput Step : Ways)
			{
				FBSMenuPage Try = S.GetPage();
				Try.Focus = Try.IndexOf(Seen[At]);
				if (Try.Move(Step) && !Seen.Contains(Try.FocusId())) { Seen.Add(Try.FocusId()); }
			}
		}
		BS_EQ("tout s'atteint", Seen.Num(), Total);
		const auto Click = [&S](const TCHAR* Id)
		{
			const FBSMenuRect R = S.GetPage().Find(Id)->Rect;
			S.PointerDown({R.X + 10.f, R.Y + 10.f});
			S.PointerUp();
		};
		Click(TEXT("key:jump"));
		BS_TRUE("attend une touche", S.WantsKey());
		Wait(S, 0.5f);
		BS_TRUE("fenêtre de choix propre", PaintFlaws(S, W < 1500.f ? "options_touche_4_3" : (bMain ? "options_touche" : "options_touche_21_9"), W).IsEmpty());
		S.Input(EBSMenuInput::Back);
		BS_TRUE("les commandes du menu se taisent", S.WantsKey() && !S.HasEvent(TEXT("close")));
		S.KeyPressed(TEXT("Escape"));
		BS_TRUE("Échap annule", !S.WantsKey() && Label(TEXT("key:jump")) == FString(TEXT("Espace")));
		Click(TEXT("key:jump"));
		S.KeyPressed(TEXT("J"));
		BS_TRUE("touche libre posée", !S.WantsKey() && Label(TEXT("key:jump")) == FString(TEXT("J")));
		// Touche prise : rien ne change sans réponse, puis l'échange se voit des deux côtés
		Click(TEXT("key:jump"));
		S.KeyPressed(TEXT("E"));
		BS_TRUE("question d'échange", S.GetConfirm().bOpen && !S.WantsKey());
		Wait(S, 0.4f);
		BS_TRUE("question propre", PaintFlaws(S, bMain ? "options_echange" : "options_echange_autre", W).IsEmpty());
		S.Input(EBSMenuInput::Back);
		Wait(S, 0.1f);
		BS_TRUE("refus sans effet", Label(TEXT("key:jump")) == FString(TEXT("J")) && Label(TEXT("key:ultimate")) == FString(TEXT("E")));
		Click(TEXT("key:jump"));
		BS_TRUE("une nouvelle capture repart après un refus", S.WantsKey());
		S.KeyPressed(TEXT("E"));
		S.Input(EBSMenuInput::Left);
		S.Input(EBSMenuInput::Accept);
		BS_TRUE("échange", Label(TEXT("key:jump")) == FString(TEXT("E")) && Label(TEXT("key:ultimate")) == FString(TEXT("J")));
		// Une action peut finir sans touche : la case le dit
		Click(TEXT("key:look_left"));
		S.KeyPressed(TEXT("F11"));
		BS_TRUE("touche réservée refusée", S.WantsKey());
		S.KeyPressed(TEXT("Tab"));
		BS_TRUE("la perte se dit", S.GetConfirm().Page.Items[0].Label == FString(TEXT("Remplacer")));
		Wait(S, 0.4f);
		BS_TRUE("longue question propre", PaintFlaws(S, bMain ? "options_perte" : "options_perte_autre", W).IsEmpty());
		S.Input(EBSMenuInput::Left);
		S.Input(EBSMenuInput::Accept);
		BS_TRUE("plus rien pour la fiche", Label(TEXT("key:sheet")) == FString(TEXT("—")));
		// Mauvais appareil : expliqué, et le temps repart
		Click(TEXT("key:jump"));
		Wait(S, 6.f);
		S.KeyPressed(TEXT("Gamepad_FaceButton_Bottom"));
		Wait(S, 3.f);
		BS_TRUE("attend toujours le clavier", S.WantsKey() && S.Keys->Message().Contains(TEXT("clavier")));
		S.KeyPressed(TEXT("Gamepad_FaceButton_Right"));
		BS_TRUE("B annule une case du clavier", !S.WantsKey() && Label(TEXT("key:jump")) == FString(TEXT("E")));
		// Double-clic sur la case : le second clic ne choisit rien
		Click(TEXT("key:jump"));
		S.KeyPressed(TEXT("LeftMouseButton"));
		BS_TRUE("double-clic ignoré", S.WantsKey() && !S.GetConfirm().bOpen);
		Wait(S, 0.4f);
		S.KeyPressed(TEXT("LeftMouseButton"));
		BS_TRUE("clic posé accepté", S.GetConfirm().bOpen);
		S.Input(EBSMenuInput::Back);
		Wait(S, 0.1f);
		// Une case reprend sa touche d'origine, une autre qui l'a déjà refuse
		Click(TEXT("key:jump"));
		S.KeyPressed(TEXT("Escape"));
		S.Input(EBSMenuInput::Details);
		BS_TRUE("touche d'origine de la case", Label(TEXT("key:jump")) == FString(TEXT("Espace")));
		S.Input(EBSMenuInput::Details);
		BS_TRUE("déjà d'origine", Label(TEXT("key:jump")) == FString(TEXT("Espace")) && !S.WantsKey());
		S.Input(EBSMenuInput::Erase);
		BS_TRUE("touche vitale : question d'abord", S.GetConfirm().bOpen && Label(TEXT("key:jump")) == FString(TEXT("Espace")));
		Wait(S, 0.4f);
		BS_TRUE("question de vidage propre", PaintFlaws(S, W < 1500.f ? "options_vider_4_3" : (bMain ? "options_vider" : "options_vider_21_9"), W).IsEmpty() && ShowsText(S, TEXT("Saut n'aura plus de touche")));
		S.Input(EBSMenuInput::Accept);
		BS_TRUE("Annuler d'office", Label(TEXT("key:jump")) == FString(TEXT("Espace")));
		S.Input(EBSMenuInput::Erase);
		S.Input(EBSMenuInput::Left);
		if (S.GetConfirm().Page.FocusId() == FString(TEXT("no"))) { S.Input(EBSMenuInput::Right); }
		S.Input(EBSMenuInput::Accept);
		Wait(S, 0.3f);
		BS_TRUE("case rouge propre", PaintFlaws(S, W < 1500.f ? "options_case_vide_4_3" : (bMain ? "options_case_vide" : "options_case_vide_21_9"), W).IsEmpty());
		BS_TRUE("case vidée", Label(TEXT("key:jump")) == FString(TEXT("—")) && !S.WantsKey());
		S.Input(EBSMenuInput::Details);
		BS_TRUE("case vidée puis rendue", Label(TEXT("key:jump")) == FString(TEXT("Espace")));
		BS_TRUE("attaque à la manette : phrase exacte", S.Keys->ClearLoss(TEXT("attack"), true).Contains(TEXT("n'aura plus de bouton à la manette")));
		BS_TRUE("dash : B répond encore, rien à craindre", S.Keys->ClearLoss(TEXT("dash"), true).IsEmpty());
		BS_TRUE("le reste se vide d'un appui", S.Keys->ClearLoss(TEXT("sheet"), false).IsEmpty());
		BS_TRUE("Interagir, lui, se vide après confirmation", S.Keys->ClearLoss(TEXT("interact"), false).Contains(TEXT("Interagir")));
		Click(TEXT("pad:jump"));
		S.KeyPressed(TEXT("Gamepad_DPad_Left"));
		BS_TRUE("bouton de manette posé", !S.WantsKey() && Label(TEXT("pad:jump")) == FString(TEXT("Croix ←")));
		Click(TEXT("pad:dash"));
		Wait(S, 8.2f);
		BS_FALSE("sans appui, la capture s'arrête", S.WantsKey());
		Wait(S, 0.4f);
		BS_TRUE("page des commandes propre", PaintFlaws(S, W < 1500.f ? "options_commandes_4_3" : (bMain ? "options_commandes_partie" : "options_commandes_21_9"), W).IsEmpty());
		// Textes à 150 % : touches et noms vraiment plus grands, et toutes les lignes en deux pages
		{
			const auto Sizes = [&S, W](const TCHAR* Text)
			{
				FRecorder R(W);
				S.Paint(R);
				float Px = 0.f;
				for (const FRecorder::FLine& Row : R.Lines) { Px = Row.Text == FString(Text) ? FMath::Max(Px, Row.Px) : Px; }
				return Px;
			};
			const auto Cases = [&S](TArray<FString>& Ids)
			{
				for (const FBSMenuItem& It : S.GetPage().Items)
				{
					if ((It.Id.StartsWith(TEXT("key:")) || It.Id.StartsWith(TEXT("pad:"))) && !Ids.Contains(It.Id)) { Ids.Add(It.Id); }
				}
			};
			TArray<FString> Small;
			Cases(Small);
			const float KeyPx = Sizes(TEXT("Z"));
			const float NamePx = Sizes(TEXT("Avancer"));
			const FBSComfort Was = BSComfort::Get();
			FBSComfort Now = Was;
			Now.TextScale = BSComfort::TextMax;
			BSComfort::Set(Now);
			S.Resize(W);
			TArray<FString> Big;
			Cases(Big);
			BS_TRUE("touches 40 % plus grandes", Sizes(TEXT("Z")) > KeyPx * 1.4f);
			BS_TRUE("noms plus grands", Sizes(TEXT("Avancer")) > NamePx * 1.2f);
			BS_TRUE("une page ne suffit pas", S.GetPage().Find(TEXT("keys_page")) != nullptr && Big.Num() < Small.Num());
			Click(TEXT("keys_page"));
			Cases(Big);
			BS_EQ("deux pages : toutes les cases", Big.Num(), Small.Num());
			FRecorder Second(W);
			S.Paint(Second);
			Second.Save(W < 1500.f ? "options_commandes2_4_3_150" : (bMain ? "options_commandes2_150" : "options_commandes2_21_9_150"));
			BS_TRUE("seconde page propre", Flaws(Second).IsEmpty());
			BSComfort::Set(Was);
			S.Resize(W);
			BS_TRUE("retour à la taille d'origine : une seule page", S.GetPage().Find(TEXT("keys_page")) == nullptr);
		}
		Click(TEXT("default_keys"));
		S.Input(EBSMenuInput::Left);
		S.Input(EBSMenuInput::Accept);
		BS_TRUE("touches d'origine", Label(TEXT("key:interact")) == FString(TEXT("F")) && Label(TEXT("key:jump")) == FString(TEXT("Espace")));
	}
	BS_PASS;
}

BS_TEST(FBSMenusCreditsTest, "BestSlayer.Menus.Credits")
{
	using namespace BSMenusTestUtil;
	FBSMenuCredits S(Slice());
	S.Resize(1920.f);
	Wait(S, 0.5f);
	BS_TRUE("crédits lisibles", PaintFlaws(S, "credits").IsEmpty());
	{
		// Les licences restent dans leur langue d'origine
#if defined(BS_CLOUD_TESTS)
		for (const FBSMenuCreditEntry& E : Slice().Licenses) { const FString Name = BS_SAMPLE(*E.Title); (void)Name; for (const FString& L : E.Lines) { const FString Kept = BS_SAMPLE(*L); (void)Kept; } }
#endif
		// Le moteur de cette version : mentions d'Epic mot pour mot, plus un mot de Godot ; FreeType reste cité
		bool bNotice = false;
		bool bYear = false;
		bool bFreeType = false;
		for (const FBSMenuCreditSection& Part : Slice().Credits)
		{
			for (const FBSMenuCreditEntry& E : Part.Entries)
			{
				bFreeType = bFreeType || E.Title == FString(TEXT("FreeType"));
				BS_FALSE("aucun crédit Godot", E.Title.Contains(TEXT("Godot")));
				for (const FString& L : E.Lines)
				{
#if defined(BS_CLOUD_TESTS)
					if (L.Contains(TEXT("Epic Games"))) { const FString Kept = BS_SAMPLE(*L); (void)Kept; }
#endif
					BS_FALSE("aucune mention Godot", L.Contains(TEXT("Godot")));
					bNotice = bNotice || L == FString(TEXT("Best Slayer uses the Unreal® Engine. Unreal® is a trademark or registered trademark of Epic Games, Inc. in the United States of America and elsewhere."));
					// L'année est celle du jour : seule la phrase autour est exigée
					bYear = bYear || (L.StartsWith(TEXT("Unreal® Engine, Copyright 1998 – 20")) && L.EndsWith(TEXT(", Epic Games, Inc. All rights reserved.")));
				}
			}
		}
		BS_TRUE("mentions d'Epic", bNotice && bYear && bFreeType);
		BS_EQ("trois licences de polices", Slice().Licenses.Num(), 3);
		for (const FBSMenuCreditEntry& E : Slice().Licenses)
		{
			bool bEnd = false;
			for (const FString& L : E.Lines) { bEnd = bEnd || L.Contains(TEXT("OTHER DEALINGS IN THE FONT SOFTWARE")); }
			BS_TRUE("texte entier, jusqu'à la dernière clause", E.Lines.Num() > 15 && bEnd);
		}
	}
	for (const float W : {1440.f, 1920.f, 2520.f})
	{
		FBSMenuCredits L(Slice());
		L.Resize(W);
		Wait(L, 0.3f);
		(void)PaintFlaws(L, "credits_mesure", W);
		L.Input(EBSMenuInput::Left);
		BS_TRUE("bouton des licences", L.GetPage().FocusId() == FString(TEXT("licenses")));
		L.Input(EBSMenuInput::Accept);
		BS_TRUE("licences ouvertes", L.ShowsLicenses() && !L.HasEvent(TEXT("close")));
		for (int32 I = 0; I < 90; ++I)
		{
			FRecorder Dry(W);
			L.Paint(Dry);
			L.Tick(1.f / 60.f);
		}
		FRecorder Seen(W);
		L.Paint(Seen);
		BS_TRUE("l'écran descend aux licences", Seen.HasText(TEXT("Licences des polices")));
		BS_TRUE("licences lisibles", PaintFlaws(L, W < 1500.f ? "credits_licences_4_3" : (W > 2000.f ? "credits_licences_21_9" : "credits_licences"), W).IsEmpty());
		L.Input(EBSMenuInput::Accept);
		BS_FALSE("repliées", L.ShowsLicenses());
	}
	S.Input(EBSMenuInput::Down);
	Wait(S, 0.5f);
	BS_TRUE("défile", S.GetScroll() > 0.f);
	S.Input(EBSMenuInput::Back);
	BS_TRUE("fermer", S.HasEvent(TEXT("close")));
	BS_PASS;
}

BS_TEST(FBSMenusHubTest, "BestSlayer.Menus.Hub")
{
	using namespace BSMenusTestUtil;
	const TArray<FBSMenuStation> List = BSMenuHub::Stations(Slice(), TEXT("fantassin"));
	BS_EQ("cinq stations", List.Num(), 5);
	BS_EQ("départ : aucune à portée", BSMenuHub::Nearest(List, BSMenuHub::SpawnX, BSMenuHub::SpawnZ), -1);
	BS_EQ("porte de l'arène", BSMenuHub::Nearest(List, 0.5f, -7.f), 0);
	// Étiquettes : ramenées dans l'écran, jamais l'une sur l'autre
	const FBSMenuPoint P = BSMenuHub::ClampCenter({5.f, 500.f}, {100.f, 20.f}, 1920.f, 1080.f, 24.f);
	BS_NEAR("ramenée à la marge", P.X, 124.f, 1e-3);
	BS_NEAR("montée au-dessus du nom", BSMenuHub::LiftToClear({0.f, 100.f, 50.f, 20.f}, {{0.f, 110.f, 50.f, 20.f}}, 10.f), 20.f, 1e-3);
	BS_NEAR("rien à éviter", BSMenuHub::LiftToClear({0.f, 100.f, 50.f, 20.f}, {{300.f, 110.f, 50.f, 20.f}}, 10.f), 0.f, 1e-3);
	// Mannequin : fenêtre glissante de 5 s
	FBSMenuDummyMeter M;
	M.Hit(0.f, 50, BS_TR("Finisher"));
	M.Hit(1.f, 100, BS_TR("Percée"));
	BS_NEAR("DPS", M.Dps(1.f), 30.f, 1e-3);
	M.Tick(5.5f);
	BS_NEAR("premier coup oublié", M.Dps(5.5f), 20.f, 1e-3);
	BS_EQ("dernier coup gardé", M.GetLast(), 100);
	// Atelier
	for (const FString& Id : BSMenuCatalog::HeroIds())
	{
		FBSMenuWorkshop W;
		W.Start(Id);
		BS_TRUE("objectifs du héros", W.IsOpen() && W.GetGoals().Num() >= 5);
		for (const FBSMenuWorkshop::FGoal& G : W.GetGoals())
		{
			BS_TRUE("texte de l'objectif", Slice().Texts.Has(G.TextKey));
		}
	}
	FBSMenuWorkshop W;
	W.Start(TEXT("fantassin"));
	BS_TRUE("finisher validé", W.Hit(TEXT("finisher"), 1.f));
	BS_FALSE("une seule fois", W.Hit(TEXT("finisher"), 2.f));
	BS_FALSE("coup sans objectif", W.Hit(TEXT("combo"), 2.f));
	BS_FALSE("nom traduit", BSMenuHub::MoveName(Slice().Texts, TEXT("moulinet")).StartsWith(TEXT("move.")));
	// Écrans
	FBSMenuRecords Records(Slice(), Profile());
	Records.Resize(1920.f);
	Wait(Records, 1.5f);
	BS_TRUE("records lisibles", PaintFlaws(Records, "hub_records").IsEmpty());
	{
		FBSMenuRecords Book(Slice(), Profile());
		Book.Resize(1920.f);
		Wait(Book, 1.f);
		{
			FRecorder Seen(1920.f);
			Book.Paint(Seen);
			BS_TRUE("objectifs du profil, pas les premiers du jeu", Seen.HasText(TEXT("Gagner avec le Fantassin")) && !Seen.HasText(TEXT("Remporter une partie")));
			BS_TRUE("date et titre", Seen.HasText(TEXT("23/12/2026")) && Seen.HasText(TEXT("Recrue de la Cour")));
		}
		const FBSMenuRect Swap = Book.GetPage().Find(TEXT("next_title"))->Rect;
		Book.PointerDown({Swap.X + 5.f, Swap.Y + 5.f});
		BS_TRUE("changement de titre demandé", Book.HasEvent(TEXT("next_title")));
		FBSMenuProfile Bare = Profile();
		Bare.Title = FString();
		Book.SetProfile(Bare);
		BS_TRUE("focus gardé", Book.GetPage().FocusId() == FString(TEXT("next_title")));
		Book.Input(EBSMenuInput::NextTab);
		Wait(Book, 1.f);
		BS_TRUE("statistiques lisibles", Book.GetTab() == 1 && PaintFlaws(Book, "hub_records_stats").IsEmpty());
		FRecorder Figures(1920.f);
		Book.Paint(Figures);
		BS_TRUE("un record par longueur, chacun nommé", Figures.HasText(TEXT("Record, partie complète")) && Figures.HasText(TEXT("12:04")) && Figures.HasText(TEXT("Record, partie courte")) && Figures.HasText(TEXT("5:11 à 80 %")));
		BS_TRUE("chiffres du profil", Figures.HasText(TEXT("Abandons")) && Figures.HasText(TEXT("Taux de victoire")) && Figures.HasText(TEXT("Sévère")));
		FBSMenuProfile Fresh;
		Fresh.Objectives = Profile().Objectives; // la première partie a déjà ses objectifs
		FBSMenuRecords Empty(Slice(), Fresh);
		Empty.Resize(1920.f);
		Wait(Empty, 1.f);
		BS_TRUE("profil neuf lisible", PaintFlaws(Empty, "hub_records_neuf").IsEmpty() && Empty.GetPage().Find(TEXT("next_title")) == nullptr);
		Empty.Input(EBSMenuInput::PrevTab);
		BS_TRUE("statistiques vides lisibles", PaintFlaws(Empty, "hub_records_stats_neuf").IsEmpty());
	}
	// Historique : la graine se copie ou se rejoue ; une ancienne ligne sans graine n'a pas de bouton
	BS_TRUE("ligne sans graine", Records.GetPage().Find(TEXT("replay:2")) == nullptr);
	const FBSMenuRect Copy = Records.GetPage().Find(TEXT("copy:1"))->Rect;
	Records.PointerDown({Copy.X + 5.f, Copy.Y + 5.f});
	BS_TRUE("graine copiée", Records.HasEvent(TEXT("copy_seed")) && Records.Events.Last().Arg == FString(TEXT("1")));
	Records.Input(EBSMenuInput::Right);
	Records.Input(EBSMenuInput::Accept);
	BS_TRUE("partie rejouée", Records.HasEvent(TEXT("replay_run")) && Records.Events.Last().Arg == FString(TEXT("1")));
	Wait(Records, 0.3f);
	BS_TRUE("copie confirmée lisible", PaintFlaws(Records, "hub_records_copie").IsEmpty());
	FBSMenuHome Again(Slice(), Profile(), EBSMenuHomePhase::Setup);
	Again.PresetSeed(BSMenuSeed::Encode(2342));
	Again.Resize(1920.f);
	Again.Input(EBSMenuInput::Accept);
	Wait(Again, 1.f);
	BS_TRUE("même graine relancée", Again.HasEvent(TEXT("launch")) && Again.GetLaunch().Seed == 2342);
	// Vestiaire : choisir habille le joueur, sans passer par les réglages de partie
	FBSMenuHome Wardrobe(Slice(), Profile(), EBSMenuHomePhase::Hero);
	Wardrobe.bWardrobe = true;
	Wardrobe.Resize(1920.f);
	Wait(Wardrobe, 0.5f);
	Wardrobe.Input(EBSMenuInput::Accept);
	BS_TRUE("héros porté", Wardrobe.HasEvent(TEXT("wear_hero")) && Wardrobe.GetPhase() == EBSMenuHomePhase::Hero);
	for (const FString& Id : BSMenuCatalog::HeroIds())
	{
		FBSMenuGuide Guide(Slice(), Id);
		Guide.Resize(1920.f);
		Wait(Guide, 0.5f);
		BS_TRUE("guide lisible", PaintFlaws(Guide, (Id == FString(TEXT("fantassin")) ? "hub_guide" : "hub_guide_autre")).IsEmpty());
		Guide.Input(EBSMenuInput::Accept);
		BS_TRUE("atelier lancé", Guide.HasEvent(TEXT("workshop")));
	}
	FBSMenuHubOverlay O(Slice());
	O.Time = 3.f;
	for (int32 I = 0; I < List.Num(); ++I)
	{
		FBSMenuHubLabel L;
		L.Text = List[I].Title;
		L.Tint = List[I].Color;
		L.bInFront = true;
		L.bInside = I == 0;
		L.Distance = 8.f;
		L.Anchor = {960.f + List[I].X * 60.f, 560.f + List[I].Z * 8.f};
		O.Labels.Add(L);
	}
	FBSMenuHubLabel Dummy;
	Dummy.Text = BS_TR("Mannequin");
	Dummy.Sub = FString(TEXT("312  ·  Finisher  ·  ")) + BS_SAY("%s dégâts/s", TEXT("118"));
	Dummy.bTarget = true;
	Dummy.bInFront = true;
	Dummy.Distance = 14.f;
	Dummy.Anchor = {960.f + BSMenuHub::DummyX * 60.f, 560.f};
	O.Labels.Add(Dummy);
	// Dans une station, elle seule est nommée
	BS_TRUE("station seule nommée", BSMenuHub::NamesToShow(O.Labels, false).Num() == 1 && BSMenuHub::NamesToShow(O.Labels, false)[0] == 0);
	O.Labels[0].bInside = false;
	O.Labels[0].Distance = 14.f;
	for (int32 I = 1; I < List.Num(); ++I) { O.Labels[I].Distance = I == 1 ? 5.f : 6.f + 2.f * static_cast<float>(I); }
	const TArray<int32> Roam = BSMenuHub::NamesToShow(O.Labels, false);
	BS_TRUE("la plus proche d'abord", Roam.Num() > 1 && Roam[0] == 1);
	for (const int32 I : Roam) { BS_TRUE("les autres de loin", I == 1 || O.Labels[I].Distance >= BSMenuHub::FarNameM); }
	FRecorder R;
	O.Paint(R);
	BS_TRUE("étiquettes lisibles", Flaws(R).IsEmpty());
	// À l'arrivée, vues par la vraie caméra du parvis (hub_preview.py > depart) : chaque nom se pose sur sa station
	{
		FBSMenuHubOverlay Arrival(Slice());
		Arrival.Time = 12.f;
		const auto Seen = [](float X, float Y, float Z, FBSMenuHubLabel& L)
		{
			const FVector Eye(0.6f, 2.35f, 10.2f);
			const FVector To = FVector(0.0f, 1.5f, -8.0f) - Eye;
			const float Flat = FMath::Sqrt(static_cast<float>(To.X * To.X + To.Z * To.Z));
			const float Long = FMath::Sqrt(static_cast<float>(To.X * To.X + To.Y * To.Y + To.Z * To.Z));
			const FVector D = FVector(X, Y, Z) - Eye;
			const FVector Side(-To.Z / Flat, 0.f, To.X / Flat);
			const float Deep = static_cast<float>(D.X * To.X + D.Y * To.Y + D.Z * To.Z) / Long;
			const float Right = static_cast<float>(D.X * Side.X + D.Z * Side.Z);
			const float Up = (static_cast<float>(D.Y) - Deep * static_cast<float>(To.Y) / Long) * Long / Flat;
			const float Px = 960.f / 0.7002f;
			L.bInFront = Deep > 0.1f;
			L.Anchor = {960.f + Px * Right / Deep, 540.f - Px * Up / Deep};
			L.Distance = FMath::Sqrt(X * X + (Z - 6.f) * (Z - 6.f));
		};
		for (const FBSMenuStation& St : List)
		{
			FBSMenuHubLabel L;
			L.Text = St.Title;
			L.Tint = St.Color;
			Seen(St.X, BSMenuHub::LabelHeight, St.Z, L);
			Arrival.Labels.Add(L);
		}
		FBSMenuHubLabel L;
		L.Text = BS_TR("Mannequin");
		L.bTarget = true;
		Seen(BSMenuHub::DummyX, BSMenuHub::DummyLabelHeight, BSMenuHub::DummyZ, L);
		Arrival.Labels.Add(L);
		FRecorder Wide;
		Arrival.Paint(Wide);
		Wide.Save("hub_etiquettes");
		BS_TRUE("étiquettes de l'arrivée lisibles", Flaws(Wide).IsEmpty());
		BS_TRUE("la porte est nommée", Wide.Lines.Num() > 0);
	}
	// Au mannequin : son nom seul, puis plus rien dès que l'atelier s'ouvre
	O.Labels.Last().Distance = 3.f;
	{
		// Près du mannequin, la station où l'on va garde son nom
		const auto Shown = [&O]() { return BSMenuHub::NamesToShow(O.Labels, false); };
		const int32 Body = O.Labels.Num() - 1;
		const TArray<FBSMenuHubLabel> Before = O.Labels;
		FBSMenuHubLabel& Goal = O.Labels[1];
		BS_TRUE("le mannequin, puis la station visée", Shown().Num() == 2 && Shown()[0] == Body && Shown()[1] == 1);
		O.Labels[Body].bInFront = false;
		BS_TRUE("cible dépassée", Shown().Contains(1));
		Goal.bInFront = false;
		BS_FALSE("station derrière soi", Shown().Contains(1));
		O.Labels = Before;
	}
	{
		// Le vrai trajet, du départ au lutrin en contournant le mannequin d'un côté puis de l'autre, avec la caméra du jeu
		// (3,9 m derrière, épaule 1,1 m, 70°) : le nom du guide ne quitte jamais l'écran, ne saute pas, ne couvre pas la cible
		int32 Goal = -1;
		for (int32 I = 0; I < List.Num(); ++I) { if (List[I].Id == TEXT("combos")) { Goal = I; } }
		BS_TRUE("lutrin trouvé", Goal >= 0);
		for (const float Round : {-2.5f, -1.2f, 1.2f, 2.5f})
		{
			const FVector2D Way[] = {FVector2D(BSMenuHub::SpawnX, BSMenuHub::SpawnZ), FVector2D(BSMenuHub::DummyX + 0.76f * Round, BSMenuHub::DummyZ - 0.65f * Round),
				FVector2D(List[Goal].X, List[Goal].Z)};
			int32 Missing = 0;
			int32 Covering = 0;
			float Jump = 0.f;
			float LastY = -1.f;
			// Un seul affichage tout du long, fondus compris, à 60 images par seconde ; aller, puis retour à reculons
			FBSMenuHubOverlay Walk(Slice());
			Walk.Time = 12.f;
			for (int32 Leg = 0; Leg < 4; ++Leg)
			{
				const FVector2D From = Leg < 2 ? Way[Leg] : Way[4 - Leg];
				const FVector2D To = Leg < 2 ? Way[Leg + 1] : Way[3 - Leg];
				const float Long = static_cast<float>((To - From).Size());
				for (float Step = 0.f; Step < Long; Step += 0.11f)
				{
					const FVector2D At = From + (To - From) * (Step / Long);
					// Le regard vise le lutrin : c'est là que l'on va
					const FVector2D Look = FVector2D(List[Goal].X, List[Goal].Z) - At;
					const float Far = static_cast<float>(Look.Size());
					if (Far < BSMenuHub::Radius) { continue; }
					const float Dx = static_cast<float>(Look.X) / Far;
					const float Dz = static_cast<float>(Look.Y) / Far;
					Walk.Labels.Reset();
					const auto See = [&](const FString& Text, float X, float Y, float Z, bool bTarget)
					{
						const float Ex = static_cast<float>(At.X) - 3.9f * Dx - 1.1f * Dz;
						const float Ez = static_cast<float>(At.Y) - 3.9f * Dz + 1.1f * Dx;
						const float Px = 960.f / 0.7002f;
						FBSMenuHubLabel L;
						L.Text = Text;
						L.bTarget = bTarget;
						L.Depth = (X - Ex) * Dx + (Z - Ez) * Dz;
						L.bInFront = L.Depth > 0.1f;
						L.Anchor = {960.f + Px * ((Z - Ez) * Dx - (X - Ex) * Dz) / L.Depth, 540.f - Px * (Y - 1.8f) / L.Depth};
						L.bOffScreen = L.Anchor.X < 0.f || L.Anchor.X > 1920.f || L.Anchor.Y < 0.f || L.Anchor.Y > 1080.f;
						L.Distance = FMath::Sqrt((X - static_cast<float>(At.X)) * (X - static_cast<float>(At.X)) + (Z - static_cast<float>(At.Y)) * (Z - static_cast<float>(At.Y)));
						Walk.Labels.Add(L);
					};
					for (const FBSMenuStation& St : List) { See(St.Title, St.X, BSMenuHub::LabelHeight, St.Z, false); }
					See(BS_TR("Mannequin"), BSMenuHub::DummyX, BSMenuHub::DummyLabelHeight, BSMenuHub::DummyZ, true);
					const FBSMenuHubLabel& Body = Walk.Labels.Last();
					FRecorder Seen;
					Walk.Settle(1.f / 60.f);
					Walk.Paint(Seen);
					if (Round == 1.2f && Far >= 7.f && Far < 7.1f) { Seen.Save("hub_lutrin"); }
					const FRecorder::FLine* Name = nullptr;
					const FRecorder::FLine* Cover = nullptr;
					for (const FRecorder::FLine& Line : Seen.Lines)
					{
						if (Line.Text == List[Goal].Title) { Name = &Line; }
						if (Line.Text == TEXT("Mannequin")) { Cover = &Line; }
					}
					if (Name == nullptr)
					{
						++Missing;
						LastY = -1.f;
						continue;
					}
					if (LastY >= 0.f) { Jump = FMath::Max(Jump, FMath::Abs(Name->Y - LastY)); }
					LastY = Name->Y;
					const float Half = BSMenuHub::BodyPxAtOneM / FMath::Max(Body.Depth, 1.f);
					const bool bOver = Name->X < Body.Anchor.X + Half && Body.Anchor.X - Half < Name->X + Name->W;
					// Le temps d'un fondu (6 et 9 m), les deux noms se croisent encore
					const bool bSettled = Body.Distance < BSMenuHub::TargetNearM - 1.5f || Body.Distance > BSMenuHub::FarNameM + 1.5f;
					if (Cover != nullptr && bSettled && Body.bInFront && bOver && Name->Y > Cover->Y - 20.f) { ++Covering; }
				}
			}
			BS_EQ("nom du guide toujours là", Missing, 0);
			BS_EQ("nom du guide jamais sur le mannequin", Covering, 0);
			BS_TRUE("nom du guide sans saut", Jump < 30.f);
		}
	}
	BS_EQ("rien devant la cible pendant l'atelier", BSMenuHub::NamesToShow(O.Labels, true).Num(), 0);
	// Parti faire un tour, atelier encore ouvert : les stations gardent leur nom et leur touche
	O.Labels.Last().Distance = 14.f;
	O.Labels[1].bInside = true;
	BS_TRUE("station nommée, atelier ouvert", BSMenuHub::NamesToShow(O.Labels, true).Num() == 1 && BSMenuHub::NamesToShow(O.Labels, true)[0] == 1);
	O.Labels[1].bInside = false;
	BS_TRUE("la plus proche nommée, atelier ouvert", BSMenuHub::NamesToShow(O.Labels, true).Contains(1));
	BS_FALSE("jamais le mannequin, atelier ouvert", BSMenuHub::NamesToShow(O.Labels, true).Contains(O.Labels.Num() - 1));
	O.Labels.Last().Distance = 3.f;
	O.Workshop.Start(TEXT("fantassin"));
	O.Workshop.Hit(TEXT("finisher"), 1.f);
	O.Workshop.Hit(TEXT("dash"), 2.9f);
	O.Time += 0.3f;
	FRecorder R2;
	O.Paint(R2);
	R2.Save("hub_atelier");
	BS_TRUE("atelier lisible", Flaws(R2).IsEmpty());
	// L'onde n'est jouée qu'avec Brèche (BSHubPractice)
	O.Workshop.Start(TEXT("breche"));
	O.ShowCue(Slice().T(TEXT("hub.onde_d_entrainement_pour")).Replace(TEXT("%s"), *BS_SAMPLE("Clic droit", "Right click")), BSMenuTint::SteelLight, 0.85f);
	O.Time += 0.3f;
	FRecorder R3;
	O.Paint(R3);
	R3.Save("hub_atelier_breche");
	BS_TRUE("onde lisible", Flaws(R3).IsEmpty());
	// Un nom s'efface en douceur au lieu de disparaître d'un coup
	O.Workshop.Stop();
	O.Settle(0.f);
	O.Workshop.Start(TEXT("breche"));
	O.Settle(0.09f);
	FRecorder Half;
	O.Paint(Half);
	O.Settle(1.f);
	FRecorder Gone;
	O.Paint(Gone);
	BS_TRUE("effacement progressif", Half.Lines.Num() > Gone.Lines.Num());
	// Deux noms qui se touchent : le plus lointain s'efface aussi en douceur, puis ne revient pas en clignotant
	FBSMenuHubOverlay Pair(Slice());
	Pair.Time = 20.f;
	for (int32 I = 0; I < 2; ++I)
	{
		FBSMenuHubLabel L;
		L.Text = I == 0 ? BS_SAMPLE("Établi", "Workbench") : BS_SAMPLE("Records");
		L.bInFront = true;
		L.Distance = 10.f + 2.f * static_cast<float>(I);
		L.Anchor = {600.f + 700.f * static_cast<float>(I), 500.f};
		Pair.Labels.Add(L);
	}
	const auto Drawn = [&Pair](float Dt)
	{
		Pair.Settle(Dt);
		FRecorder Now;
		Pair.Paint(Now);
		return Now.Lines.Num();
	};
	const int32 Both = Drawn(1.f);
	Pair.Labels[1].Anchor = Pair.Labels[0].Anchor;
	Drawn(0.016f);
	BS_EQ("encore visible à mi-fondu", Drawn(0.09f), Both);
	const int32 One = Drawn(1.f);
	BS_TRUE("le nom de trop est parti", One < Both);
	BS_EQ("et ne clignote pas", Drawn(0.016f), One);
	BS_PASS;
}

BS_TEST(FBSMenusHubInteractTest, "BestSlayer.Menus.Hub.ToucheQuiReferme")
{
	const FBSMenuCatalog Catalog = BSMenusTestUtil::Slice();
	const auto Closes = [&Catalog](bool bFromHub, float Wait, EBSMenuInput In)
	{
		FBSMenuGuide Guide(Catalog, TEXT("fantassin"));
		Guide.bInteractCloses = bFromHub;
		Guide.Resize(1920.f);
		for (float T = 0.f; T < Wait; T += 0.05f) { Guide.Tick(0.05f); }
		Guide.Input(In);
		return Guide.HasEvent(TEXT("close"));
	};
	BS_TRUE("Interagir referme la station", Closes(true, 0.5f, EBSMenuInput::Interact));
	BS_TRUE("Start aussi", Closes(true, 0.5f, EBSMenuInput::Start));
	BS_FALSE("l'appui d'ouverture ne compte pas", Closes(true, 0.05f, EBSMenuInput::Interact));
	BS_FALSE("ailleurs, Interagir ne ferme rien", Closes(false, 0.5f, EBSMenuInput::Interact));
	BS_PASS;
}

BS_TEST(FBSMenusHubNightTest, "BestSlayer.Menus.Hub.Nuit")
{
	const FBSHubNightLook N;
	BS_TRUE("la lune éclaire d'en haut", N.MoonRotationDeg.X < -20.0 && N.MoonRotationDeg.X > -85.0);
	BS_TRUE("l'astre est au-dessus de la Porte", N.MoonInSky.Y > 0.2 && N.MoonInSky.Z < 0.0);
	BS_TRUE("l'horizon détache les tours du zénith", N.Horizon.B > N.Zenith.B * 2.f);
	BS_TRUE("jamais de noir pur dans les ombres", N.SkyLight * N.LowerSky.B > 0.05f);
	BS_TRUE("la brume laisse voir les îles", N.FogMaxOpacity < 0.95f && N.FogDensity > 0.f);
	// Tout le décor tient dans la coque peinte
	const FBSMenuHubDecor Hub = BSMenuHubLayout::Build();
	double Far = 0.0;
	for (const FBSMenuHubFace& Face : Hub.Faces)
	{
		for (const FVector& P : {Face.A, Face.B, Face.C, Face.D}) { Far = FMath::Max(Far, P.Size()); }
	}
	BS_TRUE("le ciel est derrière les îles", Far < N.DomeM * 0.9);
	BS_PASS;
}

BS_TEST(FBSMenusHubFiresTest, "BestSlayer.Menus.Hub.FeuxVivants")
{
	const FBSMenuHubDecor D = BSMenuHubLayout::Build();
	BS_EQ("six vasques et un foyer", D.Fires.Num(), 7);
	TArray<FBSMenuHubFace> First;
	BSMenuHubLayout::BuildFires(D.Fires, 0.f, First);
	for (const float Clock : {0.4f, 7.3f, 612.9f})
	{
		TArray<FBSMenuHubFace> Next;
		BSMenuHubLayout::BuildFires(D.Fires, Clock, Next);
		BS_EQ("même nombre de faces", Next.Num(), First.Num());
		int32 Swapped = 0;
		int32 Away = 0;
		double Moved = 0.0;
		for (int32 I = 0; I < Next.Num(); ++I)
		{
			Swapped += Next[I].Mat != First[I].Mat || (FVector::DotProduct(Next[I].C - Next[I].D, Next[I].C - Next[I].D) < 1e-12) != (FVector::DotProduct(First[I].C - First[I].D, First[I].C - First[I].D) < 1e-12) ? 1 : 0;
			Moved = FMath::Max(Moved, FMath::Abs(Next[I].C.Y - First[I].C.Y));
			bool bHome = false;
			for (const FBSMenuHubFire& Fire : D.Fires)
			{
				const FVector Off = Next[I].A - Fire.At;
				bHome = bHome || (FMath::Abs(Off.X) < 0.9 && FMath::Abs(Off.Z) < 0.9 && Off.Y > -0.05 && Off.Y < 2.7);
			}
			Away += bHome ? 0 : 1;
		}
		BS_EQ("même matière et même forme, face à face", Swapped, 0);
		BS_EQ("le feu reste sur son foyer", Away, 0);
		BS_TRUE("il bouge", Moved > 0.02);
	}
	BS_PASS;
}

BS_TEST(FBSMenusHubTonguesTest, "BestSlayer.Menus.Hub.FlammesPeintes")
{
	const FBSMenuHubDecor D = BSMenuHubLayout::Build();
	BS_TRUE("bougies et lanternes allumées", D.Wicks.Num() > 20);
	TArray<FBSMenuHubTongue> First;
	BSMenuHubLayout::BuildTongues(D.Fires, D.Wicks, 0.f, First);
	for (const float Clock : {0.4f, 7.3f, 612.9f})
	{
		TArray<FBSMenuHubTongue> Next;
		BSMenuHubLayout::BuildTongues(D.Fires, D.Wicks, Clock, Next);
		BS_EQ("même nombre de flammes", Next.Num(), First.Num());
		int32 Wrong = 0;
		for (int32 I = 0; I < Next.Num(); ++I)
		{
			const FBSMenuHubTongue& T = Next[I];
			Wrong += T.Sheet == First[I].Sheet && T.Frame >= 0.f && T.Frame <= 64.f && T.Alpha >= 0.f && T.Alpha <= 1.f && T.High > 0.05f && T.High < 2.6f ? 0 : 1;
		}
		BS_EQ("même planche, image et opacité dans les bornes", Wrong, 0);
	}
	// Vues des deux bouts du parvis : chaque flamme est peinte avant toutes celles qui sont plus près
	for (const FVector& Eye : {FVector(1.0, 2.0, 14.0), FVector(-1.0, 2.0, -14.0)})
	{
		TArray<FBSMenuHubTongue> Order = First;
		BSMenuHubLayout::SortTongues(Order, Eye);
		int32 Wrong = 0;
		for (int32 I = 1; I < Order.Num(); ++I)
		{
			auto Away = [&Eye](const FVector& At) { return (At.X - Eye.X) * (At.X - Eye.X) + (At.Z - Eye.Z) * (At.Z - Eye.Z); };
			Wrong += Away(Order[I - 1].Foot) < Away(Order[I].Foot) ? 1 : 0;
		}
		BS_EQ("du plus loin au plus près", Wrong, 0);
		BS_EQ("aucune flamme perdue", Order.Num(), First.Num());
	}
	const TArray<int32> Group = BSMenuHubLayout::GroupFlames(D.Fires, D.Wicks);
	BS_EQ("chaque feu et chaque mèche a son groupe", Group.Num(), D.Fires.Num() + D.Wicks.Num());
	int32 Shared = 0;
	int32 NumGroups = 0;
	for (int32 I = 0; I < Group.Num(); ++I)
	{
		Shared += I < D.Fires.Num() ? (Group[I] == I ? 0 : 1) : (Group[I] < D.Fires.Num() ? 1 : 0);
		NumGroups = FMath::Max(NumGroups, Group[I] + 1);
	}
	BS_EQ("un feu ne partage jamais le sien", Shared, 0);
	BS_TRUE("les mèches voisines vont ensemble", NumGroups > D.Fires.Num() && NumGroups < Group.Num());
	for (const FBSMenuHubTongue& T : First) { Shared += T.Source < 0 || T.Source >= Group.Num() ? 1 : 0; }
	BS_EQ("chaque flamme sait d'où elle vient", Shared, 0);
	BS_PASS;
}

BS_TEST(FBSMenusHubWorkshopKeysTest, "BestSlayer.Menus.Hub.AtelierTouchesEtFin")
{
	const FString Mill(TEXT("le Moulinet (clic, clic, pause, clic)"));
	BS_TRUE("clavier de départ : inchangé", BSMenuHub::GoalText(Mill, TEXT("Clic gauche"), FString()) == Mill);
	BS_TRUE("manette", BSMenuHub::GoalText(Mill, TEXT("RT"), TEXT("A")) == FString(TEXT("le Moulinet (RT, RT, pause, RT)")));
	BS_TRUE("saut en premier", BSMenuHub::GoalText(TEXT("le Piqué (saut puis clic)"), TEXT("RT"), TEXT("A")) == FString(TEXT("le Piqué (A puis RT)")));
	BS_TRUE("saut en second", BSMenuHub::GoalText(TEXT("la Lame montante (clic puis saut)"), TEXT("RT"), TEXT("A")) == FString(TEXT("la Lame montante (RT puis A)")));
	FBSMenuWorkshop Shop;
	Shop.Start(TEXT("fantassin"));
	BS_TRUE("ouvert", Shop.IsOpen());
	Shop.Tick(1000.f);
	BS_TRUE("pas fini : il reste", Shop.IsOpen());
	const TArray<FBSMenuWorkshop::FGoal> Goals = Shop.GetGoals();
	for (const FBSMenuWorkshop::FGoal& G : Goals)
	{
		FString Tag = G.Tags;
		for (const TCHAR* One : {TEXT("elan"), TEXT("elan_echo")})
		{
			if (Tag.StartsWith(FString(One) + FString(TEXT("|")))) { Tag = One; }
		}
		Shop.Hit(Tag, 20.f);
	}
	BS_TRUE("tout validé", Shop.IsComplete());
	Shop.Tick(20.f + FBSMenuWorkshop::DoneS - 0.1f);
	BS_TRUE("le temps de lire", Shop.IsOpen());
	Shop.Tick(20.f + FBSMenuWorkshop::DoneS + 0.1f);
	BS_FALSE("puis il se range", Shop.IsOpen());
	BS_PASS;
}

#ifdef BS_CLOUD_TESTS
/** Géométrie du hub pour unreal/tools/hub_preview.py : « f matière 12 nombres », « l » pour une lumière (m, repère de Godot). */
static void SaveHubScene(const FBSMenuHubDecor& D, const char* Name = "hub_scene")
{
	const char* Dir = std::getenv("BS_MENU_DUMP");
	FILE* F = Dir != nullptr ? std::fopen((std::string(Dir) + "/" + Name + ".txt").c_str(), "w") : nullptr;
	if (F == nullptr)
	{
		return;
	}
	auto Put = [F](const TArray<FBSMenuHubFace>& Faces, const FVector& At)
	{
		for (const FBSMenuHubFace& Face : Faces)
		{
			std::fprintf(F, "f %d", static_cast<int>(Face.Mat));
			for (const FVector& P : {Face.A, Face.B, Face.C, Face.D})
			{
				std::fprintf(F, " %.4f %.4f %.4f", P.X + At.X, P.Y + At.Y, P.Z + At.Z);
			}
			std::fprintf(F, "\n");
		}
	};
	Put(D.Faces, FVector(0, 0, 0));
	Put(D.Trophies, FVector(0, 0, 0));
	for (const FBSMenuHubProp& P : D.Props)
	{
		std::fprintf(F, "p %s %.4f %.4f %.4f %.3f %.3f\n", P.Model, P.At.X, P.At.Y, P.At.Z, static_cast<double>(P.Yaw), static_cast<double>(P.Lean));
	}
	std::fprintf(F, "p %s %.4f 0 %.4f 0 0\n", BSMenuHubLayout::DummyModel, static_cast<double>(BSMenuHub::DummyX), static_cast<double>(BSMenuHub::DummyZ));
	TArray<FBSMenuHubTongue> Burning;
	BSMenuHubLayout::BuildTongues(D.Fires, D.Wicks, 3.1f, Burning);
	for (const FBSMenuHubTongue& T : Burning)
	{
		std::fprintf(F, "t %d %.4f %.4f %.4f %.4f %.4f %.4f %.4f %.4f %.4f %.4f %.4f\n", static_cast<int>(T.Sheet), T.Foot.X, T.Foot.Y, T.Foot.Z, static_cast<double>(T.High), static_cast<double>(T.Wide),
			static_cast<double>(T.Frame), static_cast<double>(T.Energy), static_cast<double>(T.Alpha), T.Tint.X, T.Tint.Y, T.Tint.Z);
	}
	const FBSMenuHubTotals All = BSMenuHubLayout::Totals(D.Faces);
	std::fprintf(F, "stamp %d %u %d %.3f %.3f %.3f\n", D.Faces.Num(), BSMenuHubLayout::Stamp(D.Faces), All.Mats, All.X, All.Y, All.Z);
	for (const FBSMenuHubLight& L : D.Lights)
	{
		std::fprintf(F, "l %.3f %.3f %.3f %.3f %.3f %.3f %.3f %.3f %d\n", L.At.X, L.At.Y, L.At.Z, static_cast<double>(L.R), static_cast<double>(L.G),
			static_cast<double>(L.B), static_cast<double>(L.Energy), static_cast<double>(L.Range), L.bShadow ? 1 : 0);
	}
	const FBSHubNightLook N;
	std::fprintf(F, "night %.3f %.3f %.3f", N.MoonRotationDeg.X, N.MoonRotationDeg.Y, N.MoonRotationDeg.Z);
	for (const FLinearColor& Tint : {N.MoonColor, N.Zenith, N.Horizon, N.Ground, N.CloudLit, N.CloudShade, N.MoonGlow, N.LowerSky, N.FogColor})
	{
		std::fprintf(F, " %.4f %.4f %.4f", static_cast<double>(Tint.R), static_cast<double>(Tint.G), static_cast<double>(Tint.B));
	}
	for (const float V : {static_cast<float>(N.MoonInSky.X), static_cast<float>(N.MoonInSky.Y), static_cast<float>(N.MoonInSky.Z), N.MoonEnergy * N.LuxPerEnergy, N.Stars, N.SkyLight, N.FogDensity, N.FogMaxOpacity, N.ExposureEV})
	{
		std::fprintf(F, " %.4f", static_cast<double>(V));
	}
	std::fprintf(F, "\n");
	std::fclose(F);
}
#endif

BS_TEST(FBSMenusHubLayoutTest, "BestSlayer.Menus.Parvis")
{
	const FBSMenuHubDecor D = BSMenuHubLayout::Build();
#ifdef BS_CLOUD_TESTS
	SaveHubScene(D);
#endif
	BS_TRUE("décor construit", D.Faces.Num() > 2000);
	BS_EQ("hub_decor.glb à jour (sinon : unreal/tools/hub_decor.py)", D.Faces.Num(), BSMenuHubParts::Faces);
	// L'empreinte exacte ne vaut que pour le compilateur qui l'a écrite : un arrondi du dernier bit la change. Les sommes, elles, tiennent partout.
#ifdef BS_CLOUD_TESTS
	BS_TRUE("hub_decor.glb : même empreinte", BSMenuHubLayout::Stamp(D.Faces) == BSMenuHubParts::Stamp);
#endif
	const FBSMenuHubTotals All = BSMenuHubLayout::Totals(D.Faces);
	BS_EQ("hub_decor.glb : mêmes matières", All.Mats, BSMenuHubParts::Mats);
	const double Apart = FMath::Max(FMath::Abs(All.X - BSMenuHubParts::SumX), FMath::Max(FMath::Abs(All.Y - BSMenuHubParts::SumY), FMath::Abs(All.Z - BSMenuHubParts::SumZ)));
	BS_NEAR("hub_decor.glb : mêmes sommets", Apart, 0.0, 80.0); // un dixième de millimètre par sommet en moyenne (196 160, poids 4)
	int32 Shadows = 0;
	for (const FBSMenuHubLight& L : D.Lights) { Shadows += L.bShadow ? 1 : 0; }
	BS_EQ("trois lampes portent des ombres", Shadows, 3);
	for (const FBSMenuHubProp& P : D.Props) { BS_TRUE("chaque meuble a sa version simple", P.Model != nullptr && P.Spare.Num() > 0); }
	BS_TRUE("lumières comptées", D.Lights.Num() >= 8 && D.Lights.Num() <= 24);
	// Aucune face dégénérée (rouge à la construction du maillage) et rien d'invisible
	int32 Flat = 0;
	for (const FBSMenuHubFace& F : D.Faces)
	{
		const FVector U = F.B - F.A;
		const FVector V = F.C - F.A;
		const FVector N(U.Y * V.Z - U.Z * V.Y, U.Z * V.X - U.X * V.Z, U.X * V.Y - U.Y * V.X);
		const FVector V2 = F.D - F.A;
		const FVector N2(V.Y * V2.Z - V.Z * V2.Y, V.Z * V2.X - V.X * V2.Z, V.X * V2.Y - V.Y * V2.X);
		Flat += FVector::DotProduct(N, N) < 1e-14 && FVector::DotProduct(N2, N2) < 1e-14 ? 1 : 0;
	}
	BS_EQ("faces plates", Flat, 0);
	// Le départ, le mannequin et l'approche de chaque station restent libres de toute collision
	const TArray<FBSMenuStation> List = BSMenuHub::Stations(BSMenusTestUtil::Slice(), TEXT("fantassin"));
	const auto Solid = [&D](float X, float Z)
	{
		for (const FBSMenuHubBlock& B : D.Blocks)
		{
			if (FMath::Abs(X - static_cast<float>(B.Center.X)) < static_cast<float>(B.Size.X) * 0.5f && FMath::Abs(Z - static_cast<float>(B.Center.Z)) < static_cast<float>(B.Size.Z) * 0.5f) { return true; }
		}
		return false;
	};
	// Meubles debout sur le parvis : on bute dessus
	int32 Ghosts = 0;
	for (const FBSMenuHubProp& P : D.Props)
	{
		const FString Name(P.Model);
		if ((Name == FString(TEXT("hub_candelabre")) || Name == FString(TEXT("hub_bouclier"))) && FMath::Abs(P.At.X) < BSMenuHubLayout::HalfX && FMath::Abs(P.At.Z) < BSMenuHubLayout::HalfZ)
		{
			Ghosts += Solid(static_cast<float>(P.At.X), static_cast<float>(P.At.Z)) ? 0 : 1;
		}
	}
	BS_EQ("meubles traversables", Ghosts, 0);
	for (const FBSMenuHubBlock& B : D.Blocks)
	{
		auto Inside = [&B](float X, float Z, float Margin)
		{
			return FMath::Abs(X - static_cast<float>(B.Center.X)) < static_cast<float>(B.Size.X) * 0.5f + Margin
				&& FMath::Abs(Z - static_cast<float>(B.Center.Z)) < static_cast<float>(B.Size.Z) * 0.5f + Margin;
		};
		BS_FALSE("départ libre", Inside(BSMenuHub::SpawnX, BSMenuHub::SpawnZ, 1.f));
		BS_FALSE("mannequin libre", Inside(BSMenuHub::DummyX, BSMenuHub::DummyZ, 1.2f));
		for (const FBSMenuStation& S : List)
		{
			BS_FALSE("station accessible", Inside(S.X, S.Z, 0.45f));
		}
	}
	BS_PASS;
}


// ---------------------------------------------------------------------------------------------- Foyer

namespace BSMenusHearthUtil
{
	inline const FBSSaveValue& Data()
	{
		static FBSSaveValue Out;
		if (!Out.IsObject())
		{
			std::string Text;
#if defined(BS_CLOUD_TESTS)
			Text = BSMenuFixture::Hearth();
#else
			FString Raw;
			if (FFileHelper::LoadFileToString(Raw, *(FPaths::ProjectDir() / TEXT("Data/foyer.json")))) { Text = BSSaveJson::ToUtf8(Raw); }
#endif
			BSSaveJson::Parse(Text, Out);
		}
		return Out;
	}

	/** Profil neuf après Games parties : morts variées, un boss de temps en temps, une victoire toutes les Wins parties. */
	inline FBSSaveValue Played(int32 Games, int32 Wins, FBSMetaReport* Last = nullptr)
	{
		FBSSaveValue Out = FBSSaveValue::Object();
		BSHearth::Settle(Out, Data());
		const char* const Foes[] = {"tireur", "faucheur", "petard", "faucheur", "tank", "tireur", "fissureur"};
		const char* const Fallen[] = {"mere_crachat", "contremaitre", "grand_recycleur", "astrarique"};
		for (int32 I = 0; I < Games; ++I)
		{
			const bool bWon = Wins > 0 && I % Wins == Wins - 1;
			FBSSaveValue Run = FBSSaveValue::Object();
			Run.Set("result", bWon ? "won" : "lost");
			Run.Set("wave", bWon ? (Games > 300 ? 20 : 8) : 2 + I % 5);
			Run.Set("hero", I % 2 == 0 ? "breche" : "severe");
			Run.Set("seed", static_cast<int64>(1000 + I));
			Run.Set("killer", bWon ? "" : Foes[I % 7]);
			Run.Set("bosses", bWon || I % 6 == 5 ? Fallen[(I / 6) % 3] : "");
			Run.Set("banc", bWon ? FMath::Min(I / 12, 12) : 0);
			const FBSHearthReport R = BSHearth::Apply(Out, Run, Data());
			if (Last != nullptr) { Last->Hearth = R; }
		}
		return Out;
	}
	/** La souris arrive sur un élément (le premier mouvement ne compte pas : le menu a pu s'ouvrir sous elle). */
	inline void Hover(FBSMenuScreen& S, const FString& Id)
	{
		const FBSMenuItem* It = S.GetPage().Find(Id);
		if (It == nullptr) { return; }
		const FBSMenuPoint At{It->Rect.X + 8.f, It->Rect.Y + 8.f};
		S.PointerMove(FBSMenuPoint{At.X + 1.f, At.Y + 1.f});
		S.PointerMove(At);
	}
	inline FBSMenuHearth State(int32 Games, int32 Wins) { return BSCoreMenuBridge::Hearth(Played(Games, Wins), Data(), [](const std::string& Id) { return Id == "breche" ? FString(TEXT("Brèche")) : FString(TEXT("Sévère")); }); }
}

BS_TEST(FBSMenusHearthTest, "BestSlayer.Menus.Foyer")
{
	using namespace BSMenusTestUtil;
	using namespace BSMenusHearthUtil;
	struct FCase { const char* Name; int32 Games; int32 Wins; const TCHAR* Focus; };
	const FCase Cases[] = {{"foyer_neuf", 0, 0, TEXT("work:1")}, {"foyer_14_parties", 14, 0, TEXT("brick:0:0")}, {"foyer_page", 60, 9, TEXT("brick:0:4")}, {"foyer_trophee", 60, 9, TEXT("brick:6:8")},
		{"foyer_lueur", 60, 9, TEXT("brick:1:4")}, {"foyer_ouvrage", 60, 9, TEXT("work:4")}, {"foyer_banc", 60, 9, TEXT("work:6")},
		{"foyer_bougies", 320, 5, TEXT("candle:2")}};
	for (const FCase& One : Cases)
	{
		for (const float W : {1440.f, 1920.f, 2520.f})
		{
			FBSMenuHearthScreen Screen(Full(), State(One.Games, One.Wins));
			Screen.Resize(W);
			Hover(Screen, One.Focus);
			Wait(Screen, 1.2f);
			BS_TRUE("le survol choisit la brique", Screen.GetPage().FocusId() == FString(One.Focus));
			const std::string Name = std::string(One.Name) + (W < 1500.f ? "_4_3" : (W > 2000.f ? "_21_9" : ""));
			BS_TRUE("Foyer lisible", PaintFlaws(Screen, Name.c_str(), W).IsEmpty());
		}
	}
	// Tous les textes tiennent : chaque brique ouverte ou non, à la largeur la plus étroite
	for (const int32 Games : {14, 260, 320})
	{
		FBSMenuHearthScreen All(Full(), State(Games, Games > 300 ? 5 : (Games > 100 ? 2 : 0)));
		All.Resize(1440.f);
		for (const FBSMenuItem& It : TArray<FBSMenuItem>(All.GetPage().Items))
		{
			Hover(All, It.Id);
			Wait(All, 0.3f);
			FRecorder R(1440.f);
			All.Paint(R);
			const FString Flaw = Flaws(R);
			if (!Flaw.IsEmpty()) { std::printf("  %s : %s\n", BSSaveJson::ToUtf8(It.Id).c_str(), BSSaveJson::ToUtf8(Flaw).c_str()); }
			BS_TRUE("fiche lisible", Flaw.IsEmpty());
			for (const FRecorder::FLine& L : R.Lines) { BS_TRUE("la fiche reste au-dessus du bouton Fermer", L.X < 1440.f - 72.f - 440.f || L.Y < 936.f || L.Text.Contains(TEXT("Fermer")) || L.Text.Contains(TEXT("chap"))); }
		}
	}
	// Attiser, porter, lire
	const FBSMenuHearth Late = State(60, 9);
	FBSMenuHearthScreen Use(Full(), Late);
	Use.Resize(1920.f);
	const auto PressOn = [&Use](const TCHAR* Id)
	{
		Use.Events.Reset();
		Hover(Use, Id);
		Use.Input(EBSMenuInput::Accept);
		return Use.Events.Num() > 0 ? Use.Events[0].Id + FString(TEXT("=")) + Use.Events[0].Arg : FString();
	};
	BS_TRUE("le pied d'un conduit s'attise", PressOn(TEXT("work:4")) == FString(TEXT("stoke=faille")));
	BS_TRUE("une lueur ouverte se porte", PressOn(TEXT("brick:1:4")) == FString(TEXT("wear=lueur:vert_de_gris")));
	BS_TRUE("une carte n'a rien à valider", PressOn(TEXT("brick:0:0")).IsEmpty());
	BS_TRUE("le Banc d'épreuve ne s'attise pas", PressOn(TEXT("work:6")).IsEmpty());
	Hover(Use, TEXT("brick:0:4"));
	Wait(Use, 0.4f);
	BS_TRUE("la page ouverte se lit", ShowsText(Use, TEXT("Trente-deux")));
	FBSMenuHearthScreen Cold(Full(), State(0, 0));
	Cold.Resize(1920.f);
	Hover(Cold, TEXT("brick:0:4"));
	Wait(Cold, 0.4f);
	Hover(Cold, TEXT("work:5"));
	Wait(Cold, 0.4f);
	BS_FALSE("la Couronne ne s'attise pas : seules les victoires la chauffent", ShowsText(Cold, TEXT("Attise")));
	for (const float W : {1440.f, 1920.f, 2520.f})
	{
		FBSMenuHearthScreen Names(Full(), State(14, 0));
		Names.Resize(W);
		Hover(Names, TEXT("close"));
		Wait(Names, 0.6f);
		FRecorder R(W);
		Names.Paint(R);
		FString Ink;
		for (const FRecorder::FLine& L : R.Lines) { Ink += L.Text + FString(TEXT(" ")); }
		for (const FBSMenuHearthWork& Work : State(14, 0).Works)
		{
			for (const FBSMenuHearthPiece& P : Work.Pieces)
			{
				if (P.bOwned) { continue; }
				BS_TRUE("le nom du prochain palier est écrit sur sa brique", Ink.Contains(P.Name));
				break;
			}
		}
		BS_TRUE("les signes sont expliqués", Ink.Contains(TEXT("Mutateur")) && Ink.Contains(TEXT("Pièce de boss")));
	}
	// À la manette : du pied d'un ouvrage à sa brique suivante, qui s'attise sans redescendre, puis le conduit d'à côté
	FBSMenuHearthScreen Pad(Full(), State(14, 0));
	Pad.Env.bPad = true;
	Pad.Resize(1920.f);
	Wait(Pad, 0.4f);
	Hover(Pad, TEXT("work:1"));
	Pad.Input(EBSMenuInput::Up);
	BS_TRUE("la croix monte dans le conduit", Pad.GetPage().FocusId().StartsWith(TEXT("brick:1:")));
	for (int32 I = 0; I < 12 && !(Pad.Events.Num() > 0 && Pad.Events[0].Id == FString(TEXT("stoke"))); ++I)
	{
		Pad.Input(EBSMenuInput::Up);
		Pad.Events.Reset();
		Pad.Input(EBSMenuInput::Accept);
	}
	BS_TRUE("une brique froide s'attise avec A", Pad.Events.Num() > 0 && Pad.Events[0].Id == FString(TEXT("stoke")) && Pad.Events[0].Arg == FString(TEXT("trait")));
	Pad.Input(EBSMenuInput::Right);
	BS_TRUE("la croix passe au conduit voisin", Pad.GetPage().FocusId().StartsWith(TEXT("brick:2:")));
	// Tout est rallumé : les bougies portent la partie qui les a allumées
	const FBSMenuHearth Crown = State(320, 5);
	Hover(Cold, TEXT("brick:0:4"));
	Wait(Cold, 0.4f);
	BS_TRUE("les bougies sont là", Crown.bCrown && Crown.CandleTotal == 24 && (Crown.Candles.Num() > 0 || Crown.Nights > 0));
	BS_FALSE("et pas avant", State(14, 0).bCrown);
	BS_TRUE("un palier lointain garde son secret", ShowsText(Cold, TEXT("Encore froid")) && !ShowsText(Cold, TEXT("inventaire")));
	BS_PASS;
}

BS_TEST(FBSMenusHearthGainTest, "BestSlayer.Menus.Foyer.FinDePartie")
{
	using namespace BSMenusTestUtil;
	using namespace BSMenusHearthUtil;
	struct FCase { const char* Name; int32 Games; int32 Wins; bool bWon; };
	const FCase Cases[] = {{"fin_foyer_premiere", 1, 0, false}, {"fin_foyer_defaite", 13, 0, false}, {"fin_foyer_boss", 18, 0, false}, {"fin_foyer_victoire", 18, 9, true}};
	for (const FCase& One : Cases)
	{
		FBSMetaReport Report;
		Played(One.Games, One.Wins, &Report);
		FBSMenuEndRun Run = End(One.bWon);
		const FBSMenuMasteryReport Told = BSCoreMenuBridge::ToMenu(Report, Data());
		BS_TRUE("braises dites avec leur raison", Told.Hearth.bKnown && !Told.Hearth.Next.Name.IsEmpty() && (Told.Hearth.WavesShort > 0 ? Told.Hearth.Embers.Num() == 0 : Told.Hearth.Embers.Num() > 0 && Told.Hearth.Total > 0 && !Told.Hearth.Why.IsEmpty()));
		Run.Mastery.Hearth = Told.Hearth;
		Run.Cause = One.bWon ? FString() : FString(BS_TR("Plus aucune vie"));
		if (One.bWon) { Run.Mastery.Unlocked.Add(BS_SAMPLE("Cape de l'Aube", "Cape of Dawn")); }
		for (const float W : {1440.f, 1920.f, 2520.f})
		{
			FBSMenuEnd Screen(Slice(), Run);
			Screen.Resize(W);
			Wait(Screen, 5.f);
			const std::string Name = std::string(One.Name) + (W < 1500.f ? "_4_3" : (W > 2000.f ? "_21_9" : ""));
			BS_TRUE("fin lisible", PaintFlaws(Screen, Name.c_str(), W).IsEmpty());
			BS_TRUE("le prochain palier est annoncé, ou ce qu'il faut tenir", Told.Hearth.WavesShort > 0 ? ShowsText(Screen, TEXT("La prochaine fois, tiens")) : ShowsText(Screen, TEXT("Bientôt : ")) || ShowsText(Screen, TEXT("À la prochaine partie : ")));
			if (One.bWon) { BS_TRUE("le déblocage de maîtrise reste visible à côté du Foyer", ShowsText(Screen, TEXT("Cape de l'Aube")) || ShowsText(Screen, TEXT("Cape de l’Aube"))); }
			int32 Knocks = 0;
			for (const EBSMenuSound Heard : Screen.Sounds) { Knocks += Heard == EBSMenuSound::Kindle ? 1 : 0; }
			BS_EQ("le marteau sonne quand un palier s'ouvre, une fois", Knocks, Told.Hearth.Lit.Num() > 0 ? 1 : 0);
			if (!One.bWon)
			{
				FRecorder R(W);
				Screen.Paint(R);
				int32 Causes = 0;
				for (const FRecorder::FLine& L : R.Lines) { Causes += L.Text.Contains(TEXT("t'a eu")) || L.Text.Contains(TEXT("Plus aucune vie")) ? 1 : 0; }
				BS_EQ("une seule cause de défaite à l'écran", Causes, 1);
			}
		}
	}
	BS_PASS;
}

BS_TEST(FBSMenusAshTest, "BestSlayer.Menus.PauseCendre")
{
	using namespace BSMenusTestUtil;
	FBSMenuRun R = Run();
	FBSMenuPause Before(Slice(), R);
	Before.Resize(1920.f);
	Wait(Before, 1.f);
	BS_FALSE("rien n'a brûlé : rien ne le dit", ShowsText(Before, TEXT("brûlée")));
	R.Picked[1].Burned = 1;
	R.Picked[3].Burned = 1;
	R.Picked[0].Count = 3;
	R.Picked[0].Burned = 1;
	FBSMenuPause After(Slice(), R);
	After.Resize(1920.f);
	Wait(After, 1.f);
	BS_TRUE("la carte brûlée à la forge se voit dans la pause", ShowsText(After, TEXT("Brûlée : ne fait plus effet")) && ShowsText(After, TEXT("1 sur 3 brûlée.")) && PaintFlaws(After, "pause_cendre").IsEmpty());
	BS_TRUE("cendre : tous les exemplaires, sinon non", R.Picked[1].IsAsh() && !R.Picked[0].IsAsh());
	BS_PASS;
}

BS_TEST(FBSMenusEndTalesTest, "BestSlayer.Menus.FinRaconte")
{
	using namespace BSMenusTestUtil;
	// Avant : « Un Tireur t'a eu », et rien d'autre. Après : ce qu'il restait au boss, et comment battre le Tireur
	FBSMenuEndRun Run = End(false);
	Run.Cause = BS_TR("Plus aucune vie");
	Run.Mastery.Hearth.Killer = BS_TR("Un Tireur");
	{
		FBSMenuEnd Plain(Slice(), Run);
		Plain.Resize(1920.f);
		Wait(Plain, 5.f);
		BS_FALSE("sans boss debout, aucun pourcentage de vie", ShowsText(Plain, TEXT("Il lui restait")) || ShowsText(Plain, TEXT("Recycleur : ")));
	}
	Run.FoeId = TEXT("tireur");
	Run.BossId = TEXT("grand_recycleur");
	Run.BossLeft = 12;
	BS_TRUE("un autre a porté le coup : le boss est nommé", BSMenuEndModel::BossLeftText(Run) == FString(TEXT("Le Grand Recycleur : 12\u00A0%")));
	for (const float W : {1440.f, 1920.f, 2520.f})
	{
		FBSMenuEnd Screen(Slice(), Run);
		Screen.Resize(W);
		Wait(Screen, 5.f);
		BS_TRUE("défaite face au boss lisible", PaintFlaws(Screen, W < 1500.f ? "fin_boss_restant_4_3" : (W > 2000.f ? "fin_boss_restant_21_9" : "fin_boss_restant"), W).IsEmpty());
		BS_TRUE("la leçon du tueur", ShowsText(Screen, TEXT("Son orbe file droit")));
		FRecorder Page;
		Screen.Paint(Page);
		int32 Under = 0;
		for (const FRecorder::FLine& L : Page.Lines)
		{
			if (!L.Text.Contains(TEXT("Niveau"))) { continue; }
			++Under;
			BS_TRUE("héros, carte, vague et niveau tiennent à côté du tueur", L.X >= 95.f && L.X + L.W <= W - 95.f);
		}
		BS_EQ("sur une ligne", Under, 1);
	}
	Run.FoeId = Run.BossId;
	BS_TRUE("le boss lui-même", BSMenuEndModel::BossLeftText(Run) == FString(TEXT("Il lui restait 12\u00A0%")));
	Run.bWon = true;
	BS_TRUE("gagné : rien", BSMenuEndModel::BossLeftText(Run).IsEmpty());

	// Équipe : un haut fait chacun, jamais deux fois le même
	FBSMenuEndRun Net = End(false);
	Net.bOnline = true;
	Net.Cause = BS_TR("Plus aucune vie");
	Net.Mastery.Hearth.Killer = BS_TR("Le Contremaître");
	Net.FoeId = TEXT("contremaitre");
	Net.BossId = TEXT("contremaitre");
	Net.BossLeft = 4;
	Net.MySlot = 2;
	const auto Mate = [](int32 Slot, const TCHAR* Hero, int32 Kills, int32 Damage, int32 Revives, int32 Falls)
	{
		FBSTeamMate M;
		M.Slot = Slot;
		M.HeroId = Hero;
		M.Kills = Kills;
		M.Damage = Damage;
		M.Revives = Revives;
		M.Falls = Falls;
		return M;
	};
	Net.Team = {Mate(1, TEXT("severe"), 96, 61200, 0, 3), Mate(2, TEXT("fantassin"), 143, 48210, 0, 2), Mate(3, TEXT("breche"), 71, 30400, 4, 1), Mate(4, TEXT("demain_9"), 88, 39900, 1, 0)};
	const TArray<BSTeamDeeds::EDeed> Deeds = BSTeamDeeds::Share(Net.Team);
	BS_TRUE("chacun le sien", Deeds[0] == BSTeamDeeds::EDeed::Damage && Deeds[1] == BSTeamDeeds::EDeed::Kills && Deeds[2] == BSTeamDeeds::EDeed::Rescue && Deeds[3] == BSTeamDeeds::EDeed::Standing);
	BS_TRUE("personne n'a rien fait : personne n'est humilié", BSTeamDeeds::Text(BSTeamDeeds::Share({Mate(1, TEXT("severe"), 0, 0, 0, 0), Mate(2, TEXT("severe"), 0, 0, 0, 0)})[0], Net.Team[0], TEXT("0")) == FString(TEXT("A tenu sa place")));
	for (const float W : {1440.f, 1920.f})
	{
		FBSMenuEnd Screen(Slice(), Net);
		Screen.Resize(W);
		Wait(Screen, 5.f);
		BS_TRUE("bilan d'équipe lisible", PaintFlaws(Screen, W < 1500.f ? "fin_equipe_4_3" : "fin_equipe", W).IsEmpty());
		BS_TRUE("le sauveteur est nommé pour ça", ShowsText(Screen, TEXT("A relevé ses alliés 4 fois")) && ShowsText(Screen, TEXT("Jamais au sol")));
	}
	// Hôte : son écran de fin s'ouvre, puis un dernier coup tombe avant l'envoi ; les invités reçoivent SON bilan
	{
		TArray<FBSTeamMate> Live = Net.Team;
		FBSTeamTally Host, Guest;
		Host.Count = [&Live]() { return Live; };
		Live[0].Kills = 97;
		const TArray<FBSTeamMate> Seen = Host.Close();
		BS_EQ("compté à l'instant où on le demande, dernier coup compris", Seen[0].Kills, 97);
		Live[0].Kills = 98;
		Guest.Set(Host.Close());
		const TArray<FBSTeamMate>& Far = Guest.Close();
		bool bSame = Far.Num() == Seen.Num();
		for (int32 I = 0; bSame && I < Seen.Num(); ++I) { bSame = Far[I] == Seen[I]; }
		BS_TRUE("même bilan chez l'hôte et chez l'invité", bSame && Far.Num() == 4);
	}
	Net.Team = {Net.Team[1]};
	FBSMenuEnd Alone(Slice(), Net);
	Alone.Resize(1920.f);
	Wait(Alone, 5.f);
	BS_FALSE("seul : pas de bilan d'équipe", ShowsText(Alone, TEXT("Ensemble")));
	BS_PASS;
}

BS_TEST(FBSMenusHearthHubTest, "BestSlayer.Menus.Foyer.Parvis")
{
	using namespace BSMenusTestUtil;
	using namespace BSMenusHearthUtil;
	const FBSMenuHubDecor Bare = BSMenuHubLayout::Build();
	FBSMenuHubDecor Off = Bare;
	BSMenuHubLayout::Dress(Off, FBSMenuHearth());
	BS_TRUE("sans Foyer, rien ne change", Off.Fires.Num() == Bare.Fires.Num() && Off.Wicks.Num() == Bare.Wicks.Num() && Off.Blocks.Num() == Bare.Blocks.Num() && Off.Trophies.Num() == 0);
	struct FCase { const char* Name; int32 Games; int32 Wins; };
	const FCase Cases[] = {{"hub_foyer_neuf", 0, 0}, {"hub_foyer_12", 12, 0}, {"hub_foyer_60", 60, 9}, {"hub_foyer_260", 260, 2}};
	int32 LastFires = 0;
	int32 LastWicks = 0;
	float LastTall = 0.f;
	for (const FCase& One : Cases)
	{
		const FBSMenuHearth S = State(One.Games, One.Wins);
		FBSMenuHubDecor D = Bare;
		BSMenuHubLayout::Dress(D, S);
#ifdef BS_CLOUD_TESTS
		SaveHubScene(D, One.Name);
#endif
		float Tall = 0.f;
		for (const FBSMenuHubFire& F : D.Fires) { Tall += F.H; }
		std::printf("  %s : %d feux, %d bougies, flammes %.2f m\n", One.Name, D.Fires.Num(), D.Wicks.Num(), static_cast<double>(Tall));
		BS_TRUE("le lieu se rallume, jamais l'inverse", D.Fires.Num() >= LastFires && D.Wicks.Num() >= LastWicks && Tall > LastTall);
		LastFires = D.Fires.Num();
		LastWicks = D.Wicks.Num();
		LastTall = Tall;
		BS_TRUE("le décor importé reste valable", BSMenuHubLayout::Stamp(D.Faces) == BSMenuHubLayout::Stamp(Bare.Faces));
		BS_EQ("quatre socles", D.Blocks.Num(), Bare.Blocks.Num() + 4);
		int32 Flat = 0;
		for (const FBSMenuHubFace& F : D.Trophies)
		{
			const FVector N = FVector::CrossProduct(F.B - F.A, F.C - F.A);
			const FVector M = FVector::CrossProduct(F.C - F.A, F.D - F.A);
			Flat += FVector::DotProduct(N, N) < 1e-16 && FVector::DotProduct(M, M) < 1e-16 ? 1 : 0;
		}
		BS_EQ("aucune face plate sur les trophées", Flat, 0);
		for (int32 I = Bare.Blocks.Num(); I < D.Blocks.Num(); ++I)
		{
			const FBSMenuHubBlock& B = D.Blocks[I];
			const auto Room = [&B](double X, double Z) { return FMath::Max(FMath::Abs(X - B.Center.X) - B.Size.X * 0.5, FMath::Abs(Z - B.Center.Z) - B.Size.Z * 0.5); };
			BS_TRUE("départ et mannequin libres", Room(BSMenuHub::SpawnX, BSMenuHub::SpawnZ) > 1.0 && Room(BSMenuHub::DummyX, BSMenuHub::DummyZ) > 1.2);
			for (const FBSMenuStation& Near : BSMenuHub::Stations(Slice(), TEXT("fantassin"))) { BS_TRUE("station libre", Room(Near.X, Near.Z) > 0.9); }
			for (int32 K = 0; K < Bare.Blocks.Num(); ++K)
			{
				const FBSMenuHubBlock& Old = Bare.Blocks[K];
				if (Old.bWall) { continue; }
				const double Gap = FMath::Max(FMath::Abs(Old.Center.X - B.Center.X) - (Old.Size.X + B.Size.X) * 0.5, FMath::Abs(Old.Center.Z - B.Center.Z) - (Old.Size.Z + B.Size.Z) * 0.5);
				BS_TRUE("le héros passe entre un socle et ses voisins", Gap > 1.2);
			}
		}
	}
	// La première chute allume déjà deux vasques : ce qui a tué, et le premier record
	FBSMenuHearth Red = State(1, 0);
	FBSMenuHubDecor First = Bare;
	BSMenuHubLayout::Dress(First, Red);
	BS_EQ("la forge, la couleur de sa mort, celle du record", First.Fires.Num(), 3);
	// Chaque vasque et chaque socle parle, dans l'écran, à toutes les largeurs
	const FBSMenuHearth Late = State(60, 9);
	BS_EQ("rien au milieu de l'allée", BSMenuHubLayout::SightAt(0.f, 3.f), -1);
	const FCase Voices[] = {{"", 0, 0}, {"", 60, 9}};
	for (const FCase& One : Voices)
	{
		const FBSMenuHearth S = State(One.Games, One.Wins);
		for (int32 I = 0; I < BSMenuHubLayout::NumBasins + BSMenuHubLayout::NumPlinths; ++I)
		{
			const FVector At = I < BSMenuHubLayout::NumBasins ? BSMenuHubLayout::BasinAt(I) : BSMenuHubLayout::PlinthAt(I - BSMenuHubLayout::NumBasins);
			BS_EQ("on se tient devant", BSMenuHubLayout::SightAt(static_cast<float>(At.X) * 0.8f, static_cast<float>(At.Z)), I);
			for (const float W : {1440.f, 1920.f, 2520.f})
			{
				FBSMenuHubOverlay O(Slice());
				O.Time = 60.f;
				O.SetSight(BSMenuHubLayout::SightText(I, S), BSMenuHubLayout::SightTint(I, S));
				for (int32 K = 0; K < 20; ++K) { O.Time += 0.02f; O.Settle(0.02f); }
				FRecorder R(W);
				O.Paint(R);
				BS_TRUE("elle parle", R.Lines.Num() > 0);
				const FString Flaw = Flaws(R);
				if (!Flaw.IsEmpty()) { std::printf("  vue %d : %s\n", I, BSSaveJson::ToUtf8(Flaw).c_str()); }
				BS_TRUE("lisible", Flaw.IsEmpty());
			}
		}
	}
	// Retour de partie : la brique tombe avec son nom, la vasque flambe, puis la Veilleuse parle
	FBSMetaReport Fresh;
	Played(18, 9, &Fresh);
	const FBSMenuHearthGain Won = BSCoreMenuBridge::ToMenu(Fresh, Data()).Hearth;
	BS_TRUE("cette partie rallume quelque chose", Won.Lit.Num() > 1 && Won.LitGenres.Num() == Won.Lit.Num());
	for (const float W : {1440.f, 1920.f, 2520.f})
	{
		FBSMenuHubOverlay Back(Slice());
		Back.Time = 30.f;
		Back.Kindle(Won);
		Back.Say(TEXT("Une phrase."), FBSMenuColor::Hex(0xD8493A), 8.f, FBSMenuHubOverlay::KindleS);
		for (const float Age : {0.1f, 0.6f, 2.f})
		{
			Back.Time = 30.f + Age;
			FRecorder R(W);
			Back.Paint(R);
			if (Age > 1.f && W < 2000.f && W > 1500.f) { R.Save("hub_palier_ouvert"); }
			BS_TRUE("lisible pendant la chute", Flaws(R).IsEmpty());
			bool bSpeaks = false;
			bool bNamed = false;
			for (const FRecorder::FLine& L : R.Lines) { bSpeaks |= L.Text.Contains(TEXT("Une phrase")); bNamed |= L.Text.Contains(Won.Lit[0].Name); }
			BS_FALSE("la Veilleuse attend son tour", bSpeaks);
			BS_TRUE("le palier est nommé", bNamed || Age < 0.5f);
		}
		Back.Time = 30.f + FBSMenuHubOverlay::KindleS + 1.f;
		BS_TRUE("puis elle parle", Back.IsSaying());
	}
	// Le gain dit son effet, entier, pour chaque carte et chaque mutateur du jeu, avec la ligne « Et aussi » la plus longue
	int32 Told = 0;
	for (const FBSMenuHearthNote& Note : Slice().HearthNotes)
	{
		FBSMenuHearthGain One = Won;
		while (One.Lit.Num() > 3) { One.Lit.RemoveAt(One.Lit.Num() - 1); }
		const bool bCard = Note.Id.StartsWith(TEXT("carte:"));
		if (Note.Text.IsEmpty() || (!bCard && !Note.Id.StartsWith(TEXT("mutateur:")))) { continue; }
		if (!bCard) { while (One.Lit.Num() > 1) { One.Lit.RemoveAt(One.Lit.Num() - 1); } }
		One.Lit[0].Kind = bCard ? TEXT("carte") : TEXT("mutateur");
		One.Lit[0].Target = Note.Id.Mid(bCard ? 6 : 9, Note.Id.Len());
		FBSMenuHubOverlay Back(Slice());
		Back.Time = 30.f;
		Back.Kindle(One);
		Back.Time = 32.f;
		FRecorder R(1440.f);
		Back.Paint(R);
		FString Read;
		for (const FRecorder::FLine& L : R.Lines) { Read += L.Text + FString(TEXT(" ")); }
		const FString Flaw = Flaws(R);
		if (!Flaw.IsEmpty() || !Read.Contains(Note.Text)) { std::printf("  %s : %s\n", BSSaveJson::ToUtf8(Note.Id).c_str(), BSSaveJson::ToUtf8(Flaw).c_str()); }
		BS_TRUE("effet dit en entier", Flaw.IsEmpty() && Read.Contains(Note.Text));
		++Told;
	}
	BS_TRUE("toutes les cartes y passent", Told > 60);
	BS_TRUE("la vasque monte puis revient à sa taille", BSMenuHubLayout::FlareScale(0.4f) > 1.8f && BSMenuHubLayout::FlareScale(0.f) == 1.f && BSMenuHubLayout::FlareScale(BSMenuHubLayout::FlareS) == 1.f);
	// Toutes les phrases de la Veilleuse tiennent
	const FBSSaveValue& All = Data()["paroles"];
	int32 Said = 0;
	for (int32 G = 0; G < All.Num(); ++G)
	{
		FBSMenuHubOverlay O(Slice());
		O.Time = 20.f;
		O.Say(BSLangue::Tr(BSSaveJson::FromUtf8(All.At(G)["dit"].AsText())), FBSMenuColor::Hex(0xD8493A), 8.f);
		O.Time = 22.f;
		FRecorder R(1440.f);
		O.Paint(R);
		BS_TRUE("phrase lisible", R.Lines.Num() > 0 && Flaws(R).IsEmpty());
		++Said;
	}
	std::printf("  %d phrases\n", Said);
	BS_TRUE("assez de phrases", Said >= 60);
	FBSMenuHubOverlay O(Slice());
	O.Time = 10.f;
	O.Say(Late.Line, Late.Flame, 8.f);
	O.Time = 12.f;
	FRecorder Shown;
	O.Paint(Shown);
	Shown.Save("hub_veilleuse");
	BS_FALSE("le Foyer dit ce qui vient", BSMenuHub::HearthLine(Late).IsEmpty());
	// Vulcain parle ensuite de la dernière partie, une fois la Veilleuse tue
	BS_TRUE("sans partie, Vulcain se tait", BSMenuHub::SmithLine(FString(), 0.f, 0, 0).IsEmpty());
	const FString LostRun = BSMenuHub::SmithLine(TEXT("lost"), 900.f, 1220, 0);
	BS_TRUE("il cite le compte", LostRun.Contains(BSMenuFormat::GroupDigits(1220)));
	O.Reply(LostRun);
	BS_FALSE("il attend la fin de la Veilleuse", O.IsReplying());
	O.Time = 21.f;
	BS_TRUE("puis il répond", O.IsReplying());
	FRecorder Smith;
	O.Paint(Smith);
	Smith.Save("hub_vulcain");
	bool bHeard = false;
	for (const FRecorder::FLine& L : Smith.Lines) { bHeard = bHeard || L.Text.Contains(TEXT("Vulcain")); }
	BS_TRUE("sa phrase se lit", bHeard);
	O.Time = 40.f;
	BS_FALSE("il ne se répète pas", O.IsReplying());
	for (const TCHAR* Fate : {TEXT("won"), TEXT("lost"), TEXT("abandoned")})
	{
		for (const float S : {60.f, 400.f, 1500.f})
		{
			for (int32 Turn = 0; Turn < 2; ++Turn)
			{
				FBSMenuHubOverlay One(Slice());
				One.Time = 20.f;
				One.Say(TEXT("Une phrase."), FBSMenuColor::Hex(0xD8493A), 0.5f);
				One.Reply(BSMenuHub::SmithLine(Fate, S, 12345, Turn));
				One.Time = 23.f;
				FRecorder R(1440.f);
				One.Paint(R);
				BS_TRUE("phrase de Vulcain entière", One.IsReplying() && R.Lines.Num() > 0 && Flaws(R).IsEmpty());
			}
		}
	}
	BS_PASS;
}

BS_TEST(FBSMenusSharesTest, "BestSlayer.Menus.Fin.PartsCent")
{
	// Trois tiers affichés 33 + 33 + 33 ne feraient que 99 ; la miette reste une miette
	TArray<FBSMenuSource> Rows;
	for (const float S : {0.332f, 0.332f, 0.332f, 0.004f}) { FBSMenuSource One; One.Share = S; Rows.Add(One); }
	int32 Sum = 0;
	const TArray<FBSMenuSource> Out = BSMenuEndModel::Rounded(Rows);
	for (int32 I = 0; I < 3; ++I) { Sum += FMath::RoundToInt(Out[I].Share * 100.f); }
	BS_EQ("les parts font 100", Sum, 100);
	BS_TRUE("la miette reste sous 1 %", Out[3].Share < 0.005f);
	BS_EQ("rien à partager", BSMenuEndModel::Rounded({}).Num(), 0);
	BS_PASS;
}

BS_TEST(FBSMenusItemShareTest, "BestSlayer.Menus.Fin.PartDesObjets")
{
	// Trois augments de la même compétence affichaient chacun sa part entière (24 %, 24 %, 24 %)
	using namespace BSMenusTestUtil;
	FBSMenuEndRun Run = End(true);
	Run.Picked.Reset();
	for (const TCHAR* Id : {TEXT("a"), TEXT("b"), TEXT("c")})
	{
		FBSMenuPicked P = Pick(Id, Id, TEXT("rare"), BS_SAMPLE("Portée +10 %", "Range +10%"), TEXT(""), true);
		P.Kit = TEXT("attack");
		Run.Picked.Add(P);
	}
	for (const FBSMenuDecisive& D : BSMenuEndModel::Decisive(Slice(), Run))
	{
		BS_TRUE("un renfort de compétence ne montre pas de part", D.Share < 0.f);
		BS_TRUE("il dit ce qu'il fait", D.Reason == FString(BS_SAMPLE("Portée +10 %", "Range +10%")));
	}
	// Un effet qui frappe seul garde sa mesure ; deux objets au même effet se la partagent
	Run.Picked.Reset();
	Run.ByTag = {{TEXT("attack_1"), 8000}, {TEXT("chain"), 2000}};
	Run.Picked.Add(Pick(TEXT("arc"), TEXT("Arc"), TEXT("rare"), TEXT("x"), TEXT(""), false, TEXT("overcharge_chain")));
	const float Alone = BSMenuEndModel::Decisive(Slice(), Run)[0].Share;
	BS_NEAR("part de l'effet", Alone, 0.2f, 0.0005f);
	Run.Picked.Add(Pick(TEXT("gant"), TEXT("Gant"), TEXT("rare"), TEXT("x"), TEXT(""), false, TEXT("overcharge_chain")));
	float Sum = 0.f;
	for (const FBSMenuDecisive& D : BSMenuEndModel::Decisive(Slice(), Run)) { Sum += D.Share; }
	BS_NEAR("à deux, la même somme", Sum, Alone, 0.0005f);
	// Le geste d'une transformation est mesuré à part, sous le nom de la transformation
	Run.ByTag = {{TEXT("attack_1"), 8000}, {TEXT("geste_aube"), 2000}};
	bool bNamed = false;
	for (const FBSMenuSource& S : BSMenuEndModel::Sources(Slice(), Run)) { bNamed = bNamed || (S.Damage == 2000 && S.Label == BSLangue::Tr(FString(TEXT("Lame de l'Aube")))); }
	BS_TRUE("la Lame de l'Aube a sa ligne", bNamed);
	// À l'écran : trois renforts de la même compétence, sans part inventée
	Run.Picked.Reset();
	const FString Emblem = TEXT("../../unreal/BestSlayer/Data/cards/emblem_tempete_elargie.png");
	Run.Picked.Add(Pick(TEXT("arc"), BS_SAMPLE("Arc de foudre", "Lightning Arc"), TEXT("legendaire"), BS_SAMPLE("Le finisher frappe trois ennemis proches", "The finisher hits three nearby enemies"), TEXT("../../unreal/BestSlayer/Data/cards/emblem_gant_surcharge.png"), false, TEXT("overcharge_chain")));
	Run.Picked.Add(Pick(TEXT("a"), BS_SAMPLE("Moulinet élargi", "Wider Whirl"), TEXT("epique"), BS_SAMPLE("Le Moulinet touche 25 % plus loin.", "Whirl reaches 25% farther."), *Emblem, true));
	Run.Picked.Add(Pick(TEXT("b"), BS_SAMPLE("Rappel vif", "Swift Recall"), TEXT("rare"), BS_SAMPLE("La lame revient plus vite.", "The blade returns faster."), *Emblem, true));
	Run.Picked[1].Kit = Run.Picked[2].Kit = TEXT("skill");
	Run.ByTag = {{TEXT("attack_1"), 14000}, {TEXT("finisher"), 9800}, {TEXT("blade"), 13000}, {TEXT("chain"), 4100}, {TEXT("geste_aube"), 5200}};
	FBSMenuEnd Screen(Slice(), Run);
	Screen.Resize(1920.f);
	Wait(Screen, 5.f);
	BS_TRUE("bilan lisible", PaintFlaws(Screen, "bilan_builds", 1920.f).IsEmpty());
	BS_PASS;
}

BS_TEST(FBSMenusBenchTest, "BestSlayer.Menus.Foyer.BancEtArenes")
{
	using namespace BSMenusTestUtil;
	using namespace BSMenusHearthUtil;
	FBSMenuProfile P = Profile();
	P.Hearth = State(3, 0);
	P.Last.Map = TEXT("radome");
	FBSMenuHome New(Full(), P, EBSMenuHomePhase::Setup);
	New.Resize(1920.f);
	Wait(New, 1.f);
	BS_TRUE("arène éteinte : la dernière choisie retombe sur une arène ouverte", New.GetLaunch().Map != FString(TEXT("radome")) && !New.GetLaunch().Map.IsEmpty());
	BS_TRUE("et l'écran dit qui la rallume", ShowsText(New, TEXT("La Bobine la rallume")));
	BS_FALSE("pas de Banc d'épreuve avant la première victoire", New.GetPage().Find(TEXT("bench"))->bEnabled);
	BS_TRUE("réglages lisibles", PaintFlaws(New, "reglages_foyer_neuf").IsEmpty());
	P.bTeam = true;
	FBSMenuHome Team(Full(), P, EBSMenuHomePhase::Setup);
	Team.Resize(1920.f);
	Wait(Team, 0.6f);
	BS_TRUE("en équipe, toutes les arènes s'ouvrent", Team.GetLaunch().Map == FString(TEXT("radome")) && !ShowsText(Team, TEXT("la rallume")));
	P.bTeam = false;
	P.Hearth = State(60, 9);
	for (const float W : {1440.f, 1920.f, 2520.f})
	{
		FBSMenuHome Home(Full(), P, EBSMenuHomePhase::Setup);
		Home.Resize(W);
		Wait(Home, 1.f);
		const auto Press = [&Home](const TCHAR* Id)
		{
			Hover(Home, Id);
			Home.Input(EBSMenuInput::Accept);
		};
		BS_TRUE("réglages lisibles", PaintFlaws(Home, W < 1500.f ? "reglages_foyer_4_3" : (W > 2000.f ? "reglages_foyer_21_9" : "reglages_foyer"), W).IsEmpty());
		Press(TEXT("bench"));
		BS_TRUE("le Banc d'épreuve s'ouvre", Home.GetPhase() == EBSMenuHomePhase::Bench);
		Press(TEXT("trial:t_garde"));
		Press(TEXT("trial:t_face_cachee"));
		Press(TEXT("trial:t_derniers_mots"));
		Press(TEXT("trial:t_paires"));
		Press(TEXT("trial:t_paires"));
		Wait(Home, 0.6f);
		BS_TRUE("trois épreuves, cinq poinçons", Home.GetLaunch().Trials.Num() == 3);
		BS_TRUE("Banc d'épreuve lisible", PaintFlaws(Home, W < 1500.f ? "banc_4_3" : (W > 2000.f ? "banc_21_9" : "banc"), W).IsEmpty());
		Home.Input(EBSMenuInput::Back);
		Wait(Home, 0.6f);
		BS_TRUE("Retour revient aux réglages, sur le Banc d'épreuve", Home.GetPhase() == EBSMenuHomePhase::Setup && Home.GetPage().FocusId() == FString(TEXT("bench")) && ShowsText(Home, TEXT("5 poinçons en jeu")));
		BS_TRUE("la partie part avec ses épreuves", BSMenuTravel::Options(Home.GetLaunch()).Contains(TEXT("?BSEpreuves=t_garde,t_face_cachee,t_derniers_mots")));
		BS_FALSE("une reprise ne les répète pas", BSMenuTravel::ResumeOptions(Home.GetLaunch()).Contains(TEXT("BSEpreuves")));
		const FBSMenuLaunch Kept = BSCoreMenuBridge::LaunchFromSave(BSCoreMenuBridge::LaunchToSave(Home.GetLaunch()));
		BS_TRUE("elles restent cochées la fois suivante", Kept.Trials.Num() == 3 && Kept.Trials[1] == FString(TEXT("t_face_cachee")));

		// Partie courte : cinq poinçons pris, quatre comptent, et l'écran le dit avant
		Press(TEXT("mode:tranche"));
		BS_TRUE("la partie courte plafonne", ShowsText(Home, TEXT("4 poinçons en jeu")));
		Press(TEXT("bench"));
		Press(TEXT("trial:t_derniere_chance"));
		Wait(Home, 0.6f);
		BS_TRUE("le plafond est dit", ShowsText(Home, TEXT("Partie courte : 4 poinçons comptent")));
		BS_TRUE("Banc court lisible", PaintFlaws(Home, W < 1500.f ? "banc_court_4_3" : (W > 2000.f ? "banc_court_21_9" : "banc_court"), W).IsEmpty());
		Home.Input(EBSMenuInput::Back);
		Wait(Home, 0.6f);
		// Cauchemar : une seule vie, « Dernière chance » n'a rien à retirer
		Press(TEXT("mode:complete"));
		Press(TEXT("difficulty:cauchemar"));
		BS_FALSE("l'épreuve sans effet est décochée", Home.GetLaunch().Trials.Contains(TEXT("t_derniere_chance")));
		BS_EQ("les autres restent", Home.GetLaunch().Trials.Num(), 3);
		Press(TEXT("bench"));
		Press(TEXT("trial:t_derniere_chance"));
		Wait(Home, 0.6f);
		BS_FALSE("elle ne se coche plus", Home.GetLaunch().Trials.Contains(TEXT("t_derniere_chance")));
		BS_TRUE("et l'écran dit pourquoi", ShowsText(Home, TEXT("Déjà le cas en Cauchemar")));
		BS_TRUE("Banc en Cauchemar lisible", PaintFlaws(Home, W < 1500.f ? "banc_cauchemar_4_3" : (W > 2000.f ? "banc_cauchemar_21_9" : "banc_cauchemar"), W).IsEmpty());
	}
	BS_PASS;
}

BS_TEST(FBSMenusTeamBenchTest, "BestSlayer.Menus.Foyer.BancAuSalon")
{
	using namespace BSMenusTestUtil;
	using namespace BSMenusHearthUtil;
	const FBSMenuHearth Winner = State(60, 9);
	for (const float W : {1440.f, 1920.f, 2520.f})
	{
		const char* const Tail = W < 1500.f ? "_4_3" : (W > 2000.f ? "_21_9" : "");
		// Hôte : la ligne des épreuves sous la carte, la feuille, et une demande par coche
		FBSMenuOnlineView V = Lobby(true, 3);
		V.Mode = TEXT("complete");
		V.Notice.Key = TEXT("status.back_in_lobby");
		FBSMenuOnline Host(Full(), V);
		Host.SetHearth(Winner);
		Host.Resize(W);
		Wait(Host, 1.f);
		BS_TRUE("sans épreuve : dit", Host.IsOnTeam() && ShowsText(Host, TEXT("Sans épreuve")));
		Hover(Host, TEXT("bench"));
		Host.Input(EBSMenuInput::Accept);
		BS_TRUE("la feuille s'ouvre", Host.IsOnBench());
		Wait(Host, 0.6f);
		Hover(Host, TEXT("trial:t_garde"));
		Host.Input(EBSMenuInput::Accept);
		BS_TRUE("la coche part au réseau", LastArg(Host, TEXT("online.trials")) == FString(TEXT("t_garde")) && Host.GetView().Trials.Num() == 0);
		V.Trials = {TEXT("t_garde"), TEXT("t_derniers_mots"), TEXT("t_face_cachee")};
		Host.SetView(V);
		BS_TRUE("le focus reste sur sa tuile", Host.IsOnBench() && Host.GetPage().FocusId() == FString(TEXT("trial:t_garde")));
		Host.Input(EBSMenuInput::Accept);
		BS_TRUE("décocher garde les autres", LastArg(Host, TEXT("online.trials")) == FString(TEXT("t_derniers_mots,t_face_cachee")));
		Wait(Host, 0.6f);
		BS_TRUE("feuille de l'hôte lisible", PaintFlaws(Host, (std::string("coop_banc_hote") + Tail).c_str(), W).IsEmpty());
		Host.Input(EBSMenuInput::Back);
		Wait(Host, 0.6f);
		BS_TRUE("retour à l'équipe, sur les épreuves", Host.IsOnTeam() && !Host.IsOnBench() && Host.GetPage().FocusId() == FString(TEXT("bench")) && ShowsText(Host, TEXT("5 poinçons en jeu")));
		BS_TRUE("équipe lisible", PaintFlaws(Host, (std::string("coop_equipe_banc") + Tail).c_str(), W).IsEmpty());

		// Invité : il lit les épreuves sans rien ouvrir, et la feuille lui dit ce qu'elles valent pour lui
		FBSMenuOnlineView G = Lobby(false, 3);
		G.Mode = TEXT("complete");
		G.Players[1].bReady = true;
		FBSMenuOnline Guest(Full(), G);
		Guest.SetHearth(State(3, 0));
		Guest.Resize(W);
		Wait(Guest, 1.f);
		BS_TRUE("rien à ouvrir sans épreuve", Guest.IsOnTeam() && Guest.GetPage().Find(TEXT("bench")) == nullptr);
		G.Trials = V.Trials;
		Guest.SetView(G);
		Wait(Guest, 0.3f);
		BS_TRUE("le changement se dit", ShowsText(Guest, TEXT("L'hôte a changé les épreuves.")));
		Wait(Guest, 5.f);
		BS_TRUE("les épreuves se lisent", ShowsText(Guest, TEXT("Garde rapprochée, Derniers mots, Face cachée")));
		BS_TRUE("salon de l'invité lisible", PaintFlaws(Guest, (std::string("coop_invite_banc") + Tail).c_str(), W).IsEmpty());
		Hover(Guest, TEXT("bench"));
		Guest.Input(EBSMenuInput::Accept);
		Wait(Guest, 0.6f);
		BS_TRUE("sa feuille ne fait que se lire", Guest.IsOnBench() && !Guest.GetPage().Find(TEXT("trial:t_garde"))->bEnabled && ShowsText(Guest, TEXT("ces poinçons sont pour toi aussi")));
		BS_TRUE("elle nomme ce qu'il gagnera, jamais le Banc qu'il a sous les yeux", ShowsText(Guest, TEXT("Titre · Sans les gants, et 2 autres"))
			&& !ShowsText(Guest, TEXT("tu ouvres : Le banc")));
		BS_TRUE("feuille de l'invité lisible", PaintFlaws(Guest, (std::string("coop_banc_invite") + Tail).c_str(), W).IsEmpty());
		G.Trials.Reset();
		Guest.SetView(G);
		BS_FALSE("plus d'épreuve : la feuille se ferme", Guest.IsOnBench());
		BS_FALSE("rien n'est parti de l'invité", Guest.HasEvent(TEXT("online.trials")));
	}
	// Hôte sans victoire : la ligne dit quand elle s'ouvre
	FBSMenuOnlineView V = Lobby(true, 2);
	V.Notice.Key = TEXT("status.back_in_lobby");
	FBSMenuOnline New(Full(), V);
	New.SetHearth(State(3, 0));
	New.Resize(1920.f);
	Wait(New, 1.f);
	BS_TRUE("pas avant la première victoire", ShowsText(New, TEXT("Après ta première victoire")) && !New.GetPage().Find(TEXT("bench"))->bEnabled);
	BS_PASS;
}

#endif
