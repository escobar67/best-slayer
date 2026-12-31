// Image choisie d'après le PC, et gardien de la cadence (Core/BSMachineProfile, BSFrameGuard). Cloud : run.sh livrable.

#include "BSTestMacros.h"
#include "Core/BSFrameGuard.h"
#include "Core/BSMachineProfile.h"

#if defined(BS_CLOUD_TESTS)
#include "BSLivrableFixture.h"
#include <cstdio>

namespace BSMachineTestKit
{
	FBSFlatJson Table()
	{
		FBSFlatJson J;
		for (const auto& E : BSLivrableFixture::Machine) { if (E.Text != nullptr) { J.AddText(E.Key, E.Text); } else { J.AddNumber(E.Key, E.Number); } }
		return J;
	}

	FBSMachineReading Pc(float Gpu, int32 Lines, bool bRays, float Cpu = 200.f)
	{
		FBSMachineReading M;
		M.Gpu = Gpu;
		M.Cpu = Cpu;
		M.ScreenLines = Lines;
		M.bRays = bRays;
		return M;
	}

	/** Partie simulée : la carte met GpuMs à pleine finesse (coût = surface), le processeur CpuMs, l'écran bat à 60 Hz si bSync. */
	struct FPlay
	{
		FBSFrameGuard Guard;
		float Worst = 0.f;
		int32 Changes = 0;
		float SlowS = 0.f;
		void Run(float Seconds, float GpuMs, float CpuMs, bool bSync)
		{
			SlowS = 0.f;
			for (float T = 0.f; T < Seconds;)
			{
				const float Share = Guard.GetShare();
				float Ms = FMath::Max(GpuMs * (0.25f + 0.75f * Share * Share), CpuMs);
				if (bSync) { Ms = static_cast<float>(FMath::CeilToInt(Ms / 16.6667f)) * 16.6667f; }
				if (Ms > 18.f) { SlowS += Ms / 1000.f; }
				Changes += Guard.Update(Ms / 1000.f, 1.f / 60.f, true) != Share ? 1 : 0;
				T += Ms / 1000.f;
				Worst = Ms;
			}
		}
	};
}

BS_TEST(FBSMachineTierTest, "BestSlayer.Livrable.Machine.Tiers")
{
	using namespace BSMachineTestKit;
	FBSMachineRules Rules;
	TArray<FString> Errors;
	BS_TRUE("profils_machine.json se lit", Rules.Load(Table(), Errors) && Errors.Num() == 0);
	FBSGameSettings S;
	S.Fov = 95.0;
	Rules.Apply(S, EBSImageProfile::Machine, Pc(20.f, 1080, false));
	BS_TRUE("vieux portable : qualité basse, finesse réduite, aucun rayon", S.Quality == 0 && S.RenderScale < 0.8 && !S.bHardwareRays);
	BS_NEAR("le champ de vision du joueur ne bouge pas", static_cast<float>(S.Fov), 95.f, 1e-4f);
	// Indices relevés sur de vraies cartes (source dans profils_machine.json)
	Rules.Apply(S, EBSImageProfile::Machine, Pc(475.f, 1440, true));
	BS_TRUE("RTX 3070 (475) : belle image à 60, sans rayons matériels", S.Quality == 2 && !S.bHardwareRays && S.RenderScale > 0.99 && S.RenderLines == 1080);
	Rules.Apply(S, EBSImageProfile::Machine, Pc(450.f, 1440, true));
	BS_TRUE("RX 6800 XT mal notée (450) : un cran trop bas, jamais trop haut", S.Quality == 2 && !S.bHardwareRays);
	Rules.Apply(S, EBSImageProfile::Machine, Pc(595.f, 2160, true));
	BS_TRUE("RTX 3070 bien notée (595) : rayons, mais pas 1440 lignes", S.Quality == 3 && S.bHardwareRays && S.RenderLines == 1080);
	Rules.Apply(S, EBSImageProfile::Machine, Pc(595.f, 1080, false));
	BS_FALSE("carte forte sans rayons matériels : jamais demandés", S.bHardwareRays);
	Rules.Apply(S, EBSImageProfile::Machine, Pc(875.f, 2160, true));
	BS_EQ("RX 6800 XT (875), écran 4K : 3D en 1440 lignes puis agrandie", S.RenderLines, 1440);
	Rules.Apply(S, EBSImageProfile::Machine, Pc(-1.f, 1080, true));
	BS_TRUE("banc d'essai raté : valeur sûre, sans rayons", S.Quality == 2 && !S.bHardwareRays);
	Rules.Apply(S, EBSImageProfile::Machine, Pc(475.f, 1080, true, 30.f));
	BS_TRUE("processeur faible : ombres et effets un cran plus bas", S.Shadows == 1 && S.Effects == 1);

	for (const float Gpu : {10.f, 100.f, 300.f, 475.f, 595.f, 875.f})
	{
		FBSGameSettings Sixty;
		FBSGameSettings Auto;
		Rules.Apply(Sixty, EBSImageProfile::Sixty, Pc(Gpu, 2160, true));
		Rules.Apply(Auto, EBSImageProfile::Machine, Pc(Gpu, 2160, true));
		BS_TRUE("60 images/s : jamais de rayons matériels, jamais plus lourd que la machine", !Sixty.bHardwareRays && Sixty.Quality <= Auto.Quality && Sixty.RenderLines <= 1080);
	}
	Rules.Apply(S, EBSImageProfile::Beauty, Pc(300.f, 1440, true));
	BS_TRUE("beauté : le joueur le demande, il l'a", S.Quality == 3 && S.bHardwareRays && S.RenderLines == 1440);
	const FBSGameSettings Mine = S;
	Rules.Apply(S, EBSImageProfile::Custom, Pc(10.f, 1080, false));
	BS_TRUE("personnalisé : rien ne bouge", BSMachine::SameImage(S, Mine) && S.Profile == EBSImageProfile::Custom);

	// La vraie partie dément le banc : chaque cran allège, jusqu'au bout, sans remonter
	Rules.Apply(S, EBSImageProfile::Beauty, Pc(900.f, 2160, true));
	int32 Steps = 0;
	int32 Last = S.Quality;
	while (Steps < 20 && Rules.StepDown(S)) { ++Steps; BS_TRUE("jamais plus haut", S.Quality <= Last); Last = S.Quality; }
	BS_TRUE("fini au plus léger", Steps >= 3 && Steps < 10 && S.Quality == 0 && !S.bHardwareRays);
	BS_PASS;
}

BS_TEST(FBSMachineWindowTest, "BestSlayer.Livrable.Machine.Window")
{
	const TArray<int32> On1080 = BSMachine::WindowLines(1080);
	BS_TRUE("écran 1080p : jamais une fenêtre plus grande que lui", On1080.Num() == 3 && On1080[0] == 0 && On1080[2] == 900);
	BS_EQ("16/9", BSMachine::WidthFor(720, 1920, 1080), 1280);
	BS_EQ("écran large : proportions gardées", BSMachine::WidthFor(720, 3440, 1440), 1720);
	BS_EQ("écran inconnu : 16/9", BSMachine::WidthFor(900, 0, 0), 1600);
	BS_PASS;
}

BS_TEST(FBSMachineTargetTest, "BestSlayer.Livrable.Machine.Target")
{
	using namespace BSMachineTestKit;
	BS_NEAR("réglages de départ : 60", BSMachine::TargetFps(0, false, 144), 60.f, 1e-4f);
	BS_NEAR("limite du joueur plus basse", BSMachine::TargetFps(30, false, 144), 30.f, 1e-4f);
	BS_NEAR("limite plus haute : 60 suffisent", BSMachine::TargetFps(120, true, 144), 60.f, 1e-4f);
	BS_NEAR("écran 50 Hz synchronisé : 50", BSMachine::TargetFps(0, true, 50), 50.f, 1e-4f);
	BS_NEAR("écran 50 Hz sans synchro : 60", BSMachine::TargetFps(0, false, 50), 60.f, 1e-4f);
	BS_NEAR("fréquence inconnue", BSMachine::TargetFps(0, true, 0), 60.f, 1e-4f);
	BS_NEAR("« par défaut » n'est pas 1 image/s", BSMachine::TargetFps(0, true, 1), 60.f, 1e-4f);

	// Portable à 50 Hz synchronisé, carte à l'aise : à 60 visés, chaque image semblerait en retard et la finesse fondrait
	for (const int32 Hz : {30, 50, 48})
	{
		FBSFrameGuard Guard;
		Guard.Tuning.Load(Table());
		const float Shown = 1.f / static_cast<float>(Hz);
		for (int32 I = 0; I < Hz * 60; ++I) { Guard.Update(Shown, 1.f / BSMachine::TargetFps(0, true, Hz), true); }
		BS_NEAR("écran lent tenu : finesse entière", Guard.GetShare(), 1.f, 1e-4f);
		BS_NEAR("et la qualité n'est pas accusée", Guard.GetFloorS(), 0.f, 1e-4f);
	}
	BS_PASS;
}

BS_TEST(FBSFrameRateTest, "BestSlayer.Livrable.Machine.Compteur")
{
	FBSFrameRate Rate;
	for (int32 I = 0; I < 10; ++I) { Rate.Add(1.f / 60.f); }
	BS_EQ("rien avant une demi-seconde", Rate.GetFps(), 0);
	for (int32 I = 0; I < 60; ++I) { Rate.Add(1.f / 60.f); }
	BS_EQ("60 images par seconde", Rate.GetFps(), 60);
	Rate.Add(4.f);
	BS_EQ("un chargement ne fait pas tomber le chiffre", Rate.GetFps(), 60);
	for (int32 I = 0; I < 20; ++I) { Rate.Add(1.f / 30.f); }
	BS_EQ("puis suit la vraie cadence", Rate.GetFps(), 30);
	BS_PASS;
}

BS_TEST(FBSFrameGuardTest, "BestSlayer.Livrable.Machine.Guard")
{
	using namespace BSMachineTestKit;
	const auto Fresh = []() { FPlay P; P.Guard.Tuning.Load(Table()); return P; };

	FPlay Calm = Fresh();
	Calm.Run(60.f, 14.f, 8.f, true);
	BS_EQ("cadence tenue : rien ne bouge", Calm.Changes, 0);

	for (const bool bSync : {false, true})
	{
		FPlay Heavy = Fresh();
		Heavy.Run(10.f, 24.f, 8.f, bSync);
		Heavy.Run(30.f, 24.f, 8.f, bSync);
		BS_TRUE("carte débordée (24 ms) : 60 images/s retrouvées", Heavy.Worst < 18.f);
		BS_TRUE("sans tomber au plancher", Heavy.Guard.GetShare() > 0.61f);
		BS_FALSE("ce n'est pas le processeur", Heavy.Guard.IsCpuBound());
		std::printf("        24 ms %s : finesse %.0f %%, %.1f s sous la cadence sur 30, sans gardien 30\n", bSync ? "synchronisé" : "libre", Heavy.Guard.GetShare() * 100.f, Heavy.SlowS);
		BS_TRUE("les essais de remontée restent rares", Heavy.SlowS < 6.f);
	}

	FPlay Rest = Fresh();
	Rest.Run(20.f, 26.f, 8.f, false);
	const float Low = Rest.Guard.GetShare();
	Rest.Run(120.f, 11.f, 8.f, false);
	BS_TRUE("vague finie : la finesse revient en entier", Low < 0.95f && Rest.Guard.GetShare() > 0.99f);

	FPlay Cpu = Fresh();
	Cpu.Run(12.f, 9.f, 25.f, false);
	BS_TRUE("processeur seul en cause : finesse rendue, gardien muet", Cpu.Guard.GetShare() > 0.99f && Cpu.Guard.IsCpuBound());
	BS_NEAR("et la qualité n'est pas accusée", Cpu.Guard.GetFloorS(), 0.f, 1e-4f);

	FPlay TooMuch = Fresh();
	TooMuch.Run(40.f, 70.f, 8.f, false);
	BS_TRUE("même au plancher, trop lourd : la qualité est en cause", TooMuch.Guard.GetFloorS() > 20.f);

	FBSFrameGuard Menu;
	for (int32 I = 0; I < 2000; ++I) { Menu.Update(0.05f, 1.f / 60.f, false); }
	BS_NEAR("menus et chargements ne comptent pas", Menu.GetShare(), 1.f, 1e-4f);
	for (int32 I = 0; I < 200; ++I) { Menu.Update(I % 20 == 0 ? 0.6f : 1.f / 60.f, 1.f / 60.f, true); }
	BS_NEAR("un à-coup isolé non plus", Menu.GetShare(), 1.f, 1e-4f);
	BS_PASS;
}
#endif
