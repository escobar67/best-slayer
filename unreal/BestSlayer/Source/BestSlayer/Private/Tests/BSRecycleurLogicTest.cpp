// Tests de la logique pure du Grand Recycleur sur les valeurs de bosses.json > grand_recycleur (module cloud « recycleur »).
// Unreal : Automation RunTests BestSlayer.Recycleur ; cloud : bash unreal/tools/cloud-tests/run.sh recycleur
// Positions en m (la logique est sans unité), X devant, Y à droite (Unreal).

#include "BSTestMacros.h"

#if defined(BS_CLOUD_TESTS) || WITH_DEV_AUTOMATION_TESTS

#include "BSBossTestData.h"
#include "Bosses/BSBossLogic.h"
#include "Bosses/BSRecycleurLogic.h"

namespace BSRecycleurTest
{
	constexpr float Dt = 1.f / 60.f;

	FBSBossData Recycleur()
	{
		FBSBossData B;
		BSBossTestData::Boss(TEXT("grand_recycleur"), B);
		return B;
	}
	float A(const FBSBossData& B, const TCHAR* Attack, const TCHAR* Key)
	{
		const FBSBossAttackData* Found = B.Attacks.Find(Attack);
		return Found ? Found->GetNumber(Key, -999.f) : -999.f;
	}
	FBSAssembleTiming Timing(const FBSBossData& B)
	{
		FBSAssembleTiming T;
		T.LiftT = B.GetNumber(TEXT("arrival.lift_t"), T.LiftT);
		T.FlightS = B.GetNumber(TEXT("arrival.flight_s"), T.FlightS);
		T.SnapEveryS = B.GetNumber(TEXT("arrival.snap_every_s"), T.SnapEveryS);
		T.SnapMinS = B.GetNumber(TEXT("arrival.snap_min_s"), T.SnapMinS);
		T.BuildEndT = B.GetNumber(TEXT("arrival.build_end_t"), T.BuildEndT);
		T.JoinDelayS = B.GetNumber(TEXT("arrival.join_delay_s"), T.JoinDelayS);
		T.RevealDelayS = B.GetNumber(TEXT("arrival.reveal_delay_s"), T.RevealDelayS);
		T.SpinInS = B.GetNumber(TEXT("arrival.spin.in_s"), T.SpinInS);
		T.SpinRampS = B.GetNumber(TEXT("arrival.spin.ramp_s"), T.SpinRampS);
		T.SpinRampPow = B.GetNumber(TEXT("arrival.spin.ramp_pow"), T.SpinRampPow);
		T.SpinOutS = B.GetNumber(TEXT("arrival.spin.out_s"), T.SpinOutS);
		return T;
	}
}

BS_TEST(FBSRecycleurDataTest, "BestSlayer.Recycleur.DataMatchesJson")
{
	using namespace BSRecycleurTest;
	const FBSBossData B = Recycleur();
	BS_EQ("6 attaques", B.Attacks.Num(), 6);
	BS_EQ("3 phases", B.PhaseThresholds.Num() + 1, 3);
	BS_NEAR("Bord des broyeurs (edge_margin)", B.GetNumber(TEXT("edge_margin"), -1.f), 4.0, 1e-6);
	BS_NEAR("Broyeurs : 10 dégâts/s", B.GetNumber(TEXT("edge_damage_per_s"), -1.f), 10.0, 1e-6);
	BS_NEAR("Renforts toutes les 10 s", B.GetNumber(TEXT("adds_interval"), -1.f), 10.0, 1e-6);
	BS_NEAR("2 renforts", B.GetNumber(TEXT("adds_count"), -1.f), 2.0, 1e-6);
	BS_NEAR("Fonte : 3e onde à 1,5 s (liste aplatie)", A(B, TEXT("meltdown"), TEXT("waves_2")), 1.5, 1e-6);
	BS_EQ("Aimant : phase 2+", B.Attacks.FindChecked(TEXT("magnet")).MinPhase, 2);
	BS_EQ("Fonte : phase 3", B.Attacks.FindChecked(TEXT("meltdown")).MinPhase, 3);
	BS_NEAR("Rouages : 720 tr/min (objet imbriqué)", B.GetNumber(TEXT("model.rouages_vivants.rpm"), -1.f), 720.0, 1e-6);
	BS_TRUE("Accessoire cube", B.Props.Contains(TEXT("cube")));
	BS_TRUE("Accessoire scie", B.Props.Contains(TEXT("saw")));
	BS_PASS;
}

BS_TEST(FBSRecycleurClawSpotsTest, "BestSlayer.Recycleur.ClawSpotsLeftRightCenter")
{
	using namespace BSRecycleurTest;
	const FBSBossData B = Recycleur();
	const float Reach = A(B, TEXT("claws"), TEXT("reach"));
	const float Side = A(B, TEXT("claws"), TEXT("side"));
	const TArray<FVector> S = BSRecycleurMath::ClawSpots(FVector(0, 0, 0), FVector(1, 0, 0), Reach, Side);
	BS_EQ("3 points", S.Num(), 3);
	BS_NEAR("Gauche devant", S[0].X, Reach, 1e-5);
	BS_NEAR("Gauche à gauche (Y < 0)", S[0].Y, -Side, 1e-5);
	BS_NEAR("Droite à droite (Y > 0)", S[1].Y, Side, 1e-5);
	BS_NEAR("Centre dans l'axe", S[2].Y, 0.0, 1e-5);
	// Boss tourné vers +Y : sa gauche est vers +X.
	const TArray<FVector> R = BSRecycleurMath::ClawSpots(FVector(10, 10, 0), FVector(0, 1, 0), Reach, Side);
	BS_NEAR("Tourné : gauche vers +X", R[0].X, 10.0 + Side, 1e-5);
	BS_NEAR("Tourné : devant", R[0].Y, 10.0 + Reach, 1e-5);
	BS_PASS;
}

BS_TEST(FBSRecycleurClawTimelineTest, "BestSlayer.Recycleur.ClawTimelineMatchesGdd")
{
	// GDD : trois impacts à 0 s, 0,45 s, 1,05 s (Last = max(final_delay, min_telegraph)).
	using namespace BSRecycleurTest;
	const FBSBossData B = Recycleur();
	const float Gap = A(B, TEXT("claws"), TEXT("gap"));
	const float Last = FMath::Max(A(B, TEXT("claws"), TEXT("final_delay")), BSBossTestData::Common().MinTelegraph);
	FBSClawSequence Seq;
	Seq.Start(Gap, Last);
	int32 LeftAt = -1, RightAt = -1, CenterAt = -1;
	float ProgressBeforeCenter = 0.f;
	for (int32 Tick = 0; Tick < 200 && !Seq.IsDone(); ++Tick)
	{
		const FBSClawSequence::FStrikes S = Seq.Advance(Dt);
		if (S.bLeft) LeftAt = Tick;
		if (S.bRight) RightAt = Tick;
		if (S.bCenter) CenterAt = Tick;
		if (!S.bCenter) ProgressBeforeCenter = Seq.FinalProgress();
	}
	BS_EQ("Gauche au 1er pas", LeftAt, 0);
	BS_NEAR("Droite à 0,45 s", static_cast<float>(RightAt + 1) * Dt, 0.45, 1.5 * Dt);
	BS_NEAR("Centre à 1,05 s", static_cast<float>(CenterAt + 1) * Dt, 1.05, 1.5 * Dt);
	BS_TRUE("Télégraphe de la centrale presque plein juste avant le coup", ProgressBeforeCenter > 0.95f);
	BS_TRUE("Fini", Seq.IsDone());
	BS_FALSE("Plus aucun coup après la fin", Seq.Advance(Dt).bCenter);
	BS_PASS;
}

BS_TEST(FBSRecycleurCubeSpotTest, "BestSlayer.Recycleur.CubesStayReachable")
{
	using namespace BSRecycleurTest;
	const FBSBossData B = Recycleur();
	const float Size = A(B, TEXT("cubes"), TEXT("size"));
	const float Margin = B.GetNumber(TEXT("edge_margin"), 4.f);
	const float Edge = 30.f;
	const FVector Arena(100.f, -50.f, 0.f);
	// Phase 1 : borné au bord de l'arène moins le côté du cube.
	const float L1 = BSRecycleurMath::CubeLimit(1, Edge, Margin, Size);
	BS_NEAR("Limite phase 1 = 28", L1, 28.0, 1e-5);
	const FVector Far = BSRecycleurMath::CubeSpot(Arena + FVector(25, 0, 0), 0.f, 11.f, L1, Arena);
	BS_NEAR("Hors arène : ramené au bord", Far.X - Arena.X, 28.0, 1e-4);
	// Phase 2 : jamais dans les broyeurs.
	const float L2 = BSRecycleurMath::CubeLimit(2, Edge, Margin, Size);
	BS_NEAR("Limite phase 2 = 24", L2, 24.0, 1e-5);
	const FVector InGrind = BSRecycleurMath::CubeSpot(Arena + FVector(0, -27, 0), 0.f, 0.f, L2, Arena);
	BS_FALSE("Phase 2 : le cube n'est pas dans les broyeurs",
		BSRecycleurMath::InGrinder(InGrind - Arena, BSRecycleurMath::GrinderInnerEdge(Edge, Margin) - Size * 0.5f));
	const FVector Center = BSRecycleurMath::CubeSpot(Arena + FVector(3, 4, 0), 1.f, 0.f, L2, Arena);
	BS_NEAR("Premier cube (distance 0) sur le héros", Center.X - Arena.X, 3.0, 1e-4);
	BS_PASS;
}

BS_TEST(FBSRecycleurSawDirsTest, "BestSlayer.Recycleur.SawsFanOut")
{
	using namespace BSRecycleurTest;
	const FBSBossData B = Recycleur();
	const float Angle = FMath::DegreesToRadians(A(B, TEXT("saws"), TEXT("angle_deg")));
	const int32 Count = FMath::RoundToInt(A(B, TEXT("saws"), TEXT("count")));
	const TArray<FVector> D = BSRecycleurMath::SawDirs(FVector(1, 0, 0), Angle, Count);
	BS_EQ("2 scies", D.Num(), 2);
	BS_NEAR("Écart ±35°", FMath::RadiansToDegrees(FMath::Atan2(D[1].Y, D[1].X) - FMath::Atan2(D[0].Y, D[0].X)), 70.0, 1e-3);
	BS_NEAR("Symétriques", D[0].X, D[1].X, 1e-5);
	const TArray<FVector> One = BSRecycleurMath::SawDirs(FVector(0, 1, 0), Angle, 1);
	BS_NEAR("Une seule : droit devant", One[0].Y, 1.0, 1e-5);
	BS_PASS;
}

BS_TEST(FBSRecycleurSawMarkTest, "BestSlayer.Recycleur.SawMarkCoversWhatItTouches")
{
	using namespace BSRecycleurTest;
	const FBSBossData B = Recycleur();
	const float Launch = 4.f, Tip = 3.5f + A(B, TEXT("saws"), TEXT("mark_length")), Reach = A(B, TEXT("saws"), TEXT("radius")) + 0.4f;
	const float Length = BSRecycleurMath::SawMarkLength(Launch, Tip, Reach);
	BS_NEAR("la bande commence où la scie touche (2,4 m)", Launch - Reach, 2.4, 1e-5);
	BS_NEAR("elle finit où elle finissait (8,5 m)", Launch + Length + Reach, 8.5, 1e-5);
	const auto Gap = [&](float X, float Y) { const float Off = X - FMath::Clamp(X, Launch, Launch + Length); return FMath::Sqrt(Off * Off + Y * Y) - Reach; };
	int32 Out = 0, Touched = 0;
	for (float Saw = Launch; Saw <= Launch + Length; Saw += A(B, TEXT("saws"), TEXT("speed")) * Dt)
	{
		for (int32 I = 0; I < 64; ++I)
		{
			const float Turn = 2.f * PI * I / 64.f;
			++Touched;
			Out += Gap(Saw + Reach * FMath::Cos(Turn), Reach * FMath::Sin(Turn)) > 0.001f ? 1 : 0;
		}
	}
	BS_TRUE("bords de la scie testés", Touched > 500);
	BS_EQ("aucun point touché hors de la bande", Out, 0);
	BS_NEAR("réglage trop court : jamais négatif", BSRecycleurMath::SawMarkLength(4.f, 3.f, 1.6f), 0.0, 1e-6);
	BS_PASS;
}

BS_TEST(FBSRecycleurBounceTest, "BestSlayer.Recycleur.SawBouncesOnEdgesAndCubes")
{
	using namespace BSRecycleurTest;
	const float Edge = BSRecycleurMath::SawEdge(2, 30.f, 4.f, 1.2f);
	BS_NEAR("Phase 2 : rebond au bord des broyeurs", Edge, 26.0, 1e-5);
	BS_NEAR("Phase 1 : bord − rayon", BSRecycleurMath::SawEdge(1, 30.f, 4.f, 1.2f), 28.8, 1e-5);
	const FVector Out = BSRecycleurMath::Bounce(FVector(26.5, 0, 0), FVector(0.6, 0.8, 0), Edge);
	BS_NEAR("Bord +X : X inversé", Out.X, -0.6, 1e-6);
	BS_NEAR("Bord +X : Y gardé", Out.Y, 0.8, 1e-6);
	const FVector Back = BSRecycleurMath::Bounce(FVector(26.5, 0, 0), FVector(-0.6, 0.8, 0), Edge);
	BS_NEAR("Déjà sur le retour : inchangé", Back.X, -0.6, 1e-6);
	BS_NEAR("Coin : les deux inversés", BSRecycleurMath::Bounce(FVector(27, -27, 0), FVector(0.7, -0.7, 0), Edge).Y, 0.7, 1e-6);

	// Cube de 2 m en (5, 0) ; scie de rayon 1,2 qui arrive par la gauche.
	bool bHit = false;
	const FVector Hit = BSRecycleurMath::SawCubeBounce(FVector(2.9, 0, 0), FVector(1, 0, 0), FVector(5, 0, 0), 1.f, 1.2f, bHit);
	BS_TRUE("Contact : le cube est touché", bHit);
	BS_NEAR("Elle repart en arrière", Hit.X, -1.0, 1e-5);
	const FVector Leaving = BSRecycleurMath::SawCubeBounce(FVector(2.9, 0, 0), FVector(-1, 0, 0), FVector(5, 0, 0), 1.f, 1.2f, bHit);
	BS_FALSE("Elle s'éloigne déjà : pas de coup", bHit);
	BS_NEAR("Direction inchangée", Leaving.X, -1.0, 1e-6);
	BSRecycleurMath::SawCubeBounce(FVector(2.7, 0, 0), FVector(1, 0, 0), FVector(5, 0, 0), 1.f, 1.2f, bHit);
	BS_FALSE("Hors de portée : rien", bHit);
	BS_PASS;
}

BS_TEST(FBSRecycleurGrinderTest, "BestSlayer.Recycleur.GrindersOnTheRim")
{
	const float Inner = BSRecycleurMath::GrinderInnerEdge(30.f, 4.f);
	BS_NEAR("Bord intérieur à 26 m", Inner, 26.0, 1e-6);
	BS_FALSE("Centre : sûr", BSRecycleurMath::InGrinder(FVector(0, 0, 0), Inner));
	BS_FALSE("À 25,9 m : sûr", BSRecycleurMath::InGrinder(FVector(25.9, -25.9, 0), Inner));
	BS_TRUE("À 26,1 m en X : broyé", BSRecycleurMath::InGrinder(FVector(26.1, 0, 0), Inner));
	BS_TRUE("À −26,1 m en Y : broyé", BSRecycleurMath::InGrinder(FVector(0, -26.1, 0), Inner));
	BS_PASS;
}

BS_TEST(FBSRecycleurMagnetTest, "BestSlayer.Recycleur.MagnetPullsCubesHome")
{
	using namespace BSRecycleurTest;
	const FBSBossData B = Recycleur();
	const float Speed = A(B, TEXT("magnet"), TEXT("speed"));
	const float Arrive = A(B, TEXT("magnet"), TEXT("arrive"));
	FVector Cube(15, 0, 0);
	const FVector Boss(0, 0, 0);
	FVector Dir;
	float Len = 0.f;
	BSRecycleurMath::MagnetLane(Cube, Boss, Dir, Len);
	BS_NEAR("Couloir : vers le boss", Dir.X, -1.0, 1e-6);
	BS_NEAR("Couloir : 15 m", Len, 15.0, 1e-5);
	int32 Ticks = 0;
	bool bArrived = false;
	while (!bArrived && Ticks < 600)
	{
		Cube = BSRecycleurMath::MagnetStep(Cube, Boss, Speed, Dt, Arrive, bArrived);
		++Ticks;
	}
	BS_TRUE("Le cube arrive", bArrived);
	BS_TRUE("À la portée d'arrivée", Cube.X <= Arrive + 1e-3f && Cube.X > Arrive - Speed * Dt - 1e-3f);
	// (15 − 3,5) / 16 = 0,72 s → 44 pas de déplacement + le pas d'arrivée.
	BS_NEAR("En ≈ 0,72 s", static_cast<float>(Ticks) * Dt, (15.f - Arrive) / Speed, 2.0 * Dt);
	BS_PASS;
}

BS_TEST(FBSRecycleurMagnetZoneTest, "BestSlayer.Recycleur.MagnetZoneStaysWhileItHurts")
{
	using namespace BSRecycleurTest;
	struct FZone { int32 Id = 0; bool bOwnClock = false; bool bHeld = false; float Progress = 0.f; };
	const FBSBossData B = Recycleur();
	const float Speed = A(B, TEXT("magnet"), TEXT("speed")), Arrive = A(B, TEXT("magnet"), TEXT("arrive"));
	// Deux cubes, une riposte et une annonce ordinaire partagent la liste
	TArray<FZone> Zones;
	for (int32 Id = 1; Id <= 4; ++Id) { FZone Z; Z.Id = Id; Z.bOwnClock = Id == 3; Zones.Add(Z); }
	const auto Has = [&Zones](int32 Id) { return Zones.ContainsByPredicate([Id](const FZone& Z) { return Z.Id == Id; }); };
	BSBossZoneRules::Hold(Zones, 1);
	BSBossZoneRules::Hold(Zones, 2);
	BS_TRUE("l'annonce ordinaire part", BSBossZoneRules::Clear(Zones) && !Has(4));
	BS_EQ("les bandes des cubes et la riposte restent", Zones.Num(), 3);
	const FVector Boss(0, 0, 0);
	FVector Cube[2] = {FVector(15, 0, 0), FVector(0, 9, 0)};
	bool bGone[2] = {false, false};
	int32 Bare = 0, Ticks = 0;
	for (; Ticks < 120 && !(bGone[0] && bGone[1]); ++Ticks)
	{
		BSBossZoneRules::Clear(Zones); // le boss prépare déjà autre chose
		BSBossZoneRules::Fill(Zones, 0.2f);
		for (int32 I = 0; I < 2; ++I)
		{
			if (bGone[I]) { continue; }
			Cube[I] = BSRecycleurMath::MagnetStep(Cube[I], Boss, Speed, Dt, Arrive, bGone[I]);
			if (bGone[I]) { BSBossZoneRules::Drop(Zones, I + 1); }
			else { Bare += Has(I + 1) ? 0 : 1; }
		}
		for (const FZone& Z : Zones) { if (Z.bHeld) { BS_NEAR("bande pleine pendant le trajet", Z.Progress, 1.0, 1e-6); } }
	}
	BS_EQ("aucun pas de cube sans sa bande", Bare, 0);
	BS_TRUE("les cubes arrivent", bGone[0] && bGone[1]);
	BS_TRUE("les bandes partent avec eux, la riposte garde la sienne", !Has(1) && !Has(2) && Has(3));
	BS_PASS;
}

BS_TEST(FBSRecycleurMeltdownTest, "BestSlayer.Recycleur.MeltdownThreeWavesThenExposed")
{
	using namespace BSRecycleurTest;
	const FBSBossData B = Recycleur();
	TArray<float> Waves;
	for (int32 i = 0; i < 8; ++i)
	{
		const float W = A(B, TEXT("meltdown"), i == 0 ? TEXT("waves_0") : i == 1 ? TEXT("waves_1") : i == 2 ? TEXT("waves_2") : TEXT("waves_x"));
		if (W > -900.f) Waves.Add(W);
	}
	BS_EQ("3 ondes", Waves.Num(), 3);
	BS_NEAR("Active jusqu'à 1,5 + 0,5 s", BSRecycleurMeltdown::ActiveDuration(Waves, A(B, TEXT("meltdown"), TEXT("settle"))), 2.0, 1e-5);
	BS_NEAR("Exposé 2,5 s", A(B, TEXT("meltdown"), TEXT("exposed")), 2.5, 1e-6);
	BS_NEAR("Dégâts subis × 1,5", A(B, TEXT("meltdown"), TEXT("exposed_mult")), 1.5, 1e-6);
	BS_PASS;
}

BS_TEST(FBSRecycleurAssembleTimingTest, "BestSlayer.Recycleur.AssembleTimeline")
{
	using namespace BSRecycleurTest;
	const FBSBossData B = Recycleur();
	const FBSAssembleTiming T = Timing(B);
	// Exemple de boss_assemble_arrival.gd > snap_step : 20 morceaux, build_end 7,0 → 0,257 s.
	FBSAssembleTiming Doc = T;
	Doc.BuildEndT = 7.f;
	Doc.SnapMinS = 0.12f;
	BS_NEAR("snap_step(20) de la doc Godot", Doc.SnapStep(20), 0.2579, 1e-3);
	BS_NEAR("1 morceau : snap_every_s", T.SnapStep(1), T.SnapEveryS, 1e-6);
	BS_NEAR("Beaucoup de morceaux : jamais sous snap_min_s", T.SnapStep(400), T.SnapMinS, 1e-6);
	const int32 Count = 25;
	BS_NEAR("Le dernier se pose au plus tard à build_end_t", T.LandTime(Count - 1, Count), T.BuildEndT, 1e-4);
	BS_NEAR("Envol = arrivée − flight_s", T.LiftTime(3, Count), T.LandTime(3, Count) - T.FlightS, 1e-5);
	BS_TRUE("Carte-titre avant la fin de intro_time", T.RevealTime(Count) <= B.IntroTime + 1e-3f);
	BS_NEAR("Scies arrêtées avant le gros plan", T.SpinPower(T.SpinStart(Count) - 0.01f, Count), 0.0, 1e-6);
	BS_NEAR("Mi-montée en régime (courbe ^2) = 0,25", T.SpinPower((T.SpinStart(Count) + T.SpinEnd(Count)) * 0.5f, Count), 0.25, 1e-4);
	BS_NEAR("Plein régime à la fin", T.SpinPower(T.SpinEnd(Count), Count), 1.0, 1e-6);
	// Pièces : 16 pièces (des pieds aux scies) pour 25 morceaux.
	BS_EQ("1er morceau → 1re pièce", FBSAssembleTiming::PartOfPiece(0, Count, 16), 0);
	BS_EQ("Dernier morceau → dernière pièce", FBSAssembleTiming::PartOfPiece(Count - 1, Count, 16), 15);
	BS_EQ("Dernière pièce posée par le dernier morceau", FBSAssembleTiming::LastPieceOfPart(15, Count, 16), Count - 1);
	BS_EQ("Moins de morceaux que de pièces : plusieurs pièces ensemble", FBSAssembleTiming::LastPieceOfPart(1, 4, 16), 0);
	BS_PASS;
}

BS_TEST(FBSRecycleurArrivalOrderTest, "BestSlayer.Recycleur.PiecesArriveAroundTheArena")
{
	const TArray<FVector> Homes = {FVector(0, 10, 0), FVector(10, 0, 0), FVector(-10, 0, 0), FVector(0, -10, 0)};
	const TArray<int32> Order = FBSAssembleTiming::ArrivalOrder(Homes, FVector(0, 0, 0), 0.f);
	BS_EQ("4 morceaux", Order.Num(), 4);
	BS_EQ("Premier : celui face au départ (angle 0)", Order[0], 1);
	BS_EQ("Puis on tourne", Order[1], 0);
	BS_EQ("Puis à l'opposé", Order[2], 2);
	BS_EQ("Puis le dernier", Order[3], 3);
	BS_PASS;
}

BS_TEST(FBSRecycleurSawSpinTest, "BestSlayer.Recycleur.ShoulderSawsSpinAndSpark")
{
	using namespace BSRecycleurTest;
	const FBSBossData B = Recycleur();
	FBSSawSpin S;
	S.SparkMinRpm = B.GetNumber(TEXT("model.rouages_vivants.spark_min_rpm"), -1.f);
	S.SparkFullRpm = B.GetNumber(TEXT("model.rouages_vivants.spark_full_rpm"), -1.f);
	S.BlurMinRpm = B.GetNumber(TEXT("model.rouages_vivants.blur.min_rpm"), -1.f);
	S.BlurFullRpm = B.GetNumber(TEXT("model.rouages_vivants.blur.full_rpm"), -1.f);
	S.StreamRate = B.GetNumber(TEXT("model.rouages_vivants.stream.rate"), -1.f);
	S.SparkEveryMinS = B.GetNumber(TEXT("model.rouages_vivants.spark_every_s_0"), -1.f);
	S.SparkEveryMaxS = B.GetNumber(TEXT("model.rouages_vivants.spark_every_s_1"), -1.f);
	const float Rpm = B.GetNumber(TEXT("model.rouages_vivants.rpm"), -1.f);
	BS_NEAR("720 tr/min : 12 tours/s, un tour en 1/12 s", FBSSawSpin::AngleAfter(Rpm, 1.f / 24.f), 3.14159265, 1e-4);
	BS_NEAR("Flou complet à 720 tr/min (plein à 700)", S.BlurShare(Rpm), 1.0, 1e-6);
	BS_NEAR("Pas de flou à l'arrêt", S.BlurShare(0.f), 0.0, 1e-6);
	BS_NEAR("Étincelles au repos : (720 − 180) / (1000 − 180)", S.SparkShare(Rpm), (720.0 - 180.0) / 820.0, 1e-5);
	BS_NEAR("Jet ≈ 59 étincelles/s au repos (doc : ≈ 60)", S.StreamRateAt(Rpm), 90.0 * 540.0 / 820.0, 1e-3);
	for (int32 N = 0; N < 20; ++N)
	{
		const float D = S.SparkDelay(1, N);
		BS_TRUE("Grosse gerbe dans [0,5 ; 1,6] s", D >= S.SparkEveryMinS && D <= S.SparkEveryMaxS);
	}
	BS_NEAR("Même hachage, même attente", S.SparkDelay(0, 3), S.SparkDelay(0, 3), 0.0);
	BS_PASS;
}

#endif
