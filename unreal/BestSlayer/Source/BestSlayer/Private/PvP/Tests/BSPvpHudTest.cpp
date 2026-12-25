// HUD du Débordement : messages, consignes, jauges, menu d'envois, places à l'écran (vraies données, vrais textes).
// Aperçus : BS_PVP_DUMP=<dossier> bash unreal/tools/cloud-tests/run.sh pvp ; python3 unreal/tools/pvp_previews.py <dossier> <sortie>

#include "../../Tests/BSTestMacros.h"

#if defined(BS_CLOUD_TESTS)

#include "BSPvpMatchUtil.h"
#include "BSPvpRecorder.h"
#include "PvP/BSPvpHud.h"
#include "PvP/BSPvpVitals.h"

namespace BSPvpHudUtil
{
	inline FBSPvpHudFrame Frame()
	{
		FBSPvpHudFrame F;
		F.BossName = BS_TR("Le Contremaître"); // déjà dans la langue du joueur (BSPvpScreens)
		F.AffixLabels = {{TEXT("rapide"), BS_SAMPLE("Rapide", "Swift")}, {TEXT("blinde"), BS_SAMPLE("Blindé", "Armored")}, {TEXT("incendiaire"), BS_SAMPLE("Incendiaire", "Incendiary")}, {TEXT("instable"), BS_SAMPLE("Instable", "Unstable")}};
		F.Players.Add({1, TEXT("Fantassin"), false, {}});
		F.Players.Add({2, TEXT("Sévère"), true, {1240.f, 470.f}});
		F.Players.Add({3, TEXT("Demain-9"), true, {620.f, 520.f}});
		F.Players.Add({4, TEXT("Brèche"), true, {1500.f, 500.f}});
		return F;
	}

	/** Partie 2 contre 2 avec son HUD, avancés ensemble. */
	struct FStage
	{
		BSPvpMatchUtil::FWorld World;
		FBSPvpHudFrame F = Frame();
		FBSPvpHud Hud;
		TArray<FString> Sounds;
		TArray<FString> Seen;

		explicit FStage(float Offset = 0.f)
			: World(BSPvpMatchUtil::Setup(Offset)), Hud(FBSPvpHudConfig::Load(BSPvpTestData::TunedHud()), BSPvpRec::Texts(), BSPvpDraw::Hex(World.Match.GetSetup().Match.AllyColor, FBSMenuColor{}),
				BSPvpDraw::Hex(World.Match.GetSetup().Match.EnemyColor, FBSMenuColor{}), TArray<FString>())
		{
			World.Heroes.Add(BSPvpMatchUtil::Hero(3, FVector2D(-22.0, 4.0)));
			World.Heroes.Add(BSPvpMatchUtil::Hero(4, FVector2D(22.0, 4.0), true));
			World.Match.SetHeroes(World.Heroes);
		}
		void Run(float Seconds, bool bClear = true)
		{
			const int32 N = FMath::RoundToInt(Seconds * 60.f);
			for (int32 I = 0; I < N; ++I)
			{
				World.Match.SetHeroes(World.Heroes);
				if (!World.Match.IsFinished()) { World.Match.Step(BSPvpMatchUtil::Dt, World.Ground, TArray<FVector2D>()); }
				if (bClear && I % 30 == 0) { World.Clear(EBSPvpTeam::Rouge, 1); World.Clear(EBSPvpTeam::Bleu, 2); }
				Hud.Update(BSPvpMatchUtil::Dt, World.Match, World.Match.TakeEvents(), F);
				for (const FString& S : Hud.TakeSounds()) { Sounds.Add(S); }
				for (const FString& S : Hud.TakeSeenGuides()) { Seen.Add(S); }
			}
		}
		bool Says(const FString& Zone, const FString& Part) const
		{
			for (const FBSPvpFeed::FEntry& E : Hud.Feed.Lines(Zone)) { if (E.Title.Contains(Part)) { return true; } }
			return false;
		}
	};

	/** Dessine à trois largeurs d'écran ; rend le premier défaut (texte hors cadre, clé brute, textes superposés). */
	inline FString Defect(const FBSPvpHud& Hud, const char* Name)
	{
		for (const float W : {1920.f, 1440.f, 2520.f})
		{
			BSPvpRec::FCanvas C(W);
			BSPvpHudView::Draw(C, Hud);
			BSPvpHudView::DrawVerdict(C, Hud);
			if (W == 1920.f) { C.Save(Name); }
			if (W == 1440.f) { C.Save((std::string(Name) + "_4_3").c_str()); }
			if (C.bBadNumber) { return TEXT("sommet hors limites"); }
			if (!C.Outside().IsEmpty()) { return FString(TEXT("hors cadre : ")) + C.Outside(); }
			if (!C.RawKey().IsEmpty()) { return FString(TEXT("clé sans texte : ")) + C.RawKey(); }
			if (C.Missing.Num() > 0) { return FString(TEXT("caractère absent de la police : ")) + C.Missing[0]; }
			const FString Over = C.Overlap();
			if (!Over.IsEmpty()) { return FString(TEXT("superposés : ")) + Over + FString(" @") + FString::FromInt(static_cast<int32>(W)); }
			if (C.Calls > 260) { return FString(TEXT("trop d'appels : ")) + FString::FromInt(C.Calls); }
		}
		return FString();
	}
	inline bool Check(const FBSPvpHud& Hud, const char* Name)
	{
		const FString Bad = Defect(Hud, Name);
		if (!Bad.IsEmpty()) { std::printf("        %s : %s\n", Name, *Bad); }
		return Bad.IsEmpty();
	}
}

BS_TEST(FBSPvpHudFeedTest, "BestSlayer.PvP.HudMessages")
{
	const FBSPvpHudConfig Cfg = FBSPvpHudConfig::Load(BSPvpTestData::TunedHud());
	BS_EQ("cinq zones", Cfg.Zones.Num(), 5);
	BS_TRUE("genres lus", Cfg.Kinds.Num() >= 14);
	BS_TRUE("consignes lues", Cfg.Hints.Num() >= 5);
	FBSPvpFeed F;
	F.Configure(Cfg);
	BS_FALSE("genre inconnu refusé", F.Push(TEXT("rien"), TEXT("x")));
	F.Push(TEXT("breach_warn"), TEXT("bientôt"));
	F.Push(TEXT("boss"), TEXT("boss"));
	BS_TRUE("le plus prioritaire prend la place", F.Lines(TEXT("breach"))[0].Kind == TEXT("boss"));
	BS_EQ("une seule ligne", F.Lines(TEXT("breach")).Num(), 1);
	F.Push(TEXT("breach_open"), TEXT("ouvertes"));
	BS_EQ("la suivante attend", F.WaitingCount(TEXT("breach")), 1);
	F.Tick(4.1f);
	BS_TRUE("puis passe", F.Lines(TEXT("breach"))[0].Kind == TEXT("breach_open"));
	F.Hold(TEXT("miniboss_in"), TEXT("dans 3 s"), EBSPvpTone::Enemy);
	F.Hold(TEXT("miniboss_in"), TEXT("dans 2 s"), EBSPvpTone::Enemy);
	BS_TRUE("décompte mis à jour en place", F.Lines(TEXT("breach"))[0].Title == TEXT("dans 2 s"));
	F.RemoveKind(TEXT("miniboss_in"));
	BS_EQ("retiré", F.Lines(TEXT("breach")).Num(), 0);
	F.Push(TEXT("refusal"), TEXT("a"));
	BS_FALSE("pas de file pour les refus", F.Push(TEXT("refusal"), TEXT("b")));
	BS_NEAR("entrée en fondu", F.AlphaOf(F.Lines(TEXT("refusal"))[0]), 0.0, 0.001);
	F.Tick(0.5f);
	BS_NEAR("plein", F.AlphaOf(F.Lines(TEXT("refusal"))[0]), 1.0, 0.001);
	BS_PASS;
}

BS_TEST(FBSPvpHudVerdictTest, "BestSlayer.PvP.HudVerdict")
{
	BSPvpHudUtil::FStage S;
	S.Run(1.f);
	S.Hud.Feed.Push(TEXT("decided"), BS_SAMPLE("Issue"), BS_SAMPLE("Raison"), EBSPvpTone::Ally);
	S.Hud.Feed.Tick(0.5f);
	BSPvpRec::FCanvas All;
	BSPvpHudView::Draw(All, S.Hud);
	BS_FALSE("le HUD laisse le message de fin à part", All.HasText(TEXT("Issue")));
	BS_TRUE("et montre le reste", All.Boxes.Num() > 0);
	BSPvpRec::FCanvas Alone;
	BSPvpHudView::DrawVerdict(Alone, S.Hud);
	BS_TRUE("le message de fin tient seul, avec sa raison", Alone.HasText(TEXT("Issue")) && Alone.HasText(TEXT("Raison")));
	BSPvpRec::FCanvas Faded;
	Faded.SetMaster(0.25f);
	BSPvpHudView::Draw(Faded, S.Hud);
	BS_EQ("un HUD qui s'efface dessine les mêmes textes", Faded.Boxes.Num(), All.Boxes.Num());
	for (int32 I = 0; I < Faded.Boxes.Num(); ++I) { BS_NEAR("chacun au quart de son opacité", Faded.Boxes[I].Alpha, All.Boxes[I].Alpha * 0.25f, 0.01); }
	BS_PASS;
}

BS_TEST(FBSPvpHudGuideTest, "BestSlayer.PvP.HudConsignes")
{
	const FBSPvpHudConfig Cfg = FBSPvpHudConfig::Load(BSPvpTestData::TunedHud());
	FBSPvpGuide G;
	G.Configure(Cfg, TArray<FString>());
	FBSPvpGuide::FContext Ctx;
	Ctx.Clock = 60.f;
	Ctx.bAffordable = true;
	Ctx.bBreachOpen = true;
	const FBSPvpHintConfig* First = G.Tick(0.1f, Ctx);
	BS_TRUE("une consigne au départ", First != nullptr);
	BS_TRUE("pas deux d'affilée", G.Tick(1.f, Ctx) == nullptr);
	const FBSPvpHintConfig* Second = G.Tick(Cfg.GuideMinGapS, Ctx);
	BS_TRUE("la suivante après l'écart", Second != nullptr && Second != First);
	TArray<FString> All;
	for (const FBSPvpHintConfig& H : Cfg.Hints) { All.Add(FBSPvpGuide::FlagOf(H.Id)); }
	G.Configure(Cfg, All);
	BS_TRUE("déjà vues : plus rien", G.IsDone() && G.Tick(1.f, Ctx) == nullptr);
	BS_PASS;
}

BS_TEST(FBSPvpHudModelTest, "BestSlayer.PvP.HudCalculs")
{
	using namespace BSPvpHudModel;
	BS_TRUE("horloge", ClockText(125.9f) == TEXT("2:05") && ClockText(-3.f) == TEXT("0:00"));
	BS_NEAR("boss jamais touché : moitié", BossShare(0.f, 0.f), 0.5, 0.0001);
	BS_NEAR("part", BossShare(300.f, 100.f), 0.75, 0.0001);
	BS_EQ("boucle", Cycle(0, -1, 9), 8);
	BS_TRUE("débordement annoncé", OverflowLineDue(true, false, 20.f, 0.f, 12.f));
	BS_FALSE("pas en continu", OverflowLineDue(true, true, 20.f, 0.f, 12.f));
	BS_FALSE("ni trop tôt", OverflowLineDue(true, false, 5.f, 0.f, 12.f));
	const FBSMenuRect R{100.f, 0.f, 200.f, 28.f};
	const TArray<FBSMenuRect> L = PlayersLayout({150.f, 150.f}, R, true, 8.f);
	BS_NEAR("part du bord extérieur", L[0].Right(), 300.0, 0.01);
	BS_TRUE("tient dans la place", L[1].X >= R.X - 0.01f && L[1].Right() <= L[0].X - 7.9f);
	BS_NEAR("repère gardé à l'écran", MarkerLeft(-50.f, 100.f, 1920.f, 12.f), 12.0, 0.01);
	BS_PASS;
}

BS_TEST(FBSPvpHudPlayTest, "BestSlayer.PvP.HudEnPartie")
{
	using namespace BSPvpHudUtil;
	FStage S;
	S.Run(3.f);
	BS_EQ("menu complet", S.Hud.Cells.Num(), 9);
	BS_EQ("un allié, deux adversaires", S.Hud.Roster.Num(), 3);
	BS_TRUE("l'allié d'abord", S.Hud.Roster[0].bAlly && S.Hud.Roster[0].Name == TEXT("Demain-9"));
	S.Hud.OpenMenu(true);
	S.Hud.SendIndex(S.World.Match, 0);
	S.Run(0.4f);
	BS_TRUE("refus expliqué", S.Hud.Feed.Lines(TEXT("refusal")).Num() == 1);
	BS_TRUE("consigne de départ notée au profil", S.Seen.Num() >= 1);
	BS_TRUE("ouverture lisible", Check(S.Hud, "hud_ouverture"));
	S.Hud.OpenMenu(false);
	S.Run(100.f);
	BS_TRUE("un envoi est payable", S.Hud.bAffordable);
	S.Hud.OpenMenu(true);
	const float Before = S.Hud.Rancune;
	S.Hud.SendIndex(S.World.Match, 0);
	S.World.Match.RequestSend(EBSPvpTeam::Bleu, TEXT("pack"), FString(), 2);
	S.Run(0.6f, false);
	BS_TRUE("la Rancune baisse", S.Hud.Rancune < Before);
	BS_TRUE("notre envoi annoncé", S.Hud.Feed.Lines(TEXT("feed")).Num() == 2);
	BS_TRUE("son d'envoi reçu", S.Sounds.Contains(S.Hud.Cfg.SendInSound));
	BS_TRUE("envoi : tout tient", Check(S.Hud, "hud_menu"));
	for (const float W : {1440.f, 1920.f, 2520.f})
	{
		BSPvpRec::FCanvas C(W);
		const FBSMenuRect Line = BSPvpHudView::ZoneRect(C, S.Hud, TEXT("feed"), 0);
		const FBSMenuRect Gauge = BSPvpHudView::GaugeRect(W, S.Hud, 1);
		BS_TRUE("le fil ne couvre pas la jauge adverse", Line.X >= Gauge.Right() || Line.Y >= Gauge.Bottom());
	}
	BS_PASS;
}

BS_TEST(FBSPvpHudSendsTest, "BestSlayer.PvP.EnvoisDeuxTemps")
{
	using namespace BSPvpHudUtil;
	// Arrange : de la Rancune, tout ouvert ; menu ouvert en plein combat
	FStage S(100.f);
	S.F.bPad = true;
	S.F.MenuKey = TEXT("L3");
	S.F.SendKey = TEXT("A");
	S.Run(100.f);
	const TArray<FBSPvpHud::FFamily>& Fam = S.Hud.Families;
	BS_EQ("trois familles", Fam.Num(), 3);
	int32 Placed = 0;
	for (const FBSPvpHud::FFamily& One : Fam)
	{
		BS_TRUE("une direction de la croix par envoi", One.Cells.Num() >= 1 && One.Cells.Num() <= 4 && !One.Name.IsEmpty());
		Placed += One.Cells.Num();
	}
	BS_EQ("aucun envoi perdu", Placed, S.Hud.Cells.Num());
	// Act / Assert : premier temps, rien ne part
	S.Hud.OpenMenu(true);
	const float Purse = S.World.Match.RancuneOf(EBSPvpTeam::Rouge);
	BS_EQ("on choisit d'abord la famille", S.Hud.Family, -1);
	S.Run(0.3f, false);
	BS_TRUE("familles : tout tient", Check(S.Hud, "envois_familles"));
	S.Hud.PressWay(S.World.Match, 0);
	BS_EQ("gauche : les monstres", S.Hud.Family, 0);
	BS_TRUE("rien n'est parti", S.World.Match.RancuneOf(EBSPvpTeam::Rouge) >= Purse);
	S.Run(0.1f, false);
	BS_TRUE("envois : tout tient", Check(S.Hud, "envois_monstres"));
	// Second temps : une direction désigne, la même encore envoie
	S.Hud.PressWay(S.World.Match, 2);
	BS_EQ("droite : le troisième", S.Hud.Cursor, Fam[0].Cells[2]);
	S.Hud.PressWay(S.World.Match, 0);
	BS_EQ("gauche : le premier", S.Hud.Cursor, Fam[0].Cells[0]);
	S.World.Match.TakeEvents();
	const float Before = S.World.Match.RancuneOf(EBSPvpTeam::Rouge);
	S.Hud.PressWay(S.World.Match, 0);
	BS_TRUE("la même direction envoie", S.World.Match.RancuneOf(EBSPvpTeam::Rouge) < Before);
	S.Run(0.2f, false);
	BS_TRUE("recharge commune relevée une fois", S.Hud.TeamWaitS > 0.f);
	BSPvpRec::FCanvas Wait;
	BSPvpHudView::Draw(Wait, S.Hud);
	int32 Said = 0;
	for (const BSPvpRec::FTextBox& B : Wait.Boxes) { Said += B.Text.Contains(BSPvpHudModel::ClockText(static_cast<float>(FMath::CeilToInt(S.Hud.TeamWaitS)))) && B.Text.Contains(S.Hud.Tr(TEXT("pvp.refuse.cooldown"))) ? 1 : 0; }
	BS_EQ("écrite une seule fois", Said, 1);
	BS_TRUE("recharge : tout tient", Check(S.Hud, "envois_recharge"));
	// Retour : envois, puis familles, puis fermeture
	BS_TRUE("recule aux familles", S.Hud.StepBack() && S.Hud.Family == -1);
	BS_FALSE("puis se ferme", S.Hud.StepBack());
	// Deux envois : haut et bas changent l'affixe du Champion, sans rien envoyer
	S.Hud.PressWay(S.World.Match, 2);
	BS_EQ("droite : les champions", S.Hud.Family, 2);
	S.Hud.PressWay(S.World.Match, 0);
	const FString Was = S.Hud.Affix;
	const float Kept = S.World.Match.RancuneOf(EBSPvpTeam::Rouge);
	S.Hud.PressWay(S.World.Match, 3);
	BS_TRUE("bas : un autre affixe", S.Hud.Affix != Was && S.World.Match.RancuneOf(EBSPvpTeam::Rouge) == Kept);
	S.F.bPad = false;
	S.Run(0.1f, false);
	BS_TRUE("champion : tout tient", Check(S.Hud, "envois_champions"));
	// Au clavier : un chiffre pour la famille, un pour l'envoi ; la touche d'envoi fait de même
	S.Run(12.f);
	S.Hud.OpenMenu(false);
	S.Hud.OpenMenu(true);
	S.Hud.PressDigit(S.World.Match, 0);
	BS_EQ("1 : la famille", S.Hud.Family, 0);
	const float Held = S.World.Match.RancuneOf(EBSPvpTeam::Rouge);
	S.Hud.PressDigit(S.World.Match, 0);
	BS_TRUE("double appui sur 1 : l'envoi est désigné, rien ne part", S.World.Match.RancuneOf(EBSPvpTeam::Rouge) >= Held);
	S.Hud.PressDigit(S.World.Match, 0);
	BS_TRUE("1 une troisième fois : il part", S.World.Match.RancuneOf(EBSPvpTeam::Rouge) < Held);
	// Les cases restent à gauche du héros, grandes, aux trois formats
	for (const float W : {1440.f, 1920.f, 2520.f})
	{
		const FBSMenuRect All = BSPvpHudView::MenuBounds(W, S.Hud);
		BS_TRUE("ni sur la lame ni sur les compétences", All.X >= 0.f && All.Right() < FBSPvpVitals::Block(W).X && All.Bottom() <= 1080.f);
		BS_TRUE("cases assez grandes", BSPvpHudView::MenuCell(W, S.Hud, 0).W >= (W < 1500.f ? 145.f : 160.f));
		if (W < 1500.f) { BS_TRUE("4:3 : sous les pieds du héros", All.W <= 621.f && All.Y >= 855.f); } // pieds relevés à 847 dans le rendu 1440 x 1080
	}
	BS_PASS;
}

BS_TEST(FBSPvpHudBreachTest, "BestSlayer.PvP.HudBreche")
{
	using namespace BSPvpHudUtil;
	FStage S(138.f);
	S.Run(3.f);
	BS_TRUE("avertie", S.Hud.bBreachWarn && S.Says(TEXT("breach"), TEXT("10")));
	S.Run(10.f);
	BS_TRUE("ouverte", S.Hud.bBreachOpen && S.Hud.Feed.Lines(TEXT("breach")).Num() == 1);
	BS_TRUE("Brèche : tout tient", Check(S.Hud, "hud_breche"));
	BS_PASS;
}

BS_TEST(FBSPvpHudOverflowTest, "BestSlayer.PvP.HudDebordement")
{
	using namespace BSPvpHudUtil;
	FStage S;
	for (int32 I = 0; I < 1000 && !S.Hud.Sides[0].Notches.bOverflowing; ++I) { S.Run(0.5f, false); }
	BS_TRUE("notre moitié déborde", S.Hud.Sides[0].Notches.bOverflowing);
	S.World.Heroes[2].bAlive = false;
	S.Run(0.6f, false);
	BS_TRUE("alerte écrite", S.Hud.Feed.Lines(TEXT("breach")).Num() == 1);
	BS_TRUE("son de danger", S.Sounds.Contains(S.Hud.Cfg.DangerSound));
	BS_TRUE("débordement : tout tient", Check(S.Hud, "hud_debordement"));
	S.Run(800.f, false);
	BS_TRUE("partie finie", S.World.Match.IsFinished());
	BS_FALSE("menu fermé", S.Hud.IsMenuOpen());
	BS_PASS;
}

BS_TEST(FBSPvpHudBossTest, "BestSlayer.PvP.HudBoss")
{
	using namespace BSPvpHudUtil;
	FStage S(686.f);
	S.Run(6.f);
	BS_TRUE("boss commun présent", S.Hud.bBoss);
	// Renforts du boss : un par moitié, annoncés puis comptés comme les autres
	const auto Count = [&S](EBSPvpTeam Zone) { int32 N = 0; for (const FBSPvpMonster& M : S.World.Match.Monsters()) { N += M.Zone == Zone ? 1 : 0; } return N; };
	S.World.Clear(EBSPvpTeam::Rouge, 1);
	S.World.Clear(EBSPvpTeam::Bleu, 2);
	const int32 Red = Count(EBSPvpTeam::Rouge);
	const int32 Blue = Count(EBSPvpTeam::Bleu);
	S.World.Match.AddBossAdds(TEXT("faucheur"), {FVector2D(0.0, 6.0), FVector2D(0.0, -6.0)});
	int32 Told = 0;
	for (const FBSPvpEvent& E : S.World.Match.TakeEvents()) { Told += E.Type == EBSPvpEventType::MonsterAnnounced ? 1 : 0; }
	BS_EQ("deux renforts annoncés", Told, 2);
	S.Run(1.f, false);
	BS_TRUE("un dans chaque moitié", Count(EBSPvpTeam::Rouge) > Red && Count(EBSPvpTeam::Bleu) > Blue);
	BS_TRUE("annonce courte, règle dans la consigne", BSPvpText::Head(TEXT("Il surgit : à vous")) == TEXT("Il surgit") && BSPvpText::Head(TEXT("Rien")) == TEXT("Rien"));
	S.World.Match.OnBossDamaged(EBSPvpTeam::Rouge, 600.f);
	S.World.Match.OnBossDamaged(EBSPvpTeam::Bleu, 200.f);
	S.Run(0.5f);
	BS_TRUE("notre part du boss", S.Hud.BossShare > 0.6f);
	BS_TRUE("boss : tout tient", Check(S.Hud, "hud_boss"));
	BS_PASS;
}

BS_TEST(FBSPvpHudKoTest, "BestSlayer.PvP.HudMiseATerre")
{
	using namespace BSPvpHudUtil;
	FStage S(150.f);
	S.Run(1.f);
	S.World.Match.OnHeroKilled(2, 1);
	S.Run(0.3f);
	BS_TRUE("le joueur le lit au centre", S.Says(TEXT("breach"), TEXT("Tu mets")));
	BS_TRUE("et l'entend", S.Sounds.Contains(S.Hud.Cfg.KoSound));
	// Son Fanal frappé pendant qu'il est ailleurs : une alerte, pas une par coup
	S.Sounds.Reset();
	FBSPvpEvent Blow;
	Blow.Type = EBSPvpEventType::FanalHit;
	Blow.Team = EBSPvpTeam::Rouge;
	S.Run(2.5f);
	S.Hud.Update(BSPvpMatchUtil::Dt, S.World.Match, {Blow}, S.F);
	S.Hud.Update(BSPvpMatchUtil::Dt, S.World.Match, {Blow}, S.F);
	int32 Rings = 0;
	for (const FString& Name : S.Hud.TakeSounds()) { Rings += Name == S.Hud.Cfg.DangerSound ? 1 : 0; }
	BS_TRUE("alerte du Fanal", S.Says(TEXT("breach"), TEXT("Ton Fanal")) && Rings == 1);
	S.F.bFanalWay = true;
	S.F.FanalRad = 2.3f; // derrière, à droite : la flèche dit où aller
	S.Run(0.5f);
	BS_TRUE("alerte du Fanal : tout tient", Check(S.Hud, "hud_alerte"));
	// Une seule personne sur toutes les annonces : « tu », comme dans le reste du jeu
	for (const TCHAR* Key : {TEXT("overflow"), TEXT("overflow_sub"), TEXT("overflow_sub_one"), TEXT("overflow_line"), TEXT("breach_closed"), TEXT("gift_in"),
		TEXT("send_in"), TEXT("champion_in"), TEXT("cursed"), TEXT("defeat_sub"), TEXT("fanal_hit"), TEXT("ko_mine"), TEXT("ko_me"),
		TEXT("../hud.my_fanal"), TEXT("../lobby.team_mine"), TEXT("../team.mine"), TEXT("../end.reason.fanal_lost"), TEXT("../end.reason.fanal_won"), TEXT("../end.reason.timeout_lost"), TEXT("../end.reason.timeout_won")})
	{
		const FString Name(Key);
		const FString Line = S.Hud.Tr(Name.StartsWith(TEXT("../")) ? FString(TEXT("pvp.")) + Name.Mid(3, Name.Len() - 3) : FString(TEXT("pvp.msg.")) + Name);
		BS_FALSE("texte présent", Line.Contains(TEXT("pvp.")));
		for (const TCHAR* We : {TEXT("Votre"), TEXT("VOTRE"), TEXT("votre"), TEXT("Vos "), TEXT(" vos "), TEXT("Vous"), TEXT("VOUS"), TEXT("vous"), TEXT("notre"), TEXT("Notre"), TEXT("NOTRE"), TEXT("nous"), TEXT("Nous")}) { BS_FALSE("tutoiement", Line.Contains(We)); }
	}
	S.World.Match.OnHeroKilled(3, 4);
	S.World.Match.OnHeroKilled(1, 2);
	S.Run(0.3f);
	BS_TRUE("l'allié tombé, dans le fil", S.Says(TEXT("feed"), TEXT("à terre")));
	BS_TRUE("son propre vainqueur", S.Says(TEXT("feed"), TEXT("te met à terre")));
	BS_TRUE("mise à terre : tout tient", Check(S.Hud, "hud_ko"));
	BS_PASS;
}

BS_TEST(FBSPvpHudEndTest, "BestSlayer.PvP.HudFin")
{
	using namespace BSPvpHudUtil;
	FStage S(20.f);
	S.Run(1.f);
	S.World.Match.Abandon(EBSPvpTeam::Bleu);
	S.Run(0.6f);
	BS_EQ("victoire annoncée", S.Hud.Feed.Lines(TEXT("alert")).Num(), 1);
	BS_TRUE("sans prétendre que leur Fanal est tombé", S.Hud.Feed.Lines(TEXT("alert"))[0].Sub.IsEmpty());
	BS_TRUE("fin : tout tient", Check(S.Hud, "hud_fin"));
	BS_PASS;
}

#endif
