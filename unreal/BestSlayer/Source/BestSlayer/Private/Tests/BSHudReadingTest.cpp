// Lire sans quitter l'ennemi des yeux : calme, viseur, file d'annonces, sons écrits, tailles de texte, touches (U7, U8, U13, U15).
// Cloud : bash unreal/tools/cloud-tests/run.sh interface. PC : BestSlayer.Interface.*
#include "BSTestMacros.h"

#if defined(BS_CLOUD_TESTS) || WITH_DEV_AUTOMATION_TESTS

#include "Core/BSHoldLatch.h"
#include "UI/BSComfort.h"
#include "UI/Hud/BSRunHudAnnounce.h"
#include "UI/Hud/BSRunHudCaptions.h"
#include "UI/Hud/BSRunHudFocus.h"
#include "UI/Hud/BSRunHudGauges.h"
#include "UI/Menus/BSKeyGlyph.h"
#include "UI/Menus/BSTextFit.h"

#if defined(BS_CLOUD_TESTS)
#include "BSRunHudFixture.h"
#else
#include "Data/BSDataTuning.h"
#include "Hero/Common/BSFlatJsonLoader.h"
#endif

namespace BSHudReadingTestUtil
{
	/** Surface qui compte : une lettre vaut une demi-hauteur. */
	class FCounter : public IBSMenuCanvas
	{
	public:
		struct FLine { FString Text; float X = 0.f; float Y = 0.f; float W = 0.f; float Px = 0.f; };
		TArray<FLine> Lines;
		TArray<FBSMenuRect> Forms;
		virtual float Width() const override { return 1920.f; }
		virtual float TextWidth(const FString& Text, const FBSMenuTextStyle& Style) const override { return static_cast<float>(Text.Len()) * Style.Px * 0.5f; }
		virtual FBSMenuPoint ImageSize(const FString&) const override { return FBSMenuPoint{64.f, 64.f}; }
		bool Says(const TCHAR* Part) const
		{
			for (const FLine& L : Lines) { if (L.Text.Contains(Part)) { return true; } }
			return false;
		}

	protected:
		virtual void DrawBox(const FBSMenuRect& R, const FBSMenuColor&) override { Forms.Add(R); }
		virtual void DrawGradient(const FBSMenuRect& R, bool, const TArray<FBSMenuStop>&) override { Forms.Add(R); }
		virtual void DrawImage(const FString&, const FBSMenuRect& R, const FBSMenuRect&, const FBSMenuColor&) override { Forms.Add(R); }
		virtual void DrawGlow(const FBSMenuRect& R, float, const FBSMenuColor&) override { Forms.Add(R); }
		virtual void DrawPoly(const TArray<FBSMenuPoint>& P, const FBSMenuColor&) override { Forms.Add(FBSMenuRect{P[0].X, P[0].Y, 1.f, 1.f}); }
		virtual void DrawStroke(const TArray<FBSMenuPoint>& P, float, const FBSMenuColor&) override { Forms.Add(FBSMenuRect{P[0].X, P[0].Y, 1.f, 1.f}); }
		virtual void DrawTextLine(float X, float BaselineY, const FString& Text, const FBSMenuTextStyle& Style, float) override
		{
			FLine L;
			L.Text = Text;
			L.W = TextWidth(Text, Style);
			L.X = X - (Style.Align == EBSMenuAlign::Center ? L.W * 0.5f : (Style.Align == EBSMenuAlign::Right ? L.W : 0.f));
			L.Y = BaselineY;
			L.Px = Style.Px;
			Lines.Add(L);
		}
	};

	inline FBSRunHudNews News(EBSAnnounce Kind, const TCHAR* Title, float LifeS = 2.f)
	{
		FBSRunHudNews N;
		N.Kind = Kind;
		N.Title = Title;
		N.LifeS = LifeS;
		return N;
	}
	constexpr float Frame = 1.f / 60.f;
	inline void Run(FBSRunHudNewsQueue& Q, float S, bool bHold = false)
	{
		for (int32 I = 0; I < FMath::RoundToInt(S * 60.f); ++I) { Q.Update(bHold, Frame); }
	}
	inline int32 Written(const FBSRunHudNewsQueue& Q)
	{
		FCounter C;
		BSRunHudAnnounce::Paint(C, Q, 100.f, true, 1.f, false);
		return C.Lines.Num();
	}

	/** Réglages de confort remis en place à la fin d'un test. */
	struct FKeepComfort
	{
		FBSComfort Was = BSComfort::Get();
		~FKeepComfort() { BSComfort::Set(Was); BSKeyGlyph::SetPadShown(false); }
	};

	/** hud.json réglé pour Unreal, et tous les déclencheurs sonores du jeu. */
	inline FBSFlatJson TunedHud(TArray<FString>& Cues)
	{
		FBSFlatJson Out;
#if defined(BS_CLOUD_TESTS)
		for (const auto& E : BSRunHudFixture::Hud) { if (E.Text) { Out.AddText(E.Key, E.Text); } else { Out.AddNumber(E.Key, E.Number); } }
		for (const char* Name : BSRunHudFixture::Cues) { Cues.Add(FString(Name)); }
#else
		const BSDataTuning::FScopedOn On;
		TArray<FString> Errors;
		BSFlatJsonLoader::LoadDataFile(TEXT("hud.json"), Out, Errors);
#endif
		return Out;
	}
}

BS_TEST(FBSHudNewsTest, "BestSlayer.Interface.OneAnnouncementAtATime")
{
	using namespace BSHudReadingTestUtil;
	FBSRunHudNewsQueue Q;
	// Vague, événement et trouvaille au même instant : trois textes empilés avant, un seul maintenant
	Q.Say(News(EBSAnnounce::Gain, TEXT("Trouvaille")));
	Q.Say(News(EBSAnnounce::Wave, TEXT("VAGUE 4")));
	Q.Say(News(EBSAnnounce::Event, TEXT("Pluie de cendre")));
	Run(Q, 0.1f);
	BS_TRUE("la vague passe devant", Q.IsShowing() && Q.Current().Title == FString(TEXT("VAGUE 4")));
	TArray<FString> Order;
	for (int32 I = 0; I < 60 * 8; ++I)
	{
		Q.Update(false, Frame);
		BS_TRUE("jamais deux textes à la fois", Written(Q) <= 1);
		if (Q.IsShowing() && (Order.Num() == 0 || !(Order[Order.Num() - 1] == Q.Current().Title))) { Order.Add(Q.Current().Title); }
	}
	BS_TRUE("puis l'événement, puis la trouvaille", Order.Num() == 3 && Order[1] == FString(TEXT("Pluie de cendre")) && Order[2] == FString(TEXT("Trouvaille")));
	BS_FALSE("et plus rien", Q.IsShowing());
	// Une phase de boss coupe ce qui est moins grave ; ce qui n'a pas été lu revient
	Q.Say(News(EBSAnnounce::Event, TEXT("Pluie de cendre")));
	Run(Q, 0.4f);
	Q.Say(News(EBSAnnounce::Phase, TEXT("PHASE II")));
	Run(Q, 0.4f);
	BS_TRUE("la phase est là en moins d'une demi-seconde", Q.Current().Title == FString(TEXT("PHASE II")));
	Run(Q, 2.2f);
	BS_TRUE("l'événement coupé revient", Q.IsShowing() && Q.Current().Title == FString(TEXT("Pluie de cendre")));
	Q.Clear();
	// Carte-titre d'un boss : la file se tait, et une vague périmée ne sort plus
	Q.Say(News(EBSAnnounce::Wave, TEXT("VAGUE 5")));
	Run(Q, 0.3f, true);
	BS_FALSE("silence sous la carte-titre", Q.IsShowing());
	Run(Q, 7.f, true);
	Run(Q, 0.2f);
	BS_FALSE("trop vieille : oubliée", Q.IsShowing());
	// À terre : rien ne vieillit, l'annonce attend le retour
	Q.Say(News(EBSAnnounce::Event, TEXT("Le marchand arrive")));
	for (int32 I = 0; I < 60 * 12; ++I) { Q.Update(true, Frame, true); }
	Run(Q, 0.2f);
	BS_TRUE("douze secondes au sol : l'annonce est dite au retour", Q.IsShowing() && Q.Current().Title == FString(TEXT("Le marchand arrive")));
	// Réplique du boss : elle répond à une esquive, elle n'attend pas la fin d'un événement
	Q.Say(News(EBSAnnounce::Line, TEXT("« Toujours à droite. »")));
	Run(Q, 0.4f);
	BS_TRUE("la réplique est là en moins d'une demi-seconde", Q.Current().Title == FString(TEXT("« Toujours à droite. »")));
	Q.Clear();
	// Rang par rang, le moins important toujours en dernier
	for (const EBSAnnounce Kind : {EBSAnnounce::Gain, EBSAnnounce::Event, EBSAnnounce::Phase, EBSAnnounce::Line}) { Q.Say(News(Kind, *FString::FromInt(static_cast<int32>(Kind)))); }
	FString Told;
	for (int32 I = 0; I < 60 * 9; ++I)
	{
		Q.Update(false, Frame);
		if (Q.IsShowing() && !Told.Contains(Q.Current().Title)) { Told += Q.Current().Title; }
	}
	BS_TRUE("réplique, rage, événement, gain", Told == FString(TEXT("4310")));
	Q.Clear();
	// Le boss frappe : l'événement à l'écran se retire, revient ensuite ; la rage, elle, passe
	Q.Say(News(EBSAnnounce::Event, TEXT("Convoi")));
	Run(Q, 0.4f);
	for (int32 I = 0; I < 60; ++I) { Q.Update(false, Frame, false, true); }
	BS_FALSE("un coup se prépare : silence", Q.IsShowing());
	Q.Say(News(EBSAnnounce::Phase, TEXT("Le boss enrage")));
	for (int32 I = 0; I < 12; ++I) { Q.Update(false, Frame, false, true); }
	BS_TRUE("sauf sa rage", Q.IsShowing() && Q.Current().Title == FString(TEXT("Le boss enrage")));
	Q.Clear();
	Q.Say(News(EBSAnnounce::Event, TEXT("Convoi")));
	Run(Q, 0.4f);
	for (int32 I = 0; I < 60; ++I) { Q.Update(false, Frame, false, true); }
	Run(Q, 0.2f);
	BS_TRUE("coup passé : l'événement non lu revient", Q.IsShowing() && Q.Current().Title == FString(TEXT("Convoi")));
	// Coups enchaînés (1,2 s de coup, 0,5 à 1,0 s de pause) : l'annonce ordinaire attend, sans clignoter ni se perdre
	Q.Clear();
	int32 Lit = 0;
	const auto Fight = [&Q, &Lit](float S, bool bStrike)
	{
		for (int32 I = 0; I < FMath::RoundToInt(S * 60.f); ++I)
		{
			const bool bWas = Q.IsShowing();
			Q.Update(false, Frame, false, bStrike, true);
			Lit += Q.IsShowing() && !bWas ? 1 : 0;
		}
	};
	Fight(0.2f, true);
	Q.Say(News(EBSAnnounce::Event, TEXT("Convoi")));
	for (int32 Blow = 0; Blow < 12; ++Blow)
	{
		Fight(1.2f, true);
		Fight(0.5f + 0.1f * static_cast<float>(Blow % 6), false);
	}
	BS_EQ("vingt secondes de coups : elle ne s'est jamais allumée", Lit, 0);
	BS_EQ("et attend toujours", Q.Waiting(), 1);
	Fight(1.2f, true);
	Fight(1.1f, false);
	BS_FALSE("un répit trop court ne suffit pas", Q.IsShowing());
	Fight(0.3f, false);
	BS_TRUE("vrai répit : elle sort", Q.IsShowing() && Lit == 1);
	Fight(0.6f, false);
	Fight(1.2f, true);
	Fight(1.3f, false);
	BS_TRUE("coupée à mi-lecture : elle revient une fois", Q.IsShowing() && Lit == 2);
	Fight(0.6f, false);
	Fight(1.2f, true);
	Fight(3.f, false);
	BS_TRUE("les deux temps s'ajoutent : lue, elle ne revient plus", !Q.IsShowing() && Lit == 2);
	Q.Say(News(EBSAnnounce::Event, TEXT("Marchand")));
	Fight(0.2f, true);
	Fight(0.2f, true);
	Run(Q, 0.1f);
	BS_TRUE("boss tombé : elle sort aussitôt", Q.IsShowing() && Q.Current().Title == FString(TEXT("Marchand")));
	BS_PASS;
}

BS_TEST(FBSHudCalmTest, "BestSlayer.Interface.HudRestsWhenNothingHappens")
{
	using namespace BSHudReadingTestUtil;
	FBSRunHudCalm Calm;
	const auto Pass = [&Calm](bool bBusy, float S) { for (int32 I = 0; I < FMath::RoundToInt(S * 60.f); ++I) { Calm.Update(bBusy, Frame); } };
	Pass(true, 10.f);
	BS_NEAR("combat : plein", Calm.Alpha(), 1.f, 0.001f);
	Pass(false, 3.5f);
	BS_NEAR("juste après : encore là", Calm.Alpha(), 1.f, 0.001f);
	Pass(false, 2.f);
	BS_NEAR("cinq secondes et demie sans rien : effacé", Calm.Alpha(), 0.f, 0.001f);
	Pass(true, 0.15f);
	BS_NEAR("un coup : revenu en moins de dix images", Calm.Alpha(), 1.f, 0.001f);
	BS_PASS;
}

BS_TEST(FBSHudFocusTest, "BestSlayer.Interface.RhythmReadsAtTheReticle")
{
	using namespace BSHudReadingTestUtil;
	FBSRunHudFocus F;
	const float Ready[3] = {1.f, 1.f, 1.f};
	FBSRunHudBeat B;
	B.From = 2;
	B.To = 9;
	B.HeatMax = 4;
	F.Update(B, Ready, Frame);
	BS_NEAR("rien sans coup", F.JawAlpha(), 0.f, 0.001f);
	// Un coup : les mors arrivent avant l'impact, puis se ferment sur la fenêtre 2 à 9
	float Last = 1.f;
	int32 SeenBefore = 0;
	for (int32 T = 24; T > 0; --T)
	{
		B.ToStrike = T;
		F.Update(B, Ready, Frame);
		SeenBefore += F.JawAlpha() > 0.9f ? 1 : 0;
		BS_NEAR("ouverts avant l'impact", F.Gap(), 1.f, 0.001f);
	}
	BS_TRUE("vus au moins 10 ticks avant l'impact, pas tout l'élan", SeenBefore >= 10 && SeenBefore <= 15);
	B.ToStrike = -1;
	for (int32 T = 0; T <= 9; ++T)
	{
		B.Since = T;
		F.Update(B, Ready, Frame);
		BS_TRUE("ils se ferment sans revenir", F.Gap() <= Last + 0.001f);
		Last = F.Gap();
	}
	BS_NEAR("fermés au dernier tick utile", F.Gap(), 0.f, 0.001f);
	B.Since = 10;
	for (int32 I = 0; I < 8; ++I) { F.Update(B, Ready, Frame); }
	BS_NEAR("partis ensuite", F.JawAlpha(), 0.f, 0.001f);
	FBSRunHudBeat Off;
	Off.ToStrike = 3;
	F.Update(Off, Ready, Frame);
	BS_NEAR("règle éteinte : aucun mors", F.JawAlpha(), 0.f, 0.001f);

	// Une compétence qui revient se voit près du viseur, une seconde, puis plus rien
	const float Wait[3] = {1.f, 0.7f, 1.f};
	F.Update(Off, Wait, Frame);
	BS_EQ("en recharge : pas d'éclat", F.Glint(), -1);
	F.Update(Off, Ready, Frame);
	BS_EQ("revenue : son éclat", F.Glint(), 1);
	F.SetIcon(1, TEXT("skill.png"));
	FCounter C;
	F.Update(Off, Ready, 0.1f);
	F.Paint(C, 960.f, 540.f, 1.f, 1.f, false, false);
	for (const FBSMenuRect& R : C.Forms) { BS_TRUE("à moins de 90 px du viseur", FMath::Abs(R.X - 960.f) < 90.f && FMath::Abs(R.Y - 540.f) < 90.f); }
	BS_TRUE("quelque chose est dessiné", C.Forms.Num() > 0);
	// Boss aux bras levés : le viseur descend à hauteur de la vie. Rien de ce qui l'entoure ne la couvre
	FCounter Low;
	F.Paint(Low, 960.f, 900.f, 1.f, 1.f, false, false);
	const FBSMenuRect Life = BSRunHudGauges::Room(1920.f, FBSRunHudGaugeLayout(), 1.f);
	for (const FBSMenuRect& R : Low.Forms) { BS_TRUE("la vie reste dégagée", R.Bottom() < Life.Y || R.Right() < Life.X); }
	// « L3 TENU » : le stick dessiné, puis le mot
	FCounter Held;
	BSKeyGlyph::Draw(Held, 0.f, 20.f, TEXT("L3 TENU"), 33.f, 1.f, BSKeyGlyph::EPad::Yes, 0.f);
	BS_TRUE("touche tenue : dessin et mot", Held.Says(TEXT("TENU")) && !Held.Says(TEXT("L3")) && BSKeyGlyph::Width(Held, TEXT("L3 TENU"), 33.f) > BSKeyGlyph::Width(Held, TEXT("L3"), 33.f) + 30.f);
	for (int32 I = 0; I < 60; ++I) { F.Update(Off, Ready, Frame); }
	FCounter Empty;
	F.Paint(Empty, 960.f, 540.f, 1.f, 1.f, false, false);
	BS_EQ("tout est prêt : le viseur est nu", Empty.Forms.Num(), 0);
	BS_PASS;
}

BS_TEST(FBSHudNearTest, "BestSlayer.Interface.VitalsStayNearTheEye")
{
	// Distance du viseur au bloc de vie : avant, la barre commençait à 58 px du bord ; elle est maintenant liée au centre
	const FBSRunHudGaugeLayout L;
	for (const float W : {1728.f, 1920.f, 2520.f})
	{
		for (const float Zoom : {0.75f, 1.f, 1.25f})
		{
			const FBSMenuRect R = BSRunHudGauges::Room(W, L, Zoom);
			BS_TRUE("à droite du héros", R.X >= W * 0.5f);
			BS_TRUE("dans l'image", R.Right() <= W - 20.f && R.Bottom() <= 1080.f && R.Y > 540.f);
			const float Dx = R.X + 60.f - W * 0.5f;
			const float Dy = R.Y + 40.f - 540.f;
			const float Now = FMath::Sqrt(Dx * Dx + Dy * Dy);
			const float Was = FMath::Sqrt((W * 0.5f - 120.f) * (W * 0.5f - 120.f) + 400.f * 400.f);
			BS_TRUE("le chiffre de vie est au moins deux fois plus près", Now * 2.f <= Was);
		}
	}
	BS_PASS;
}

BS_TEST(FBSHudCaptionsTest, "BestSlayer.Interface.DangerSoundsAreWritten")
{
	using namespace BSHudReadingTestUtil;
	TArray<FString> Cues;
	const FBSFlatJson Hud = TunedHud(Cues);
	FBSRunHudCaptions Caps;
	Caps.Load(Hud);
	BS_TRUE("une vingtaine de sons de danger", Caps.Book().Num() >= 15);
	int32 Boss = 0;
	for (const FBSRunHudCaptions::FWord& W : Caps.Book())
	{
		BS_FALSE("un texte par son", W.Text.IsEmpty());
		BS_TRUE("court : lisible en un coup d'œil", W.Text.Len() <= 34);
		Boss += W.Rank == 3 ? 1 : 0;
#if defined(BS_CLOUD_TESTS)
		bool bReal = false;
		for (const FString& Name : Cues) { bReal = bReal || Name == W.Cue || W.Cue.StartsWith(*(Name + FString(TEXT("@")))); }
		BS_TRUE("le son existe dans audio_cues.json", bReal);
#endif
	}
	BS_TRUE("les boss aussi", Boss >= 5);

	// Bestiaire : le son commun dit qui arme son coup, et chacun a ses propres sons
	const auto Heard = [&Caps](const TCHAR* Cue, const TCHAR* Who, const TCHAR* Said)
	{
		Caps.Hear(Cue, FVector(300.0, 0.0, 0.0), true, Who);
		const bool bSaid = Caps.Shown().Num() == 1 && Caps.Shown()[0].Text.Contains(Said);
		Caps.Update(5.f);
		return bSaid;
	};
	BS_TRUE("l'Arpenteur se nomme", Heard(TEXT("enemy.windup"), TEXT("arpenteur"), TEXT("Arpenteur")));
	BS_TRUE("le Bourdon aussi", Heard(TEXT("enemy.windup"), TEXT("bourdon"), TEXT("Bourdon")) && Heard(TEXT("bourdon.rise"), TEXT("bourdon"), TEXT("éclater")) && Heard(TEXT("bourdon.silence"), TEXT("bourdon"), TEXT("renforcé")));
	BS_TRUE("le Glaneur aussi", Heard(TEXT("enemy.windup"), TEXT("glaneur"), TEXT("Glaneur")) && Heard(TEXT("glaneur.catch"), TEXT("glaneur"), TEXT("ramasse")) && Heard(TEXT("glaneur.spill"), TEXT("glaneur"), TEXT("hotte")));
	BS_TRUE("un boss dit quelle attaque vient", Heard(TEXT("boss.windup"), TEXT("contremaitre.ram"), TEXT("charge")) && Heard(TEXT("boss.windup"), TEXT("mere_crachat.jet"), TEXT("jet")));
	BS_TRUE("une attaque sans texte garde la ligne commune", Heard(TEXT("boss.windup"), TEXT("contremaitre.inconnue"), TEXT("Le boss prépare")) && Heard(TEXT("boss.windup"), TEXT("contremaitre"), TEXT("Le boss prépare")));
	BS_TRUE("les autres gardent la ligne commune", Heard(TEXT("enemy.windup"), TEXT("faucheur"), TEXT("Un ennemi")));

	Caps.Load(TArray<FBSRunHudCaptions::FWord>{{TEXT("a"), TEXT("Un tir part"), 1}, {TEXT("b"), TEXT("Une mèche brûle"), 2}, {TEXT("c"), TEXT("Le boss prépare un coup"), 3}});
	const FVector Ear(0.0, 0.0, 0.0);
	for (int32 I = 0; I < 30; ++I) { Caps.Hear(TEXT("a"), FVector(500.0, 0.0, 0.0), true); }
	BS_EQ("trente tirs : une ligne", Caps.Shown().Num(), 1);
	Caps.Hear(TEXT("b"), FVector(0.0, -500.0, 0.0), true);
	Caps.Hear(TEXT("c"), FVector(-500.0, 10.0, 0.0), true);
	BS_EQ("deux lignes au plus", Caps.Shown().Num(), 2);
	BS_TRUE("la moins grave a cédé", Caps.Shown()[0].Rank == 3 && Caps.Shown()[1].Rank == 2);
	Caps.Hear(TEXT("inconnu"), Ear, true);
	BS_EQ("un son sans danger ne s'écrit pas", Caps.Shown().Num(), 2);
	Caps.Update(0.3f);
	FCounter C;
	Caps.Paint(C, 960.f, 800.f, Ear, 0.f, 1.f);
	BS_TRUE("d'où vient le son", C.Says(TEXT("mèche brûle, à gauche")) && C.Says(TEXT("un coup, derrière")));
	BS_TRUE("les deux lignes ne se touchent pas", C.Lines.Num() == 2 && FMath::Abs(C.Lines[0].Y - C.Lines[1].Y) >= 30.f);
	FCounter Turned;
	Caps.Paint(Turned, 960.f, 800.f, Ear, -90.f, 1.f);
	BS_TRUE("tourné vers la mèche : elle est devant", Turned.Says(TEXT("mèche brûle")) && !Turned.Says(TEXT("brûle, ")));
	FCounter Far;
	Caps.Paint(Far, 960.f, 800.f, FVector(90000.0, 0.0, 0.0), 0.f, 1.f);
	BS_EQ("trop loin : tu", Far.Lines.Num(), 0);
	Caps.Update(2.f);
	BS_EQ("elles s'effacent", Caps.Shown().Num(), 0);
	BS_PASS;
}

BS_TEST(FBSHoldLatchTest, "BestSlayer.Interface.PressInsteadOfHold")
{
	FBSHoldLatch L;
	BS_TRUE("un appui bref frappe", L.Press(1.0));
	BS_FALSE("et ne reste pas tenu", L.Release(1.12, true));
	BS_TRUE("un appui long frappe", L.Press(2.0));
	BS_TRUE("puis reste tenu sans la main", L.Release(2.4, true) && L.IsLatched());
	BS_FALSE("l'appui suivant relâche, sans second coup", L.Press(4.0));
	BS_FALSE("bouton encore enfoncé : plus tenu", L.WhileDown());
	BS_FALSE("ni après", L.Release(4.6, true));
	L.Press(5.0);
	BS_FALSE("option coupée : comme avant", L.Release(6.0, false));
	L.Press(7.0);
	L.Release(7.5, true);
	L.Drop();
	BS_FALSE("menu ou mise à terre : tout est rendu", L.IsLatched());

	FBSKeyToggle Sheet;
	BS_TRUE("tenue : ouverte", Sheet.Read(true, false));
	BS_FALSE("lâchée : fermée", Sheet.Read(false, false));
	BS_TRUE("bascule : un appui ouvre", Sheet.Read(true, true) && Sheet.Read(true, true));
	BS_TRUE("et reste ouverte", Sheet.Read(false, true));
	BS_FALSE("un autre ferme", Sheet.Read(true, true) || Sheet.Read(false, true));
	BS_PASS;
}

BS_TEST(FBSPaceTest, "BestSlayer.Interface.GameSpeedOnlyAlone")
{
	BS_NEAR("seul : 80 %", BSComfort::Pace(0.8, true), 0.8f, 0.0001f);
	BS_NEAR("jamais moins", BSComfort::Pace(0.3, true), 0.8f, 0.0001f);
	BS_NEAR("jamais plus vite que le jeu", BSComfort::Pace(1.4, true), 1.f, 0.0001f);
	BS_NEAR("à plusieurs : le monde est partagé", BSComfort::Pace(0.8, false), 1.f, 0.0001f);
	BS_PASS;
}

BS_TEST(FBSTextSizeTest, "BestSlayer.Interface.TextGrowsWithoutBeingCut")
{
	using namespace BSHudReadingTestUtil;
	BS_NEAR("un texte de 14 px remonte au plancher", BSComfort::Grown(14.f, 1.f), 20.f, 0.001f);
	BS_NEAR("20 px à 150 %", BSComfort::Grown(20.f, 1.5f), 30.f, 0.001f);
	BS_TRUE("un grand titre grandit peu", BSComfort::Grown(88.f, 1.5f) < 88.f * 1.2f);
	FBSMenuTextStyle Style;
	Style.Px = 20.f;
	const auto Panel = [&Style](IBSMenuCanvas& C)
	{
		C.Box({100.f, 100.f, 300.f, 200.f}, FBSMenuColor{0.f, 0.f, 0.f, 1.f});
		C.Text(130.f, 140.f, TEXT("Court"), Style);                       // libre de grandir (une même colonne garde une même taille)
		C.Text(110.f, 200.f, TEXT("Une ligne de vingt-huit car."), Style); // 280 px dans 290 : presque pas de place
		C.Text(1000.f, 500.f, TEXT("Dehors"), Style);
	};
	FCounter C;
	FBSTextFit::FMemory Kept;
	FBSTextFit::Run(C, 1.5f, false, Kept, Panel);
	BS_EQ("trois textes", C.Lines.Num(), 3);
	BS_NEAR("le court prend toute sa taille", C.Lines[0].Px, 30.f, 0.01f);
	BS_NEAR("le libre aussi", C.Lines[2].Px, 30.f, 0.01f);
	BS_TRUE("le long reste dans son cadre, jamais plus petit qu'avant", C.Lines[1].X + C.Lines[1].W <= 400.5f && C.Lines[1].Px >= 20.f);
	FCounter Plain;
	FBSTextFit::FMemory First;
	FBSTextFit::Run(Plain, 1.f, false, First, Panel);
	BS_NEAR("à 100 %, rien ne change", Plain.Lines[1].Px, 20.f, 0.001f);
	// L'option change, puis la place revient : la mémoire de l'écran se refait
	FCounter Again;
	FBSTextFit::Run(Again, 1.5f, false, First, Panel);
	BS_NEAR("option changée en jeu : vue tout de suite", Again.Lines[0].Px, 30.f, 0.01f);
	FBSTextFit::FMemory Tight = First;
	Tight.Spread = 0.f;
	for (int32 I = 0; I < FBSTextFit::RetryAfter; ++I) { FCounter Later; FBSTextFit::Run(Later, 1.5f, false, Tight, Panel); }
	BS_NEAR("place revenue : l'écran s'écarte de nouveau", Tight.Spread, 1.f, 0.001f);
	// Deux mots d'une même ligne gardent une espace
	FCounter Row;
	FBSTextFit::FMemory Side;
	FBSTextFit::Run(Row, 1.5f, false, Side, [&Style](IBSMenuCanvas& X)
	{
		X.Text(100.f, 140.f, TEXT("Maîtrise"), Style);
		X.Text(200.f, 140.f, TEXT("Rang 3"), Style);
	});
	BS_TRUE("« Maîtrise » et « Rang 3 » ne se collent pas", Row.Lines[1].X - Row.Lines[0].X - Row.Lines[0].W >= 8.f);
	BS_PASS;
}

BS_TEST(FBSKeyGlyphTest, "BestSlayer.Interface.KeysAreDrawnForTheDevice")
{
	using namespace BSHudReadingTestUtil;
	const FKeepComfort Keep;
	const auto Words = [](const TCHAR* Name, BSKeyGlyph::EPad Pad)
	{
		FCounter C;
		BSKeyGlyph::Draw(C, 100.f, 100.f, Name, 32.f, 1.f, Pad);
		FString Out;
		for (const FCounter::FLine& L : C.Lines) { Out = Out + L.Text; }
		return Out;
	};
	FBSComfort Now;
	Now.KeyArt = EBSKeyArt::Xbox;
	BSComfort::Set(Now);
	BS_TRUE("Xbox : la lettre", Words(TEXT("A"), BSKeyGlyph::EPad::Yes) == FString(TEXT("A")));
	BS_TRUE("dans une phrase aussi", BSKeyGlyph::Spoken(TEXT("LB"), BSKeyGlyph::EPad::Yes) == FString(TEXT("LB")));
	Now.KeyArt = EBSKeyArt::PlayStation;
	BSComfort::Set(Now);
	BS_TRUE("PlayStation : un symbole, sans lettre", Words(TEXT("A"), BSKeyGlyph::EPad::Yes).IsEmpty());
	BS_TRUE("les gâchettes changent de nom", Words(TEXT("RT"), BSKeyGlyph::EPad::Yes) == FString(TEXT("R2")));
	BS_TRUE("et dans une phrase", BSKeyGlyph::Spoken(TEXT("A"), BSKeyGlyph::EPad::Yes) == FString(TEXT("Croix")));
	BS_TRUE("au clavier, A reste une touche", Words(TEXT("A"), BSKeyGlyph::EPad::No) == FString(TEXT("A")) && BSKeyGlyph::Spoken(TEXT("A"), BSKeyGlyph::EPad::No) == FString(TEXT("A")));
	BS_TRUE("un clic est une souris, sans mot", Words(TEXT("Clic droit"), BSKeyGlyph::EPad::No).IsEmpty());
	Now.KeyArt = EBSKeyArt::Switch;
	BSComfort::Set(Now);
	BS_TRUE("Switch : B en bas, A à droite, ZR à la gâchette", Words(TEXT("A"), BSKeyGlyph::EPad::Yes) == FString(TEXT("B")) && Words(TEXT("B"), BSKeyGlyph::EPad::Yes) == FString(TEXT("A")) && Words(TEXT("RT"), BSKeyGlyph::EPad::Yes) == FString(TEXT("ZR")));
	BS_TRUE("et dans une phrase", BSKeyGlyph::Spoken(TEXT("Y"), BSKeyGlyph::EPad::Yes) == FString(TEXT("X")) && BSKeyGlyph::Spoken(TEXT("Start"), BSKeyGlyph::EPad::Yes) == FString(TEXT("+")));
	Now.KeyArt = EBSKeyArt::Auto;
	Now.bSwitchPad = true;
	BSComfort::Set(Now);
	BS_TRUE("Switch reconnue à son nom", BSComfort::IsSwitch() && BSComfort::IsSwitchName(TEXT("Nintendo Switch Pro Controller")) && !BSComfort::IsSwitchName(TEXT("DualSense Wireless Controller")));
	Now.bSwitchPad = false;
	Now.bSonyPad = true;
	BSComfort::Set(Now);
	BS_TRUE("choix automatique : la manette branchée", BSComfort::IsSony());
	BS_TRUE("noms de manettes reconnus", BSComfort::IsSonyName(TEXT("DualSense Wireless Controller")) && !BSComfort::IsSonyName(TEXT("XInputController")));
	// La dernière entrée décide pour un nom ambigu
	BSKeyGlyph::SetPadShown(true);
	BS_TRUE("manette en main", Words(TEXT("A"), BSKeyGlyph::EPad::Current).IsEmpty());
	BSKeyGlyph::SetPadShown(false);
	BS_TRUE("clavier en main", Words(TEXT("A"), BSKeyGlyph::EPad::Current) == FString(TEXT("A")));
	BS_PASS;
}

BS_TEST(FBSLockTongsTest, "BestSlayer.Interface.PinceEtViseur")
{
	// Trait d'esquive et icône d'une capacité : jamais sous la pince, à toute taille, ouverte ou non, viseur haut ou bas
	for (const float Zoom : {0.8f, 1.f, 1.3f})
	{
		for (float Base = 26.f; Base <= 62.f; Base += 4.f)
		{
			for (const float Aim : {540.f, 720.f})
			{
				for (const float Off : {-90.f, -30.f, 0.f, 30.f, 90.f})
				{
					FBSLockSpot Spot;
					Spot.bOn = true;
					Spot.X = 960.f + Off * 0.5f;
					Spot.Y = Aim + Off;
					Spot.R = Base * Zoom;
					const FBSRunHudFocus::FSeats Seat = FBSRunHudFocus::Seats(960.f, Aim, Zoom, Spot);
					for (const float Open : {0.f, 0.3f, 0.55f, 0.9f, 1.f})
					{
						for (const bool bLong : {false, true})
						{
							const FBSLockMark::FJaw Jaw = FBSLockMark::Jaw(bLong, Spot.R, Open, FBSLockMark::RimPx);
							for (int32 I = 0; I < Jaw.Inner.Num(); ++I)
							{
								for (const FVector2D& P : {Jaw.Inner[I], Jaw.Outer[I]})
								{
									const FBSMenuPoint At{Spot.X + static_cast<float>(P.X), Spot.Y + static_cast<float>(P.Y)};
									const FBSMenuRect Dash = Seat.Dash.Grow(4.f);
									const FBSMenuRect Icon = Seat.Icon.Grow(4.f);
									BS_FALSE("la pince ne touche pas le trait d'esquive", At.X > Dash.X && At.X < Dash.Right() && At.Y > Dash.Y && At.Y < Dash.Bottom());
									BS_FALSE("ni l'icône", At.X > Icon.X && At.X < Icon.Right() && At.Y > Icon.Y && At.Y < Icon.Bottom());
								}
							}
						}
					}
					BS_TRUE("le trait et l'icône restent près du regard", Seat.Dash.Y - Aim < 300.f && FMath::Abs(Seat.Icon.X - 960.f) < 300.f);
				}
			}
		}
	}
	BS_TRUE("sans pince : places d'origine", FBSRunHudFocus::Seats(960.f, 540.f, 1.f, FBSLockSpot()).Dash.Y < 582.f);
	BS_TRUE("rythme : ouverte avant l'impact, serrée à la fin", FBSLockMark::BeatOpening(44.f, 1.f, 1.f, 0.f, false) > 0.5f && FBSLockMark::BeatOpening(44.f, 1.f, 0.f, 0.f, false) == 0.f);
	for (float R = 26.f; R <= 62.f; R += 2.f)
	{
		const double Shut = FBSLockMark::Jaw(true, R, 0.f, 0.f).Inner[7].X;
		const double Wide = FBSLockMark::Jaw(true, R, FBSLockMark::BeatOpening(R, 1.f, 1.f, 0.f, false), 0.f).Inner[7].X;
		BS_TRUE("petite cible ou grande : au moins 12 px de course", Wide - Shut >= 12.0);
	}
	BS_TRUE("mouvements réduits : elle reste en place", FBSLockMark::BeatOpening(44.f, 1.f, 1.f, 1.f, true) == 0.f);
	BS_PASS;
}

#endif
