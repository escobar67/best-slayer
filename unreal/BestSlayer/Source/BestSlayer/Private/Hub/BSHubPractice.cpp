#include "Hub/BSHubPractice.h"

FBSHubPractice::EBeat FBSHubPractice::Tick(float Dt, bool bNear, bool bGuarding)
{
	if (!bNear)
	{
		// Le héros s'éloigne : l'élan retombe, la prochaine onde lui laisse le temps de revenir
		bWinding = false;
		Left = FirstS;
		return EBeat::None;
	}
	Left -= Dt;
	if (Left > 0.f)
	{
		return EBeat::None;
	}
	if (!bWinding)
	{
		bWinding = true;
		Left = WindupS;
		return EBeat::Windup;
	}
	bWinding = false;
	Left = PeriodS - WindupS;
	return bGuarding ? EBeat::Blocked : EBeat::Missed;
}
