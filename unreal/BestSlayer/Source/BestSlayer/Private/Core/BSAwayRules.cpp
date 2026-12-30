#include "Core/BSAwayRules.h"
#include "Core/BSLangue.h"

EBSAwayAct FBSAwayRules::Update(const FNow& Now)
{
	const bool bBack = bPadLost && Now.bPadThere;
	if (bPadWas && !Now.bPadThere && Now.bOnPad) { bPadLost = true; bServed = false; }
	// Manette revenue, ou joueur passé au clavier : il tient de nouveau sa partie
	else if (Now.bPadThere || !Now.bOnPad) { bPadLost = false; }
	bPadWas = Now.bPadThere;

	const EBSAwayWhy Seen = bPadLost ? EBSAwayWhy::Pad : (Now.bFront ? EBSAwayWhy::Nothing : EBSAwayWhy::Window);
	if (Seen == EBSAwayWhy::Nothing)
	{
		bServed = false;
		return bBack && Now.bOnline && Now.bFighting ? EBSAwayAct::PadBack : EBSAwayAct::Nothing;
	}
	if (bServed || !Now.bFighting || (Now.bVeiled && !Now.bOnline)) { return EBSAwayAct::Nothing; }
	bServed = true;
	Reason = Seen;
	return Now.bOnline ? EBSAwayAct::Release : EBSAwayAct::Pause;
}

FString FBSAwayRules::PauseText(EBSAwayWhy Why)
{
	if (Why == EBSAwayWhy::Pad) { return BS_TR("Ta manette s'est coupée : la partie t'attend."); }
	if (Why == EBSAwayWhy::Window) { return BS_TR("Tu as quitté la fenêtre : la partie t'attend."); }
	return FString();
}

FString FBSAwayRules::OnlineText(EBSAwayAct Act, EBSAwayWhy Why)
{
	if (Act == EBSAwayAct::PadBack) { return BS_TR("Manette retrouvée"); }
	return Act == EBSAwayAct::Release && Why == EBSAwayWhy::Pad ? BS_TR("Manette coupée : joue au clavier") : FString();
}
