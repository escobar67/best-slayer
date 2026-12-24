// Débordement : l'arène construite depuis arena_debordement.json (murs, Brèches, fosse, Fanaux) et sa circulation.
// Cloud : bash unreal/tools/cloud-tests/run.sh pvp

#include "../../Tests/BSTestMacros.h"

#if defined(BS_CLOUD_TESTS) || WITH_DEV_AUTOMATION_TESTS

#include "BSPvpTestData.h"
#include "PvP/BSDebordementLayout.h"

#if defined(BS_CLOUD_TESTS)
#include "Arena/BSFonderieKit.h"
#include "BSFonderieFixture.h"
#include "BSPvpMatchUtil.h"
#include "Waves/BSWaveSchedule.h"
#endif

BS_TEST(FBSDebordementLayoutTest, "BestSlayer.PvP.Arene")
{
	const FBSDebordementConfig Deb = BSPvpTestData::Debordement();
	const FBSDebordementLayout L = FBSDebordementLayout::Build(BSPvpTestData::Arena(), Deb, 6);
	BS_EQ("deux passages du mur, deux entrées de la fosse", L.Gates.Num(), 4);
	BS_EQ("quatre socles", L.Plinths.Num(), 4);
	BS_EQ("seize îlots", L.Islands.Num(), 16);
	BS_EQ("quatre braseros", L.PitFires.Num(), 4);
	int32 Barriers = 0, FanalParts = 0;
	for (const FBSPvpCollider& C : L.Colliders) { Barriers += C.Barrier >= 0 ? 1 : 0; FanalParts += C.Fanal >= 0 ? 1 : 0; }
	BS_EQ("une collision par passage", Barriers, 4);
	BS_EQ("cylindre et trois étriers par Fanal", FanalParts, 8);

	const FVector2D Red(-25.0, 0.0), Blue(25.0, 0.0), Pit(0.0, 0.0);
	BS_FALSE("fermé : le rouge ne passe pas", L.IsReachable(Red, Blue, 0.45f, false));
	BS_FALSE("fermé : la fosse est close", L.IsReachable(Red, Pit, 0.45f, false));
	BS_TRUE("ouvert : le rouge passe", L.IsReachable(Red, Blue, 0.45f, true));
	BS_TRUE("ouvert : la fosse s'ouvre", L.IsReachable(Blue, Pit, 0.45f, true));
	for (const float Z : L.Paths.GapsZ) { BS_TRUE("chaque Brèche laisse 1,5 m", L.Clearance(FVector2D(0.0, Z), true) >= 1.5f); }
	for (const EBSPvpTeam Team : {EBSPvpTeam::Rouge, EBSPvpTeam::Bleu})
	{
		for (const FVector2D& P : BSDebordementRules::SpawnPoints(Team, 2, Deb)) { BS_TRUE("départ libre", L.Clearance(P, false) > 1.f); }
	}
	// Miroir : les deux moitiés se valent
	for (double X = 1.5; X < 39.0; X += 2.3)
	{
		for (double Z = -38.0; Z < 39.0; Z += 2.3)
		{
			BS_NEAR("miroir", L.Clearance(FVector2D(X, Z), false), L.Clearance(FVector2D(-X, Z), false), 0.03);
		}
	}
	// Bannières : chaque moitié montre son équipe, sauf au linteau des Brèches (la moitié d'en face)
	int32 Gate = 0;
	for (const FBSPvpBanner& B : L.Banners)
	{
		BS_NEAR("normale unitaire", B.Normal.Size(), 1.0, 0.001);
		if (FMath::Abs(static_cast<float>(B.Top.X)) < 1.f)
		{
			++Gate;
			BS_TRUE("annonce l'adversaire", (B.Normal.X < 0.0) == (B.Team == EBSPvpTeam::Bleu));
			continue;
		}
		BS_TRUE("équipe de la moitié", (B.Top.X < 0.0) == (B.Team == EBSPvpTeam::Rouge));
	}
	BS_EQ("deux par passage du mur", Gate, 4);
	for (const FBSPvpPart& P : L.Parts)
	{
		BS_TRUE("rien n'encombre la cour hors murs", P.Center.Y > -0.5 && P.Center.Y < 13.5);
	}
	BS_PASS;
}

BS_TEST(FBSPvpGateAnimTest, "BestSlayer.PvP.Herses")
{
	const FBSPvpArenaLook Look = FBSDebordementLayout::Build(BSPvpTestData::Arena(), BSPvpTestData::Debordement(), 6).Look;
	FBSPvpGateAnimator A;
	A.Set(false, false);
	A.Tick(0.1f);
	BS_NEAR("fermée", A.Drop(), 0.0, 0.0001);
	BS_TRUE("brume visible", A.Curtain(Look) > 0.05f);
	A.Set(false, true);
	float Top = 0.f;
	for (int32 i = 0; i < 120; ++i) { A.Tick(1.f / 60.f); Top = FMath::Max(Top, A.Glow(Look)); }
	BS_NEAR("l'annonce monte à son plein", Top, Look.GlowWarn, 0.02);
	A.Set(true, false);
	A.Tick(0.3f);
	BS_TRUE("la herse part lentement", A.Drop() > 0.f && A.Drop() < 0.3f);
	for (int32 i = 0; i < 60; ++i) { A.Tick(1.f / 60.f); }
	BS_NEAR("au sol en une seconde environ", A.Drop(), 1.0, 0.0001);
	BS_NEAR("plus de rideau", A.Curtain(Look), 0.0, 0.0);
	BS_PASS;
}

#if defined(BS_CLOUD_TESTS)

BS_TEST(FBSPvpCalmTest, "BestSlayer.PvP.FeuxPresDesFanaux")
{
	// Vrai décor de la grande cour : ce que l'acteur retire autour des Fanaux
	const FBSDebordementLayout L = FBSDebordementLayout::Build(BSPvpTestData::Arena(), BSPvpTestData::Debordement(), 6);
	BS_NEAR("rayon sans vapeur lu dans les données", L.Look.SteamClearM, 48.0, 0.001);
	FBSFonderieKit Kit;
	FBSFonderieKit::Build(BSFonderieFixture::MakeCourt(), true, Kit);
	int32 Cut[2] = {0, 0};
	int32 Left[2] = {0, 0};
	for (const FBSFonderiePlacement& P : Kit.Placements)
	{
		const FString Module(P.Module);
		const int32 Which = Module == TEXT("vapeur") ? 0 : (Module == TEXT("flamme") ? 1 : -1);
		const bool bQuiet = L.Quiets(Module, P.Location);
		if (Which < 0)
		{
			BS_TRUE("le reste du décor ne bouge pas", !bQuiet || Module == TEXT("escarbilles"));
			continue;
		}
		++(bQuiet ? Cut : Left)[Which];
		for (const double Side : {-1.0, 1.0})
		{
			const FVector Off = P.Location - BSArenaSpace::ToUnreal(FVector(31.8 * Side, 0, 0));
			const double Dist = FVector2D(Off.X, Off.Y).Size() / 100.0;
			BS_TRUE("rien ne brûle ni ne fume près d'un Fanal", bQuiet || Dist >= (Which == 0 ? 48.0 : 34.0));
		}
	}
	std::printf("        vapeur : %d coupées, %d gardées ; flammes : %d coupées, %d gardées\n", Cut[0], Left[0], Cut[1], Left[1]);
	BS_TRUE("la vapeur se coupe", Cut[0] > 0);
	BS_PASS;
}

BS_TEST(FBSPvpXpScaleTest, "BestSlayer.PvP.XpParEquipe")
{
	const FBSWaveTables& Waves = BSPvpMatchUtil::Setup(700.f).Waves;
	BS_NEAR("seul", BSWaveSchedule::XpScale(1.0, 1, Waves), 1.0, 1e-6);
	BS_NEAR("à deux, 1 / 1,6", BSWaveSchedule::XpScale(1.0, 2, Waves), 0.625, 1e-6);
	BS_PASS;
}

#endif

#endif
