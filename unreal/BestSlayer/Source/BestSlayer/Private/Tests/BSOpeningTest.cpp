// Essai du premier lancement (Loading/BSOpeningRules), lancé par livrer.ps1 sans pilote automatique. Cloud : run.sh livrable.

#include "BSTestMacros.h"
#include "Loading/BSOpeningRules.h"

namespace BSOpeningTestKit
{
	/** Jeu simulé à 60 images/s : accueil après HomeS, voile de VeilS après « Lancer », puis la partie. Négatif : n'arrive jamais. */
	struct FGame
	{
		float HomeS = 6.f;
		float VeilS = 8.f;
		bool bVeilShows = true;
		bool bBench = true;
		bool bFront = true;
		/** Secondes de partie avant la défaite ; négatif : le héros tient. */
		float FallS = -1.f;
		int32 Launches = 0;
		int32 Finishes = 0;
		FBSOpeningRules Rules;
		float Run(float MaxS = 400.f)
		{
			constexpr float Dt = 1.f / 60.f;
			float Since = -1.f;
			float Judged = 3.f; // l'accueil d'avant a pu laisser un reste : seul compte ce qui est jugé en partie
			float T = 0.f;
			for (; T < MaxS && Finishes == 0; T += Dt)
			{
				FBSOpeningRules::FNow Now;
				Now.bFront = bFront;
				Now.bBench = bBench;
				Now.bHome = Launches == 0 && HomeS >= 0.f && T >= HomeS;
				Now.bVeil = Launches > 0 && bVeilShows && (VeilS < 0.f || Since < VeilS);
				// Fenêtre sans la main : la pause s'ouvre par-dessus la partie
				Now.bMatch = Launches > 0 && bVeilShows && !Now.bVeil;
				Now.bOver = Now.bMatch && FallS >= 0.f && Since >= VeilS + FallS;
				Now.bMenu = Now.bHome || !bFront || Now.bOver;
				Judged += Now.bMatch && !Now.bMenu ? Dt : 0.f;
				Now.JudgedS = Judged;
				Now.Wave = Now.bMatch ? 1 : 0;
				const EBSOpeningAct Act = Rules.Update(Now, Dt);
				Launches += Act == EBSOpeningAct::Launch ? 1 : 0;
				Finishes += Act == EBSOpeningAct::Finish ? 1 : 0;
				if (Launches > 0) { Since += Dt; }
			}
			return T;
		}
	};
}

BS_TEST(FBSOpeningGoodTest, "BestSlayer.Livrable.Opening.Good")
{
	BSOpeningTestKit::FGame Game;
	const float Took = Game.Run();
	BS_TRUE("un seul « Lancer », une seule fin", Game.Launches == 1 && Game.Finishes == 1);
	BS_TRUE("accueil, voile et partie vus dans l'ordre", Game.Rules.HomeS > 0.f && Game.Rules.VeilS > Game.Rules.HomeS && Game.Rules.ArriveS > Game.Rules.VeilS + 7.f);
	BS_TRUE("le gardien n'est crédité que de la partie", Game.Rules.JudgedS > 20.f && Game.Rules.JudgedS < 26.f);
	BS_TRUE("vert", Game.Rules.Verdict() == TEXT("verte") && Game.Rules.Wave == 1);
	BS_TRUE("moins d'une minute", Took < 60.f);
	BS_PASS;
}

BS_TEST(FBSOpeningBadTest, "BestSlayer.Livrable.Opening.Bad")
{
	using BSOpeningTestKit::FGame;
	{
		FGame Game;
		Game.HomeS = -1.f;
		Game.Run();
		BS_TRUE("pas d'accueil : rouge, sans lancer", Game.Rules.Verdict() == TEXT("rouge") && Game.Launches == 0 && Game.Rules.Why().Contains(TEXT("accueil")));
	}
	{
		FGame Game;
		Game.bVeilShows = false;
		Game.Run();
		BS_TRUE("pas de voile : rouge", Game.Rules.Verdict() == TEXT("rouge") && Game.Rules.Why().Contains(TEXT("Lancer")));
	}
	{
		FGame Game;
		Game.VeilS = -1.f;
		const float Took = Game.Run();
		BS_TRUE("voile jamais levé : rouge", Game.Rules.Verdict() == TEXT("rouge") && Game.Rules.Why().Contains(TEXT("levé")));
		BS_TRUE("et l'essai finit de lui-même", Took < 200.f);
	}
	{
		FGame Game;
		Game.bFront = false;
		Game.Run();
		BS_TRUE("fenêtre jamais au premier plan : c'est l'essai qui est incomplet, pas le jeu", Game.Rules.ArriveS > 0.f && Game.Rules.Verdict() == TEXT("à regarder") && Game.Rules.Why().Contains(TEXT("main")));
	}
	{
		FGame Game;
		Game.FallS = 12.f;
		Game.Run();
		BS_TRUE("défaite après 12 s : l'essai a tout vu, vert", Game.Finishes == 1 && Game.Rules.Verdict() == TEXT("verte"));
	}
	{
		FGame Game;
		Game.FallS = 3.f;
		Game.Run();
		BS_TRUE("défaite après 3 s : trop court pour juger, pas rouge", Game.Rules.Verdict() == TEXT("à regarder"));
	}
	{
		FGame Game;
		Game.bBench = false;
		Game.Run();
		BS_TRUE("banc muet : à regarder", Game.Rules.Verdict() == TEXT("à regarder") && Game.Rules.Why().Contains(TEXT("banc")));
	}
	BS_PASS;
}
