#include "Core/BSFrameGuard.h"

namespace BSFrameGuardDetail
{
	/** Cadence tenue, à la marge de mesure près. */
	constexpr float Settled = 1.04f;
}

void FBSFrameGuard::FTuning::Load(const FBSFlatJson& Json)
{
	const auto Read = [&Json](const TCHAR* Name, float& Value) { Value = Json.NumberOr(FString(TEXT("gardien.")) + Name, Value); };
	Read(TEXT("depassement"), Over);
	Read(TEXT("mesure_s"), MeasureS);
	Read(TEXT("repos_s"), RestS);
	Read(TEXT("pas"), Step);
	Read(TEXT("plancher"), Floor);
	Read(TEXT("remontee_s"), RiseS);
	Read(TEXT("gain_min"), MinGain);
	Read(TEXT("pause_processeur_s"), CpuPauseS);
	Step = FMath::Clamp(Step, 0.02f, 0.3f);
	Floor = FMath::Clamp(Floor, 0.4f, 1.f);
}

void FBSFrameGuard::Reset()
{
	const FTuning Kept = Tuning;
	*this = FBSFrameGuard();
	Tuning = Kept;
}

void FBSFrameGuard::Restart(float InRest)
{
	Rest = InRest;
	Sum = 0.f;
	Frames = 0;
}

float FBSFrameGuard::Update(float RealDt, float BudgetS, bool bCounts)
{
	// Une image d'un quart de seconde est un chargement ou une fenêtre qu'on déplace, pas une cadence
	if (!bCounts || RealDt <= 0.f || RealDt > 0.25f || BudgetS <= 0.f)
	{
		Restart(Tuning.RestS);
		return Share;
	}
	SinceRise += RealDt;
	if (Pause > 0.f)
	{
		Pause -= RealDt;
		return Share;
	}
	if (Rest > 0.f)
	{
		Rest -= RealDt;
		return Share;
	}
	Sum += RealDt;
	++Frames;
	if (Sum >= Tuning.MeasureS)
	{
		const float Span = Sum;
		const float Mean = Sum / static_cast<float>(Frames);
		Restart(0.f);
		Judge(Mean, BudgetS, Span);
	}
	return Share;
}

void FBSFrameGuard::Judge(float Mean, float BudgetS, float Span)
{
	using BSFrameGuardDetail::Settled;
	if (RiseWait <= 0.f) { RiseWait = Tuning.RiseS; }
	// Une chute commencée se termine à la cadence voulue, pas juste sous le seuil qui l'a déclenchée ; une remontée se juge pareil
	const bool bJustRose = SinceRise < 2.f * (Tuning.MeasureS + Tuning.RestS);
	if (Mean <= BudgetS * (StartMean > 0.f || bJustRose ? Settled : Tuning.Over))
	{
		StartMean = 0.f;
		FloorS = FMath::Max(FloorS - Span, 0.f);
		Calm = Mean <= BudgetS * Settled ? Calm + Span : 0.f;
		if (Share < 1.f && Calm >= RiseWait)
		{
			BeforeRise = Share;
			Share = FMath::Min(Share + Tuning.Step, 1.f);
			Calm = 0.f;
			SinceRise = 0.f;
			Restart(Tuning.RestS);
		}
		return;
	}
	Calm = 0.f;
	if (bJustRose)
	{
		// Remontée ratée : retour au cran d'avant, et la prochaine attend deux fois plus. L'image ne respire pas en boucle
		RiseWait = FMath::Min(RiseWait * 2.f, 120.f);
		SinceRise = 1000.f;
		Share = BeforeRise;
		Restart(Tuning.RestS);
		return;
	}
	if (StartMean <= 0.f)
	{
		StartMean = Mean;
		StartShare = Share;
	}
	if (Share > Tuning.Floor + 0.001f)
	{
		// Le coût suit la surface, donc le carré de la finesse. Synchronisée à l'écran, l'image saute de 16 à 33 ms sans milieu :
		// on ne juge l'effet d'une baisse qu'au plancher
		const float Need = Share * (1.f - FMath::Sqrt(0.97f * BudgetS / Mean));
		Share = FMath::Max(Share - FMath::Clamp(Need, Tuning.Step, 3.f * Tuning.Step), Tuning.Floor);
		Restart(Tuning.RestS);
		return;
	}
	if (StartShare > Tuning.Floor + 0.001f && Mean > StartMean * (1.f - Tuning.MinGain))
	{
		Share = StartShare;
		Pause = Tuning.CpuPauseS;
		StartMean = 0.f;
		FloorS = 0.f;
		return;
	}
	FloorS += Span;
}
