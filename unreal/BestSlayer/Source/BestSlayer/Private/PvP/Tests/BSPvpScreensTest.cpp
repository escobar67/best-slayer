// Écran de fin et salon du Débordement (vrais réglages, vrais textes).
// Aperçus : BS_PVP_DUMP=<dossier> bash unreal/tools/cloud-tests/run.sh pvp ; python3 unreal/tools/pvp_previews.py <dossier> <sortie>

#include "../../Tests/BSTestMacros.h"

#if defined(BS_CLOUD_TESTS)

#include "BSPvpMatchUtil.h"
#include "BSPvpRecorder.h"
#include "PvP/BSDebordementLayout.h"
#include "PvP/BSFanalRules.h"
#include "PvP/BSPvpEnd.h"
#include "PvP/BSPvpEndShow.h"
#include "PvP/BSPvpLobby.h"
#include "PvP/BSPvpLobbyShow.h"
#include "PvP/BSPvpStick.h"
#ifdef BS_CLOUD_TESTS
#include "BSPvpGestures.h"
#endif

namespace BSPvpScreensUtil
{
	inline TArray<FBSPvpEndPlayer> Players()
	{
		TArray<FBSPvpEndPlayer> P;
		const FString Names[4] = {BS_TR("Le Fantassin Consumé"), TEXT("Sévère"), TEXT("Demain-9"), TEXT("Brèche")};
		const int32 Values[4][5] = {{12840, 6, 2, 418, 143}, {9120, 3, 4, 160, 98}, {4310, 1, 1, 0, 121}, {7755, 2, 3, 95, 134}};
		for (int32 I = 0; I < 4; ++I)
		{
			FBSPvpEndPlayer& R = P.AddDefaulted_GetRef();
			R.Slot = I + 1;
			R.Name = Names[I];
			R.bLocal = I == 0;
			R.bBot = I != 0;
			for (int32 C = 0; C < 5; ++C) { R.Values[C] = Values[I][C]; }
		}
		return P;
	}

	inline FBSPvpEndData Data(EBSPvpEndResult Result, const FString& Reason)
	{
		TArray<FBSPvpEndPlayer> All = Players();
		BSPvpEndModel::MarkBest(All);
		FBSPvpEndData D;
		D.Result = Result;
		D.ReasonId = Reason;
		D.bSudden = true;
		D.TimeS = 994.f;
		for (int32 I = 0; I < 4; ++I) { D.Teams[I % 2].Players.Add(All[I]); }
		D.Teams[0].bWon = Result == EBSPvpEndResult::Won;
		D.Teams[1].bWon = Result == EBSPvpEndResult::Lost;
		D.Teams[0].Fanal = Result == EBSPvpEndResult::Lost ? 0.f : 0.62f;
		D.Teams[1].Fanal = Result == EBSPvpEndResult::Lost ? 0.31f : (Result == EBSPvpEndResult::Draw ? 0.62f : 0.f);
		D.Teams[0].Spent = 140; D.Teams[0].Sends = 9; D.Teams[0].Bosses = 1;
		D.Teams[1].Spent = 96; D.Teams[1].Sends = 6;
		BSPvpEndModel::FanalTexts(D.Teams[0].Fanal, D.Teams[1].Fanal, D.Teams[0].FanalText, D.Teams[1].FanalText);
		return D;
	}

	/** Signes et noms de la vraie scène, vus de l'emplacement 1 ; Table : part du tableau entrée. */
	inline TArray<FBSPvpEndName> Names(EBSPvpEndResult Result, float Table = 1.f)
	{
		FBSPvpEndShow Show(FBSPvpEndShowConfig::Load(BSPvpTestData::EndStage()), Result, FVector2D(-BSPvpTestData::Debordement().FanalX, 0.f));
		Show.Update(100.f);
		Show.SetTable(Table);
		const TArray<FBSPvpEndPlayer> All = Players();
		TArray<FBSPvpEndName> Out;
		for (const FBSPvpEndActor& A : Show.Actors(1)) { Out.Add(FBSPvpEndName{Show.LabelAt(A), All[A.Slot - 1].Name, A.bMine, A.Slot == 1}); }
		return Out;
	}

	inline TArray<FBSPvpHeroCard> Heroes()
	{
		TArray<FBSPvpHeroCard> H;
		const auto Uv = [](float X, float Y, float S, float W, float Hh) { return FBSMenuRect{X / W, Y / Hh, S / W, S / Hh}; };
		H.Add({TEXT("fantassin"), BS_TR("Le Fantassin Consumé"), BS_TR("Combattant"), TEXT("roster/fantassin_splash.png"), Uv(415.f, 5.f, 250.f, 1024.f, 1536.f), true});
		H.Add({TEXT("breche"), TEXT("Brèche"), BS_TR("Rempart"), TEXT("roster/roster_eres_faille.png"), Uv(212.f, 150.f, 140.f, 1536.f, 1024.f), true});
		H.Add({TEXT("severe"), TEXT("Sévère"), BS_TR("Arcaniste"), TEXT("roster/roster_eres_faille.png"), Uv(660.f, 50.f, 140.f, 1536.f, 1024.f), true});
		H.Add({TEXT("demain_9"), TEXT("Demain-9"), BS_TR("Assassine"), TEXT("roster/roster_eres_faille.png"), Uv(1270.f, 115.f, 140.f, 1536.f, 1024.f), false});
		const float Ratios[] = {509.f / 620.f, 493.f / 527.f, 494.f / 573.f, 489.f / 516.f};
		for (int32 I = 0; I < H.Num(); ++I)
		{
			H[I].Cut = FString(TEXT("../../unreal/BestSlayer/Data/heros/")) + H[I].Id + TEXT(".png");
			H[I].CutRatio = Ratios[I];
		}
		return H;
	}

	/** Dessine un écran à trois largeurs ; vrai si tout tient, sinon écrit le défaut. */
	template <typename TScreen>
	bool Check(const TScreen& Screen, const char* Name)
	{
		for (const float W : {1920.f, 1440.f, 2520.f})
		{
			BSPvpRec::FCanvas C(W);
			Screen.Draw(C);
			if (W == 1920.f) { C.Save(Name); }
			if (W == 1440.f) { C.Save((std::string(Name) + "_4_3").c_str()); }
			const FString Grown = BSPvpRec::GrownFault(W, [&](IBSPvpCanvas& Out) { Screen.Draw(Out); }, Name);
			if (!Grown.IsEmpty())
			{
				std::printf("        %s @%d, texte réglé : %s\n", Name, static_cast<int>(W), *Grown);
				return false;
			}
			const FString Bad = C.bBadNumber ? FString("sommet hors limites") : (!C.Outside().IsEmpty() ? FString("hors cadre ") + C.Outside() : (!C.RawKey().IsEmpty() ? FString("clé ") + C.RawKey()
				: (C.Missing.Num() > 0 ? FString("police ") + C.Missing[0] : C.Overlap())));
			if (!Bad.IsEmpty())
			{
				std::printf("        %s @%d : %s\n", Name, static_cast<int>(W), *Bad);
				return false;
			}
		}
		return true;
	}
}

BS_TEST(FBSPvpStickTest, "BestSlayer.PvP.StickTenu")
{
	using EStep = FBSPvpStick::EStep;
	constexpr float Dt = 1.f / 60.f;
	FBSPvpStick S;
	const auto Count = [&](float Seconds, EStep What)
	{
		int32 N = 0;
		for (float T = 0.f; T < Seconds; T += Dt) { N += S.Step(Dt) == What ? 1 : 0; }
		return N;
	};
	BS_TRUE("première image, valeur pas encore reçue", S.Step(Dt) == EStep::None);
	S.Y = 1.f;
	BS_EQ("il courait encore : rien, même trois secondes", Count(3.f, EStep::Press) + Count(1.f, EStep::Repeat), 0);
	S.Y = 0.f;
	Count(0.2f, EStep::Press);
	S.X = 1.f;
	BS_TRUE("relâché puis poussé : un appui", S.Step(Dt) == EStep::Press && S.Way() == FBSPvpStick::Right);
	BS_EQ("tenu : des répétitions, jamais un second appui", Count(1.f, EStep::Press), 0);
	BS_TRUE("la navigation se répète", Count(0.5f, EStep::Repeat) >= 3);
	S.X = -1.f;
	BS_TRUE("retourné d'un coup : un nouvel appui", S.Step(Dt) == EStep::Press && S.Way() == FBSPvpStick::Left);
	BS_PASS;
}

BS_TEST(FBSPvpEndModelTest, "BestSlayer.PvP.FinBilan")
{
	using namespace BSPvpEndModel;
	BS_TRUE("égalité", ResultFor(EBSPvpWinner::Nul, EBSPvpTeam::Rouge) == EBSPvpEndResult::Draw);
	BS_TRUE("perdu côté bleu", ResultFor(EBSPvpWinner::Rouge, EBSPvpTeam::Bleu) == EBSPvpEndResult::Lost);
	FString A;
	FString B;
	FanalTexts(0.62f, 0.62f, A, B);
	BS_TRUE("vraie égalité : entiers", A == TEXT("62") && B == TEXT("62"));
	FanalTexts(0.621f, 0.618f, A, B);
	BS_TRUE("départagés à la décimale", A == TEXT("62,1") && B == TEXT("61,8"));
	FanalTexts(0.001f, 0.f, A, B);
	BS_TRUE("jamais zéro s'il reste des PV", A == TEXT("1") && B == TEXT("0"));
	TArray<FBSPvpEndPlayer> P = BSPvpScreensUtil::Players();
	MarkBest(P);
	BS_TRUE("dégâts : le plus haut", P[0].bBest[0] && !P[1].bBest[0]);
	BS_TRUE("K.O. subis : le plus bas", P[2].bBest[2] && !P[0].bBest[2]);
	BSPvpMatchUtil::FWorld W(BSPvpMatchUtil::Setup(30.f));
	W.Run(1.f);
	W.Match.Abandon(EBSPvpTeam::Bleu);
	const FBSPvpEndData D = Gather(W.Match, BSPvpScreensUtil::Players(), 1);
	BS_TRUE("abandon adverse : gagné, sans rejouer", D.Result == EBSPvpEndResult::Won && D.Teams[0].bWon && !D.CanReplay());
	BS_EQ("deux joueurs par équipe", D.Teams[1].Players.Num(), 2);
	BS_EQ("monstres tués gardés", D.Teams[0].Players[0].Values[4], 143);
	BS_PASS;
}

BS_TEST(FBSPvpEndScreenTest, "BestSlayer.PvP.FinEcran")
{
	using namespace BSPvpScreensUtil;
	const FBSPvpEndConfig Cfg = FBSPvpEndConfig::Load(BSPvpTestData::TunedHud());
	FBSPvpEndScreen S(Cfg, BSPvpRec::Texts(), Data(EBSPvpEndResult::Won, TEXT("fanal")));
	S.Update(1.f);
	BSPvpRec::FCanvas Early;
	S.Draw(Early);
	BS_EQ("la chute du Fanal se voit d'abord", Early.Calls, 0);
	BS_TRUE("pas de son avant", S.TakeSound().IsEmpty());
	const float FallS = BSPvpTestData::Match().FanalLook.CollapseS;
	const float Open = BSPvpEndModel::OpenDelay(TEXT("fanal"), Cfg.DelayS, FallS);
	BS_TRUE("Fanal abattu : sa chute entière, ralenti compris", BSPvpEndModel::SlowS * BSPvpEndModel::SlowK + (Open - BSPvpEndModel::SlowS) > FallS + 0.2f && Open < 4.f);
	BS_NEAR("au temps ou sur abandon : rien ne tombe", BSPvpEndModel::OpenDelay(TEXT("timeout"), Cfg.DelayS, FallS), Cfg.DelayS, 0.001f);
	S.Update(Cfg.DelayS - 1.f + 0.7f);
	BS_TRUE("son du résultat, une fois", S.TakeSound() == TEXT("victory") && S.TakeSound().IsEmpty());
	S.Confirm();
	BS_TRUE("verrouillé : rien ne part", S.GetAnswer() == EBSPvpEndAnswer::None);
	S.AnyPress();
	S.Update(0.2f);
	BS_FALSE("un appui prolonge le verrou", S.IsUnlocked());
	S.Update(0.3f);
	BS_TRUE("puis se lève", S.IsUnlocked());
	BS_TRUE("sans scène : le voile, tout tient", Check(S, "fin_voile"));
	S.SetStaged(true);
	S.SetNames(Names(EBSPvpEndResult::Won));
	BS_TRUE("victoire : tout tient", Check(S, "fin_victoire"));
	{
		// Scène nue d'abord ; un appui fait venir le tableau, sans rien choisir
		FBSPvpEndScreen N(Cfg, BSPvpRec::Texts(), Data(EBSPvpEndResult::Won, TEXT("fanal")));
		N.OpenNow();
		N.SetStaged(true);
		N.HoldTable(2.2f);
		N.HoldTitle(0.6f);
		N.SetNames(Names(EBSPvpEndResult::Won, 0.f));
		N.Update(0.5f);
		BSPvpRec::FCanvas Quiet;
		N.Draw(Quiet);
		BS_EQ("la scène d'abord sans un mot", Quiet.Calls, 0);
		N.Update(0.7f);
		BSPvpRec::FCanvas Bare;
		N.Draw(Bare);
		BS_TRUE("le résultat seul sur la scène", N.TableK() <= 0.f && !N.IsUnlocked());
		BS_TRUE("scène nue : tout tient", Check(N, "fin_nue"));
		N.Confirm();
		N.AnyPress();
		N.Update(0.2f);
		BS_TRUE("un appui amène le tableau", N.TableK() > 0.f && N.GetAnswer() == EBSPvpEndAnswer::None);
		BS_FALSE("bilan pas encore là : boutons sourds", N.IsUnlocked());
		N.Hover(2);
		N.Update(0.7f);
		BS_TRUE("puis les boutons répondent", N.IsUnlocked() && N.TableK() >= 1.f);
		N.Confirm();
		BS_TRUE("le survol pendant la scène n'a rien choisi", N.GetAnswer() == EBSPvpEndAnswer::Replay);
		// Sans appui : pile à l'entrée du tableau, Espace ne relance pas la partie
		FBSPvpEndScreen Q2(Cfg, BSPvpRec::Texts(), Data(EBSPvpEndResult::Won, TEXT("fanal")));
		Q2.OpenNow();
		Q2.SetStaged(true);
		Q2.HoldTable(2.2f);
		Q2.Update(2.25f);
		Q2.Confirm();
		BS_TRUE("2,25 s : rien ne part", Q2.TableK() > 0.f && Q2.GetAnswer() == EBSPvpEndAnswer::None);
	}
	S.Move(1);
	S.Confirm();
	S.Cancel();
	BS_TRUE("une seule réponse", S.GetAnswer() == EBSPvpEndAnswer::Lobby);
	FBSPvpEndScreen L(Cfg, BSPvpRec::Texts(), Data(EBSPvpEndResult::Lost, TEXT("fanal")));
	L.Update(6.f);
	L.SetStaged(true);
	L.SetNames(Names(EBSPvpEndResult::Lost));
	BS_TRUE("défaite : tout tient", Check(L, "fin_defaite"));
	FBSPvpEndScreen E(Cfg, BSPvpRec::Texts(), Data(EBSPvpEndResult::Draw, TEXT("timeout")));
	E.Update(6.f);
	E.SetStaged(true);
	E.SetNames(Names(EBSPvpEndResult::Draw));
	BS_TRUE("égalité : tout tient", Check(E, "fin_egalite"));
	FBSPvpEndData Late = Data(EBSPvpEndResult::Lost, TEXT("timeout"));
	Late.Teams[0].Fanal = 0.18f;
	BSPvpEndModel::FanalTexts(Late.Teams[0].Fanal, Late.Teams[1].Fanal, Late.Teams[0].FanalText, Late.Teams[1].FanalText);
	FBSPvpEndScreen T(Cfg, BSPvpRec::Texts(), Late);
	T.Update(6.f);
	T.SetStaged(true);
	T.SetNames(Names(EBSPvpEndResult::Lost));
	BS_TRUE("défaite au temps : tout tient", Check(T, "fin_temps"));
	FBSPvpEndScreen Q(Cfg, BSPvpRec::Texts(), Data(EBSPvpEndResult::Won, TEXT("abandoned")));
	Q.Update(6.f);
	BSPvpRec::FCanvas C;
	Q.Draw(C);
	BS_FALSE("abandon : « Rejouer » absent", C.HasText(TEXT("Rejouer")));
	const FBSMenuRect R = Q.ButtonRect(C, 1);
	BS_EQ("souris sur « accueil »", Q.ButtonAt(C, FBSMenuPoint{R.X + 5.f, R.Y + 5.f}), 1);
	Q.Choose(1);
	BS_TRUE("accueil", Q.GetAnswer() == EBSPvpEndAnswer::Menu);
	BS_PASS;
}

#ifdef BS_CLOUD_TESTS
/** Geste des vainqueurs : le clip de chaque héros existe dans son modèle (un nom faux ne se verrait qu'en jeu). */
BS_TEST(FBSPvpEndGestureTest, "BestSlayer.PvP.FinGestes")
{
	for (const BSPvpGestures::FRow& Row : BSPvpGestures::Rows)
	{
		if (!Row.bExported) { std::printf("  geste absent : %s, « %s »\n", Row.Hero, Row.Clip); }
		BS_TRUE("geste présent dans le modèle", Row.bExported);
	}
	BS_PASS;
}
#endif

/** Scène de fin : qui est debout, où, et rien entre la caméra, les héros et le Fanal. */
BS_TEST(FBSPvpEndShowTest, "BestSlayer.PvP.FinDecor")
{
	const FBSPvpEndShowConfig Cfg = FBSPvpEndShowConfig::Load(BSPvpTestData::EndStage());
	const FBSDebordementLayout Yard = FBSDebordementLayout::Build(BSPvpTestData::Arena(), BSPvpTestData::Debordement(), 6);
	const float X = BSPvpTestData::Debordement().FanalX;
	const auto Flat = [](const FVector& P) { return FVector2D(P.Y / 100.0, -P.X / 100.0); }; // Unreal → sol de Godot
	const float PerPx = FMath::Tan(Cfg.TableFovDeg * 0.5f * PI / 180.f) / 540.f;
	for (int32 R = 0; R < 3; ++R)
	{
		const EBSPvpEndResult Result = static_cast<EBSPvpEndResult>(R);
		for (int32 Local = 1; Local <= 4; ++Local)
		{
			const FVector2D Home(Local % 2 == 1 ? -X : X, 0.f);
			FBSPvpEndShow Show(Cfg, Result, Home);
			const FBSPvpLobbyShow::FView Start = Show.View();
			Show.Update(Cfg.PushS);
			Show.SetTable(1.f); // le tableau est là : le cadrage le plus serré
			const FBSPvpLobbyShow::FView V = Show.View();
			BS_TRUE("la caméra avance un peu", (V.Eye - Start.Eye).Size() > 20.0 && (V.Eye - Start.Eye).Size() < 100.0);
			BS_TRUE("elle ne sort d'aucun mur", Yard.Clearance(Flat(V.Eye), false) > 0.4f && Yard.Clearance(Flat(Start.Eye), false) > 0.4f);
			const FVector Right = FVector::CrossProduct(FVector(0.0, 0.0, 1.0), V.Forward).GetSafeNormal();
			const FVector Up = FVector::CrossProduct(V.Forward, Right);
			const auto Screen = [&](const FVector& P)
			{
				const FVector D = P - V.Eye;
				const double Z = FVector::DotProduct(D, V.Forward) * static_cast<double>(PerPx);
				return FVector2D(FVector::DotProduct(D, Right) / Z, 540.0 - FVector::DotProduct(D, Up) / Z);
			};
			const FVector Tower(-Home.Y * 100.0, Home.X * 100.0, 0.0);
			BS_NEAR("Fanal à droite du titre", Screen(Tower).X, static_cast<double>(Cfg.FanalPx * FMath::Tan(Cfg.FovDeg * 0.5f * PI / 180.f) / 540.f / PerPx), 1.0);
			for (const FVector2D& Fire : Yard.PitFires)
			{
				const FVector At(-Fire.Y * 100.0, Fire.X * 100.0, 160.0);
				BS_TRUE("aucun brasero derrière le titre", FVector::DotProduct(At - V.Eye, V.Forward) < 0.0 || FMath::Abs(Screen(At).X) > 800.0);
			}
			const double SpireCm = 1325.0 * static_cast<double>(BSPvpTestData::Match().FanalLook.LookScale.Z);
			BS_TRUE("la tour entière, flèche comprise", Screen(Tower + FVector(0.0, 0.0, SpireCm)).Y > 0.0);
			const double FlameCm = 775.0 * static_cast<double>(BSPvpTestData::Match().FanalLook.LookScale.Z);
			BS_TRUE("sa flamme dans l'image, tableau compris", Screen(Tower + FVector(0.0, 0.0, FlameCm)).Y > 30.0 && Screen(Tower + FVector(0.0, 0.0, FlameCm)).Y < 330.0);
			const TArray<FBSPvpEndActor> Who = Show.Actors(Local);
			BS_EQ("deux gagnants, sinon quatre", Who.Num(), Result == EBSPvpEndResult::Won ? 2 : 4);
			for (const FBSPvpEndActor& A : Who)
			{
				BS_TRUE("à terre : les miens, et seulement en cas de défaite", A.bDown == (A.bMine && Result == EBSPvpEndResult::Lost));
				BS_TRUE("place libre au sol", Yard.Clearance(Flat(A.Feet), false) > 0.5f);
				const FVector2D Head = Screen(A.Feet + FVector(0.0, 0.0, 190.0));
				BS_TRUE("entier au-dessus du tableau", Head.Y > 90.0 && Screen(A.Feet).Y < 597.0);
				const FBSMenuPoint Tag = Show.LabelAt(A);
				BS_TRUE("son nom juste au-dessus de lui", FMath::Abs(Tag.X - Head.X) < (A.bDown ? 200.f : 12.f) && Tag.Y > 40.f && Tag.Y < static_cast<float>(Screen(A.Feet).Y));
				BS_TRUE("dans un écran 4:3", FMath::Abs(Head.X) < 640.0);
				const double Toward = FVector::DotProduct(A.Facing, (V.Eye - A.Feet).GetSafeNormal());
				BS_TRUE("gagnants face à nous, adversaires de dos, camps de profil à égalité", A.bDown || (Result == EBSPvpEndResult::Lost ? Toward < -0.8 : (Result == EBSPvpEndResult::Won ? Toward > 0.8 : FMath::Abs(Toward) < 0.5)));
				for (const FBSPvpEndActor& B : Who)
				{
					BS_TRUE("égalité : les deux camps se font face", Result != EBSPvpEndResult::Draw || A.bMine == B.bMine || FVector::DotProduct(A.Facing, B.Facing) < -0.6);
				}
				BS_TRUE("projecteurs à portée", (A.Key.To - A.Key.From).Size() < A.Key.RangeM * 100.0 && (A.Rim.To - A.Rim.From).Size() < A.Rim.RangeM * 100.0);
				for (int32 Step = 0; Step <= 20; ++Step)
				{
					const FVector P = V.Eye + (A.Feet - V.Eye) * (Step / 20.0);
					BS_TRUE("rien devant lui", Yard.Clearance(Flat(P), false) > 0.2f);
				}
				for (const FBSPvpEndActor& B : Who)
				{
					BS_TRUE("aucun ne cache l'autre", A.Slot == B.Slot || A.bDown != B.bDown || FMath::Abs(Screen(A.Feet).X - Screen(B.Feet).X) > 110.0);
				}
			}
			BS_EQ("geste des vainqueurs, une fois", Show.TakesClip() ? 1 : 0, Result == EBSPvpEndResult::Draw ? 0 : 1);
			BS_FALSE("jamais deux", Show.TakesClip());
		}
	}
	FBSPvpEndShow Calm(Cfg, EBSPvpEndResult::Lost, FVector2D(-X, 0.f));
	Calm.SetMotion(false);
	const FVector Eye = Calm.View().Eye;
	const FVector Ahead = Calm.View().Forward;
	Calm.Update(3.f);
	Calm.SetTable(1.f);
	BS_TRUE("mouvements réduits : pas d'inclinaison", (Calm.View().Forward - Ahead).Size() < 0.001);
	BS_TRUE("mouvements réduits : caméra fixe", (Calm.View().Eye - Eye).Size() < 0.01);

	// Flamme de l'écran de fin : pleine ou soufflée, quels que soient les PV
	FBSFanalAnimator Lit(BSPvpTestData::Match().FanalLook);
	FBSFanalAnimator Out(BSPvpTestData::Match().FanalLook);
	Lit.SetHealthRatio(0.2f);
	Out.SetHealthRatio(0.6f);
	Lit.SetVigil(true);
	Out.SetVigil(false);
	for (int32 I = 0; I < 900; ++I) { Lit.Tick(1.f / 60.f); Out.Tick(1.f / 60.f); }
	BS_TRUE("allumé, haut dans la lanterne", Lit.GetPose().FlameY > 7.f && Lit.GetPose().FlameScale > 0.8f);
	BS_TRUE("soufflé, tour debout", Out.GetPose().FlameScale < 0.01f && Out.GetPose().FlameLight < 0.01f && Out.GetPose().Collapse < 0.01f);
	BS_PASS;
}

BS_TEST(FBSPvpLobbyHoldTest, "BestSlayer.PvP.EmplacementsEnLigne")
{
	using namespace BSPvpLobbyModel;
	const TArray<FString> Ids{TEXT("fantassin"), TEXT("severe"), TEXT("demain_9"), TEXT("breche")};
	TArray<FBSPvpSeat> Seats = Resolve(Ids, 5, Ids);
	for (const TCHAR* Bad : {TEXT(""), TEXT("1;3"), TEXT("1,1,3"), TEXT("1,5"), TEXT("1,2")})
	{
		BS_FALSE("refusé", Hold(Seats, Bad, 3));
	}
	BS_TRUE("rien touché par un refus", Seats[0].bLocal && !Seats[0].bBot && Seats[2].bBot);
	BS_TRUE("deux joueurs, moi en 3", Hold(Seats, TEXT("1,3"), 3));
	BS_TRUE("l'hôte n'est ni un bot ni moi", !Seats[0].bLocal && !Seats[0].bBot);
	BS_TRUE("moi", Seats[2].bLocal && !Seats[2].bBot);
	BS_TRUE("bots", Seats[1].bBot && Seats[3].bBot && !Seats[1].bLocal && !Seats[3].bLocal);
	BS_PASS;
}

BS_TEST(FBSPvpLobbyModelTest, "BestSlayer.PvP.SalonRegles")
{
	using namespace BSPvpLobbyModel;
	// Valeurs relevées sur pvp_lobby_model.gd > _pick (Godot 4.7.2)
	const int64 Seeds[6] = {0, 1, 77, 1234, 1765000000, 2147483647};
	const int32 Want[6][3] = {{2, 0, 2}, {1, 2, 2}, {1, 2, 0}, {2, 2, 3}, {1, 0, 1}, {0, 0, 1}};
	for (int32 I = 0; I < 6; ++I)
	{
		BS_TRUE("même tirage que Godot", Pick(Seeds[I], 2, 3) == Want[I][0] && Pick(Seeds[I], 3, 3) == Want[I][1] && Pick(Seeds[I], 4, 4) == Want[I][2]);
	}
	const TArray<FString> Ids{TEXT("fantassin"), TEXT("severe"), TEXT("demain_9"), TEXT("breche")};
	const TArray<FBSPvpSeat> Seats = Resolve({TEXT("fantassin"), Random(), Random(), Random()}, 1234, Ids);
	BS_TRUE("mêmes héros que Godot", Seats[1].HeroId == TEXT("breche") && Seats[2].HeroId == TEXT("demain_9") && Seats[3].HeroId == TEXT("severe"));
	BS_TRUE("le joueur est en 1", Seats[0].bLocal && !Seats[0].bBot && Seats[1].bBot);
	BS_TRUE("un bot commence par aléatoire", Options(2, Ids, {TEXT("fantassin")})[0] == Random());
	BS_EQ("le joueur : ses héros débloqués", Options(1, Ids, {TEXT("fantassin")}).Num(), 1);
	BS_TRUE("boucle en arrière", Cycle(Random(), 2, -1, Ids, Ids) == TEXT("breche"));
	BS_PASS;
}

BS_TEST(FBSPvpLobbyScreenTest, "BestSlayer.PvP.SalonEcran")
{
	using namespace BSPvpScreensUtil;
	const FBSPvpLobbyConfig Cfg = FBSPvpLobbyConfig::Load(BSPvpTestData::TunedHud());
	FBSPvpLobby L(Cfg, BSPvpRec::Texts(), Heroes(), TEXT("fantassin"), 1234);
	BS_EQ("ouvert sur « Lancer »", L.GetFocus(), static_cast<int32>(FBSPvpLobby::FocusLaunch));
	BS_TRUE("bot caché", L.IsHidden(2) && !L.IsHidden(1));
	BS_TRUE("ouverture : tout tient", Check(L, "salon"));
	L.MoveFocus(-1);
	L.Side(1);
	BS_TRUE("héros du bot 4 choisi", L.GetChoices()[3] == TEXT("fantassin"));
	BS_TRUE("bande des héros : tout tient", Check(L, "salon_choix"));
	{
		// Souris : le visage cliqué est le héros choisi, le chevron gauche revient en arrière
		BSPvpRec::FCanvas Page;
		L.Draw(Page);
		const TArray<FBSPvpLobby::FSpot> Spots = L.GetSpots();
		const auto Press = [&](const FBSMenuRect& R) { L.Click(Page, FBSMenuPoint{R.X + R.W * 0.5f, R.Y + R.H * 0.5f}, true); };
		BS_TRUE("un chevron et des visages", Spots.Num() >= 3 && Spots[0].Hero.IsEmpty());
		const FString Before = L.GetChoices()[3];
		Press(Spots.Last().Rect);
		BS_TRUE("le dernier visage", L.GetChoices()[3] == Spots.Last().Hero);
		for (const FBSPvpLobby::FSpot& Spot : Spots)
		{
			if (Spot.Hero == Before) { Press(Spot.Rect); }
		}
		BS_TRUE("retour au premier choix", L.GetChoices()[3] == Before);
		Press(Spots[0].Rect);
		L.Side(1);
		BS_TRUE("le chevron gauche recule", L.GetChoices()[3] == Before);
	}
	L.MoveFocus(-3);
	L.Side(-1);
	BS_TRUE("le joueur ne prend pas un héros verrouillé", L.GetChoices()[0] == TEXT("severe"));
	L.Side(1);
	BS_TRUE("mon choix : tout tient", Check(L, "salon_moi"));
	L.Accept(true);
	L.Accept(false);
	BS_EQ("valider descend sur « Lancer »", L.GetFocus(), static_cast<int32>(FBSPvpLobby::FocusLaunch));
	L.Accept(true);
	L.Update(0.4f);
	L.Accept(false);
	L.Update(1.f);
	BS_NEAR("relâcher annule", L.GetHold(), 0.0, 0.001);
	L.Accept(true);
	L.Update(0.55f);
	BS_TRUE("mèche : tout tient", Check(L, "salon_meche"));
	L.Update(0.3f);
	BS_TRUE("allumée", L.IsIgniting() && !L.IsLaunched());
	L.Cancel();
	BS_FALSE("plus de retour", L.IsClosed());
	L.Update(1.f);
	BS_TRUE("la partie s'ouvre", L.IsLaunched());
	const TArray<FString> Sounds = L.TakeSounds();
	BS_TRUE("mèche puis cor", Sounds.Contains(TEXT("pvp_lobby_fuse")) && Sounds.Last() == TEXT("pvp_lobby_horn"));
	BS_PASS;
}

/** Décor du salon : cadrage de Godot, lumières qui suivent le choix, plongée du lancement, adresse relue. */
BS_TEST(FBSPvpLobbyShowTest, "BestSlayer.PvP.SalonDecor")
{
	const FBSPvpLobbyShowConfig Cfg = FBSPvpLobbyShowConfig::Load(BSPvpTestData::TunedHud());
	FBSPvpLobbyShow Show(Cfg);
	const FBSPvpLobbyShow::FView Home = Show.View();
	BS_NEAR("caméra : avant d'Unreal = -z de Godot", Home.Eye.X, -80.0, 0.01);
	BS_NEAR("caméra : droite d'Unreal = x de Godot", Home.Eye.Y, -2700.0, 0.01);
	BS_NEAR("caméra : hauteur", Home.Eye.Z, 135.0, 0.01);
	BS_TRUE("elle regarde le Fanal adverse", Home.Forward.Y > 0.99);
	for (int32 Slot = 1; Slot <= 4; ++Slot)
	{
		// Dans le cadre : moins que le demi-champ horizontal d'un écran 4:3
		const FVector To = (Show.Feet(Slot) + FVector(0.0, 0.0, 110.0) - Home.Eye).GetSafeNormal();
		BS_TRUE("héros dans le cadre", FVector::DotProduct(To, Home.Forward) > 0.9);
		const FBSPvpLobbySpot Key = Show.FocusSpot(Slot);
		BS_TRUE("projecteur à portée", (Key.To - Key.From).Size() < static_cast<double>(Key.RangeM) * 100.0);
	}
	BS_TRUE("les miens se tournent vers la caméra", FVector::DotProduct(Show.Facing(1), (Home.Eye - Show.Feet(1)).GetSafeNormal()) > 0.5);
	BS_TRUE("les adversaires regardent le centre", Show.Facing(2).Y < -0.9);
	for (int32 I = 0; I < 120; ++I) { Show.Update(1.f / 60.f, 0.f, 3); }
	BS_NEAR("emplacement choisi en pleine lumière", Show.FocusEnergy(3), Cfg.FocusLight, 0.01f);
	BS_NEAR("les autres baissent", Show.FocusEnergy(1), Cfg.FocusLight * Cfg.UnfocusK, 0.01f);
	Show.NoteSwap(3);
	BS_NEAR("nouveau héros un peu plus petit", Show.Scale(3), 0.9f, 0.001f);
	float Peak = 0.f;
	for (int32 I = 0; I < 60; ++I) { Show.Update(1.f / 60.f, 0.f, 3); Peak = FMath::Max(Peak, Show.FocusEnergy(3)); }
	BS_TRUE("rehaut borné", Peak <= Cfg.FocusLight + Cfg.SwapFlash + 0.01f);
	BS_NEAR("il retombe", Show.FocusEnergy(3), Cfg.FocusLight, 0.01f);
	BS_NEAR("taille rendue", Show.Scale(3), 1.f, 0.001f);
	Show.Update(1.f / 60.f, 1.f, 3);
	const FBSPvpLobbyShow::FView Before = Show.View();
	Show.Ignite();
	BS_TRUE("aucun saut au lancement", (Show.View().Eye - Before.Eye).Size() < 1.0);
	for (int32 I = 0; I < 60; ++I) { Show.Update(1.f / 60.f, 1.f, 3); }
	BS_NEAR("plongée de 14 m", (Show.View().Eye - Home.Eye).Y, 1400.0, 20.0);
	BS_NEAR("champ élargi", Show.View().VerticalFovDeg, Cfg.FovDeg + Cfg.DiveFovDeg, 0.01f);
	FBSPvpLobbyShow Calm(Cfg);
	Calm.SetMotion(false);
	Calm.Ignite();
	Calm.Update(1.f, 1.f, 1);
	BS_TRUE("mouvements réduits : caméra fixe", (Calm.View().Eye - Home.Eye).Size() < 0.01);

	const TArray<FString> Heroes = {TEXT("fantassin"), TEXT("breche"), TEXT("severe"), TEXT("demain_9")};
	const TArray<FString> Choices = {TEXT("severe"), TEXT("random"), TEXT("breche"), TEXT("random")};
	const TArray<FString> Back = BSPvpLobbyModel::Read(BSPvpLobbyModel::Join(Choices), Heroes);
	BS_TRUE("choix relus de l'adresse", Back.Num() == 4 && Back[0] == Choices[0] && Back[1] == Choices[1] && Back[2] == Choices[2] && Back[3] == Choices[3]);
	BS_TRUE("héros inconnu refusé", BSPvpLobbyModel::Read(TEXT("severe,random,truc,random"), Heroes).Num() == 0);
	BS_TRUE("compte faux refusé", BSPvpLobbyModel::Read(TEXT("severe,random"), Heroes).Num() == 0);
	BS_PASS;
}

#endif
