// Tests du tutoriel et du mode Entraînement (Tutorial/) : règles, exercice de la zone rouge, écrans.
// Unreal : UnrealEditor-Cmd.exe "<abs>/BestSlayer.uproject" -ExecCmds="Automation RunTests BestSlayer.Tutorial+BestSlayer.Practice; Quit" -unattended -nullrhi
// Cloud : bash unreal/tools/cloud-tests/run.sh tutoriel
// Aperçus : BS_MENU_DUMP=<dossier> bash unreal/tools/cloud-tests/run.sh tutoriel ; python3 unreal/tools/menu_previews.py <dossier> <sortie>
// Repris de tests/unit/tutorial/tutorial_model_test.gd et tests/integration/menus/tutorial_test.gd.

#include "BSTestMacros.h"

#if defined(BS_CLOUD_TESTS) || WITH_DEV_AUTOMATION_TESTS

#include "BSTutorialRecorder.h"
#include "Enemies/BSBestiaryLines.h"
#include "Tutorial/BSPracticeScreens.h"
#include "Tutorial/BSReboundCoach.h"
#include "Tutorial/BSTutorialKeys.h"
#include "Tutorial/BSTutorialScreens.h"

namespace BSTutorialTestUtil
{
	inline FBSFlatJson Data(const TCHAR* Name)
	{
		FBSFlatJson Out;
#if defined(BS_CLOUD_TESTS)
		const auto It = BSTutorialFixture::Files().find(Name);
		if (It != BSTutorialFixture::Files().end())
		{
			for (const BSTutorialFixture::FEntry& E : It->second)
			{
				if (E.Text != nullptr) { Out.AddText(FString(E.Key), FString(E.Text)); }
				else { Out.AddNumber(FString(E.Key), E.Number); }
			}
		}
#else
		TArray<FString> LoadErrors;
		if (FString(Name) == TEXT("card_art.json"))
		{
			BSFlatJsonLoader::LoadFile(FPaths::Combine(UBSGameDataSubsystem::ResolveDataDirectory(), TEXT(".."), TEXT("ui"), TEXT("cards"), Name), Out, LoadErrors);
		}
		else
		{
			BSFlatJsonLoader::LoadDataFile(Name, Out, LoadErrors);
		}
#endif
		return Out;
	}
	inline const FBSMenuCatalog& Catalog()
	{
		static FBSMenuCatalog Built;
		static int32 Read = 0;
		if (Read != BSLangue::Revision())
		{
			Read = BSLangue::Revision();
			TArray<FString> Errors;
			BSMenuCatalog::Build(LoadFiles(), FBSMenuAvailability(), Built, Errors);
		}
		return Built;
	}
	inline const FBSTutorialConfig& Shipped()
	{
		static FBSTutorialConfig Config;
		if (Config.Goals.Num() == 0)
		{
			TArray<FString> Errors;
			BSTutorial::Parse(Data(TEXT("tutorial.json")), Config, Errors);
		}
		return Config;
	}
	/** Petite liste écrite ici : deux étapes et un combo. */
	inline FBSTutorialConfig Small()
	{
		FBSTutorialConfig C;
		const auto Add = [&C](const TCHAR* Id, const TCHAR* Event, float Amount)
		{
			FBSTutorialGoal G;
			G.Id = Id;
			G.Event = Event;
			G.Amount = Amount;
			C.Goals.Add(G);
		};
		Add(TEXT("move"), TEXT("move"), 4.f);
		Add(TEXT("jump"), TEXT("jumped"), 1.f);
		Add(TEXT("combo"), TEXT("combo_finisher"), 1.f);
		return C;
	}
	inline FBSTrainingHero Fighter(const TCHAR* Id)
	{
		FBSTrainingHero H;
		H.Id = Id;
		if (const FBSMenuHero* Found = Catalog().Hero(H.Id))
		{
			H.Name = Found->Name;
			H.Color = Found->Color;
		}
		H.Health = 92.f;
		H.MaxHealth = 120.f;
		H.Level = 4;
		H.Dash = 0.f;
		H.Skill = 0.4f;
		H.Ultimate = 1.f;
		return H;
	}
	inline FBSTrainingAim Aim()
	{
		FBSTrainingAim A;
		A.Read(LoadFiles().Hud);
		return A;
	}
	inline FString OverlayFlaws(const IBSTrainingOverlay& O, const FString& Name, float Width = 1920.f)
	{
		FRecorder R(Width);
		O.Paint(R);
		R.Save(Name);
		const FString Flaw = Flaws(R);
#if defined(BS_CLOUD_TESTS)
		if (!Flaw.IsEmpty()) { std::printf("  %s : %s\n", *Name, *Flaw); }
#endif
		return Flaw;
	}
	inline void Wait(FBSMenuScreen& S, float Seconds)
	{
		for (float T = 0.f; T < Seconds; T += 1.f / 60.f) { S.Tick(1.f / 60.f); }
	}
	inline FString ArgOf(const FBSMenuScreen& S, const TCHAR* Id)
	{
		for (const FBSMenuEvent& E : S.Events)
		{
			if (E.Id == FString(Id)) { return E.Arg; }
		}
		return FString();
	}
	inline FBSMenuHubLabel Label(const FString& Text, float X, float Y, bool bInside, float Distance, const FBSMenuColor& Tint, const FString& Sub = TEXT(""))
	{
		FBSMenuHubLabel L;
		L.Text = Text;
		L.Sub = Sub;
		L.Anchor = {X, Y};
		L.bInFront = true;
		L.bInside = bInside;
		L.Distance = Distance;
		L.Tint = Tint;
		return L;
	}
	inline TArray<FBSMenuHubLabel> World()
	{
		return {Label(Catalog().T(TEXT("tuto.station.wardrobe")), 300.f, 470.f, false, 11.f, FBSMenuColor{0.4f, 0.8f, 1.f, 1.f}),
			Label(Catalog().T(TEXT("tuto.station.rift")), 640.f, 420.f, false, 7.f, FBSMenuColor::Hex(0xA45CFF)),
			Label(Catalog().T(TEXT("tuto.station.cards")), 1330.f, 430.f, true, 1.8f, BSMenuTint::Gold),
			Label(BS_SAMPLE("Mannequin", "Dummy"), 960.f, 350.f, false, 5.f, BSMenuTint::Steel, BS_SAMPLE("42  ·  Finisher  ·  118 dégâts/s", "42  ·  Finisher  ·  118 damage/s"))};
	}
}

BS_TEST(FBSTutorialDataTest, "BestSlayer.Tutorial.Donnees")
{
	using namespace BSTutorialTestUtil;
	FBSTutorialConfig C;
	TArray<FString> Errors;
	BS_TRUE("tutorial.json lu", BSTutorial::Parse(Data(TEXT("tutorial.json")), C, Errors));
	BS_EQ("aucune erreur", Errors.Num(), 0);
	BS_EQ("dix actions", C.Goals.Num(), 10);
	BS_EQ("quatre mannequins", C.Dummies.Num(), 4);
	BS_EQ("forge en quatre lignes", C.ForgeLines.Num(), 4);
	BS_EQ("Faille en trois lignes", C.RiftLines.Num(), 3);
	BS_NEAR("autel à droite", C.Cards.X, 6.0, 1e-4);
	BS_NEAR("Faille à gauche", C.Rift.X, -6.0, 1e-4);
	BS_NEAR("rayon de la zone", C.ZoneRadius, 2.5, 1e-4);
	BS_NEAR("annonce", C.ZoneWindup, 1.2, 1e-4);
	for (const FBSTutorialGoal& G : C.Goals)
	{
		BS_TRUE("chaque action montre une touche", BSTutorial::KeyNames(G.Actions, false).Num() > 0 && BSTutorial::KeyNames(G.Actions, true).Num() > 0);
		BS_TRUE("chaque action a un texte", Catalog().Texts.Has(G.Label));
	}
	FBSFlatJson Bad;
	Bad.AddText(TEXT("checklist.0.id"), TEXT("x"));
	Bad.AddText(TEXT("checklist.0.event"), TEXT("pas_un_evenement"));
	Errors.Reset();
	BS_FALSE("événement inconnu écarté", BSTutorial::Parse(Bad, C, Errors));
	BS_TRUE("et signalé", Errors.Num() > 0);
	BS_PASS;
}

BS_TEST(FBSTutorialChecklistTest, "BestSlayer.Tutorial.Liste")
{
	using namespace BSTutorialTestUtil;
	FBSTutorialModel M;
	M.Reset(Small());
	BS_FALSE("la marche s'accumule", M.Record(TEXT("move"), 1.5f));
	BS_FALSE("sous le seuil", M.Record(TEXT("move"), 2.f));
	BS_TRUE("un saut avant la fin de la marche", M.Record(TEXT("jumped")));
	BS_FALSE("une action ne se valide qu'une fois", M.Record(TEXT("jumped")));
	BS_TRUE("la consigne reste la première pas faite", M.IsCurrent(TEXT("move")));
	BS_TRUE("dernière réussie : le saut", M.GetLastDone() == FString(TEXT("jump")));
	BS_TRUE("seuil atteint", M.Record(TEXT("move"), 0.6f));
	BS_TRUE("puis le combo", M.IsCurrent(TEXT("combo")));
	BS_FALSE("pas fini", M.IsComplete());
	M.Record(TEXT("combo_finisher"));
	BS_TRUE("fini", M.IsComplete() && M.Current() == nullptr);
	M.Reset(Small());
	BS_EQ("changer de héros recommence", M.NumDone(), 0);
	FBSTutorialModel Empty;
	BS_FALSE("une liste vide n'est pas réussie", Empty.IsComplete());
	// Héros sans compétence ni ultime : ces étapes ne le bloquent pas
	FBSTutorialKit Kit;
	Kit.bSkill = false;
	Kit.bUltimate = false;
	M.Reset(Shipped(), Kit);
	BS_EQ("deux étapes de moins", M.Num(), 8);
	BS_TRUE("sans la compétence", M.Goal(TEXT("skill")) == nullptr);
	BS_PASS;
}

BS_TEST(FBSTutorialDrillTest, "BestSlayer.Tutorial.ZoneRouge")
{
	using EStep = FBSTutorialDrill::EStep;
	FBSTutorialDrill D;
	D.Configure(1.f, 2.f);
	BS_TRUE("calme", D.Step(1.9f, true) == EStep::None);
	BS_TRUE("annonce", D.Step(0.2f, true) == EStep::Announce && D.IsWinding());
	BS_TRUE("la zone se remplit", D.Step(0.5f, true) == EStep::None);
	BS_NEAR("à moitié", D.Ratio(), 0.5, 1e-4);
	BS_TRUE("impact", D.Step(0.6f, true) == EStep::Strike);
	BS_FALSE("retour au calme", D.IsWinding());
	D.Step(2.1f, true);
	BS_TRUE("un panneau s'ouvre : zone annulée", D.Step(5.f, false) == EStep::None && !D.IsWinding());
	BS_TRUE("le calme repart de zéro", D.Step(1.5f, true) == EStep::None);
	const FVector2D Center(0.0, 0.0);
	BS_FALSE("dedans", BSTutorial::Dodged(Center, FVector2D(2.0, 0.0), 2.5f));
	BS_TRUE("dehors", BSTutorial::Dodged(Center, FVector2D(0.0, 2.6), 2.5f));
	BS_PASS;
}

BS_TEST(FBSTutorialKeysTest, "BestSlayer.Tutorial.Touches")
{
	using namespace BSTutorialTestUtil;
	const TArray<FString> Walk = {TEXT("move_forward"), TEXT("move_left"), TEXT("move_back"), TEXT("move_right")};
	const TArray<FString> Board = BSTutorial::KeyNames(Walk, false);
	BS_EQ("quatre touches au clavier", Board.Num(), 4);
	BS_TRUE("ZQSD", Board[0] == FString(TEXT("Z")) && Board[1] == FString(TEXT("Q")));
	BSTutorial::SetKeySource([](const FString& Action, bool bPad)
	{
		return bPad ? FString(TEXT("LB")) : (Action == FString(TEXT("attack")) ? FString(TEXT("Clic gauche")) : (Action == FString(TEXT("jump")) ? FString() : FString(TEXT("Retour arrière"))));
	});
	BS_TRUE("la touche du joueur", BSTutorial::KeyName(TEXT("interact"), false) == FString(TEXT("Retour arrière")) && BSTutorial::KeyName(TEXT("dash"), true) == FString(TEXT("LB")));
	BS_TRUE("souris en court", BSTutorial::KeyName(TEXT("attack"), false) == FString(TEXT("Clic G")));
	BS_TRUE("sans réponse : touche de départ", BSTutorial::KeyName(TEXT("jump"), false) == FString(TEXT("Espace")));
	for (const float W : {1920.f, 1440.f})
	{
		// Longs noms de touches : rien ne déborde
		FBSTutorialModel M;
		M.Reset(Shipped());
		FBSTutorialOverlay O(Catalog(), Shipped(), M);
		O.Aim = Aim();
		O.Hero = Fighter(TEXT("severe"));
		O.Labels = World();
		O.Tick(1.f);
		BS_TRUE("HUD lisible", OverlayFlaws(O, W < 1500.f ? TEXT("hub_tuto_touches_4_3") : TEXT("hub_tuto_touches"), W).IsEmpty());
		FBSPracticeOverlay Fight(Catalog());
		Fight.Aim = Aim();
		Fight.Hero = Fighter(TEXT("severe"));
		Fight.Tick(0.1f);
		BS_TRUE("combat lisible", OverlayFlaws(Fight, W < 1500.f ? TEXT("hub_entrainement_touches_4_3") : TEXT("hub_entrainement_touches"), W).IsEmpty());
		FBSTutorialInfo Forge(Catalog(), FBSTutorialInfo::ETopic::Forge, Shipped().ForgeLines, TEXT("severe"));
		Forge.Resize(W);
		Wait(Forge, 1.f);
		BS_TRUE("forge lisible", PaintFlaws(Forge, W < 1500.f ? TEXT("hub_tuto_forge_touches_4_3") : TEXT("hub_tuto_forge_touches"), W).IsEmpty());
	}
	BSTutorial::SetKeySource(nullptr);
	FBSBindings B = BSSettingsModel::DefaultBindings();
	const FBSKeyLayout Layout;
	// La touche affichée suit le clavier du joueur, jamais la langue du jeu
	FString Shown[2];
	const FBSKeyLayout Boards[] = {FBSKeyLayout(), FBSKeyLayout::Azerty()};
	for (int32 I = 0; I < 2; ++I)
	{
		for (const TCHAR* Id : {TEXT("move_forward"), TEXT("move_left"), TEXT("move_back"), TEXT("move_right"), TEXT("lock_target"), TEXT("ultimate")})
		{
			Shown[I] = Shown[I] + BSTutorialKeys::Label(B, Boards[I], Id, false);
		}
	}
	BS_TRUE("QWERTY", Shown[0] == FString(TEXT("WASDQE")));
	BS_TRUE("AZERTY", Shown[1] == FString(TEXT("ZQSDAE")));
	const auto Label = [&B, &Layout](const TCHAR* Action, bool bPad) { return BSTutorialKeys::Label(B, Layout, FString(Action), bPad); };
	BS_TRUE("marche au stick gauche", Label(TEXT("move_left"), true) == FString(TEXT("Stick G")));
	BSSettingsModel::Assign(B, "look_left", "F");
	BS_TRUE("F donnée à la caméra : l'interaction prend une voisine", Label(TEXT("interact"), false) == FString(TEXT("H")));
	B.Keys["interact"].Of(EBSBindSlot::Keyboard).clear();
	BS_TRUE("vidée par le joueur : l'interaction n'a plus de touche", BSTutorialKeys::Keyless(B, TEXT("interact"), false));
	BS_TRUE("mais garde F pour le tutoriel", Label(TEXT("interact"), false) == FString(TEXT("F")));
	BSSettingsModel::Assign(B, "look_right", "LeftShift");
	BS_TRUE("dash sans touche : à régler", Label(TEXT("dash"), false) == FString(TEXT("à régler")));
	B.Keys["dash"].Of(EBSBindSlot::Gamepad).clear();
	BS_TRUE("RB cédé : B marche encore, et s'écrit", Label(TEXT("dash"), true) == FString(TEXT("B")) && !BSTutorialKeys::Keyless(B, TEXT("dash"), true));
	BSSettingsModel::Assign(B, "move_left", "Gamepad_DPad_Left");
	BS_TRUE("marche à la croix", Label(TEXT("move_left"), true) == FString(TEXT("Croix ←")));
	BSSettingsModel::Assign(B, "move_forward", "Gamepad_RightStick_Up");
	BS_TRUE("marche au stick droit", Label(TEXT("move_forward"), true) == FString(TEXT("Stick D")));
	BS_EQ("un seul stick à la manette", BSTutorial::KeyNames(Walk, true).Num(), 1);
	BS_TRUE("action inconnue : rien", BSTutorial::KeyName(TEXT("voler"), false).IsEmpty());
	BS_TRUE("3e coup au contact : combo validé, même s'il s'écarte", BSTutorial::ClosesCombo(2, false, 1.0, 40.f) && BSTutorial::ClosesCombo(0, true, 2.5, -10.f));
	BS_FALSE("2e coup : pas encore", BSTutorial::ClosesCombo(1, false, 1.0, 0.f));
	BS_FALSE("3e coup trop loin", BSTutorial::ClosesCombo(2, true, 9.0, 0.f));
	BS_FALSE("3e coup dos au mannequin", BSTutorial::ClosesCombo(2, true, 2.0, 170.f));
	BS_EQ("un coup simple", BSTutorial::EventsOfHit(TEXT("attack_1")).Num(), 1);
	BS_EQ("un finisher vaut aussi le combo", BSTutorial::EventsOfHit(TEXT("finisher")).Num(), 2);
	BS_EQ("le Moulinet aussi", BSTutorial::EventsOfHit(TEXT("moulinet")).Num(), 2);
	BS_PASS;
}

BS_TEST(FBSTutorialCardsTest, "BestSlayer.Tutorial.Cartes")
{
	using namespace BSTutorialTestUtil;
	const FBSFlatJson Loot = Data(TEXT("loot_items.json"));
	const FBSFlatJson Art = Data(TEXT("card_art.json"));
	for (const FString& HeroId : BSMenuCatalog::HeroIds())
	{
		const TArray<FBSMenuPicked> Cards = BSTutorial::SampleCards(Loot, Art, HeroId, Shipped().CardRarities);
		BS_EQ("trois cartes", Cards.Num(), 3);
		BS_TRUE("dans l'ordre des raretés", Cards[0].Rarity == FString(TEXT("commun")) && Cards[1].Rarity == FString(TEXT("rare")) && Cards[2].Rarity == FString(TEXT("epique")));
		FBSTutorialCards S(Catalog(), Shipped().CardLines, Cards);
		S.Resize(1920.f);
		Wait(S, 1.f);
		const FString Name = FString(TEXT("hub_tuto_cartes_")) + HeroId;
		BS_TRUE("écran lisible", PaintFlaws(S, Name).IsEmpty());
		BS_TRUE("le focus est au milieu", S.GetPage().FocusId() == FString(TEXT("card.")) + Cards[1].Id);
		S.Input(EBSMenuInput::Right);
		S.Input(EBSMenuInput::Accept);
		BS_TRUE("carte prise", ArgOf(S, TEXT("card")) == Cards[2].Id);
		BS_FALSE("elle reste un instant", S.HasEvent(TEXT("close")));
		S.Input(EBSMenuInput::Accept);
		Wait(S, 1.f);
		BS_TRUE("puis le panneau se ferme", S.HasEvent(TEXT("close")));
		int32 Taken = 0;
		for (const FBSMenuEvent& E : S.Events) { Taken += E.Id == FString(TEXT("card")) ? 1 : 0; }
		BS_EQ("une seule carte", Taken, 1);
	}
	const TArray<FBSMenuPicked> Three = BSTutorial::SampleCards(Loot, Art, TEXT("severe"), Shipped().CardRarities);
	const FBSMenuTexts& Texts = Catalog().Texts;
	const FString What = TEXT("tuto.cards.what");
	BS_TRUE("réserve allumée : la touche, au clavier et à la manette", BSTutorial::CardPhrase(Texts, What, true, false).Contains(TEXT("[C]")) && BSTutorial::CardPhrase(Texts, What, true, true).Contains(TEXT("[LB]")));
	{
		// Frappe au rebond : soufflée à qui ne la trouve pas, jamais à qui la joue, et chaque annonce a sa phrase
		FBSHeroReflex Reflex;
		FBSReboundCoach Coach;
		int32 Hints = 0;
		const auto Swings = [&](int32 N) { for (int32 I = 0; I < N; ++I) { Reflex.SwingStarted(false); Hints += Coach.Watch(Reflex).IsEmpty() ? 0 : 1; Coach.Watch(Reflex); } };
		Swings(30);
		BS_EQ("règle éteinte : silence", Hints, 0);
		Reflex.Config.ReboundTo = 9;
		Reflex.Config.HeatMax = 3;
		Swings(18);
		BS_EQ("un rappel tous les six coups", Hints, 3);
		FBSHeroReflexEvent Told;
		Told.HeatMax = 3;
		Told.Kind = EBSHeroReflexKind::Rebound;
		Told.Heat = 2;
		Coach.Hear(Told);
		Hints = 0;
		Swings(18);
		BS_EQ("deux clics justes au hasard : le rappel reste", Hints, 3);
		for (const EBSHeroReflexKind Kind : {EBSHeroReflexKind::Rebound, EBSHeroReflexKind::Temper, EBSHeroReflexKind::HeatLost, EBSHeroReflexKind::RushTired})
		{
			Told.Kind = Kind;
			for (const int32 Heat : {1, 3})
			{
				Told.Heat = Heat;
				const FString Line = BSTutorial::ComboText(Texts, Coach.Hear(Told), false);
				BS_TRUE("annonce dite en clair, courte", Line.Len() > 10 && Line.Len() <= 80 && !Line.Contains(TEXT("%")));
			}
		}
		Hints = 0;
		Swings(18);
		BS_EQ("trouvée : plus de rappel", Hints, 0);
		BS_TRUE("le rappel nomme la touche", BSTutorial::ComboText(Texts, TEXT("rebound_hint"), true).Contains(TEXT("[RT]")));
	}
	BSTutorial::SetKeySource([](const FString&, bool) { return FString(TEXT("à régler")); });
	BS_FALSE("sans touche : pas « appuie sur »", BSTutorial::CardPhrase(Texts, What, true, false).Contains(TEXT("[")) || BSTutorial::MissedPhrase(Texts, false).Contains(TEXT("[")));
	BSTutorial::SetKeySource(nullptr);
	BS_TRUE("bandeau avec la touche", BSTutorial::MissedPhrase(Texts, false).Contains(TEXT("[Maj]")));
	BS_TRUE("réserve éteinte : la pause", BSTutorial::CardPhrase(Texts, What, false, false).Contains(TEXT("pause")));
	for (const bool bReserve : {true, false})
	{
		FBSTutorialCards S(Catalog(), Shipped().CardLines, Three, bReserve);
		S.Env.bPad = bReserve;
		S.Resize(1440.f);
		Wait(S, 1.f);
		BS_TRUE("leçon lisible en 4:3", PaintFlaws(S, bReserve ? TEXT("hub_tuto_cartes_reserve_4_3") : TEXT("hub_tuto_cartes_pause_4_3"), 1440.f).IsEmpty());
	}
	BS_TRUE("absente : sautée", BSTutorial::SampleCards(Loot, Art, TEXT("severe"), {TEXT("inexistante"), TEXT("rare")}).Num() == 1);
	BS_PASS;
}

BS_TEST(FBSTutorialOverlayTest, "BestSlayer.Tutorial.Affichage")
{
	using namespace BSTutorialTestUtil;
	struct FSize { float W; const TCHAR* Name; };
	const FSize Sizes[] = {{1920.f, TEXT("")}, {1440.f, TEXT("_4_3")}, {2520.f, TEXT("_21_9")}};
	for (const FSize& Size : Sizes)
	{
		for (const bool bPad : {false, true})
		{
			FBSTutorialModel M;
			M.Reset(Shipped());
			FBSTutorialOverlay O(Catalog(), Shipped(), M);
			O.Aim = Aim();
			O.Hero = Fighter(TEXT("severe"));
			O.Env.bPad = bPad;
			O.Tick(1.f);
			const FString Tail = FString(Size.Name) + FString(bPad ? TEXT("_manette") : TEXT(""));
			M.Record(TEXT("move"), 2.2f);
			O.Labels = World();
			BS_TRUE("premier écran", OverlayFlaws(O, FString(TEXT("hub_tuto_debut")) + Tail, Size.W).IsEmpty());
			// Toutes les étapes, une par une : aucun texte coupé, aucune sortie d'écran
			for (const FBSTutorialGoal& G : Shipped().Goals)
			{
				if (G.Id == FString(TEXT("telegraph"))) { O.NoteCombo(BSTutorial::ComboText(Catalog().Texts, TEXT("charge_ready"), bPad)); BS_TRUE("technique", OverlayFlaws(O, FString(TEXT("hub_tuto_technique")) + Tail, Size.W).IsEmpty()); O.NoteHit(); BS_TRUE("reproche", OverlayFlaws(O, FString(TEXT("hub_tuto_zone")) + Tail, Size.W).IsEmpty()); }
				if (G.Id == FString(TEXT("rift")))
				{
					O.Guide.bOn = true;
					O.Guide.Anchor = {-400.f, 500.f};
					O.Guide.Distance = 12.f;
					BS_TRUE("repère hors champ", OverlayFlaws(O, FString(TEXT("hub_tuto_faille")) + Tail, Size.W).IsEmpty());
				}
				if (M.Record(G.Event, G.Amount)) { O.NoteDone(G.Id); }
				O.Tick(0.15f);
				BS_TRUE("action cochée", O.IsFlashing());
				BS_TRUE("coche lisible", OverlayFlaws(O, FString(TEXT("hub_tuto_coche")) + Tail, Size.W).IsEmpty());
				O.Tick(1.3f);
				BS_TRUE("étape suivante lisible", OverlayFlaws(O, TEXT("hub_tuto_etape"), Size.W).IsEmpty());
			}
			BS_TRUE("tout est fait", M.IsComplete());
			FRecorder R(Size.W);
			O.Paint(R);
			BS_TRUE("bannière de fin", R.HasText(TEXT("Tutoriel terminé !")));
			BS_TRUE("fin lisible", OverlayFlaws(O, FString(TEXT("hub_tuto_fin")) + Tail, Size.W).IsEmpty());
			BS_FALSE("la bannière d'abord", O.IsBannerOver());
			O.Tick(FBSTutorialOverlay::BannerS);
			BS_TRUE("puis l'écran de fin", O.IsBannerOver());
			FBSTutorialEnd End(Catalog(), M, TEXT("severe"), BSMenuTint::Red);
			End.Env.bPad = bPad;
			End.Resize(Size.W);
			Wait(End, 0.2f);
			End.Input(EBSMenuInput::Accept);
			BS_EQ("un clic de combat ne choisit rien", End.Events.Num(), 0);
			Wait(End, 1.5f);
			BS_TRUE("écran de fin lisible", PaintFlaws(End, FString(TEXT("hub_tuto_termine")) + Tail, Size.W).IsEmpty());
			End.Input(EBSMenuInput::Accept);
			BS_TRUE("un saut de trop : on reste", End.HasEvent(TEXT("close")) && !End.HasEvent(TEXT("home")));
			End.Input(EBSMenuInput::Left);
			End.Input(EBSMenuInput::Accept);
			BS_TRUE("un autre héros", End.HasEvent(TEXT("wardrobe")));
			End.Input(EBSMenuInput::Left);
			End.Input(EBSMenuInput::Accept);
			BS_TRUE("ou l'accueil", End.HasEvent(TEXT("home")));
			O.Scale = 1.3f;
			O.Opacity = 0.4f;
			BS_TRUE("HUD agrandi et pâle lisible", OverlayFlaws(O, FString(TEXT("hub_tuto_grand")) + Tail, Size.W).IsEmpty());
		}
	}
	// Un héros sans compétence ni ultime : ni touches ni cases
	FBSTutorialModel M;
	FBSTutorialOverlay O(Catalog(), Shipped(), M);
	O.Hero = Fighter(TEXT("fantassin"));
	O.Hero.Skill = -1.f;
	O.Hero.Ultimate = -1.f;
	FRecorder R;
	O.Paint(R);
	BS_FALSE("pas de touche d'ultime", R.HasText(Catalog().T(TEXT("tuto.key.ult"))));
	BS_PASS;
}

BS_TEST(FBSTrainingSameHudTest, "BestSlayer.Tutorial.MemeHudQuEnPartie")
{
	using namespace BSTutorialTestUtil;
	FBSFlatJson Lines;
	Lines.AddText(TEXT("sound_captions.lines.0.cue"), TEXT("enemy.windup"));
	Lines.AddText(TEXT("sound_captions.lines.0.text"), TEXT("Un ennemi arme son coup"));
	for (const float Zoom : {0.8f, 1.f, 1.3f})
	{
		for (const float W : {1920.f, 1440.f, 2520.f})
		{
			// Arrange : la lame est celle de la partie, le bandeau des touches s'arrête avant elle
			FBSTutorialModel M;
			M.Reset(Shipped());
			FBSTutorialOverlay O(Catalog(), Shipped(), M);
			O.Hero = Fighter(TEXT("severe"));
			O.Scale = Zoom;
			O.Tick(0.1f);
			FRecorder R(W);
			// Act
			O.Paint(R);
			// Assert
			const FString Life = FString::FromInt(FMath::RoundToInt(O.Hero.Health));
			BS_TRUE("vie écrite sur la lame", R.HasText(Life));
			BS_TRUE("place à gauche du héros", BSTrainingDraw::HeroRoom(W, Zoom).X > 420.f);
			// Un son écrit ne se montre qu'avec l'option
			O.Captions.Load(Lines);
			O.Captions.Hear(TEXT("enemy.windup"), FVector(0.0, 500.0, 0.0), true);
			O.Tick(0.1f);
			FRecorder Quiet(W);
			O.Paint(Quiet);
			BS_FALSE("option coupée", Quiet.HasText(TEXT("Un ennemi arme son coup, à droite")));
			O.bCaptions = true;
			FRecorder Told(W);
			O.Paint(Told);
			BS_TRUE("son écrit", Told.HasText(TEXT("Un ennemi arme son coup, à droite")));
			BS_TRUE("tout tient", OverlayFlaws(O, FString(TEXT("hub_tuto_sons")), W).IsEmpty());
		}
	}
	// Une étape qui demande l'esquive nomme sa plaque
	FBSTutorialModel M;
	M.Reset(Shipped());
	FBSTutorialOverlay O(Catalog(), Shipped(), M);
	O.Hero = Fighter(TEXT("severe"));
	bool bAsked = false;
	for (const FBSTutorialGoal& G : Shipped().Goals)
	{
		if (G.Actions.Contains(FString(TEXT("dash"))))
		{
			FRecorder R;
			O.Tick(0.1f);
			O.Paint(R);
			bAsked = R.HasText(Catalog().T(TEXT("tuto.key.dash")));
			break;
		}
		M.Record(G.Event, G.Amount);
		O.Tick(3.f);
	}
	BS_TRUE("la plaque attendue porte son nom", bAsked);
	BS_PASS;
}

BS_TEST(FBSTutorialPanelsTest, "BestSlayer.Tutorial.Panneaux")
{
	using namespace BSTutorialTestUtil;
	for (const float W : {1920.f, 1440.f})
	{
		const FString Tail(W < 1500.f ? TEXT("_4_3") : TEXT(""));
		FBSTutorialInfo Forge(Catalog(), FBSTutorialInfo::ETopic::Forge, Shipped().ForgeLines, TEXT("severe"));
		Forge.Resize(W);
		Wait(Forge, 1.f);
		BS_TRUE("forge lisible", PaintFlaws(Forge, FString(TEXT("hub_tuto_forge")) + Tail, W).IsEmpty());
		Forge.Input(EBSMenuInput::Accept);
		BS_TRUE("un bouton suffit à fermer", Forge.HasEvent(TEXT("close")));
		FBSTutorialInfo Rift(Catalog(), FBSTutorialInfo::ETopic::Rift, Shipped().RiftLines, TEXT("severe"));
		Rift.Resize(W);
		Wait(Rift, 1.f);
		BS_TRUE("Faille lisible", PaintFlaws(Rift, FString(TEXT("hub_tuto_panneau_faille")) + Tail, W).IsEmpty());
		FBSTutorialWardrobe Wardrobe(Catalog(), TEXT("severe"));
		Wardrobe.Resize(W);
		Wait(Wardrobe, 1.f);
		BS_TRUE("vestiaire lisible", PaintFlaws(Wardrobe, FString(TEXT("hub_tuto_vestiaire")) + Tail, W).IsEmpty());
		BS_TRUE("le focus part du héros actuel", Wardrobe.GetPage().FocusId() == FString(TEXT("hero.severe")));
		Wardrobe.Input(EBSMenuInput::Right);
		Wardrobe.Input(EBSMenuInput::Accept);
		const FString Chosen = ArgOf(Wardrobe, TEXT("hero"));
		BS_TRUE("un autre héros est demandé", !Chosen.IsEmpty() && Chosen != FString(TEXT("severe")));
		FBSTutorialWardrobe Same(Catalog(), TEXT("breche"));
		Same.Resize(W);
		Wait(Same, 0.3f);
		Same.Input(EBSMenuInput::Accept);
		BS_TRUE("le même héros : on ferme sans relancer", Same.HasEvent(TEXT("close")) && !Same.HasEvent(TEXT("hero")));
	}
	BS_PASS;
}

BS_TEST(FBSPracticeRulesTest, "BestSlayer.Practice.Regles")
{
	BS_EQ("quatre boss", BSPractice::BossOrder().Num(), 4);
	BS_TRUE("quatre ennemis au plus", BSPractice::FoeAllowed(3) && !BSPractice::FoeAllowed(4));
	BS_EQ("trois ennemis à règle", BSPractice::FoeOrder().Num(), 3);
	for (const FString& Foe : BSPractice::FoeOrder())
	{
		FString Title, Rule;
		BS_TRUE("chacun a sa phrase, courte", BSBestiaryLines::Line(Foe, Title, Rule) && Rule.Len() > 20 && Rule.Len() <= 80 && BSPractice::FoeLabel(Foe) == Title);
	}
	BS_EQ("×1 puis ×3", BSPractice::DamageStep(1, 1), 3);
	BS_EQ("×10 puis ×1", BSPractice::DamageStep(10, 1), 1);
	BS_EQ("en arrière", BSPractice::DamageStep(1, -1), 10);
	BS_EQ("palier inconnu", BSPractice::DamageStep(7, 1), 1);
	FBSPracticeCheats C;
	BS_EQ("rien sans triche", BSPractice::Modifiers(C).Num(), 0);
	C.DamageMult = 3;
	C.bFastCooldowns = true;
	const TArray<FBSPracticeMod> Mods = BSPractice::Modifiers(C);
	BS_EQ("deux dégâts, trois recharges", Mods.Num(), 5);
	BS_NEAR("×3", Mods[0].Value, 3.0, 1e-6);
	BS_NEAR("×0,3", Mods[4].Value, 0.3, 1e-6);
	BS_EQ("XP jusqu'au niveau", BSPractice::XpToNextLevel(30, 100), 70);
	BS_EQ("au moins 1", BSPractice::XpToNextLevel(100, 100), 1);
	const FVector2D Wall(26.0, 0.0);
	for (const FVector2D& Wanted : {FVector2D(27.0, 0.0), FVector2D(26.0, 0.0), FVector2D(24.0, 1.0), FVector2D(40.0, 0.0)})
	{
		const FVector2D At = BSPractice::AddPoint(Wanted, Wall, 5.f, 28.f);
		BS_TRUE("renfort jamais sur le héros, même contre un mur", (At - Wall).Size() > 4.98 && FMath::Abs(At.X) <= 28.0 && FMath::Abs(At.Y) <= 28.0);
	}
	const FVector2D Corner(28.0, 28.0);
	BS_TRUE("ni dans un coin", (BSPractice::AddPoint(Corner, Corner, 5.f, 28.f) - Corner).Size() > 4.98);
	BS_TRUE("place libre gardée", (BSPractice::AddPoint(FVector2D(3.0, 4.0), Wall, 5.f, 28.f) - FVector2D(3.0, 4.0)).Size() < 0.01);
	BS_TRUE("absent d'une version publiée", BSPractice::Available(false) && !BSPractice::Available(true));
	FBSPracticeMeter Meter;
	Meter.Reset(0);
	int64 Total = 0;
	for (int32 I = 0; I < 600; ++I)
	{
		Total += I % 60 == 30 ? 200 : 0;
		Meter.Tick(1.f / 60.f, Total);
	}
	BS_NEAR("200 dégâts par seconde", Meter.GetDps(), 200.0, 1.0);
	for (int32 I = 0; I < 400; ++I) { Meter.Tick(1.f / 60.f, Total); }
	BS_EQ("retombe à zéro", Meter.GetDps(), 0);
	BS_PASS;
}

// T11 : le boss s'entraîne sur le sol de sa carte, pas sur 30 m partout
BS_TEST(FBSPracticeEdgeTest, "BestSlayer.Practice.BordDesBoss")
{
	using namespace BSTutorialTestUtil;
	const FBSFlatJson Maps = Data(TEXT("arena_maps.json"));
	const FBSFlatJson Waves = Data(TEXT("arena_waves.json"));
	const float Base = Waves.NumberOr(TEXT("arena_half_size"), 0.f);
	BS_NEAR("Fonderie", BSPractice::BossEdge(Maps, Waves, TEXT("fonderie"), 22.5f), 24.f, 1e-3f);
	BS_NEAR("Radôme", BSPractice::BossEdge(Maps, Waves, TEXT("radome"), 28.5f), 20.f, 1e-3f);
	BS_NEAR("Cour, de nuit", BSPractice::BossEdge(Maps, Waves, TEXT("cour"), Base), 30.f, 1e-3f);
	BS_NEAR("Cour, de jour", BSPractice::BossEdge(Maps, Waves, TEXT("cour_jour"), Base), 30.f, 1e-3f);
	BS_NEAR("carte inconnue : sol jouable et 3 m", BSPractice::BossEdge(FBSFlatJson(), FBSFlatJson(), TEXT("ailleurs"), 10.f), 13.f, 1e-3f);
	{
		float Half = 27.f, Edge = 30.f;
		BSPractice::KeepOnGround(24.f, Half, Edge);
		BS_NEAR("observatoire : rien hors du sol", Half, 24.f, 1e-3f);
		BS_NEAR("observatoire : boss sur le sol", Edge, 24.f, 1e-3f);
		Half = 27.f; Edge = 30.f;
		BSPractice::KeepOnGround(0.f, Half, Edge);
		BS_NEAR("Cour : bord des boss gardé", Edge, 30.f, 1e-3f);
	}
	BS_NEAR("posé dans la Fonderie, loin du muret", BSPractice::SpawnEdge(24.f, 22.5f), 18.5f, 1e-3f);
	BS_NEAR("posé dans le Radôme, sous le bord des boss", BSPractice::SpawnEdge(20.f, 28.5f), 16.f, 1e-3f);
	BS_PASS;
}

// T13 : même coup, même nom qu'au hub (training_dummy.gd > _move_name)
BS_TEST(FBSTutorialMovesTest, "BestSlayer.Tutorial.NomDesEnchainements")
{
	using namespace BSTutorialTestUtil;
	const auto Said = [](FBSTutorialMoves& M, const TCHAR* Tag, bool bReturnCut, int32 Dummy, float Now)
	{
		return BSMenuHub::MoveName(Catalog().Texts, M.Read(Tag, bReturnCut, Dummy, Now));
	};
	FBSTutorialMoves M;
	BS_TRUE("percée seule", Said(M, TEXT("dash_attack"), false, 0, 1.f) == FString(TEXT("Percée")));
	BS_TRUE("coup après la percée", Said(M, TEXT("combo"), false, 0, 1.5f) == FString(TEXT("Reprise de percée")));
	BS_TRUE("deuxième mannequin du même coup", Said(M, TEXT("combo"), false, 1, 1.52f) == FString(TEXT("Reprise de percée")));
	BS_TRUE("coup suivant", Said(M, TEXT("finisher"), false, 0, 2.f) == FString(TEXT("Finisher")));
	BS_TRUE("plongée", Said(M, TEXT("plunge"), false, 0, 5.f) == FString(TEXT("Plongée")));
	BS_TRUE("finisher après la plongée", Said(M, TEXT("finisher"), false, 0, 5.6f) == FString(TEXT("Finisher de plongée")));
	Said(M, TEXT("plunge"), false, 0, 8.f);
	BS_TRUE("trop tard", Said(M, TEXT("finisher"), false, 0, 9.5f) == FString(TEXT("Finisher")));
	BS_TRUE("lame rappelée, percée", Said(M, TEXT("dash_attack"), true, 0, 12.f) == FString(TEXT("Percée de rappel")));
	BS_TRUE("lame rappelée, l'emporte sur la reprise", Said(M, TEXT("combo"), true, 0, 12.4f) == FString(TEXT("Tranche de rappel")));
	BS_PASS;
}

BS_TEST(FBSPracticeScreensTest, "BestSlayer.Practice.Ecrans")
{
	using namespace BSTutorialTestUtil;
	const TArray<FBSPracticeBoss> Bosses = {{TEXT("contremaitre"), BS_TR("Le Contremaître")}, {TEXT("mere_crachat"), BS_TR("La Mère-Crachat")},
		{TEXT("grand_recycleur"), BS_TR("Le Grand Recycleur")}, {TEXT("astrarique"), BS_TR("L'Astrarique")}};
	for (const float W : {1920.f, 1440.f})
	{
		for (const bool bPad : {false, true})
		{
			const FString Tail = FString(W < 1500.f ? TEXT("_4_3") : TEXT("")) + FString(bPad ? TEXT("_manette") : TEXT(""));
			FBSPracticePanel P(Catalog(), Bosses, FBSPracticeCheats());
			P.Env.bPad = bPad;
			P.Resize(W);
			P.Dps = 1284;
			P.Level = 4;
			Wait(P, 0.5f);
			P.Input(EBSMenuInput::Accept);
			BS_TRUE("premier boss invoqué", ArgOf(P, TEXT("summon")) == FString(TEXT("contremaitre")));
			BS_TRUE("bouton du Bourdon", P.GetPage().Find(TEXT("foe.bourdon")) != nullptr);
			P.SetNotice(Catalog().Texts.Format(TEXT("practice.sheet.summoned"), {BS_TR("Le Contremaître")}));
			Wait(P, 0.5f);
			FBSPracticeOverlay O(Catalog());
			O.Aim = Aim();
			O.Env.bPad = bPad;
			O.Hero = Fighter(TEXT("severe"));
			O.Dps = 1284;
			O.Boss = BS_TR("Le Contremaître");
			O.BossRatio = 0.62f;
			O.Tick(0.1f);
			BS_TRUE("combat lisible", OverlayFlaws(O, FString(TEXT("hub_entrainement")) + Tail, W).IsEmpty());
			O.bPanel = true;
			O.bShield = true;
			FRecorder R(W);
			O.Paint(R);
			P.Paint(R);
			R.Save(FString(TEXT("hub_entrainement_panneau")) + Tail);
			const FString Flaw = Flaws(R);
#if defined(BS_CLOUD_TESTS)
			if (!Flaw.IsEmpty()) { std::printf("  panneau : %s\n", *Flaw); }
#endif
			BS_TRUE("panneau lisible", Flaw.IsEmpty());
		}
	}
	// Dangers : entrée d'un boss, puis coup de droite, vie basse et menaces hors de l'image
	for (const float W : {1920.f, 1440.f, 2520.f})
	{
		const FString Tail = FString(W < 1500.f ? TEXT("_4_3") : (W > 2000.f ? TEXT("_21_9") : TEXT("")));
		FBSPracticeOverlay O(Catalog());
		O.Aim = Aim();
		O.Hero = Fighter(TEXT("severe"));
		O.Boss = BS_TR("Le Contremaître");
		O.BossRatio = 1.f;
		O.Danger.bIntro = true;
		O.Danger.NoteReveal(BS_TR("Le Contremaître"), BS_SAMPLE("Maître des fourneaux", "Master of the Furnaces"), FBSMenuColor::Hex(0xFF7A1F));
		for (int32 I = 0; I < 8; ++I) { O.Tick(0.1f); }
		BS_TRUE("entrée du boss lisible", OverlayFlaws(O, FString(TEXT("hub_entrainement_entree")) + Tail, W).IsEmpty());
		O.Danger.bIntro = false;
		for (int32 I = 0; I < 40; ++I) { O.Tick(0.1f); }
		O.Hero.Health = O.Hero.MaxHealth * 0.2f;
		O.Danger.NoteHurt(90.f);
		const auto Threat = [&O](FBSTrainingThreat::EKind Kind, float X, float Y, float Far)
		{
			FBSTrainingThreat T;
			T.Kind = Kind;
			T.Way = FBSMenuPoint{X, Y};
			T.DistM = Far;
			O.Danger.Threats.Add(T);
		};
		Threat(FBSTrainingThreat::EKind::Boss, 1.f, 0.f, 6.f);
		Threat(FBSTrainingThreat::EKind::Windup, -0.98f, 0.2f, 4.f);
		Threat(FBSTrainingThreat::EKind::Shot, 0.f, 1.f, 9.f);
		Threat(FBSTrainingThreat::EKind::Foe, -0.7f, 0.7f, 15.f);
		O.Tick(0.05f);
		BS_TRUE("dangers lisibles", OverlayFlaws(O, FString(TEXT("hub_entrainement_danger")) + Tail, W).IsEmpty());
		for (const float Zoom : {0.8f, 1.3f})
		{
			O.Scale = Zoom;
			BS_TRUE("HUD réduit ou agrandi lisible", OverlayFlaws(O, FString(Zoom > 1.f ? TEXT("hub_entrainement_grand") : TEXT("hub_entrainement_petit")) + Tail, W).IsEmpty());
		}
		O.Danger.Clear();
		BS_TRUE("terrain vidé", O.Danger.Threats.Num() == 0 && !O.Danger.bIntro);
	}
	BS_TRUE("technique nommée", BSTutorial::ComboText(Catalog().Texts, TEXT("dash_followup"), false).Len() > 8);
	BS_TRUE("technique tue", BSTutorial::ComboText(Catalog().Texts, TEXT("sealed_crown"), false).IsEmpty());
	FBSPracticePanel P(Catalog(), Bosses, FBSPracticeCheats());
	P.Resize(1920.f);
	Wait(P, 0.3f);
	for (int32 I = 0; I < 5; ++I) { P.Input(EBSMenuInput::Down); }
	BS_TRUE("descend jusqu'à Invincible", P.GetPage().FocusId() == FString(TEXT("invincible")));
	P.Input(EBSMenuInput::Accept);
	BS_TRUE("invincible", P.GetCheats().bInvincible && P.HasEvent(TEXT("cheats")));
	P.Input(EBSMenuInput::Down);
	P.Input(EBSMenuInput::Down);
	P.Input(EBSMenuInput::Right);
	BS_EQ("dégâts ×3", P.GetCheats().DamageMult, 3);
	P.Input(EBSMenuInput::Left);
	BS_EQ("retour à ×1", P.GetCheats().DamageMult, 1);
	P.Input(EBSMenuInput::Back);
	BS_TRUE("fermé", P.HasEvent(TEXT("close")));
	BS_PASS;
}

#endif
