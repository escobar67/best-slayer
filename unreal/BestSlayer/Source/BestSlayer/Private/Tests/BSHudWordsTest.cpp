// Phrases du HUD de partie (hôte, invité, noms des alliés, Entraînement), posées comme en jeu et mesurées avec les vraies
// polices. BSLangueProbe rejoue tout en anglais : rien de coupé, rien hors de l'écran, rien en français.
// Cloud : bash unreal/tools/cloud-tests/run.sh tutoriel
#include "BSTestMacros.h"

#ifdef BS_CLOUD_TESTS

#include "BSTutorialRecorder.h"
#include "Core/BSLangue.h"
#include "Enemies/BSBestiaryLines.h"
#include "Match/BSHudWords.h"
#include "Match/BSMatchPlay.h"
#include "Tutorial/BSPracticeScreens.h"
#include "UI/BSComfort.h"
#include "UI/Menus/BSKeyGlyph.h"
#include "UI/Menus/BSMenuDraw.h"

namespace BSHudWordsTestUtil
{
	using BSTutorialTestUtil::FRecorder;

	inline FBSFlatJson Json(const char* Name)
	{
		FBSFlatJson Out;
		for (const BSTutorialFixture::FEntry& E : BSTutorialFixture::Files().at(Name))
		{
			if (E.Text != nullptr) { Out.AddText(FString(E.Key), FString(E.Text)); }
			else { Out.AddNumber(FString(E.Key), E.Number); }
		}
		return Out;
	}

	/** Taille réelle à 1080p (BSHudPaint::Readable et ReadableFixed). */
	inline float Grown(float Px) { return FMath::Max(BSComfort::Grown(Px), BSComfort::FloorPx); }
	inline float Fixed(float Px) { return FMath::Max(Px, BSComfort::FloorPx); }

	/** Textes à la taille choisie par le joueur, le temps d'un bloc. */
	struct FTextScale
	{
		explicit FTextScale(float To) : Was(BSComfort::Get()) { FBSComfort Now = Was; Now.TextScale = To; BSComfort::Set(Now); }
		~FTextScale() { BSComfort::Set(Was); }
		FTextScale(const FTextScale&) = delete;
		FTextScale& operator=(const FTextScale&) = delete;
		FBSComfort Was;
	};

	inline void Middle(FRecorder& R, float Top, const FString& Text, const FBSMenuTextStyle& Style) { R.Text(R.Width() * 0.5f, Top + Style.Px, Text, Style.Aligned(EBSMenuAlign::Center)); }
	/** Texte en lignes centrées, « … » s'il en faut plus (BSHudPaint::WrappedCentered). */
	inline void Wrapped(FRecorder& R, float Mid, float Top, float Width, const FString& Text, const FBSMenuTextStyle& Style, int32 Lines)
	{
		R.Paragraph(Mid, Top + Style.Px, Width, Text, Style.Aligned(EBSMenuAlign::Center), Style.Px * 1.1f, Lines);
	}
	/** Touches et ce qu'elles font, sur une ligne centrée (BSHudPaint::KeyLine). */
	inline void Keys(FRecorder& R, float Top, const TArray<FString>& Names, const TArray<FString>& Words, float Px)
	{
		const float KeyH = Px * 1.5f;
		const FBSMenuTextStyle Style = BSMenuDraw::Number(Px);
		float Wide = 0.f;
		for (int32 I = 0; I < Words.Num(); ++I) { Wide += BSKeyGlyph::Width(R, Names[I], KeyH) + 10.f + R.TextWidth(Words[I], Style) + (I > 0 ? 40.f : 0.f); }
		float X = (R.Width() - Wide) * 0.5f;
		for (int32 I = 0; I < Words.Num(); ++I)
		{
			BSKeyGlyph::Draw(R, X, Top + KeyH * 0.5f, Names[I], KeyH);
			X += BSKeyGlyph::Width(R, Names[I], KeyH) + 10.f;
			R.Text(X, Top + KeyH * 0.5f + Px * 0.36f, Words[I], Style);
			X += R.TextWidth(Words[I], Style) + 40.f;
		}
	}
	inline FBSWaveLine Line(EBSWaveLineKind Kind, int32 Seconds)
	{
		FBSWaveLine L;
		L.Kind = Kind;
		L.Wave = 18;
		L.Total = 20;
		L.Seconds = Seconds;
		return L;
	}
	/** Les lignes d'un même niveau se touchent-elles ? */
	inline FString Touching(const FRecorder& R)
	{
		for (int32 I = 0; I < R.Lines.Num(); ++I)
		{
			for (int32 J = I + 1; J < R.Lines.Num(); ++J)
			{
				const FRecorder::FLine& A = R.Lines[I];
				const FRecorder::FLine& B = R.Lines[J];
				if (FMath::Abs(A.Y - B.Y) < FMath::Min(A.Px, B.Px) * 0.7f && A.X < B.X + B.W && B.X < A.X + A.W) { return A.Text + FString(TEXT(" | ")) + B.Text; }
			}
		}
		return FString();
	}
	inline FString Faults(const FRecorder& R)
	{
		const FString Bad = BSTutorialTestUtil::Flaws(R);
		const FString Said = Bad.IsEmpty() ? Touching(R) : Bad;
		if (!Said.IsEmpty()) { std::printf("        %s : %s\n", BSLangue::IsFrench() ? "fr" : "autre langue", *Said); }
		return Said;
	}
}

BS_TEST(FBSHudWordsTopTest, "BestSlayer.Langue.HautDeLEcran")
{
	using namespace BSHudWordsTestUtil;
	const FBSFlatJson Waves = Json("arena_waves.json");
	TArray<FString> Specials = {FString(), Waves.TextOr(TEXT("rift.wave_label"), FString())};
	for (const TCHAR* Id : {TEXT("horde"), TEXT("feu_artifice"), TEXT("garde"), TEXT("chasse")}) { Specials.Add(Waves.TextOr(FString(TEXT("specials.")) + Id + TEXT(".label"), FString())); }
	for (int32 I = 1; I < Specials.Num(); ++I) { BS_FALSE("vague spéciale nommée", Specials[I].IsEmpty()); }
	for (const float W : {1440.f, 1920.f})
	{
		for (const float Scale : {1.f, 1.5f})
		{
			const FTextScale Mine(Scale);
			const auto Top = [W](const FString& Wave, const FString& Under, const FString& Third, const FString& Clock, const char* Name)
			{
				FRecorder R(W);
				R.Box({0.f, 0.f, W, 1080.f}, FBSMenuColor::Hex(0x26303A));
				const float High = Grown(30.f);
				Middle(R, 24.f, Wave, BSMenuDraw::Title(High));
				Middle(R, 24.f + High * 1.25f + 10.f, Under, BSMenuDraw::Body(Grown(18.f)));
				Middle(R, 24.f + High * 1.25f + 52.f, Third, BSMenuDraw::Body(Grown(18.f)));
				R.Text(W - 40.f, 28.f + Grown(24.f), Clock, BSMenuDraw::Number(Grown(24.f)).Aligned(EBSMenuAlign::Right));
				if (Name != nullptr) { R.Save(FString(Name) + (W < 1500.f ? TEXT("_4_3") : TEXT(""))); }
				return Faults(R).IsEmpty();
			};
			const FString Clock = BSMatchPlay::ClockText(1234.0);
			for (const FString& Special : Specials)
			{
				const bool bShow = Scale == 1.f && Special == Specials[1];
				BS_TRUE("vague", Top(BSHudWords::Wave(Line(EBSWaveLineKind::Wave, -1), false, Special), BSHudWords::Foes(48, BSMatchPlay::WaveLeftText(42.0)), BSHudWords::Escort(false, 0), Clock, bShow ? "hud_haut" : nullptr));
			}
			for (const EBSWaveLineKind Kind : {EBSWaveLineKind::Prepare, EBSWaveLineKind::BreakNext, EBSWaveLineKind::BreakFinal})
			{
				for (const int32 Seconds : {-1, 1, 12})
				{
					BS_TRUE("pause", Top(BSHudWords::Wave(Line(Kind, Seconds), Kind == EBSWaveLineKind::BreakFinal, FString()), BSHudWords::Foes(1, FString()), BSHudWords::Escort(true, 64), Clock, nullptr));
				}
			}
			for (const EBSWaveLineKind Kind : {EBSWaveLineKind::Boss, EBSWaveLineKind::Hidden}) { BS_TRUE("rien à dire", BSHudWords::Wave(Line(Kind, 3), true, Specials[1]).IsEmpty()); }
		}
	}
	BS_PASS;
}

BS_TEST(FBSHudWordsMiddleTest, "BestSlayer.Langue.MilieuDeLEcran")
{
	using namespace BSHudWordsTestUtil;
	for (const float W : {1440.f, 1920.f})
	{
		for (const float Scale : {1.f, 1.5f})
		{
			const FTextScale Mine(Scale);
			// Refus de l'hôte, un par écran
			for (const TCHAR* Code : {TEXT("maxed"), TEXT("no_rerolls"), TEXT("stale"), TEXT("stale_stall"), TEXT("host_only"), TEXT("already_open"), TEXT("floor"), TEXT("no_stats"), TEXT("no_event"), TEXT("dead"), TEXT("out_of_reach"), TEXT("not_in_match")})
			{
				FRecorder R(W);
				const FString Why = BSHudWords::GuestRefusal(Code);
				BS_TRUE("un refus se dit en mots", !Why.IsEmpty() && !Why.Contains(TEXT("_")));
				Middle(R, 1080.f * 0.59f, Why, BSMenuDraw::Body(Grown(22.f)));
				BS_TRUE("refus lisible", Faults(R).IsEmpty());
			}
			BS_TRUE("rien à dire", BSHudWords::GuestRefusal(TEXT("match_over")).IsEmpty());
			// Choix sans menus : clavier et manette
			for (const BSHudWords::EChoice At : {BSHudWords::EChoice::Start, BSHudWords::EChoice::Pause, BSHudWords::EChoice::Over, BSHudWords::EChoice::ConfirmQuit, BSHudWords::EChoice::ConfirmNew})
			{
				for (const bool bPad : {false, true})
				{
					FRecorder R(W);
					R.Box({0.f, 0.f, W, 1080.f}, FBSMenuColor::Hex(0x0B0F14));
					TArray<FString> Names, Words;
					for (const BSHudWords::FKeySaid& One : BSHudWords::Choice(At))
					{
						Names.Add(One.bLeave ? FString(bPad ? TEXT("Vue") : TEXT("Retour arrière")) : One.bNew ? FString(bPad ? TEXT("Croix ↑") : TEXT("Entrée")) : FString(bPad ? TEXT("Start") : At == BSHudWords::EChoice::Pause ? TEXT("Échap") : TEXT("Entrée")));
						Words.Add(One.Words);
					}
					Middle(R, 216.f, At == BSHudWords::EChoice::Start ? BS_TR("BEST SLAYER") : BS_TR("PAUSE"), BSMenuDraw::Title(Grown(84.f)));
					Keys(R, 430.f, Names, Words, Grown(22.f));
					if (W > 1500.f && Scale == 1.f && !bPad)
					{
						if (At == BSHudWords::EChoice::Pause) { R.Save(TEXT("hud_choix")); }
						if (At == BSHudWords::EChoice::ConfirmNew) { R.Save(TEXT("hud_confirmer")); }
					}
					BS_TRUE("choix lisible", Faults(R).IsEmpty());
				}
			}
			// Partie qui ne démarre pas ; allié à terre, avec le nom le plus large permis
			FRecorder R(W);
			Middle(R, 200.f, BS_SAY("La partie n'a pas pu démarrer : %s", BS_TR("données de la partie illisibles")), BSMenuDraw::Body(Grown(24.f)));
			Middle(R, 300.f, BSHudWords::Plate(BS_SAMPLE("MMMMMMMMMMMMWWWWWWWWWWWW"), true, 128), BSMenuDraw::Number(Grown(20.f)));
			Middle(R, 400.f, BSHudWords::Plate(BS_SAMPLE("Camille"), false, 12), BSMenuDraw::Number(Grown(20.f)));
			BS_TRUE("messages lisibles", Faults(R).IsEmpty());
		}
	}
	BS_PASS;
}

BS_TEST(FBSHudWordsLessonTest, "BestSlayer.Langue.LeconDuKO")
{
	using namespace BSHudWordsTestUtil;
	// Chaque ennemi, chaque boss : sa leçon tient sous le K.O. (trois lignes) et à la pause suivante (deux lignes)
	int32 Told = 0;
	for (const float W : {1440.f, 1920.f})
	{
		for (const float Scale : {1.f, 1.5f})
		{
			const FTextScale Mine(Scale);
			for (int32 No = 0; BSBestiaryLines::LessonAt(No) != nullptr; ++No)
			{
				const FString Id = BSBestiaryLines::LessonAt(No)->Id;
				FRecorder R(W);
				R.Box({0.f, 0.f, W, 1080.f}, FBSMenuColor::Hex(0x26303A));
				FString Rule;
				const FString Head = BSBestiaryLines::Coming(FString(TEXT("tireur,petard,")) + Id, Id, Rule);
				Middle(R, 72.f, Head, BSMenuDraw::Body(Grown(21.f)));
				Wrapped(R, W * 0.5f, 130.f, W * 0.86f, Rule, BSMenuDraw::Body(Grown(19.f)), 2);
				const FString Fell = BSBestiaryLines::Fell(Id);
				Wrapped(R, W * 0.5f, 618.f, FMath::Min(860.f, W * 0.86f), Fell, BSMenuDraw::Body(Grown(21.f)), 3);
				BS_TRUE("leçon entière et lisible", !Fell.IsEmpty() && !Rule.IsEmpty() && Faults(R).IsEmpty());
				++Told;
			}
		}
	}
	BS_EQ("quatorze leçons, quatre tailles d'écran", Told, 56);
	BS_PASS;
}

BS_TEST(FBSHudWordsStallTest, "BestSlayer.Langue.EtalDuMarchand")
{
	using namespace BSHudWordsTestUtil;
	// L'étal dessiné en pleine partie : chaque objet du jeu, sain puis maudit, tient dans sa case de 420 sur 196
	const FBSFlatJson Items = Json("etal_objets.json");
	const FBSFlatJson Events = Json("etal_marchand.json");
	const FString Merchant = TEXT("events.marchand_louche.");
	const TArray<FString> Pitches = Events.Texts(Merchant + TEXT("pitches"));
	const int32 Curses = Events.ArrayNum(Merchant + TEXT("curses"));
	BS_TRUE("données lues", Pitches.Num() > 3 && Curses > 0 && Items.ArrayNum(TEXT("items")) > 40);
	constexpr float W = 420.f;
	constexpr float H = 196.f;
	constexpr float Left = 1920.f - W - 40.f;
	int32 Shown = 0;
	for (int32 At = 0; At < Items.ArrayNum(TEXT("items")); At += 3)
	{
		FRecorder R(1920.f);
		R.Box({0.f, 0.f, 1920.f, 1080.f}, FBSMenuColor::Hex(0x26303A));
		float Y = 120.f;
		R.Text(Left, Y + 24.f, BS_TR("Marchand Louche"), BSMenuDraw::Title(30.f));
		Wrapped(R, Left + W * 0.5f, Y + 34.f, W, BSHudWords::Patter(At == 0 ? FString() : Pitches[(At / 3) % Pitches.Num()]), BSMenuDraw::Body(Fixed(18.f)), 2);
		Y += 98.f;
		for (int32 I = At; I < FMath::Min(At + 3, Items.ArrayNum(TEXT("items"))); ++I)
		{
			const FString Key = FBSFlatJson::Key(TEXT("items"), I);
			const float Mid = Left + W * 0.5f;
			const bool bCursed = (At / 3) % 2 == 1;
			R.Box({Left, Y, W, H}, FBSMenuColor::Hex(0x0B0F14).WithA(0.86f));
			Wrapped(R, Mid, Y + 8.f, W - 28.f, BSLangue::ShowKept(Items.TextOr(Key + TEXT(".name"), FString())), BSMenuDraw::Title(25.f), 1);
			Wrapped(R, Mid, Y + BSHudWords::StallTextTop, W - 28.f, BSLangue::ShowLinesKept(Items.TextOr(Key + TEXT(".description"), FString())), BSMenuDraw::Body(Fixed(18.f)), BSHudWords::StallLines(bCursed));
			if (bCursed) { Wrapped(R, Mid, Y + BSHudWords::StallCurseTop, W - 28.f, BSHudWords::Curse(Events.TextOr(FBSFlatJson::Key(Merchant + TEXT("curses"), I % Curses) + TEXT(".label"), FString())), BSMenuDraw::Body(Fixed(18.f), FBSMenuColor::Hex(0xBE8CFF)), 1); }
			R.Text(Left + 16.f, Y + H - 34.f + 20.f, BSHudWords::Price(I % 3 == 2, 1220, I % 3 == 1 ? 1175 : 0), BSMenuDraw::Number(Fixed(20.f)));
			Y += H + 12.f;
		}
		if (Shown++ == 1) { R.Save(TEXT("hud_etal")); }
		BS_TRUE("étal lisible", Faults(R).IsEmpty());
	}
	BS_PASS;
}

BS_TEST(FBSHudWordsPracticeTest, "BestSlayer.Langue.BandeauDEntrainement")
{
	using namespace BSHudWordsTestUtil;
	FBSMenuCatalog Catalog;
	TArray<FString> Errors;
	BSMenuCatalog::Build(BSTutorialTestUtil::LoadFiles(), FBSMenuAvailability(), Catalog, Errors);
	TArray<FString> Notices;
	for (const TCHAR* Boss : {TEXT("contremaitre"), TEXT("mere_crachat"), TEXT("grand_recycleur"), TEXT("astrarique")})
	{
		Notices.Add(BSHudWords::Beaten(BSMatchPlay::BossLabel(Boss)));
		Notices.Add(BSHudWords::Phase(BSMatchPlay::BossLabel(Boss), 3));
	}
	Notices.Add(BSHudWords::FieldFull(12));
	Notices.Add(BS_TR("Terrain vidé"));
	for (const TCHAR* Foe : {TEXT("arpenteur"), TEXT("bourdon"), TEXT("glaneur")})
	{
		FString Title, Rule;
		BS_TRUE("règle à apprendre", BSBestiaryLines::Line(Foe, Title, Rule));
		Notices.Add(BSLangue::Tr(Rule));
	}
	for (const float W : {1440.f, 1920.f})
	{
		for (int32 I = 0; I < Notices.Num(); ++I)
		{
			FBSPracticePanel P(Catalog, {{TEXT("contremaitre"), BS_TR("Le Contremaître")}}, FBSPracticeCheats());
			P.Resize(W);
			P.SetNotice(Notices[I]);
			for (int32 T = 0; T < 30; ++T) { P.Tick(1.f / 60.f); }
			FRecorder R(W);
			P.Paint(R);
			if (I == Notices.Num() - 2 && W > 1500.f) { R.Save(TEXT("hud_entrainement_bandeau")); }
			BS_TRUE("bandeau dessiné en entier", R.HasText(BSLangue::Chunks(Notices[I])[0]) && BSTutorialTestUtil::Flaws(R).IsEmpty());
		}
	}
	BS_PASS;
}

#endif
