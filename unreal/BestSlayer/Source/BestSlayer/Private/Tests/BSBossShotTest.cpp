#include "BSTestMacros.h"

#if defined(BS_CLOUD_TESTS)

#include "BSCameraFixture.h"
#include "Presentation/BSArmEase.h"
#include "Presentation/BSBossFraming.h"

#include <cstdio>
#include <cstdlib>
#include <string>

// Cadrage des quatre boss au corps à corps (G12, V14), sur leurs vraies silhouettes : attente et fin de chaque préparation.
// « Avant » : caméra du 23/12 (recul fixe, relevé d'après l'image). Part visible : dans l'écran, hors de la barre de vie, et pas
// derrière le héros. Part cadrée : la même sans compter le héros, qui cache toujours un peu d'un boss vu par-dessus son épaule.

namespace
{
	/** Barre de vie du boss en 1080p : 720 px de large, nom et jauge compris jusqu'à 128 px du haut. */
	constexpr double ShotBarSide = 360.0 / 960.0;
	constexpr double ShotBarBottom = 1.0 - 128.0 / 540.0;
	constexpr float ShotBaseArmM = 3.9f;

	float ShotNumber(const char* Key) { return BSCameraFixture::Close().at(Key); }

	FBSBossFraming ShotRules()
	{
		FBSBossFraming F;
		F.TopScreen = ShotNumber("top_screen");
		F.SideScreen = ShotNumber("side_screen");
		F.HeroScreen = ShotNumber("hero_screen");
		F.HeroKeepM = ShotNumber("hero_keep_m");
		F.HeadScreen = ShotNumber("head_screen");
		F.PeakShare = ShotNumber("peak_share");
		F.HeroLastKeepM = ShotNumber("hero_last_keep_m");
		F.MaxTiltDeg = ShotNumber("max_tilt_deg");
		F.ExtraArmM = ShotNumber("extra_distance_m");
		F.DropM = ShotNumber("drop_m");
		F.FloorM = ShotNumber("floor_m");
		F.FovAddDeg = ShotNumber("fov_add_deg");
		F.FovCeilingDeg = ShotNumber("fov_ceiling_deg");
		F.CornerTiltDeg = ShotNumber("corner.max_tilt_deg");
		F.CornerFovAddDeg = ShotNumber("corner.fov_add_deg");
		F.CornerCeilingDeg = ShotNumber("corner.fov_ceiling_deg");
		F.CornerDropM = ShotNumber("corner.drop_m");
		F.CornerShoulder = ShotNumber("corner.shoulder");
		F.TallFromM = ShotNumber("corner.tall_from_m");
		F.TallFullM = ShotNumber("corner.tall_full_m");
		F.CornerFromM = ShotNumber("corner.free_from_m");
		F.CornerFullM = ShotNumber("corner.free_full_m");
		F.RestPitchDeg = ShotNumber("rest_pitch_deg");
		F.LookFreeDeg = ShotNumber("look_free_deg");
		F.LookShare = ShotNumber("look_share");
		F.AsideNearDeg = ShotNumber("aside_near_deg");
		F.AsideFarDeg = ShotNumber("aside_far_deg");
		return F;
	}

	/** Un point du boss, face au héros, dans le repère du regard du joueur. */
	FBSBossFraming::FPoint ShotPoint(const BSCameraFixture::FDot& Dot, float BossM, float AsideDeg)
	{
		const float A = FMath::DegreesToRadians(AsideDeg);
		const float Ahead = BossM - Dot.Ahead; // le boss regarde le héros
		FBSBossFraming::FPoint P;
		P.HeightM = Dot.Up;
		P.AheadM = Ahead * FMath::Cos(A) + Dot.Side * FMath::Sin(A);
		P.SideM = Ahead * FMath::Sin(A) - Dot.Side * FMath::Cos(A);
		return P;
	}

	struct FShotSeen
	{
		float Body = 0.f;
		float Threat = 0.f;
		float BodyIn = 0.f;
		float ThreatIn = 0.f;
		bool bHero = false;
	};

	/** Place du héros à l'écran, armes comprises : 0,7 m de large, 1,8 m de haut. Ce qui est derrière lui ne se voit pas. */
	struct ShotHeroBox
	{
		FVector2D Low = FVector2D::ZeroVector;
		FVector2D High = FVector2D::ZeroVector;

		ShotHeroBox(const FBSBossFraming::FScene& Scene, const FBSBossFraming::FShot& Shot)
		{
			const auto Place = [&Scene, &Shot](float HeightM, float SideM)
			{
				FBSBossFraming::FPoint P;
				P.HeightM = HeightM;
				P.SideM = SideM;
				FVector2D At = FVector2D::ZeroVector;
				FBSBossFraming::Project(Scene, Shot, P, At);
				return At;
			};
			Low = FVector2D(Place(1.2f, -0.35f).X, Place(0.f, 0.f).Y);
			High = FVector2D(Place(1.2f, 0.35f).X, Place(1.8f, 0.f).Y);
		}
		bool Hides(const FVector2D& At) const { return At.X > Low.X && At.X < High.X && At.Y > Low.Y && At.Y < High.Y; }
	};

	FShotSeen ShotCount(const FBSBossFraming::FScene& Scene, const FBSBossFraming::FShot& Shot, const BSCameraFixture::FPose& Pose, float BossM, float AsideDeg)
	{
		int32 Body = 0, Threat = 0, BodyIn = 0, ThreatIn = 0, Threats = 0;
		const ShotHeroBox Hero(Scene, Shot);
		for (const BSCameraFixture::FDot& Dot : Pose.Dots)
		{
			FVector2D At = FVector2D::ZeroVector;
			const bool bIn = FBSBossFraming::Project(Scene, Shot, ShotPoint(Dot, BossM, AsideDeg), At) && FMath::Abs(At.X) <= 1.0
				&& FMath::Abs(At.Y) <= 1.0 && !(FMath::Abs(At.X) <= ShotBarSide && At.Y >= ShotBarBottom);
			const bool bSeen = bIn && !Hero.Hides(At);
			BodyIn += bIn ? 1 : 0;
			ThreatIn += bIn && Dot.bThreat ? 1 : 0;
			Body += bSeen ? 1 : 0;
			Threats += Dot.bThreat ? 1 : 0;
			Threat += bSeen && Dot.bThreat ? 1 : 0;
		}
		FShotSeen Out;
		Out.Body = static_cast<float>(Body) / static_cast<float>(Pose.Dots.size());
		Out.Threat = static_cast<float>(Threat) / static_cast<float>(FMath::Max(Threats, 1));
		Out.BodyIn = static_cast<float>(BodyIn) / static_cast<float>(Pose.Dots.size());
		Out.ThreatIn = static_cast<float>(ThreatIn) / static_cast<float>(FMath::Max(Threats, 1));
		FBSBossFraming::FPoint Head;
		Head.HeightM = 1.6f;
		FVector2D At = FVector2D::ZeroVector;
		Out.bHero = FBSBossFraming::Project(Scene, Shot, Head, At) && FMath::Abs(At.Y) <= 1.0;
		return Out;
	}

	FBSBossFraming::FScene ShotScene(float PitchDeg, float FreeM, float FovDeg = 70.f)
	{
		FBSBossFraming::FScene S;
		S.PitchDeg = PitchDeg;
		S.VerticalFovDeg = FovDeg + ShotNumber("fight.fov_add_deg");
		S.ArmM = ShotBaseArmM + ShotNumber("fight.extra_distance");
		S.FreeArmM = FreeM;
		return S;
	}

	/** Caméra du 23/12 : 1,4 m de recul au contact, relevé pour le haut du corps au repos, rien d'autre. */
	FBSBossFraming::FShot ShotBefore(const FBSBossFraming::FScene& Scene, const BSCameraFixture::FBoss& Boss, float BossM)
	{
		const FBSBossFraming Old;
		FBSBossFraming::FShot Out;
		Out.ExtraArmM = 1.4f * FMath::Clamp((10.f - BossM) / 5.5f, 0.f, 1.f);
		const float Arm = FMath::Min(Scene.ArmM + Out.ExtraArmM, Scene.FreeArmM);
		const float P = FMath::DegreesToRadians(Scene.PitchDeg);
		FBSBossFraming::FView V;
		V.CameraHeightM = Scene.PivotHeightM - Arm * FMath::Sin(P);
		V.PitchDeg = Scene.PitchDeg;
		V.VerticalFovDeg = Scene.VerticalFovDeg;
		V.BossTopM = Boss.RestTop;
		V.HeroDistanceM = Arm * FMath::Cos(P);
		V.BossDistanceM = V.HeroDistanceM + BossM;
		Out.TiltDeg = Old.TiltDeg(V);
		return Out;
	}

	/** Ce que le moteur donne au cadrage : sommet du corps au repos et os suivis. */
	void ShotFill(FBSBossFraming::FScene& Scene, const BSCameraFixture::FBoss& Boss, const BSCameraFixture::FPose& Pose, float BossM, float AsideDeg)
	{
		const float Pad = ShotNumber("bone_pad_m");
		Scene.AsideDeg = AsideDeg;
		Scene.TallM = Boss.Tall;
		Scene.Points.Reset();
		Scene.Points.Add(ShotPoint({0.f, 0.f, Boss.RestTop, false}, BossM, AsideDeg));
		for (const BSCameraFixture::FDot& Bone : Pose.Bones)
		{
			FBSBossFraming::FPoint P = ShotPoint(Bone, BossM, AsideDeg);
			P.HeightM += Pad;
			P.AheadM -= Pad;
			P.SideM += P.SideM > 0.f ? Pad : -Pad;
			Scene.Points.Add(P);
		}
	}
}

namespace
{
	FBSBossLens::FPace ShotPace()
	{
		FBSBossLens::FPace P;
		P.K = ShotNumber("tilt_k");
		P.MaxTiltDegS = ShotNumber("max_tilt_deg_s");
		P.MaxArmMS = ShotNumber("max_arm_m_s");
		P.MaxFovDegS = ShotNumber("max_fov_deg_s");
		P.HoldS = ShotNumber("hold_s");
		P.FallMS = ShotNumber("fall_m_s");
		P.CornerHoldS = ShotNumber("corner.hold_s");
		P.CornerBackMS = ShotNumber("corner.back_m_s");
		return P;
	}

	/** Caméras avant et après, pour tools/camera-preview/planche.py : BS_SHOT_DUMP=<fichier> bs-test camera. */
	void ShotDump(FILE* F, const FBSBossFraming& Rules, const char* BossName, const char* PoseName, float Wall)
	{
		for (const BSCameraFixture::FBoss& Boss : BSCameraFixture::Bosses())
		{
			for (const BSCameraFixture::FPose& Pose : Boss.Poses)
			{
				if (std::string(Boss.Name) != BossName || std::string(Pose.Name) != PoseName) { continue; }
				const float BossM = Boss.Radius + 0.38f + 0.9f;
				FBSBossFraming::FScene Scene = ShotScene(-10.f, Wall);
				const FBSBossFraming::FShot Old = ShotBefore(Scene, Boss, BossM);
				ShotFill(Scene, Boss, Pose, BossM, 0.f);
				const FBSBossFraming::FShot New = Rules.Solve(Scene);
				FBSBossLens Settled;
				for (int32 I = 0; I < 300; ++I) { Settled.Step(Rules, ShotPace(), &Scene, 1.f / 60.f); }
				for (const FBSBossFraming::FShot* Shot : {&Old, &New})
				{
					const float Left = FMath::Min(Scene.FreeArmM / (Scene.ArmM + Shot->ExtraArmM), 1.f);
					const float Arm = (Scene.ArmM + Shot->ExtraArmM) * Left;
					const float Down = Shot->DropM * Left;
					const float P = FMath::DegreesToRadians(Scene.PitchDeg);
					const FShotSeen Seen = ShotCount(Scene, *Shot, Pose, BossM, 0.f);
					std::fprintf(F, "{\"boss\":\"%s\",\"pose\":\"%s\",\"wall\":%.1f,\"after\":%s,\"boss_m\":%.3f,\"back\":%.3f,\"height\":%.3f,\"shoulder\":%.3f,\"pitch\":%.3f,\"fov\":%.3f,\"aim_drop\":%.3f,\"body\":%.3f,\"threat\":%.3f}\n",
						BossName, PoseName, Wall, Shot == &New ? "true" : "false", BossM, Arm * FMath::Cos(P) - Down * FMath::Sin(P),
						Scene.PivotHeightM - Arm * FMath::Sin(P) - Down * FMath::Cos(P),
						Scene.ShoulderM * Left + Shot->ShoulderAddM, Scene.PitchDeg + Shot->TiltDeg, Scene.VerticalFovDeg + Shot->FovAddDeg, Shot == &New ? Settled.AimDropDeg() : 0.f, Seen.Body, Seen.Threat);
				}
			}
		}
	}
}

BS_TEST(FBSBossShotSweepTest, "BestSlayer.Camera.BossEntierAuContact")
{
	const FBSBossFraming Rules = ShotRules();
	if (const char* Path = std::getenv("BS_SHOT_DUMP"))
	{
		if (FILE* F = std::fopen(Path, "w"))
		{
			ShotDump(F, Rules, "contremaitre", "windup_pilon", 100.f);
			ShotDump(F, Rules, "contremaitre", "windup_hook", 3.f);
			ShotDump(F, Rules, "grand_recycleur", "windup_claws", 2.f);
			ShotDump(F, Rules, "astrarique", "windup_dial", 2.f);
			ShotDump(F, Rules, "mere_crachat", "windup_mortar", 2.f);
			std::fclose(F);
		}
	}
	const float Walls[] = {100.f, 6.f, 4.f, 3.f, 2.f};
	for (const float Wall : Walls)
	{
		for (const BSCameraFixture::FBoss& Boss : BSCameraFixture::Bosses())
		{
			float Sum[2] = {}, Threat[2] = {}, Worst[2] = {1.f, 1.f}, WorstThreat[2] = {1.f, 1.f}, In = 0.f, ThreatIn = 0.f, WorstIn = 1.f;
			int32 Count = 0, Hero = 0;
			float Fov = 0.f, Tilt = 0.f, Arm = 0.f;
			for (const BSCameraFixture::FPose& Pose : Boss.Poses)
			{
				for (const float Gap : {0.4f, 1.5f, 3.f})
				{
					for (const float Pitch : {-16.f, -10.f, -4.f})
					{
						for (const float Aside : {-25.f, -10.f, 0.f, 10.f, 25.f})
						{
							const float BossM = Boss.Radius + 0.38f + Gap;
							FBSBossFraming::FScene Scene = ShotScene(Pitch, Wall);
							const FShotSeen Old = ShotCount(Scene, ShotBefore(Scene, Boss, BossM), Pose, BossM, Aside);
							ShotFill(Scene, Boss, Pose, BossM, Aside);
							const FBSBossFraming::FShot Shot = Rules.Solve(Scene);
							const FShotSeen New = ShotCount(Scene, Shot, Pose, BossM, Aside);
							Sum[0] += Old.Body; Sum[1] += New.Body;
							Threat[0] += Old.Threat; Threat[1] += New.Threat;
							Worst[0] = FMath::Min(Worst[0], Old.Body); Worst[1] = FMath::Min(Worst[1], New.Body);
							WorstThreat[0] = FMath::Min(WorstThreat[0], Old.Threat); WorstThreat[1] = FMath::Min(WorstThreat[1], New.Threat);
							In += New.BodyIn; ThreatIn += New.ThreatIn; WorstIn = FMath::Min(WorstIn, New.BodyIn);
							Fov += Shot.FovAddDeg; Tilt += Shot.TiltDeg; Arm += Shot.ExtraArmM;
							Hero += New.bHero ? 1 : 0;
							++Count;
						}
					}
				}
			}
			const float N = static_cast<float>(Count);
			std::printf("  mur %5.1f m %-16s corps %3.0f -> %3.0f %% (pire %3.0f -> %3.0f)  armes %3.0f -> %3.0f %% (pire %3.0f -> %3.0f)  cadre %3.0f/%3.0f %% (pire %3.0f)  heros %3.0f %%  recul %.1f releve %.0f champ +%.0f\n",
				static_cast<double>(Wall), Boss.Name, 100.0 * Sum[0] / N, 100.0 * Sum[1] / N, 100.0 * Worst[0], 100.0 * Worst[1], 100.0 * Threat[0] / N,
				100.0 * Threat[1] / N, 100.0 * WorstThreat[0], 100.0 * WorstThreat[1], 100.0 * In / N, 100.0 * ThreatIn / N, 100.0 * WorstIn, 100.0 * Hero / N, Arm / N, Tilt / N, Fov / N);
			BS_EQ("le héros reste à l'écran", Hero, Count);
			BS_TRUE("jamais moins bien qu'avant", Sum[1] >= Sum[0] - 0.005f * N && Threat[1] >= Threat[0] - 0.005f * N);
			// Au large, puis à 3 m d'un mur, puis dos au mur
			BS_TRUE("corps dans le cadre", In / N >= (Wall > 5.f ? 0.99f : Wall > 2.5f ? 0.97f : 0.95f));
			BS_TRUE("mains et armes dans le cadre", ThreatIn / N >= (Wall > 50.f ? 0.99f : Wall > 2.5f ? 0.97f : 0.94f));
			BS_TRUE("même au pire, le boss reste lisible", WorstIn >= (Wall > 50.f ? 0.97f : 0.8f));
			BS_TRUE("le héros n'en cache presque rien", Sum[1] / N >= 0.93f && Threat[1] / N >= 0.95f);
		}
	}
	BS_PASS;
}

BS_TEST(FBSBossShotHookTest, "BestSlayer.Camera.CrochetDosAuMur")
{
	const FBSBossFraming Rules = ShotRules();
	for (const BSCameraFixture::FBoss& Boss : BSCameraFixture::Bosses())
	{
		for (const BSCameraFixture::FPose& Pose : Boss.Poses)
		{
			if (std::string(Boss.Name) != "contremaitre" || std::string(Pose.Name) != "windup_hook") { continue; }
			for (const float Wall : {5.f, 4.f, 3.f, 2.f})
			{
				const float BossM = Boss.Radius + 0.38f + 0.9f;
				FBSBossFraming::FScene Scene = ShotScene(-9.f, Wall);
				ShotFill(Scene, Boss, Pose, BossM, 0.f);
				const FBSBossFraming::FShot Shot = Rules.Solve(Scene);
				const FShotSeen Seen = ShotCount(Scene, Shot, Pose, BossM, 0.f);
				std::printf("  crochet, mur a %.0f m : armes %3.0f %%, corps %3.0f %% (cadre %3.0f %%), releve %.0f, champ +%.0f\n", static_cast<double>(Wall), 100.0 * Seen.Threat, 100.0 * Seen.Body, 100.0 * Seen.BodyIn,
					static_cast<double>(Shot.TiltDeg), static_cast<double>(Shot.FovAddDeg));
				BS_TRUE("le crochet levé au-dessus du héros se voit", Seen.bHero && Seen.Threat > (Wall > 2.5f ? 0.98f : 0.7f) && Seen.BodyIn > (Wall > 2.5f ? 0.96f : 0.9f) && Seen.Body > 0.88f);
			}
		}
	}
	BS_PASS;
}

BS_TEST(FBSBossShotSideWallTest, "BestSlayer.Camera.BossEntierLeLongDUnMur")
{
	const FBSBossFraming Rules = ShotRules();
	FBSArmEase::FConfig C;
	C.Whiskers = FMath::RoundToInt(BSCameraFixture::Arm().at("whiskers"));
	C.StepDeg = BSCameraFixture::Arm().at("step_deg");
	for (const float Wall : {100.f, 3.f, 2.f, 1.5f, 1.f})
	{
		for (const BSCameraFixture::FBoss& Boss : BSCameraFixture::Bosses())
		{
			float Body = 0.f, Threat = 0.f, In = 0.f, ThreatIn = 0.f, WorstIn = 1.f, Arm = 0.f;
			int32 Count = 0;
			for (const BSCameraFixture::FPose& Pose : Boss.Poses)
			{
				for (const float Turn : {-8.f, 0.f, 8.f})
				{
					// Mur droit et sans fin, à Wall du héros sur sa droite, plus ou moins de biais (sonde de 0,25 m comprise)
					const float BossM = Boss.Radius + 0.38f + 0.9f;
					FBSBossFraming::FScene Scene = ShotScene(-9.f, 100.f);
					ShotFill(Scene, Boss, Pose, BossM, 0.f);
					const float Long = FMath::Sqrt(FMath::Square(Scene.ArmM + Rules.ExtraArmM) + FMath::Square(Scene.ShoulderM));
					const float Axis = Turn + FMath::RadiansToDegrees(FMath::Asin(Scene.ShoulderM / Long));
					const auto Into = [Axis](float Deg) { return FMath::Sin(FMath::DegreesToRadians(Axis + Deg)); };
					const auto Free = [&Into, Wall, Long](float Deg) { return Into(Deg) > 0.001f ? FMath::Min((Wall - 0.25f) / Into(Deg), Long) : Long; };
					FBSArmEase::FFan Fan;
					Fan.FreeM = Free(0.f);
					for (int32 K = 1; K <= C.Whiskers; ++K)
					{
						for (const float Side : {-1.f, 1.f})
						{
							const float At = Free(Side * K * C.StepDeg);
							Fan.Sides.Add({At, At < Long ? FBSArmEase::Carry(At, -Into(Side * K * C.StepDeg), -Into(Side * (K - 1) * C.StepDeg)) : Long});
						}
					}
					Scene.FreeArmM = FBSArmEase::Along(C, Scene.ArmM + Rules.ExtraArmM, Scene.ShoulderM, Fan);
					const float Want = Scene.ArmM + Rules.Solve(Scene).ExtraArmM;
					Scene.FreeArmM = FBSArmEase::Along(C, Want, Scene.ShoulderM, Fan);
					const FShotSeen Seen = ShotCount(Scene, Rules.Solve(Scene), Pose, BossM, 0.f);
					Body += Seen.Body; Threat += Seen.Threat; In += Seen.BodyIn; ThreatIn += Seen.ThreatIn; Arm += Scene.FreeArmM;
					WorstIn = FMath::Min(WorstIn, Seen.ThreatIn);
					BS_TRUE("le héros reste à l'écran", Seen.bHero);
					++Count;
				}
			}
			std::printf("  mur de cote %5.1f m %-16s bras %.1f m  corps %3.0f %%  armes %3.0f %%  cadre %3.0f/%3.0f %% (armes au pire %3.0f)\n", static_cast<double>(Wall), Boss.Name,
				static_cast<double>(Arm / Count), 100.0 * Body / Count, 100.0 * Threat / Count, 100.0 * In / Count, 100.0 * ThreatIn / Count, 100.0 * WorstIn);
			BS_TRUE("un mur de côté ne cache ni le corps ni les armes", In / Count > 0.98f && ThreatIn / Count > 0.98f && WorstIn > 0.9f && Body / Count > 0.93f && Threat / Count > 0.89f);
		}
	}
	BS_PASS;
}

namespace
{
	/** Boss vivant : attente qui balance (0,9 Hz), puis il lève chaque arme l'une après l'autre en 0,35 s. */
	BSCameraFixture::FPose ShotAlive(const BSCameraFixture::FBoss& Boss, double T, bool bAttacks)
	{
		BSCameraFixture::FPose Now = Boss.Poses[0];
		const double Beat = T / 1.6;
		const size_t Turn = static_cast<size_t>(Beat);
		const float In = FMath::Clamp(static_cast<float>((Beat - static_cast<double>(Turn)) * 1.6 / 0.35), 0.f, 1.f);
		const size_t Count = Boss.Poses.size();
		const BSCameraFixture::FPose& From = Boss.Poses[bAttacks ? (Turn * 5 + 0) % Count : 0];
		const BSCameraFixture::FPose& To = Boss.Poses[bAttacks ? (Turn * 5 + 5) % Count : 0];
		const float Sway = 0.25f * static_cast<float>(FMath::Sin(T * 2.0 * 3.14159265 * 0.9));
		for (size_t I = 0; I < Now.Bones.size(); ++I)
		{
			const BSCameraFixture::FDot& A = From.Bones[I];
			const BSCameraFixture::FDot& B = To.Bones[I];
			Now.Bones[I] = {A.Ahead + (B.Ahead - A.Ahead) * In, A.Side + (B.Side - A.Side) * In, A.Up + (B.Up - A.Up) * In + (I % 2 == 0 ? Sway : -Sway), true};
		}
		return Now;
	}
}

BS_TEST(FBSBossShotMotionTest, "BestSlayer.Camera.CadrageSansMalDeMer")
{
	const FBSBossFraming Rules = ShotRules();
	const FBSBossLens::FPace Pace = ShotPace();
	for (const BSCameraFixture::FBoss& Boss : BSCameraFixture::Bosses())
	{
		float Tilts[3][13] = {};
		float Fast = 0.f, Sway = 0.f, Back = 0.f;
		int32 Which = 0;
		for (const int32 Fps : {30, 60, 144})
		{
			// 1. Le héros arrive de 16 m en 2 s, le boss enchaîne ses coups ; à 8 s, le joueur recule contre un mur
			FBSBossLens Lens;
			const float Dt = 1.f / static_cast<float>(Fps);
			float Last = 0.f;
			for (int32 I = 1; I <= 12 * Fps; ++I)
			{
				const double T = static_cast<double>(I) / Fps;
				const float Contact = Boss.Radius + 1.4f;
				const float BossM = FMath::Max(Contact, 16.f - static_cast<float>(T) * 7.f);
				FBSBossFraming::FScene Scene = ShotScene(-10.f, T > 8.0 ? 2.5f : 100.f);
				ShotFill(Scene, Boss, ShotAlive(Boss, T, true), BossM, 0.f);
				Lens.Step(Rules, Pace, &Scene, Dt);
				Fast = FMath::Max(Fast, FMath::Abs(Lens.Tilt.Value - Last) / Dt);
				Last = Lens.Tilt.Value;
				if (I % Fps == 0) { Tilts[Which][I / Fps] = Lens.Tilt.Value; }
			}
			// 2. Combat calme au contact : le balancement d'attente ne se voit pas dans la caméra
			FBSBossLens Calm;
			float Low = 100.f, High = -100.f;
			for (int32 I = 1; I <= 9 * Fps; ++I)
			{
				const double T = static_cast<double>(I) / Fps;
				FBSBossFraming::FScene Scene = ShotScene(-10.f, 4.f);
				ShotFill(Scene, Boss, ShotAlive(Boss, T, false), Boss.Radius + 1.4f, 0.f);
				Calm.Step(Rules, Pace, &Scene, Dt);
				if (T > 4.0) { Low = FMath::Min(Low, Calm.Tilt.Value); High = FMath::Max(High, Calm.Tilt.Value); }
			}
			Sway = FMath::Max(Sway, High - Low);
			// 2 bis. Il attaque, joueur immobile : l'image se relève, le point visé ne monte pas avec elle
			FBSBossLens Aim;
			float ViewLow = 100.f, ViewHigh = -100.f, AimLow = 100.f, AimHigh = -100.f, Deepest = 0.f;
			for (int32 I = 1; I <= 16 * Fps; ++I)
			{
				const double T = static_cast<double>(I) / Fps;
				FBSBossFraming::FScene Scene = ShotScene(-9.f, 100.f);
				ShotFill(Scene, Boss, ShotAlive(Boss, T, true), Boss.Radius + 1.4f, 0.f);
				Aim.Step(Rules, Pace, &Scene, Dt);
				if (T < 2.5) { continue; }
				const float World = Aim.Tilt.Value - Aim.AimDropDeg();
				ViewLow = FMath::Min(ViewLow, Aim.Tilt.Value); ViewHigh = FMath::Max(ViewHigh, Aim.Tilt.Value);
				AimLow = FMath::Min(AimLow, World); AimHigh = FMath::Max(AimHigh, World);
				Deepest = FMath::Max(Deepest, Aim.AimDropDeg());
			}
			if (Fps == 60) { std::printf("  %-16s bras leves : image %.1f deg, point vise %.1f deg, viseur au plus %.1f deg sous le centre\n", Boss.Name, static_cast<double>(ViewHigh - ViewLow), static_cast<double>(AimHigh - AimLow), static_cast<double>(Deepest)); }
			BS_TRUE("les bras du boss ne déplacent pas le point visé", AimHigh - AimLow < 1.5f && Deepest < 22.f);
			// 3. Le boss tombe : tout revient, sans dépasser zéro
			for (int32 I = 0; I < 4 * Fps; ++I)
			{
				const float Before = Calm.Tilt.Value;
				Calm.Step(Rules, Pace, nullptr, Dt);
				BS_TRUE("retour droit", Calm.Tilt.Value <= Before + 1e-4f && Calm.Tilt.Value >= -1e-3f);
			}
			Back = FMath::Max(Back, FMath::Abs(Calm.Tilt.Value) + FMath::Abs(Calm.Arm.Value) + FMath::Abs(Calm.Fov.Value));
			++Which;
		}
		// 4. Au contact, des piliers défilent dans le dos : bras de 3 m, puis 8 m, toutes les 0,7 s. Contre un mur fixe en repère
		float Travel[2] = {};
		for (const bool bPillars : {false, true})
		{
			FBSBossLens Row;
			float Was = 0.f;
			for (int32 I = 1; I <= 20 * 60; ++I)
			{
				const double T = static_cast<double>(I) / 60.0;
				FBSBossFraming::FScene Scene = ShotScene(-9.f, bPillars && static_cast<int32>(T / 0.7) % 2 == 0 ? 8.f : 3.f);
				ShotFill(Scene, Boss, ShotAlive(Boss, T, true), Boss.Radius + 1.4f, 0.f);
				Row.Step(Rules, Pace, &Scene, 1.f / 60.f);
				if (T > 3.0) { Travel[bPillars ? 1 : 0] += FMath::Abs(Row.Tilt.Value - Was) / 17.f; }
				Was = Row.Tilt.Value;
			}
		}
		std::printf("  %-16s tangage moyen : mur fixe %.1f deg/s, piliers %.1f deg/s\n", Boss.Name, static_cast<double>(Travel[0]), static_cast<double>(Travel[1]));
		BS_TRUE("des piliers dans le dos ne bercent pas la caméra", Travel[1] < Travel[0] + 1.f && Travel[1] < 7.f);
		float Apart = 0.f;
		for (int32 I = 1; I <= 12; ++I)
		{
			Apart = FMath::Max(Apart, FMath::Max(FMath::Abs(Tilts[0][I] - Tilts[2][I]), FMath::Abs(Tilts[1][I] - Tilts[2][I])));
		}
		std::printf("  %-16s vitesse %4.1f deg/s au plus, balancement %.2f deg, ecart 30/60/144 %.2f deg\n", Boss.Name, static_cast<double>(Fast), static_cast<double>(Sway), static_cast<double>(Apart));
		BS_TRUE("vitesse angulaire bornée", Fast <= Pace.MaxTiltDegS + 0.1f);
		BS_TRUE("l'attente du boss ne fait pas pomper la caméra", Sway <= 0.5f);
		BS_TRUE("même mouvement à 30, 60 et 144 images/s", Apart <= 1.5f);
		BS_TRUE("tout revient à la caméra du jeu", Back < 0.05f);
	}
	// Ressort seul : une marche se monte sans dépasser, à toute cadence
	for (const int32 Fps : {30, 60, 144})
	{
		FBSCalmSpring S;
		for (int32 I = 0; I < 2 * Fps; ++I)
		{
			S.Step(10.f, 5.f, 12.f, 1.f / static_cast<float>(Fps));
			BS_TRUE("aucun dépassement", S.Value <= 10.0001f);
		}
		BS_TRUE("arrivé", S.Value > 9.5f);
	}
	BS_PASS;
}

BS_TEST(FBSBossShotSkyTest, "BestSlayer.Camera.UneArmeEnLAirNeFilmePasLeCiel")
{
	const FBSBossFraming Rules = ShotRules();
	FBSBossFraming::FScene Scene;
	Scene.PitchDeg = -10.f;
	Scene.TallM = 7.8f;
	Scene.VerticalFovDeg = 76.f;
	const FBSBossFraming::FPoint Head{7.8f, 5.f, 0.f};
	Scene.Points.Add(Head);
	// Crochet lancé par-dessus la caméra : 11 m de haut, presque à l'aplomb du héros (Contremaître, 4e relecture)
	Scene.Points.Add({11.f, 0.5f, 1.f});
	FVector2D At = FVector2D::ZeroVector;
	BS_TRUE("tête devant la caméra", FBSBossFraming::Project(Scene, Rules.Solve(Scene), Head, At));
	std::printf("  tete du boss a %.2f de l'ecran, crochet en l'air\n", At.Y);
	BS_TRUE("la tête reste dans la moitié haute", At.Y >= static_cast<double>(Rules.HeadScreen) - 0.02 && At.Y <= 0.76);
	BS_PASS;
}

BS_TEST(FBSBossShotKneelTest, "BestSlayer.Camera.BossAGenouxPasLeCiel")
{
	const FBSBossFraming Rules = ShotRules();
	// Torse des boss étourdis au-dessus du sol (m) : mêmes relevés que le test de l'exécution
	const struct { const char* Boss; float ChestM; } Knees[] = {{"contremaitre", 4.39f}, {"mere_crachat", 1.54f}, {"grand_recycleur", 3.02f}, {"astrarique", 1.88f}};
	for (const auto& Knee : Knees)
	{
		for (const BSCameraFixture::FBoss& Boss : BSCameraFixture::Bosses())
		{
			if (std::string(Boss.Name) != Knee.Boss) { continue; }
			for (const float Gap : {0.4f, 1.1f, 2.5f})
			{
				const float BossM = Boss.Radius + 0.38f + Gap;
				FBSBossFraming::FScene Scene = ShotScene(-10.f, 100.f);
				Scene.ArmM = ShotBaseArmM + ShotNumber("fight.extra_distance") * FBSBossFraming::KneelFightShare;
				ShotFill(Scene, Boss, Boss.Poses.front(), BossM, 0.f);
				FBSBossFraming::Kneel(Scene, {Knee.ChestM, BossM, 0.f});
				const FBSBossFraming::FShot Shot = Rules.Solve(Scene);
				FVector2D Head = FVector2D::ZeroVector, Feet = FVector2D::ZeroVector, Top = FVector2D::ZeroVector;
				FBSBossFraming::Project(Scene, Shot, Scene.Points[0], Head);
				FBSBossFraming::Project(Scene, Shot, {0.f, 0.f, 0.f}, Feet);
				FBSBossFraming::Project(Scene, Shot, {1.9f, 0.f, 0.f}, Top);
				std::printf("  a genoux, %-16s a %.1f m : tete a %+.2f, pieds du heros a %+.2f, heros %.0f %% de l'image, releve %.0f\n", Knee.Boss, static_cast<double>(BossM), Head.Y, Feet.Y, 50.0 * (Top.Y - Feet.Y), static_cast<double>(Shot.TiltDeg));
				BS_TRUE("le héros entier, pieds compris", Feet.Y > -0.97);
				BS_TRUE("la tête du boss dans l'image, sous sa barre", Head.Y < 0.76);
				BS_TRUE("presque pas de relevé", Shot.TiltDeg < 8.f);
			}
		}
	}
	// Un joueur qui regarde trop haut pendant l'étourdissement : l'image redescend sur ses pieds
	for (const float Pitch : {-5.f, 0.f, 5.f, 15.f, 24.f})
	{
		for (const float Free : {100.f, 4.f, 2.5f})
		{
			FBSBossFraming::FScene Scene = ShotScene(Pitch, Free);
			Scene.ArmM = ShotBaseArmM;
			Scene.TallM = 8.f;
			FBSBossFraming::Kneel(Scene, {5.2f, 2.6f, 0.f});
			const FBSBossFraming::FShot Shot = Rules.Solve(Scene);
			FVector2D Feet = FVector2D::ZeroVector;
			FBSBossFraming::Project(Scene, Shot, {0.f, 0.f, 0.f}, Feet);
			std::printf("  regard a %+.0f, place %.1f m : pieds a %+.2f, releve %.0f\n", static_cast<double>(Pitch), static_cast<double>(Free), Feet.Y, static_cast<double>(Shot.TiltDeg));
			BS_TRUE("les pieds restent dans l'image", Feet.Y > -0.95);
		}
	}
	BS_PASS;
}

#endif
