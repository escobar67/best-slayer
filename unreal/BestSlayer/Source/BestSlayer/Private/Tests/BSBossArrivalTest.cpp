// Arrivée des boss (Presentation/) : déroulé, porte de forge, effets, sur les vraies données de bosses.json.
// Cloud : unreal/tools/cloud-tests/run.sh arrivee_boss.

#include "BSTestMacros.h"
#include "BSVfxTestData.h"
#include "Presentation/BSArrivalFx.h"
#include "Presentation/BSBossArrival.h"
#include "Presentation/BSForgeDoorModel.h"
#include "Presentation/BSScrapPlan.h"

namespace BSBossArrivalTestKit
{
	constexpr float ArrivalFrame = 1.f / 60.f;

	bool Sheet(const TCHAR* Boss, FBSVfxSheet& Arrival, float& IntroS)
	{
		FBSFlatJson Json;
		if (!BSVfxTestData::Load(TEXT("bosses.json"), Json))
		{
			return false;
		}
		Arrival.Take(Json, FString(Boss) + TEXT(".arrival"), FString(Boss) + TEXT(".arrival"));
		IntroS = Json.NumberOr(FString(Boss) + TEXT(".intro_time"), 0.f);
		return IntroS > 0.f;
	}

	FBSArrivalPlace Place()
	{
		FBSArrivalPlace P;
		P.Spot = FVector(0, 750, 0);
		P.Hero = FVector(300, 2600, 0);
		P.bHero = true;
		P.bDoor = true;
		P.Sill = FVector(0, 0, 0);
		P.Out = FVector(0, 1, 0);
		return P;
	}

	/** Vingt et un morceaux tout autour du boss, dont trois épaves. */
	FBSArrivalPlace ScrapPlace()
	{
		FBSArrivalPlace P = Place();
		P.Spot = FVector(0, 0, 0);
		for (int32 I = 0; I < 21; ++I)
		{
			const double A = static_cast<double>(I) * 2.4;
			FBSScrapHome H;
			H.At = FVector(FMath::Cos(A), FMath::Sin(A), 0.0) * (600.0 + 70.0 * static_cast<double>(I));
			H.bBig = I % 7 == 0;
			P.Scraps.Add(H);
		}
		return P;
	}

	struct FRun
	{
		TArray<FBSArrivalEvent> Events;
		TArray<float> Times;
		/** Plus grand saut du modèle entre deux images, à terre comme en l'air (cm). */
		double MaxJump = 0.0;
		bool bFinite = true;

		int32 Count(EBSArrivalBeat Kind) const
		{
			int32 N = 0;
			for (const FBSArrivalEvent& E : Events) { N += E.Kind == Kind ? 1 : 0; }
			return N;
		}
		float First(EBSArrivalBeat Kind) const
		{
			for (int32 I = 0; I < Events.Num(); ++I) { if (Events[I].Kind == Kind) { return Times[I]; } }
			return -1.f;
		}
		int32 Sounds(const TCHAR* Name) const
		{
			int32 N = 0;
			for (const FBSArrivalEvent& E : Events) { N += E.Kind == EBSArrivalBeat::Sound && E.Sound == Name ? 1 : 0; }
			return N;
		}
	};

	FRun Play(FBSBossArrival& A)
	{
		FRun R;
		FVector Last = A.Pose(90.f).Feet;
		for (int32 I = 0; I < 1200 && !A.IsDone(); ++I)
		{
			const int32 Before = R.Events.Num();
			A.Step(ArrivalFrame, R.Events);
			for (int32 K = Before; K < R.Events.Num(); ++K) { R.Times.Add(A.GetTime()); }
			const FBSArrivalPose P = A.Pose(90.f);
			FVector Aim(0, 0, 0);
			A.Focus(Aim);
			R.MaxJump = FMath::Max(R.MaxJump, (P.Feet - Last).Size());
			R.bFinite = R.bFinite && P.YawDeg == P.YawDeg && P.Feet.Size() < 1.0e5 && Aim.Size() < 1.0e5 && P.ScaleUp > 0.5f && P.ScaleUp < 1.5f;
			Last = P.Feet;
		}
		return R;
	}

	bool Finite(const FBSVfxMesh& M)
	{
		for (const FVector& V : M.Vertices) { if (!(V.Size() < 1.0e6)) { return false; } }
		for (const FLinearColor& C : M.Colors) { if (!(C.A >= 0.f && C.A < 10.f && C.R >= 0.f)) { return false; } }
		return M.Vertices.Num() == M.Colors.Num() && M.Vertices.Num() == M.UVs.Num() && M.Triangles.Num() % 3 == 0;
	}
}

BS_TEST(FBSBossArrivalDoorTest, "BestSlayer.Presentation.BossArrival.Door")
{
	using namespace BSBossArrivalTestKit;
	FBSVfxSheet Cfg;
	float Intro = 0.f;
	BS_TRUE("données", Sheet(TEXT("contremaitre"), Cfg, Intro));
	FBSBossArrival A;
	A.Setup(Cfg, Intro, Place(), false);
	BS_TRUE("style", A.GetStyle() == EBSArrivalStyle::Door);
	BS_TRUE("derrière la porte", A.Pose(90.f).Feet.Y < -600.0);
	const FRun R = Play(A);
	BS_EQ("coups avant l'arrachement", R.Count(EBSArrivalBeat::DoorStrike), 2);
	BS_EQ("un arrachement", R.Count(EBSArrivalBeat::DoorBurst), 1);
	BS_EQ("une chute", R.Count(EBSArrivalBeat::DoorLand), 1);
	BS_EQ("la lumière retombe", R.Count(EBSArrivalBeat::DoorSettle), 1);
	BS_NEAR("arrachement à l'heure du dernier coup", R.First(EBSArrivalBeat::DoorBurst), 2.9f, 0.02f);
	BS_NEAR("le battant tombe après", R.First(EBSArrivalBeat::DoorLand), 3.6f, 0.02f);
	BS_EQ("quatre pas", R.Sounds(TEXT("bos_contremaitre_step")), 4);
	BS_EQ("un cri", R.Sounds(TEXT("bos_contremaitre_intro")), 1);
	BS_TRUE("pas de téléportation", R.MaxJump < 60.0);
	BS_TRUE("valeurs saines", R.bFinite);
	BS_TRUE("fini à sa place", (A.Pose(90.f).Feet - Place().Spot).Size() < 1.0);
	BS_TRUE("carte avant la fin", A.RevealS() < Intro);

	// Cour des Astres Morts : 15,7 m de sortie, terrasse à 80 cm jusqu'à 12 m, ses marches, puis la cour
	FBSArrivalPlace Long = Place();
	Long.Sill.Z = 80.0;
	Long.Spot = FVector(0, 1570, 0);
	Long.Path = {FVector2D(0, 80), FVector2D(1200, 80), FVector2D(1310, 0), FVector2D(1570, 0)};
	Long.WalkScale = (15.7f + 3.f) / (7.5f + 3.f);
	A.Setup(Cfg, Intro, Long, false);
	double Sunk = 0.0, Fastest = 0.0;
	FRun Walk;
	FVector Was = A.Pose(90.f).Feet;
	while (!A.IsDone())
	{
		A.Step(ArrivalFrame, Walk.Events);
		const FVector Now = A.Pose(90.f).Feet;
		if (Now.Y < 1200.0) { Sunk = FMath::Max(Sunk, 80.0 - Now.Z); }
		if (Was.Y > 0.0) { Fastest = FMath::Max(Fastest, (Now - Was).Size()); }   // dehors : avant, il jaillit à travers la porte
		Was = Now;
	}
	BS_TRUE("les pieds restent sur la terrasse", Sunk < 0.5);
	BS_TRUE("il finit à sa place", (Was - Long.Spot).Size() < 1.0);
	BS_EQ("plus de pas sur une plus longue sortie", Walk.Sounds(TEXT("bos_contremaitre_step")), 7);
	BS_TRUE("sans téléportation, moins de 15 m/s au plus vif", Fastest < 25.0);
	std::printf("sortie longue : %.1f m/s au plus vif\n", Fastest * 0.6);
	TArray<FVector2D> Path;
	BSBossArrival::AddPathPoint(Path, 0.0, 80.0);
	BSBossArrival::AddPathPoint(Path, 40.0, 140.0);   // un débris sur l'axe
	BSBossArrival::AddPathPoint(Path, 80.0, 82.0);
	BSBossArrival::AddPathPoint(Path, 120.0, 0.0);
	BS_EQ("un objet posé sur le trajet ne soulève pas le boss", Path.Num(), 3);
	BS_NEAR("le sol continue sous l'objet", BSBossArrival::PathHeight(Path, 40.0), 81.0, 0.01);
	BS_TRUE("la carte attend la fin de la marche", A.RevealS() > 5.8f && A.RevealS() < Intro);

	FBSArrivalPlace NoDoor = Place();
	NoDoor.bDoor = false;
	A.Setup(Cfg, Intro, NoDoor, false);
	BS_TRUE("sans porte : pas de mise en scène", A.GetStyle() == EBSArrivalStyle::None && A.IsDone());

	FBSFlatJson Feel;
	FBSVfxSheet Risen;
	BS_TRUE("données", BSVfxTestData::Load(TEXT("feedback.json"), Feel));
	Risen.Take(Feel, TEXT("boss_arrival"), TEXT("boss_arrival"));
	NoDoor.bGround = true;
	NoDoor.DepthCm = 1000.f;
	NoDoor.RoarSound = TEXT("bos_contremaitre_intro");
	A.Setup(Risen, Intro, NoDoor, false);
	BS_TRUE("sans porte : sortie de terre", A.GetStyle() == EBSArrivalStyle::Ground);
	BS_NEAR("enfoui de toute sa hauteur", A.Pose(90.f).Feet.Z, -1000.0, 0.01);
	const FRun Up = Play(A);
	BS_EQ("le sol cède une fois", Up.Count(EBSArrivalBeat::GroundBreak), 1);
	BS_TRUE("le sol enfle avant", Up.Count(EBSArrivalBeat::GroundPulse) >= 5);
	BS_EQ("un cri", Up.Sounds(TEXT("bos_contremaitre_intro")), 1);
	BS_NEAR("carte quand le sol cède", A.RevealS(), Up.First(EBSArrivalBeat::GroundBreak), 0.02f);
	BS_TRUE("debout à sa place", Up.bFinite && Up.MaxJump < 60.0 && (A.Pose(90.f).Feet - Place().Spot).Size() < 1.0);
	BS_EQ("aucun réglage absent", A.GetConfig().Missing.Num(), 0);

	FBSArrivalPlace Broken = Place();
	Broken.bDoorBroken = true;
	A.Setup(Cfg, Intro, Broken, false);
	const FRun Again = Play(A);
	BS_EQ("porte déjà ouverte : aucun coup", Again.Count(EBSArrivalBeat::DoorStrike) + Again.Count(EBSArrivalBeat::DoorBurst), 0);
	BS_TRUE("carte plus tôt", A.RevealS() < 5.f);
	BS_EQ("aucun réglage absent", Cfg.Missing.Num() + A.GetConfig().Missing.Num(), 0);
	BS_PASS;
}

BS_TEST(FBSBossArrivalLeapTest, "BestSlayer.Presentation.BossArrival.Leap")
{
	using namespace BSBossArrivalTestKit;
	FBSVfxSheet Cfg;
	float Intro = 0.f;
	BS_TRUE("données", Sheet(TEXT("mere_crachat"), Cfg, Intro));
	FBSBossArrival A;
	A.Setup(Cfg, Intro, Place(), false);
	BS_FALSE("caché avant le saut", A.Pose(90.f).bVisible);
	TArray<FBSArrivalEvent> Early;
	double Top = 0.0;
	while (A.GetTime() < 2.19f)
	{
		A.Step(ArrivalFrame, Early);
		Top = FMath::Max(Top, A.Pose(0.f).Feet.Z);
	}
	BS_TRUE("monte haut", Top > 2000.0);
	A.Setup(Cfg, Intro, Place(), false);
	const FRun R = Play(A);
	BS_EQ("un souffle", R.Count(EBSArrivalBeat::Gust), 1);
	BS_EQ("un impact", R.Count(EBSArrivalBeat::Impact), 1);
	BS_TRUE("souffle avant impact", R.First(EBSArrivalBeat::Gust) < R.First(EBSArrivalBeat::Impact));
	BS_NEAR("impact à l'heure", R.First(EBSArrivalBeat::Impact), 2.2f, 0.02f);
	BS_EQ("secousses : impact, deux répliques, cri", R.Count(EBSArrivalBeat::Shake), 4);
	BS_TRUE("valeurs saines", R.bFinite);
	BS_NEAR("aucun écrasement à la fin", A.Pose(90.f).ScaleUp, 1.f, 0.001f);
	BS_EQ("aucun réglage absent", A.GetConfig().Missing.Num(), 0);
	BS_PASS;
}

BS_TEST(FBSBossArrivalRiftTest, "BestSlayer.Presentation.BossArrival.Rift")
{
	using namespace BSBossArrivalTestKit;
	FBSVfxSheet Cfg;
	float Intro = 0.f;
	BS_TRUE("données", Sheet(TEXT("astrarique"), Cfg, Intro));
	BS_NEAR("fermée au départ", BSBossArrival::Opening(0.f, Cfg), 0.f, 1.0e-6f);
	BS_NEAR("fente", BSBossArrival::Opening(0.4f, Cfg), 0.08f, 0.001f);
	BS_NEAR("grande ouverte", BSBossArrival::Opening(3.f, Cfg), 1.f, 0.001f);
	BS_NEAR("refermée", BSBossArrival::Opening(5.f, Cfg), 0.f, 0.001f);
	FBSBossArrival A;
	A.Setup(Cfg, Intro, Place(), true);
	BS_FALSE("caché tant que la Faille s'ouvre", A.Pose(0.f).bVisible);
	BS_TRUE("la Faille est derrière le boss", FVector::DotProduct(A.RiftFoot() - Place().Spot, Place().Hero - Place().Spot) < 0.0);
	const FRun R = Play(A);
	BS_EQ("une sortie", R.Count(EBSArrivalBeat::Emerge), 1);
	BS_TRUE("le sol tremble de plus en plus", R.Count(EBSArrivalBeat::Tremor) >= 4);
	BS_EQ("le boss pousse lui-même son cri", R.Sounds(TEXT("bos_astrarique_intro")), 0);
	BS_TRUE("valeurs saines", R.bFinite);
	BS_EQ("aucun réglage absent", A.GetConfig().Missing.Num() + Cfg.Missing.Num(), 0);
	BS_PASS;
}

BS_TEST(FBSBossArrivalAssembleTest, "BestSlayer.Presentation.BossArrival.Assemble")
{
	using namespace BSBossArrivalTestKit;
	FBSVfxSheet Cfg;
	float Intro = 0.f;
	BS_TRUE("données", Sheet(TEXT("grand_recycleur"), Cfg, Intro));
	FBSBossArrival A;
	A.Setup(Cfg, Intro, ScrapPlace(), false);
	BS_TRUE("style", A.GetStyle() == EBSArrivalStyle::Assemble);
	const FBSAssembleModel& B = A.GetBuild();
	BS_EQ("seize pièces", B.PartNum(), 16);
	BS_FALSE("corps absent au départ", A.Pose(90.f).bVisible);
	BS_TRUE("le premier morceau vient de face", FVector::DotProduct(B.DirOf(0), FVector(1, 0, 0)) > 0.8);
	double Jump = 0.0, Top = 0.0;
	int32 Before = 0;
	bool bGrows = true;
	for (int32 I = 0; I < B.PieceNum(); ++I)
	{
		FVector Last = B.Pose(I, 0.f).At;
		for (float T = 0.f; T < B.JoinTime(); T += ArrivalFrame)
		{
			const FBSScrapPose P = B.Pose(I, T);
			Jump = FMath::Max(Jump, (P.At - Last).Size());
			Top = FMath::Max(Top, P.At.Z);
			Last = P.At;
		}
		BS_FALSE("fondu dans le corps complet", B.Pose(I, B.JoinTime() + 1.f).bVisible);
	}
	for (float T = 0.f; T < B.JoinTime(); T += ArrivalFrame)
	{
		bGrows = bGrows && B.Built(T) >= Before;
		Before = B.Built(T);
	}
	BS_TRUE("vol continu", Jump < 120.0);
	BS_TRUE("vol haut", Top > 500.0);
	BS_TRUE("le corps ne perd jamais de pièce", bGrows);
	BS_EQ("complet à la jonction", B.Built(B.JoinTime()), 16);
	BS_NEAR("pièce posée", B.Part(0, B.JoinTime() + 1.f).Drop, 0.f, 0.001f);
	BS_NEAR("pièce refroidie", B.Part(0, B.JoinTime() + 1.f).Heat, 0.f, 0.001f);
	FVector Eye(0, 0, 0);
	BS_FALSE("pas de gros plan avant la jonction", B.SawShot(B.JoinTime() - 0.1f, FVector(0, 0, 350), Eye));
	BS_TRUE("gros plan devant", B.SawShot(B.JoinTime() + 0.1f, FVector(0, 0, 350), Eye) && Eye.X > 300.0);
	const FRun R = Play(A);
	BS_EQ("chaque morceau s'envole", R.Count(EBSArrivalBeat::ScrapLift), 21);
	BS_EQ("chaque morceau se pose", R.Count(EBSArrivalBeat::ScrapSnap), 21);
	BS_EQ("chaque pièce apparaît", R.Count(EBSArrivalBeat::PartSet), 16);
	BS_EQ("une jonction", R.Count(EBSArrivalBeat::Join), 1);
	BS_EQ("un départ des scies", R.Count(EBSArrivalBeat::SawStart), 1);
	BS_EQ("un cri", R.Sounds(TEXT("bos_grand_recycleur_intro")), 1);
	BS_TRUE("jonction avant les scies", R.First(EBSArrivalBeat::Join) < R.First(EBSArrivalBeat::SawStart));
	BS_TRUE("carte avant la fin", A.RevealS() < Intro);
	BS_TRUE("valeurs saines", R.bFinite);
	BS_NEAR("tourné vers le héros à la fin", A.Pose(90.f).YawDeg, 90.f, 0.01f);
	BS_EQ("aucun réglage absent", A.GetConfig().Missing.Num(), 0);
	FBSArrivalPlace Bare = Place();
	A.Setup(Cfg, Intro, Bare, false);
	BS_TRUE("sans morceau : entrée simple", A.GetStyle() == EBSArrivalStyle::None);
	BS_PASS;
}

BS_TEST(FBSScrapPlanTest, "BestSlayer.Presentation.BossArrival.ScrapPlan")
{
	FBSFlatJson Json;
	BS_TRUE("données", BSVfxTestData::Load(TEXT("bosses.json"), Json));
	FBSVfxSheet Cfg;
	Cfg.Take(Json, TEXT("grand_recycleur.scraps"), TEXT("grand_recycleur.scraps"));
	const uint64 Seed = BSScrapPlan::SeedOf(1234);
	const auto Free = [](const FVector2D&, const FVector&, float) { return true; };
	const auto Top = [](const FVector2D&, float& Z) { Z = 1.f; return true; };
	const BSScrapPlan::FAround Around;
	const TArray<FBSScrapSpot> Big = BSScrapPlan::PlanBig(Seed, Cfg, Around, Free);
	const TArray<FBSScrapSpot> Same = BSScrapPlan::PlanBig(Seed, Cfg, Around, Free);
	BS_EQ("trois épaves", Big.Num(), 3);
	TArray<FVector2D> Avoid;
	for (int32 I = 0; I < Big.Num(); ++I)
	{
		BS_TRUE("même graine, même place", (Big[I].AtM - Same[I].AtM).Size() < 1.0e-6);
		BS_TRUE("solide", Big[I].bBig && Big[I].SizeM.Z > 0.1);
		Avoid.Add(FVector2D(Big[I].AtM.X, Big[I].AtM.Y));
	}
	BS_TRUE("autre graine, autre place", (Big[0].AtM - BSScrapPlan::PlanBig(BSScrapPlan::SeedOf(99), Cfg, Around, Free)[0].AtM).Size() > 0.01);
	const TArray<FBSScrapSpot> Floor = BSScrapPlan::PlanFloor(Seed, Cfg, Avoid, Free);
	const TArray<FBSScrapSpot> Decor = BSScrapPlan::PlanDecor(Seed, Cfg, 20.f, Top);
	BS_TRUE("débris au sol", Floor.Num() >= 5 && Floor.Num() <= 10);
	BS_TRUE("morceaux perchés", Decor.Num() >= 8 && Decor.Num() <= 14);
	BS_EQ("arène pleine : aucune épave", BSScrapPlan::PlanBig(Seed, Cfg, Around, [](const FVector2D&, const FVector&, float) { return false; }).Num(), 0);
	BS_EQ("aucun réglage absent", Cfg.Missing.Num(), 0);
	BS_PASS;
}

BS_TEST(FBSForgeDoorMotionTest, "BestSlayer.Presentation.BossArrival.DoorMotion")
{
	using namespace BSBossArrivalTestKit;
	FBSVfxSheet Cfg;
	float Intro = 0.f;
	BS_TRUE("données", Sheet(TEXT("contremaitre"), Cfg, Intro));
	FBSVfxSheet Look;
	Look.Take(Cfg.Json, TEXT("door"), TEXT("door"));
	FBSForgeDoorModel Door;
	Door.Setup(Look);
	const FVector Top(-100, 0, 900);
	BS_TRUE("immobile au repos", (Door.Motion(EBSDoorPart::LeafLeft).Apply(Top) - Top).Size() < 0.01);
	Door.Strike(0.35f, 0.f, 2.2f, 4.f);
	for (int32 I = 0; I < 90; ++I) { Door.Step(ArrivalFrame); }
	BS_NEAR("le fer reste bombé", Door.GetBomb1(), 0.35f, 0.01f);
	// Les deux battants s'entrouvrent du même côté, vers la cour
	const FVector Mid(0, 0, 300);
	const double Left = Door.Motion(EBSDoorPart::LeafLeft).Apply(Mid).Y;
	const double Right = Door.Motion(EBSDoorPart::LeafRight).Apply(Mid).Y;
	BS_TRUE("ouverture vers la cour", Left > 5.0 && FMath::Abs(Left - Right) < 0.5);
	Door.Burst(0.7f);
	double Lowest = 1.0e6;
	for (int32 I = 0; I < 120; ++I)
	{
		Door.Step(ArrivalFrame);
		Lowest = FMath::Min(Lowest, Door.Motion(EBSDoorPart::LeafLeft).Apply(Top).Z);
	}
	const FVector Flat = Door.Motion(EBSDoorPart::LeafLeft).Apply(Top);
	BS_TRUE("arrachée", Door.IsBroken());
	BS_TRUE("le battant finit à plat dans la cour", Flat.Y > 900.0 && Flat.Z < 60.0 && Flat.Z > 0.0);
	BS_TRUE("il ne traverse jamais le sol", Lowest > -5.0);
	BS_TRUE("le droit pend, ouvert vers la cour", Door.Motion(EBSDoorPart::LeafRight).Apply(Mid).Y > 200.0);
	BS_TRUE("la brèche éclaire", Door.GetShaft() > 3.f && Door.GetBack() > 0.5f);
	Door.Repair();
	BS_TRUE("réparée", !Door.IsBroken() && (Door.Motion(EBSDoorPart::LeafLeft).Apply(Top) - Top).Size() < 0.01);
	BS_PASS;
}

BS_TEST(FBSBossArrivalCameraTest, "BestSlayer.Presentation.BossArrival.Camera")
{
	float Yaw = 0.f, Pitch = 0.f;
	BS_TRUE("angles", BSBossArrival::LookAngles(FVector(0, 0, 0), FVector(0, 100, 100), Yaw, Pitch));
	BS_NEAR("lacet", Yaw, 90.f, 0.01f);
	BS_NEAR("tangage", Pitch, 45.f, 0.01f);
	BS_FALSE("à la verticale : rien", BSBossArrival::LookAngles(FVector(0, 0, 0), FVector(0, 0, 100), Yaw, Pitch));
	BS_NEAR("plus court chemin", FMath::Abs(BSBossArrival::ApproachDeg(170.f, -170.f, 1000.f, 1.f)), 170.f, 0.01f);
	BS_NEAR("champ borné en bas", BSBossArrival::ZoomFov(1.f, 100.f, 0.42f, 34.f, 60.f), 34.f, 0.01f);
	BS_NEAR("champ borné en haut", BSBossArrival::ZoomFov(100.f, 10.f, 0.42f, 34.f, 60.f), 60.f, 0.01f);
	BS_PASS;
}

BS_TEST(FBSArrivalFxTest, "BestSlayer.Presentation.BossArrival.Fx")
{
	using namespace BSBossArrivalTestKit;
	FBSVfxSources Src;
	FBSVfxConfig C;
	TArray<FString> Errors;
	BS_TRUE("effets", BSVfxTestData::LoadAll(Src) && C.Load(Src, Errors));
	FBSVfxSheet Door, Leap, Rift, Look;
	float Intro = 0.f;
	BS_TRUE("données", Sheet(TEXT("contremaitre"), Door, Intro) && Sheet(TEXT("mere_crachat"), Leap, Intro) && Sheet(TEXT("astrarique"), Rift, Intro));
	Look.Take(Door.Json, TEXT("door"), TEXT("door"));
	const FBSDoorFrame At;
	const auto Runs = [&C](const auto& Emit)
	{
		FBSVfxSim S;
		S.Budget = C.Budget;
		Emit(S);
		S.Step(ArrivalFrame * 4.f);
		FBSVfxMesh Glow, Dust, Solid;
		S.Build(FVector(-900, 900, 300), Glow, Dust, Solid);
		return !S.IsEmpty() && Finite(Glow) && Finite(Dust) && Finite(Solid);
	};
	BS_TRUE("coup", Runs([&](FBSVfxSim& S) { BSArrivalFx::DoorStrike(S, C, Look, At, 1); }));
	BS_TRUE("arrachement", Runs([&](FBSVfxSim& S) { BSArrivalFx::DoorBurst(S, C, Look, At); }));
	BS_TRUE("chute", Runs([&](FBSVfxSim& S) { BSArrivalFx::DoorLand(S, C, Look, At.At(-3.f, 2.f, 0.f), At.At(-3.f, 12.f, 0.f)); }));
	FBSVfxSheet Build, Scraps, Saw;
	BS_TRUE("données", Sheet(TEXT("grand_recycleur"), Build, Intro));
	FBSFlatJson Json;
	BS_TRUE("données", BSVfxTestData::Load(TEXT("bosses.json"), Json));
	Scraps.Take(Json, TEXT("grand_recycleur.scraps"), TEXT("grand_recycleur.scraps"));
	Saw.Take(Json, TEXT("grand_recycleur.model.rouages_vivants"), TEXT("grand_recycleur.model.rouages_vivants"));
	const FVector Side(1, 0, 0);
	BS_TRUE("morceau qui attend", Runs([&](FBSVfxSim& S) { BSArrivalFx::ScrapWait(S, C, Build, FVector(0, 0, 0)); }));
	BS_TRUE("envol", Runs([&](FBSVfxSim& S) { BSArrivalFx::ScrapLift(S, C, Build, FVector(0, 0, 0), true); }));
	BS_TRUE("traînée", Runs([&](FBSVfxSim& S) { BSArrivalFx::ScrapTrail(S, C, Build, FVector(0, 0, 400)); }));
	BS_TRUE("accroche", Runs([&](FBSVfxSim& S) { BSArrivalFx::ScrapSnap(S, C, Build, FVector(0, 0, 200), Side, true); }));
	BS_TRUE("pièce soudée", Runs([&](FBSVfxSim& S) { BSArrivalFx::PartSet(S, C, Build, FVector(0, 0, 200)); }));
	BS_TRUE("jonction", Runs([&](FBSVfxSim& S) { BSArrivalFx::Join(S, C, Build, FVector(0, 0, 0)); }));
	BS_TRUE("retombée", Runs([&](FBSVfxSim& S) { BSArrivalFx::ScrapLand(S, C, Scraps, FVector(0, 0, 0)); }));
	BS_TRUE("scie", Runs([&](FBSVfxSim& S) { BSArrivalFx::SawSparks(S, C, Saw, FVector(0, 0, 300), Side, 10, true); }));
	{
		FBSVfxMesh BlurGlow, BlurDust;
		BSArrivalFx::FSawDisc Disc;
		BSArrivalFx::DrawSawBlur(BlurGlow, BlurDust, Saw, Disc, C.Budget.EnergyRef);
		BS_EQ("scie lente : aucun flou", BlurGlow.Vertices.Num() + BlurDust.Vertices.Num(), 0);
		Disc.Share = 1.f;
		Disc.Center = FVector(0, 0, 300);
		BSArrivalFx::DrawSawBlur(BlurGlow, BlurDust, Saw, Disc, C.Budget.EnergyRef);
		BS_TRUE("scie rapide : flou sain et borné", BlurGlow.Vertices.Num() > 100 && BlurDust.Vertices.Num() < 2000 && Finite(BlurGlow) && Finite(BlurDust));
	}
	BS_EQ("assemblage : aucun réglage absent", Build.Missing.Num() + Scraps.Missing.Num() + Saw.Missing.Num(), 0);
	BS_TRUE("souffle", Runs([&](FBSVfxSim& S) { BSArrivalFx::LeapGust(S, C, Leap, FVector(0, 0, 0)); }));
	BS_TRUE("impact", Runs([&](FBSVfxSim& S) { BSArrivalFx::LeapImpact(S, C, Leap, FVector(0, 0, 0)); }));
	FBSVfxSheet Risen;
	FBSFlatJson Feel;
	BS_TRUE("données", BSVfxTestData::Load(TEXT("feedback.json"), Feel));
	Risen.Take(Feel, TEXT("boss_arrival"), TEXT("boss_arrival"));
	BS_TRUE("sol qui enfle", Runs([&](FBSVfxSim& S) { BSArrivalFx::GroundPulse(S, C, Risen, FVector(0, 0, 0), 3, 0.7f); }));
	BS_TRUE("sol crevé", Runs([&](FBSVfxSim& S) { BSArrivalFx::GroundBreak(S, C, Risen, FVector(0, 0, 0)); }));
	BS_EQ("sortie de terre : aucun réglage absent", Risen.Missing.Num(), 0);
	BS_TRUE("tremblement", Runs([&](FBSVfxSim& S) { BSArrivalFx::RiftTremor(S, C, Rift, FVector(0, 0, 0), FVector(0, 1, 0), 0.5f); }));
	BS_TRUE("sortie", Runs([&](FBSVfxSim& S) { BSArrivalFx::RiftEmerge(S, C, Rift, FVector(0, 0, 0), FVector(1, 0, 0)); }));

	FBSVfxMesh Glow, Dust;
	BSArrivalFx::FRift R;
	R.EnergyRef = C.Budget.EnergyRef;
	BSArrivalFx::DrawRift(Glow, Dust, Rift, R, FVector(1500, 0, 300));
	BS_EQ("fermée : rien", Glow.Vertices.Num(), 0);
	int32 Peak = 0;
	bool bSane = true;
	for (float T = 0.f; T < 5.f; T += 0.05f)
	{
		FBSVfxMesh G, D;
		R.TimeS = T;
		R.Open = BSBossArrival::Opening(T, Rift);
		BSArrivalFx::DrawRift(G, D, Rift, R, FVector(1500, 0, 300));
		Peak = FMath::Max(Peak, G.Vertices.Num() + D.Vertices.Num());
		bSane = bSane && Finite(G) && Finite(D);
	}
	BS_TRUE("Faille saine à chaque image", bSane);
	BS_TRUE("maillage borné", Peak > 2000 && Peak < 9000);
	BSArrivalFx::DrawForgeGlow(Glow, Look, At, 1.8f, C.Budget.EnergyRef);
	BS_TRUE("fond de forge", Glow.Vertices.Num() > 0 && Finite(Glow));
	BS_EQ("aucun réglage absent", Look.Missing.Num() + Leap.Missing.Num() + Rift.Missing.Num(), 0);
	BS_PASS;
}
