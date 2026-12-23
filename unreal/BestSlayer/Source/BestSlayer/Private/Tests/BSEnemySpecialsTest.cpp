// Fissureur, Soigneur, Volant et règles communes des ennemis (résistances, choc au mur, contournement), sur enemies.json.
// Références du vrai jeu Godot : BSEnemySpecialsGolden.h (unreal/tools/cloud-tests/modules/ennemis.golden.gd).
// Cloud : bash unreal/tools/cloud-tests/run.sh ennemis. Unreal : Automation RunTests BestSlayer.Enemies

#include "BSTestMacros.h"

#if defined(BS_CLOUD_TESTS) || WITH_DEV_AUTOMATION_TESTS

#include "BSEnemySpecialsGolden.h"
#include "BSEnemyTestData.h"
#include "Combat/BSCombatMath.h"
#include "Enemies/BSEnemyRules.h"
#include "Enemies/BSEnemySpecialBrains.h"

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
	const double Gain = BSEnemyTestData::Root(TEXT("separation_gain"), 0.f) * Apart / 10.0;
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
				for (int32 j = 0; j < Count; ++j)
				{
					const FVector Away = Pos[i] - Pos[j];
					const double D = FVector(Away.X, Away.Y, 0.0).Size();
					if (j != i && !bThere[j] && D < Apart && D > 0.01) { Want += Away / D * ((Apart - D) / Apart * Gain); }
				}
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

#endif
