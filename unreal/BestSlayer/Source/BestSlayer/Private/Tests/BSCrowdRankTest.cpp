// Foule de 60 lisible : rangs de lumière, taille des Élites, plaques sur le corps, couleurs réservées.
// Cloud seulement : bash unreal/tools/cloud-tests/run.sh foule.

#include "BSTestMacros.h"

#ifdef BS_CLOUD_TESTS

#include "BSCrowdFixture.h"
#include "Enemies/BSArmorPlates.h"
#include "Enemies/Elites/BSEliteRules.h"
#include "Hero/Common/BSFlatJson.h"
#include "Presentation/BSCrowdRank.h"
#include "Presentation/BSLentSkins.h"
#include "Vfx/BSVfxDanger.h"
#include "Vfx/BSVfxTypes.h"
#include <map>
#include <memory>

namespace BSCrowdTest
{
	constexpr float Dt = 1.f / 60.f;
	const FVector Eye(-500.0, 0.0, 300.0), Ahead(1.0, 0.0, -0.15);

	const FBSFlatJson& Json(const TCHAR* File)
	{
		static std::map<std::string, FBSFlatJson> Books;
		const bool bNew = Books.find(File) == Books.end();
		FBSFlatJson& Book = Books[File];
		if (bNew)
		{
			for (const BSCrowdFixture::FRow& Row : BSCrowdFixture::Rows)
			{
				if (FString(Row.File) != File) { continue; }
				if (Row.Text) { Book.AddText(Row.Key, Row.Text); }
				else { Book.AddNumber(Row.Key, Row.Number); }
			}
		}
		return Book;
	}
	FBSCrowdRank Rule()
	{
		FBSCrowdRank Out;
		Out.Load(Json(TEXT("contour")));
		return Out;
	}
	FBSCrowdFoe Foe(double X, double Y, float HeightCm = 180.f)
	{
		FBSCrowdFoe Out;
		Out.At = FVector(X, Y, HeightCm * 0.5);
		Out.HeightCm = HeightCm;
		return Out;
	}
	/** Une foule de Count corps en arc devant le héros, de 3 à 15 m. */
	TArray<FBSCrowdFoe> Crowd(int32 Count)
	{
		TArray<FBSCrowdFoe> Out;
		for (int32 I = 0; I < Count; ++I)
		{
			const double A = (static_cast<double>(I * 37 % 100) / 100.0 - 0.5) * 1.6, R = 300.0 + 1200.0 * static_cast<double>(I) / static_cast<double>(Count);
			Out.Add(Foe(R * FMath::Cos(A), R * FMath::Sin(A)));
			Out[I].Id = I;
		}
		return Out;
	}
	TArray<float> Aim(const FBSCrowdRank& Rank, const TArray<FBSCrowdFoe>& Foes)
	{
		TArray<float> Out;
		Rank.Aim(Foes, Eye, Ahead, 1.f, Out);
		return Out;
	}
}

BS_TEST(FBSCrowdRankOrderTest, "BestSlayer.Crowd.Rangs.QuiMenaceEstEnLumiere")
{
	namespace CT = BSCrowdTest;
	const FBSCrowdRank Rank = CT::Rule();
	BS_TRUE("les rangs se lisent", Rank.IsOn());
	TArray<FBSCrowdFoe> Foes = CT::Crowd(60);
	Foes[10].bReady = true;
	Foes[50].bElite = true;
	Foes[59].bBoss = true;
	// Un corps en attente juste devant celui qui arme son coup, vu de la caméra
	const int32 Mask = Foes.Num();
	Foes.Add(CT::Foe(CT::Eye.X + (Foes[10].At.X - CT::Eye.X) * 0.8, Foes[10].At.Y * 0.8, 180.f));
	const TArray<float> Got = CT::Aim(Rank, Foes);
	BS_NEAR("celui qui prépare un coup passe devant tout le monde", Got[10], -1.f, 0.f);
	BS_TRUE("l'Élite qui attend passe devant la foule, pas devant celui qui attaque", Got[50] < -0.2f && Got[50] > -0.8f);
	BS_TRUE("le boss a son propre éclat", Got[59] == -1.f);
	// Plus clair que dans un duel, sans perdre ses teintes : chaque boss a son plafond
	const struct { const TCHAR* Id; float Most; } Bosses[] = {{TEXT("contremaitre"), 2.f}, {TEXT("astrarique"), 2.f}, {TEXT("grand_recycleur"), 2.5f}, {TEXT("mere_crachat"), 2.5f}};
	for (const auto& One : Bosses)
	{
		const float Gain = Rank.BossGainOf(FName(One.Id));
		BS_TRUE("dans la foule, le boss s'éclaire sans virer au blanc", Gain > 1.2f && Gain <= One.Most);
	}
	BS_NEAR("un boss sans réglage garde sa matière", Rank.BossGainOf(FName(TEXT("inconnu"))), 1.f, 0.f);
	// Deux voisins de même taille, au même endroit, ne prennent pas la même lumière
	TArray<FBSCrowdFoe> Pair = CT::Crowd(60);
	Pair[1].At = Pair[0].At;
	const TArray<float> Two = CT::Aim(Rank, Pair);
	BS_TRUE("leur bord se lit", FMath::Abs(Two[0] - Two[1]) > 0.15f);
	BS_TRUE("le fond de foule est au dernier rang", Got[58] > 0.8f && Got[58] <= 1.f);
	BS_TRUE("qui cache un ennemi prêt à frapper s'efface", Got[Mask] >= Rank.Yield - 0.001f && Rank.Yield > 0.6f);
	// Et qui touche à l'écran un Élite ou le boss, devant comme derrière : leur bord se lit
	TArray<FBSCrowdFoe> Edge = CT::Crowd(60);
	Edge[2].Id = Edge[3].Id = 1;
	Edge[3].At = Edge[2].At + FVector(120.0, 0.0, 0.0);
	const float Alone = CT::Aim(Rank, Edge)[3];
	Edge[2].bElite = true;
	BS_TRUE("son voisin d'écran recule", CT::Aim(Rank, Edge)[3] > Alone + 0.1f);
	// Le même corps, sans personne derrière qui frappe, reste à son rang
	Foes[10].bReady = false;
	BS_TRUE("et reprend sa place ensuite", CT::Aim(Rank, Foes)[Mask] < Got[Mask] - 0.2f);
	const TArray<float> Calm = CT::Aim(Rank, CT::Crowd(60));
	for (int32 I = 0; I < 5; ++I) { BS_TRUE("un proche qui attend est un cran dessous, pas éteint", Calm[I] >= 0.f && Calm[I] < 0.75f); }
	// Un duel ou une petite vague ne change pas
	for (const float One : CT::Aim(Rank, CT::Crowd(8))) { BS_NEAR("à huit ennemis, tous en pleine lumière", One, 0.f, 0.f); }
	BS_NEAR("ni plus clairs qu'en duel", Rank.Force(8), 0.f, 0.f);
	// En duel, celui qui attaque, l'Élite et le boss gardent aussi leur lumière : les annonces suffisent
	TArray<FBSCrowdFoe> Duel = CT::Crowd(12);
	Duel[0].bReady = true;
	Duel[1].bElite = true;
	Duel[2].bBoss = true;
	for (const float One : CT::Aim(Rank, Duel)) { BS_NEAR("jusqu'à douze, personne ne change de lumière, même en attaquant", One, 0.f, 0.f); }
	TArray<FBSCrowdFoe> Wave = CT::Crowd(30);
	Wave[7].bReady = true;
	BS_NEAR("à trente, celui qui attaque a déjà tout son éclat", CT::Aim(Rank, Wave)[7], -1.f, 0.f);
	BS_NEAR("à soixante, la foule est tout à fait rangée", Rank.Force(60), 1.f, 0.f);
	const FName Glaneur(TEXT("glaneur"));
	BS_TRUE("la bannière du Glaneur Élite qui attend s'assourdit", Rank.TrophyLight(Glaneur, Rank.EliteRank, 1.f) < 0.7f);
	BS_NEAR("elle revient entière quand il attaque", Rank.TrophyLight(Glaneur, -1.f, 1.f), 1.f, 0.f);
	BS_NEAR("dans un duel aussi", Rank.TrophyLight(Glaneur, 0.f, 0.f), 1.f, 0.f);
	BS_NEAR("les autres Élites gardent leurs armes telles quelles", Rank.TrophyLight(FName(TEXT("tank")), Rank.EliteRank, 1.f), 1.f, 0.f);
	FBSCrowdRank Off;
	BS_FALSE("sans bloc « rangs », rien", Off.Load(FBSFlatJson()) || Off.IsOn());
	for (const float One : CT::Aim(Off, CT::Crowd(60))) { BS_NEAR("éteint : pleine lumière pour tous", One, 0.f, 0.f); }
	BS_PASS;
}

BS_TEST(FBSCrowdRankSmoothTest, "BestSlayer.Crowd.Rangs.SansClignoter")
{
	namespace CT = BSCrowdTest;
	const FBSCrowdRank Rank = CT::Rule();
	// Soixante ennemis qui tournent autour du héros et frappent à tour de rôle, pendant vingt secondes
	TArray<FBSCrowdFoe> Foes = CT::Crowd(60);
	TArray<float> Shown, Peak;
	TArray<int32> Way, Turns;
	for (int32 I = 0; I < Foes.Num(); ++I) { Shown.Add(0.f); Peak.Add(0.f); Way.Add(0); Turns.Add(0); }
	float Worst = 0.f;
	for (int32 Frame = 0; Frame < 1200; ++Frame)
	{
		const double T = static_cast<double>(Frame) * CT::Dt;
		for (int32 I = 0; I < Foes.Num(); ++I)
		{
			const double A = 0.35 * T + I * 0.61, R = 300.0 + 20.0 * I + 25.0 * FMath::Sin(3.0 * T + I);
			Foes[I].At = FVector(R * FMath::Cos(A), R * FMath::Sin(A), 90.0);
			Foes[I].bReady = FMath::Fmod(T + I * 0.37, 4.0) < 0.9 + Rank.HoldS;
		}
		const TArray<float> Aim = CT::Aim(Rank, Foes);
		for (int32 I = 0; I < Foes.Num(); ++I)
		{
			const float Next = Rank.Ease(Shown[I], Aim[I], CT::Dt), Step = Next - Shown[I];
			Worst = FMath::Max(Worst, FMath::Abs(Step));
			// Un aller-retour se voit dès un dixième de cran : le sommet précédent sert de repère
			if (Way[I] >= 0 && Next > Peak[I]) { Peak[I] = Next; Way[I] = 1; }
			else if (Way[I] <= 0 && Next < Peak[I]) { Peak[I] = Next; Way[I] = -1; }
			else if (FMath::Abs(Next - Peak[I]) > 0.1f) { Peak[I] = Next; Way[I] = -Way[I]; ++Turns[I]; }
			Shown[I] = Next;
		}
	}
	BS_TRUE("jamais plus d'un septième de cran par image", Worst <= CT::Dt / Rank.RiseS + 1.0e-4f && Worst < 0.15f);
	int32 Most = 0, All = 0;
	for (const int32 One : Turns) { Most = FMath::Max(Most, One); All += One; }
	std::printf("  va-et-vient en vingt secondes, cinq attaques chacun : %d au plus pour un corps, %.1f en moyenne\n", Most, static_cast<double>(All) / Turns.Num());
	// Son attaque : monter puis retomber, dix fois en cinq attaques. Le reste vient de ses voisins : une fois de temps en temps
	BS_TRUE("pas de va-et-vient", All <= 60 * 11 && Most <= 14);
	float Now = 1.f;
	int32 Frames = 0;
	for (; Now > -0.95f && Frames < 60; ++Frames) { Now = Rank.Ease(Now, -1.f, CT::Dt); }
	BS_TRUE("du fond de foule à la pleine lumière en un quart de seconde : bien avant le coup", Frames <= 16);
	BS_PASS;
}

BS_TEST(FBSCrowdRankTwinTest, "BestSlayer.Crowd.Rangs.CommeLesApercus")
{
	namespace CT = BSCrowdTest;
	const FBSCrowdRank Rank = CT::Rule();
	const auto At = [](const double (&V)[3]) { return FVector(V[0], V[2], V[1]); };
	TArray<FBSCrowdFoe> Foes;
	TArray<float> Want, Hidden;
	int32 Checked = 0, Hiders = 0;
	const int32 Count = static_cast<int32>(std::size(BSCrowdFixture::Cases));
	for (int32 I = 0; I < Count; ++I)
	{
		const BSCrowdFixture::FCase& Case = BSCrowdFixture::Cases[I];
		FBSCrowdFoe Foe;
		Foe.Id = Foes.Num();
		Foe.At = At(Case.At) * 100.0;
		Foe.HeightCm = Case.Height * 100.f;
		Foe.bElite = Case.bElite;
		Foe.bBoss = Case.bBoss;
		Foe.Wide = Case.Wide;
		Foe.bFought = Case.bFought;
		Foe.bReady = Case.bReady;
		Foe.bNear = Case.bNear;
		Foes.Add(Foe);
		Want.Add(Case.Rank);
		Hidden.Add(Case.Hidden);
		if (I + 1 < Count && BSCrowdFixture::Cases[I + 1].Scene == Case.Scene) { continue; }
		TArray<float> Got;
		Rank.Aim(Foes, At(Case.Eye) * 100.0, At(Case.Look), 1.f, Got);
		for (int32 K = 0; K < Got.Num(); ++K, ++Checked) { BS_NEAR("même rang que rang.py, qui dessine les aperçus", Got[K], Want[K], 0.002f); }
		const float Covered = Rank.CoveredBy(Foes, At(Case.Eye) * 100.0, At(Case.Look));
		for (int32 K = 0; K < Foes.Num(); ++K)
		{
			FBSCrowdWindow Window;
			BS_NEAR("même part de boss cachée", Rank.Hides(Foes[K], Foes, At(Case.Eye) * 100.0, At(Case.Look), &Window, Covered), Hidden[K], 0.002f);
			BS_NEAR("même fenêtre sur le boss, bord fondu compris", Hidden[K] > 0.f ? Window.OpenAt(Case.Spot[0], Case.Spot[1], Case.Spot[2]) : 0.f, Hidden[K] > 0.f ? Case.Spot[3] : 0.f, 0.003f);
			Hiders += Hidden[K] > 0.05f ? 1 : 0;
		}
		Foes.Reset();
		Want.Reset();
		Hidden.Reset();
	}
	BS_TRUE("quatre scènes relues", Checked == 6 + 18 + 40 + 60);
	BS_TRUE("dont des corps devant le boss", Hiders >= 3);
	BS_PASS;
}

BS_TEST(FBSCrowdVeilTest, "BestSlayer.Crowd.Elites.NeCachentPasLeBoss")
{
	namespace CT = BSCrowdTest;
	const FBSCrowdRank Rank = CT::Rule();
	TArray<FBSCrowdFoe> Foes;
	Foes.Add(CT::Foe(1100.0, 0.0, 479.f));
	Foes[0].bBoss = true;
	Foes.Add(CT::Foe(150.0, 0.0, 380.f));
	Foes[1].bElite = true;
	const float Hidden = Rank.Hides(Foes[1], Foes, CT::Eye, CT::Ahead);
	BS_TRUE("planté devant le boss, il en cache plus que permis", Hidden > Rank.VeilFrom);
	Foes[1].At.Y = 700.0;
	BS_NEAR("à côté, il ne cache rien", Rank.Hides(Foes[1], Foes, CT::Eye, CT::Ahead), 0.f, 0.f);
	Foes[1].At = FVector(1700.0, 0.0, 190.0);
	BS_NEAR("derrière lui non plus", Rank.Hides(Foes[1], Foes, CT::Eye, CT::Ahead), 0.f, 0.f);

	// Un grand ennemi ordinaire qui attend devant lui s'efface aussi, un petit non
	const auto HiddenBy = [&Rank, &Foes](float HeightCm, bool bReady, bool bFought, bool bNear = false)
	{
		FBSCrowdFoe One = CT::Foe(150.0, 0.0, HeightCm);
		One.bReady = bReady;
		One.bFought = bFought;
		One.bNear = bNear;
		return Rank.Hides(One, Foes, CT::Eye, CT::Ahead);
	};
	BS_TRUE("un Arpenteur, un Glaneur, un Bourdon s'effacent", HiddenBy(334.f, false, false) > Rank.VeilFrom && HiddenBy(312.f, false, false) > Rank.VeilFrom && HiddenBy(258.f * 0.95f, false, false) > 0.f);
	BS_TRUE("un Faucheur collé à la vue aussi : c'est la part cachée qui compte", HiddenBy(200.f, false, false) > 0.f);
	// Un Volant qui plane devant le boss : ce sont ses ailes qui le cachent, pas son corps
	FBSCrowdFoe Wings = CT::Foe(600.0, 0.0, 196.f);
	Wings.At.Z = 350.0;
	const TArray<FBSCrowdFoe> Tall = {[] { FBSCrowdFoe Boss = CT::Foe(1100.0, 0.0, 941.f); Boss.bBoss = true; return Boss; }()};
	const float Trunk = Rank.Hides(Wings, Tall, CT::Eye, CT::Ahead);
	Wings.Wide = Rank.WideOf(FName(TEXT("volant")));
	BS_TRUE("les ailes comptent", Wings.Wide > 1.f && Trunk < Rank.VeilFrom && Rank.Hides(Wings, Tall, CT::Eye, CT::Ahead) > Rank.VeilFrom);
	BS_NEAR("les autres types gardent la largeur d'un corps debout", Rank.WideOf(FName(TEXT("tank"))), FBSCrowdFoe().Wide, 0.f);
	FBSCrowdFoe Barrel = CT::Foe(800.0, 0.0, 170.f);
	Barrel.Wide = Rank.WideOf(FName(TEXT("tireur")));
	BS_TRUE("un Tireur et son tonneau aussi", Barrel.Wide > 1.f && Rank.Hides(Barrel, Foes, CT::Eye, CT::Ahead) > Rank.VeilFrom);
	Barrel.bReady = true;
	BS_TRUE("même quand il vise", Rank.Hides(Barrel, Foes, CT::Eye, CT::Ahead) > Rank.VeilFrom);
	BS_NEAR("un Pétard seul, jamais", HiddenBy(110.f, false, false), 0.f, 0.f);
	// Quatre Pétards côte à côte devant le boss le cachent autant qu'un grand : ensemble, ils s'effacent
	TArray<FBSCrowdFoe> Pack = {Foes[0]};
	for (const double Y : {-90.0, -30.0, 30.0, 90.0}) { Pack.Add(CT::Foe(900.0, Y, 110.f)); Pack.Last().Wide = 1.4f; }
	const float Sum = Rank.CoveredBy(Pack, CT::Eye, CT::Ahead), One = Rank.Covers(Pack[2], Pack, CT::Eye, CT::Ahead);
	BS_TRUE("chacun cache peu, tous ensemble un tiers", One > Rank.VeilSmall && One < Rank.VeilFrom && Sum > Rank.VeilCrowd);
	BS_TRUE("alors chacun s'efface", Rank.Hides(Pack[2], Pack, CT::Eye, CT::Ahead, nullptr, Sum) >= Rank.VeilFrom);
	BS_TRUE("si la foule découvre le boss, plus aucun", Rank.Hides(Pack[2], Pack, CT::Eye, CT::Ahead, nullptr, 0.4f * Rank.VeilCrowd) < 0.5f * Rank.VeilFrom);
	Pack[2].bFought = true;
	BS_NEAR("celui que le joueur frappe reste plein, foule ou pas", Rank.Hides(Pack[2], Pack, CT::Eye, CT::Ahead, nullptr, Sum), 0.f, 0.f);
	FBSCrowdRank Before = Rank;
	Before.VeilSmall = 0.f;
	BS_TRUE("sans la clé part_petite, rien de tout cela", Before.CoveredBy(Pack, CT::Eye, CT::Ahead) == 0.f && Before.Hides(Pack[1], Pack, CT::Eye, CT::Ahead, nullptr, Sum) == 0.f);
	BS_NEAR("un corps que le joueur vient de frapper reste plein", HiddenBy(334.f, false, true), 0.f, 0.f);
	BS_NEAR("même s'il attaque", HiddenBy(334.f, true, true), 0.f, 0.f);
	BS_TRUE("celui qui attaque devant le boss, ou qui est sous la main du joueur, laisse voir le boss lui aussi", HiddenBy(334.f, true, false) > Rank.VeilFrom && HiddenBy(334.f, false, false, true) > Rank.VeilFrom);
	FBSCrowdRank Plain = Rank;
	Plain.VeilReady = Plain.VeilNear = 0.f;
	Foes[1].bReady = true;
	Foes[1].At = FVector(150.0, 0.0, 190.0);
	BS_NEAR("sans la clé force_attaque, il reste plein", Plain.Hides(Foes[1], Foes, CT::Eye, CT::Ahead), 0.f, 0.f);
	// Le corps ne s'ouvre que sur le boss : à côté, ses ailes et sa tête restent pleines
	FBSCrowdWindow Window;
	BS_NEAR("sans boss derrière lui, aucune fenêtre", Window.OpenAt(0.f, 0.f, 0.35f), 0.f, 0.f);
	BS_TRUE("il cache le boss", Rank.Hides(Foes[1], Foes, CT::Eye, CT::Ahead, &Window) > 0.f && Window.IsSet());
	BS_NEAR("ouvert au milieu du boss", Window.OpenAt(Window.X, Window.Y, 0.35f), 1.f, 0.f);
	BS_NEAR("et jusqu'à son bord", Window.OpenAt(Window.X + Window.HalfWide, Window.Y, 0.35f), 1.f, 1.0e-3f);
	BS_NEAR("plein à une demi-largeur de là", Window.OpenAt(Window.X + 1.5f * Window.HalfWide, Window.Y, 0.35f), 0.f, 0.f);
	Foes[1].bReady = false;
	BS_TRUE("à moins de quatre mètres, ou frappé dans la seconde", Rank.VeilNearCm >= 400.f && Rank.VeilStruckS >= 0.5f);

	FBSCrowdVeil Veil;
	FBSCrowdFoe Body;
	const auto Run = [&Rank, &Veil, &Body](float Seconds, float Part, bool bReady, bool bFought = false)
	{
		Body.bReady = bReady;
		Body.bFought = bFought;
		for (float T = 0.f; T < Seconds; T += CT::Dt) { Rank.StepVeil(Veil, Part, Body, CT::Dt); }
		return Veil.Shown;
	};
	BS_NEAR("un simple passage devant lui ne change rien", Run(0.6f, Hidden, false), 0.f, 0.f);
	BS_NEAR("s'il reste, il s'efface en partie", Run(1.2f, Hidden, false), Rank.VeilMax, 1.0e-4f);
	BS_TRUE("jamais tout à fait : on voit toujours qui frappe", Rank.VeilMax <= 0.7f);
	BS_NEAR("en attendant il s'assombrit : ni fils clairs ni reflets devant le boss", Rank.VeiledRank(Rank.EliteRank, Veil, false), 1.f, 0.f);
	BS_NEAR("dès qu'il prépare un coup, il revient à moins d'effacement en un huitième de seconde", Run(0.14f, Hidden, true), Rank.VeilReady, 1.0e-4f);
	BS_NEAR("et il garde tout l'éclat d'un attaquant", Rank.VeiledRank(-1.f, Veil, true), -1.f, 0.f);
	BS_TRUE("un attaquant s'efface toujours moins que celui qui attend", Rank.VeilReady > 0.f && Rank.VeilReady <= Rank.VeilMax - 0.05f);
	BS_TRUE("à l'attaque, il garde plus de la moitié de son corps", Rank.VeilReady < 0.5f);
	Body.bNear = true;
	BS_NEAR("sous la main du joueur, celui qui attend s'ouvre un peu plus que l'attaquant", Run(1.5f, Hidden, false), Rank.VeilNear, 1.0e-4f);
	BS_TRUE("et moins que le fond de foule", Rank.VeilNear > Rank.VeilReady && Rank.VeilNear < Rank.VeilMax);
	Body.bNear = false;
	Run(0.5f, Hidden, true);
	BS_NEAR("dès que le joueur le frappe, il redevient plein en un huitième de seconde", Run(0.14f, Hidden, true, true), 0.f, 0.f);
	BS_NEAR("devant le boss, une attaque le découvre sans attendre", Run(Rank.VeilS + 0.02f, Hidden, true), Rank.VeilReady, 1.0e-4f);
	BS_NEAR("s'il s'écarte, il redevient plein", Run(Rank.VeilS + 0.02f, 0.f, false), 0.f, 0.f);
	BS_PASS;
}

BS_TEST(FBSLentSkinsTest, "BestSlayer.Crowd.Elites.RendentLeursMatieres")
{
	// Un maillage de deux matières ; « effacé », il en porte deux autres et le prêt tient les siennes
	struct FMesh { std::shared_ptr<int> Skin[2]; };
	using FLoan = TBSLentSkins<std::weak_ptr<FMesh>, std::shared_ptr<int>>;
	const auto Worn = [](const std::weak_ptr<FMesh>& Mesh, int32 Slot) -> const void* { return Mesh.expired() ? nullptr : Mesh.lock()->Skin[Slot].get(); };
	const auto Put = [](const std::weak_ptr<FMesh>& Mesh, int32 Slot, const std::shared_ptr<int>& Own) { Mesh.lock()->Skin[Slot] = Own; };
	const auto Wear = [](FLoan& Loan, const std::shared_ptr<FMesh>& Mesh)
	{
		for (int32 Slot = 0; Slot < 2; ++Slot)
		{
			const std::shared_ptr<int> Lent = std::make_shared<int>(10 + Slot);
			Loan.Lend(Mesh, Slot, Mesh->Skin[Slot], Lent.get());
			Mesh->Skin[Slot] = Lent;
		}
	};
	const std::shared_ptr<int> First = std::make_shared<int>(1), Second = std::make_shared<int>(2);
	std::shared_ptr<FMesh> Body = std::make_shared<FMesh>(FMesh{{First, Second}});
	FLoan Loan;
	Wear(Loan, Body);
	BS_TRUE("effacé : il porte une autre matière", Loan.IsLent() && Body->Skin[0] != First);
	Loan.GiveBack(Worn, Put);
	BS_TRUE("il retrouve les siennes, et plus rien ne les retient", Body->Skin[0] == First && Body->Skin[1] == Second && !Loan.IsLent() && First.use_count() == 2);
	// Il meurt effacé : la dissolution a déjà pris un emplacement, on ne le lui reprend pas
	Wear(Loan, Body);
	const std::shared_ptr<int> Ash = std::make_shared<int>(99);
	Body->Skin[0] = Ash;
	Loan.GiveBack(Worn, Put);
	BS_TRUE("la dissolution garde sa matière, le reste est rendu", Body->Skin[0] == Ash && Body->Skin[1] == Second && First.use_count() == 1);
	// On quitte le niveau pendant l'effacement : le corps n'est plus là, les matières partent avec lui
	Wear(Loan, Body);
	Body.reset();
	Loan.GiveBack(Worn, Put);
	BS_TRUE("niveau quitté : aucune matière ne reste en mémoire", !Loan.IsLent() && Second.use_count() == 1);
	BS_PASS;
}

BS_TEST(FBSCrowdEliteSizeTest, "BestSlayer.Crowd.Elites.TailleParType")
{
	namespace CT = BSCrowdTest;
	const FBSFlatJson& Enemies = CT::Json(TEXT("ennemis"));
	FBSEliteTables Tables;
	TArray<FString> Errors;
	BS_TRUE("tables", FBSEliteTables::Build(Enemies, Tables, Errors));
	// Hauteurs du jeu (tools/models.json), mètres ; plus petit boss : la Mère-Crachat, 4,79 m
	struct FTall { const TCHAR* Type; double Metres; };
	for (const FTall& One : {FTall{TEXT("faucheur"), 2.0}, FTall{TEXT("tank"), 2.13}, FTall{TEXT("petard"), 1.1}, FTall{TEXT("tireur"), 1.7}, FTall{TEXT("fissureur"), 1.2},
		FTall{TEXT("soigneur"), 2.86}, FTall{TEXT("volant"), 1.96}, FTall{TEXT("arpenteur"), 3.34}, FTall{TEXT("bourdon"), 2.58}, FTall{TEXT("glaneur"), 3.12}})
	{
		const double Grown = Tables.BodyScaleOf(Tables.ModsOf(One.Type));
		BS_TRUE("un Élite reste plus grand qu'un ennemi ordinaire", Grown >= 1.25);
		BS_TRUE("et toujours plus petit que le plus petit boss", One.Metres * Grown < 4.79 * 0.9);
	}
	BS_NEAR("les portées d'attaque des Élites ne bougent pas", static_cast<float>(Tables.Scale), 1.6f, 1.0e-4f);
	BS_PASS;
}

BS_TEST(FBSArmorPlatesTest, "BestSlayer.Crowd.Plaques.SurLeCorps")
{
	namespace CT = BSCrowdTest;
	const FBSFlatJson& Book = CT::Json(TEXT("plaques"));
	struct FTall { const TCHAR* Type; double Cm; };
	for (const FTall& One : {FTall{TEXT("faucheur"), 200.0}, FTall{TEXT("tank"), 213.0}, FTall{TEXT("petard"), 110.0}, FTall{TEXT("tireur"), 170.0}, FTall{TEXT("fissureur"), 120.0},
		FTall{TEXT("soigneur"), 286.0}, FTall{TEXT("volant"), 196.0}, FTall{TEXT("arpenteur"), 334.0}, FTall{TEXT("bourdon"), 258.0}, FTall{TEXT("glaneur"), 312.0}})
	{
		FBSArmorPlates Armor;
		BS_TRUE("chaque type qui peut devenir Élite a ses plaques", Armor.Load(Book, One.Type) && !Armor.Bone.IsEmpty() && Armor.Rest.Num() == 2 * FBSArmorPlates::PerSide);
		for (const FBSArmorPlate& Plate : Armor.Rest) { BS_TRUE("sur le buste : ni au-dessus de la tête, ni aux pieds", Plate.At.Z > 0.4 * One.Cm && Plate.At.Z + Armor.SizeCm < 0.85 * One.Cm); }
		int32 Most = 0;
		for (int32 Yaw = 0; Yaw < 360; Yaw += 10)
		{
			const double A = FMath::DegreesToRadians(static_cast<double>(Yaw));
			int32 Seen = 0;
			for (const FBSArmorPlate& Plate : Armor.Rest) { Seen += FVector::DotProduct(Plate.Out, FVector(FMath::Cos(A), FMath::Sin(A), 0.25).GetSafeNormal()) > 0.2 ? 1 : 0; }
			BS_TRUE("des plaques se voient d'où qu'on regarde", Seen >= 2);
			Most = FMath::Max(Most, Seen);
		}
		BS_TRUE("de face, les quatre", Most >= 4);
	}
	FBSArmorPlates None;
	BS_FALSE("type inconnu : aucune", None.Load(Book, TEXT("inconnu")) || None.Rest.Num() > 0);
	BS_PASS;
}

BS_TEST(FBSReservedColorsTest, "BestSlayer.Crowd.Couleurs.Reservees")
{
	namespace CT = BSCrowdTest;
	FBSDangerPalette Palette;
	TArray<FString> Errors;
	BS_TRUE("palette des dangers", BSVfxDanger::ReadPalette(CT::Json(TEXT("feedback")), Palette, Errors));
	// Les couleurs corrigées des boss (BSRecycleur, BSContremaitre) sont reconnues, donc traduites pour un joueur daltonien
	const FLinearColor Red = BSVfxMath::ToLinear(FBSRgb{1.f, 0.15f, 0.1f}), Fire = BSVfxMath::ToLinear(FBSRgb{1.f, 138.f / 255.f, 31.f / 255.f});
	const auto Moved = [](const FLinearColor& C) { const FLinearColor Now = BSVfxDanger::Seen(C); return FMath::Abs(Now.R - C.R) + FMath::Abs(Now.G - C.G) + FMath::Abs(Now.B - C.B); };
	BSVfxDanger::Set(Palette, EBSColorblindMode::Protanopia);
	BS_TRUE("le rouge du Recycleur est traduit", Moved(Red) > 0.05f);
	BS_TRUE("l'orange du Contremaître aussi", Moved(Fire) > 0.05f);
	BS_NEAR("servi comme linéaire, le même rouge échappait au mode daltonien", Moved(FLinearColor(1.f, 0.15f, 0.1f)), 0.f, 0.f);
	BSVfxDanger::Set(Palette, EBSColorblindMode::None);
	// Violet : la Faille seule ; l'aura de Brèche est d'ivoire et de grès
	for (const TCHAR* Key : {TEXT("aura.breche.color"), TEXT("aura.breche.core")})
	{
		FBSRgb Shown;
		BS_TRUE("couleur lue", BSVfxMath::ParseHex(CT::Json(TEXT("vfx")).TextOr(Key, FString()), Shown));
		BS_TRUE("l'aura de Brèche est chaude, sans violet", Shown.R >= Shown.G && Shown.G >= Shown.B && Shown.R - Shown.B < 0.43f);
	}
	BS_PASS;
}

#endif
