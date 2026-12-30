// Débordement : cerveau des bots, aspect du Fanal et compteurs de partie, comparés cas par cas aux règles GODOT
// (BSPvpGodotGoldenIa.h, écrit par unreal/tools/pvp_golden_ia.gd).
// Cloud : bash unreal/tools/cloud-tests/run.sh pvp

#include "../../Tests/BSTestMacros.h"

#if defined(BS_CLOUD_TESTS) || WITH_DEV_AUTOMATION_TESTS

#include "BSPvpGodotGoldenIa.h"
#include "BSPvpTestData.h"
#include "PvP/BSDebordementLayout.h"
#include "PvP/BSFanalRules.h"
#include "PvP/BSPvpBotBrain.h"
#include "PvP/BSPvpMatchState.h"

#include <cmath>
#include <cstdio>
#include <cstring>

namespace BSPvpGoldenIaUtil
{
	const TCHAR* const TypeNames[] = {TEXT("faucheur"), TEXT("tireur"), TEXT("tank"), TEXT("petard"), TEXT("hero")};
	const TCHAR* const KindNames[] = {TEXT("pack"), TEXT("barrage"), TEXT("petards"), TEXT("wall"), TEXT("champion"),
		TEXT("gift"), TEXT("curse_fog"), TEXT("curse_heavy"), TEXT("miniboss")};
	const EBSPvpGoal Goals[] = {EBSPvpGoal::Defend, EBSPvpGoal::Invade, EBSPvpGoal::Boss, EBSPvpGoal::Retreat};

	inline float F(double V) { return static_cast<float>(V); }
	inline int32 I(double V) { return static_cast<int32>(V); }

	inline double GoalIndex(EBSPvpGoal G)
	{
		for (int32 k = 0; k < 4; ++k) { if (Goals[k] == G) { return k; } }
		return -1.0;
	}

	inline double Reason(EBSPvpRefusal R)
	{
		switch (R)
		{
		case EBSPvpRefusal::Locked: return 1.0;
		case EBSPvpRefusal::Cap: return 2.0;
		case EBSPvpRefusal::Full: return 3.0;
		case EBSPvpRefusal::Funds: return 4.0;
		default: return 0.0;
		}
	}

	struct FRun
	{
		FBSPvpBotConfig Bots;
		FBSFanalLookConfig Look;
		FBSDebordementConfig Deb;
		FBSPvpPaths Paths;
		FBSPvpMatchState State;

		FRun()
			: Bots(BSPvpTestData::Match().Bots)
			, Look(BSPvpTestData::Match().FanalLook)
			, Deb(BSPvpTestData::Debordement())
			, Paths(FBSDebordementLayout::Build(BSPvpTestData::Arena(), Deb, 6).Paths)
			, State(Deb, BSPvpTestData::Economy())
		{
		}

		bool Do(const BSPvpGodotGoldenIa::FCase& C, double (&Out)[8])
		{
			const double* In = C.In;
			auto Is = [&C](const char* Name) { return std::strcmp(C.Fn, Name) == 0; };
			if (Is("Decide"))
			{
				FBSPvpBotContext X;
				X.HpRatio = F(In[0]); X.bInHome = In[1] != 0.0; X.HomeDist = F(In[2]); X.Pressure = F(In[3]);
				X.bBreachOpen = In[4] != 0.0; X.BreachLeftS = F(In[5]); X.bBossActive = In[6] != 0.0; X.bAnchor = In[7] != 0.0;
				X.bAllyHome = In[8] != 0.0; X.bSolo = In[9] != 0.0; X.bEscortBoss = In[10] != 0.0; X.EnemyHpRatio = F(In[11]);
				X.PrevGoal = Goals[I(In[12])];
				const BSPvpBotBrain::FUtilities U = BSPvpBotBrain::Utilities(X, Bots);
				Out[0] = GoalIndex(BSPvpBotBrain::Decide(X, Bots));
				Out[1] = U.Defend; Out[2] = U.Invade; Out[3] = U.Boss; Out[4] = U.Retreat;
			}
			else if (Is("Pick"))
			{
				TArray<FBSPvpBotPrey> Prey;
				for (int32 k = 0; k < 6; ++k)
				{
					FBSPvpBotPrey P;
					P.Id = k;
					P.At = FVector2D(In[5 + k * 4], In[6 + k * 4]);
					P.Type = TypeNames[I(In[7 + k * 4])];
					P.Weight = F(In[8 + k * 4]);
					Prey.Add(P);
				}
				Out[0] = BSPvpBotBrain::PickMonster(Prey, BSDebordementRules::FanalPos(BSPvpTeams::At(I(In[0])), Deb), FVector2D(In[1], In[2]), I(In[3]), Bots, I(In[4]));
			}
			else if (Is("PlanSend"))
			{
				FBSPvpSendPlanInput P;
				P.Rancune = F(In[0]); P.EnemyPressure = F(In[1]); P.bDuel = In[2] != 0.0; P.bHeavyUsed = In[3] != 0.0;
				P.SendIndex = I(In[4]); P.Now = F(In[5]); P.LastSend = F(In[6]);
				for (int32 k = 0; k < 9; ++k)
				{
					FBSPvpBotMenuItem M;
					M.Kind = KindNames[k]; M.Price = F(In[7 + k * 3]); M.bOk = In[8 + k * 3] != 0.0; M.bFundsOnly = In[9 + k * 3] != 0.0;
					P.Menu.Add(M);
				}
				const FString Kind = BSPvpBotBrain::PlanSend(P, Bots);
				Out[0] = -1.0;
				for (int32 k = 0; k < 9; ++k) { if (Kind == KindNames[k]) { Out[0] = k; } }
			}
			else if (Is("Path"))
			{
				const FVector2D A(In[0], In[1]), B(In[2], In[3]);
				const FVector2D W = BSPvpBotBrain::NextWaypoint(A, B, Paths, Bots);
				const FVector2D D = BSPvpBotBrain::Steer(A, W, Paths.Obstacles, Bots.AvoidMargin);
				Out[0] = W.X; Out[1] = W.Y; Out[2] = D.X; Out[3] = D.Y; Out[4] = BSPvpBotBrain::YawTo(A, B);
			}
			else if (Is("Rift"))
			{
				const int32 N = BSFanalRules::NotchFor(F(In[0]), I(In[1]), Look);
				const float Y = BSFanalRules::NotchHeight(N, Look);
				Out[0] = N; Out[1] = Y; Out[2] = BSFanalRules::GaugeLit(Y, Look); Out[3] = BSFanalRules::FailleEnergy(F(In[0]), Look);
			}
			else if (Is("Tower"))
			{
				const float H = F(In[0]);
				Out[0] = BSFanalRules::FlameHeight(H, Look); Out[1] = BSFanalRules::FlameSize(H, Look); Out[2] = BSFanalRules::Gutter(H, Look);
				Out[3] = BSFanalRules::Wear(H, Look); Out[4] = BSFanalRules::TornPanes(H, 16, Look); Out[5] = BSFanalRules::SmokeLevel(H, Look);
				Out[6] = BSFanalRules::SilhouetteStage(H, Look);
			}
			else if (Is("State"))
			{
				const EBSPvpTeam Team = BSPvpTeams::At(I(In[1]));
				State.AdvanceClock(F(In[2]));
				switch (I(In[0]))
				{
				case 0:
				case 1: State.AddKill(Team, F(In[3]), In[4] != 0.0, F(In[5])); break;
				case 2: State.AddCleanWave(Team, F(In[3]), F(In[4])); break;
				case 3:
				{
					const FBSPvpSendResult R = State.TrySend(Team, KindNames[I(In[3])], F(In[2]), I(In[4]), I(In[5]));
					Out[6] = R.bOk ? R.Price : -Reason(R.Reason);
					break;
				}
				case 4: State.OnSentKilled(Team, F(In[3]), I(In[4])); break;
				default: State.UpdateTiers(F(In[3]), F(In[4]), F(In[5]), F(In[6])); break;
				}
				for (int32 k = 0; k < 2; ++k)
				{
					Out[k] = State.GetRancune(BSPvpTeams::At(k));
					Out[2 + k] = State.GetSentAlive(BSPvpTeams::At(k));
					Out[4 + k] = State.GetTier(BSPvpTeams::At(k));
				}
			}
			else { return false; }
			return true;
		}
	};
}

BS_TEST(FBSPvpGodotGoldenIaTest, "BestSlayer.PvP.GodotGoldenIa")
{
	BSPvpGoldenIaUtil::FRun Run;
	for (int32 c = 0; c < BSPvpGodotGoldenIa::Count; ++c)
	{
		const BSPvpGodotGoldenIa::FCase& C = BSPvpGodotGoldenIa::Cases[c];
		double Out[8] = {0, 0, 0, 0, 0, 0, 0, 0};
		bool bOk = Run.Do(C, Out);
		for (int32 k = 0; k < C.NOut; ++k) { bOk = bOk && std::fabs(Out[k] - C.Out[k]) <= 0.005; }
		char Label[320];
		std::snprintf(Label, sizeof(Label), "%s, cas %d : (%.3f %.3f %.3f %.3f %.3f %.3f %.3f) au lieu de (%.3f %.3f %.3f %.3f %.3f %.3f %.3f)", C.Fn, c,
			Out[0], Out[1], Out[2], Out[3], Out[4], Out[5], Out[6], C.Out[0], C.Out[1], C.Out[2], C.Out[3], C.Out[4], C.Out[5], C.Out[6]);
#ifdef BS_CLOUD_TESTS
		BS_TRUE(Label, bOk);
#else
		TestTrue(UTF8_TO_TCHAR(Label), bOk);
#endif
	}
	BS_PASS;
}

#endif
