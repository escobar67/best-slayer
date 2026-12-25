// Entrée d'un boss vue par le joueur : survivants de la vague, entrée courte d'un boss connu, vue rendue, équipe qui change.
// Cloud : unreal/tools/cloud-tests/run.sh boss_entree. Avant : bosses.json seul ; après : avec Data/reglages.

#include "BSTestMacros.h"
#include "BSVfxTestData.h"
#include "Bosses/BSBossLogic.h"
#include "Bosses/BSBossTeam.h"
#include "Enemies/BSSurvivorExit.h"
#include "Hero/Control/BSHeroCameraRules.h"
#include "Presentation/BSBossArrival.h"

#include <cstdio>

namespace BSBossEntranceTestKit
{
	const TCHAR* const Bosses[] = {TEXT("contremaitre"), TEXT("mere_crachat"), TEXT("grand_recycleur"), TEXT("astrarique")};

	struct FEntry
	{
		float IntroS = 0.f, RevealS = 0.f, MaxTrauma = 0.f;
		int32 Bursts = 0;
		double MaxJump = 0.0;
	};

	/** L'entrée jouée image par image, entière ou courte ; bDoor : arène avec porte de forge. */
	FEntry Play(const FBSFlatJson& Json, const FString& Id, bool bShort, bool bBroken = false)
	{
		const FString Block = Id + TEXT(".arrival"), Short = Id + TEXT(".") + BSBossArrival::ShortKey();
		FBSVfxSheet Sheet;
		Sheet.Take(bShort ? BSBossArrival::Overlay(Json, Block, Short) : Json, Block, Block);
		FEntry Out;
		Out.IntroS = Json.NumberOr((bShort ? Short : Id) + TEXT(".intro_time"), 0.f);
		FBSArrivalPlace P;
		P.Spot = FVector(0, 750, 0);
		P.Hero = FVector(300, 2600, 0);
		P.bHero = P.bDoor = true;
		P.bDoorBroken = bBroken;
		P.Out = FVector(0, 1, 0);
		if (Id == TEXT("grand_recycleur"))
		{
			P.Spot = FVector(0, 0, 0);
			for (int32 I = 0; I < 21; ++I)
			{
				const double A = static_cast<double>(I) * 2.4;
				FBSScrapHome H;
				H.At = FVector(FMath::Cos(A), FMath::Sin(A), 0.0) * (600.0 + 70.0 * static_cast<double>(I));
				P.Scraps.Add(H);
			}
		}
		FBSBossArrival A;
		A.Setup(Sheet, Out.IntroS, P, false);
		Out.RevealS = A.RevealS();
		FVector Last = A.Pose(90.f).Feet;
		TArray<FBSArrivalEvent> Events;
		for (int32 I = 0; I < 1200 && !A.IsDone(); ++I)
		{
			A.Step(1.f / 60.f, Events);
			Out.MaxJump = FMath::Max(Out.MaxJump, (A.Pose(90.f).Feet - Last).Size());
			Last = A.Pose(90.f).Feet;
		}
		for (const FBSArrivalEvent& E : Events)
		{
			Out.MaxTrauma = FMath::Max(Out.MaxTrauma, E.Trauma);
			Out.Bursts += E.Kind == EBSArrivalBeat::DoorBurst ? 1 : 0;
		}
		return Out;
	}
}

BS_TEST(FBSBossEntranceSurvivorsTest, "BestSlayer.Boss.Entrance.Survivors")
{
	using namespace BSBossEntranceTestKit;
	FBSFlatJson Before, After;
	BS_TRUE("données", BSVfxTestData::Load(TEXT("bosses.json"), Before) && BSVfxTestData::LoadTuned(TEXT("bosses"), After));
	for (const TCHAR* Id : Bosses)
	{
		BS_TRUE("avant : les survivants restent et frappent pendant que la caméra regarde le boss", !FBSExitTuning::Load(Before, Id, false).IsOn());
		for (int32 Short = 0; Short < 2; ++Short)
		{
			const FBSExitTuning Tuning = FBSExitTuning::Load(After, Id, Short == 1);
			const FEntry Show = Play(After, Id, Short == 1);
			BS_TRUE("après : ils cèdent l'arène", Tuning.IsOn());
			const bool bFlee = Tuning.Style == EBSExitStyle::Flee;
			BS_TRUE("le dernier est parti avant que le boss puisse frapper", Tuning.LastS() <= Show.IntroS - (bFlee ? 0.f : 0.4f));
			BS_TRUE("emportés avant sa carte-titre, ou presque", bFlee || Tuning.LastS() <= Show.RevealS + 0.15f);
			const FVector Boss(0, -2700, 0), Heart = Tuning.HeartOver(Boss);
			const FBSExitArena Arena{FVector::ZeroVector, 2850.f, true}; // Radôme
			for (int32 K = 0; K < 5; ++K)
			{
				// Du plus proche du boss au bord opposé, en passant par le milieu : le plus long chemin
				const FVector Start = FVector(300.0 * (K - 2), -1800.0 + 900.0 * K, 0.0);
				const FBSSurvivorExit Route = FBSSurvivorExit::Plan(Tuning, Start, Heart, 0.25f * static_cast<float>(K), Arena);
				FVector At = Start;
				double Shake = 0.0, Backed = 0.0;
				float T = 0.f;
				for (; !Route.Leaves(T, At); T += 1.f / 60.f)
				{
					At = At + Route.Run(T, At) * (1.0 / 60.0);
					if (T < Route.StartS)
					{
						Shake = FMath::Max(Shake, static_cast<double>(FMath::Abs(Route.Shiver(T))));
						Backed = FMath::Max(Backed, static_cast<double>(FVector::DotProduct(At - Start, Route.Away)));
					}
				}
				BS_TRUE("en attendant, il tremble", Route.StartS < 0.2f || Shake >= 1.0);
				BS_TRUE("et recule, au lieu de rester figé sous le boss", Route.StartS < 0.8f || Backed >= 25.0);
				if (Tuning.Style == EBSExitStyle::Blast && Short == 0) { BS_TRUE("sous l'ombre de la Mère-Crachat, plus d'un mètre", Backed > 120.0 && Backed < 400.0); }
				BS_TRUE("il part à l'heure", T <= Tuning.LastS() + 0.02f);
				if (bFlee) { BS_TRUE("il court jusqu'au bord de l'arène, d'où qu'il parte", At.Size() > 2850.0 - (Short == 0 ? 120.0 : 400.0)); }
				if (bFlee) { BS_TRUE("jamais vers la porte d'où sort le boss", FVector::DotProduct(At - Start, Route.Away) > 0.0); }

				// Parti : ce qui suit est une image, la même chez l'hôte et chez l'invité (Gone ne dépend que des pieds et de l'élan)
				const FBSSurvivorExit Out = Route.Gone(At, Route.Run(T, At));
				BS_TRUE("personne ne saute au départ", (Out.FeetAt(0.f) - At).Size() < 1.0 && Out.Undone(0.f) <= 0.f && Out.Size(0.f) >= 0.999f);
				FVector Last = At;
				double Jump = 0.0;
				bool bAbove = true;
				for (float G = 0.f; !Out.IsOver(G); G += 1.f / 60.f)
				{
					const FVector Now = Out.FeetAt(G);
					Jump = FMath::Max(Jump, (Now - Last).Size());
					bAbove = bAbove && Now.Z >= -1.0;
					Last = Now;
				}
				Last = Out.FeetAt(Out.MoveS);
				BS_TRUE("jamais sous le sol", bAbove);
				BS_TRUE("le geste se suit des yeux", Jump < (Out.Size(Out.MoveS) < 1.f ? 400.0 : 60.0));
				BS_TRUE("il ne reste rien de lui à la fin, sans mort", Out.Undone(Out.MoveS) >= 0.999f);
				if (bFlee) { BS_TRUE("il saute par-dessus le bord", Last.Size() > At.Size() + 250.0 && Last.Z > 50.0); }
				else if (Tuning.Style == EBSExitStyle::Blast) { BS_TRUE("soufflé loin de la chute, à la renverse", (Last - Boss).Size() > (At - Boss).Size() + 250.0 && Out.Tilt(Out.MoveS) > 45.f); }
				else
				{
					bool bWhole = true;
					for (float G = 0.f; !Out.IsOver(G); G += 1.f / 60.f)
					{
						// Entier tant qu'il n'a pas fait le tiers du chemin : on le voit filer vers le boss
						if ((Out.FeetAt(G) - Heart).Size() > 0.7 * (At - Heart).Size() + 150.0) { bWhole = bWhole && Out.Size(G) > 0.99f; }
					}
					BS_TRUE("il part entier et rapetisse en arrivant", bWhole);
				}
				if (!bFlee && Tuning.Style != EBSExitStyle::Blast) { BS_TRUE("avalé par le boss, tout petit", (Last - Heart).Size() < 1.0 && Out.Size(Out.MoveS) <= 0.11f); }
			}
		}
	}
	BS_PASS;
}

BS_TEST(FBSBossEntranceStrideTest, "BestSlayer.Boss.Entrance.Stride")
{
	// Marche de chacun (enemies.json) ; sans jambes tenues, le clip ne va pas plus vite que son allure maximale : le reste glisse
	const struct { const TCHAR* Id; double OwnMS; } Foes[] = {{TEXT("faucheur"), 4.0}, {TEXT("tireur"), 3.5}, {TEXT("tank"), 2.8}, {TEXT("petard"), 6.0},
		{TEXT("fissureur"), 2.4}, {TEXT("soigneur"), 3.6}, {TEXT("arpenteur"), 3.4}, {TEXT("bourdon"), 2.9}, {TEXT("glaneur"), 3.4}};
	constexpr double UsualRate = 1.6; // animation.json > enemies > move_rate
	FBSFlatJson After;
	BS_TRUE("données", BSVfxTestData::LoadTuned(TEXT("bosses"), After));
	const FBSExitArena Arena{FVector::ZeroVector, 2850.f, true};
	const FVector Boss(0, -2700, 0);
	for (int32 Short = 0; Short < 2; ++Short)
	{
		const FBSExitTuning Tuning = FBSExitTuning::Load(After, TEXT("contremaitre"), Short == 1);
		BS_TRUE("une allure maximale, plus haute que la marche", Tuning.Pace > UsualRate && Tuning.Pace <= 2.5f);
		double WorstOld = 0.0, WorstNew = 0.0;
		int32 Reached = 0, All = 0;
		for (const auto& F : Foes)
		{
			for (int32 K = 0; K < 60; ++K)
			{
				const double Turn = 2.399963 * K, Far = 2650.0 * FMath::Sqrt((K + 0.5) / 60.0);
				const FVector Start(Far * FMath::Cos(Turn), Far * FMath::Sin(Turn), 0.0);
				if ((Start - Boss).Size() < 500.0) { continue; }
				FBSSurvivorExit Route = FBSSurvivorExit::Plan(Tuning, Start, Boss, 0.5f, Arena);
				const double Free = Route.SpeedCm * 0.01;
				Route.KeepPace(static_cast<float>(F.OwnMS * 100.0));
				const double Kept = Route.SpeedCm * 0.01;
				WorstOld = FMath::Max(WorstOld, 1.0 - FMath::Min(UsualRate * F.OwnMS / Free, 1.0));
				WorstNew = FMath::Max(WorstNew, 1.0 - FMath::Min(Tuning.Pace * F.OwnMS / Kept, 1.0));
				FVector At = Start;
				float T = 0.f;
				for (; !Route.Leaves(T, At); T += 1.f / 60.f) { At = At + Route.Run(T, At) * (1.0 / 60.0); }
				BS_TRUE("parti à l'heure, au bord ou non", T <= Tuning.LastS() + 0.02f);
				++All;
				Reached += (At - Route.Edge).Size() < 120.0 ? 1 : 0;
			}
		}
		std::printf("  fuite %s : le sol file de %.0f %% de trop sous les pieds au pire avant, %.0f %% après ; %d départs sur %d au bord\n", Short ? "courte" : "entière", 100.0 * WorstOld, 100.0 * WorstNew, static_cast<int>(Reached), static_cast<int>(All));
		BS_TRUE("sans cette limite, les pieds glissaient", WorstOld > 0.3);
		BS_TRUE("la foulée suit la course", WorstNew < 0.01);
		BS_TRUE("presque tous atteignent le bord", Reached * 100 >= All * (Short == 1 ? 60 : 90));
	}
	BS_PASS;
}

BS_TEST(FBSBossEntranceShortTest, "BestSlayer.Boss.Entrance.Short")
{
	using namespace BSBossEntranceTestKit;
	FBSFlatJson Before, After;
	BS_TRUE("données", BSVfxTestData::Load(TEXT("bosses.json"), Before) && BSVfxTestData::LoadTuned(TEXT("bosses"), After));
	for (const TCHAR* Id : Bosses)
	{
		BS_TRUE("sans réglage, pas d'entrée courte", !Before.Has(FString(Id) + TEXT(".arrival_short.intro_time")));
		const FEntry Old = Play(Before, Id, false), Whole = Play(After, Id, false), Quick = Play(After, Id, true);
		BS_NEAR("un boss jamais vu garde toute son entrée", Whole.IntroS, Old.IntroS, 0.001f);
		BS_NEAR("à la même carte-titre", Whole.RevealS, Old.RevealS, 0.001f);
		BS_TRUE("un boss connu entre en 2,5 s environ", Quick.IntroS >= 2.4f && Quick.IntroS <= 2.75f);
		BS_TRUE("au lieu de 4,6 s et plus", Old.IntroS >= 4.5f);
		BS_TRUE("sa carte passe avant la fin", Quick.RevealS > 1.f && Quick.RevealS <= Quick.IntroS - 0.4f);
		BS_NEAR("le même choc : la plus forte secousse est gardée", Quick.MaxTrauma, Whole.MaxTrauma, 0.001f);
		BS_EQ("la porte cède une fois, comme avant", Quick.Bursts, Whole.Bursts);
		BS_TRUE("aucun saut du corps d'une image à l'autre", Quick.MaxJump < FMath::Max(1.5 * Old.MaxJump, 60.0));
	}
	const FEntry Broken = Play(After, TEXT("contremaitre"), true, true);
	BS_TRUE("porte déjà tombée : même durée, carte à temps", Broken.RevealS <= Broken.IntroS - 0.4f && Broken.Bursts == 0);
	BS_PASS;
}

BS_TEST(FBSBossEntranceViewTest, "BestSlayer.Boss.Entrance.View")
{
	FBSFlatJson Old, New;
	BS_TRUE("données", BSVfxTestData::Load(TEXT("feedback.json"), Old) && BSVfxTestData::LoadTuned(TEXT("feedback"), New));
	const auto Free = [](const FBSFlatJson& Json, float YawPerS, float Seconds)
	{
		FBSViewRelease View;
		View.ReleaseDeg = Json.NumberOr(TEXT("boss_focus.release_deg"), 0.f);
		View.ForgetDegS = Json.NumberOr(TEXT("boss_focus.release_forget_deg_s"), 4.f);
		View.GraceS = Json.NumberOr(TEXT("boss_focus.release_grace_s"), 0.f);
		View.Begin();
		float T = 0.f;
		for (; T < Seconds && !View.Step(YawPerS / 60.f, 0.f, 1.f / 60.f); T += 1.f / 60.f) {}
		return View.IsFree() ? T : -1.f;
	};
	BS_TRUE("avant : la vue reste tenue, quoi que fasse le joueur", Free(Old, 180.f, 5.f) < 0.f);
	const float Fast = Free(New, 90.f, 5.f);
	const float Grace = New.NumberOr(TEXT("boss_focus.release_grace_s"), 0.f);
	BS_TRUE("la main qui tournait encore au combat ne coupe pas les premiers instants", Grace >= 0.4f && Grace <= 0.6f && Free(New, 720.f, 0.9f * Grace) < 0.f);
	BS_TRUE("après : un vrai mouvement de regard la rend dès la fin de ce répit", Fast >= Grace && Fast < Grace + 0.05f);
	BS_TRUE("un stick usé ou une main qui tremble ne la coupe pas", Free(New, 3.f, 8.f) < 0.f);
	BS_TRUE("un lent mouvement voulu la rend aussi", Free(New, 12.f, 3.f) >= 0.f);
	BS_TRUE("la vue revient un instant avant le premier coup possible", New.NumberOr(TEXT("boss_focus.give_back_s"), 0.f) >= 0.3f);
	BS_PASS;
}

BS_TEST(FBSBossEntranceCrowdViewTest, "BestSlayer.Boss.Entrance.CrowdView")
{
	FBSFlatJson New;
	BS_TRUE("données", BSVfxTestData::LoadTuned(TEXT("feedback"), New));
	constexpr float Dt = 1.f / 60.f;
	const FBSHeroCameraConfig Camera;
	// Le vrai calcul de l'aide de foule : une vague entière autour du héros (Rise), puis chassée par le boss (sinon l'inverse)
	const auto Entrance = [&](bool bRise, bool bByRotation, float HandDegS, float& OutDrift)
	{
		FBSViewRelease View;
		View.ReleaseDeg = New.NumberOr(TEXT("boss_focus.release_deg"), 0.f);
		View.ForgetDegS = New.NumberOr(TEXT("boss_focus.release_forget_deg_s"), 4.f);
		View.Begin();
		FBSHeroCrowdPull Crowd;
		Crowd.Weight = bRise ? 0.f : 1.f;
		const float Held = -10.f;
		float Added = -Camera.CrowdExtraPitchDeg * Crowd.Weight;
		OutDrift = 0.f;
		for (float T = 0.f; T < 4.f; T += Dt)
		{
			Crowd.Step(bRise ? 1.f : 0.f, Camera, Dt);
			const float User = FBSHeroCameraRules::UserPitch(Held, Added, -80.f, 60.f);
			Added = FBSHeroCameraRules::PitchAssist(User, -Camera.CrowdExtraPitchDeg * Crowd.Weight, -80.f, 60.f);
			const float Turned = User + Added - Held;
			OutDrift += FMath::Abs(Turned);
			if (View.Step(HandDegS * Dt, bByRotation ? Turned : 0.f, Dt)) { return true; }
		}
		return false;
	};
	float Drift = 0.f;
	BS_TRUE("avant : la foule qui se vide coupait l'entrée sans un geste", Entrance(false, true, 0.f, Drift));
	BS_TRUE("avant : la foule qui grossit aussi", Entrance(true, true, 0.f, Drift));
	BS_TRUE("après : la foule tombe, l'entrée tient", !Entrance(false, false, 0.f, Drift));
	BS_TRUE("et le tangage a pourtant bougé bien au-delà du seuil", Drift > 2.f * New.NumberOr(TEXT("boss_focus.release_deg"), 0.f));
	BS_TRUE("après : la foule monte, l'entrée tient", !Entrance(true, false, 0.f, Drift) && Drift > 2.f * New.NumberOr(TEXT("boss_focus.release_deg"), 0.f));
	BS_TRUE("la main du joueur, elle, rend toujours la vue", Entrance(false, false, 60.f, Drift) && Entrance(true, false, 60.f, Drift));
	BS_PASS;
}

BS_TEST(FBSBossEntranceTeamTest, "BestSlayer.Boss.Entrance.Team")
{
	FBSFlatJson Old, New;
	BS_TRUE("données", BSVfxTestData::Load(TEXT("bosses.json"), Old) && BSVfxTestData::LoadTuned(TEXT("bosses"), New));
	constexpr float Dt = 1.f / 60.f;
	const float Per = New.NumberOr(TEXT("coop.health_per_extra_hero"), 0.f);
	const auto Mult = [Per](int32 N) { return BSBossRules::CoopHealthMult(N, Per); };

	FBSBossTeam Before;
	Before.LeaveDelayS = Old.NumberOr(TEXT("coop.leave_delay_s"), -1.f);
	Before.Begin(4);
	bool bMoved = false;
	for (int32 I = 0; I < 3600; ++I) { bMoved = bMoved || Before.Step(1, Dt); }
	BS_TRUE("avant : trois joueurs partis, le survivant garde un boss pour quatre", !bMoved);

	FBSBossTeam Team;
	Team.LeaveDelayS = New.NumberOr(TEXT("coop.leave_delay_s"), -1.f);
	Team.Begin(4);
	float Health = 1000.f * Mult(4), Max = Health;
	Health *= 0.6f;
	const auto Play = [&](int32 Heroes, float Seconds, float HitPerS)
	{
		for (float T = 0.f; T < Seconds; T += Dt)
		{
			const int32 Was = Team.Size;
			if (Team.Step(Heroes, Dt)) { const float K = Mult(Team.Size) / Mult(Was); Health *= K; Max *= K; }
			Health -= HitPerS * Dt;
		}
	};
	Play(1, Team.LeaveDelayS - 0.1f, 0.f);
	BS_EQ("une coupure brève ne change rien", Team.Size, 4);
	Play(1, 0.3f, 0.f);
	BS_EQ("puis le boss se règle sur celui qui reste", Team.Size, 1);
	BS_NEAR("à la même part de vie", Health / Max, 0.6f, 0.001f);
	BS_NEAR("ses points de vie sont ceux d'un joueur seul", Max, 1000.f, 0.5f);
	Play(4, Dt, 0.f);
	BS_EQ("le retour compte tout de suite", Team.Size, 4);
	BS_NEAR("toujours à la même part", Health / Max, 0.6f, 0.001f);

	// Partir et revenir sans cesse : la part de vie perdue ne dépasse pas celle d'une équipe restée entière
	Team.Begin(4);
	Max = 1000.f * Mult(4);
	Health = Max;
	for (int32 I = 0; I < 6; ++I) { Play(3, 3.5f, 75.f); Play(4, 0.5f, 100.f); }
	BS_TRUE("se débrancher en boucle ne sert à rien", 1.f - Health / Max <= 24.f * 100.f / (1000.f * Mult(4)));
	FBSBossStagger Gauge;
	BS_TRUE("le seuil suit aussi", FBSBossStagger::ThresholdFor(100.f, New.NumberOr(TEXT("coop.stagger_per_extra_hero"), 1.f), 4) > FBSBossStagger::ThresholdFor(100.f, 1.f, 1));
	BS_PASS;
}
