#include "BSTestMacros.h"

// Corps vivant (V4, V6, V15, G3, G11, G13) : la logique du jeu sur les vrais squelettes du dépôt. Cloud seulement : le banc lit
// des fichiers que la fixture extrait des GLB.
#if defined(BS_CLOUD_TESTS)

#include "Animation/BSStrikeGlow.h"
#include "BSBodyFixture.h"

#include <cmath>
#include <cstdio>

namespace
{
	const FBSFlatJson& BodyJson()
	{
		static const FBSFlatJson Json = BodyFlat(BS_BODY_DIR "animation.flat");
		return Json;
	}

	FBodyRig BodyRig(const char* File, const char* Id, double Scale, bool bBody = true, const char* Gait = "")
	{
		FBodyRig Rig;
		if (!Rig.Start(std::string(BS_BODY_DIR) + File + ".txt", BodyJson(), Id, Scale, Gait)) { BSCloud::Fail("banc", Id); }
		Rig.bBody = bBody;
		return Rig;
	}

	struct FWalk
	{
		double Slip = 0.0, StepsPerS = 0.0;
	};

	/** 2 s de mise en route puis 3 s mesurées, à vitesse constante (m/s, + = devant). */
	FWalk BodyWalk(FBodyRig& Rig, const char* Clip, double Rate, double Speed, double Fps)
	{
		const FVector V(0.0, Speed * 100.0, 0.0);
		Rig.Play(Clip, true, Rate);
		double Floor = 1e9;
		for (int K = 0; K < 240; ++K)
		{
			Rig.Step(1.0 / 120.0, V);
			for (int32 L = 0; K > 120 && L < Rig.Body.GetLegs().Num(); ++L) { Floor = FMath::Min(Floor, Rig.Tip(L).Z); }
		}
		FBodySlip Slip;
		Slip.Low = 3.0 * Rig.Scale;
		for (int K = 0; K < static_cast<int>(3.0 * Fps); ++K)
		{
			Rig.Step(1.0 / Fps, V);
			Slip.Add(Rig, Floor);
		}
		return {Slip.PerStep(), Slip.Steps / 3.0};
	}

	FBSPoseQuat BodyRot(const FBodyRig& Rig, const char* Bone)
	{
		return Rig.Model.Skeleton.Global(Rig.Pose, Rig.Model.Skeleton.Find(FString(Bone))).Rot;
	}

	constexpr double BodyDeg = 57.29577951;
}

BS_TEST(FBSBodyFeetHoldTest, "BestSlayer.Body.PiedsTenus")
{
	const struct { const char* File; const char* Id; double Scale, Speed; } Bodies[] = {
		{"enm_faucheur_tripo_rig", "faucheur", 1.0, 4.0}, {"enm_tank_tripo_rig", "tank", 1.0, 2.8}, {"bos_contremaitre_robot", "contremaitre", 3.15, 2.8},
		{"bos_mere_crachat_tripo", "mere_crachat", 1.75, 2.4}, {"bos_grand_recycleur_tripo", "grand_recycleur", 2.1, 1.6}};
	for (const auto& B : Bodies)
	{
		FBodyRig Old = BodyRig(B.File, B.Id, B.Scale, false);
		const double Before = BodyWalk(Old, "move", 1.0, B.Speed, 60.0).Slip;
		for (const double Fps : {30.0, 60.0, 144.0})
		{
			FBodyRig Rig = BodyRig(B.File, B.Id, B.Scale);
			const double After = BodyWalk(Rig, "move", 1.0, B.Speed, Fps).Slip;
			std::printf("  %s, %3.0f images/s : glissement par appui %.1f cm avant, %.1f cm après\n", B.Id, Fps, Before, After);
			BS_TRUE("le pied glisse au moins huit fois moins", After < Before / 8.0);
			BS_TRUE("moins de 11 cm, lever et poser compris", After < 11.0);
		}
	}
	// Un pied qui porte touche le sol, à toutes les allures : la mère marchait à 33 cm du sol, le recycleur lent à 25
	for (const auto& B : Bodies)
	{
		for (const double Part : {1.0, 0.5, -0.6})
		{
			FBodyRig Rig = BodyRig(B.File, B.Id, B.Scale);
			Rig.Play("move", true);
			const FVector V(0.0, B.Speed * Part * 100.0, 0.0);
			double High = 0.0, Path = 0.0;
			int Steps = 0;
			std::vector<FVector> Last(static_cast<size_t>(Rig.Body.GetLegs().Num()));
			std::vector<bool> Held(Last.size(), false);
			for (int K = 0; K < 360; ++K)
			{
				Rig.Step(1.0 / 60.0, V);
				for (size_t L = 0; L < Last.size(); ++L)
				{
					const bool bNow = Rig.Body.IsStance(static_cast<int32>(L));
					const FVector T = Rig.Tip(static_cast<int32>(L));
					if (K > 120 && bNow) { High = FMath::Max(High, T.Z); Steps += Held[L] ? 0 : 1; }
					if (K > 120 && bNow && Held[L]) { Path += FVector2D(T.X - Last[L].X, T.Y - Last[L].Y).Size(); }
					Held[L] = bNow;
					Last[L] = T;
				}
			}
			const double LegCm = Rig.Body.GetLegs()[0].Length * B.Scale;
			std::printf("  %s à %+.1f m/s : pied qui porte à %.1f cm du sol au plus, glisse de %.1f cm\n", B.Id, B.Speed * Part, High, Path / FMath::Max(Steps, 1));
			BS_TRUE("un pied qui porte ne flotte pas", High < LegCm * 0.05);
			BS_TRUE("ni ne glisse", Path / FMath::Max(Steps, 1) < 4.0);
		}
	}
	BS_PASS;
}

/** Le corps réel du Fantassin, joué comme en partie : un pied posé reste posé. Avant la correction : 24,8, 53,7, 22,5, 77,4 et 83,9 cm. */
BS_TEST(FBSBodyNoSlideTest, "BestSlayer.Body.PiedsSansGlisser")
{
	struct FSlidePart
	{
		const char* Clip;
		bool bLoop;
		double Blend, Seconds;
		FVector Vel;
		double Yaw;
	};
	struct FSlideCase
	{
		const char* Name;
		double MostCm;
		std::vector<FSlidePart> Parts;
	};
	const FVector Still(0, 0, 0), Ahead(0, 700, 0), Back(0, -700, 0), Aside(700, 0, 0);
	const FSlidePart Idle{"ual__Sword_Idle", true, 0.15, 0.6, Still, 0.0};
	const std::vector<FSlideCase> Cases = {
		{"arrêt", 14.0, {{"run", true, 0.1, 1.45, Ahead, 0.0}, {"kit__run_stop", false, 0.12, 0.29, Still, 0.0}, Idle}},
		{"demi-tour", 8.0, {{"run", true, 0.1, 1.2, Ahead, 0.0}, {"run", true, 0.1, 0.8, Back, 3.14159265f}}},
		{"pas de côté", 14.0, {Idle, {"run", true, 0.1, 1.2, Aside, 0.0}, {"kit__run_stop", false, 0.12, 0.29, Still, 0.0}, Idle}},
		{"combo sur place", 25.0, {Idle, {"kit__combo_1", false, 0.06, 0.24, Still, 0.0}, {"kit__combo_2", false, 0.06, 0.24, Still, 0.0}, {"kit__combo_3", false, 0.06, 0.67, Still, 0.0}, Idle}},
		{"course puis coup", 14.0, {{"run", true, 0.1, 1.0, Ahead, 0.0}, {"kit__combo_1", false, 0.06, 0.4, Still, 0.0}, Idle}}};
	for (const FSlideCase& Case : Cases)
	{
		FBodyRig Rig = BodyRig("fantassin", "fantassin", 1.0);
		FVector Vel = Still;
		FVector Last[2];
		bool bDown[2] = {false, false};
		double Slid[2] = {0.0, 0.0};
		double Worst = 0.0, Lowest = 100.0, Time = 0.0;
		for (const FSlidePart& Part : Case.Parts)
		{
			Rig.Play(Part.Clip, Part.bLoop, 1.0, Part.Blend);
			for (int K = 0; K < static_cast<int>(Part.Seconds * 60.0 + 0.5); ++K)
			{
				const FVector Gap = Part.Vel - Vel;
				Vel = Gap.Size() <= 100.0 ? Part.Vel : Vel + Gap * (100.0 / Gap.Size());
				Rig.Yaw += (Part.Yaw - Rig.Yaw) * (1.0 - std::exp(-14.0 / 60.0));
				Rig.Step(1.0 / 60.0, Vel);
				Time += 1.0 / 60.0;
				for (int Leg = 0; Leg < 2; ++Leg)
				{
					const FVector Tip = Rig.Tip(Leg);
					const bool bNow = Tip.Z < 3.0;
					Slid[Leg] = bNow && bDown[Leg] && Time > 0.6 ? Slid[Leg] + FVector2D(Tip.X - Last[Leg].X, Tip.Y - Last[Leg].Y).Size() : 0.0;
					Worst = FMath::Max(Worst, Slid[Leg]);
					Lowest = FMath::Min(Lowest, Tip.Z);
					bDown[Leg] = bNow;
					Last[Leg] = Tip;
				}
			}
		}
		if (Worst > Case.MostCm || Lowest < -4.0) { std::printf("  %s : glisse de %.1f cm, au plus bas %.1f cm\n", Case.Name, Worst, Lowest); }
		BS_TRUE("un pied posé ne glisse pas", Worst <= Case.MostCm);
		BS_TRUE("aucun pied sous le sol", Lowest >= -4.0);
	}
	BS_PASS;
}

/** En course droite, le pied qui revient devant reste coulé : jamais un bond juste avant la pose. */
BS_TEST(FBSBodySwingTest, "BestSlayer.Body.PiedsSansBond")
{
	const struct { const char* File; const char* Id; const char* Clip; double Scale, Speed, Most; } Bodies[] = {
		{"fantassin", "fantassin", "run", 1.0, 7.0, 1.3}, {"fantassin", "fantassin", "run", 1.0, 4.0, 1.4},
		{"enm_faucheur_tripo_rig", "faucheur", "move", 1.0, 4.0, 1.7}, {"enm_tank_tripo_rig", "tank", "move", 1.0, 2.8, 1.7},
		{"bos_contremaitre_robot", "contremaitre", "move", 3.15, 2.8, 3.1}, {"bos_mere_crachat_tripo", "mere_crachat", "move", 1.75, 2.4, 2.2}};
	for (const auto& B : Bodies)
	{
		for (const double Fps : {30.0, 60.0, 144.0})
		{
			FBodyRig Rig = BodyRig(B.File, B.Id, B.Scale);
			Rig.Play(B.Clip, true);
			const FVector V(0.0, B.Speed * 100.0, 0.0);
			const double Ground = B.Speed * 100.0 / Fps;
			double Most = 0.0;
			double Ahead = 0.0, Far = 0.0, Near = 0.0;
			std::vector<FVector> Last(static_cast<size_t>(Rig.Body.GetLegs().Num()));
			for (int K = 0; K < static_cast<int>(4.0 * Fps); ++K)
			{
				Rig.Step(1.0 / Fps, V);
				for (size_t L = 0; L < Last.size(); ++L)
				{
					const FVector Tip = Rig.Tip(static_cast<int32>(L));
					// Déplacement par rapport au corps, en pas du sol
					if (K > static_cast<int>(2.0 * Fps)) { Most = FMath::Max(Most, FMath::Abs(Tip.Y - Last[L].Y - Ground) / Ground); }
					if (L == 0 && K > static_cast<int>(2.0 * Fps)) { Ahead += Tip.Y - Last[L].Y - Ground; Far = FMath::Max(Far, Ahead); Near = FMath::Min(Near, Ahead); }
					Last[L] = Tip;
				}
			}
			std::printf("  %s à %.1f m/s, %3.0f images/s : au plus %.2f fois la vitesse du sol, foulée de %.0f cm\n", B.Id, B.Speed, Fps, Most, Far - Near);
			// Avec les clips seuls : 1,0, 1,2, 2,2, 1,6, 4,7 (appuis longs, retour rapide) et 3,0
			BS_TRUE("le pied ne bondit pas", Most < B.Most);
		}
	}
	BS_PASS;
}

/** Virages, arrêts et zigzags, à toutes les phases de la foulée : ni pied traîné, ni pied qui claque au sol en une image. */
BS_TEST(FBSBodyTurnTest, "BestSlayer.Body.PiedsEnVirage")
{
	const struct { const char* File; const char* Id; const char* Clip; double Scale, Speed, Turn, Every, SlipCm, FallCm[3]; } Cases[] = {
		{"fantassin", "fantassin", "run", 1.0, 7.0, 3.14159265, 1.2, 14, {16.5, 9.5, 5.5}}, {"fantassin", "fantassin", "run", 1.0, 7.0, 1.5708, 0.5, 8, {16.5, 8.5, 4.0}},
		{"enm_faucheur_tripo_rig", "faucheur", "move", 1.0, 4.0, 3.14159265, 1.5, 19, {16.5, 9.5, 5.5}}, {"enm_tank_tripo_rig", "tank", "move", 1.0, 2.8, 3.14159265, 1.5, 7, {12.5, 9.0, 6.0}},
		{"bos_contremaitre_robot", "contremaitre", "move", 3.15, 2.8, 3.14159265, 2.0, 22, {38.0, 23.0, 12.5}}};
	for (const auto& C : Cases)
	{
		for (const double Fps : {30.0, 60.0, 144.0})
		{
			double Slip = 0.0, Fall = 0.0, Mean = 0.0;
			for (int Try = 0; Try < 8; ++Try)
			{
				FBodyRig Rig = BodyRig(C.File, C.Id, C.Scale);
				Rig.Play(C.Clip, true);
				FVector Vel(0.0, C.Speed * 100.0, 0.0), Last[2];
				double Slid[2] = {0.0, 0.0}, Goal = 0.0, Worst = 0.0;
				bool bDown[2] = {false, false};
				const double First = 1.0 + 0.09 * Try;
				double Next = First;
				for (double Time = 0.0; Time < First + C.Every * 3.0; Time += 1.0 / Fps)
				{
					if (Time >= Next) { Goal = Goal > 0.1 ? 0.0 : C.Turn; Next += C.Every; }
					const FVector Want(-std::sin(Goal) * C.Speed * 100.0, std::cos(Goal) * C.Speed * 100.0, 0.0);
					const FVector Gap = Want - Vel;
					const double Step = 6000.0 / Fps;
					Vel = Gap.Size() <= Step ? Want : Vel + Gap * (Step / Gap.Size());
					Rig.Yaw += (Goal - Rig.Yaw) * (1.0 - std::exp(-14.0 / Fps));
					Rig.Step(1.0 / Fps, Vel);
					for (int L = 0; L < 2; ++L)
					{
						const FVector Tip = Rig.Tip(L);
						const bool bNow = Tip.Z < 3.0 * C.Scale;
						if (Time > 0.7)
						{
							Fall = FMath::Max(Fall, Last[L].Z - Tip.Z);
							Slid[L] = bNow && bDown[L] ? Slid[L] + FVector2D(Tip.X - Last[L].X, Tip.Y - Last[L].Y).Size() : 0.0;
							Worst = FMath::Max(Worst, Slid[L]);
						}
						bDown[L] = bNow;
						Last[L] = Tip;
					}
				}
				Slip = FMath::Max(Slip, Worst);
				Mean += Worst / 8.0;
			}
			std::printf("  VIRAGE %s %.0f° à %3.0f images/s : glisse %.0f cm au pire, %.0f en moyenne ; chute de %.1f cm en une image\n", C.Id, C.Turn * 57.3, Fps, Slip, Mean, Fall);
			// Avant ce travail : 101, 38, 100, 86 et 355 cm au pire
			BS_TRUE("virage : aucun pied traîné", Slip <= C.SlipCm);
			BS_TRUE("virage : aucun pied qui claque au sol", Fall <= C.FallCm[Fps < 45.0 ? 0 : Fps < 100.0 ? 1 : 2]);
		}
	}
	BS_PASS;
}

/** Course droite des héros : le pied qui porte touche la dalle, à l'heure (le son de pas part de sa hauteur). */
BS_TEST(FBSBodyHeroStanceTest, "BestSlayer.Body.HerosAuSol")
{
	const struct { const char* File; const char* Id; const char* Clip; double Speed; } Runs[] = {
		{"fantassin", "fantassin", "run", 7.0}, {"fantassin", "fantassin", "run", 4.0}, {"enm_faucheur_tripo_rig", "faucheur", "move", 4.0}};
	for (const auto& R : Runs)
	{
		for (const double Fps : {30.0, 60.0, 144.0})
		{
			FBodyRig Rig = BodyRig(R.File, R.Id, 1.0);
			Rig.Play(R.Clip, true);
			double At = 0.0, Late = 0.0;
			int Stance = 0, High = 0, Steps = 0, Sounds = 0;
			bool bHeld[2] = {false, false}, bNear[2] = {true, true};
			double Since[2] = {-1.0, -1.0};
			for (int K = 0; K < static_cast<int>(5.0 * Fps); ++K)
			{
				Rig.Step(1.0 / Fps, FVector(0.0, R.Speed * 100.0, 0.0));
				for (int L = 0; L < 2; ++L)
				{
					const bool bNow = Rig.Body.IsStance(L);
					const double Z = Rig.Tip(L).Z;
					if (Since[L] >= 0.0) { Since[L] += 1.0 / Fps; }
					if (K > static_cast<int>(1.5 * Fps))
					{
						Stance += bNow ? 1 : 0;
						High += bNow && Z > 2.0 ? 1 : 0;
						if (bNow && !bHeld[L]) { ++Steps; At = FMath::Max(At, Z); Since[L] = 0.0; }
						if (Z < 2.0 && !bNear[L]) { ++Sounds; if (Since[L] > 0.0) { Late = FMath::Max(Late, Since[L]); } }
					}
					if (Z < 2.0) { Since[L] = -1.0; }
					bHeld[L] = bNow;
					bNear[L] = Z < 2.0;
				}
			}
			std::printf("  SOL %s à %.0f m/s, %3.0f images/s : %.1f cm à la pose, %.0f %% de l'appui au-dessus de 2 cm, posé %.0f ms après, %d contacts pour %d appuis\n", R.Id, R.Speed, Fps, At, 100.0 * High / FMath::Max(Stance, 1), Late * 1000.0, Sounds, Steps);
			// Relever chaque foulée pour qu'elle ne rase pas la dalle posait le pied 6,7 cm trop haut, et 60 % de l'appui en l'air
			BS_TRUE("le pied touche la dalle quand il porte", At < 0.5 && High * 100 < 20 * Stance);
			BS_TRUE("le son de pas tombe à l'heure", Late < 0.03);
			BS_TRUE("un seul contact par appui", Sounds <= Steps);
		}
	}
	BS_PASS;
}

BS_TEST(FBSBodyRebindTest, "BestSlayer.Body.LiaisonRefaite")
{
	// Boss qui change de niveau de détail, dépouille dont on cache des os : relié en pleine marche, avec les mêmes os puis moins
	for (const bool bBoss : {false, true})
	{
		FBodyRig Rig = bBoss ? BodyRig("bos_mere_crachat_tripo", "mere_crachat", 1.75) : BodyRig("enm_faucheur_tripo_rig", "faucheur", 1.0);
		FBodyRig Same = Rig;
		const FVector V(0.0, 240.0, 0.0);
		for (FBodyRig* R : {&Rig, &Same}) { R->Play("move", true); for (int K = 0; K < 60; ++K) { R->Step(1.0 / 60.0, V); } }
		FBSPoseFrame Frame;
		Frame.UnitsPerM = 100.0 / Rig.Scale;
		const int32 Legs = Rig.Body.GetLegs().Num();
		BS_TRUE("relié une deuxième fois", Rig.Body.Bind(Rig.Model.Skeleton, Frame, Rig.Config));
		BS_EQ("autant de pieds que de jambes", Rig.Body.GetFeet().Num(), Legs);
		double Jump = 0.0;
		for (int K = 0; K < 30; ++K)
		{
			Rig.Step(1.0 / 60.0, V);
			Same.Step(1.0 / 60.0, V);
			for (int32 L = 0; L < Legs; ++L) { Jump = FMath::Max(Jump, (Rig.Tip(L) - Same.Tip(L)).Size()); }
		}
		std::printf("  %s relié en marchant : pied à %.1f cm au plus de celui qui ne l'a pas été\n", bBoss ? "mère-crachat" : "faucheur", Jump);
		BS_TRUE("sans à-coup", Jump < 6.0);

		// Doigts, faux, carapace retirés : tout os sans enfant ni emploi
		FBSPoseSkeleton Few;
		std::vector<int32> Moved(static_cast<size_t>(Rig.Model.Skeleton.Num()), -1);
		std::vector<int32> Kept;
		for (int32 I = 0; I < Rig.Model.Skeleton.Num(); ++I)
		{
			const FString& Name = Rig.Model.Skeleton.Names[I];
			if (Name.Contains(TEXT("Hand")) || Name.Contains(TEXT("faux")) || Name.Contains(TEXT("stack")) || Name.Contains(TEXT("canon"))) { continue; }
			Moved[static_cast<size_t>(I)] = Few.Names.Num();
			Kept.push_back(I);
			Few.Names.Add(Name);
			const int32 Parent = Rig.Model.Skeleton.Parents[I];
			Few.Parents.Add(Parent < 0 ? -1 : Moved[static_cast<size_t>(Parent)]);
			Few.Rest.Add(Rig.Model.Skeleton.Rest[I]);
		}
		BS_TRUE("il manque des os", Few.Num() < Rig.Model.Skeleton.Num());
		BS_TRUE("relié avec moins d'os", Rig.Body.Bind(Few, Frame, Rig.Config));
		TArray<FBSPoseBone> Pose = Few.Rest;
		for (int K = 0; K < 30; ++K)
		{
			Rig.Model.Clips["move"].At(K / 60.0, true, Rig.Pose);
			for (size_t I = 0; I < Kept.size(); ++I) { Pose[static_cast<int32>(I)] = Rig.Pose[Kept[I]]; }
			Rig.Body.Blend(Rig.In, nullptr, Pose);
			Rig.Body.Plant(Rig.In, Pose);
		}
		BS_EQ("toujours autant de pieds", Rig.Body.GetFeet().Num(), Legs);

		// Une jambe cachée : refusé, rien n'est touché ; puis le squelette entier revient
		FBSPoseSkeleton Torn = Few;
		Torn.Names[Rig.Body.GetLegs()[0].Shin] = TEXT("cache");
		BS_FALSE("jambe cachée : ancien lecteur", Rig.Body.Bind(Torn, Frame, Rig.Config));
		const FVector Was = Pose[2].Pos;
		Rig.Body.Blend(Rig.In, &Rig.Gait, Pose);
		Rig.Body.Plant(Rig.In, Pose);
		BS_NEAR("pose intacte", (Pose[2].Pos - Was).Size(), 0.0, 1e-9);
		BS_TRUE("squelette revenu", Rig.Body.Bind(Rig.Model.Skeleton, Frame, Rig.Config));
		for (int K = 0; K < 10; ++K) { Rig.Step(1.0 / 60.0, V); }
		BS_EQ("et ses pieds", Rig.Body.GetFeet().Num(), Legs);
	}
	BS_PASS;
}

BS_TEST(FBSBodyStanceTest, "BestSlayer.Body.AppuiFixe")
{
	// En plein appui, le pied reste où il s'est posé, même en virage
	FBodyRig Rig = BodyRig("enm_faucheur_tripo_rig", "faucheur", 1.0);
	Rig.Play("move", true);
	double Worst = 0.0;
	TArray<FVector> Last;
	TArray<uint8> Held;
	Last.AddDefaulted(); Last.AddDefaulted();
	Held.Add(0); Held.Add(0);
	for (int K = 0; K < 240; ++K)
	{
		Rig.Yaw += K > 60 ? 0.012 : 0.0;
		Rig.Step(1.0 / 60.0, FBSPoseQuat::AroundAxis(FVector(0.0, 0.0, 1.0), Rig.Yaw).Rotate(FVector(0.0, 380.0, 0.0)));
		for (int32 L = 0; L < 2; ++L)
		{
			const bool bHeld = Rig.Body.IsStance(L);
			const FVector Now = Rig.Tip(L);
			// Tant qu'il porte ; en fin d'appui la pointe se déroule et quitte le sol
			if (K > 60 && bHeld && Held[L] == 2 && Now.Z < 1.0) { Worst = FMath::Max(Worst, FVector2D(Now.X - Last[L].X, Now.Y - Last[L].Y).Size()); }
			Held[L] = bHeld ? static_cast<uint8>(FMath::Min(Held[L] + 1, 2)) : 0;
			Last[L] = Now;
		}
	}
	std::printf("  virage à 41°/s : %.2f cm au plus par image tant que le pied porte\n", Worst);
	BS_TRUE("pied fixe en virage", Worst < 0.7);
	BS_PASS;
}

BS_TEST(FBSBodyBrecheTest, "BestSlayer.Body.BrecheCourseLourde")
{
	const char* Gait = BS_BODY_DIR "course.flat";
	FBodyRig Base = BodyRig("breche_jeu", "breche", 1.075, true, Gait);
	Base.Model.Clips["Walk_Loop"].Frames.Add(Base.Model.Skeleton.Rest); // le GLB du dépôt n'a pas de clips : seule l'allure compte
	FBodyRig Fast = Base;
	const FWalk Slow = BodyWalk(Base, "Walk_Loop", 1.0, 5.9, 60.0);
	const FWalk Quick = BodyWalk(Fast, "Walk_Loop", 1.0, 5.9 * 1.4, 60.0);
	const FBSBodyStride& A = Base.Body.GetStride();
	const FBSBodyStride& B = Fast.Body.GetStride();
	// Avant : une marche accélérée à 165 %, le clip ne savait pas aller plus vite
	std::printf("  5,9 m/s : cycle %.2f s, glissement %.1f cm ; +40 %% : cycle %.2f s, glissement %.1f cm\n", A.CycleS, Slow.Slip, B.CycleS, Quick.Slip);
	BS_TRUE("cadence lourde : moins de 3,5 appuis par seconde", 2.0 / A.CycleS < 3.5);
	BS_TRUE("le bonus accélère la cadence", B.CycleS < A.CycleS);
	BS_TRUE("mais de moins de 40 % : le reste vient de la foulée et du vol", A.CycleS / B.CycleS < 1.4);
	BS_NEAR("à l'appui, le pied recule à la vitesse vraie", A.StrideM / (A.Duty * A.CycleS), 5.9, 0.1);
	BS_NEAR("avec le bonus aussi", B.StrideM / (B.Duty * B.CycleS), 5.9 * 1.4, 0.15);
	BS_TRUE("pas de glisse", Slow.Slip < 10.0 && Quick.Slip < 12.0);
	// Les remparts flottent de part et d'autre, face intérieure à 45 cm de l'axe : ni coude ni main dedans, ni dans les cuisses
	double Wide = 0.0, Tight = 1e9;
	for (int K = 0; K < 60; ++K)
	{
		Base.Step(1.0 / 60.0, FVector(0.0, 590.0, 0.0));
		for (const char* Bone : {"mixamorig_LeftForeArm", "mixamorig_RightForeArm", "mixamorig_LeftHand", "mixamorig_RightHand"}) { Wide = FMath::Max(Wide, std::fabs(Base.Bone(Bone).X)); }
		for (const char* Side : {"Left", "Right"})
		{
			const std::string Bone = std::string("mixamorig_") + Side;
			Tight = FMath::Min(Tight, (Base.Bone((Bone + "Hand").c_str()) - Base.Bone((Bone + "UpLeg").c_str())).Size());
		}
	}
	std::printf("  bras : coudes et mains à %.1f cm de l'axe au plus (rempart à 45), main à %.1f cm de la hanche au moins\n", Wide, Tight);
	// Les remparts avancent avec le buste : même avance que lui au milieu de leur hauteur
	double Lead = 0.0;
	for (int K = 0; K < 60; ++K) { Base.Step(1.0 / 60.0, FVector(0.0, 590.0, 0.0)); Lead += (Base.Bone("mixamorig_Spine2").Y - Base.Pos.Y) / 60.0; }
	Lead -= Base.Model.Skeleton.Global(Base.Model.Skeleton.Rest, Base.Model.Skeleton.Find(TEXT("mixamorig_Spine2"))).Pos.Y * Base.Scale;
	std::printf("  buste avancé de %.1f cm en course, remparts de %.1f cm, penchés de %.0f°\n", Lead, Base.Config.CarryForwardM * 100.0, Base.Config.CarryPitchDeg);
	BS_TRUE("les remparts suivent le buste", std::fabs(Lead - Base.Config.CarryForwardM * 100.0) < 8.0);
	BS_TRUE("les bras passent entre les remparts", Wide < 39.0);
	BS_TRUE("et au-dessus des cuisses", Tight > 18.0);
	BS_PASS;
}

BS_TEST(FBSBodyBackwardTest, "BestSlayer.Body.Recul")
{
	// Un corps qui recule lève le pied vers l'arrière ; l'ancien lecteur le lançait vers l'avant
	for (const bool bBody : {false, true})
	{
		FBodyRig Rig = BodyRig("bos_contremaitre_robot", "contremaitre", 3.15, bBody);
		Rig.Play("move", true);
		double Along = 0.0;
		for (int K = 0; K < 180; ++K)
		{
			const FVector A = Rig.Pose.Num() > 0 ? Rig.Tip(0) - Rig.Pos : FVector::ZeroVector;
			Rig.Step(1.0 / 60.0, FVector(0.0, -260.0, 0.0));
			const FVector B = Rig.Tip(0) - Rig.Pos;
			// Sens du pied quand il est haut : l'aire de sa boucle dans le plan de marche, signée
			if (K > 60) { Along += (B.Y - A.Y) * (A.Z + B.Z) * 0.5; }
		}
		std::printf("  recul, corps vivant %d : boucle du pied %.0f cm² (+ = lancé vers l'avant)\n", bBody ? 1 : 0, Along);
		BS_TRUE("sens du pas", bBody ? Along < -500.0 : Along > 500.0);
	}
	BS_TRUE("aller-retour au bord du côté : pas de clignotement", BSBodyMath::Backward(false, 95.0 / BodyDeg) == false && BSBodyMath::Backward(true, 85.0 / BodyDeg) == true);
	BS_PASS;
}

BS_TEST(FBSBodyLayerTest, "BestSlayer.Body.CoucheDuCoup")
{
	// En marchant : jambes à l'allure, buste au geste. Planté : le corps entier au geste.
	FBodyRig Walk = BodyRig("enm_faucheur_tripo_rig", "faucheur", 1.0);
	FBodyRig Stand = Walk;
	FBodyRig Clip = BodyRig("enm_faucheur_tripo_rig", "faucheur", 1.0, false);
	for (FBodyRig* Rig : {&Walk, &Stand, &Clip}) { Rig->Play("move", true); }
	for (int K = 0; K < 60; ++K) { Walk.Step(1.0 / 60.0, FVector(0.0, 300.0, 0.0)); Stand.Step(1.0 / 60.0, FVector::ZeroVector); Clip.Step(1.0 / 60.0, FVector::ZeroVector); }
	for (FBodyRig* Rig : {&Walk, &Stand, &Clip}) { Rig->Play("attack_windup", false); }
	double WalkLegs = 0.0, Chest = 0.0, StandLegs = 0.0;
	for (int K = 0; K < 30; ++K)
	{
		Walk.Step(1.0 / 60.0, FVector(0.0, 300.0, 0.0));
		Stand.Step(1.0 / 60.0, FVector::ZeroVector);
		Clip.Step(1.0 / 60.0, FVector::ZeroVector);
		if (K < 20) { continue; } // fondus finis
		Chest = FMath::Max(Chest, FBSPoseQuat::Angle(BodyRot(Walk, "Spine2"), BodyRot(Clip, "Spine2")) * BodyDeg);
		WalkLegs = FMath::Max(WalkLegs, FBSPoseQuat::Angle(BodyRot(Walk, "LeftUpLeg"), BodyRot(Clip, "LeftUpLeg")) * BodyDeg);
		StandLegs = FMath::Max(StandLegs, FBSPoseQuat::Angle(BodyRot(Stand, "LeftUpLeg"), BodyRot(Clip, "LeftUpLeg")) * BodyDeg);
	}
	std::printf("  écart au clip : buste %.1f° et cuisse %.1f° en marchant, cuisse %.1f° planté\n", Chest, WalkLegs, StandLegs);
	BS_TRUE("le buste garde le geste", Chest < 8.0);
	BS_TRUE("les jambes marchent", WalkLegs > 15.0);
	BS_TRUE("planté, les jambes sont au clip", StandLegs < 14.0);
	BS_PASS;
}

BS_TEST(FBSBodyFallbackTest, "BestSlayer.Body.Repli")
{
	FBSBodyConfig C;
	BS_FALSE("personnage sans profil : ancien lecteur", FBSBodyConfig::Load(BodyJson(), TEXT("body_motion"), TEXT("inconnu"), C));
	BS_FALSE("section absente : ancien lecteur", FBSBodyConfig::Load(FBSFlatJson(), TEXT("body_motion"), TEXT("faucheur"), C));
	BS_TRUE("faucheur", FBSBodyConfig::Load(BodyJson(), TEXT("body_motion"), TEXT("faucheur"), C));
	BS_TRUE("état ajouté depuis : geste du buste", C.Classify(TEXT("windup_nouvelle_attaque")) == EBSBodyClip::Layered);
	BS_TRUE("course", C.Classify(TEXT("Sprint_Loop")) == EBSBodyClip::Loco);
	BS_TRUE("mort : corps entier", C.Classify(TEXT("death")) == EBSBodyClip::Full);
	BS_TRUE("coup de ruée : corps entier", C.Classify(TEXT("kit__dash_attack")) == EBSBodyClip::Full);

	FBodyRig Rig = BodyRig("enm_faucheur_tripo_rig", "faucheur", 1.0);
	FBSBodyConfig Broken = C;
	Broken.Legs[0].Shin = TEXT("os_absent");
	FBSBodyPose Body;
	FBSPoseFrame Frame;
	Frame.UnitsPerM = 100.0;
	BS_FALSE("os absent : ancien lecteur", Body.Bind(Rig.Model.Skeleton, Frame, Broken));

	// Dépouille couchée : les pieds suivent le corps au lieu de rester au sol
	Rig.Play("idle", true);
	for (int K = 0; K < 30; ++K) { Rig.Step(1.0 / 60.0, FVector::ZeroVector); }
	Rig.Play("death", false);
	for (int K = 0; K < 40; ++K) { Rig.Step(1.0 / 60.0, FVector::ZeroVector); }
	FBodyRig Clip = BodyRig("enm_faucheur_tripo_rig", "faucheur", 1.0, false);
	Clip.Play("death", false);
	for (int K = 0; K < 40; ++K) { Clip.Step(1.0 / 60.0, FVector::ZeroVector); }
	BS_NEAR("mort : le pied est celui du clip", (Rig.Tip(0) - Clip.Tip(0)).Size(), 0.0, 1.0);
	BS_PASS;
}

BS_TEST(FBSBodyInertiaTest, "BestSlayer.Body.Inertie")
{
	// Changement de clip : la première image reste à côté de la précédente, puis le geste arrive au clip
	FBodyRig Rig = BodyRig("enm_faucheur_tripo_rig", "faucheur", 1.0);
	Rig.Play("idle", true);
	for (int K = 0; K < 60; ++K) { Rig.Step(1.0 / 60.0, FVector::ZeroVector); }
	const FBSPoseQuat Before = BodyRot(Rig, "RightHand");
	FBodyRig Cut = BodyRig("enm_faucheur_tripo_rig", "faucheur", 1.0, false);
	Cut.Play("attack", false, 1.0, 0.0);
	Cut.Step(1.0 / 60.0, FVector::ZeroVector);
	Rig.Play("attack", false, 1.0, 0.06);
	Rig.Step(1.0 / 60.0, FVector::ZeroVector);
	const double Jump = FBSPoseQuat::Angle(Before, BodyRot(Cut, "RightHand")) * BodyDeg;
	const double First = FBSPoseQuat::Angle(Before, BodyRot(Rig, "RightHand")) * BodyDeg;
	for (int K = 0; K < 12; ++K) { Rig.Step(1.0 / 60.0, FVector::ZeroVector); Cut.Step(1.0 / 60.0, FVector::ZeroVector); }
	const double Late = FBSPoseQuat::Angle(BodyRot(Cut, "RightHand"), BodyRot(Rig, "RightHand")) * BodyDeg;
	std::printf("  main : %.0f° de saut sans fondu, %.1f° à la première image, %.1f° du clip 0,2 s après\n", Jump, First, Late);
	BS_TRUE("pas de saut", First < FMath::Max(Jump * 0.3, 6.0));
	BS_TRUE("le geste est rendu", Late < 6.0);
	BS_PASS;
}

BS_TEST(FBSBodyGroundTest, "BestSlayer.Body.Socle")
{
	FBodyRig Rig = BodyRig("enm_faucheur_tripo_rig", "faucheur", 1.0);
	Rig.Play("idle", true);
	for (int K = 0; K < 90; ++K) { Rig.Step(1.0 / 60.0, FVector::ZeroVector); }
	const FVector A = Rig.Tip(0), B = Rig.Tip(1);
	const double Hips = Rig.Bone("Hips").Z;
	Rig.In.Ground.AddDefaulted();
	Rig.In.Ground.AddDefaulted();
	Rig.In.Ground[0].bValid = Rig.In.Ground[1].bValid = true;
	Rig.In.Ground[0].HeightCm = -18.0; // un pied au bord d'un socle
	for (int K = 0; K < 90; ++K) { Rig.Step(1.0 / 60.0, FVector::ZeroVector); }
	std::printf("  pied dans le vide : descend de %.1f cm (18 voulus), bassin de %.1f cm, autre pied %.1f cm\n", A.Z - Rig.Tip(0).Z, Hips - Rig.Bone("Hips").Z, (Rig.Tip(1) - B).Size());
	BS_NEAR("le pied va chercher le sol", A.Z - Rig.Tip(0).Z, 18.0, 2.0);
	BS_TRUE("le bassin compense", Hips - Rig.Bone("Hips").Z > 3.0);
	BS_NEAR("l'autre pied ne bouge pas", (Rig.Tip(1) - B).Size(), 0.0, 1.5);
	BS_PASS;
}

BS_TEST(FBSBodyHitTest, "BestSlayer.Body.ChocOriente")
{
	const auto Knock = [](const FVector& Push, double Power, double& OutEnd)
	{
		FBodyRig Rig = BodyRig("enm_faucheur_tripo_rig", "faucheur", 1.0);
		FBodyRig Calm = Rig;
		for (FBodyRig* R : {&Rig, &Calm}) { R->Play("idle", true); for (int K = 0; K < 60; ++K) { R->Step(1.0 / 60.0, FVector::ZeroVector); } }
		Rig.In.HitPush = Push;
		Rig.In.HitPower = Power;
		++Rig.In.HitSerial;
		FVector Best = FVector::ZeroVector;
		for (int K = 0; K < 48; ++K)
		{
			Rig.Step(1.0 / 60.0, FVector::ZeroVector);
			Calm.Step(1.0 / 60.0, FVector::ZeroVector);
			const FVector D = Rig.Bone("Neck") - Calm.Bone("Neck");
			if (D.Size() > Best.Size()) { Best = D; }
			OutEnd = D.Size();
		}
		return Best;
	};
	double End = 0.0;
	const FVector Front = Knock(FVector(0.0, -1.0, 0.0), 1.0, End);
	const FVector Final = Knock(FVector(0.0, -1.0, 0.0), 2.4, End);
	const FVector Side = Knock(FVector(1.0, 0.0, 0.0), 1.0, End);
	std::printf("  cou : coup de face %.1f cm en arrière, coup final %.1f cm, coup de côté %.1f cm de côté ; reste %.1f cm\n", -Front.Y, -Final.Y, Side.X, End);
	BS_TRUE("de face : en arrière", Front.Y < -4.0 && std::fabs(Front.X) < std::fabs(Front.Y) * 0.6);
	BS_TRUE("de côté : de côté", Side.X > 4.0 && std::fabs(Side.Y) < Side.X * 0.6);
	BS_TRUE("coup final plus fort", Final.Size() > Front.Size() * 1.6);
	BS_TRUE("le corps revient", End < 1.5);
	BS_PASS;
}

BS_TEST(FBSBodyGlowTest, "BestSlayer.Body.MembreQuiFrappe")
{
	FBSStrikeGlow Glow;
	BS_TRUE("faucheur", FBSStrikeGlow::Load(BodyJson(), TEXT("strike_glow"), TEXT("faucheur"), Glow));
	BS_TRUE("attaque ajoutée depuis : le membre par défaut", Glow.Find(TEXT("deuxieme_attaque")) != nullptr);
	FBSStrikeGlow Boss;
	BS_TRUE("contremaître", FBSStrikeGlow::Load(BodyJson(), TEXT("strike_glow"), TEXT("contremaitre"), Boss));
	BS_TRUE("le crochet et la charge n'allument pas le même membre", (*Boss.Find(TEXT("hook")))[0].To != (*Boss.Find(TEXT("ram")))[0].To);
	FBSStrikeGlow None;
	BS_FALSE("personnage sans membre : tout le contour", FBSStrikeGlow::Load(BodyJson(), TEXT("strike_glow"), TEXT("inconnu"), None));

	FBodyRig Rig = BodyRig("enm_faucheur_tripo_rig", "faucheur", 1.0);
	Rig.Play("attack_windup", false);
	for (int K = 0; K < 30; ++K) { Rig.Step(1.0 / 60.0, FVector::ZeroVector); }
	const FBSStrikeLimb& Limb = (*Glow.Find(TEXT("")))[0];
	const auto Joint = [&Rig](const FString& Name) { return Rig.Model.Skeleton.Global(Rig.Pose, Rig.Model.Skeleton.Find(Name)); };
	const FBSPoseBone Root = Joint(Limb.From), Tip = Joint(Limb.To);
	const FVector A = Root.Pos + Root.Rot.Rotate(Limb.A), B = Tip.Pos + Tip.Rot.Rotate(Limb.B);
	const FVector Chest = Joint(TEXT("Hips")).Pos;
	const auto At = [&](const FVector& P, double Rim, double Amount) { return BSStrikeGlowMath::Light(P, A, B, Limb.RadiusCm, Rim, Amount, Amount); };
	std::printf("  fin d'annonce, contour du bassin : %.2f avant, %.2f après ; pointe de la faux : %.2f\n", BSStrikeGlowMath::OldLight(0.6, 1.0), At(Chest, 0.6, 1.0), At(B, 0.6, 1.0));
	BS_TRUE("le corps redevient lisible", At(Chest, 0.6, 1.0) < BSStrikeGlowMath::OldLight(0.6, 1.0) * 0.15);
	BS_TRUE("l'arme brille au moins autant qu'avant", At(B, 0.6, 1.0) >= BSStrikeGlowMath::OldLight(0.6, 1.0));
	BS_TRUE("la lumière monte : la base d'abord", At(A, 0.6, 0.4) > At(B, 0.6, 0.4) * 1.8);
	BS_TRUE("un pan de biais (60°) garde sa matière", At(B, std::pow(0.5, 3.2), 1.0) < BSStrikeGlowMath::OldLight(std::pow(0.5, 3.2), 1.0) * 0.25);
	BS_TRUE("de face, pas d'aplat", At(B, 0.0, 1.0) < 0.06);
	BS_PASS;
}

BS_TEST(FBSBodyBossGlowTest, "BestSlayer.Body.AnnonceDesBoss")
{
	// Courbe des boss (BSBossBase, même calcul chez l'invité) : surbrillance pleine dès le quart, montée sur l'avancée vraie
	const FVector A = FVector::ZeroVector, B(0.0, 0.0, 200.0);
	const auto Boss = [&](const FVector& P, double T) { return BSStrikeGlowMath::Light(P, A, B, 30.0, 0.6, FMath::Min(T * 4.0, 1.0), T); };
	const auto Old = [&](const FVector& P, double T) { return BSStrikeGlowMath::Light(P, A, B, 30.0, 0.6, FMath::Min(T * 4.0, 1.0), FMath::Min(T * 4.0, 1.0)); };
	std::printf("  pointe, en part de son plein éclat : 25 %% de la préparation %.2f (avant : %.2f), 60 %% %.2f, 85 %% %.2f, fin %.2f\n",
		Boss(B, 0.25) / Boss(B, 1.0), Old(B, 0.25) / Old(B, 1.0), Boss(B, 0.6) / Boss(B, 1.0), Boss(B, 0.85) / Boss(B, 1.0), 1.0);
	BS_TRUE("au quart, la base brille déjà", Boss(A, 0.25) > Boss(A, 1.0) * 0.9);
	BS_TRUE("mais pas la pointe", Boss(B, 0.25) < Boss(B, 1.0) * 0.4 && Boss(B, 0.6) < Boss(B, 1.0) * 0.4);
	BS_TRUE("elle s'allume quand le coup part", Boss(B, 0.95) > Boss(B, 1.0) * 0.8);

	// Chaque attaque de bosses.json nomme son membre : aucune ne tombe sur « default » sans qu'on l'ait choisi
	const FBSFlatJson Attacks = BodyFlat(BS_BODY_DIR "bosses.flat");
	int Count = 0;
	for (const char* Id : {"contremaitre", "mere_crachat", "grand_recycleur", "astrarique"})
	{
		FBSStrikeGlow Glow;
		BS_TRUE(Id, FBSStrikeGlow::Load(BodyJson(), TEXT("strike_glow"), FString(Id), Glow));
		const FString Start = FString(Id) + TEXT(".attacks.");
		for (const FBSFlatJson::FEntry& Entry : Attacks.Entries)
		{
			if (!Entry.Key.StartsWith(Start) || !Entry.Key.EndsWith(TEXT(".windup"))) { continue; }
			const FString Attack = Entry.Key.Mid(Start.Len(), Entry.Key.Len() - Start.Len() - 7);
			bool bNamed = false;
			for (const FBSStrikeGlow::FMove& Move : Glow.Moves) { bNamed = bNamed || Move.Attack == Attack; }
			BS_TRUE(*Attack, bNamed);
			++Count;
		}
	}
	BS_EQ("attaques vérifiées", Count, 20);
	// Les ripostes et les coups qui reviennent (réglages d'Unreal), et tous les os cités existent
	const FBSFlatJson Ripostes = BodyFlat(BS_BODY_DIR "ripostes.flat");
	const struct { const char* Id; const char* File; } Bosses[] = {{"contremaitre", "bos_contremaitre_robot"}, {"mere_crachat", "bos_mere_crachat_tripo"},
		{"grand_recycleur", "bos_grand_recycleur_tripo"}, {"astrarique", "bos_astrarique_tripo"}};
	Count = 0;
	for (const auto& Who : Bosses)
	{
		FBSStrikeGlow Glow;
		FBSStrikeGlow::Load(BodyJson(), TEXT("strike_glow"), FString(Who.Id), Glow);
		const FString Start = FString(Who.Id) + TEXT(".attacks.");
		for (const FBSFlatJson::FEntry& Entry : Ripostes.Entries)
		{
			if (!Entry.Key.StartsWith(Start) || !Entry.Key.EndsWith(TEXT(".riposte"))) { continue; }
			const FString Attack = Entry.Key.Mid(Start.Len(), Entry.Key.Len() - Start.Len() - 8);
			bool bNamed = false;
			for (const FBSStrikeGlow::FMove& Move : Glow.Moves) { bNamed = bNamed || Move.Attack == Attack; }
			BS_TRUE(*Attack, bNamed);
			++Count;
		}
		const FBodyRig Rig = BodyRig(Who.File, Who.Id, 1.0);
		for (const FBSStrikeGlow::FMove& Move : Glow.Moves)
		{
			for (const FBSStrikeLimb& Limb : Move.Limbs)
			{
				BS_TRUE(*Limb.From, Rig.Model.Skeleton.Find(Limb.From) >= 0);
				BS_TRUE(*Limb.To, Rig.Model.Skeleton.Find(Limb.To) >= 0);
			}
		}
	}
	BS_EQ("ripostes vérifiées", Count, 11);
	// Grappin puis pilon : l'attaque en cours change en pleine action, le membre allumé aussi
	FBSStrikeGlow Ctm;
	FBSStrikeGlow::Load(BodyJson(), TEXT("strike_glow"), TEXT("contremaitre"), Ctm);
	BS_TRUE("le grappin allume la chaîne", (*Ctm.Find(TEXT("hook")))[0].To == TEXT("crochet"));
	BS_TRUE("le pilon qui suit allume le pilon", (*Ctm.Find(TEXT("pilon")))[0].From == TEXT("RightHand"));
	BS_PASS;
}

BS_TEST(FBSBodyRiposteTest, "BestSlayer.Body.GestesDeRiposte")
{
	const FBSFlatJson Gestures = BodyFlat(BS_BODY_DIR "gestes.flat");
	const FBSFlatJson Ripostes = BodyFlat(BS_BODY_DIR "ripostes.flat");
	const struct { const char* File; const char* Id; double Scale; const char* Attack; const char* Chest; } Cases[] = {
		{"bos_contremaitre_robot", "contremaitre", 3.15, "purge", "Spine2"}, {"bos_contremaitre_robot", "contremaitre", 3.15, "exhaust", "Spine2"},
		{"bos_mere_crachat_tripo", "mere_crachat", 1.75, "pustules", "spine"}, {"bos_mere_crachat_tripo", "mere_crachat", 1.75, "glands", "spine"},
		{"bos_grand_recycleur_tripo", "grand_recycleur", 2.1, "scrap", "chest"}, {"bos_grand_recycleur_tripo", "grand_recycleur", 2.1, "rebuild", "chest"},
		{"bos_astrarique_tripo", "astrarique", 2.4, "perigee", "core"}, {"bos_astrarique_tripo", "astrarique", 2.4, "dark_side", "core"}};
	constexpr double Dt = 1.0 / 60.0;
	for (const auto& C : Cases)
	{
		const double Windup = Ripostes.NumberOr(FString((std::string(C.Id) + ".attacks." + C.Attack + ".windup").c_str()), 0.f);
		BS_TRUE("préparation réglée", Windup > 0.0);
		FBodyRiposte Clean;
		BS_TRUE(C.Attack, Clean.Start(std::string(BS_BODY_DIR) + C.File + ".txt", BodyJson(), Gestures, C.Id, C.Attack, C.Scale, Windup));
		// Sans souffle ni balancement : un corps essoufflé par l'attaque les reprend à un autre moment, le geste n'y est pour rien
		const auto Quiet = [&C](FBodyRig& Rig)
		{
			FBSPoseFrame Frame;
			Frame.UnitsPerM = 100.0 / C.Scale;
			Rig.Config.BreathDeg = Rig.Config.SwayM = 0.f;
			Rig.Body.Bind(Rig.Model.Skeleton, Frame, Rig.Config);
		};
		Quiet(Clean.Rig);
		// Le même coup reçu en plein geste, et à l'arrêt
		FBodyRiposte Struck = Clean;
		FBodyRig Calm = BodyRig(C.File, C.Id, C.Scale);
		Quiet(Calm);
		FBodyRig Idle = Calm;
		const double HitAt = Clean.RestS + Windup * 0.5;
		const auto Shove = [](FBodyRig& Rig) { Rig.In.HitPush = FVector(0.0, -1.0, 0.0); Rig.In.HitPower = 2.4; ++Rig.In.HitSerial; };
		std::vector<FVector> Home;
		double Slide = 0.0, Dip = 0.0, Low = 1e9, Lifted = 0.0, Shock = 0.0, Usual = 0.0;
		bool bHit = false;
		int32 FreeFeet = 0;
		for (double T = 0.0; T < Clean.End() + 1.5; T += Dt)
		{
			if (T >= HitAt && !bHit) { bHit = true; Shove(Struck.Rig); Shove(Calm); }
			Clean.Step(T, Dt);
			Struck.Step(T, Dt);
			Calm.Play("idle", true);
			Idle.Play("idle", true);
			if (T > Clean.End()) { Idle.Time = Clean.Rig.Time; }
			Calm.Step(Dt, FVector::ZeroVector);
			Idle.Step(Dt, FVector::ZeroVector);
			const FBodyRig& Rig = Clean.Rig;
			const FBSPoseSkeleton& Bones = Rig.Model.Skeleton;
			if (T >= HitAt && T < Clean.RestS + Windup)
			{
				Shock = FMath::Max(Shock, (Struck.Rig.Bone(C.Chest) - Rig.Bone(C.Chest)).Size());
				Usual = FMath::Max(Usual, (Calm.Bone(C.Chest) - Idle.Bone(C.Chest)).Size());
			}
			if (T < Clean.RestS - Dt) { continue; }
			if (Home.empty()) { for (int32 L = 0; L < Rig.Body.GetLegs().Num(); ++L) { Home.push_back(Rig.Tip(L)); } }
			for (int32 L = 0; L < Rig.Body.GetLegs().Num(); ++L)
			{
				const FVector Off = Rig.Tip(L) - Home[static_cast<size_t>(L)];
				Dip = FMath::Max(Dip, -Off.Z);
				if (Clean.Blow.FreeFeet.Contains(Rig.Config.Legs[L].Foot))
				{
					++FreeFeet;
					Lifted = FMath::Max(Lifted, Off.Z);
					if (T > Clean.End() + 1.2) { BS_TRUE("patte levée puis reposée à sa place", Off.Size() < 6.0); }
					continue;
				}
				Slide = FMath::Max(Slide, Off.Size());
			}
			if (std::string(C.Id) == "astrarique")
			{
				// Aiguille de la couronne et bas des quatre lunes, dans les axes de leur os
				const auto Reach = [&](const char* Name, const FVector& At) { Low = FMath::Min(Low, Rig.World().ToParent(Bones.Global(Rig.Pose, Bones.Find(FString(Name))).ToParent(At)).Z); };
				Reach("crown", FVector(1.0, 1.0, 52.0));
				for (const char* Moon : {"moon_F", "moon_B", "moon_L", "moon_R"}) { Reach(Moon, FVector(0.0, 0.0, 6.0)); Reach(Moon, FVector(0.0, 0.0, -6.0)); }
			}
		}
		// Retour : la pose d'un corps qui n'a rien fait, au même instant de l'attente
		double Left = 0.0;
		for (int32 I = 0; I < Idle.Pose.Num(); ++I)
		{
			Left = FMath::Max(Left, (Idle.Model.Skeleton.Global(Idle.Pose, I).Pos - Clean.Rig.Model.Skeleton.Global(Clean.Rig.Pose, I).Pos).Size() * C.Scale);
		}
		std::printf("  %s, %s : pieds à %.1f cm de leur place, %.1f cm sous elle ; choc %.0f cm (%.0f à l'arrêt) ; reste %.1f cm au retour", C.Id, C.Attack, Slide, Dip, Shock, Usual, Left);
		if (FreeFeet > 0) { std::printf(" ; pattes levées de %.0f cm", Lifted); }
		if (Low < 1e8) { std::printf(" ; plus bas à %.0f cm du sol", Low); }
		std::printf("\n");
		BS_TRUE("pieds tenus", Slide < 5.0);
		BS_TRUE("aucun pied dans le sol", Dip < 10.0);
		BS_TRUE("le coup se voit une fois, pas deux", Shock > Usual * 0.3 && Shock < Usual * 1.5);
		BS_TRUE("retour à la pose normale", Left < 2.0);
		BS_TRUE("la patte levée l'est vraiment", FreeFeet == 0 || Lifted > 40.0);
		BS_TRUE("rien sous le sol", Low > 0.0);
	}
	BS_PASS;
}

BS_TEST(FBSBodyMoodTest, "BestSlayer.Body.TenuesDesEnnemis")
{
	constexpr int32 Many = static_cast<int32>(EBSBodyPosture::Count);
	float Share[Many];
	const auto Of = [&Share](EBSBodyPosture P) { return Share[static_cast<int32>(P)]; };
	FBSFoeMood Mood;
	Mood.Shares(Share);
	for (const float S : Share) { BS_NEAR("au calme, aucune tenue", S, 0.f, 1e-6f); }
	Mood.LostPlates = 2;
	Mood.Shares(Share);
	BS_NEAR("deux plaques sur quatre", Of(EBSBodyPosture::Worn), 0.5f, 1e-6f);
	Mood.bBroken = true;
	Mood.LostPlates = 4;
	Mood.Shares(Share);
	BS_TRUE("rompu remplace l'usure", Of(EBSBodyPosture::Broken) == 1.f && Of(EBSBodyPosture::Worn) == 0.f);
	Mood = FBSFoeMood();
	Mood.bWindup = true;
	Mood.Telegraph = 0.6f;
	Mood.Shares(Share);
	BS_NEAR("attaque ordinaire : le clip seul", Of(EBSBodyPosture::LateWindup), 0.f, 1e-6f);
	Mood.bLate = true;
	Mood.Shares(Share);
	BS_TRUE("deuxième attaque lisible bien avant le coup", Of(EBSBodyPosture::LateWindup) > 0.9f);

	// Les vrais corps : à 60 % de l'annonce, la deuxième préparation ne ressemble ni à l'ordinaire ni au repos
	const struct { const char* File; const char* Id; std::vector<const char*> Bones; } Foes[] = {
		{"enm_faucheur_tripo_rig", "faucheur", {"Head", "RightHand", "LeftHand"}}, {"enm_tank_tripo_rig", "tank", {"shield", "head", "forearm_R"}},
		{"enm_fissureur_tripo_rig", "fissureur", {"forearm_L", "forearm_R", "head"}}, {"enm_tireur_tripo_rig", "tireur", {"lip", "valve"}}, {"enm_petard_tripo_rig", "petard", {"fuse", "arm_L"}}};
	for (const auto& F : Foes)
	{
		FBodyRig Rigs[3]; // repos, ordinaire, deuxième
		for (int R = 0; R < 3; ++R)
		{
			Rigs[R] = BodyRig(F.File, F.Id, 1.0);
			BS_FALSE("clip de fond de la deuxième attaque", Rigs[R].Config.LateWindupClip.IsEmpty() || Rigs[R].Config.LateStrikeClip.IsEmpty());
			BS_EQ("une tenue par état", Rigs[R].Config.Postures.Num(), Many);
			for (const FBSBodyPostureConfig& Held : Rigs[R].Config.Postures)
			{
				BS_TRUE("tenue réglée", Held.Bones.Num() > 0);
				for (const FString& Name : Held.Bones) { BS_TRUE(*Name, Rigs[R].Model.Skeleton.Find(Name) >= 0); }
			}
			Rigs[R].Play("idle", true);
			for (int K = 0; K < 30; ++K) { Rigs[R].Step(1.0 / 60.0, FVector::ZeroVector); }
			if (R == 1) { Rigs[R].Play("attack_windup", false, Rigs[R].Model.Clips["attack_windup"].Length / 0.85); }
			for (int K = 0; K < 31; ++K)
			{
				FBSFoeMood Now;
				Now.bLate = R == 2;
				Now.bWindup = R > 0;
				Now.Telegraph = static_cast<float>(K / 51.0);
				Now.Shares(Rigs[R].In.Postures);
				Rigs[R].Step(1.0 / 60.0, FVector::ZeroVector);
			}
		}
		double FromRest = 0.0, FromUsual = 0.0;
		for (const char* Bone : F.Bones)
		{
			FromRest = FMath::Max(FromRest, (Rigs[2].Bone(Bone) - Rigs[0].Bone(Bone)).Size());
			FromUsual = FMath::Max(FromUsual, (Rigs[2].Bone(Bone) - Rigs[1].Bone(Bone)).Size());
		}
		std::printf("  %s, deuxième attaque à 60 %% : %.0f cm du repos, %.0f cm de la préparation ordinaire\n", F.Id, FromRest, FromUsual);
		BS_TRUE("elle se voit", FromRest > 18.0);
		BS_TRUE("et ne se confond pas", FromUsual > 18.0);
	}

	// Tank rompu : la tête tombe, les pieds ne bougent pas, puis il se redresse
	FBodyRig Tank = BodyRig("enm_tank_tripo_rig", "tank", 1.0);
	Tank.Play("idle", true);
	for (int K = 0; K < 60; ++K) { Tank.Step(1.0 / 60.0, FVector::ZeroVector); }
	const double Head = Tank.Bone("head").Z;
	const FVector Foot = Tank.Tip(0);
	Mood = FBSFoeMood();
	Mood.bBroken = true;
	Mood.Shares(Tank.In.Postures);
	double Slip = 0.0;
	for (int K = 0; K < 60; ++K) { Tank.Step(1.0 / 60.0, FVector::ZeroVector); Slip = FMath::Max(Slip, (Tank.Tip(0) - Foot).Size()); }
	std::printf("  tank rompu : tête %.0f cm plus bas, pied à %.1f cm au plus de sa place\n", Head - Tank.Bone("head").Z, Slip);
	BS_TRUE("tête basse", Head - Tank.Bone("head").Z > 20.0);
	BS_TRUE("pieds tenus", Slip < 3.0);
	FBSFoeMood().Shares(Tank.In.Postures);
	for (int K = 0; K < 60; ++K) { Tank.Step(1.0 / 60.0, FVector::ZeroVector); }
	BS_TRUE("il se redresse", std::fabs(Head - Tank.Bone("head").Z) < 4.0);
	BS_PASS;
}

BS_TEST(FBSBodyFleeTest, "BestSlayer.Body.FuiteSansGlisser")
{
	const struct { const char* File; const char* Id; double Own; } Foes[] = {{"enm_faucheur_tripo_rig", "faucheur", 4.0}, {"enm_tank_tripo_rig", "tank", 2.8},
		{"enm_fissureur_tripo_rig", "fissureur", 2.4}};
	// Chassé par le Contremaître : les pieds tenus ne glissent jamais, mais à 16 m/s les jambes moulinaient (jusqu'à 19 appuis/s)
	for (const auto& F : Foes)
	{
		for (const double Speed : {F.Own, 2.2 * F.Own, 16.0})
		{
			FBodyRig Rig = BodyRig(F.File, F.Id, 1.0);
			Rig.Play("move", true, FMath::Min(Speed / F.Own, 1.6));
			double Path = 0.0; int Steps = 0;
			std::vector<FVector> Last(static_cast<size_t>(Rig.Body.GetLegs().Num()));
			std::vector<bool> Held(Last.size(), false);
			for (int K = 0; K < 480; ++K)
			{
				Rig.Step(1.0 / 120.0, FVector(0.0, Speed * 100.0, 0.0));
				for (size_t L = 0; L < Last.size(); ++L)
				{
					const bool bNow = Rig.Body.IsStance(static_cast<int32>(L));
					const FVector T = Rig.Tip(static_cast<int32>(L));
					if (K > 240) { Steps += bNow && !Held[L] ? 1 : 0; if (bNow && Held[L]) { Path += FVector2D(T.X - Last[L].X, T.Y - Last[L].Y).Size(); } }
					Held[L] = bNow; Last[L] = T;
				}
			}
			std::printf("  %s à %4.1f m/s : %d jambes, %.1f appuis/s, glisse %.1f cm par appui\n", F.Id, Speed, static_cast<int>(Last.size()), Steps / 2.0, Path / FMath::Max(Steps, 1));
			BS_TRUE("le pied posé tient", Path / FMath::Max(Steps, 1) < 4.0);
			BS_TRUE("à son allure de fuite (retreat > pace), des pas qui se lisent", Speed > 2.3 * F.Own || Steps / 2.0 <= 7.0);
		}
	}
	BS_PASS;
}

BS_TEST(FBSBodyPawsTest, "BestSlayer.Body.PattesDuTireur")
{
	// Six pattes d'un os : la foulée va dans le sens du déplacement, l'appui recule quand le corps avance
	for (const FVector& Way : {FVector(0, 1.9, 0), FVector(0, -1.9, 0), FVector(1.9, 0, 0), FVector(-1.9, 0, 0)})
	{
		FBodyRig Rig = BodyRig("enm_tireur_tripo_rig", "tireur", 1.0);
		BS_EQ("six pattes", Rig.Config.Paws.Num(), 6);
		Rig.Play("move", true);
		const auto TipOf = [&Rig](int32 I)
		{
			const int32 Bone = Rig.Model.Skeleton.Find(Rig.Config.Paws[I].Bone);
			const FVector Home(-Rig.Config.Paws[I].HomeM.X * 100.0, Rig.Config.Paws[I].HomeM.Y * 100.0, 0.0);
			return Rig.Model.Skeleton.Global(Rig.Pose, Bone).ToParent(Rig.Model.Skeleton.Global(Rig.Model.Skeleton.Rest, Bone).ToLocal(Home));
		};
		double Along = 0.0, Across = 0.0, Held = 0.0;
		std::vector<FVector> Last(6);
		for (int K = 0; K < 120; ++K)
		{
			Rig.Step(1.0 / 60.0, Way * 100.0);
			for (int32 I = 0; I < 6; ++I)
			{
				const FVector T = TipOf(I);
				if (K > 40)
				{
					const FVector D = T - Last[static_cast<size_t>(I)];
					const FVector Dir = Way.GetSafeNormal();
					const double Go = FVector::DotProduct(D, Dir);
					Along += std::fabs(Go);
					Across += (FVector(D.X, D.Y, 0.0) - Dir * Go).Size();
					if (T.Z < 4.0 && Last[static_cast<size_t>(I)].Z < 4.0) { Held += Go; }
				}
				Last[static_cast<size_t>(I)] = T;
			}
		}
		std::printf("  tireur vers (%+.1f, %+.1f) : balancement %.0f %% dans le sens de la marche, appui %+.0f cm\n", Way.X, Way.Y, 100.0 * Along / (Along + Across), Held);
		BS_TRUE("la foulée suit la marche", Along > Across * 1.5);
		BS_TRUE("l'appui recule sous le corps", Held < 0.0);
	}

	// Un corps qui se cabre garde ses pattes au sol
	FBodyRig Rig = BodyRig("enm_tireur_tripo_rig", "tireur", 1.0);
	Rig.Play("idle", true);
	Rig.In.Postures[static_cast<int32>(EBSBodyPosture::LateWindup)] = 1.f;
	for (int K = 0; K < 60; ++K) { Rig.Step(1.0 / 60.0, FVector::ZeroVector); }
	double High = 0.0;
	for (int32 I = 0; I < 6; ++I)
	{
		const int32 Bone = Rig.Model.Skeleton.Find(Rig.Config.Paws[I].Bone);
		const FVector Home(-Rig.Config.Paws[I].HomeM.X * 100.0, Rig.Config.Paws[I].HomeM.Y * 100.0, 0.0);
		High = FMath::Max(High, std::fabs(Rig.Model.Skeleton.Global(Rig.Pose, Bone).ToParent(Rig.Model.Skeleton.Global(Rig.Model.Skeleton.Rest, Bone).ToLocal(Home)).Z));
	}
	std::printf("  tireur cabré : pattes à %.1f cm du sol au plus\n", High);
	BS_TRUE("pattes au sol", High < 5.0);
	BS_PASS;
}

#endif
