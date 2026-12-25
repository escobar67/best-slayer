// Vie, capacités, barre du boss et vies des monstres du Débordement ; stat de dégâts entre héros.
// Aperçus : BS_PVP_DUMP=<dossier> bash unreal/tools/cloud-tests/run.sh pvp ; python3 unreal/tools/pvp_previews.py <dossier> <sortie>

#include "../../Tests/BSTestMacros.h"

#if defined(BS_CLOUD_TESTS)

#include "BSPvpMatchUtil.h"
#include "BSPvpRecorder.h"
#include "../../Tests/BSCrowdField.h"
#include "Hero/Common/BSHeroStats.h"
#include "PvP/BSPvpCombatRules.h"
#include "PvP/BSPvpDuel.h"
#include "PvP/BSPvpHud.h"
#include "PvP/BSPvpVitals.h"
#include "UI/BSComfort.h"

namespace BSPvpVitalsUtil
{
	inline FBSPvpVitals Make()
	{
		return FBSPvpVitals(FBSPvpVitalsConfig::Load(BSPvpTestData::TunedHud(), FBSHudTuning()), BSPvpRec::Texts(), FBSMenuColor::Hex(0xBCD0E6), FBSMenuColor::Hex(0xE8A25A));
	}
	inline FBSPvpVitalsFrame Frame()
	{
		const auto Icon = [](const char* Id) { return FBSPvpVitalsConfig::IconOf(BSPvpTestData::Hud(), TEXT("fantassin"), Id); };
		FBSPvpVitalsFrame F;
		F.Health = 86.f;
		F.MaxHealth = 120.f;
		F.Level = 7;
		F.XpShare = 0.62f;
		F.Offers = 2;
		F.Abilities[0] = FBSPvpAbility{1.f, Icon("dash"), TEXT("MAJ"), false};
		F.Abilities[1] = FBSPvpAbility{0.4f, Icon("skill"), TEXT("CLIC D"), false};
		F.Abilities[2] = FBSPvpAbility{0.72f, Icon("ult"), TEXT("E"), true};
		const auto Foe = [&F](uint32 Key, float X, float Y, float Life, bool bElite)
		{
			FBSRunHudFoe& M = F.Monsters.AddDefaulted_GetRef();
			M.Key = Key;
			M.X = X;
			M.Y = Y;
			M.Health = Life;
			M.Near = 0.8f;
			M.BodyW = 60.f;
			M.BodyH = 130.f;
			M.bElite = bElite;
		};
		Foe(1, 820.f, 430.f, 0.6f, false);
		Foe(2, 1130.f, 400.f, 0.8f, true);
		Foe(3, 700.f, 380.f, 1.f, false);
		F.Monsters[1].bSent = true;
		F.Monsters[1].Tint = FBSMenuColor::Hex(0xE8A25A);
		return F;
	}
	inline bool Shows(const FBSPvpVitals& V, uint32 Key)
	{
		for (const FBSFoeBars::FBar& B : V.Board.FoeBars().All()) { if (B.Foe.Key == Key) { return B.Fade > 0.f; } }
		return false;
	}
	/** HUD complet (bandeau et combat) à trois largeurs : rien hors cadre, rien de superposé. */
	inline bool Fits(const FBSPvpVitals& V, const FBSPvpHud& Hud, const char* Name, float Shot = 1920.f)
	{
		for (const float W : {1920.f, 1440.f, 2520.f})
		{
			BSPvpRec::FCanvas C(W);
			V.DrawWorld(C);
			BSPvpHudView::Draw(C, Hud);
			V.DrawScreen(C);
			if (W == Shot) { C.Save(Name); }
			const auto Whole = [&](IBSPvpCanvas& Out) { V.DrawWorld(Out); BSPvpHudView::Draw(Out, Hud); V.DrawScreen(Out); };
			const FString Grown = BSPvpRec::GrownFault(W, Whole, Name, Shot);
			if (!Grown.IsEmpty())
			{
				std::printf("        %s @%d, texte réglé : %s\n", Name, static_cast<int>(W), *Grown);
				return false;
			}
			const FString Bad = C.bBadNumber ? FString("sommet") : (!C.Outside().IsEmpty() ? C.Outside() : (!C.RawKey().IsEmpty() ? C.RawKey() : (C.Missing.Num() > 0 ? C.Missing[0] : C.Overlap())));
			if (!Bad.IsEmpty())
			{
				std::printf("        %s @%d : %s\n", Name, static_cast<int>(W), *Bad);
				return false;
			}
		}
		return true;
	}
}

BS_TEST(FBSPvpVitalsPlacesTest, "BestSlayer.PvP.CombatPlaces")
{
	// Arrange / Act / Assert : le bloc du héros est celui du solo, à toute largeur ; la Rancune prolonge la rangée
	const FBSRunHudGaugeLayout Solo;
	const FBSPvpHud Hud(FBSPvpHudConfig::Load(BSPvpTestData::TunedHud()), BSPvpRec::Texts(), FBSMenuColor::Hex(0xBCD0E6), FBSMenuColor::Hex(0xE8A25A), TArray<FString>());
	for (const float W : {1920.f, 1440.f, 2520.f})
	{
		const FBSMenuRect Block = FBSPvpVitals::Block(W);
		BS_NEAR("lame du solo : gauche", Block.X, BSRunHudGauges::Room(W, Solo, 1.f).X, 0.01);
		BS_NEAR("lame du solo : haut", Block.Y, BSRunHudGauges::Room(W, Solo, 1.f).Y, 0.01);
		const FBSMenuRect Ult = FBSPvpVitals::Slot(W, 2);
		const FBSMenuRect Grudge = BSPvpHudView::RancuneRect(W, Hud);
		BS_NEAR("même rangée", Grudge.Y, Ult.Y, 0.01);
		BS_NEAR("même taille", Grudge.W, Ult.W, 0.01);
		BS_TRUE("après l'ultime", Grudge.X > Ult.Right());
	}
	BS_TRUE("icône propre au héros", FBSPvpVitalsConfig::IconOf(BSPvpTestData::Hud(), TEXT("severe"), TEXT("skill")) == TEXT("v3/icon_severe_skill.png"));
	BS_TRUE("dash commun", FBSPvpVitalsConfig::IconOf(BSPvpTestData::Hud(), TEXT("severe"), TEXT("dash")) == TEXT("v3/icon_dash.png"));
	BS_PASS;
}

BS_TEST(FBSPvpVitalsPlayTest, "BestSlayer.PvP.CombatAffichage")
{
	// Arrange
	FBSPvpVitals V = BSPvpVitalsUtil::Make();
	BSPvpMatchUtil::FWorld World(BSPvpMatchUtil::Setup(700.f));
	FBSPvpHud Hud(FBSPvpHudConfig::Load(BSPvpTestData::TunedHud()), BSPvpRec::Texts(), FBSMenuColor::Hex(0xBCD0E6), FBSMenuColor::Hex(0xE8A25A), TArray<FString>());
	FBSPvpHudFrame Seen;
	Seen.BossName = BS_TR("Le Contremaître");
	Seen.Players.Add({1, TEXT("Fantassin"), false, {}});
	Seen.Players.Add({2, TEXT("Sévère"), true, {1240.f, 470.f}});
	World.Match.SetHeroes(World.Heroes);
	FBSPvpVitalsFrame F = BSPvpVitalsUtil::Frame();
	const auto Run = [&](float Seconds)
	{
		for (int32 I = 0; I < FMath::RoundToInt(Seconds * 60.f); ++I)
		{
			World.Match.SetHeroes(World.Heroes);
			World.Match.Step(BSPvpMatchUtil::Dt, World.Ground, TArray<FVector2D>());
			Hud.Update(BSPvpMatchUtil::Dt, World.Match, World.Match.TakeEvents(), Seen);
			F.Abilities[1].Ready = FMath::Min(F.Abilities[1].Ready + BSPvpMatchUtil::Dt / 8.f, 1.f);
			V.Update(BSPvpMatchUtil::Dt, F);
		}
	};
	// Act / Assert : en combat
	Run(1.f);
	BS_NEAR("secondes estimées sur la vitesse", V.Cells[1].LeftS, (1.f - F.Abilities[1].Ready) * 8.f, 0.25);
	BS_TRUE("un monstre intact ne montre pas sa vie", !BSPvpVitalsUtil::Shows(V, 3));
	BS_TRUE("une Élite, toujours", BSPvpVitalsUtil::Shows(V, 2));
	F.Monsters[0].Health = 0.3f;
	F.Health = 34.f;
	F.HurtAgeS = 0.1f;
	F.HurtRad = 0.9f;
	F.bAimed = true;
	Run(0.1f);
	BS_TRUE("frappé : sa vie se montre", BSPvpVitalsUtil::Shows(V, 1));
	BS_TRUE("combat : tout tient", BSPvpVitalsUtil::Fits(V, Hud, "combat"));
	// Forge : sa touche suit les cartes en réserve, ou prend leur place
	BSPvpRec::FCanvas Poor;
	V.DrawScreen(Poor);
	BS_FALSE("rien à payer : pas de forge", Poor.HasText(TEXT("Forge")));
	F.bForge = true;
	Run(0.05f);
	BSPvpRec::FCanvas Rich;
	V.DrawScreen(Rich);
	BS_TRUE("la forge et sa touche", Rich.HasText(TEXT("Forge")) && Rich.HasText(TEXT("F")));
	BS_TRUE("cartes et forge : tout tient", BSPvpVitalsUtil::Fits(V, Hud, "combat_forge"));
	F.Offers = 0;
	Run(0.05f);
	BS_TRUE("forge seule : tout tient", BSPvpVitalsUtil::Fits(V, Hud, "combat_forge_seule"));
	F.Offers = 2;
	F.bForge = false;
	// Dangers hors de l'image : une flèche chacun, sous toutes les largeurs, sans toucher la vie ni les capacités
	const auto Threat = [](FBSMatchThreat::EKind Kind, double X, double Y, float DistM)
	{
		FBSMatchThreat T;
		T.Kind = Kind;
		T.Way = FVector2D(X, Y).GetSafeNormal();
		T.DistM = DistM;
		return T;
	};
	BSPvpRec::FCanvas Calm;
	V.DrawWorld(Calm);
	F.Threats = {Threat(FBSMatchThreat::EKind::Shot, 0.2, 1.0, 9.f), Threat(FBSMatchThreat::EKind::Windup, -1.0, 0.3, 4.f),
		Threat(FBSMatchThreat::EKind::Boss, 1.0, -0.4, 18.f), Threat(FBSMatchThreat::EKind::Foe, 0.8, 0.8, 12.f)};
	Run(0.05f);
	BSPvpRec::FCanvas Warned;
	V.DrawWorld(Warned);
	BS_TRUE("les flèches se dessinent", Warned.Triangles > Calm.Triangles + 20);
	for (const float W : {1920.f, 1440.f, 2520.f})
	{
		for (int32 I = 0; I < 32; ++I)
		{
			const double Turn = 2.0 * PI * I / 32.0;
			const FBSMenuPoint At = FBSPvpVitals::ThreatAt(W, FVector2D(FMath::Cos(Turn), FMath::Sin(Turn)));
			const FBSMenuRect Room{At.X - 30.f, At.Y - 30.f, 60.f, 60.f};
			const auto Hits = [&Room](const FBSMenuRect& R) { return Room.X < R.Right() && R.X < Room.Right() && Room.Y < R.Bottom() && R.Y < Room.Bottom(); };
			BS_FALSE("flèche hors de la vie et des capacités", Hits(FBSPvpVitals::Block(W)));
			BS_TRUE("flèche dans l'image, hors du viseur", Room.X > 0.f && Room.Right() < W && FMath::Square(At.X - W * 0.5f) + FMath::Square(At.Y - 540.f) > 230.f * 230.f);
		}
	}
	BS_TRUE("dangers : tout tient", BSPvpVitalsUtil::Fits(V, Hud, "combat_dangers"));
	F.Threats.Reset();
	// Boss commun : sa barre tient entre les deux jauges
	V.StartBoss({0.66f, 0.33f}, 1.f);
	F.bBoss = true;
	F.BossMaxHealth = 4000.f;
	F.BossHealth = 2300.f;
	F.BossName = BS_TR("Le Contremaître");
	F.HurtAgeS = 100.f;
	F.Abilities[2].Ready = 1.f;
	Hud.bBoss = true;
	Run(2.f);
	Hud.bBoss = true;
	BS_EQ("deux marques de phase", V.Boss.Anchors().Num(), 2);
	BS_TRUE("boss : tout tient", BSPvpVitalsUtil::Fits(V, Hud, "combat_boss"));
	BSPvpRec::FCanvas BossBar;
	V.DrawScreen(BossBar);
	BS_TRUE("le boss est nommé", BossBar.HasText(TEXT("Le Contremaître")));
	BS_TRUE("le déséquilibre est nommé", BossBar.HasText(TEXT("DÉSÉQUILIBRE")) && !BossBar.HasText(TEXT("◆")));
	// Chaque coup lourd le monte, puis l'étourdissement prend sa place
	V.Boss.SetStagger(30.f, 100.f);
	BS_NEAR("il monte", V.Boss.StaggerRatio(), 0.3, 1e-4);
	BS_TRUE("déséquilibre : tout tient", BSPvpVitalsUtil::Fits(V, Hud, "combat_boss_desequilibre"));
	V.Boss.SetStunned();
	BSPvpRec::FCanvas Stunned;
	V.DrawScreen(Stunned);
	BS_TRUE("l'étourdissement est écrit", Stunned.HasText(TEXT("ÉTOURDI")) && !Stunned.HasText(TEXT("DÉSÉQUILIBRE")));
	BS_TRUE("étourdi : tout tient", BSPvpVitalsUtil::Fits(V, Hud, "combat_boss_etourdi"));
	V.Boss.SetStagger(0.f, 100.f);
	// À terre, puis question d'abandon
	F.bDown = true;
	F.BackS = 6.4f;
	Seen.Players[1].bOnScreen = false; // un repère peut passer derrière le K.O. : seul le HUD fixe compte ici
	F.bBoss = false;
	Run(0.5f);
	BS_TRUE("K.O. : tout tient", BSPvpVitalsUtil::Fits(V, Hud, "combat_ko"));
	F.bDown = false;
	F.bQuitAsk = true;
	Run(0.5f);
	BSPvpRec::FCanvas C;
	V.DrawScreen(C);
	C.Save("combat_abandon");
	BS_TRUE("les deux réponses sont écrites", C.HasText(TEXT("Oui, abandonner")) && C.HasText(TEXT("Non, continuer")));
	BS_PASS;
}

BS_TEST(FBSPvpHudSizeTest, "BestSlayer.PvP.TailleOpacite")
{
	// Arrange : une Élite, une offre, une malédiction, le menu d'envois et un son écrit
	const FBSComfort Was = BSComfort::Get();
	for (const float Size : {0.75f, 1.25f, 1.3f})
	{
		FBSComfort Now = Was;
		Now.HudScale = Size;
		BSComfort::Set(Now);
		for (const float W : {1920.f, 1440.f, 2520.f})
		{
			const FBSMenuRect Block = FBSPvpVitals::Block(W);
			BS_NEAR("le bloc du solo, à la même taille", Block.X, BSRunHudGauges::Room(W, FBSRunHudGaugeLayout(), Size).X, 0.01);
			BS_NEAR("les capacités suivent", FBSPvpVitals::Slot(W, 2).W, FBSRunHudGaugeLayout().SlotPx * Size, 0.01);
			BS_TRUE("tout reste dans l'image", FBSPvpVitals::Corner(W).Bottom() <= 1080.f && FBSPvpVitals::Corner(W).Right() < Block.X);
		}
		FBSPvpVitals V = BSPvpVitalsUtil::Make();
		FBSPvpVitalsFrame F = BSPvpVitalsUtil::Frame();
		F.Offers = 2;
		F.Purse = {{TEXT("astral/res_or.png"), 1245}, {TEXT("astral/res_ferrite.png"), 104}};
		for (int32 I = 0; I < 30; ++I) { V.Update(0.05f, F); }
		TArray<FString> Known;
		for (const FBSPvpHintConfig& H : FBSPvpHudConfig::Load(BSPvpTestData::TunedHud()).Hints) { Known.Add(FBSPvpGuide::FlagOf(H.Id)); }
		FBSPvpHud Hud(FBSPvpHudConfig::Load(BSPvpTestData::TunedHud()), BSPvpRec::Texts(), FBSMenuColor::Hex(0xBCD0E6), FBSMenuColor::Hex(0xE8A25A), Known);
		BSPvpMatchUtil::FWorld World(BSPvpMatchUtil::Setup(700.f));
		FBSPvpHudFrame Seen;
		Seen.Players.Add({1, TEXT("Fantassin"), false, {}});
		const auto Play = [&](int32 Frames)
		{
			for (int32 I = 0; I < Frames; ++I)
			{
				World.Match.SetHeroes(World.Heroes);
				World.Match.Step(BSPvpMatchUtil::Dt, World.Ground, TArray<FVector2D>());
				World.Clear(EBSPvpTeam::Rouge, 1);
				Hud.Update(BSPvpMatchUtil::Dt, World.Match, World.Match.TakeEvents(), Seen);
			}
		};
		Play(600);
		Hud.CurseChips.Add({TEXT("weapon_marks"), BS_SAMPLE("Marques usées", "Worn marks")});
		Hud.CurseChips.Add({TEXT("extra_shooter"), BS_SAMPLE("Tireurs en plus", "More shooters")});
		const bool bBig = Size > 1.f;
		// Act / Assert : rien ne se recouvre, ni au repos ni menu ouvert
		BS_TRUE("taille : tout tient", BSPvpVitalsUtil::Fits(V, Hud, bBig ? "pvp_taille_grand" : "pvp_taille_petit"));
		BS_TRUE("taille : tout tient en 4:3", BSPvpVitalsUtil::Fits(V, Hud, bBig ? "pvp_taille_grand_4x3" : "pvp_taille_petit_4x3", 1440.f));
		F.bSendsOpen = true;
		V.Update(0.016f, F);
		Hud.OpenMenu(true);
		Hud.PressDigit(World.Match, 0);
		Play(20);
		Hud.CurseChips.Reset();
		BS_TRUE("menu d'envois : tout tient", BSPvpVitalsUtil::Fits(V, Hud, bBig ? "pvp_taille_envois_grand" : "pvp_taille_envois_petit"));
		for (const float W : {1920.f, 1440.f, 2520.f}) { BS_TRUE("menu à gauche de la lame", BSPvpHudView::MenuBounds(W, Hud).Right() < FBSPvpVitals::Block(W).X); }
	}
	// Opacité : le HUD pâlit, sauf une question ou un menu ouvert
	{
		FBSComfort Now = Was;
		Now.HudOpacity = 0.5f;
		BSComfort::Set(Now);
		FBSPvpVitals V = BSPvpVitalsUtil::Make();
		FBSPvpVitalsFrame F = BSPvpVitalsUtil::Frame();
		F.Offers = 0;
		const auto Brightest = [&]()
		{
			V.Update(0.5f, F);
			BSPvpRec::FCanvas C;
			V.DrawScreen(C);
			float Out = 0.f;
			for (const auto& B : C.Boxes) { Out = FMath::Max(Out, B.Alpha); }
			return Out;
		};
		const float Pale = Brightest();
		BS_TRUE("vie et capacités pâlies", Pale > 0.3f && Pale <= 0.501f);
		F.bQuitAsk = true;
		BS_TRUE("la question d'abandon reste pleine", Brightest() > 0.9f);
	}
	BSComfort::Set(Was);
	BS_PASS;
}

BS_TEST(FBSPvpCrowdTest, "BestSlayer.PvP.FouleLisible")
{
	// Arrange : trente monstres devant le héros, les mêmes qu'en solo, un sur six envoyé par l'adversaire
	for (const float W : {1920.f, 1440.f})
	{
		FBSPvpVitals V = BSPvpVitalsUtil::Make();
		FBSPvpVitalsFrame F = BSPvpVitalsUtil::Frame();
		F.Monsters = BSCrowdField::Foes(W);
		F.Hero = FBSMenuRect{W * 0.5f - 96.f, 540.f, 136.f, 440.f};
		F.Reticle = FBSMenuPoint{W * 0.5f, 540.f};
		F.ScreenW = W;
		for (int32 I = 0; I < F.Monsters.Num(); I += 6)
		{
			F.Monsters[I].bSent = true;
			F.Monsters[I].Tint = V.SentTint(false);
		}
		for (FBSRunHudFoe& One : F.Monsters)
		{
			if (One.bElite) { One.Title = BSLangue::Upper(One.Key % 2 == 0 ? BS_TR("Rapide") + TEXT(" · ") + BS_TR("Blindé") : BS_TR("Parasite")); }
		}
		F.Offers = 2;
		F.Purse = {{TEXT("astral/res_or.png"), 1245}, {TEXT("astral/res_ferrite.png"), 104}};
		V.Update(0.016f, F);
		for (int32 I = 0; I < F.Monsters.Num(); I += 2) { F.Monsters[I].Health *= 0.8f; }
		V.StartBoss({0.66f, 0.33f}, 0.f);
		F.bBoss = true;
		F.BossMaxHealth = 4000.f;
		F.BossHealth = 2300.f;
		F.BossName = BS_TR("Le Contremaître");
		for (int32 I = 0; I < 20; ++I) { V.Update(0.05f, F); }
		V.Boss.SetStagger(45.f, 100.f);
		TArray<FString> Known;
		for (const FBSPvpHintConfig& H : FBSPvpHudConfig::Load(BSPvpTestData::TunedHud()).Hints) { Known.Add(FBSPvpGuide::FlagOf(H.Id)); }
		FBSPvpHud Hud(FBSPvpHudConfig::Load(BSPvpTestData::TunedHud()), BSPvpRec::Texts(), FBSMenuColor::Hex(0xBCD0E6), FBSMenuColor::Hex(0xE8A25A), Known);
		BSPvpMatchUtil::FWorld World(BSPvpMatchUtil::Setup(700.f));
		FBSPvpHudFrame Seen;
		Seen.BossName = F.BossName;
		Seen.Players.Add({1, TEXT("Fantassin"), false, {}});
		Seen.Players.Add({2, TEXT("Sévère"), true, {W * 0.5f + 420.f, 470.f}});
		const auto Play = [&](int32 Frames)
		{
			for (int32 I = 0; I < Frames; ++I)
			{
				World.Match.SetHeroes(World.Heroes);
				World.Match.Step(BSPvpMatchUtil::Dt, World.Ground, TArray<FVector2D>());
				World.Clear(EBSPvpTeam::Rouge, 1);
				Hud.Update(BSPvpMatchUtil::Dt, World.Match, World.Match.TakeEvents(), Seen);
				Hud.bBoss = true;
			}
		};
		Play(600);
		// Act / Assert : les mêmes barres que le solo, triées et séparées
		const int32 Shown = BSCrowdField::Shown(V.Board.FoeBars());
		BS_TRUE("quelques barres utiles", Shown > 0 && Shown <= V.Cfg.Run.Foes.Max + V.Cfg.Run.Foes.Spare);
		BS_EQ("aucune n'en touche une autre", BSCrowdField::Touching(V.Board.FoeBars()), 0);
		BS_TRUE("foule et boss : tout tient", BSPvpVitalsUtil::Fits(V, Hud, W == 1920.f ? "pvp_foule" : "pvp_foule_4x3", W));
		// Les deux temps du menu d'envois en pleine foule : il prend la place du niveau et de la bourse
		F.bSendsOpen = true;
		V.Update(0.016f, F);
		Hud.OpenMenu(true);
		Play(30);
		BS_TRUE("familles en combat : tout tient", BSPvpVitalsUtil::Fits(V, Hud, W == 1920.f ? "pvp_foule_familles" : "pvp_foule_familles_4x3", W));
		Hud.PressDigit(World.Match, 0);
		Play(10);
		BS_TRUE("envois en combat : tout tient", BSPvpVitalsUtil::Fits(V, Hud, W == 1920.f ? "pvp_foule_envois" : "pvp_foule_envois_4x3", W));
		Hud.PressDigit(World.Match, 3);
		Hud.PressDigit(World.Match, 3);
		Play(10);
		BS_TRUE("après l'envoi : tout tient", BSPvpVitalsUtil::Fits(V, Hud, W == 1920.f ? "pvp_foule_recharge" : "pvp_foule_recharge_4x3", W));
	}
	BS_PASS;
}

BS_TEST(FBSPvpCaptionsTest, "BestSlayer.PvP.SonsEcrits")
{
	// Arrange : une ligne connue, un son derrière et à droite
	FBSPvpVitals V = BSPvpVitalsUtil::Make();
	FBSFlatJson Lines;
	Lines.AddText(TEXT("sound_captions.lines.0.cue"), TEXT("enemy.windup"));
	Lines.AddText(TEXT("sound_captions.lines.0.text"), TEXT("Un ennemi arme son coup"));
	V.Captions.Load(Lines);
	V.Captions.Hear(TEXT("enemy.windup"), FVector(0.0, 500.0, 0.0), true);
	FBSPvpVitalsFrame F = BSPvpVitalsUtil::Frame();
	// Act : sans l'option, puis avec
	V.Update(0.2f, F);
	BSPvpRec::FCanvas Off;
	V.DrawScreen(Off);
	F.bCaptions = true;
	V.Update(0.2f, F);
	BSPvpRec::FCanvas On;
	V.DrawScreen(On);
	// Assert
	BS_FALSE("option coupée : rien", Off.HasText(TEXT("Un ennemi arme son coup, à droite")));
	BS_TRUE("option active : le son et son côté", On.HasText(TEXT("Un ennemi arme son coup, à droite")));
	const FBSPvpHud Hud(FBSPvpHudConfig::Load(BSPvpTestData::TunedHud()), BSPvpRec::Texts(), FBSMenuColor::Hex(0xBCD0E6), FBSMenuColor::Hex(0xE8A25A), TArray<FString>());
	BS_TRUE("tout tient, à toute taille de texte", BSPvpVitalsUtil::Fits(V, Hud, "combat_sons"));
	BS_PASS;
}

BS_TEST(FBSPvpKeyNamesTest, "BestSlayer.PvP.TouchesDessinees")
{
	// Arrange / Act / Assert : chaque libellé du mode devient une touche dessinée, « tenu » reste écrit à côté
	bool bHeld = false;
	TArray<FString> Names = BSPvpDraw::KeyNames(TEXT("CLIC D"), bHeld);
	BS_TRUE("clic droit", Names.Num() == 1 && Names[0] == FString(TEXT("Clic droit")) && !bHeld);
	Names = BSPvpDraw::KeyNames(TEXT("B TENU"), bHeld);
	BS_TRUE("touche tenue", Names.Num() == 1 && Names[0] == FString(TEXT("B")) && bHeld);
	Names = BSPvpDraw::KeyNames(TEXT("CROIX ← →"), bHeld);
	BS_TRUE("les deux sens de la croix", Names.Num() == 2 && Names[0] == FString(TEXT("Croix ←")) && Names[1] == FString(TEXT("Croix →")));
	Names = BSPvpDraw::KeyNames(TEXT("A, B"), bHeld);
	BS_TRUE("deux touches", Names.Num() == 2 && Names[1] == FString(TEXT("B")));
	BS_PASS;
}

BS_TEST(FBSPvpNearTest, "BestSlayer.PvP.PresDuViseur")
{
	// Arrange : compétence en recharge, puis revenue
	FBSPvpVitals V = BSPvpVitalsUtil::Make();
	FBSPvpVitalsFrame F = BSPvpVitalsUtil::Frame();
	F.Monsters.Empty();
	const auto Near = [&V]() { BSPvpRec::FCanvas C; V.DrawWorld(C); return C; };
	V.Update(0.016f, F);
	const int32 Before = Near().Images.Num();
	// Act
	F.Abilities[1].Ready = 1.f;
	V.Update(0.016f, F);
	V.Update(0.2f, F);
	// Assert : son icône s'allume près du viseur, puis s'éteint
	BS_TRUE("la compétence revient sous les yeux", Near().Images.Num() == Before + 1 && Near().Images.Contains(F.Abilities[1].Icon));
	for (int32 I = 0; I < 120; ++I) { V.Update(0.016f, F); }
	BS_EQ("puis elle s'efface", Near().Images.Num(), Before);
	BS_PASS;
}

BS_TEST(FBSPvpDuelPowerTest, "BestSlayer.PvP.PuissanceDuel")
{
	// Arrange : +0,20 additif et ×1,5 donnent B = 0,70 (pvp_hero_combat.gd > duel_damage_stat)
	FBSHeroStats S;
	FBSStatDef D;
	D.Name = TEXT("damage_mult");
	D.Base = 1.f;
	S.Define(D);
	D.Name = TEXT("attack_speed_mult");
	S.Define(D);
	const FBSPvpCombatConfig Cfg = BSPvpTestData::Combat();
	BS_NEAR("sans bonus", BSPvpDuel::DamageStat(S, TEXT("combo"), false, Cfg), 1.0, 1e-4);
	S.AddModifier(TEXT("damage_mult"), EBSStatLayer::Add, 0.2f, TEXT("a"));
	S.AddModifier(TEXT("damage_mult"), EBSStatLayer::Mult, 1.5f, TEXT("b"));
	S.AddModifier(TEXT("attack_speed_mult"), EBSStatLayer::Add, 0.4f, TEXT("a"));
	// Act / Assert
	BS_NEAR("somme des bonus", BSPvpDuel::PowerBonus(S), 0.7, 1e-4);
	BS_NEAR("coup hors cadence", BSPvpDuel::DamageStat(S, TEXT("skill"), false, Cfg), BSPvpCombatRules::PowerFactor(0.7f, 0.f, Cfg), 1e-4);
	BS_NEAR("combo : la cadence partage le plafond", BSPvpDuel::DamageStat(S, TEXT("combo"), false, Cfg), BSPvpCombatRules::PowerFactor(0.7f, S.Get(TEXT("attack_speed_mult")) - 1.f, Cfg), 1e-4);
	// 40 d'armure gagnée par Brèche, 0,005 par point : +0,2, comme pvp_hero_combat.gd
	BS_NEAR("Acier résonant compte en duel", BSPvpDuel::DamageStat(S, TEXT("skill"), false, Cfg, false, 0.2f), BSPvpCombatRules::PowerFactor(0.9f, 0.f, Cfg), 1e-4);
	BS_NEAR("ultime réduit", BSPvpDuel::DamageStat(S, TEXT("ult"), true, Cfg), BSPvpCombatRules::PowerFactor(0.7f, 0.f, Cfg) * Cfg.UltDamageMult, 1e-4);
	BS_PASS;
}

#endif
