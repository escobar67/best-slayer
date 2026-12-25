// Forge du Débordement en bande (GDD multijoueur-pvp, point 8) : pages, touches, refus, dessin, repères du HUD.
// Aperçus : BS_PVP_DUMP=<dossier> bash unreal/tools/cloud-tests/run.sh pvp

#include "../../Tests/BSTestMacros.h"

#if defined(BS_CLOUD_TESTS)

#include "../../Hub/Tests/BSForgeTestData.h"
#include "BSPvpMatchUtil.h"
#include "BSPvpRecorder.h"
#include "BSPvpTestData.h"
#include "PvP/BSPvpForgeBand.h"
#include "PvP/BSPvpForgeRules.h"
#include "PvP/BSPvpHud.h"
#include "PvP/BSPvpVitals.h"

namespace BSPvpForgeBandUtil
{
	constexpr float Dt = 1.f / 60.f;

	/** Un joueur chez lui, au calme. */
	struct FRun : BSForgeTestUtil::FForgeRun
	{
		explicit FRun(const TCHAR* Hero = TEXT("fantassin")) : BSForgeTestUtil::FForgeRun(Hero)
		{
			FBSPvpForgeSeen Seen;
			Seen.bRunning = true;
			Access = BSPvpForgeRules::Access(Seen, FBSPvpForgeConfig());
		}
	};
	inline FBSPvpForgeBand Band() { return FBSPvpForgeBand(BSPvpRec::Texts(), 0.3f); }
	inline void Wait(FBSPvpForgeBand& B, float Seconds)
	{
		for (int32 I = 0; I < FMath::RoundToInt(Seconds / Dt); ++I) { B.Tick(Dt); }
	}
	inline const FBSForgeSheetRow& Row(const FBSPvpForgeBand& B) { return B.GetPages()[B.PageIndex()].Rows[B.Selected()]; }
	inline FString Fault(const BSPvpRec::FCanvas& C)
	{
		return C.bBadNumber ? FString("sommet") : (!C.Outside().IsEmpty() ? C.Outside() : (!C.RawKey().IsEmpty() ? C.RawKey() : (C.Missing.Num() > 0 ? C.Missing[0] : C.Overlap())));
	}
	/** Touche Interagir tenue le temps de forger, puis relâchée. */
	inline FString Forge(FBSPvpForgeBand& B)
	{
		B.Press(EBSPvpForgeKey::HoldDown);
		Wait(B, 0.45f);
		B.Press(EBSPvpForgeKey::HoldUpClose);
		return B.TakeAsk();
	}
	/** Même achat que FBSPvpForge::Ask. */
	inline bool Serve(BSForgeTestUtil::FForgeRun& R, FBSPvpForgeBand& B, const FString& Want)
	{
		BSForgeTestUtil::FTestTill Till(R.Purse);
		if (!R.Session.Ask(Want, R.Access, R.Stats, Till).bOk) { return false; }
		B.NoteBought();
		B.Refresh(R.Build());
		return true;
	}
}

BS_TEST(FBSPvpForgeBandBuyTest, "BestSlayer.PvP.ForgeEnBande")
{
	using namespace BSPvpForgeBandUtil;
	// Arrange
	FRun R;
	R.Give(5000, 60, 60, 0);
	R.Take(TEXT("lame_aiguisee"));
	FBSPvpForgeBand B = Band();
	B.Open(R.Build());
	// Act / Assert
	BS_TRUE("s'ouvre sur ce qui se paie", B.IsOpen() && Row(B).CanBuy());
	BS_EQ("sans sève, pas de page d'objet", B.GetPages().Num(), 2);
	B.Press(EBSPvpForgeKey::HoldDown);
	Wait(B, 0.4f);
	BS_TRUE("l'appui qui ouvre n'achète pas", B.TakeAsk().IsEmpty());
	B.Press(EBSPvpForgeKey::PickSecond);
	Wait(B, 0.5f);
	BS_TRUE("un chiffre choisit sa carte et n'achète rien", B.Selected() == 1 && B.TakeAsk().IsEmpty());
	B.Press(EBSPvpForgeKey::PickFirst);
	const int32 Rank = Row(B).Rank;
	const FString Id = Row(B).Id;
	const FString Want = Forge(B);
	BS_TRUE("demande au format de la forge, une fois", Want.StartsWith(TEXT("track:")) && B.TakeAsk().IsEmpty());
	BS_TRUE("achat fait", Serve(R, B, Want));
	BS_TRUE("même carte, un rang de plus", Row(B).Id == Id && Row(B).Rank == Rank + 1);
	B.Press(EBSPvpForgeKey::HoldDown);
	Wait(B, 0.2f);
	BS_TRUE("double appui : un seul achat", B.TakeAsk().IsEmpty());
	// La molette passe d'une page à l'autre et s'arrête au bout
	for (int32 I = 0; I < 12; ++I) { B.Press(EBSPvpForgeKey::Next); }
	BS_EQ("dernière page", B.PageIndex(), B.GetPages().Num() - 1);
	for (int32 I = 0; I < 12; ++I) { B.Press(EBSPvpForgeKey::Prev); }
	BS_TRUE("première carte", B.PageIndex() == 0 && B.Selected() == 0);
	B.Close();
	B.Press(EBSPvpForgeKey::Next);
	Forge(B);
	BS_TRUE("fermée : plus aucune commande", !B.IsOpen() && B.TakeAsk().IsEmpty());
	BS_PASS;
}

BS_TEST(FBSPvpForgeBandDenyTest, "BestSlayer.PvP.ForgeRefus")
{
	using namespace BSPvpForgeBandUtil;
	// Arrange : pas de quoi payer
	FRun R;
	R.Give(3, 0, 0, 0);
	FBSPvpForgeBand B = Band();
	B.Open(R.Build());
	Wait(B, 0.5f);
	B.TakeSounds();
	// Act
	B.Press(EBSPvpForgeKey::PickSecond);
	const FString Asked = Forge(B);
	const TArray<FString> Heard = B.TakeSounds();
	BSPvpRec::FCanvas C;
	B.Draw(C, FBSPvpHudConfig::Load(BSPvpTestData::TunedHud()).Pal, false);
	// Assert
	BS_TRUE("rien n'est demandé, la carte visée est choisie", Asked.IsEmpty() && B.Selected() == 1);
	BS_TRUE("un refus s'entend", Heard.Contains(TEXT("ui.refuse")));
	BS_TRUE("et dit ce qui manque", C.HasText(TEXT("Or manquant : ")));
	BS_PASS;
}

BS_TEST(FBSPvpForgeBandEnchantTest, "BestSlayer.PvP.ForgeRenfort")
{
	using namespace BSPvpForgeBandUtil;
	// Arrange : de la sève et deux objets
	FRun R;
	R.Give(0, 0, 0, 9);
	R.Take(TEXT("lame_aiguisee"));
	FBSPvpForgeBand B = Band();
	B.Open(R.Build());
	Wait(B, 0.5f);
	// Act
	BS_EQ("arme, mutations, enchantement", B.GetPages().Num(), 3);
	BS_TRUE("s'ouvre sur l'objet", B.GetPages()[B.PageIndex()].ItemId == TEXT("lame_aiguisee"));
	B.Press(EBSPvpForgeKey::PickThird);
	const FString Want = Forge(B);
	// Assert
	BS_TRUE("objet et renfort dans la demande", Want.StartsWith(TEXT("lame_aiguisee|")));
	BS_TRUE("enchantement posé : la carte reste le temps de le voir", Serve(R, B, Want) && B.GetPages().Num() == 3 && Row(B).bDone);
	BSPvpRec::FCanvas C;
	B.Draw(C, FBSPvpHudConfig::Load(BSPvpTestData::TunedHud()).Pal, false);
	BS_TRUE("et le dit", C.HasText(TEXT("Enchantement posé")) && Fault(C).IsEmpty());
	B.Refresh(R.Build()); // de l'or ramassé pendant l'éclat
	BS_TRUE("rien ne s'y rachète", Forge(B).IsEmpty() && B.GetPages().Num() == 3);
	Wait(B, 0.5f);
	BS_TRUE("puis sa page s'en va", B.IsOpen() && B.GetPages().Num() == 2);
	BS_PASS;
}

BS_TEST(FBSPvpForgeBandPagesTest, "BestSlayer.PvP.ForgePages")
{
	using namespace BSPvpForgeBandUtil;
	// Arrange : trois objets à enchanter
	FRun R;
	R.Give(90000, 900, 900, 9);
	const TCHAR* const Items[] = {TEXT("lame_aiguisee"), TEXT("coeur_de_fer"), TEXT("bottes_legeres")};
	for (const TCHAR* Item : Items) { R.Take(Item); }
	FBSPvpForgeBand B = Band();
	B.Open(R.Build());
	const int32 Last = B.GetPages().Num() - 1;
	BS_EQ("trois pages au plus, quel que soit le nombre d'objets", Last, 2);
	int32 Rank = -1;
	const FBSForgeSheet Sheet = R.Build();
	for (const FBSForgeSheetItem& I : Sheet.Items) { Rank = FMath::Max(Rank, I.RarityRank); }
	for (const FBSForgeSheetItem& I : Sheet.Items)
	{
		if (I.Id == B.GetPages()[Last].ItemId) { BS_EQ("l'objet le plus rare d'abord", I.RarityRank, Rank); }
	}
	// Act / Assert : un cran par page, sans boucler
	B.Press(EBSPvpForgeKey::NextPage);
	B.Press(EBSPvpForgeKey::NextPage);
	BS_EQ("deux pages plus loin", B.PageIndex(), 2);
	B.Press(EBSPvpForgeKey::PrevPage);
	BS_EQ("une en arrière", B.PageIndex(), 1);
	for (int32 I = 0; I < 12; ++I) { B.Press(EBSPvpForgeKey::NextPage); }
	BS_EQ("s'arrête au bout", B.PageIndex(), Last);
	B.Press(EBSPvpForgeKey::Next);
	const int32 Card = B.Selected();
	const FString Item = B.GetPages()[Last].ItemId;
	// Un coup reçu ferme la bande : elle rouvre au même endroit
	B.Close();
	B.Open(R.Build());
	BS_TRUE("rouvre sur la même page et la même carte", B.GetPages()[B.PageIndex()].ItemId == Item && B.Selected() == Card);
	// Enchanté : l'objet suivant prend sa place, sans changer de page
	Wait(B, 0.5f);
	B.Press(EBSPvpForgeKey::PickFirst);
	BS_TRUE("enchantement posé", Serve(R, B, Forge(B)) && Row(B).bDone && B.GetPages().Num() == 3);
	int32 Early = 0;
	for (int32 I = 0; I < 60; ++I)
	{
		// F martelé : rien ne s'achète tant que la nouvelle carte n'a pas été vue
		if (B.GetPages()[2].ItemId != Item && Early == 0) { Early = I; }
		if (I % 4 == 0) { B.Press(I % 8 == 0 ? EBSPvpForgeKey::HoldDown : EBSPvpForgeKey::HoldUp); }
		if (I % 4 == 2) { B.Press(EBSPvpForgeKey::PickFirst); }
		BS_TRUE("aucun achat à l'aveugle", B.TakeAsk().IsEmpty());
		B.Tick(Dt);
	}
	BS_TRUE("l'objet suivant a pris la place", Early > 0);
	BS_TRUE("puis l'objet suivant", B.PageIndex() == 2 && !B.GetPages()[2].ItemId.IsEmpty() && B.GetPages()[2].ItemId != Item && Row(B).CanBuy());
	BS_PASS;
}

BS_TEST(FBSPvpForgeBandPadTest, "BestSlayer.PvP.ForgeManette")
{
	using namespace BSPvpForgeBandUtil;
	// Arrange : la touche qui ouvre est encore tenue
	FRun R;
	R.Give(5000, 60, 60, 0);
	FBSPvpForgeBand B = Band();
	B.Open(R.Build());
	B.Press(EBSPvpForgeKey::HoldUp);
	BS_TRUE("relâcher la touche d'ouverture ne change rien", B.Selected() == 0 && B.TakeAsk().IsEmpty());
	Wait(B, 0.5f);
	// Act / Assert : un appui bref passe à la suivante, sans croix ni stick
	const auto Tap = [&B]
	{
		B.Press(EBSPvpForgeKey::HoldDown);
		Wait(B, 0.1f);
		B.Press(EBSPvpForgeKey::HoldUp);
	};
	Tap();
	BS_TRUE("carte suivante, rien d'acheté", B.Selected() == 1 && B.TakeAsk().IsEmpty());
	int32 Cards = 0;
	for (const FBSPvpForgeBand::FPage& P : B.GetPages()) { Cards += FMath::Min(P.Rows.Num(), 3); }
	for (int32 I = 1; I < Cards; ++I) { Tap(); }
	BS_TRUE("après la dernière, la première", B.PageIndex() == 0 && B.Selected() == 0);
	// Tenue : un seul achat, et relâcher ne change pas de carte
	B.Press(EBSPvpForgeKey::HoldDown);
	Wait(B, 1.5f);
	BS_TRUE("tenue, elle forge", !B.TakeAsk().IsEmpty());
	Wait(B, 1.f);
	B.Press(EBSPvpForgeKey::HoldUp);
	BS_TRUE("une seule fois", B.TakeAsk().IsEmpty() && B.Selected() == 0);
	// Changer de carte ou de page pendant l'appui : rien ne s'achète
	for (const EBSPvpForgeKey Way : {EBSPvpForgeKey::Next, EBSPvpForgeKey::NextPage})
	{
		B.Press(EBSPvpForgeKey::HoldDown);
		Wait(B, 0.3f);
		B.Press(Way);
		Wait(B, 1.f);
		BS_TRUE("l'appui visait l'autre carte", B.TakeAsk().IsEmpty());
		B.Press(EBSPvpForgeKey::HoldUp);
	}
	// Appui parti sous le verrou d'ouverture : il attend au lieu de se perdre
	B.Close();
	B.Open(R.Build());
	B.Press(EBSPvpForgeKey::Prev);
	B.Press(EBSPvpForgeKey::HoldDown);
	Wait(B, 1.f);
	BS_TRUE("achat fait après le verrou", !B.TakeAsk().IsEmpty());
	// Un chiffre pendant l'appui : il change de carte, l'appui ne vaut plus rien
	Wait(B, 1.f);
	B.Press(EBSPvpForgeKey::HoldDown);
	B.Press(B.Selected() == 1 ? EBSPvpForgeKey::PickFirst : EBSPvpForgeKey::PickSecond);
	Wait(B, 1.5f);
	BS_TRUE("rien ne s'achète", B.TakeAsk().IsEmpty());
	// Clavier : la touche brève ferme, comme en solo
	B.Press(EBSPvpForgeKey::HoldUpClose);
	BS_TRUE("relâcher après l'achat ne ferme pas", B.IsOpen());
	B.Press(EBSPvpForgeKey::HoldDown);
	Wait(B, 0.1f);
	B.Press(EBSPvpForgeKey::HoldUpClose);
	BS_TRUE("appui bref : fermée, rien d'acheté", !B.IsOpen() && B.TakeAsk().IsEmpty());
	BS_PASS;
}

BS_TEST(FBSPvpForgeBandDrawTest, "BestSlayer.PvP.ForgeAffichage")
{
	using namespace BSPvpForgeBandUtil;
	// Arrange
	const FBSPvpHudConfig Look = FBSPvpHudConfig::Load(BSPvpTestData::TunedHud());
	for (const TCHAR* Hero : {TEXT("fantassin"), TEXT("severe"), TEXT("demain_9"), TEXT("breche")})
	{
		FRun R(Hero);
		for (int32 Stage = 0; Stage < 3; ++Stage)
		{
			// Début de partie, forge en cours avec des objets, tout au bout
			if (Stage == 0) { R.Give(240, 6, 1, 0); }
			else
			{
				R.Give(90000, 900, 900, 9);
				R.Take(Stage == 1 ? TEXT("lame_aiguisee") : TEXT("coeur_de_fer"));
				for (int32 I = 0; I < (Stage == 1 ? 5 : 60); ++I)
				{
					const FString Want = BSPvpForgeRules::NextBuy(R.Build());
					if (Want.IsEmpty()) { break; }
					BSForgeTestUtil::FTestTill Till(R.Purse);
					R.Session.Ask(Want, R.Access, R.Stats, Till);
				}
				R.Take(Stage == 1 ? TEXT("bottes_legeres") : TEXT("lame_aiguisee"));
				R.Give(1450, 14, 3, 2);
			}
			FBSPvpForgeBand B = Band();
			B.Open(R.Build());
			Wait(B, 1.f);
			for (int32 Page = 0; Page < B.GetPages().Num(); ++Page)
			{
				while (B.PageIndex() < Page) { B.Press(EBSPvpForgeKey::Next); }
				while (B.PageIndex() > Page) { B.Press(EBSPvpForgeKey::Prev); }
				for (int32 I = 0; I < B.GetPages()[Page].Rows.Num(); ++I)
				{
					while (B.Selected() > I) { B.Press(EBSPvpForgeKey::Prev); }
					while (B.Selected() < I) { B.Press(EBSPvpForgeKey::Next); }
					Wait(B, 0.5f);
					for (const float W : {1920.f, 1440.f, 2520.f})
					{
						// Act
						BSPvpRec::FCanvas C(W);
						B.Draw(C, Look.Pal, I % 2 == 1);
						if (FString(Hero) == TEXT("fantassin") && I == FMath::Min(1, B.GetPages()[Page].Rows.Num() - 1))
						{
							char Name[64];
							std::snprintf(Name, sizeof(Name), "forge_%d_%d%s", Stage, Page, W == 1920.f ? "" : (W < 1920.f ? "_4x3" : "_21x9"));
							C.Save(Name);
						}
						// Assert
						const FString Bad = Fault(C);
						if (!Bad.IsEmpty()) { std::printf("        forge %s %d.%d.%d @%d : %s\n", Hero, Stage, Page, I, static_cast<int>(W), *Bad); }
						BS_TRUE("rien hors cadre ni superposé", Bad.IsEmpty());
					}
				}
			}
		}
	}
	for (const float W : {1920.f, 1440.f, 2520.f})
	{
		// Le héros est à gauche du milieu : lui, la visée et leurs abords restent à découvert
		BS_TRUE("loin du héros et de la visée", FBSPvpForgeBand::Bounds(W).X > W * 0.5f + 240.f && FBSPvpForgeBand::Bounds(W).Right() < W);
	}
	BS_PASS;
}

BS_TEST(FBSPvpForgeSignsTest, "BestSlayer.PvP.ForgeReperes")
{
	// Arrange
	FBSPvpVitals V(FBSPvpVitalsConfig::Load(BSPvpTestData::TunedHud(), FBSHudTuning()), BSPvpRec::Texts(), FBSMenuColor::Hex(0xBCD0E6), FBSMenuColor::Hex(0xE8A25A));
	FBSPvpVitalsFrame F;
	F.Health = 1086.f;
	F.MaxHealth = 1120.f;
	F.Level = 27;
	F.Offers = 2;
	F.bForge = true;
	F.Purse = {{TEXT("astral/res_or.png"), 12450}, {TEXT("astral/res_ferrite.png"), 104}, {TEXT("astral/res_seve.png"), 12}, {TEXT("astral/res_os.png"), 38}};
	V.Update(1.f / 60.f, F);
	const auto Alpha = [&V]
	{
		BSPvpRec::FCanvas C;
		V.DrawScreen(C);
		for (const BSPvpRec::FTextBox& B : C.Boxes) { if (B.Text == TEXT("Forge")) { return B.Alpha; } }
		return 0.f;
	};
	// Act / Assert : bourse lisible à côté de la vie, repère en gris sous les coups
	BSPvpRec::FCanvas C;
	V.DrawScreen(C);
	C.Save("forge_bourse");
	BS_TRUE("les quatre ressources", C.HasText(BSLangue::Whole(12450)) && C.HasText(TEXT("104")) && C.HasText(TEXT("38")) && C.HasText(TEXT("12")));
	const FString Bad = BSPvpForgeBandUtil::Fault(C);
	if (!Bad.IsEmpty()) { std::printf("        bourse : %s\n", *Bad); }
	BS_TRUE("rien de superposé", Bad.IsEmpty());
	const float Lit = Alpha();
	// Tout ensemble : bande ouverte en plein combat, aux trois formats
	{
		using namespace BSPvpForgeBandUtil;
		FRun R;
		R.Give(12450, 104, 38, 12);
		R.Take(TEXT("lame_aiguisee"));
		FBSPvpForgeBand B = Band();
		B.Open(R.Build());
		Wait(B, 1.f);
		BSPvpMatchUtil::FWorld Fight(BSPvpMatchUtil::Setup(700.f));
		FBSPvpHud Top(FBSPvpHudConfig::Load(BSPvpTestData::TunedHud()), BSPvpRec::Texts(), FBSMenuColor::Hex(0xBCD0E6), FBSMenuColor::Hex(0xE8A25A), TArray<FString>());
		for (int32 I = 0; I < 120; ++I)
		{
			Fight.Match.SetHeroes(Fight.Heroes);
			Fight.Match.Step(BSPvpMatchUtil::Dt, Fight.Ground, TArray<FVector2D>());
			if (I == 60) { for (int32 Ko = 0; Ko < 3; ++Ko) { Top.Feed.Push(TEXT("ko"), BS_SAMPLE("Le Fantassin met Sévère à terre", "Fantassin takes Sévère down")); } }
			if (I == 60) { Top.Feed.Push(TEXT("refusal"), Top.Tr(TEXT("pvp.forge.hurt"))); }
			Top.Update(BSPvpMatchUtil::Dt, Fight.Match, Fight.Match.TakeEvents(), FBSPvpHudFrame());
		}
		FBSPvpVitalsFrame Busy = F;
		Busy.bForge = false;
		Busy.bForgeOpen = true;
		for (const FVector2D& Way : {FVector2D(1.0, 0.0), FVector2D(1.0, -0.45), FVector2D(0.9, 0.6), FVector2D(-1.0, 0.1)})
		{
			FBSMatchThreat Danger;
			Danger.Kind = Way.Y == 0.0 ? FBSMatchThreat::EKind::Windup : FBSMatchThreat::EKind::Shot;
			Danger.Way = Way.GetSafeNormal();
			Danger.DistM = 5.f;
			Busy.Threats.Add(Danger);
		}
		Busy.Offers = 0;
		Busy.Purse.Reset();
		V.Update(1.f / 60.f, Busy);
		for (const float W : {1920.f, 1440.f, 2520.f})
		{
			BSPvpRec::FCanvas All(W);
			Top.FeedBottom = FBSPvpForgeBand::Bounds(W).Y;
			V.DrawWorld(All);
			BSPvpHudView::Draw(All, Top);
			V.DrawScreen(All);
			B.Draw(All, Top.Cfg.Pal, false);
			All.Save(W == 1920.f ? "forge_combat" : (W < 1920.f ? "forge_combat_4x3" : "forge_combat_21x9"));
			const FString Clash = Fault(All);
			if (!Clash.IsEmpty()) { std::printf("        forge en combat @%d : %s\n", static_cast<int>(W), *Clash); }
			BS_TRUE("la bande ne couvre rien du HUD", Clash.IsEmpty());
			for (int32 I = 0; I < 64; ++I)
			{
				// Le danger reste signalé à gauche du panneau, dans la bonne direction, hors du viseur
				const FVector2D Way(FMath::Cos(2.0 * PI * I / 64.0), FMath::Sin(2.0 * PI * I / 64.0));
				const FBSMenuPoint At = FBSPvpVitals::ThreatAt(W, Way, FBSPvpForgeBand::Bounds(W).X);
				const FVector2D Off(At.X - W * 0.5f, At.Y - 540.f);
				BS_TRUE("flèche hors du panneau", At.X + 30.f <= FBSPvpForgeBand::Bounds(W).X);
				BS_TRUE("dans l'axe du danger, hors du viseur", (Off.GetSafeNormal() - Way).Size() < 0.01 && Off.Size() > 230.0);
			}
			BS_TRUE("ni les capacités", (FBSPvpForgeBand::Bounds(W).Bottom() <= FBSPvpVitals::Block(W).Y || FBSPvpForgeBand::Bounds(W).X >= FBSPvpVitals::Block(W).Right()));
		}
		// Joueur qui marche aux flèches et frappe avec 1 : l'aide ne montre plus ces touches
		B.bPageKeys = false;
		B.bPickKeys[0] = false;
		B.BuyKey = TEXT("ESPACE");
		BSPvpRec::FCanvas Lent(1920.f);
		V.DrawWorld(Lent);
		BSPvpHudView::Draw(Lent, Top);
		V.DrawScreen(Lent);
		B.Draw(Lent, Top.Cfg.Pal, false);
		Lent.Save("forge_fleches");
		V.Update(1.f / 60.f, F);
	}
	F.bForgeShut = true;
	V.Update(1.f / 60.f, F);
	BS_TRUE("frappé : le repère grise au lieu de disparaître", Alpha() < 0.5f * Lit && Alpha() > 0.2f);
	// La consigne de première partie attend qu'un achat soit à portée, puis nomme la touche du joueur
	BSPvpMatchUtil::FWorld World(BSPvpMatchUtil::Setup(700.f));
	FBSPvpHud Hud(FBSPvpHudConfig::Load(BSPvpTestData::TunedHud()), BSPvpRec::Texts(), FBSMenuColor::Hex(0xBCD0E6), FBSMenuColor::Hex(0xE8A25A), TArray<FString>());
	FBSPvpHudFrame Seen;
	Seen.ForgeKey = TEXT("G");
	World.Match.SetHeroes(World.Heroes);
	bool bEarly = false;
	bool bTold = false;
	for (int32 I = 0; I < 60 * 60; ++I)
	{
		World.Match.SetHeroes(World.Heroes);
		World.Match.Step(BSPvpMatchUtil::Dt, World.Ground, TArray<FVector2D>());
		Seen.bForge = I > 30 * 60;
		Hud.Update(BSPvpMatchUtil::Dt, World.Match, World.Match.TakeEvents(), Seen);
		if (I % 20 != 0) { continue; }
		BSPvpRec::FCanvas G;
		BSPvpHudView::Draw(G, Hud);
		const bool bHere = G.HasText(TEXT("lâchent de l’or"));
		bEarly |= bHere && !Seen.bForge;
		bTold |= bHere;
	}
	BS_TRUE("dite une fois l'achat à portée, pas avant", bTold && !bEarly);
	BS_PASS;
}

#endif
