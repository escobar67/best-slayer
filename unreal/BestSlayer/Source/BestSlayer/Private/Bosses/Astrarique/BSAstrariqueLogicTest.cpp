// Tests de l'Astrarique : garde et coque, Orbites, Pendule, Alignement, Cadran, sur les valeurs de bosses.json
// (GDD design/gdd/boss-scriptes.md ; mêmes scénarios que tests/unit/bosses/boss_guard_test.gd et
// tests/integration/bosses/boss_new_attacks_test.gd).
// Unreal : UnrealEditor-Cmd.exe "<abs>/BestSlayer.uproject" -ExecCmds="Automation RunTests BestSlayer.Bosses.Astrarique; Quit" -unattended -nullrhi
// Cloud (logique pure, sans Unreal) : bash unreal/tools/cloud-tests/run.sh astrarique
// Unités : mètres et secondes, comme les JSON (l'acteur passe des cm). Pas fixe de 1/60 s, comme ABSBossBase::StepBoss.

#include "../../Tests/BSTestMacros.h"

#if defined(BS_CLOUD_TESTS) || WITH_DEV_AUTOMATION_TESTS

#include "BSAstrariqueTestData.h"
#include "Bosses/Astrarique/BSAstrariqueLogic.h"

namespace BSAstrariqueTest
{
	constexpr float Dt = 1.f / 60.f;
	constexpr float TwoPi = 6.28318530718f;
	inline float Orbit(const TCHAR* Key) { return BSAstrariqueTestData::Attack(TEXT("orbits"), Key, -1.f); }
	inline float Pend(const TCHAR* Key) { return BSAstrariqueTestData::Attack(TEXT("pendulum"), Key, -1.f); }
	inline float AlignN(const TCHAR* Key) { return BSAstrariqueTestData::Attack(TEXT("alignment"), Key, -1.f); }
	inline float Dial(const TCHAR* Key) { return BSAstrariqueTestData::Attack(TEXT("dial"), Key, -1.f); }
	/** Portée d'un orbe : son rayon et celui du héros. */
	inline float Reach() { return Orbit(TEXT("orb_radius")) + Orbit(TEXT("hero_radius")); }

	inline FBSAstrariquePendulum MakePendulum(bool bPhase2)
	{
		FBSAstrariquePendulum P;
		P.Total = FMath::RoundToInt(Pend(bPhase2 ? TEXT("lines_phase2") : TEXT("lines")));
		P.Gap = Pend(TEXT("gap"));
		P.Telegraph = FMath::Max(Pend(TEXT("line_telegraph")), BSAstrariqueTestData::MinTelegraph());
		P.Length = Pend(TEXT("length"));
		P.HalfWidth = Pend(TEXT("width")) * 0.5f;
		return P;
	}
}

BS_TEST(FBSAstrariqueDataTest, "BestSlayer.Bosses.Astrarique.DataReadAndTelegraphsReadable")
{
	using namespace BSAstrariqueTest;
	const float MinT = BSAstrariqueTestData::MinTelegraph();
	BS_TRUE("min_telegraph lu", MinT > 0.f);
	BS_TRUE("Orbites ≥ télégraphe minimal", Orbit(TEXT("windup")) >= MinT);
	BS_TRUE("Pendule ≥ télégraphe minimal", Pend(TEXT("windup")) >= MinT && Pend(TEXT("line_telegraph")) >= MinT);
	BS_TRUE("Alignement ≥ télégraphe minimal", AlignN(TEXT("windup")) >= MinT);
	BS_TRUE("Cadran ≥ télégraphe minimal", Dial(TEXT("windup")) >= MinT && Dial(TEXT("second_delay")) >= MinT);
	BS_EQ("Deux anneaux en phase 1", BSAstrariqueTestData::Rings(1).Num(), 2);
	BS_EQ("Un de plus en phase 2", BSAstrariqueTestData::Rings(2).Num(), 3);
	BS_TRUE("Taille de coque lue", BSAstrariqueTestData::Root(TEXT("guard.shell_size_1"), -1.f) > 0.f);
	BS_PASS;
}

BS_TEST(FBSAstrariqueGuardMultTest, "BestSlayer.Bosses.Astrarique.GuardReducesDamageWhenClosed")
{
	const float Mult = BSAstrariqueTestData::Root(TEXT("guard.closed_damage_mult"), -1.f);
	BS_TRUE("Jamais intouchable", Mult > 0.f && Mult < 1.f);
	BS_NEAR("Fermée : part des données", BSAstrariqueMath::GuardMult(true, Mult), Mult, 1e-5);
	BS_NEAR("Ouverte : tout", BSAstrariqueMath::GuardMult(false, Mult), 1.0, 1e-6);
	BS_NEAR("Borné à 1", BSAstrariqueMath::GuardMult(true, 3.f), 1.0, 1e-6);
	BS_NEAR("Borné à 0", BSAstrariqueMath::GuardMult(true, -1.f), 0.0, 1e-6);
	BS_TRUE("Sans donnée : jamais 0", BSAstrariqueMath::DefaultClosedMult > 0.f);
	BS_PASS;
}

BS_TEST(FBSAstrariqueApproachTest, "BestSlayer.Bosses.Astrarique.ApproachFadesAndSnaps")
{
	BS_NEAR("Moitié du fondu", BSAstrariqueMath::Approach(0.f, 1.f, 0.1f, 0.2f), 0.5, 1e-5);
	BS_NEAR("Ne dépasse pas", BSAstrariqueMath::Approach(0.9f, 1.f, 0.1f, 0.2f), 1.0, 1e-6);
	BS_NEAR("Descend aussi", BSAstrariqueMath::Approach(1.f, 0.f, 0.1f, 0.2f), 0.5, 1e-5);
	BS_NEAR("Sans fondu : direct", BSAstrariqueMath::Approach(1.f, 0.f, 0.1f, 0.f), 0.0, 1e-6);
	BS_PASS;
}

BS_TEST(FBSAstrariqueShellTest, "BestSlayer.Bosses.Astrarique.ShellFollowsGuard")
{
	using namespace BSAstrariqueTest;
	FBSAstrariqueShell Shell;
	// Entrée en scène : pas de coque, pas d'éclat
	Shell.Tick(true, true, false, false, Dt);
	BS_FALSE("Entrée : invisible", Shell.IsVisible());
	for (int32 i = 0; i < 30; ++i) { Shell.Tick(true, false, false, false, Dt); }
	BS_NEAR("Fermée : pleine", Shell.ShownAlpha(), 1.0, 1e-5);
	Shell.Tick(true, false, false, true, Dt);
	BS_TRUE("Coup encaissé fermé : elle s'illumine", Shell.Flash > 0.9f);
	for (int32 i = 0; i < 60; ++i) { Shell.Tick(true, false, false, false, Dt); }
	BS_NEAR("L'éclat retombe", Shell.Flash, 0.0, 1e-6);
	Shell.Tick(false, false, false, false, Dt);
	BS_TRUE("Ouverture : éclat plus fort qu'un coup", Shell.Flash > 1.f);
	Shell.Tick(false, false, false, true, Dt);
	BS_TRUE("Un coup ouverte ne la rallume pas", Shell.Flash < Shell.OpenBurst);
	for (int32 i = 0; i < 90; ++i) { Shell.Tick(false, false, false, false, Dt); }
	BS_FALSE("Ouverte : plus rien", Shell.IsVisible());
	// Morte fermée : pas d'éclat d'ouverture
	for (int32 i = 0; i < 30; ++i) { Shell.Tick(true, false, false, false, Dt); }
	Shell.Tick(true, false, true, false, Dt);
	BS_NEAR("Mort : sans éclat", Shell.Flash, 0.0, 1e-6);
	BS_PASS;
}

BS_TEST(FBSAstrariqueOrbitsGapsTest, "BestSlayer.Bosses.Astrarique.OrbitsLeaveGapsAndSafeBands")
{
	using namespace BSAstrariqueTest;
	const TArray<FBSAstrariqueRing> Rings = BSAstrariqueTestData::Rings(2);
	FBSAstrariqueOrbits Orbits;
	Orbits.Begin(FVector(3.f, -2.f, 0.f), Rings);
	int32 Expected = 0;
	for (const FBSAstrariqueRing& R : Rings) { Expected += R.Count - R.Gaps; }
	BS_EQ("Orbes = places moins trous", Orbits.Orbs.Num(), Expected);
	for (int32 i = 0; i < Orbits.Orbs.Num(); ++i)
	{
		BS_NEAR("Reste sur son anneau", (Orbits.Position(i, 1.7f) - Orbits.Center).Size(), Rings[Orbits.Orbs[i].Ring].Radius, 1e-3);
		const FVector Step = Orbits.Position(i, 1.71f) - Orbits.Position(i, 1.7f);
		BS_TRUE("La traînée suit le sens de marche", FVector::DotProduct(Step, Orbits.Tangent(i, 1.7f)) > 0.0);
	}
	// Au milieu du premier trou, un héros n'est pas touché au départ
	const float Slot = TwoPi / static_cast<float>(Rings[0].Count);
	const FVector InGap = Orbits.Center + BSAstrariqueMath::DirFromAngle(FBSAstrariqueOrbits::StartAngle + Slot * 0.5f) * Rings[0].Radius;
	BS_EQ("Dans le trou : rien", Orbits.Touching(InGap, 0.f, Reach()), -1);
	// Entre deux anneaux : jamais touché, de toute l'attaque
	for (int32 r = 0; r + 1 < Rings.Num(); ++r)
	{
		const float Mid = (Rings[r].Radius + Rings[r + 1].Radius) * 0.5f;
		const FVector Between = Orbits.Center + FVector(Mid, 0.f, 0.f);
		bool bHit = false;
		for (float T = 0.f; T < Orbit(TEXT("duration")); T += Dt) { bHit = bHit || Orbits.Touching(Between, T, Reach()) >= 0; }
		BS_FALSE("Entre deux anneaux : à l'abri", bHit);
	}
	Orbits.Clear();
	BS_EQ("Vidé", Orbits.Orbs.Num(), 0);
	BS_PASS;
}

BS_TEST(FBSAstrariqueOrbitsHitTest, "BestSlayer.Bosses.Astrarique.OrbitsHitAHeroStandingOnARing")
{
	using namespace BSAstrariqueTest;
	FBSAstrariqueOrbits Orbits;
	Orbits.Begin(FVector::ZeroVector, BSAstrariqueTestData::Rings(1));
	const FBSAstrariqueRing Inner = Orbits.Rings[0];
	const FVector Hero(Inner.Radius, 0.f, 0.f);
	bool bHit = false;
	const float OneTurn = FMath::Min(360.f / FMath::Abs(Inner.SpeedDeg), Orbit(TEXT("duration")) - 0.1f);
	for (float T = 0.f; T < OneTurn; T += Dt) { bHit = bHit || Orbits.Touching(Hero, T, Reach()) >= 0; }
	BS_TRUE("Un tour passe forcément sur lui", bHit);
	BS_PASS;
}

BS_TEST(FBSAstrariquePendulumTest, "BestSlayer.Bosses.Astrarique.PendulumSwingsEveryLine")
{
	using namespace BSAstrariqueTest;
	for (int32 Phase = 1; Phase <= 2; ++Phase)
	{
		FBSAstrariquePendulum P = MakePendulum(Phase == 2);
		const FVector Hero(4.f, 1.f, 0.f);
		const float Windup = Pend(TEXT("windup"));
		P.AddFirst(Hero, 0.3f, Windup);
		BS_NEAR("Annonce vide", FBSAstrariquePendulum::Progress(P.Lines[0], -Windup), 0.0, 1e-5);
		BS_NEAR("Pleine au départ", FBSAstrariquePendulum::Progress(P.Lines[0], 0.f), 1.0, 1e-5);
		int32 Struck = 0;
		int32 HeroHit = 0;
		float Clock = 0.f;
		bool bDone = false;
		while (!bDone && Clock < 10.f)
		{
			Clock += Dt;
			if (P.WantsLine(Clock)) { P.AddNext(Hero, 0.3f + static_cast<float>(P.Lines.Num()), Clock); }
			for (const FBSAstrariquePendulum::FLine& L : P.TakeDue(Clock))
			{
				++Struck;
				BS_TRUE("Annoncée assez tôt", L.StrikeAt - L.MadeAt >= BSAstrariqueTestData::MinTelegraph() - 1e-4f);
				HeroHit += BSAstrariqueMath::InCorridor(Hero, L.From, L.Dir, P.Length, P.HalfWidth) ? 1 : 0;
			}
			bDone = P.IsFinished(true);
		}
		BS_EQ("Toutes les lignes frappent", Struck, P.Total);
		BS_EQ("Un héros immobile les prend toutes", HeroHit, P.Total);
		BS_TRUE("Fin dans le temps prévu", Clock <= P.Gap * static_cast<float>(P.Total) + P.Telegraph + 0.3f);
	}
	BS_PASS;
}

BS_TEST(FBSAstrariquePendulumNoTargetTest, "BestSlayer.Bosses.Astrarique.PendulumEndsWithoutTarget")
{
	using namespace BSAstrariqueTest;
	FBSAstrariquePendulum P = MakePendulum(false);
	P.AddFirst(FVector::ZeroVector, 0.f, 0.7f);
	BS_FALSE("Ligne en attente : pas fini", P.IsFinished(false));
	P.TakeDue(0.f);
	BS_TRUE("Plus personne : elle se rouvre", P.IsFinished(false));
	BS_FALSE("Un héros revient : la suite reste à faire", P.IsFinished(true));
	BS_EQ("Une ligne ne frappe qu'une fois", P.TakeDue(1.f).Num(), 0);
	BS_PASS;
}

BS_TEST(FBSAstrariqueWeightTest, "BestSlayer.Bosses.Astrarique.WeightCrossesTheMiddleAtTheStrike")
{
	using namespace BSAstrariqueTest;
	const float Swing = Pend(TEXT("swing_time"));
	FBSAstrariquePendulum P = MakePendulum(false);
	FVector At;
	float Height = 0.f;
	BS_FALSE("Sans ligne : pas de poids", P.WeightAt(0.f, Swing, At, Height));
	const FVector Hero(2.f, 5.f, 0.f);
	P.AddFirst(Hero, 1.1f, 0.7f);
	P.AddNext(Hero + FVector(3.f, 0.f, 0.f), 2.9f, 0.02f);
	P.WeightAt(-0.7f, Swing, At, Height);
	BS_NEAR("Attend au bout de la ligne", (At - P.Lines[0].From).Size(), 0.0, 1e-3);
	BS_NEAR("En haut", Height, 1.0, 1e-5);
	for (const FBSAstrariquePendulum::FLine& L : P.Lines)
	{
		P.WeightAt(L.StrikeAt, Swing, At, Height);
		BS_NEAR("Au milieu au moment du coup", (At - (L.From + L.Dir * (P.Length * 0.5f))).Size(), 0.0, 1e-2);
		BS_NEAR("Au plus bas", Height, 0.0, 1e-3);
	}
	// Retour entre deux lignes : hors de portée du regard au sol, il ne menace personne
	const float Half = Swing * 0.5f;
	const float Back = (P.Lines[0].StrikeAt + Half + P.Lines[1].StrikeAt - Half) * 0.5f;
	P.WeightAt(Back, Swing, At, Height);
	BS_NEAR("Très haut à mi-retour", Height, FBSAstrariquePendulum::GlideHeight, 0.05);
	for (const FBSAstrariquePendulum::FLine& L : P.Lines)
	{
		BS_NEAR("Fil accroché au-dessus du milieu", (P.AnchorAt(L.StrikeAt, Swing) - (L.From + L.Dir * (P.Length * 0.5f))).Size(), 0.0, 1e-2);
	}
	// Jamais de téléportation : le pas reste sous la vitesse du balayage
	FVector Before;
	P.WeightAt(-0.7f, Swing, Before, Height);
	const float MaxStep = P.Length / Swing * Dt * 1.05f;
	for (float T = -0.7f + Dt; T < P.LastSwingEnd(Swing) + 0.1f; T += Dt)
	{
		P.WeightAt(T, Swing, At, Height);
		BS_TRUE("Trajet continu", (At - Before).Size() <= MaxStep);
		Before = At;
	}
	BS_PASS;
}

BS_TEST(FBSAstrariqueAlignmentTest, "BestSlayer.Bosses.Astrarique.AlignmentHitsTheAxisOnly")
{
	using namespace BSAstrariqueTest;
	const int32 Count = FMath::RoundToInt(AlignN(TEXT("marks")));
	const float Length = AlignN(TEXT("length"));
	const float HalfW = AlignN(TEXT("width")) * 0.5f;
	const FVector Hero(1.f, 2.f, 0.f);
	const FVector Dir = BSAstrariqueMath::DirFromAngle(0.8f);
	const FVector From = Hero - Dir * (Length * 0.5f);
	const FVector Side(-Dir.Y, Dir.X, 0.f);
	BS_TRUE("Sur l'axe : touché", BSAstrariqueMath::InCorridor(Hero, From, Dir, Length, HalfW));
	BS_FALSE("Écarté : épargné", BSAstrariqueMath::InCorridor(Hero + Side * (HalfW + 0.1f), From, Dir, Length, HalfW));
	BS_FALSE("Derrière le départ : épargné", BSAstrariqueMath::InCorridor(From - Dir, From, Dir, Length, HalfW));
	for (int32 i = 0; i < Count; ++i)
	{
		BS_TRUE("Les marques sont sur le rayon",
			BSAstrariqueMath::InCorridor(BSAstrariqueMath::AlignMark(Hero, Dir, i, Count, AlignN(TEXT("mark_gap"))), From, Dir, Length, HalfW));
	}
	BS_EQ("Une marque dès le début", BSAstrariqueMath::AlignMarksLit(0.f, Count), 1);
	BS_EQ("Une à une", BSAstrariqueMath::AlignMarksLit(0.3f, Count), 2);
	BS_EQ("Toutes avant la droite", BSAstrariqueMath::AlignMarksLit(0.6f, Count), Count);
	BS_TRUE("Droite pas encore dessinée", BSAstrariqueMath::AlignLineProgress(0.5f) < 0.f);
	BS_NEAR("Droite pleine au tir", BSAstrariqueMath::AlignLineProgress(1.f), 1.0, 1e-5);
	BS_PASS;
}

BS_TEST(FBSAstrariqueDialTest, "BestSlayer.Bosses.Astrarique.DialBlastsLitQuartersThenOthers")
{
	using namespace BSAstrariqueTest;
	const float Radius = Dial(TEXT("radius"));
	const FVector Center(5.f, -3.f, 0.f);
	const float Start = 2.2f;
	const TCHAR* const Keys[] = {TEXT("sectors"), TEXT("sectors_phase2")};
	for (const TCHAR* Key : Keys)
	{
		const int32 Sectors = FMath::RoundToInt(Dial(Key));
		BS_EQ("Nombre pair : autant de sûrs que d'allumés", Sectors % 2, 0);
		const float Width = TwoPi / static_cast<float>(Sectors);
		for (int32 i = 0; i < Sectors; ++i)
		{
			const FVector P = Center + BSAstrariqueMath::DirFromAngle(Start + Width * (static_cast<float>(i) + 0.5f)) * 6.f;
			const bool bFirst = i % 2 == 0;
			BS_TRUE("Premier temps", BSAstrariqueMath::DialHits(P, Center, Start, Sectors, Radius, 0) == bFirst);
			BS_TRUE("Second temps : les autres", BSAstrariqueMath::DialHits(P, Center, Start, Sectors, Radius, 1) != bFirst);
		}
		const FVector Out = Center + FVector(Radius + 0.1f, 0.f, 0.f);
		BS_FALSE("Hors du cadran : jamais",
			BSAstrariqueMath::DialHits(Out, Center, Start, Sectors, Radius, 0) || BSAstrariqueMath::DialHits(Out, Center, Start, Sectors, Radius, 1));
	}
	BS_PASS;
}

BS_TEST(FBSAstrariqueDialDirsTest, "BestSlayer.Bosses.Astrarique.DialBurstsOnlyWhereItHits")
{
	const FVector Center(100.f, -40.f, 0.f);
	for (const int32 Sectors : {4, 6})
	{
		for (int32 Stage = 0; Stage < 2; ++Stage)
		{
			const TArray<FVector> Dirs = BSAstrariqueMath::DialDirs(0.7f, Sectors, Stage);
			BS_EQ("Un quartier sur deux", Dirs.Num(), Sectors / 2);
			for (const FVector& Dir : Dirs)
			{
				BS_TRUE("L'axe d'une détonation frappe", BSAstrariqueMath::DialHits(Center + Dir * 700.f, Center, 0.7f, Sectors, 1400.f, Stage));
				BS_FALSE("Jamais dans un quartier sûr", BSAstrariqueMath::DialHits(Center + Dir * 700.f, Center, 0.7f, Sectors, 1400.f, 1 - Stage));
			}
		}
	}
	BS_PASS;
}

BS_TEST(FBSAstrariqueTraumaTest, "BestSlayer.Bosses.Astrarique.ShakeFallsWithDistance")
{
	BS_NEAR("Au centre", BSAstrariqueMath::FeltTrauma(0.6f, 30.f, 0.f, 0.15f), 0.6, 1e-5);
	BS_NEAR("À mi-distance", BSAstrariqueMath::FeltTrauma(0.6f, 30.f, 15.f, 0.15f), 0.15, 1e-5);
	BS_NEAR("Plancher au loin", BSAstrariqueMath::FeltTrauma(0.6f, 30.f, 90.f, 0.15f), 0.09, 1e-5);
	BS_NEAR("Aucun choc", BSAstrariqueMath::FeltTrauma(0.f, 30.f, 0.f, 0.15f), 0.0, 1e-6);
	BS_PASS;
}

BS_TEST(FBSAstrariqueDebrisTest, "BestSlayer.Bosses.Astrarique.DebrisLandAndVanish")
{
	using namespace BSAstrariqueTest;
	FBSAstrariqueDebris D;
	D.Throw(FVector::ZeroVector, 500.f, 20.f, 1); // sans place : rien, pas de plantage
	D.Reserve(8);
	BS_FALSE("Rien au départ", D.AnyAlive());
	for (int32 i = 0; i < 20; ++i) { D.Throw(FVector(0.f, 0.f, 10.f), 500.f, 20.f, i); }
	BS_EQ("Nombre de places fixe", D.Pieces.Num(), 8);
	float Top = 0.f;
	float Turned = 0.f;
	for (int32 i = 0; i < 120; ++i)
	{
		D.Tick(Dt, 10.f);
		BS_TRUE("La rotation ne revient jamais en arrière, même au rebond", D.Pieces[0].Turn >= Turned);
		Turned = D.Pieces[0].Turn;
		for (const FBSAstrariqueDebris::FPiece& P : D.Pieces)
		{
			BS_TRUE("Jamais sous le sol", P.At.Z >= 10.0 - 1e-3);
			Top = FMath::Max(Top, static_cast<float>(P.At.Z));
		}
	}
	BS_TRUE("Ils ont jailli", Top > 50.f);
	BS_FALSE("Tous résorbés en 2 s", D.AnyAlive());
	BS_PASS;
}

BS_TEST(FBSAstrariqueEdgeTest, "BestSlayer.Bosses.Astrarique.DialEdgeIsBrokenButHonest")
{
	float Lowest = 1.f;
	float Highest = 0.f;
	for (int32 i = 0; i < 200; ++i)
	{
		const float E = BSAstrariqueMath::BrokenEdge(i, 0.03f);
		Lowest = FMath::Min(Lowest, E);
		Highest = FMath::Max(Highest, E);
	}
	BS_TRUE("Jamais plus grand que la zone qui frappe", Highest <= 1.f);
	BS_TRUE("Jamais plus de 3 % en dessous", Lowest >= 0.97f - 1e-5f);
	BS_TRUE("Vraiment cassé", Highest - Lowest > 0.02f);
	BS_PASS;
}

#endif
