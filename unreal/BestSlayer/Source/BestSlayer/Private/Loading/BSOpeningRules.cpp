#include "Loading/BSOpeningRules.h"

void FBSOpeningRules::Enter(EBSOpeningStep Next)
{
	Step = Next;
	InStep = 0.f;
	Shown = 0.f;
}

EBSOpeningAct FBSOpeningRules::Update(const FNow& Now, float Dt)
{
	if (Step == EBSOpeningStep::Done) { return EBSOpeningAct::Nothing; }
	Total += Dt;
	InStep += Dt;
	bBench = bBench || Now.bBench;
	bLostFront = bLostFront || !Now.bFront;
	float Max = HomeMaxS;
	switch (Step)
	{
	case EBSOpeningStep::Home:
		if (Now.bHome && HomeS < 0.f) { HomeS = Total; }
		// Le voile d'ouverture doit être levé : l'accueil se voit, comme pour le joueur
		Shown = Now.bHome && !Now.bVeil ? Shown + Dt : 0.f;
		if (Shown >= HomeShownS)
		{
			Enter(EBSOpeningStep::Veil);
			return EBSOpeningAct::Launch;
		}
		break;
	case EBSOpeningStep::Veil:
		Max = VeilMaxS;
		if (Now.bVeil)
		{
			VeilS = Total;
			Enter(EBSOpeningStep::Arrive);
		}
		break;
	case EBSOpeningStep::Arrive:
		Max = ArriveMaxS;
		if (Now.bMatch && !Now.bVeil)
		{
			ArriveS = Total;
			JudgedBefore = Now.JudgedS;
			Enter(EBSOpeningStep::Play);
		}
		break;
	default:
		Max = PlayMaxS;
		Wave = FMath::Max(Wave, Now.Wave);
		JudgedS = Now.JudgedS - JudgedBefore;
		Shown += Now.bMatch && !Now.bVeil && !Now.bMenu ? Dt : 0.f;
		if (Shown >= PlayS || (Now.bMatch && Now.bOver))
		{
			Enter(EBSOpeningStep::Done);
			return EBSOpeningAct::Finish;
		}
		break;
	}
	if (InStep > Max)
	{
		Missed = Step;
		Enter(EBSOpeningStep::Done);
		return EBSOpeningAct::Finish;
	}
	return EBSOpeningAct::Nothing;
}

FString FBSOpeningRules::Verdict() const
{
	// Une fenêtre sans la main met le jeu en pause : c'est l'essai qui est raté, pas le jeu
	const bool bPaused = Missed == EBSOpeningStep::Play && bLostFront;
	if (Step != EBSOpeningStep::Done || (Missed != EBSOpeningStep::Done && !bPaused)) { return TEXT("rouge"); }
	return bPaused || !bBench || JudgedS < JudgedWantedS ? TEXT("à regarder") : TEXT("verte");
}

FString FBSOpeningRules::Why() const
{
	if (Missed == EBSOpeningStep::Home) { return TEXT("l'accueil ne s'est pas ouvert"); }
	if (Missed == EBSOpeningStep::Veil) { return TEXT("« Lancer » n'a pas posé le voile de chargement"); }
	if (Missed == EBSOpeningStep::Arrive) { return TEXT("le voile ne s'est jamais levé sur la partie"); }
	if (Step != EBSOpeningStep::Done) { return TEXT("essai interrompu"); }
	if (bLostFront && (Missed == EBSOpeningStep::Play || JudgedS < JudgedWantedS)) { return TEXT("la fenêtre n'avait pas la main : partie en pause, gardien de cadence pas jugé"); }
	if (Missed == EBSOpeningStep::Play) { return TEXT("la partie s'est arrêtée sous un menu"); }
	if (!bBench) { return TEXT("le banc d'essai n'a rien mesuré : image de départ sans rayons"); }
	if (JudgedS < JudgedWantedS) { return TEXT("le gardien de cadence n'a presque rien jugé"); }
	return TEXT("accueil, banc d'essai, voile, partie et gardien de cadence exercés");
}
