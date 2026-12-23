#include "Hub/BSHubMoves.h"

TArray<FString> FBSHubMoves::Read(const FString& Tag, bool bReturnCut, float Now)
{
	TArray<FString> Out;
	const bool bRush = Tag == FString(TEXT("dash_attack"));
	const bool bSwing = Tag == FString(TEXT("combo")) || Tag == FString(TEXT("finisher")) || Tag == FString(TEXT("moulinet"));
	if (bReturnCut && (bRush || bSwing))
	{
		Out.Add(FString(bRush ? TEXT("return_dash") : TEXT("return_cut")));
	}
	if (bRush || Tag == FString(TEXT("plunge")))
	{
		Opener = bRush ? EOpener::Dash : EOpener::Plunge;
		OpenedAt = Now;
	}
	else if (bSwing)
	{
		if (Now - OpenedAt <= LinkS)
		{
			if (Opener == EOpener::Dash)
			{
				Out.Add(FString(TEXT("dash")));
			}
			else if (Opener == EOpener::Plunge && Tag == FString(TEXT("finisher")))
			{
				Out.Add(FString(TEXT("plunge_finisher")));
			}
		}
		Opener = EOpener::None;
	}
	return Out;
}
