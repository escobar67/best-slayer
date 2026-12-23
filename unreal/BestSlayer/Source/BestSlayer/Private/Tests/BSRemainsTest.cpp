// Dépouilles des boss (Presentation/) : morceaux, chaîne, extinction, effets, sur les vraies données de bosses.json.
// Cloud : unreal/tools/cloud-tests/run.sh depouilles.

#include "BSTestMacros.h"
#include "BSVfxTestData.h"
#include "Presentation/BSRemains.h"

namespace BSRemainsTestKit
{
	bool Shatter(const TCHAR* Boss, FBSVfxSheet& Out)
	{
		FBSFlatJson Json;
		if (!BSVfxTestData::Load(TEXT("bosses.json"), Json))
		{
			return false;
		}
		const FString Row = FString(Boss) + TEXT(".model.shatter");
		Out.Take(Json, Row, Row);
		return Out.Json.Has(TEXT("at_s"));
	}
}

BS_TEST(FBSRemainsPieceTest, "BestSlayer.Presentation.Remains.PiecesLieFlat")
{
	FBSFlatJson Boxes;
	BS_TRUE("boîtes", BSVfxTestData::LoadRemains(Boxes));
	for (const TCHAR* Boss : {TEXT("astrarique"), TEXT("grand_recycleur")})
	{
		FBSVfxSheet Cfg;
		BS_TRUE("données", BSRemainsTestKit::Shatter(Boss, Cfg));
		const int32 Count = Cfg.Json.ArrayNum(TEXT("pieces"));
		BS_TRUE("des morceaux", Count >= 4);
		for (int32 I = 0; I < Count; ++I)
		{
			FBSRemainBox Box;
			BS_TRUE("chaque morceau a sa boîte", Box.Load(Boxes, Boss, Cfg.Json.TextOr(FBSFlatJson::Key(TEXT("pieces"), I), FString())));
			FBSRemainPiece P;
			P.Half = Box.Half * 2.0;
			P.Center = Box.Center * 2.0;
			P.Axis = FVector(BSVfxMath::Hash(I, 6) - 0.5f, BSVfxMath::Hash(I, 7) - 0.5f, BSVfxMath::Hash(I, 8) - 0.5f).GetSafeNormal();
			P.Spin = 8.f;
			P.Velocity = BSRemains::LaunchVelocity(P.Center - FVector(0, 0, 300), 31 + 7 * I, FVector2D(3.0, 7.5), FVector2D(3.5, 8.0));
			int32 Hits = 0;
			int32 Frames = 0;
			bool bUnder = false;
			for (; Frames < 600 && !P.bRest; ++Frames)
			{
				Hits += P.Step(1.f / 60.f, 1600.f, 0.0, 0.32f, 0.55f) ? 1 : 0;
				bUnder = bUnder || P.Center.Z < P.HalfHeight() - 0.5;
			}
			BS_TRUE("il se pose", P.bRest && Frames > 20);
			BS_EQ("un seul fracas", Hits, 1);
			BS_FALSE("jamais sous le sol", bUnder);
			BS_NEAR("couché sur sa face la plus large", P.HalfHeight(), FMath::Min(P.Half.X, FMath::Min(P.Half.Y, P.Half.Z)), 1.5);
		}
	}
	const FVector Way = BSRemains::LaunchVelocity(FVector(100, 0, 50), 3, FVector2D(3.0, 7.0), FVector2D(3.0, 7.0));
	BS_TRUE("vers l'extérieur et vers le haut", Way.X > 200.0 && Way.Z >= 300.0 && Way.Z <= 700.0);

	FBSRemainPiece Body;
	Body.bBody = true;
	Body.Half = FVector(30, 30, 100);
	Body.Center = FVector(0, 0, 400);
	Body.Velocity = FVector(0, 0, 150);
	for (int32 I = 0; I < 400; ++I) { Body.Step(1.f / 60.f, 1600.f, 0.0, 0.32f, 0.55f); }
	BS_TRUE("le corps tombe droit", Body.bRest);
	BS_NEAR("à sa hauteur", Body.Center.Z, 100.0, 0.5);

	// Même chute à 30 et à 120 images par seconde
	FBSRemainPiece Slow = Body, Fast = Body;
	Slow.bRest = Fast.bRest = Slow.bLanded = Fast.bLanded = false;
	Slow.Center = Fast.Center = FVector(0, 0, 500);
	for (int32 I = 0; I < 12; ++I) { Slow.Step(1.f / 30.f, 1600.f, 0.0, 0.3f, 0.5f); }
	for (int32 I = 0; I < 48; ++I) { Fast.Step(1.f / 120.f, 1600.f, 0.0, 0.3f, 0.5f); }
	BS_NEAR("indépendante du nombre d'images", Slow.Center.Z, Fast.Center.Z, 1.0);
	BS_PASS;
}

BS_TEST(FBSRemainsRopeTest, "BestSlayer.Presentation.Remains.ChainLiesOnTheFloor")
{
	FBSVfxSheet All, Cfg;
	BS_TRUE("données", BSRemainsTestKit::Shatter(TEXT("contremaitre"), All));
	Cfg.Take(All.Json, TEXT("chain_ground"), TEXT("chain_ground"));
	TArray<FVector> Joints;
	for (int32 I = 0; I < 6; ++I) { Joints.Add(FVector(0, 0, 400 - 60 * I)); }
	FBSRemainRope Rope;
	Rope.Start(Joints, Cfg);
	FVector Hand = Joints[0];
	for (int32 I = 0; I < 600; ++I)
	{
		Hand = FVector(0, FMath::Min(I, 120), FMath::Max(400.0 - 4.0 * I, 40.0));
		Rope.Step(Hand, 1.f / 60.f, 0.0);
	}
	for (int32 I = 1; I < Rope.Points.Num(); ++I)
	{
		BS_TRUE("posée, jamais dessous", Rope.Points[I].Z > 7.0 && Rope.Points[I].Z < 45.0);
		BS_NEAR("maillons d'une longueur fixe", (Rope.Points[I] - Rope.Points[I - 1]).Size(), 60.0, 4.0);
	}
	const FVector Last = Rope.Points.Last();
	for (int32 I = 0; I < 60; ++I) { Rope.Step(Hand, 1.f / 60.f, 0.0); }
	BS_TRUE("elle ne rampe pas", (Rope.Points.Last() - Last).Size() < 3.0);
	BS_PASS;
}

BS_TEST(FBSRemainsGripTest, "BestSlayer.Presentation.Remains.ChainStaysInTheHand")
{
	// Clip « death » du Contremaître : la main tombe de 5,8 m à 1,2 m en tournant. La chaîne part de l'os de la main ;
	// partir du maillon que la corde vient de poser la laissait pendue en l'air.
	FBSVfxSheet All, Cfg;
	BS_TRUE("données", BSRemainsTestKit::Shatter(TEXT("contremaitre"), All));
	Cfg.Take(All.Json, TEXT("chain_ground"), TEXT("chain_ground"));
	const auto HandAt = [](float K)
	{
		FBSRopeGrip::FHolder H;
		const float Turn = FMath::DegreesToRadians(110.f * K);
		H.At = FVector(150.0 * K, 0, FMath::Lerp(580.f, 120.f, K));
		H.X = FVector(FMath::Cos(Turn), 0, FMath::Sin(Turn));
		H.Z = FVector(-FMath::Sin(Turn), 0, FMath::Cos(Turn));
		return H;
	};
	TArray<FVector> Joints;
	for (int32 I = 0; I < 6; ++I) { Joints.Add(HandAt(0.f).At + FVector(20, 0, -30 - 50 * I)); }
	FBSRopeGrip Grip;
	Grip.Take(HandAt(0.f), Joints[0]);
	FBSRemainRope Rope;
	Rope.Start(Joints, Cfg);
	const double Arm = (Joints[0] - HandAt(0.f).At).Size();
	double Worst = 0.0;
	for (int32 I = 0; I < 300; ++I)
	{
		const FBSRopeGrip::FHolder Hand = HandAt(FMath::Min(static_cast<float>(I) / 100.f, 1.f));
		Rope.Step(Grip.Where(Hand), 1.f / 60.f, 0.0);
		Worst = FMath::Max(Worst, FMath::Abs((Rope.Points[0] - Hand.At).Size() - Arm));
	}
	BS_TRUE("premier maillon à moins de 5 cm du poing", Worst < 5.0);
	BS_TRUE("bout de la chaîne au sol", Rope.Points.Last().Z < 15.0);
	BS_PASS;
}

BS_TEST(FBSRemainsPuddleTest, "BestSlayer.Presentation.Remains.PuddleSpreads")
{
	FBSVfxCrater C;
	C.RadiusCm = 300.f;
	BS_NEAR("un impact marque d'un coup", C.Radius(), 300.f, 0.01f);
	C.GrowS = 2.2f;
	BS_TRUE("la flaque part petite", C.Radius() < 60.f);
	C.Age = 1.1f;
	BS_TRUE("elle s'étale", C.Radius() > 200.f && C.Radius() < 300.f);
	C.Age = 3.f;
	BS_NEAR("puis reste", C.Radius(), 300.f, 0.01f);
	BS_PASS;
}

BS_TEST(FBSRemainsFxTest, "BestSlayer.Presentation.Remains.LightsAndSmoke")
{
	BS_NEAR("avant la coupure", BSRemains::LightLevel(-0.1f, 3, 0.7f, 0.5f), 1.f, 0.001f);
	BS_NEAR("première coupure", BSRemains::LightLevel(0.01f, 3, 0.7f, 0.5f), 0.f, 0.001f);
	BS_NEAR("rallumage plus faible", BSRemains::LightLevel(0.15f, 3, 0.7f, 0.5f), 0.75f, 0.001f);
	BS_NEAR("éteint", BSRemains::LightLevel(1.3f, 3, 0.7f, 0.5f), 0.f, 0.001f);

	FBSVfxSources Src;
	FBSVfxConfig C;
	TArray<FString> Errors;
	BS_TRUE("effets", BSVfxTestData::LoadAll(Src) && C.Load(Src, Errors));
	const auto Runs = [&C](const auto& Emit)
	{
		FBSVfxSim S;
		S.Budget = C.Budget;
		Emit(S);
		S.Step(0.05f);
		return !S.IsEmpty();
	};
	const FVector Feet(0, 0, 0);
	FBSVfxSheet Toad, Scrap, Robot, Star;
	BS_TRUE("données", BSRemainsTestKit::Shatter(TEXT("mere_crachat"), Toad) && BSRemainsTestKit::Shatter(TEXT("grand_recycleur"), Scrap)
		&& BSRemainsTestKit::Shatter(TEXT("contremaitre"), Robot) && BSRemainsTestKit::Shatter(TEXT("astrarique"), Star));
	BS_TRUE("ventre", Runs([&](FBSVfxSim& S) { BSRemains::Splash(S, C, Toad, FVector(0, 0, 150), Feet, 13.f); }));
	BS_TRUE("cratère", Runs([&](FBSVfxSim& S) { BSRemains::Crash(S, C, Scrap, Feet, 13.f); }));
	BS_TRUE("moignon", Runs([&](FBSVfxSim& S) { BSRemains::Puff(S, C, Scrap, TEXT("smoke.2"), FVector(0, 0, 300), 0.2f); }));
	BS_TRUE("surchauffe", Runs([&](FBSVfxSim& S) { BSRemains::Puff(S, C, Robot, TEXT("smoke.0"), FVector(0, 0, 300), 0.2f); }));
	BS_TRUE("arrachement", Runs([&](FBSVfxSim& S) { BSRemains::Tear(S, C, C.SignatureOf(TEXT("grand_recycleur")), FVector(0, 0, 300), FVector(1, 0, 0)); }));
	BS_TRUE("fracas", Runs([&](FBSVfxSim& S) { BSRemains::Thud(S, C, C.SignatureOf(TEXT("astrarique")), Feet, 200.f); }));
	BS_TRUE("voile", Runs([&](FBSVfxSim& S) { BSRemains::Veil(S, C, Star, Feet, 4); }));
	BS_EQ("aucun réglage absent", Toad.Missing.Num() + Scrap.Missing.Num() + Robot.Missing.Num() + Star.Missing.Num(), 0);
	BS_PASS;
}
