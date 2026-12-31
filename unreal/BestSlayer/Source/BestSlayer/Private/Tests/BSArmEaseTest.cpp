#include "BSTestMacros.h"

#if defined(BS_CLOUD_TESTS)

#include "BSCameraFixture.h"
#include "Presentation/BSArmEase.h"

#include <cstdio>

// Bras de caméra contre un pilier et un coin de mur : la caméra ne saute plus, et n'entre jamais dans le décor.

namespace
{
	FBSArmEase::FConfig ArmRules()
	{
		FBSArmEase::FConfig C;
		const auto& D = BSCameraFixture::Arm();
		C.Whiskers = FMath::RoundToInt(D.at("whiskers"));
		C.StepDeg = D.at("step_deg");
		C.ShortenK = D.at("shorten_k");
		C.ShortenMS = D.at("shorten_m_s");
		C.ExtendK = D.at("extend_k");
		C.ExtendMS = D.at("extend_m_s");
		C.HoldS = D.at("hold_s");
		return C;
	}

	/** Place libre (m) depuis l'origine, dans une direction, devant un pilier rond (sonde de 0,25 m comprise). */
	float ArmFree(float Deg, float PillarDeg, float PillarM, float RadiusM, float FullM)
	{
		const float Off = FMath::DegreesToRadians(FMath::UnwindDegrees(Deg - PillarDeg));
		const float R = RadiusM + 0.25f;
		const float Along = PillarM * FMath::Cos(Off);
		const float Side = PillarM * FMath::Sin(Off);
		if (Along <= 0.f || FMath::Abs(Side) >= R) { return FullM; }
		return FMath::Min(FullM, FMath::Max(Along - FMath::Sqrt(R * R - Side * Side), 0.f));
	}

	/** Cosinus entre une direction et la normale du pilier là où la moustache de OutDeg le touche. */
	float ArmDot(float Deg, float OutDeg, float FreeM, float PillarDeg, float PillarM, float RadiusM)
	{
		const float O = FMath::DegreesToRadians(OutDeg), P = FMath::DegreesToRadians(PillarDeg), A = FMath::DegreesToRadians(Deg);
		const float R = RadiusM + 0.25f;
		const float Nx = (FreeM * FMath::Cos(O) - PillarM * FMath::Cos(P)) / R, Ny = (FreeM * FMath::Sin(O) - PillarM * FMath::Sin(P)) / R;
		return Nx * FMath::Cos(A) + Ny * FMath::Sin(A);
	}

	FBSArmEase::FFan ArmFan(const FBSArmEase::FConfig& C, float Deg, float FullM)
	{
		FBSArmEase::FFan Fan;
		Fan.FreeM = ArmFree(Deg, 0.f, 3.f, 0.8f, FullM);
		for (int32 K = 1; K <= C.Whiskers; ++K)
		{
			for (const float Side : {-1.f, 1.f})
			{
				const float Out = Deg + Side * C.StepDeg * K, In = Deg + Side * C.StepDeg * (K - 1);
				const float At = ArmFree(Out, 0.f, 3.f, 0.8f, FullM);
				Fan.Sides.Add({At, At < FullM ? FBSArmEase::Carry(At, ArmDot(Out, Out, At, 0.f, 3.f, 0.8f), ArmDot(In, Out, At, 0.f, 3.f, 0.8f)) : FullM});
			}
		}
		return Fan;
	}
}

BS_TEST(FBSArmEaseTest, "BestSlayer.Camera.BrasContreLesMurs")
{
	const FBSArmEase::FConfig C = ArmRules();
	const float Full = 6.5f;
	for (const float Turn : {45.f, 90.f, 140.f})
	{
		float WorstNew[3] = {}, WorstOld[3] = {};
		int32 Which = 0;
		for (const int32 Fps : {30, 60, 144})
		{
			// Le joueur tourne la caméra : un pilier de 0,8 m de rayon, à 3 m dans son dos, passe derrière lui
			FBSArmEase Ease;
			const float Dt = 1.f / static_cast<float>(Fps);
			float Old = Full, New = Full;
			for (int32 I = 0; I < FMath::RoundToInt(180.f / Turn * Fps) + 3 * Fps; ++I)
			{
				const float Deg = FMath::Min(-90.f + Turn * static_cast<float>(I) * Dt, 90.f);
				const FBSArmEase::FFan Fan = ArmFan(C, Deg, Full);
				const float Free = Fan.FreeM;
				const float Next = Ease.Step(C, Full, Fan, Dt);
				BS_TRUE("jamais dans le décor", Next <= Free + 1e-4f && Next >= 0.f);
				WorstOld[Which] = FMath::Max(WorstOld[Which], FMath::Abs(Free - Old));
				WorstNew[Which] = FMath::Max(WorstNew[Which], FMath::Abs(Next - New));
				Old = Free;
				New = Next;
			}
			BS_NEAR("rendu entier une fois le pilier passé", New, Full, 0.02);
			++Which;
		}
		std::printf("  camera a %3.0f deg/s, plus grand pas en une image : avant %.2f / %.2f / %.2f m, apres %.2f / %.2f / %.2f m (30 / 60 / 144)\n", static_cast<double>(Turn),
			static_cast<double>(WorstOld[0]), static_cast<double>(WorstOld[1]), static_cast<double>(WorstOld[2]), static_cast<double>(WorstNew[0]), static_cast<double>(WorstNew[1]), static_cast<double>(WorstNew[2]));
		BS_TRUE("saut au moins divisé par dix à 60 images/s", WorstNew[1] < WorstOld[1] / 10.f);
	}
	// Sans mur, aucun retard : le bras voulu est rendu tel quel, même s'il change
	FBSArmEase Free;
	for (int32 I = 0; I < 60; ++I)
	{
		const float Want = 3.9f + 0.05f * static_cast<float>(I);
		FBSArmEase::FFan Open;
		Open.FreeM = Want;
		for (int32 K = 0; K < C.Whiskers * 2; ++K) { Open.Sides.Add({Want, Want}); }
		BS_NEAR("bras libre", Free.Step(C, Want, Open, 1.f / 60.f), Want, 1e-5);
	}
	BS_PASS;
}

BS_TEST(FBSArmAsideTest, "BestSlayer.Camera.PasDeCote")
{
	// Dos au mur, objectif à 2 m et 0,3 m à droite, pas voulu de 1,3 m : un pilier rond tourne autour du héros
	const float WantM = 1.3f;
	const auto PointAt = [WantM](float Part, float& OutDeg, float& OutFar)
	{
		const float Y = 0.3f + WantM * Part;
		OutDeg = FMath::RadiansToDegrees(FMath::Atan2(Y, 2.f));
		OutFar = FMath::Sqrt(4.f + Y * Y);
	};
	for (const int32 Fps : {30, 60, 144})
	{
		const float Dt = 1.f / static_cast<float>(Fps);
		FBSArmAside Now;
		float Worst = 0.f, Least = 10.f, Last = 0.f;
		for (int32 I = 0; I < 5 * Fps; ++I)
		{
			const float PillarDeg = 100.f - 45.f * FMath::Max(static_cast<float>(I) * Dt - 1.f, 0.f);
			const auto Reach = [&PointAt, PillarDeg](float Part)
			{
				float Deg = 0.f, Far = 0.f;
				PointAt(Part, Deg, Far);
				return ArmFree(Deg, PillarDeg, 1.5f, 0.2f, Far) / Far;
			};
			TArray<float> Seen;
			for (int32 K = 0; K < FBSArmAside::Feelers; ++K) { Seen.Add(Reach(FBSArmAside::Share(K))); }
			const float Part = Now.Step(WantM, Seen, Dt) / WantM;
			const float Put = (0.3f + WantM * Part) * Reach(Part);
			if (I == Fps) { BS_TRUE("place libre : le pas entier", Part > 0.98f); }
			// Une fois le pilier dans l'axe du bras lui-même, c'est le bras qui raccourcit (BrasContreLesMurs)
			if (I > Fps && PillarDeg > 30.f)
			{
				Worst = FMath::Max(Worst, FMath::Abs(Put - Last) / Dt);
				Least = FMath::Min(Least, Part);
			}
			Last = Put;
		}
		std::printf("  pas de cote a %d images/s : %.1f m/s au plus, reste %.0f %% devant le pilier\n", Fps, static_cast<double>(Worst), 100.0 * static_cast<double>(Least));
		BS_TRUE("devant un pilier, l'objectif revient sans saut", Worst < 6.f && Least < 0.3f);
	}
	BS_PASS;
}

BS_TEST(FBSArmWithinTest, "BestSlayer.Camera.JamaisDerriereLeMur")
{
	const FVector Center(100.0, 0.0, 0.0);
	const FVector Hero(-2700.0, 200.0, 90.0);
	const FVector Free(-2800.0, 300.0, 200.0);
	const FVector Beyond(-3300.0, 500.0, 390.0);
	constexpr double Half = 3000.0;
	BS_TRUE("dans la salle : rien ne change", (FBSArmEase::Within(Hero, Free, Center, Half) - Free).Size() < 0.01);
	BS_TRUE("sans salle connue : rien ne change", (FBSArmEase::Within(Hero, Beyond, Center, 0.0) - Beyond).Size() < 0.01);
	const FVector Cut = FBSArmEase::Within(Hero, Beyond, Center, Half);
	BS_NEAR("arrêté au mur", static_cast<float>(Cut.X), -2900.f, 0.1f);
	BS_NEAR("le héros garde sa place dans l'image (largeur)", static_cast<float>(Cut.Y), 300.f, 0.1f);
	BS_NEAR("le héros garde sa place dans l'image (hauteur)", static_cast<float>(Cut.Z), 190.f, 0.1f);
	const FVector Lost = FBSArmEase::Within(FVector(-3200.0, 0.0, 90.0), Beyond, Center, Half);
	BS_TRUE("héros projeté dehors : l'objectif reste dedans", Lost.X >= -2900.01);
	BS_PASS;
}

BS_TEST(FBSArmRoomTest, "BestSlayer.Camera.DeLAirAutourDeLObjectif")
{
	FBSArmRoom::FConfig C;
	C.SideM = 1.5f;
	C.RiseM = 1.8f;
	BS_NEAR("rien autour : rien ne bouge", FBSArmRoom::Shift(C, 1.5f, 1.5f), 0.f, 1e-5);
	BS_NEAR("cuve collée à droite : l'objectif s'écarte à gauche", FBSArmRoom::Shift(C, 1.5f, 0.2f), -0.75f, 1e-4);
	BS_NEAR("couloir : au milieu", FBSArmRoom::Shift(C, 0.4f, 0.4f), 0.f, 1e-5);
	BS_TRUE("jamais plus que la moitié de la place d'en face", FMath::Abs(FBSArmRoom::Shift(C, 0.5f, 0.f)) <= 0.251f);
	TArray<float> Free{0.6f, 5.f, 6.f};
	BS_NEAR("obstacle bas dans le dos : on passe au-dessus, au plus juste", FBSArmRoom::Rise(C, 0.6f, Free), 1.2f, 1e-4);
	BS_NEAR("bras assez long : on ne monte pas", FBSArmRoom::Rise(C, 3.f, Free), 0.f, 1e-5);
	Free = TArray<float>{0.6f, 0.6f, 0.7f};
	BS_NEAR("grand mur : monter ne sert à rien", FBSArmRoom::Rise(C, 0.6f, Free), 0.f, 1e-5);
	BS_PASS;
}

#endif
