#include "BSTestMacros.h"

#if defined(BS_CLOUD_TESTS) || WITH_DEV_AUTOMATION_TESTS

#include "BSHeroTestData.h"
#include "Hero/Control/BSHeroAimRules.h"
#include "Hero/Control/BSHeroCameraRules.h"
#include "Hero/Control/BSHeroInput.h"
#include "Hero/Control/BSHeroKeyGate.h"
#include "Hero/Control/BSHeroLean.h"

// Visée, aide à la manette, caméra, entrées, bots et penché (GDD controleur-heros, feedback-et-juice). Valeurs attendues
// reprises des tests GdUnit : aim_rules_test, aim_assist_rules_test, cast_camera_test, camera_shoulder_test.

namespace
{
	FBSHeroCameraConfig ControlCamera()
	{
		FBSFlatJson Controller, Feedback;
		TArray<FString> Errors;
		FBSHeroCameraConfig Out;
		BSHeroTestData::Load(TEXT("hero_controller.json"), Controller);
		BSHeroTestData::Load(TEXT("feedback.json"), Feedback);
		Out.Load(Controller, Feedback, Errors);
		return Out;
	}

	/** Direction décalée de Deg vers la droite de +X. */
	FVector ControlDir(float Deg)
	{
		return FBSHeroAimRules::Direction({Deg, 0.f});
	}
}

BS_TEST(FBSHeroControlDataTest, "BestSlayer.HeroControl.DonneesCompletes")
{
	FBSFlatJson Controller, Feedback;
	TArray<FString> Errors;
	BS_TRUE("hero_controller.json lu", BSHeroTestData::Load(TEXT("hero_controller.json"), Controller));
	BS_TRUE("feedback.json lu", BSHeroTestData::Load(TEXT("feedback.json"), Feedback));
	FBSHeroAimConfig Aim;
	Aim.Load(Controller, Errors);
	FBSHeroCameraConfig Cam;
	Cam.Load(Controller, Feedback, Errors);
	BS_EQ("aucune clé manquante", Errors.Num(), 0);
	BS_TRUE("aide à la visée présente", Aim.bAssist);
	BS_TRUE("recul en mêlée présent", Cam.bCrowd);
	BS_PASS;
}

BS_TEST(FBSHeroControlAimTest, "BestSlayer.HeroControl.ViseeCorrigeLaParallaxe")
{
	const FVector Origin(0.0, 0.0, 120.0);
	const FBSAimAngles Up = FBSHeroAimRules::AimFrom(Origin, FVector(1000.0, 1000.0, 1120.0), FVector(1.0, 0.0, 0.0), 200.f);
	BS_NEAR("lacet à droite", Up.YawDeg, 45.0, 0.01);
	BS_NEAR("tangage vers le haut", Up.PitchDeg, 35.264, 0.01);
	const FBSAimAngles Near = FBSHeroAimRules::AimFrom(Origin, FVector(50.0, 50.0, 0.0), FVector(0.0, 1.0, 0.0), 200.f);
	BS_NEAR("point trop proche : axe de la caméra", Near.YawDeg, 90.0, 0.01);
	const FVector D = FBSHeroAimRules::Direction(Up);
	BS_NEAR("aller-retour", (D - FVector(1.0, 1.0, 1.0).GetSafeNormal()).Size(), 0.0, 0.0001);
	BS_PASS;
}

// Défaut C03 du contrôle AAA : viser l'axe de la caméra depuis la poitrine rate la cible. La caméra est derrière et à
// droite ; à 2, 3 et 4,5 m, le coup doit partir à moins de 2° de la cible visée.
BS_TEST(FBSHeroControlParallaxTest, "BestSlayer.HeroControl.ErreurSousDeuxDegres")
{
	const FVector Chest(0.0, 0.0, 120.0);
	const FVector Lens(-390.0, 110.0, 230.0);
	constexpr double Radius = 40.0;
	for (const double Dist : {120.0, 200.0, 300.0, 450.0})
	{
		// L'écran est centré sur le corps : le rayon touche sa peau, devant son axe et de côté
		const FVector Body(Dist, 0.0, 110.0);
		const FVector Axis = (Body - Lens).GetSafeNormal();
		const float Skin = static_cast<float>((Body - Lens).Size() - Radius);
		const float Depth = FBSHeroAimRules::BodyDepth(Lens, Axis, Body, static_cast<float>(Radius), Skin);
		const FVector Point = Lens + Axis * static_cast<double>(Depth);
		const FBSAimAngles Aim = FBSHeroAimRules::AimFrom(Chest, Point, Axis, 50.f);
		BS_TRUE("visée du corps sous 0,5°", FBSHeroAimRules::AngleDeg(FBSHeroAimRules::Direction(Aim), Body - Chest) < 0.5f);
		BS_TRUE("l'axe brut de la caméra se trompait", FBSHeroAimRules::AngleDeg(Axis, Body - Chest) > 8.f);
	}
	BS_NEAR("jamais devant la peau", FBSHeroAimRules::BodyDepth(FVector::ZeroVector, FVector(1.0, 0.0, 0.0), FVector(10.0, 0.0, 0.0), 40.f, 60.f), 60.0, 0.001);
	BS_NEAR("jamais derrière le corps", FBSHeroAimRules::BodyDepth(FVector::ZeroVector, FVector(1.0, 0.0, 0.0), FVector(900.0, 0.0, 0.0), 40.f, 60.f), 140.0, 0.001);
	BS_PASS;
}

BS_TEST(FBSHeroControlAssistTest, "BestSlayer.HeroControl.AideALaVisee")
{
	const FVector Cam = FVector::ZeroVector;
	const FVector Dir(1.0, 0.0, 0.0);
	const TArray<FVector> Points = {ControlDir(4.f) * 10.0, ControlDir(-2.f) * 10.0, ControlDir(20.f) * 5.0};
	BS_EQ("la plus proche du centre", FBSHeroAimRules::Pick(Cam, Dir, Points, 6.f, 30.f), 1);
	BS_EQ("hors de portée", FBSHeroAimRules::Pick(Cam, Dir, Points, 6.f, 8.f), -1);
	BS_NEAR("plein ralenti au centre", FBSHeroAimRules::Slowdown(0.f, 6.f, 0.55f), 0.55, 0.0001);
	BS_NEAR("moitié à mi-cône", FBSHeroAimRules::Slowdown(3.f, 6.f, 0.55f), 0.775, 0.0001);
	BS_NEAR("rien au bord", FBSHeroAimRules::Slowdown(6.f, 6.f, 0.55f), 1.0, 0.0001);
	const FBSAimAngles Err = FBSHeroAimRules::ErrorTo(Cam, Dir, Points[0]);
	BS_NEAR("écart à droite positif", Err.YawDeg, 4.0, 0.001);
	const FBSAimAngles Pull = FBSHeroAimRules::Pull({4.f, 0.f}, 1.f, 14.f, 1.f / 60.f);
	BS_NEAR("collage borné", Pull.YawDeg, 14.0 / 60.0, 0.0001);
	BS_NEAR("jamais au-delà de la cible", FBSHeroAimRules::Pull({0.05f, 0.f}, 1.f, 14.f, 1.f / 60.f).YawDeg, 0.05, 0.0001);
	BS_NEAR("stick lâché : rien", FBSHeroAimRules::Pull({4.f, 0.f}, 0.f, 14.f, 1.f / 60.f).YawDeg, 0.0, 0.0001);
	BS_PASS;
}

BS_TEST(FBSHeroControlKeyGateTest, "BestSlayer.HeroControl.ToucheGardeeDansUnMenu")
{
	const FString Trigger(TEXT("Gamepad_RightTrigger"));
	const FString Mouse(TEXT("LeftMouseButton"));
	const FString Bottom(TEXT("Gamepad_FaceButton_Bottom"));
	FBSHeroKeyGate Gate;
	Gate.Down(Trigger, BSHeroButton::Attack, false);
	BS_TRUE("en jeu : rien n'est retenu", Gate.Allows(BSHeroButton::Attack));
	Gate.Down(Bottom, BSHeroButton::Jump, false); // « Reprendre »
	Gate.Resume();
	Gate.Down(Trigger, BSHeroButton::Attack, true);
	BS_FALSE("gâchette gardée : pas de coup à la reprise", Gate.Allows(BSHeroButton::Attack));
	BS_FALSE("A gardé sur Reprendre : pas de saut", Gate.Allows(BSHeroButton::Jump));
	BS_TRUE("les autres boutons restent libres", Gate.Allows(BSHeroButton::Dash));
	Gate.Up(Trigger);
	Gate.Down(Trigger, BSHeroButton::Attack, false);
	BS_TRUE("relâchée puis pressée : elle frappe", Gate.Allows(BSHeroButton::Attack));
	Gate.Resume();
	Gate.Down(Trigger, BSHeroButton::Attack, false);
	BS_TRUE("relâchement perdu : le nouvel appui compte quand même", Gate.Allows(BSHeroButton::Attack));
	FBSHeroKeyGate Lost; // clic tenu, relâché hors du jeu, puis reprise à la manette (C29)
	Lost.Down(Mouse, BSHeroButton::Attack, false);
	Lost.Resume();
	BS_FALSE("clic perdu : retenu", Lost.Allows(BSHeroButton::Attack));
	Lost.Down(Trigger, BSHeroButton::Attack, false);
	BS_TRUE("la gâchette frappe au premier appui", Lost.Allows(BSHeroButton::Attack));
	Lost.Up(Trigger);
	Lost.Clear();
	BS_TRUE("fenêtre quittée : plus rien n'est retenu", Lost.Allows(BSHeroButton::Attack));
	FBSHeroInputBuffer Silent;
	BS_FALSE("tampon que personne ne remplit : muet", Silent.IsFed());
	Silent.SetMove(FVector2D::ZeroVector);
	BS_TRUE("tampon rempli, même au repos : il parle", Silent.IsFed());
	Gate.Up(Mouse); // jamais pressée : sans effet
	Gate.Up(Bottom);
	BS_TRUE("saut rendu au relâchement", Gate.Allows(BSHeroButton::Jump));
	Gate.Down(Mouse, BSHeroButton::Attack, false);
	Gate.Resume(); // clic dont le relâchement s'est perdu hors du jeu
	Gate.Up(Trigger);
	Gate.Down(Trigger, BSHeroButton::Attack, false);
	BS_TRUE("l'autre touche du même bouton frappe au premier appui", Gate.Allows(BSHeroButton::Attack));
	Gate.Resume();
	Gate.Clear();
	BS_TRUE("fenêtre quittée : rien ne reste retenu", Gate.Allows(BSHeroButton::Attack));
	BS_PASS;
}

BS_TEST(FBSHeroControlShoulderTest, "BestSlayer.HeroControl.EpauleDevantUnMur")
{
	BS_NEAR("place libre", FBSHeroCameraRules::ShoulderTarget(1.1f, 1.f, 9.f, 0.3f), 1.1, 0.0001);
	BS_NEAR("mur à 0,8 m", FBSHeroCameraRules::ShoulderTarget(1.1f, 1.f, 0.8f, 0.3f), 0.5, 0.0001);
	BS_NEAR("contre le mur", FBSHeroCameraRules::ShoulderTarget(1.1f, 1.f, 0.1f, 0.3f), 0.0, 0.0001);
	BS_NEAR("rentre d'un coup", FBSHeroCameraRules::ShoulderStep(1.1f, 0.2f, 6.f, 0.016f), 0.2, 0.0001);
	const float Out = FBSHeroCameraRules::ShoulderStep(0.2f, 1.1f, 6.f, 0.016f);
	BS_TRUE("ressort en douceur", Out > 0.2f && Out < 0.4f);
	// Regard au plafond en mêlée : rien ne s'accumule, le premier geste vers le bas se voit
	const float Stuck = FBSHeroCameraRules::UserPitch(40.f, -14.f, -60.f, 40.f);
	BS_NEAR("tangage borné au plafond", Stuck, 40.0, 0.0001);
	BS_NEAR("ailleurs, retiré exactement", FBSHeroCameraRules::UserPitch(-24.f, -14.f, -60.f, 40.f), -10.0, 0.0001);
	// Retour après une mort : la somme rendue est exacte et ne dépend pas de ce que fait la souris
	float Left = 30.f;
	float Given = 0.f;
	for (int32 I = 0; I < 120; ++I) { Given += FBSHeroCameraRules::TakeShare(Left, 7.f, 1.f / 60.f); }
	BS_NEAR("tangage rendu en entier", Given, 30.0, 0.001);
	BS_NEAR("plus rien à rendre après 2 s", Left, 0.0, 1e-9);
	BS_PASS;
}

BS_TEST(FBSHeroControlCrowdTest, "BestSlayer.HeroControl.ReculEnMelee")
{
	const FBSHeroCameraConfig C = ControlCamera();
	const TArray<FVector> One = {FVector(1.0, 0.0, 0.0)};
	TArray<FVector> Five;
	for (int32 I = 0; I < 5; ++I)
	{
		Five.Add(ControlDir(72.f * static_cast<float>(I)) * 1.2);
	}
	const float Alone = FBSHeroCameraRules::CrowdWeight(FVector::ZeroVector, One, C.CrowdRadiusM, C.CrowdStart, C.CrowdFull);
	const float Packed = FBSHeroCameraRules::CrowdWeight(FVector::ZeroVector, Five, C.CrowdRadiusM, C.CrowdStart, C.CrowdFull);
	BS_NEAR("un seul ennemi : aucun recul", Alone, 0.0, 0.0001);
	BS_TRUE("cinq au contact : la caméra recule", Packed > 0.5f);
	FBSHeroCrowdPull Pull;
	for (int32 I = 0; I < 60; ++I) { Pull.Step(Packed, C, 1.f / 60.f); }
	const float Up = Pull.Weight;
	BS_TRUE("recul fait en une seconde", Up > Packed * 0.95f);
	for (int32 I = 0; I < 10; ++I) { Pull.Step(0.f, C, 1.f / 60.f); }
	BS_NEAR("palier : pas de pompage", Pull.Weight, Up, 0.0001);
	for (int32 I = 0; I < 600; ++I) { Pull.Step(0.f, C, 1.f / 60.f); }
	BS_TRUE("retour complet", Pull.Weight < 0.01f);
	BS_NEAR("plongée bornée", FBSHeroCameraRules::PitchAssist(-55.f, -14.f, -60.f, 40.f), -5.0, 0.0001);
	BS_PASS;
}

BS_TEST(FBSHeroControlCastTest, "BestSlayer.HeroControl.PlanDUltime")
{
	FBSHeroCastConfig Config;
	Config.bValid = true;
	Config.ZoomFovDeg = -12.f; Config.ZoomDistanceM = -1.5f; Config.SnapFovDeg = 10.f; Config.SnapDistanceM = 1.2f;
	Config.SnapS = 0.08f; Config.SettleS = 0.4f; Config.MaxHoldS = 0.5f;
	FBSHeroCastCamera Cast;
	Cast.Begin(1.f, Config);
	BS_TRUE("se resserre", Cast.Tick(0.5f).X < 0.0);
	const FVector2D Full = Cast.Tick(0.5f);
	BS_NEAR("resserré à fond", Full.X, -12.0, 0.01);
	BS_NEAR("bras raccourci", Full.Y, -1.5, 0.01);
	Cast.Release();
	BS_NEAR("éjectée plus large", Cast.Tick(0.08f).X, 10.0, 0.05);
	Cast.Tick(0.41f);
	BS_FALSE("revenue", Cast.IsActive());
	Cast.Release();
	BS_FALSE("vague sans préparation : pas de recul", Cast.IsActive());
	Cast.Begin(0.5f, Config);
	for (int32 I = 0; I < 120; ++I) { Cast.Tick(1.f / 60.f); }
	BS_FALSE("frappe jamais venue : libérée seule", Cast.IsActive());
	FBSFlatJson Severe;
	BSHeroTestData::Load(TEXT("heroes/severe.json"), Severe);
	Config.Load(Severe);
	BS_TRUE("Sévère a son plan", Config.bValid);
	BS_PASS;
}

BS_TEST(FBSHeroControlInputTest, "BestSlayer.HeroControl.AppuisJamaisPerdus")
{
	FBSHeroInputBuffer Buffer;
	Buffer.SetMove(FVector2D(3.0, 4.0));
	Buffer.Press(BSHeroButton::Dash);
	Buffer.Press(BSHeroButton::Attack);
	const FBSHeroInputFrame First = Buffer.Build(7, 90.f);
	BS_EQ("numéro du pas", First.Tick, 7);
	BS_TRUE("dash et attaque dans la trame", First.Has(BSHeroButton::Dash) && First.Has(BSHeroButton::Attack));
	BS_TRUE("attaque tenue", First.IsHeld(BSHeroButton::Attack));
	BS_NEAR("déplacement borné à 1", First.Move.Size(), 1.0, 0.0001);
	const FVector World = First.WorldMove();
	BS_NEAR("lacet 90 : l'avant est +Y", World.Y, 0.8, 0.0001);
	BS_NEAR("et la droite −X", World.X, -0.6, 0.0001);
	const FBSHeroInputFrame Second = Buffer.Build(8, 90.f);
	BS_EQ("un appui ne sert qu'une fois", static_cast<int32>(Second.Buttons), 0);
	Buffer.Hold();
	Buffer.Press(BSHeroButton::Skill);
	BS_NEAR("menu ouvert : héros immobile", Buffer.Build(9, 0.f).Move.Size(), 0.0, 0.0001);
	Buffer.ReleaseHold();
	BS_EQ("rien ne part à la fermeture", static_cast<int32>(Buffer.Build(10, 0.f).Buttons), 0);
	// Trame en retard : la charge tient, le héros court toujours, aucun appui ne se répète
	FBSHeroInputFrame Late = FBSHeroInputFrame::Make(41, FVector2D(0.0, 1.0), 30.f, BSHeroButton::Dash, BSHeroButton::Attack);
	Late.SetAim(12.f, -5.f);
	const FBSHeroInputFrame Again = FBSHeroInputFrame::Repeat(Late);
	BS_TRUE("attaque toujours tenue", Again.IsHeld(BSHeroButton::Attack));
	BS_FALSE("dash pas répété", Again.Has(BSHeroButton::Dash));
	BS_NEAR("déplacement gardé", Again.Move.Y, 1.0, 1e-6);
	BS_NEAR("visée gardée", Again.AimYawDeg, 12.0, 1e-6);
	BS_EQ("pas suivant", Again.Tick, 42);
	// 144 i/s : 24 images pour 10 pas ; 30 i/s : 2 pas par image. Numéros sans trou ni doublon, un appui parti une seule fois
	for (const bool bFast : {true, false})
	{
		FBSHeroFrameClock Clock;
		int32 NextTick = 0;
		int32 Presses = 0;
		float Time = 0.f;
		for (int32 I = 0; I < 48; ++I)
		{
			Time += bFast ? 60.f / 144.f : 2.f;
			const int32 Steps = FMath::FloorToInt(Time);
			Time -= static_cast<float>(Steps);
			const uint32 Pressed = I == 7 ? BSHeroButton::Dash : 0u;
			for (const FBSHeroInputFrame& One : Clock.Emit(FBSHeroInputFrame::Make(0, FVector2D(0.0, 1.0), 0.f, Pressed), Steps))
			{
				BS_EQ("numéro suivant", One.Tick, NextTick);
				++NextTick;
				Presses += One.Has(BSHeroButton::Dash) ? 1 : 0;
			}
		}
		BS_TRUE("une trame par pas", bFast ? (NextTick >= 19 && NextTick <= 20) : NextTick == 96);
		BS_EQ("un seul dash", Presses, 1);
	}
	FBSHeroInputFrame Aimed = Second;
	BS_NEAR("sans visée : dans l'axe", Aimed.FacingYawDeg(), 90.0, 0.0001);
	Aimed.SetAim(30.f, -10.f);
	BS_NEAR("avec visée", Aimed.FacingYawDeg(), 30.0, 0.0001);
	BS_PASS;
}

BS_TEST(FBSHeroControlBotTest, "BestSlayer.HeroControl.BotDeterministe")
{
	FBSHeroBotScript A, B;
	A.Configure(2);
	B.Configure(2);
	int32 Attacks = 0, Dashes = 0, Skills = 0, Ultimates = 0, Still = 0;
	for (int32 I = 0; I < 1200; ++I)
	{
		const FBSHeroInputFrame F = A.Next();
		const FBSHeroInputFrame G = B.Next();
		if (F.Buttons != G.Buttons || F.YawDeg != G.YawDeg) { BS_TRUE("mêmes trames", false); }
		Attacks += F.Has(BSHeroButton::Attack) ? 1 : 0;
		Dashes += F.Has(BSHeroButton::Dash) ? 1 : 0;
		Skills += F.Has(BSHeroButton::Skill) ? 1 : 0;
		Ultimates += F.Has(BSHeroButton::Ultimate) ? 1 : 0;
		Still += F.Move.Size() < 0.01 ? 1 : 0;
	}
	BS_EQ("dashs", Dashes, 8);
	BS_EQ("compétences", Skills, 4);
	BS_EQ("ultimes", Ultimates, 2);
	BS_TRUE("frappe sans cesse", Attacks > 60);
	BS_EQ("pauses sur place", Still, 300);
	FBSHeroInputFrame Go;
	const TArray<FBSDownedAlly> Downs = {{1, FVector(0.0, 0.0, 0.0)}, {3, FVector(0.0, 600.0, 0.0)}};
	BS_TRUE("va relever", FBSHeroBotScript::ReviveFrame(FVector::ZeroVector, Downs, 1, Go));
	BS_NEAR("vers l'allié", Go.WorldMove().Y, 1.0, 0.0001);
	BS_FALSE("trop loin : non", FBSHeroBotScript::ReviveFrame(FVector(0.0, -9000.0, 0.0), Downs, 1, Go));
	BS_PASS;
}

BS_TEST(FBSHeroControlLeanTest, "BestSlayer.HeroControl.PencheDansLeMouvement")
{
	FBSFlatJson Feedback;
	BSHeroTestData::Load(TEXT("feedback.json"), Feedback);
	FBSHeroLean Lean;
	Lean.Load(Feedback);
	BS_TRUE("actif dans les données", Lean.IsEnabled());
	FVector Pos = FVector::ZeroVector;
	Lean.Tick(Pos, 90.f, false, false, 1.f / 60.f);
	for (int32 I = 0; I < 12; ++I) { Pos.Y += 7.0 / 60.0; Lean.Tick(Pos, 90.f, false, false, 1.f / 60.f); }
	BS_TRUE("élan : buste vers l'avant", Lean.GetLeanDeg().X > 1.0);
	BS_NEAR("pas de roulis en ligne droite", Lean.GetLeanDeg().Y, 0.0, 0.01);
	for (int32 I = 0; I < 6; ++I) { Pos.X -= 7.0 / 60.0; Lean.Tick(Pos, 90.f, false, false, 1.f / 60.f); }
	BS_TRUE("virage à droite : penche à droite", Lean.GetLeanDeg().Y > 0.5);
	const double Before = FMath::Abs(static_cast<float>(Lean.GetLeanDeg().X));
	Lean.Tick(Pos + FVector(30.0, 0.0, 0.0), 90.f, false, false, 1.f / 60.f);
	BS_TRUE("réapparition : aucune bascule", FMath::Abs(static_cast<float>(Lean.GetLeanDeg().X)) <= Before + 0.01);
	// 144 i/s avec une cadence irrégulière : en pleine course, le corps reste posé (moins de 0,1° entre deux images)
	FBSHeroLean Fast;
	Fast.Load(Feedback);
	Pos = FVector::ZeroVector;
	float LastDeg = 0.f;
	float Worst = 0.f;
	float Moved = 1.f / 144.f;
	for (int32 I = 0; I < 288; ++I)
	{
		const float Dt = I % 3 == 0 ? 1.f / 120.f : 1.f / 155.f;
		Pos.X += 7.0 * static_cast<double>(Moved); // la position suit l'image d'avant
		Moved = Dt;
		Fast.Tick(Pos, 0.f, false, false, Dt);
		const float Now = static_cast<float>(Fast.GetLeanDeg().X);
		if (I > 144) { Worst = FMath::Max(Worst, FMath::Abs(Now - LastDeg)); }
		LastDeg = Now;
	}
	BS_NEAR("pas de tremblement à haute cadence", Worst, 0.0, 0.1);
	BS_PASS;
}

#endif
