#include "Vfx/BSAaaUltHush.h"

void FBSUltHush::Begin(float InWindupS)
{
	Phase = EPhase::Windup;
	Clock = 0.f;
	From = Now;
	WindupS = FMath::Max(InWindupS, 0.05f);
}

void FBSUltHush::Strike()
{
	Phase = EPhase::Hold;
	Clock = 0.f;
	Now = 1.f;
}

void FBSUltHush::Cancel()
{
	if (Phase == EPhase::Rest) { return; }
	Phase = EPhase::Fade;
	Clock = 0.f;
	From = Now;
}

void FBSUltHush::Step(float Dt)
{
	if (Phase == EPhase::Rest) { return; }
	Clock += Dt;
	const auto Smooth = [](float U) { const float K = FMath::Clamp(U, 0.f, 1.f); return K * K * (3.f - 2.f * K); };
	switch (Phase)
	{
	case EPhase::Windup:
		Now = FMath::Lerp(From, 1.f, Smooth(Clock / WindupS));
		if (Clock > WindupS + LostS) { Cancel(); }
		break;
	case EPhase::Hold:
		if (Clock > HoldS) { Cancel(); }
		break;
	default:
		Now = From * (1.f - Smooth(Clock / FMath::Max(FadeS, 0.05f)));
		if (Clock >= FadeS)
		{
			Now = 0.f;
			Phase = EPhase::Rest;
		}
		break;
	}
}
