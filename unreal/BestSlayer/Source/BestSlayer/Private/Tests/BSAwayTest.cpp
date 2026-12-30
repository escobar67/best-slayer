// Fenêtre quittée, manette coupée (Core/BSAwayRules). Cloud : run.sh livrable.

#include "BSTestMacros.h"
#include "Core/BSAwayRules.h"

namespace BSAwayTestKit
{
	FBSAwayRules::FNow Fight(bool bPad, bool bOnline = false)
	{
		FBSAwayRules::FNow Now;
		Now.bPadThere = bPad;
		Now.bOnPad = bPad;
		Now.bOnline = bOnline;
		Now.bFighting = true;
		return Now;
	}
}

BS_TEST(FBSAwaySoloTest, "BestSlayer.Livrable.Absence.Solo")
{
	using namespace BSAwayTestKit;
	FBSAwayRules Rules;
	FBSAwayRules::FNow Now = Fight(false);
	BS_TRUE("rien tant qu'il joue", Rules.Update(Now) == EBSAwayAct::Nothing);
	Now.bFront = false;
	BS_TRUE("fenêtre quittée : pause", Rules.Update(Now) == EBSAwayAct::Pause && Rules.Why() == EBSAwayWhy::Window);
	BS_TRUE("une seule fois", Rules.Update(Now) == EBSAwayAct::Nothing);
	Now.bFront = true;
	Rules.Update(Now);
	Now.bFront = false;
	Now.bVeiled = true;
	BS_TRUE("sous le chargement : on attend l'image", Rules.Update(Now) == EBSAwayAct::Nothing);
	Now.bVeiled = false;
	BS_TRUE("l'image arrive, il n'est toujours pas là", Rules.Update(Now) == EBSAwayAct::Pause);

	Now = Fight(true);
	Rules.Update(Now);
	Now.bPadThere = false;
	BS_TRUE("manette coupée : pause", Rules.Update(Now) == EBSAwayAct::Pause && Rules.Why() == EBSAwayWhy::Pad);
	BS_TRUE("reprise à la souris : la pause ne revient pas", Rules.Update(Now) == EBSAwayAct::Nothing);
	Now.bOnPad = false;
	Now.bPadThere = true;
	Rules.Update(Now);
	Now.bPadThere = false;
	BS_TRUE("au clavier, une manette posée qui s'éteint n'arrête rien", Rules.Update(Now) == EBSAwayAct::Nothing);
	Now = Fight(false);
	Now.bOnPad = true;
	BS_TRUE("jamais eu de manette : rien", FBSAwayRules().Update(Now) == EBSAwayAct::Nothing);
	BS_TRUE("la pause dit pourquoi", !FBSAwayRules::PauseText(EBSAwayWhy::Pad).IsEmpty() && !FBSAwayRules::PauseText(EBSAwayWhy::Window).IsEmpty());
	BS_PASS;
}

BS_TEST(FBSAwayCardsTest, "BestSlayer.Livrable.Absence.MenuOuvert")
{
	using namespace BSAwayTestKit;
	FBSAwayRules Rules;
	FBSAwayRules::FNow Now = Fight(false);
	Now.bFighting = false;
	Now.bFront = false;
	BS_TRUE("déjà arrêtée : rien", Rules.Update(Now) == EBSAwayAct::Nothing);
	Now.bFighting = true;
	BS_TRUE("le jeu repart sans lui : pause", Rules.Update(Now) == EBSAwayAct::Pause);
	BS_PASS;
}

BS_TEST(FBSAwayOnlineTest, "BestSlayer.Livrable.Absence.EnLigne")
{
	using namespace BSAwayTestKit;
	FBSAwayRules Rules;
	FBSAwayRules::FNow Now = Fight(true, true);
	Rules.Update(Now);
	Now.bFront = false;
	EBSAwayAct Act = Rules.Update(Now);
	BS_TRUE("fenêtre quittée : touches lâchées, sans pause", Act == EBSAwayAct::Release && FBSAwayRules::OnlineText(Act, Rules.Why()).IsEmpty());
	Now.bFront = true;
	Rules.Update(Now);
	Now.bPadThere = false;
	Act = Rules.Update(Now);
	BS_TRUE("manette coupée : touches lâchées et message", Act == EBSAwayAct::Release && !FBSAwayRules::OnlineText(Act, Rules.Why()).IsEmpty());
	Now.bPadThere = true;
	Act = Rules.Update(Now);
	BS_TRUE("manette revenue : on le dit", Act == EBSAwayAct::PadBack && !FBSAwayRules::OnlineText(Act, Rules.Why()).IsEmpty());
	BS_TRUE("une fois", Rules.Update(Now) == EBSAwayAct::Nothing);
	BS_PASS;
}
