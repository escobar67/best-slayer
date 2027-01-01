// Tests de la Mère-Crachat (« le Crapaud ») : laser verrouillé, mortier et flaques d'acide, Gorgée, bond de phase 2,
// sur les valeurs de bosses.json > mere_crachat (GDD design/gdd/boss-scriptes.md, CA-07).
// Unreal : UnrealEditor-Cmd.exe "<abs>/BestSlayer.uproject" -ExecCmds="Automation RunTests BestSlayer.Bosses.Crapaud; Quit" -unattended -nullrhi
// Cloud (logique pure, sans Unreal) : bash unreal/tools/cloud-tests/run.sh crapaud
// Unités : mètres et secondes, comme les JSON (l'acteur passe des cm). Pas fixe de 1/60 s, comme ABSBossBase::StepBoss.

#include "BSTestMacros.h"

#if defined(BS_CLOUD_TESTS) || WITH_DEV_AUTOMATION_TESTS

#include "BSCrapaudTestData.h"
#include "Bosses/BSCrapaudLogic.h"

namespace BSCrapaudTest
{
	constexpr float Dt = 1.f / 60.f;
	inline float Jet(const TCHAR* Key) { return BSCrapaudTestData::Attack(TEXT("jet"), Key, -1.f); }
	inline float Mortar(const TCHAR* Key) { return BSCrapaudTestData::Attack(TEXT("mortar"), Key, -1.f); }
	inline float Gulp(const TCHAR* Key) { return BSCrapaudTestData::Attack(TEXT("gulp"), Key, -1.f); }
	inline float Deg(float D) { return D * 3.1415926535897932f / 180.f; }
}

BS_TEST(FBSCrapaudDataReadableTest, "BestSlayer.Bosses.Crapaud.TelegraphsReadable")
{
	using namespace BSCrapaudTest;
	// Lisibilité (GDD R3) : chaque préparation ≥ télégraphe minimal ; le laser laisse au moins ce temps pour sortir du couloir.
	const float MinT = BSCrapaudTestData::MinTelegraph();
	BS_TRUE("Valeurs du laser lues", Jet(TEXT("windup")) > 0.f && Jet(TEXT("lock_time")) > 0.f && Jet(TEXT("beam.wall_ray_height")) > 0.f);
	BS_TRUE("Mortier ≥ télégraphe minimal", Mortar(TEXT("windup")) >= MinT);
	BS_TRUE("Couvée ≥ télégraphe minimal", BSCrapaudTestData::Attack(TEXT("brood"), TEXT("windup"), -1.f) >= MinT);
	BS_TRUE("Gorgée ≥ télégraphe minimal", Gulp(TEXT("windup")) >= MinT);
	BS_TRUE("Fenêtre d'esquive du laser ≥ télégraphe minimal",
		BSLaserLock::DodgeWindow(Jet(TEXT("windup")), Jet(TEXT("lock_time"))) >= MinT);
	BS_NEAR("GDD : 0,8 s pour sortir du couloir", BSLaserLock::DodgeWindow(Jet(TEXT("windup")), Jet(TEXT("lock_time"))), 0.8, 1e-4);
	BS_PASS;
}

BS_TEST(FBSCrapaudLaserPickTest, "BestSlayer.Bosses.Crapaud.LaserPicksOneHero")
{
	BS_EQ("Aucun héros : personne", BSLaserLock::PickIndex(0, 0.5f), -1);
	BS_EQ("Tirage 0 : premier", BSLaserLock::PickIndex(4, 0.f), 0);
	BS_EQ("Tirage 0,999 : dernier", BSLaserLock::PickIndex(4, 0.999f), 3);
	BS_EQ("Tirage 1 borné : dernier", BSLaserLock::PickIndex(4, 1.f), 3);
	BS_EQ("Tirage 0,5 sur 4 : troisième", BSLaserLock::PickIndex(4, 0.5f), 2);
	BS_EQ("Tirage négatif borné : premier", BSLaserLock::PickIndex(4, -0.3f), 0);
	BS_PASS;
}

BS_TEST(FBSCrapaudLaserLockTest, "BestSlayer.Bosses.Crapaud.LaserFollowsThenFreezes")
{
	using namespace BSCrapaudTest;
	// Un héros court en cercle (7 m/s, sous la vitesse de suivi) : la cible le suit jusqu'au verrou, puis ne bouge plus.
	const float Windup = Jet(TEXT("windup"));
	const float Lock = Jet(TEXT("lock_time"));
	const float Follow = Jet(TEXT("follow_speed"));
	const FVector Boss(0.0, 0.0, 0.0);
	FVector Point(10.0, 0.0, 0.0);
	FVector Dir(1.0, 0.0, 0.0);
	FVector Frozen;
	bool bLocked = false;
	double MaxLag = 0.0;
	const int32 Steps = static_cast<int32>(Windup * 60.f + 0.5f);
	for (int32 i = 1; i <= Steps; ++i)
	{
		const float T = static_cast<float>(i) * Dt;
		const float A = 7.f * T / 10.f;
		const FVector Hero(10.0 * FMath::Cos(A), 10.0 * FMath::Sin(A), 1.2);
		if (!bLocked)
		{
			Point = BSLaserLock::Follow(Point, Hero, Dt, Follow);
			Dir = BSLaserLock::AimDir(Boss, Point, Dir, 0.01f);
			MaxLag = FMath::Max(MaxLag, (Point - FVector(Hero.X, Hero.Y, 0.0)).Size());
			if (BSLaserLock::IsLocked(T, Lock))
			{
				bLocked = true;
				Frozen = Point;
			}
		}
	}
	BS_TRUE("Verrouillé avant la fin de la préparation", bLocked);
	BS_NEAR("Cible au sol (Z = 0)", Point.Z, 0.0, 1e-9);
	BS_TRUE("La cible colle au héros pendant la visée (< 5 cm)", MaxLag < 0.05);
	BS_NEAR("Figée après le verrou", (Point - Frozen).Size(), 0.0, 1e-9);
	BS_NEAR("Direction unitaire", Dir.Size(), 1.0, 1e-6);
	const FVector Same = BSLaserLock::AimDir(Boss, FVector(0.005, 0.0, 0.0), FVector(0.0, 1.0, 0.0), 0.01f);
	BS_NEAR("Point sur le boss : direction de repli", Same.Y, 1.0, 1e-9);
	BS_PASS;
}

BS_TEST(FBSCrapaudLaserBeamTest, "BestSlayer.Bosses.Crapaud.LaserBeamGeometry")
{
	using namespace BSCrapaudTest;
	const float MaxLen = Jet(TEXT("max_length"));
	const float Front = Jet(TEXT("front"));
	const float Width = Jet(TEXT("width"));
	BS_NEAR("Mur à 34 m : faisceau de 34 m", BSLaserLock::BeamLength(34.f, MaxLen), 34.0, 1e-6);
	BS_NEAR("Aucun mur : portée max", BSLaserLock::BeamLength(-1.f, MaxLen), MaxLen, 1e-6);
	BS_NEAR("Mur au-delà de la portée : portée max", BSLaserLock::BeamLength(MaxLen + 20.f, MaxLen), MaxLen, 1e-6);

	const FVector Boss(5.0, -3.0, 0.0);
	const FVector Dir(0.0, 1.0, 0.0);
	const float Len = 30.f;
	const double Half = Width * 0.5;
	BS_TRUE("Dans l'axe", BSLaserLock::Hits(Boss, Dir, Len, Boss + FVector(0.0, 10.0, 1.0), Front, Width));
	BS_TRUE("Au bord du couloir", BSLaserLock::Hits(Boss, Dir, Len, Boss + FVector(Half - 0.01, 10.0, 0.0), Front, Width));
	BS_FALSE("Juste hors du couloir", BSLaserLock::Hits(Boss, Dir, Len, Boss + FVector(Half + 0.01, 10.0, 0.0), Front, Width));
	BS_FALSE("Collé sous la gueule (avant « front »)", BSLaserLock::Hits(Boss, Dir, Len, Boss + FVector(0.0, Front * 0.5, 0.0), Front, Width));
	BS_FALSE("Derrière le mur", BSLaserLock::Hits(Boss, Dir, Len, Boss + FVector(0.0, Len + 0.5, 0.0), Front, Width));
	BS_FALSE("Dans son dos", BSLaserLock::Hits(Boss, Dir, Len, Boss + FVector(0.0, -10.0, 0.0), Front, Width));

	const FVector Right = BSLaserLock::PushDir(Boss, Dir, Boss + FVector(1.0, 8.0, 0.0));
	const FVector Left = BSLaserLock::PushDir(Boss, Dir, Boss + FVector(-1.0, 8.0, 0.0));
	BS_NEAR("Éjecté perpendiculairement", FVector::DotProduct(Right, Dir), 0.0, 1e-9);
	BS_TRUE("Éjecté du côté où il est (droite)", Right.X > 0.9);
	BS_TRUE("Éjecté du côté où il est (gauche)", Left.X < -0.9);
	BS_PASS;
}

BS_TEST(FBSCrapaudLaserDamageTest, "BestSlayer.Bosses.Crapaud.LaserTicksWhileInBeam")
{
	using namespace BSCrapaudTest;
	// Un héros qui reste dans le faisceau prend un coup toutes les « tick » s pendant « beam_time » s (pas de 1/60 s,
	// comme _tick_jet : le temps avance, puis les coups, puis la fin).
	const float Tick = Jet(TEXT("tick"));
	const float BeamTime = Jet(TEXT("beam_time"));
	BS_TRUE("CanHit : jamais touché", BSLaserLock::CanHit(-1.f, 0.f, Tick));
	BS_FALSE("CanHit : trop tôt", BSLaserLock::CanHit(1.f, 1.f + Tick * 0.9f, Tick));
	BS_TRUE("CanHit : à l'intervalle", BSLaserLock::CanHit(1.f, 1.f + Tick, Tick));
	float T = 0.f;
	float Last = -1.f;
	int32 Hits = 0;
	int32 Expected = 0;
	for (int32 Frame = 1; T < BeamTime; ++Frame)
	{
		T = static_cast<float>(Frame) * Dt;
		if (BSLaserLock::CanHit(Last, T, Tick))
		{
			Last = T;
			++Hits;
		}
	}
	// Coups aux images 1, 1 + n, 1 + 2n… (n = tick en images) tant que l'image ≤ beam_time × 60.
	const int32 TickFrames = static_cast<int32>(Tick * 60.f + 0.5f);
	const int32 LastFrame = static_cast<int32>(BeamTime * 60.f + 0.5f);
	for (int32 F = 1; F <= LastFrame; F += TickFrames)
	{
		++Expected;
	}
	BS_EQ("Nombre de coups pendant le tir", Hits, Expected);
	BS_EQ("Données actuelles : 8 coups (18 × 8 = 144 faille)", Expected, 8);
	BS_PASS;
}

BS_TEST(FBSCrapaudLaserLookTest, "BestSlayer.Bosses.Crapaud.LaserEnvelopeAndReticle")
{
	using namespace BSCrapaudTest;
	const float BeamTime = Jet(TEXT("beam_time"));
	const float Fade = Jet(TEXT("beam.fade"));
	BS_NEAR("Le tir part plein", BSLaserLock::FireEnvelope(0.f, BeamTime, Fade), 1.0, 1e-6);
	BS_NEAR("Plateau", BSLaserLock::FireEnvelope(BeamTime - Fade - 0.1f, BeamTime, Fade), 1.0, 1e-6);
	BS_NEAR("À mi-extinction", BSLaserLock::FireEnvelope(BeamTime - Fade * 0.5f, BeamTime, Fade), 0.5, 1e-4);
	BS_NEAR("Éteint à la fin", BSLaserLock::FireEnvelope(BeamTime, BeamTime, Fade), 0.0, 1e-6);
	BS_NEAR("Hors du tir", BSLaserLock::FireEnvelope(BeamTime + 0.1f, BeamTime, Fade), 0.0, 1e-6);

	const float Lock = Jet(TEXT("lock_time"));
	const float R0 = Jet(TEXT("reticle.radius_start"));
	const float R1 = Jet(TEXT("reticle.radius_lock"));
	BS_NEAR("Cible large au départ", BSLaserLock::ReticleRadius(0.f, Lock, R0, R1), R0, 1e-6);
	BS_NEAR("À mi-visée (lissé)", BSLaserLock::ReticleRadius(Lock * 0.5f, Lock, R0, R1), (R0 + R1) * 0.5, 1e-4);
	BS_NEAR("Resserrée au verrou", BSLaserLock::ReticleRadius(Lock, Lock, R0, R1), R1, 1e-6);
	BS_NEAR("Tenue après le verrou", BSLaserLock::ReticleRadius(Lock + 0.5f, Lock, R0, R1), R1, 1e-6);
	BS_PASS;
}

BS_TEST(FBSCrapaudMortarTest, "BestSlayer.Bosses.Crapaud.MortarSpotsStayInArena")
{
	using namespace BSCrapaudTest;
	// arena_edge (30 m, boss_base.gd) moins le rayon d'un crachat.
	const float Limit = 30.f - Mortar(TEXT("radius"));
	const FVector Arena(100.0, -50.0, 0.0);
	const FVector Center = Arena + FVector(5.0, 5.0, 0.0);
	const FVector First = BSCrapaudMath::MortarSpot(Center, 1.f, 0.f, Arena, Limit);
	BS_NEAR("Premier crachat sur le héros (X)", First.X, Center.X, 1e-9);
	BS_NEAR("Premier crachat sur le héros (Y)", First.Y, Center.Y, 1e-9);
	const FVector Near = BSCrapaudMath::MortarSpot(Center, 0.f, Mortar(TEXT("spread")), Arena, Limit);
	BS_NEAR("Écart de « spread » vers +X", Near.X - Center.X, Mortar(TEXT("spread")), 1e-5);
	const FVector Edge = BSCrapaudMath::MortarSpot(Arena + FVector(27.0, 0.0, 0.0), 0.f, 7.f, Arena, Limit);
	BS_NEAR("Gardé dans l'arène", Edge.X - Arena.X, Limit, 1e-5);
	BS_PASS;
}

BS_TEST(FBSCrapaudAcidTest, "BestSlayer.Bosses.Crapaud.AcidShotsAndPuddles")
{
	using namespace BSCrapaudTest;
	FBSCrapaudAcid Acid;
	Acid.Duration = Mortar(TEXT("puddle_time"));
	Acid.TickInterval = Mortar(TEXT("puddle_tick"));
	Acid.MaxPuddles = static_cast<int32>(Mortar(TEXT("puddles_max")));
	const float Windup = Mortar(TEXT("windup"));
	const float Flight = Mortar(TEXT("flight"));
	const int32 Count = static_cast<int32>(Mortar(TEXT("count")));
	for (int32 i = 0; i < Count; ++i)
	{
		Acid.Mark(FVector(static_cast<double>(i), 0.0, 0.0), i, Windup + Flight);
	}
	// Préparation, puis départ : chaque crachat s'écrase « flight » s plus tard, au moment où son télégraphe est plein.
	const int32 WindupFrames = static_cast<int32>(Windup * 60.f + 0.5f);
	for (int32 i = 0; i < WindupFrames; ++i)
	{
		BS_EQ("Rien ne tombe pendant la préparation", Acid.Tick(Dt).Landed.Num(), 0);
	}
	BS_EQ("Tous les crachats annoncés partent", Acid.Release(Flight).Num(), Count);
	BS_EQ("Un départ ne se répète pas", Acid.Release(Flight).Num(), 0);
	int32 Landed = 0;
	int32 Frames = 0;
	float Fill = 0.f;
	while (Landed == 0 && Frames < 600)
	{
		++Frames;
		if (!Acid.GetShots().IsEmpty())
		{
			Fill = Acid.GetShots()[0].Elapsed / Acid.GetShots()[0].Total;
		}
		const FBSCrapaudAcid::FStepResult R = Acid.Tick(Dt);
		Landed = R.Landed.Num();
		if (Landed > 0)
		{
			BS_EQ("Ordre de la salve gardé", R.Landed[0].Order, 0);
		}
	}
	BS_EQ("Toute la salve s'écrase ensemble", Landed, Count);
	BS_EQ("Après « flight » s", Frames, static_cast<int32>(Flight * 60.f + 0.5f));
	BS_TRUE("Télégraphe presque plein à l'impact", Fill > 0.95f);

	// Flaques : un coup dès la naissance puis toutes les « puddle_tick » s, disparition après « puddle_time » s.
	TArray<int32> Evicted;
	const int32 Id = Acid.AddPuddle(FVector(0.0, 0.0, 0.0), Evicted);
	int32 Hits = 0;
	int32 ExpiredAt = -1;
	for (int32 Frame = 1; Frame <= 600 && ExpiredAt < 0; ++Frame)
	{
		const FBSCrapaudAcid::FStepResult R = Acid.Tick(Dt);
		Hits += R.PuddleHits.Num();
		if (Frame == 1)
		{
			BS_EQ("La flaque frappe dès sa naissance", R.PuddleHits.Num(), 1);
		}
		if (R.Expired.Contains(Id))
		{
			ExpiredAt = Frame;
		}
	}
	const int32 LifeFrames = static_cast<int32>(Acid.Duration * 60.f + 0.5f);
	BS_TRUE("Disparaît après « puddle_time » s (à une image près)", ExpiredAt >= LifeFrames && ExpiredAt <= LifeFrames + 1);
	BS_TRUE("Un coup par « puddle_tick » s (6 s / 0,5 s → 12, à une image près)",
		Hits >= static_cast<int32>(Acid.Duration / Acid.TickInterval + 0.5f) && Hits <= static_cast<int32>(Acid.Duration / Acid.TickInterval + 0.5f) + 1);
	BS_TRUE("Plus aucune flaque", Acid.GetPuddles().IsEmpty());
	BS_PASS;
}

BS_TEST(FBSCrapaudPuddleCapTest, "BestSlayer.Bosses.Crapaud.PuddleCapAndInterruptions")
{
	using namespace BSCrapaudTest;
	FBSCrapaudAcid Acid;
	Acid.MaxPuddles = static_cast<int32>(Mortar(TEXT("puddles_max")));
	TArray<int32> Evicted;
	const int32 Oldest = Acid.AddPuddle(FVector::ZeroVector, Evicted);
	for (int32 i = 1; i < Acid.MaxPuddles; ++i)
	{
		Acid.AddPuddle(FVector(static_cast<double>(i), 0.0, 0.0), Evicted);
	}
	BS_EQ("Sous le plafond : rien de retiré", Evicted.Num(), 0);
	Acid.AddPuddle(FVector(99.0, 0.0, 0.0), Evicted);
	BS_EQ("Plafond : une flaque retirée", Evicted.Num(), 1);
	BS_TRUE("La plus vieille", Evicted.Num() == 1 && Evicted[0] == Oldest);
	BS_EQ("Jamais plus que le plafond", Acid.GetPuddles().Num(), Acid.MaxPuddles);

	// Étourdie pendant la préparation : les crachats annoncés n'ont pas lieu ; ceux déjà en vol tombent quand même.
	Acid.Mark(FVector::ZeroVector, 0, 1.f);
	Acid.Release(0.5f);
	Acid.Mark(FVector::ZeroVector, 0, 1.f);
	Acid.Mark(FVector::ZeroVector, 1, 1.f);
	BS_EQ("Deux crachats retirés", Acid.DropUnreleased().Num(), 2);
	BS_EQ("Celui en vol reste", Acid.GetShots().Num(), 1);

	// Gorgée : elle ravale toutes les flaques.
	BS_EQ("Gorgée : flaques ravalées", Acid.Swallow(), Acid.MaxPuddles);
	BS_TRUE("Sol propre après la Gorgée", Acid.GetPuddles().IsEmpty() && Acid.GetShots().IsEmpty());
	BS_PASS;
}

BS_TEST(FBSCrapaudGulpTest, "BestSlayer.Bosses.Crapaud.GulpPullsAndSpits")
{
	using namespace BSCrapaudTest;
	const int32 PerOrb = static_cast<int32>(Gulp(TEXT("puddles_per_orb")));
	const int32 Least = static_cast<int32>(Gulp(TEXT("orbs_min")));
	const int32 Most = static_cast<int32>(Gulp(TEXT("orbs_max")));
	BS_EQ("GDD CA-07 : 6 flaques → 2 orbes", BSCrapaudMath::GulpOrbs(6, PerOrb, Least, Most), 2);
	BS_EQ("Aucune flaque → orbs_min", BSCrapaudMath::GulpOrbs(0, PerOrb, Least, Most), Least);
	BS_EQ("Beaucoup de flaques → orbs_max", BSCrapaudMath::GulpOrbs(30, PerOrb, Least, Most), Most);
	BS_EQ("Tranche entamée comptée (4 flaques → 2)", BSCrapaudMath::GulpOrbs(4, PerOrb, Least, Most), 2);

	const FVector Aim(1.0, 0.0, 0.0);
	const float Spread = Deg(Gulp(TEXT("fan_deg")));
	const FVector Solo = BSCrapaudMath::FanDir(Aim, Spread, 0, 1);
	BS_NEAR("Un orbe : droit sur le héros", Solo.X, 1.0, 1e-6);
	const FVector Mid = BSCrapaudMath::FanDir(Aim, Spread, 1, 3);
	const FVector Side = BSCrapaudMath::FanDir(Aim, Spread, 2, 3);
	BS_NEAR("Trois orbes : celui du milieu droit", Mid.X, 1.0, 1e-6);
	BS_NEAR("Écart de fan_deg", FMath::Acos(static_cast<float>(Side.X)), Spread, 1e-4);

	const float Stop = Gulp(TEXT("pull_stop"));
	const float Radius = Gulp(TEXT("pull_radius"));
	const float Speed = Gulp(TEXT("pull_speed"));
	const FVector Boss(0.0, 0.0, 0.0);
	const FVector Pull = BSCrapaudMath::PullStep(Boss, FVector(10.0, 0.0, 0.0), 0.5f, Stop, Radius, Speed);
	BS_NEAR("Aspiré vers elle (6 m/s × 0,5 s)", Pull.X, -Speed * 0.5, 1e-5);
	BS_NEAR("Aspiration au sol", Pull.Z, 0.0, 1e-9);
	BS_NEAR("Assez près : plus aspiré", BSCrapaudMath::PullStep(Boss, FVector(Stop * 0.9, 0.0, 0.0), 0.5f, Stop, Radius, Speed).Size(), 0.0, 1e-9);
	BS_NEAR("Trop loin : pas aspiré", BSCrapaudMath::PullStep(Boss, FVector(Radius + 1.0, 0.0, 0.0), 0.5f, Stop, Radius, Speed).Size(), 0.0, 1e-9);

	const FVector Fwd(1.0, 0.0, 0.0);
	BS_TRUE("Coup venu de face : gueule ouverte", BSCrapaudMath::IsFrontHit(Fwd, Boss, FVector(3.0, 2.0, 0.0), 0.01f));
	BS_FALSE("Coup dans le dos", BSCrapaudMath::IsFrontHit(Fwd, Boss, FVector(-3.0, 2.0, 0.0), 0.01f));
	BS_FALSE("Origine confondue avec elle", BSCrapaudMath::IsFrontHit(Fwd, Boss, FVector(0.001, 0.0, 0.0), 0.01f));
	BS_PASS;
}

BS_TEST(FBSCrapaudMovementTest, "BestSlayer.Bosses.Crapaud.KeepsDistanceAndHops")
{
	using namespace BSCrapaudTest;
	const float KeepMin = BSCrapaudTestData::Root(TEXT("keep_min"), -1.f);
	const float KeepMax = BSCrapaudTestData::Root(TEXT("keep_max"), -1.f);
	BS_TRUE("keep_min < keep_max", KeepMin > 0.f && KeepMin < KeepMax);
	const float Speed = 2.4f;
	const FVector To(1.0, 0.0, 0.0);
	BS_TRUE("Trop près : elle recule", BSCrapaudMath::IdleMove(To * KeepMin * 0.5, KeepMin * 0.5f, KeepMin, KeepMax, Speed).X < 0.0);
	BS_TRUE("Trop loin : elle avance", BSCrapaudMath::IdleMove(To * (KeepMax + 1.0), KeepMax + 1.f, KeepMin, KeepMax, Speed).X > 0.0);
	const FVector Orbit = BSCrapaudMath::IdleMove(To * 12.0, 12.f, KeepMin, KeepMax, Speed);
	BS_NEAR("À bonne distance : elle tourne (perpendiculaire)", Orbit.X, 0.0, 1e-9);
	BS_NEAR("À 60 % de sa vitesse", Orbit.Size(), Speed * 0.6, 1e-5);
	// Godot : dir.cross(UP) ; héros en +X Unreal = −z Godot → orbite +x Godot = +Y Unreal (même sens de rotation).
	BS_TRUE("Même sens de rotation que le jeu Godot", Orbit.Y > 0.0);

	// Bond de phase 2 : vers la plus éloignée des 3 positions en étoile (rayon hop_radius autour du centre).
	const FVector Arena(0.0, 0.0, 0.0);
	const float Start = Deg(BSCrapaudTestData::Root(TEXT("hop_start_deg"), -1.f));
	const int32 Points = static_cast<int32>(BSCrapaudTestData::Root(TEXT("hop_points"), -1.f));
	const float Radius = BSCrapaudTestData::Root(TEXT("hop_radius"), -1.f);
	const TArray<FVector> Spots = BSCrapaudMath::StarDirs(Start, Points);
	BS_EQ("3 positions", Spots.Num(), 3);
	const FVector Hero = Spots[0] * Radius;
	const FVector Far = BSCrapaudMath::FarPoint(Arena, Start, Points, Radius, Hero, true);
	BS_TRUE("Jamais la position du héros", (Far - Hero).Size() > Radius);
	BS_NEAR("Sur le cercle des positions", Far.Size(), Radius, 1e-4);
	const FVector NoTarget = BSCrapaudMath::FarPoint(Arena, Start, Points, Radius, FVector::ZeroVector, false);
	BS_NEAR("Sans cible : la première position", (NoTarget - Spots[0] * Radius).Size(), 0.0, 1e-4);

	const float Height = BSCrapaudTestData::Root(TEXT("hop_height"), -1.f);
	const FVector From(0.0, 0.0, 0.0);
	const FVector ToHop(10.0, 0.0, 0.0);
	BS_NEAR("Décolle de From", BSCrapaudMath::HopPosition(From, ToHop, 0.f, Height).Size(), 0.0, 1e-6);
	BS_NEAR("Sommet à mi-bond", BSCrapaudMath::HopPosition(From, ToHop, 0.5f, Height).Z, Height, 1e-5);
	BS_NEAR("Retombe sur To", (BSCrapaudMath::HopPosition(From, ToHop, 1.f, Height) - ToHop).Size(), 0.0, 1e-5);
	BS_PASS;
}

// Un bond coupé (Étourdi) : elle retombe de sa place réelle, sans saut d'une image à l'autre, et jamais sur le héros.
BS_TEST(FBSCrapaudHopCutTest, "BestSlayer.Bosses.Crapaud.CutHopFallsWhereSheIs")
{
	const FVector Up(300.0, 0.0, 250.0);
	const FVector Hero(290.0, 0.0, 0.0);
	const FVector Spot = BSCrapaudMath::FallSpot(Up, Hero, 200.f, FVector(0.0, 1.0, 0.0), FVector::ZeroVector, 1000.f);
	BS_NEAR("à côté du héros, pas dessus", FVector(Spot.X - Hero.X, Spot.Y - Hero.Y, 0.0).Size(), 200.0, 1e-3);
	BS_TRUE("près de là où elle était", FVector(Spot.X - Up.X, Spot.Y - Up.Y, 0.0).Size() < 200.0);
	const FVector Same = BSCrapaudMath::FallSpot(Hero, Hero, 200.f, FVector(0.0, 1.0, 0.0), FVector::ZeroVector, 1000.f);
	BS_NEAR("confondus : dans le sens du bond", Same.Y, 200.0, 1e-3);
	const FVector Far = BSCrapaudMath::FallSpot(Up, FVector(-900.0, 0.0, 0.0), 200.f, FVector::ZeroVector, FVector::ZeroVector, 1000.f);
	BS_NEAR("héros loin : tout droit", FVector(Far.X - Up.X, Far.Y - Up.Y, 0.0).Size(), 0.0, 1e-6);
	BS_NEAR("jamais hors de l'arène", BSCrapaudMath::FallSpot(FVector(1400.0, 0.0, 0.0), Hero, 200.f, FVector::ZeroVector, FVector::ZeroVector, 1000.f).X, 1000.0, 1e-3);
	const float Span = BSCrapaudMath::FallSeconds(250.f);
	BS_TRUE("chute lourde mais visible", Span > 0.25f && Span < 0.45f);
	BS_TRUE("à ras du sol, un souffle", BSCrapaudMath::FallSeconds(0.f) >= 0.1f);
	const FVector Ground(Spot.X, Spot.Y, 0.0);
	FVector Was = Up;
	double Worst = 0.0;
	for (float T = 1.f / 60.f; T < Span + 0.02f; T += 1.f / 60.f)
	{
		const FVector Now = BSCrapaudMath::FallPosition(Up, Ground, T / Span);
		BS_TRUE("elle descend toujours", Now.Z <= Was.Z + 1e-6);
		Worst = FMath::Max(Worst, (Now - Was).Size());
		Was = Now;
	}
	BS_TRUE("aucun saut d'image", Worst < 40.0);
	BS_NEAR("posée au sol", (Was - Ground).Size(), 0.0, 1e-4);
	BS_PASS;
}

#endif
