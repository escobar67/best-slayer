// Fin de partie (Presentation/) : plan de caméra, braises, cendres et dissolution, sur les vraies données de feedback.json.
// Cloud : unreal/tools/cloud-tests/run.sh fin_partie.

#include "BSTestMacros.h"
#include "BSVfxTestData.h"
#include "Presentation/BSDissolve.h"
#include "Presentation/BSEndShot.h"
#include "Presentation/BSFallShot.h"

namespace BSEndStageTestKit
{
	bool Sheet(const TCHAR* Block, FBSVfxSheet& Out)
	{
		FBSFlatJson Json;
		if (!BSVfxTestData::Load(TEXT("feedback.json"), Json))
		{
			return false;
		}
		Out.Take(Json, FString(Block), FString(Block));
		return Out.Json.ArrayNum(TEXT("shot.keys")) > 0;
	}

	const FVector Feet(1200, -800, 50);

	/** Caméra de jeu à 5 m du héros, DegBehind de côté par rapport à son dos ; elle vise au-dessus de lui. */
	FBSEndShot From(const FBSVfxSheet& Look, float DegBehind, FVector& Eye, FVector& Dir)
	{
		const float A = FMath::DegreesToRadians(180.f + DegBehind);
		Eye = Feet + FVector(FMath::Cos(A) * 500.0, FMath::Sin(A) * 500.0, 260.0);
		Dir = (Feet + FVector(0, 0, 190) - Eye).GetSafeNormal();
		FBSEndShot Shot;
		Shot.Begin(Look, Feet, FVector(1, 0, 0), Eye, Dir, 58.f);
		return Shot;
	}
}

BS_TEST(FBSEndStageShotTest, "BestSlayer.Presentation.EndStage.Shot")
{
	using namespace BSEndStageTestKit;
	for (const TCHAR* Block : {TEXT("victory_stage"), TEXT("defeat_stage")})
	{
		FBSVfxSheet Look;
		BS_TRUE("réglages lus", Sheet(Block, Look));
		for (const float Behind : {0.f, 25.f, -25.f, 110.f, -160.f, 180.f})
		{
			FVector Eye(0, 0, 0), Dir(0, 0, 0);
			const FBSEndShot Shot = From(Look, Behind, Eye, Dir);
			const FBSEndShot::FPose Start = Shot.At(0.f);
			BS_TRUE("raccord exact avec la caméra de jeu", (Start.Eye - Eye).Size() < 0.5);
			BS_TRUE("même visée", FVector::DotProduct((Start.Aim - Start.Eye).GetSafeNormal(), Dir) > 0.99999);
			BS_NEAR("même champ", Start.FovDeg, 58.f, 0.001f);
			FVector Last = Start.Eye;
			double Jump = 0.0;
			bool bClear = true;
			for (int32 I = 1; I <= 600; ++I)
			{
				const FBSEndShot::FPose P = Shot.At(static_cast<float>(I) / 60.f);
				Jump = FMath::Max(Jump, (P.Eye - Last).Size());
				Last = P.Eye;
				const double Flat = FVector(P.Eye.X - Feet.X, P.Eye.Y - Feet.Y, 0.0).Size();
				bClear = bClear && (Flat > 90.0 || P.Eye.Z > Feet.Z + 250.0) && P.Eye.Z >= Feet.Z + 29.0;
			}
			BS_TRUE("caméra sans saut", Jump < 45.0);
			BS_TRUE("elle ne traverse ni le héros ni le sol", bClear);
			// Le héros regarde vers +X : de face, l'œil est devant lui
			const FBSEndShot::FPose End = Shot.At(4.6f);
			BS_TRUE("le visage est cadré", (End.Eye - Feet).GetSafeNormal().X > 0.5);
			BS_TRUE("le héros est au centre", FVector(End.Aim.X - Feet.X, End.Aim.Y - Feet.Y, 0.0).Size() < 5.0);
		}
		BS_EQ("aucun réglage absent", Look.Missing.Num(), 0);
	}
	BS_NEAR("mur : l'œil se rapproche aussitôt", FBSEndShot::EaseRoom(1.f, 0.4f, 0.016f), 0.4f, 0.0001f);
	const float Back = FBSEndShot::EaseRoom(0.4f, 1.f, 0.016f);
	BS_TRUE("puis s'éloigne en douceur", Back > 0.4f && Back < 0.45f);
	BS_PASS;
}

BS_TEST(FBSEndStageRoomTest, "BestSlayer.Presentation.EndStage.Room")
{
	using namespace BSEndStageTestKit;
	const FVector BoxMin(100, -50, 0), BoxMax(200, 50, 300);
	BS_NEAR("boss devant l'œil : le trajet s'arrête à son corps", FBSEndShot::FreeShare(FVector(0, 0, 100), FVector(400, 0, 100), BoxMin, BoxMax), 0.25f, 0.001f);
	BS_NEAR("os de la dépouille sur le trajet", FBSEndShot::FreePast(FVector(0, 0, 100), FVector(400, 0, 100), FVector(200, 0, 100), 60.f), 0.35f, 0.001f);
	BS_NEAR("os à l'écart", FBSEndShot::FreePast(FVector(0, 0, 100), FVector(400, 0, 100), FVector(200, 90, 100), 60.f), 1.f, 0.001f);
	BS_NEAR("os contre le héros", FBSEndShot::FreePast(FVector(0, 0, 100), FVector(400, 0, 100), FVector(30, 0, 100), 60.f), 1.f, 0.001f);
	// Dépouille épaisse contre le héros : le plan qui la traverse reste refusé, celui d'en face reste libre
	const FVector Hero(0, 0, 100), Rib(100, 0, 100);
	const float Thick = FBSEndShot::BoneRadius(Hero, Rib, 170.f);
	BS_NEAR("os borné par la distance au héros", Thick, 85.f, 0.001f);
	BS_NEAR("os lointain : épaisseur entière", FBSEndShot::BoneRadius(Hero, FVector(500, 0, 100), 170.f), 170.f, 0.001f);
	BS_TRUE("plan à travers la dépouille refusé", FBSEndShot::FreePast(Hero, FVector(400, 0, 100), Rib, Thick) < 0.1f);
	BS_NEAR("plan de l'autre côté libre", FBSEndShot::FreePast(Hero, FVector(-400, 0, 100), Rib, Thick), 1.f, 0.001f);
	BS_NEAR("à côté : rien ne gêne", FBSEndShot::FreeShare(FVector(0, 0, 100), FVector(0, 400, 100), BoxMin, BoxMax), 1.f, 0.001f);
	FBSEndShot::FPose Shoulder;
	Shoulder.Eye = FVector(400, 0, 120);
	Shoulder.Aim = FVector(0, 0, 120);
	Shoulder.FovDeg = 40.f;
	BS_NEAR("rien devant : image libre", FBSEndShot::Foreground(Shoulder, {FVector(-200, 0, 100)}, 60.f), 0.f, 0.001f);
	BS_TRUE("épaule au premier plan, à côté du trajet : elle mange l'image", FBSEndShot::Foreground(Shoulder, {FVector(270, 75, 120)}, 60.f) >= 0.4f);
	BS_TRUE("mais pas toute", FBSEndShot::Foreground(Shoulder, {FVector(270, 75, 120)}, 60.f) <= 0.6f);
	BS_NEAR("bien à l'écart : rien", FBSEndShot::Foreground(Shoulder, {FVector(200, 400, 120)}, 60.f), 0.f, 0.001f);
	BS_NEAR("boss au-delà de l'œil : rien ne gêne", FBSEndShot::FreeShare(FVector(0, 0, 100), FVector(90, 0, 100), BoxMin, BoxMax), 1.f, 0.001f);

	FBSVfxSheet Look;
	BS_TRUE("réglages lus", Sheet(TEXT("victory_stage"), Look));
	FVector Eye(0, 0, 0), Dir(0, 0, 0);
	const FBSEndShot Plain = From(Look, 0.f, Eye, Dir);
	FBSEndShot Turned = From(Look, 0.f, Eye, Dir);
	Turned.SetSwing(65.f);
	BS_TRUE("le contournement garde le raccord", (Turned.At(0.f).Eye - Eye).Size() < 0.5);
	const float Last = Plain.GetLastKey();
	FBSEndShot Cut = From(Look, 0.f, Eye, Dir);
	Cut.SetCut(true);
	BS_TRUE("coupe : le plan ne part pas de la caméra de jeu", (Cut.At(0.f).Eye - Eye).Size() > 100.0);
	BS_TRUE("coupe : il finit au même endroit", (Cut.At(Last).Eye - Plain.At(Last).Eye).Size() < 1.0);
	BS_TRUE("et arrive ailleurs", (Turned.At(Last).Eye - Plain.At(Last).Eye).Size() > 150.0);
	BS_NEAR("à la même hauteur", static_cast<float>(Turned.At(Last).Eye.Z), static_cast<float>(Plain.At(Last).Eye.Z), 1.f);

	FBSEndShot Raised = From(Look, 0.f, Eye, Dir);
	Raised.SetLift(28.f);
	BS_TRUE("la hauteur garde le raccord", (Raised.At(0.f).Eye - Eye).Size() < 0.5);
	BS_TRUE("et passe au-dessus", Raised.At(Last).Eye.Z > Plain.At(Last).Eye.Z + 100.0);

	FBSEndShot Close = From(Look, 0.f, Eye, Dir);
	Close.SetReach(0.5f);
	const FBSEndShot::FPose Near = Close.At(Last), Far = Plain.At(Last);
	BS_NEAR("plan serré : moitié de la distance", static_cast<float>((Near.Eye - Near.Aim).Size() / (Far.Eye - Far.Aim).Size()), 0.5f, 0.02f);

	FBSEndShot Still = From(Look, 0.f, Eye, Dir);
	Still.SetStill(true);
	BS_TRUE("plan fixe : aucun mouvement", (Still.At(0.f).Eye - Still.At(6.f).Eye).Size() < 0.01);
	BS_PASS;
}

BS_TEST(FBSEndStageCorpseTest, "BestSlayer.Presentation.EndStage.SortirDeLaDepouille")
{
	// Une carcasse de 6 m sur 3, le héros sous son ventre, plus près du flanc
	TArray<FVector> Body;
	for (int32 I = 0; I <= 6; ++I)
	{
		for (int32 K = 0; K <= 3; ++K) { Body.Add(FVector(I * 100.0, K * 100.0, 120.0)); }
	}
	const FVector Feet(300.0, 80.0, 0.0);
	const FVector Way = FBSEndShot::StepOut(Feet, Body, 150.f);
	BS_TRUE("il sort", Way.Size() > 1.0);
	BS_TRUE("par le flanc le plus proche", Way.Y < 0.0 && Way.Size() < 320.0);
	BS_TRUE("dehors, plus rien ne le pousse", FBSEndShot::StepOut(Feet + Way, Body, 150.f).Size() < 0.01);
	const FVector Other = FBSEndShot::StepOut(Feet, Body, 150.f, [&Way](const FVector& Go) { return FVector::DotProduct(Go, Way) <= 0.0; });
	BS_TRUE("un mur de ce côté : il sort de l'autre", !Other.IsNearlyZero() && FVector::DotProduct(Other, Way) <= 0.0);
	for (FVector& P : Body) { P.Z = 600.0; }
	BS_TRUE("un corps loin au-dessus de lui ne le pousse pas", FBSEndShot::StepOut(Feet, Body, 150.f).Size() < 0.01);
	BS_PASS;
}

BS_TEST(FBSEndStageFollowTest, "BestSlayer.Presentation.EndStage.Follow")
{
	using namespace BSEndStageTestKit;
	FBSVfxSheet Look;
	BS_TRUE("réglages lus", Sheet(TEXT("victory_stage"), Look));
	FVector Eye(0, 0, 0), Dir(0, 0, 0);
	FBSEndShot Shot = From(Look, 0.f, Eye, Dir);
	const FVector Landed = Feet + FVector(120, 40, -60);
	Shot.Follow(Landed, 0.016f);
	BS_TRUE("sans à-coup", (Shot.GetFeet() - Feet).Size() < 40.0);
	for (int32 I = 0; I < 180; ++I)
	{
		Shot.Follow(Landed, 1.f / 60.f);
	}
	BS_TRUE("le plan rejoint le héros", (Shot.GetFeet() - Landed).Size() < 2.0);
	BS_PASS;
}

BS_TEST(FBSEndStageLampTest, "BestSlayer.Presentation.EndStage.Lamps")
{
	using namespace BSEndStageTestKit;
	FBSVfxSheet Look;
	BS_TRUE("réglages lus", Sheet(TEXT("victory_stage"), Look));
	FVector Eye(0, 0, 0), Dir(0, 0, 0);
	const FBSEndShot Shot = From(Look, 20.f, Eye, Dir);
	const FVector View = Shot.At(4.f).Eye;
	const FVector Toward = FVector(View.X - Feet.X, View.Y - Feet.Y, 0.0).GetSafeNormal();
	const FVector Rim = Shot.LampAt(FVector(0.5, 2.0, -1.2), View);
	const FVector Fill = Shot.LampAt(FVector(-1.0, 1.7, 2.2), View);
	BS_TRUE("contre-jour derrière le héros", FVector::DotProduct(Rim - Feet, Toward) < -100.0);
	BS_TRUE("appoint devant", FVector::DotProduct(Fill - Feet, Toward) > 200.0);
	BS_NEAR("à hauteur de tête", static_cast<float>(Rim.Z - Feet.Z), 200.f, 0.1f);
	BS_PASS;
}

BS_TEST(FBSEndStageMotesTest, "BestSlayer.Presentation.EndStage.Motes")
{
	using namespace BSEndStageTestKit;
	const FVector Eye = Feet + FVector(500, 0, 150);
	for (const TCHAR* Block : {TEXT("victory_stage"), TEXT("defeat_stage")})
	{
		const bool bWon = FString(Block) == TEXT("victory_stage");
		FBSVfxSheet Look;
		BS_TRUE("réglages lus", Sheet(Block, Look));
		FBSEndMotes Air;
		Air.Load(Look);
		FBSVfxMesh First, FirstDust;
		BSEndFx::DrawMotes(First, FirstDust, Air, Feet, 0.f, 3.f, Eye, 10.f);
		BS_TRUE("déjà vivant à la première image", (bWon ? First : FirstDust).Vertices.Num() > 60);
		BS_EQ("une seule couche", (bWon ? FirstDust : First).Vertices.Num(), 0);
		bool bSane = true;
		for (int32 I = 0; I < 300; ++I)
		{
			FBSVfxMesh Glow, Dust;
			BSEndFx::DrawMotes(Glow, Dust, Air, Feet, static_cast<float>(I) / 20.f, 3.f, Eye, 10.f);
			const FBSVfxMesh& Used = bWon ? Glow : Dust;
			bSane = bSane && Used.Vertices.Num() > 60 && Used.Vertices.Num() < 3000;
			for (const FVector& V : Used.Vertices)
			{
				bSane = bSane && V.Z > Feet.Z - 15.0 && (V - Feet).Size() < 1300.0;
			}
		}
		BS_TRUE("nuage sain et borné", bSane);
		FBSVfxMesh Again, AgainDust;
		BSEndFx::DrawMotes(Again, AgainDust, Air, Feet, 0.f, 3.f, Eye, 10.f);
		BS_EQ("même image pour le même temps", Again.Vertices.Num() + AgainDust.Vertices.Num(), First.Vertices.Num() + FirstDust.Vertices.Num());
		BS_EQ("aucun réglage absent", Look.Missing.Num(), 0);
	}
	BS_PASS;
}

BS_TEST(FBSEndStageDissolveTest, "BestSlayer.Presentation.EndStage.Dissolve")
{
	FBSFlatJson Feedback;
	BS_TRUE("réglages lus", BSVfxTestData::Load(TEXT("feedback.json"), Feedback));
	FBSDissolveLook Look;
	Look.Load(Feedback, FBSFlatJson());
	BS_TRUE("activée", Look.bEnabled);
	// Intact à 0 : le point le plus bas (0) dépasse encore liseré et matière brûlée ; parti à 1
	BS_NEAR("intact au départ", Look.Threshold(0.f), -(Look.EdgeWidth + Look.CharWidth), 0.0001f);
	BS_NEAR("tout est parti à la fin", Look.Threshold(1.f), 1.f, 0.0001f);
	// Les pièces portées s'effacent quand le front les atteint : la lanterne du Soigneur avant ce qu'il a aux pieds
	BS_NEAR("lanterne entière au départ", Look.PartLeft(0.f, 1.2f), 1.f, 0.0001f);
	BS_NEAR("lanterne éteinte avec la tête", Look.PartLeft(0.25f, 1.2f), 0.f, 0.0001f);
	BS_NEAR("pièce basse encore entière à ce moment", Look.PartLeft(0.25f, 0.f), 1.f, 0.0001f);
	bool bFalls = true;
	for (int32 I = 0; I < 20; ++I)
	{
		for (int32 H = 0; H <= 4; ++H) { bFalls &= Look.PartLeft(0.05f * (I + 1), 0.25f * H) <= Look.PartLeft(0.05f * I, 0.25f * H); }
	}
	BS_TRUE("aucune ne revient", bFalls);
	BS_TRUE("plus rien ne flotte quand le corps est parti", Look.PartLeft(1.f, 0.f) <= 0.f && Look.PartLeft(1.f, 0.5f) <= 0.f && Look.PartLeft(1.f, 1.f) <= 0.f);
	BS_TRUE("la dissolution commence pendant la chute", Look.StartAt(1.2f) > 0.f && Look.StartAt(1.2f) < 1.2f);
	BS_TRUE("elle a toujours une durée", Look.EndAt(0.f) > Look.StartAt(0.f));
	FBSFlatJson Scene;
	Scene.AddNumber(TEXT("dissolve.edge_energy"), 0.15f);
	FBSDissolveLook Toned;
	Toned.Load(Feedback, Scene);
	BS_NEAR("presentation.json règle l'éclat du liseré", Toned.EdgeEnergy, 0.15f, 0.0001f);
	// Sans braise propre, tous partent dans la même braise crème ; avec, chaque type garde sa couleur jusqu'au cœur du liseré
	BS_NEAR("réglage absent : le cœur reste crème", Toned.HotOf(Toned.TintOf(TEXT("tank"))).B, Toned.Hot.B, 0.0001f);
	Scene.AddNumber(TEXT("dissolve.hot_tint"), 0.85f);
	Scene.AddText(TEXT("dissolve.body_colors.tank"), TEXT("#333B4A"));
	Scene.AddText(TEXT("dissolve.ember_colors.tank"), TEXT("#6388AE"));
	Scene.AddText(TEXT("dissolve.ember_colors.faucheur"), TEXT("#B8452E"));
	Toned.Load(Feedback, Scene);
	const FLinearColor Steel = Toned.HotOf(Toned.TintOf(TEXT("tank"))), Rust = Toned.HotOf(Toned.TintOf(TEXT("faucheur")));
	BS_TRUE("le Tank part en bleu acier, le Faucheur en rouille", Steel.B > 1.5f * Steel.R && Rust.R > 2.f * Rust.B);
	BS_TRUE("jamais crème", Steel.R < 0.4f * Toned.Hot.R && Rust.B < 0.4f * Toned.Hot.B);
	BS_PASS;
}

BS_TEST(FBSEndStageFallTest, "BestSlayer.Presentation.EndStage.ChuteDuBoss")
{
	FBSFallShot::FRules Rules;
	BS_NEAR("recul entier : champ voulu", FBSFallShot::Widened(Rules, 1.f), Rules.FovDeg, 0.01f);
	BS_TRUE("mur proche : champ ouvert, jamais au-delà du plafond", FBSFallShot::Widened(Rules, 0.8f) > Rules.FovDeg + 5.f && FBSFallShot::Widened(Rules, 0.2f) <= Rules.FovMaxDeg);
	BS_NEAR("recul de 80 % : même largeur au sol", 0.8f * FMath::Tan(FMath::DegreesToRadians(FBSFallShot::Widened(Rules, 0.8f)) * 0.5f), FMath::Tan(FMath::DegreesToRadians(Rules.FovDeg) * 0.5f), 0.001f);
	BS_TRUE("cadrage tenu avant le plafond, perdu bien plus près", FBSFallShot::Framed(Rules, 0.8f) > 0.9f && FBSFallShot::Framed(Rules, 0.3f) < 0.5f && FBSFallShot::Framed(Rules, 1.f) > FBSFallShot::Framed(Rules, 0.8f));
	for (const float Tall : {260.f, 480.f, 800.f})
	{
		for (const float Gap : {0.f, 180.f, 600.f, 1500.f})
		{
			FBSFallShot::FScene Scene;
			Scene.Boss = FVector(400, -900, 120);
			Scene.Hero = Scene.Boss + FVector(Gap * 0.6, Gap * 0.8, 0);
			Scene.GroundZ = 120.f;
			Scene.TallCm = Tall;
			for (const FBSFallShot::FPlace& Place : FBSFallShot::Places())
			{
				const float Taste = FBSFallShot::Taste(Place);
				BS_TRUE("préférence entre 0,5 et 1", Taste > 0.5f && Taste <= 1.f);
				const FBSEndShot::FPose Start = FBSFallShot::At(Rules, Scene, Place, 0.f, false);
				const FVector Way = (Start.Aim - Start.Eye).GetSafeNormal();
				const float Half = Rules.FovDeg * 0.5f;
				const auto Off = [&](const FVector& P)
				{
					const FVector D = (P - Start.Eye).GetSafeNormal();
					return FMath::RadiansToDegrees(FMath::Abs(FMath::Asin(FMath::Clamp(static_cast<float>(D.Z), -1.f, 1.f)) - FMath::Asin(FMath::Clamp(static_cast<float>(Way.Z), -1.f, 1.f))));
				};
				if (Place.LiftDeg < 0.f)
				{
					BS_TRUE("tête du boss dans l'image", Off(Scene.Boss + FVector(0, 0, Tall)) < Half + 1.f);
					BS_TRUE("pieds du boss dans l'image", Off(Scene.Boss) < Half + 1.f);
				}
				FVector Last = Start.Eye;
				for (int32 I = 0; I <= 300; ++I)
				{
					const FBSEndShot::FPose P = FBSFallShot::At(Rules, Scene, Place, static_cast<float>(I) / 60.f, false);
					BS_TRUE("jamais sous le sol", P.Eye.Z >= Scene.GroundZ + Rules.FloorCm - 0.1);
					BS_TRUE("aucun saut", (P.Eye - Last).Size() < 12.0);
					BS_TRUE("le héros ne touche pas l'objectif", FVector(P.Eye.X - Scene.Hero.X, P.Eye.Y - Scene.Hero.Y, 0).Size() > 150.0);
					Last = P.Eye;
				}
				const FBSEndShot::FPose A = FBSFallShot::At(Rules, Scene, Place, 0.f, true), B = FBSFallShot::At(Rules, Scene, Place, 3.f, true);
				BS_TRUE("plans réduits : image fixe", (A.Eye - B.Eye).Size() < 0.01 && (A.Aim - B.Aim).Size() < 0.01);
			}
		}
	}
	BS_PASS;
}
