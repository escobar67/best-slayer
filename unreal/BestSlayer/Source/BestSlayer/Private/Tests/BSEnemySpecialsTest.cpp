// Fissureur, Soigneur, Volant et règles communes des ennemis (résistances, choc au mur, contournement), sur enemies.json.
// Références du vrai jeu Godot : BSEnemySpecialsGolden.h (unreal/tools/cloud-tests/modules/ennemis.golden.gd).
// Cloud : bash unreal/tools/cloud-tests/run.sh ennemis. Unreal : Automation RunTests BestSlayer.Enemies

#include <cstdio>
#include "BSTestMacros.h"

#if defined(BS_CLOUD_TESTS) || WITH_DEV_AUTOMATION_TESTS

#include "BSEnemySpecialsGolden.h"
#include "BSEnemyTestData.h"
#include "Combat/BSCombatMath.h"
#include "Enemies/BSEnemyFx.h"
#include "Enemies/BSEnemyRules.h"
#include "Enemies/BSEnemySpecialBrains.h"
#include "Enemies/BSLateAttack.h"
#include "Enemies/BSSeparation.h"
#include "Vfx/BSBrokenGround.h"

namespace BSEnemySpecialsTest
{
	constexpr float Dt = 1.f / 60.f;

	class FEvenDice final : public IBSEnemyDice
	{
	public:
		virtual float Range(float Lo, float Hi) override { return (Lo + Hi) * 0.5f; }
		virtual bool Chance(float) override { return false; }
	};

	FVector Cm(const double* V) { return FVector(V[0], V[1], V[2]) * 100.0; }
	bool Close(const FVector& A, const FVector& B, double Tol = 0.05) { return (A - B).Size() <= Tol; }

	/** Un ennemi simulé comme ABSEnemyBase::StepAI, positions comprises. */
	struct FBody
	{
		FBSEnemyBrain& Brain;
		FEvenDice Dice;
		EBSEnemyPhase Phase = EBSEnemyPhase::Move;
		float PhaseTime = 0.f;
		int32 Ticks = 0;
		FVector Pos = FVector::ZeroVector;
		FVector Hero = FVector(800, 0, 0);
		FVector Fwd = FVector(1, 0, 0);
		FBSEnemySense Extra;
		float Speed = 0.f;
		float Recover = 0.f;

		FBody(FBSEnemyBrain& InBrain, const TCHAR* Type) : Brain(InBrain)
		{
			Brain.AI = FBSEnemyAITuning::FromData(BSEnemyTestData::FRootGetter{});
			Speed = BSEnemyTestData::Number(Type, TEXT("speed"), 0.f) * 100.f;
			Recover = BSEnemyTestData::Number(Type, TEXT("recover"), 0.f);
		}
		FBSEnemyIntent Step()
		{
			++Ticks;
			PhaseTime += Dt;
			FBSEnemySense S = Extra;
			S.Phase = Phase;
			S.PhaseTime = PhaseTime;
			S.bHasTarget = true;
			S.Position = Pos;
			S.HeroPos = Hero;
			S.ToTarget = FVector(Hero.X - Pos.X, Hero.Y - Pos.Y, 0.0);
			S.Forward = Fwd;
			S.bDecisionTick = BSEnemyRules::IsDecisionTick(Ticks, 3);
			S.MoveSpeed = Speed;
			S.Recover = Recover;
			const FBSEnemyIntent I = Brain.Step(S, Dt, Dice);
			Pos += I.Velocity * Dt;
			if (!I.FaceDir.IsNearlyZero()) { Fwd = I.FaceDir.GetSafeNormal2D(); }
			for (int32 i = 0; i < I.NumPhases; ++i)
			{
				Phase = I.Phases[i];
				PhaseTime = 0.f;
			}
			return I;
		}
		bool RunUntil(EBSEnemyPhase P, int32 Max = 1200)
		{
			for (int32 i = 0; i < Max; ++i)
			{
				if (Step().Enters(P)) { return true; }
			}
			return false;
		}
	};
}

namespace BST = BSEnemySpecialsTest;
namespace BSG = BSEnemySpecialsGolden;

// --- Comparaison au jeu Godot --------------------------------------------------------------------------------------

BS_TEST(FBSHealerGoldenTest, "BestSlayer.Enemies.Specials.HealerMatchesGodot")
{
	const FBSSoigneurTuning T = FBSSoigneurTuning::FromData(BSEnemyTestData::FGetter{TEXT("soigneur")});
	const float Speed = BSEnemyTestData::Number(TEXT("soigneur"), TEXT("speed"), 0.f) * 100.f;
	int32 Bad = 0;
	for (const auto& R : BSG::HealerMove)
	{
		Bad += BST::Close(BSHealRules::MoveVelocity(BST::Cm(R), BST::Cm(R + 3), BST::Cm(R + 6), R[9] > 0.5, FVector::ZeroVector, Speed, T), BST::Cm(R + 10)) ? 0 : 1;
	}
	BS_EQ("déplacements différents de Godot", Bad, 0);
	Bad = 0;
	for (const auto& R : BSG::HealerPick)
	{
		TArray<FBSPatient> All;
		for (int32 k = 0; k < 6; ++k)
		{
			const double* C = R + k * 8;
			FBSPatient P;
			P.Pos = BST::Cm(C);
			P.Health = static_cast<float>(C[3]);
			P.MaxHealth = static_cast<float>(C[4]);
			P.Healed = static_cast<float>(C[5]);
			P.bElite = C[6] > 0.5;
			P.bExcluded = C[7] > 0.5;
			P.Index = k;
			All.Add(P);
		}
		const TArray<FBSPatient> Picks = BSHealRules::Select(FVector::ZeroVector, All, T);
		for (int32 k = 0; k < 3; ++k)
		{
			const int32 Want = static_cast<int32>(R[48 + k * 2]);
			const bool bSame = k < Picks.Num() ? Picks[k].Index == Want && FMath::Abs(BSHealRules::Amount(Picks[k], T) - R[49 + k * 2]) < 0.01 : Want == -1;
			Bad += bSame ? 0 : 1;
		}
	}
	BS_EQ("soins différents de Godot", Bad, 0);
	BS_PASS;
}

BS_TEST(FBSFlyerGoldenTest, "BestSlayer.Enemies.Specials.FlyerMatchesGodot")
{
	const FBSVolantTuning T = FBSVolantTuning::FromData(BSEnemyTestData::FGetter{TEXT("volant")});
	const float Speed = BSEnemyTestData::Number(TEXT("volant"), TEXT("speed"), 0.f) * 100.f;
	int32 Bad = 0;
	for (const auto& R : BSG::FlyerOrbit)
	{
		Bad += BST::Close(BSVolantRules::OrbitVelocity(BST::Cm(R), BST::Cm(R + 3), static_cast<float>(R[6]), Speed, FVector::ZeroVector, T), BST::Cm(R + 7)) ? 0 : 1;
	}
	BS_EQ("orbites différentes de Godot", Bad, 0);
	Bad = 0;
	for (const auto& R : BSG::FlyerDive)
	{
		const FVector End = BSVolantRules::DiveEnd(BST::Cm(R), BST::Cm(R + 3), T.DiveMaxDistance);
		const bool bSame = BST::Close(End, BST::Cm(R + 6)) && FMath::Abs(BSVolantRules::DiveDuration(BST::Cm(R), End, T.DiveSpeed, T.DiveMinTime) - R[9]) < 1e-4;
		Bad += bSame ? 0 : 1;
	}
	BS_EQ("piqués différents de Godot", Bad, 0);
	Bad = 0;
	for (const auto& R : BSG::FlyerClimb)
	{
		const EBSEnemyPhase Phase = static_cast<EBSEnemyPhase>(static_cast<int32>(R[0]));
		if (Phase == EBSEnemyPhase::Active)
		{
			continue; // en piqué, la vitesse suit la ligne
		}
		FBSVolantBrain Brain;
		Brain.T = T;
		Bad += FMath::Abs(Brain.VerticalSpeed(Phase, static_cast<float>(R[1]), static_cast<float>(R[2]) * 100.f, 0.f) - R[3] * 100.0) < 0.05 ? 0 : 1;
	}
	BS_EQ("montées différentes de Godot", Bad, 0);
	BS_PASS;
}

BS_TEST(FBSFissureGoldenTest, "BestSlayer.Enemies.Specials.FissureMatchesGodot")
{
	const FBSFissureurTuning T = FBSFissureurTuning::FromData(BSEnemyTestData::FGetter{TEXT("fissureur")});
	int32 Bad = 0;
	int32 Inside = 0;
	for (const auto& R : BSG::FissureHit)
	{
		const FBSFissure F = FBSFissure::Make(T, BST::Cm(R), BST::Cm(R + 3));
		const float Reach = FBSFissure::Reach(static_cast<float>(R[6]), T.FissureRush, T.ZoneLength);
		const bool bIn = F.Contains(BST::Cm(R + 7), Reach);
		Inside += bIn ? 1 : 0;
		Bad += FMath::Abs(Reach - R[10] * 100.0) < 0.01 && bIn == (R[11] > 0.5) ? 0 : 1;
	}
	BS_EQ("fissures différentes de Godot", Bad, 0);
	BS_TRUE("les deux issues sont couvertes", Inside > 10 && Inside < 70);
	BS_PASS;
}

// --- Déroulé des attaques --------------------------------------------------------------------------------------------

BS_TEST(FBSFissureurCycleTest, "BestSlayer.Enemies.Specials.FissureurCycle")
{
	FBSFissureurBrain Brain;
	Brain.T = FBSFissureurTuning::FromData(BSEnemyTestData::FGetter{TEXT("fissureur")});
	BST::FBody Body(Brain, TEXT("fissureur"));
	Brain.Begin(Body.Dice);
	BS_TRUE("il s'enfonce", Body.RunUntil(EBSEnemyPhase::Windup));
	BS_TRUE("puis disparaît", Body.RunUntil(EBSEnemyPhase::Active));
	int32 Opened = 0;
	int32 Steps = 0;
	while (Body.Phase == EBSEnemyPhase::Active && Steps < 1000)
	{
		Opened += Body.Step().Action == EBSEnemyAction::OpenFissure ? 1 : 0;
		++Steps;
	}
	BS_EQ("trois fissures par plongée", Opened, Brain.T.ZoneCount);
	BS_NEAR("temps sous terre", Steps * BST::Dt, Brain.T.UndergroundTime(), 0.04);
	BS_TRUE("il ressort vulnérable", Body.Phase == EBSEnemyPhase::Recover);
	BS_TRUE("puis repart", Body.RunUntil(EBSEnemyPhase::Move));
	BS_PASS;
}

BS_TEST(FBSFissureLifeTest, "BestSlayer.Enemies.Specials.FissureLife")
{
	const FBSFissureurTuning T = FBSFissureurTuning::FromData(BSEnemyTestData::FGetter{TEXT("fissureur")});
	FBSFissure F = FBSFissure::Make(T, FVector::ZeroVector, FVector(1, 0, 0));
	BS_NEAR("centrée devant lui", F.Origin.X, T.ZoneLead - T.ZoneLength * 0.5f, 1e-3);
	float Opened = -1.f, Ended = -1.f, Far = 0.f;
	int32 Burns = 0;
	for (int32 i = 1; i < 400 && Ended < 0.f; ++i)
	{
		const FBSFissure::FEvents E = F.Step(BST::Dt);
		const float Now = static_cast<float>(i) * BST::Dt;
		if (E.bOpened) { Opened = Now; }
		if (Now < T.ZoneTelegraph - 0.02f) { BS_FALSE("rien ne blesse pendant l'annonce", E.StrikeReach > 0.f || E.bBurn); }
		Far = FMath::Max(Far, E.StrikeReach);
		Burns += E.bBurn ? 1 : 0;
		if (E.bDone) { Ended = Now; }
	}
	BS_NEAR("elle s'ouvre après l'annonce", Opened, T.ZoneTelegraph, 0.02);
	BS_NEAR("le front va jusqu'au bout", Far, T.ZoneLength, 1e-2);
	BS_NEAR("elle se referme", Ended, T.ZoneTelegraph + T.FissureRush + T.BurnTime, 0.03);
	BS_EQ("tics de brûlure", Burns, 3);
	BS_PASS;
}

BS_TEST(FBSSoigneurCycleTest, "BestSlayer.Enemies.Specials.SoigneurCycle")
{
	FBSSoigneurBrain Brain;
	Brain.T = FBSSoigneurTuning::FromData(BSEnemyTestData::FGetter{TEXT("soigneur")});
	BST::FBody Body(Brain, TEXT("soigneur"));
	Brain.Begin(Body.Dice);
	BS_FALSE("sans blessé, il ne soigne pas", Body.RunUntil(EBSEnemyPhase::Windup, 600));
	Body.Extra.NumPatients = 2;
	BS_TRUE("un blessé : il canalise", Body.RunUntil(EBSEnemyPhase::Windup, 10));
	int32 Steps = 0;
	FBSEnemyIntent I;
	do
	{
		I = Body.Step();
		++Steps;
	} while (I.Action != EBSEnemyAction::Heal && Steps < 600);
	BS_NEAR("les soins partent après la préparation", Steps * BST::Dt, Brain.T.Windup, 0.03);
	// Il fuit un héros trop proche
	FBSSoigneurBrain Shy;
	Shy.T = Brain.T;
	BST::FBody Near(Shy, TEXT("soigneur"));
	Shy.Begin(Near.Dice);
	Near.Hero = FVector(200, 0, 0);
	for (int32 i = 0; i < 90; ++i) { Near.Step(); }
	BS_TRUE("il s'éloigne du héros", (Near.Pos - Near.Hero).Size() > Shy.T.FleeDistance - 10.f);
	BS_PASS;
}

BS_TEST(FBSVolantCycleTest, "BestSlayer.Enemies.Specials.VolantCycle")
{
	FBSVolantBrain Brain;
	Brain.T = FBSVolantTuning::FromData(BSEnemyTestData::FGetter{TEXT("volant")});
	BST::FBody Body(Brain, TEXT("volant"));
	Brain.Begin(Body.Dice);
	BS_TRUE("il se cabre", Body.RunUntil(EBSEnemyPhase::Windup));
	Body.Pos.Z = Brain.T.FlyHeight + Brain.T.WindupRise;
	const int32 LockSteps = FMath::RoundToInt((Brain.T.Windup - Brain.T.AimLock) * 60.f) + 2;
	for (int32 i = 0; i < LockSteps; ++i) { Body.Step(); }
	const FVector Locked = Brain.GetAimPoint();
	Body.Hero += FVector(0, 500, 0); // esquive tardive : la ligne ne bouge plus
	BS_TRUE("il pique", Body.RunUntil(EBSEnemyPhase::Active));
	BS_TRUE("sur le point annoncé", BST::Close(Brain.GetAimPoint(), Locked));
	BS_TRUE("vers le sol", Brain.VerticalSpeed(EBSEnemyPhase::Active, 0.f, 190.f, 0.f) < 0.f);
	BS_TRUE("il se pose", Body.RunUntil(EBSEnemyPhase::Recover, 120));
	BS_TRUE("cloué au sol", Brain.Stage(Body.Phase, 0.1f) == EBSVolantStage::Ground);
	int32 Steps = 0;
	while (Body.Phase == EBSEnemyPhase::Recover && Steps < 600) { Body.Step(); ++Steps; }
	BS_NEAR("au sol puis remontée", Steps * BST::Dt, Brain.T.GroundTime + Brain.T.ClimbTime, 0.03);
	BS_PASS;
}

// --- Règles communes ---------------------------------------------------------------------------------------------------

BS_TEST(FBSEnemyResistTest, "BestSlayer.Enemies.Rules.Resistances")
{
	const float Fire = BSEnemyTestData::Number(TEXT("petard"), TEXT("resist.feu"), 0.f);
	const float Weak = BSEnemyTestData::Number(TEXT("faucheur"), TEXT("resist.feu"), 0.f);
	BS_NEAR("feu sur Pétard : moitié moins", BSCombatMath::ResolveDamage(100.0, 1.0, false, 2.0, Fire, 0.0, false), 50.0, 0.5);
	BS_TRUE("feu sur Faucheur : davantage", BSCombatMath::ResolveDamage(100.0, 1.0, false, 2.0, Weak, 0.0, false) > 100);
	BS_PASS;
}

BS_TEST(FBSEnemyWallSlamTest, "BestSlayer.Enemies.Rules.WallSlam")
{
	BSEnemyRules::FWallSlam Cfg;
	Cfg.MinKnockback = BSEnemyTestData::Root(TEXT("wall_slam.min_knockback"), 0.f);
	Cfg.MinSpeed = BSEnemyTestData::Root(TEXT("wall_slam.min_impact_speed"), 0.f);
	Cfg.MaxNormalZ = BSEnemyTestData::Root(TEXT("wall_slam.max_normal_y"), 0.f);
	Cfg.Stun = BSEnemyTestData::Root(TEXT("wall_slam.stun_s"), 0.f);
	Cfg.EliteStun = BSEnemyTestData::Root(TEXT("wall_slam.elite_stun_s"), 0.f);
	BS_TRUE("9,5 m/s arme le choc", BSEnemyRules::WallSlamArms(Cfg, 9.5f, true));
	BS_FALSE("9,4 m/s non", BSEnemyRules::WallSlamArms(Cfg, 9.4f, true));
	BS_FALSE("un ennemi non plus", BSEnemyRules::WallSlamArms(Cfg, 12.f, false));
	const float Impact = BSEnemyRules::WallImpactSpeed(FVector(9.5, 0, 0), FVector(-1, 0, 0), Cfg.MaxNormalZ);
	BS_NEAR("de plein fouet", Impact, 9.5, 1e-4);
	BS_NEAR("étourdi 1 s", BSEnemyRules::WallSlamStun(Cfg, Impact, false), 1.0, 1e-6);
	BS_NEAR("Élite 0,5 s", BSEnemyRules::WallSlamStun(Cfg, Impact, true), 0.5, 1e-6);
	BS_NEAR("effleuré : rien", BSEnemyRules::WallSlamStun(Cfg, 2.9f, false), 0.0, 1e-6);
	BS_NEAR("le sol n'est pas un mur", BSEnemyRules::WallImpactSpeed(FVector(9.5, 0, 0), FVector(0, 0, 1), Cfg.MaxNormalZ), 0.0, 1e-6);
	BS_PASS;
}

namespace BSEnemySpecialsTest
{
	/** Obstacle bas (cm), centré à l'origine : boîte (HalfX, HalfY) ou disque (Radius). Tailles : arena_*.json. */
	struct FObstacle { const char* Name; double HalfX, HalfY, Radius; };

	/** Sort un corps de rayon R de l'obstacle ; vrai et OutN si contact. */
	bool Push(const FObstacle& O, double R, FVector& P, FVector& OutN)
	{
		FVector Near = FVector::ZeroVector;
		if (O.Radius > 0.0)
		{
			Near = P.GetSafeNormal2D() * FMath::Min(FVector(P.X, P.Y, 0.0).Size(), O.Radius);
		}
		else
		{
			Near = FVector(FMath::Clamp(P.X, -O.HalfX, O.HalfX), FMath::Clamp(P.Y, -O.HalfY, O.HalfY), 0.0);
		}
		const FVector Out = FVector(P.X - Near.X, P.Y - Near.Y, 0.0);
		const double Dist = Out.Size();
		if (Dist >= R || Dist < 1e-6)
		{
			return false;
		}
		OutN = Out / Dist;
		P = Near + OutN * R;
		return true;
	}
}

/** Critère du contrôle AAA (E06) : dix Faucheurs derrière chaque obstacle bas rejoignent le héros en moins de 6 s. */
BS_TEST(FBSEnemySkirtTest, "BestSlayer.Enemies.Rules.TenReapersSkirtObstacles")
{
	const BST::FObstacle Obstacles[] = {{"plinthe de la Fonderie", 0, 0, 260}, {"socle drapé", 170, 80, 0}, {"socle drapé en long", 80, 170, 0},
		{"fût de colonne", 0, 0, 55}, {"barrière du Radôme", 130, 50, 0}, {"barrière en travers", 50, 130, 0}};
	const double Speed = BSEnemyTestData::Number(TEXT("faucheur"), TEXT("speed"), 0.f) * 100.0;
	const double Apart = BSEnemyTestData::Root(TEXT("separation_distance"), 0.f) * 100.0;
	const double Gain = BSEnemyTestData::Root(TEXT("separation_gain"), 0.f);
	const double Lookahead = BSEnemyTestData::Root(TEXT("separation_lookahead"), 1.f);
	constexpr int32 Count = 10;
	constexpr double Radius = 45.0;
	for (const BST::FObstacle& O : Obstacles)
	{
		const double Half = O.Radius > 0.0 ? O.Radius : O.HalfX;
		const FVector Hero(Half + 400.0, 0, 0);
		FVector Pos[Count];
		FVector Normal[Count];
		bool bContact[Count] = {};
		bool bThere[Count] = {};
		FBSSkirt Skirt[Count];
		for (int32 i = 0; i < Count; ++i)
		{
			Pos[i] = FVector(-Half - 120.0 - 100.0 * (i / 5), (i % 5 - 2) * 100.0, 0);
			Skirt[i].MemoryTicks = FMath::RoundToInt(BSEnemyTestData::Root(TEXT("skirt_memory_ticks"), 20.f));
		}
		int32 Arrived = 0;
		int32 Steps = 0;
		while (Arrived < Count && Steps < 600)
		{
			++Steps;
			for (int32 i = 0; i < Count; ++i)
			{
				if (bThere[i]) { continue; }
				FVector Want = (Hero - Pos[i]).GetSafeNormal2D() * Speed;
				TArray<FVector> Others;
				for (int32 j = 0; j < Count; ++j)
				{
					if (j != i && !bThere[j]) { Others.Add(Pos[j]); }
				}
				FBSSeparation Crowd;
				Crowd.Sense(Pos[i], Others, Apart, Lookahead);
				Want = Crowd.Apply(Want, Gain);
				if (bContact[i]) { Skirt[i].Touch(Want, Normal[i], Pos[i]); }
				const FVector Next = Skirt[i].Step(Want);
				Pos[i] += FVector(Next.X, Next.Y, 0) * BST::Dt;
				bContact[i] = BST::Push(O, Radius, Pos[i], Normal[i]);
				if ((Pos[i] - Hero).Size() < 200.0)
				{
					bThere[i] = true;
					++Arrived;
				}
			}
		}
		BS_EQ("les dix Faucheurs contournent l'obstacle", Arrived, Count);
		BS_TRUE("en moins de 6 s", Steps < 360);
	}
	BS_PASS;
}

BS_TEST(FBSFlyerBodyClipTest, "BestSlayer.Enemies.Specials.FlyerLiesOnTheGround")
{
	using S = EBSVolantStage;
	FBSVolantBody Body;
	auto Is = [&Body](S Stage, bool bLow, bool bStruck, bool bDone, const TCHAR* Want) { return Body.Step(Stage, bLow, bStruck, bDone) == FString(Want); };
	BS_TRUE("en vol, l'animateur choisit", Is(S::Orbit, false, true, true, TEXT("")) && !Body.bHold);
	BS_TRUE("la préparation et le piqué aussi", Is(S::Prep, false, false, true, TEXT("")) && Is(S::Dive, true, false, true, TEXT("")) && !Body.bHold);
	BS_TRUE("interrompu en l'air, il retombe d'abord", Is(S::Ground, false, true, true, TEXT("")) && !Body.bHold);
	BS_TRUE("il s'écrase au contact", Is(S::Ground, true, false, false, TEXT("land")) && Body.bHold);
	BS_TRUE("l'écrasement va au bout", Is(S::Ground, true, false, false, TEXT("")));
	BS_TRUE("puis il reste étalé", Is(S::Ground, true, false, true, TEXT("grounded")));
	BS_TRUE("sans relancer la boucle", Is(S::Ground, true, false, true, TEXT("")));
	BS_TRUE("frappé au sol, il y reste", Is(S::Ground, true, true, false, TEXT("grounded_hit")));
	BS_TRUE("un second coup se voit", Is(S::Ground, true, true, false, TEXT("grounded_hit")));
	BS_TRUE("il se rétale sans s'écraser de nouveau", Is(S::Ground, true, false, true, TEXT("grounded")));
	BS_TRUE("il remonte", Is(S::Climb, true, false, false, TEXT("climb")) && Is(S::Climb, false, true, false, TEXT("")) && Body.bHold);
	BS_TRUE("puis rend la main en vol", Is(S::Orbit, false, false, false, TEXT("idle")) && !Body.bHold);
	BS_TRUE("une seule fois", Is(S::Orbit, false, false, false, TEXT("")));
	BS_PASS;
}

BS_TEST(FBSFissureurCorpseTest, "BestSlayer.Enemies.Specials.BurrowerDiesAboveGround")
{
	FBSFissureurBody Body;
	Body.Enter();
	Body.Step(EBSEnemyPhase::Windup, 0.4f, 0.8f, 0.45f);
	BS_NEAR("à mi-préparation, il est à moitié enfoui", Body.Depth, 0.5, 1e-4);
	Body.Enter();
	Body.StepCorpse(0.f);
	BS_NEAR("tué là, il ne bouge pas pendant l'arrêt sur image", Body.Depth, 0.5, 1e-4);
	for (int32 I = 0; I < 6; ++I) { Body.StepCorpse(BSEnemySpecialsTest::Dt); }
	BS_NEAR("un dixième de seconde plus tard, il est posé au sol", Body.Depth, 0.0, 1e-4);
	Body.Step(EBSEnemyPhase::Active, 0.1f, 0.8f, 0.45f);
	Body.Enter();
	Body.Step(EBSEnemyPhase::Recover, 0.225f, 0.8f, 0.45f);
	BS_NEAR("vivant, il ressort au rythme de la fiche", Body.Depth, 0.5, 1e-4);
	BS_PASS;
}

BS_TEST(FBSFissureurExitTest, "BestSlayer.Enemies.Specials.BurrowerLeavesNoSlabs")
{
	const FBSFissureurTuning T = FBSFissureurTuning::FromData(BSEnemyTestData::FGetter{TEXT("fissureur")});
	// Un boss arrive : une fissure annoncée, une en feu, le corps sous terre
	TArray<FBSFissure> Open;
	Open.Add(FBSFissure::Make(T, FVector::ZeroVector, FVector(1, 0, 0)));
	Open.Add(FBSFissure::Make(T, FVector(900, 0, 0), FVector(0, 1, 0)));
	for (float Age = 0.f; Age < T.ZoneTelegraph + 0.3f; Age += 1.f / 60.f) { Open[1].Step(1.f / 60.f); }
	BS_TRUE("avant : ses dalles se redessinent à chaque image", BSFissureRules::Slabs(Open.Num(), 240) == BSFissureRules::ESlabs::Draw);
	int32 Told = 0;
	BSFissureRules::Quit(Open, [&Told](const FBSFissure&) { ++Told; });
	BS_EQ("chaque fissure est dite éteinte", Told, 2);
	BS_EQ("aucune ne peut plus s'ouvrir ni brûler", Open.Num(), 0);
	BS_TRUE("les dalles déjà soulevées sont retirées", BSFissureRules::Slabs(Open.Num(), 240) == BSFissureRules::ESlabs::Wipe);
	BS_TRUE("puis plus rien à faire", BSFissureRules::Slabs(Open.Num(), 0) == BSFissureRules::ESlabs::Keep);

	// Chassé pendant qu'il file sous terre : il ressort (étourdi puis debout, à l'instant) avant de s'en aller
	FBSFissureurBody Body;
	Body.Step(EBSEnemyPhase::Active, 0.2f, T.Burrow, T.EmergeRise);
	BS_NEAR("sous terre", Body.Depth, 1.f, 1e-4);
	Body.Enter();
	Body.Enter();
	Body.Step(EBSEnemyPhase::Move, T.EmergeRise, T.Burrow, T.EmergeRise);
	BS_NEAR("revenu au sol", Body.Depth, 0.f, 1e-4);
	BS_PASS;
}

BS_TEST(FBSReflectedOrbTypeTest, "BestSlayer.Enemies.Rules.ReflectedOrbIgnoresPhysicalResist")
{
	// Orbe « faille » du Tireur renvoyé (ABSEnemyProjectile::ReflectedHit donne ce type) : ni armure, ni résistance physique du Tank
	auto Hit = [](const TCHAR* Type, const TCHAR* Key)
	{
		return BSCombatMath::ResolveDamage(100.f, 1.f, false, 2.f, BSEnemyTestData::Number(Type, Key, 0.f), BSEnemyTestData::Number(Type, TEXT("armor"), 0.f), false);
	};
	BS_EQ("Tank : dégâts entiers", Hit(TEXT("tank"), TEXT("resist.faille")), 100);
	BS_EQ("Soigneur : 20 % de plus", Hit(TEXT("soigneur"), TEXT("resist.faille")), 120);
	BS_PASS;
}

BS_TEST(FBSFloorPatchTest, "BestSlayer.Enemies.Fx.OmensFollowTheGround")
{
	int32 Probes = 0;
	// Rampe de 20 % vers +X, estrade de 60 cm au-delà de Y = 100, vide au-delà de X = 200
	const FBSFloorPatch::FProbe Probe = [&Probes](const FVector& P, float& OutZ)
	{
		++Probes;
		OutZ = P.Y > 100.0 ? 60.f : static_cast<float>(P.X) * 0.2f;
		return P.X <= 200.0;
	};
	FBSFloorPatch Floor;
	BS_NEAR("fermé : la hauteur du point", Floor.Z(FVector(5, 5, 7)), 7.0, 1e-4);
	Floor.Open(FVector::ZeroVector, 270.f, Probe);
	BS_NEAR("rampe suivie", Floor.Z(FVector(90, -60, 0)), 18.0, 0.01);
	BS_NEAR("posé trois centimètres au-dessus", Floor.On(FVector(-50, 0, 0), 3.f).Z, -7.0, 0.01);
	BS_NEAR("estrade", Floor.Z(FVector(0, 170, 0)), 60.0, 0.01);
	bool bBuried = false;
	for (int32 Y = -200; Y <= 200; Y += 5) { bBuried |= Floor.Z(FVector(0, Y, 0)) < (Y > 100 ? 59.9f : -0.1f); }
	BS_FALSE("jamais sous le sol au bord d'une marche", bBuried);
	BS_NEAR("rien ne flotte au pied de la marche", Floor.Z(FVector(0, 90, 0)), 0.0, 0.01);
	BS_NEAR("et le dessus commence à son bord", Floor.Z(FVector(0, 112, 0)), 60.0, 0.01);
	FBSVfxMesh Cone;
	BSEnemyFx::SlamCone(Cone, Floor, FVector::ZeroVector, FVector(0, 1, 0), 180.f, 30.f, 0.5f, BSEnemyFx::FView(), FLinearColor(1.f, 0.f, 0.f));
	bool bAcross = false;
	for (int32 I = 0; I + 2 < Cone.Vertices.Num(); I += 3)
	{
		const double Za = Cone.Vertices[I].Z, Zb = Cone.Vertices[I + 1].Z, Zc = Cone.Vertices[I + 2].Z;
		bAcross |= FMath::Max(Za, FMath::Max(Zb, Zc)) > 55.0 && FMath::Min(Za, FMath::Min(Zb, Zc)) < 50.0;
	}
	BS_FALSE("aucun voile tendu en travers de la marche", bAcross);
	BS_NEAR("au-dessus du vide, la hauteur des pieds", Floor.Z(FVector(255, -60, 0)), 0.0, 0.01);
	const int32 Before = Probes;
	Floor.Z(FVector(90, -60, 0));
	BS_EQ("aucun point sondé deux fois", Probes, Before);
	BS_TRUE("relu s'il est poussé d'un pas", Floor.IsAround(FVector(10, 0, 0)) && !Floor.IsAround(FVector(30, 0, 0)));
	BS_PASS;
}

BS_TEST(FBSConeShareTest, "BestSlayer.Enemies.Fx.NextSlamStandsOut")
{
	auto Cone = [](double Y, float LeftS)
	{
		BSEnemyFx::FConeOmen C;
		C.Feet = FVector(0, Y, 0);
		C.ReachCm = 280.f;
		C.LeftS = LeftS;
		return C;
	};
	TArray<BSEnemyFx::FConeOmen> Cones;
	Cones.Add(Cone(0.0, 0.4f));
	BS_NEAR("seul : pleine force", BSEnemyFx::ShareCones(Cones, 0).Veil, 1.0, 1e-4);
	Cones.Add(Cone(60.0, 0.2f));
	Cones.Add(Cone(-60.0, 0.6f));
	Cones.Add(Cone(2000.0, 0.f));
	const BSEnemyFx::FConeShare Late = BSEnemyFx::ShareCones(Cones, 0), First = BSEnemyFx::ShareCones(Cones, 1), Last = BSEnemyFx::ShareCones(Cones, 2);
	BS_NEAR("le prochain coup garde son front entier", First.Front, 1.0, 1e-4);
	BS_TRUE("les suivants s'effacent", Late.Front < 0.3f && Last.Front < 0.3f && First.Veil > 3.f * Late.Veil);
	BS_TRUE("voiles superposés : jamais plus qu'un seul", First.Veil + Late.Veil + Last.Veil < 1.001f);
	BS_NEAR("un Tank au loin ne compte pas", BSEnemyFx::ShareCones(Cones, 3).Veil, 1.0, 1e-4);
	for (BSEnemyFx::FConeOmen& C : Cones) { C.LeftS = 0.3f; }
	BS_NEAR("en même temps : chacun sa part de voile", BSEnemyFx::ShareCones(Cones, 1).Veil, 1.0 / 3.0, 1e-3);
	BS_PASS;
}

/** Le cône est fait des mêmes dalles sur tous les sols : ni la pente ni le bord d'un socle ne le découpent. */
BS_TEST(FBSConeCostTest, "BestSlayer.Enemies.Fx.SlamConeStaysLight")
{
	const FLinearColor Red(1.f, 0.f, 0.f);
	auto Count = [&Red](const FBSFloorPatch::FProbe& Probe)
	{
		FBSFloorPatch Floor;
		Floor.Open(FVector::ZeroVector, 280.f, Probe);
		FBSVfxMesh Cone;
		BSEnemyFx::SlamCone(Cone, Floor, FVector::ZeroVector, FVector(1, 0, 0), 280.f, 50.f, 0.55f, BSEnemyFx::FView(), Red);
		return Cone.Vertices.Num();
	};
	const int32 Flat = Count([](const FVector&, float& OutZ) { OutZ = 0.f; return true; });
	const int32 Ramp = Count([](const FVector& P, float& OutZ) { OutZ = static_cast<float>(P.X) * 0.4f; return true; });
	const int32 Step = Count([](const FVector& P, float& OutZ) { OutZ = P.X > 130.0 ? 40.f : 0.f; return true; });
	BS_TRUE("des dalles, pas un voile", Flat > 200);
	BS_EQ("une rampe régulière ne coûte pas plus que le plat", Ramp, Flat);
	BS_TRUE("le bord d'un socle non plus", Step <= Flat * 11 / 10);
	BS_PASS;
}

BS_TEST(FBSOmenCalmTest, "BestSlayer.Enemies.Fx.EffetsReduitsPourToutesLesAnnonces")
{
	const FLinearColor Red(1.f, 0.f, 0.f);
	/** La pierre de chaque annonce, à deux instants proches, juste avant le coup. */
	const auto Moves = [&Red](int32 Which)
	{
		FBSVfxMesh Rock[2];
		for (int32 I = 0; I < 2; ++I)
		{
			FBSVfxMesh Glow, Dust;
			Glow.Stone = &Rock[I];
			const BSEnemyFx::FView View{FVector(-400, 0, 330), 0.4f + 0.05f * static_cast<float>(I), 4.f};
			const FBSFloorPatch Floor;
			if (Which == 0) { BSEnemyFx::SlamCone(Glow, Floor, FVector::ZeroVector, FVector(1, 0, 0), 280.f, 50.f, 0.96f, View, Red); }
			else if (Which == 1) { BSEnemyFx::AttackZone(Glow, FBSAttackZone::Arc(FVector::ZeroVector, FVector(1, 0, 0), 60.f, 330.f, 60.f), Floor, 0.96f, EBSLateKind::LongReap, View, Red); }
			else if (Which == 2) { BSEnemyFx::AttackZone(Glow, FBSAttackZone::Lane(FVector::ZeroVector, FVector(1, 0, 0), -60.f, 800.f, 115.f), Floor, 0.96f, EBSLateKind::Gust, View, Red); }
			else if (Which == 3) { BSEnemyFx::AttackZone(Glow, FBSAttackZone::Strip(FVector::ZeroVector, FVector(1, 0, 0), 0.f, 700.f, 35.f), Floor, 0.96f, EBSLateKind::PearlWire, View, Red); }
			else
			{
				FBSFissure Crack = FBSFissure::Make(FBSFissureurTuning(), FVector::ZeroVector, FVector(1, 0, 0));
				Crack.Age = 0.97f * Crack.Telegraph;
				BSEnemyFx::Fissure(Glow, Dust, Crack, Floor, 3, View, BSEnemyFx::FFissureLook());
			}
		}
		if (Rock[0].Vertices.Num() == 0 || Rock[0].Vertices.Num() != Rock[1].Vertices.Num()) { return true; }
		double Most = 0.0;
		for (int32 I = 0; I < Rock[0].Vertices.Num(); ++I) { Most = FMath::Max(Most, (Rock[0].Vertices[I] - Rock[1].Vertices[I]).Size()); }
		return Most > 0.01;
	};
	for (int32 Which = 0; Which < 5; ++Which)
	{
		BSBrokenGround::UseCalm(true);
		const bool bCalmMoves = Moves(Which);
		BSBrokenGround::UseCalm(false);
		BS_FALSE("effets réduits : aucune dalle ne tremble", bCalmMoves);
		BS_TRUE("sinon elles tremblent juste avant le coup", Moves(Which));
	}
	BS_PASS;
}

BS_TEST(FBSConeCameraTest, "BestSlayer.Enemies.Fx.LeConeSeRegleSurLaCamera")
{
	const auto Top = [](double Away)
	{
		FBSVfxMesh Cone;
		const BSEnemyFx::FView View{FVector(-Away, 0, 330), 0.f, 4.f};
		BSEnemyFx::SlamCone(Cone, FBSFloorPatch(), FVector::ZeroVector, FVector(1, 0, 0), 280.f, 50.f, 0.9f, View, FLinearColor(1.f, 0.f, 0.f));
		double Z = 0.0;
		for (const FVector& V : Cone.Vertices) { Z = FMath::Max(Z, V.Z); }
		return Z;
	};
	BS_TRUE("vues de loin, ses dalles se dressent davantage", Top(1500.0) > 1.3 * Top(300.0));
	BS_PASS;
}

BS_TEST(FBSFissureSlabsTest, "BestSlayer.Enemies.Fx.FissureLiftsSlabsWithoutBranches")
{
	auto Get = [](const TCHAR* Key, float Default) { return BSEnemyTestData::Number(TEXT("fissureur"), Key, Default); };
	BSEnemyFx::FFissureLook Look;
	Look.Read(Get);
	BS_NEAR("réglages lus dans la fiche", Look.SlabSize.X, BSEnemyTestData::Number(TEXT("fissureur"), TEXT("fissure_look.slab_size_0"), -1.f) * 100.f, 1e-3);
	FBSFissure Zone = FBSFissure::Make(FBSFissureurTuning::FromData(Get), FVector::ZeroVector, FVector(1, 0, 0));
	FBSFloorPatch Floor;
	BS_NEAR("rien avant l'annonce", BSEnemyFx::SlabUp(Zone, 0.5f, Look), 0.0, 1e-4);
	Zone.Age = Zone.Telegraph * 0.99f;
	const float Warned = BSEnemyFx::SlabUp(Zone, 0.5f, Look);
	BS_TRUE("soulevées à la fin de l'annonce, pas dressées", Warned > 0.5f && Warned < 0.9f);
	int32 Count = 0;
	float Low = 0.f, High = 0.f, Top = 0.f;
	bool bInward = false;
	auto Look3 = [&]()
	{
		FBSVfxMesh Rock;
		BSEnemyFx::FissureSlabs(&Rock, nullptr, Zone, Floor, 5, 1.f, Look);
		Count = Rock.Vertices.Num();
		Low = High = Top = 0.f;
		for (const FVector& V : Rock.Vertices)
		{
			Low = FMath::Min(Low, static_cast<float>(V.Y));
			High = FMath::Max(High, static_cast<float>(V.Y));
			Top = FMath::Max(Top, static_cast<float>(V.Z));
		}
		for (int32 S = 0; S + 35 < Count; S += 36)
		{
			FVector Heart = FVector::ZeroVector;
			for (int32 I = 0; I < 36; ++I) { Heart += Rock.Vertices[S + I] / 36.0; }
			for (int32 I = S; I < S + 36; I += 3)
			{
				const FVector A = Rock.Vertices[I], B = Rock.Vertices[I + 1], C = Rock.Vertices[I + 2];
				bInward |= FVector::DotProduct(FVector::CrossProduct(B - A, C - A), (A + B + C) / 3.0 - Heart) < -1.0;
			}
		}
	};
	Look3();
	const int32 First = Count;
	BS_TRUE("elles montrent la largeur du couloir", Low < -0.7f * Zone.HalfWidthCm && High > 0.7f * Zone.HalfWidthCm);
	BS_TRUE("sans déborder d'une main", Low > -1.2f * Zone.HalfWidthCm && High < 1.2f * Zone.HalfWidthCm);
	BS_TRUE("elles sortent du sol", Top > 5.f);
	BS_FALSE("faces tournées vers l'extérieur", bInward);
	// Aucune branche : pendant l'annonce, rien ne brille entre l'axe et les bords au ras du sol
	FBSVfxMesh Glow, Dust, Rim;
	Glow.Stone = &Rim;
	BSEnemyFx::Fissure(Glow, Dust, Zone, Floor, 5, BSEnemyFx::FView(), Look);
	bool bBranch = false;
	for (const FVector& V : Glow.Vertices)
	{
		const double Off = FMath::Abs(V.Y) / Zone.HalfWidthCm;
		bBranch |= Off > 0.5 && Off < 0.9 && V.X > Zone.Origin.X + 10.0 && V.X < Zone.Origin.X + Zone.LengthCm - 10.0;
	}
	BS_FALSE("aucun rameau lumineux au sol", bBranch);
	float Inner = 1.0e6f;
	for (const FVector& V : Rim.Vertices)
	{
		if (V.X > Zone.Origin.X + 90.0 && V.X < Zone.Origin.X + Zone.LengthCm - 90.0) { Inner = FMath::Min(Inner, static_cast<float>(FMath::Abs(V.Y)) / Zone.HalfWidthCm); }
	}
	BS_TRUE("les dalles cassées restent au bord du couloir", Rim.Vertices.Num() > 0 && Inner < 1.f);
	std::printf("  mesure : liseré de la fissure, au plus près de l'axe %.2f demi-largeur\n", Inner);
	Zone.Age = Zone.Telegraph + Zone.Rush + 0.1f;
	BS_TRUE("dressées après le front", BSEnemyFx::SlabUp(Zone, 0.5f, Look) > 0.95f);
	Glow.Vertices.Reset();
	Glow.Colors.Reset();
	BSEnemyFx::Fissure(Glow, Dust, Zone, Floor, 5, BSEnemyFx::FView(), Look);
	float Burning = 0.f;
	for (int32 I = 0; I < Glow.Vertices.Num(); ++I)
	{
		if (Glow.Colors[I].A > 0.05f) { Burning = FMath::Max(Burning, static_cast<float>(FMath::Abs(Glow.Vertices[I].Y))); }
	}
	BS_TRUE("tant qu'il brûle, le couloir se voit sur toute sa largeur", Burning > 0.88f * Zone.HalfWidthCm);
	Look3();
	BS_EQ("toujours le même nombre de sommets", Count, First);
	Zone.Age = Zone.Telegraph + Zone.Rush + Zone.BurnTime;
	BS_NEAR("retombées à la fin de la brûlure", BSEnemyFx::SlabUp(Zone, 0.5f, Look), 0.0, 1e-4);
	BS_PASS;
}

#endif
