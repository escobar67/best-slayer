#include "UI/Hud/BSLockMark.h"

namespace
{
	constexpr int32 MarkSteps = 14;
	constexpr float MarkCloseS = 0.16f;
	constexpr float MarkMinPx = 26.f;
	constexpr float MarkMaxPx = 62.f;
	/** Le rythme ouvre moins grand que la prise : on ne les confond pas. */
	constexpr float MarkBeatOpen = 0.55f;
	constexpr float MarkSlipOpen = 0.35f;
	/** Écart d'un mors grand ouvert, en part du rayon. */
	constexpr float MarkSlide = 0.55f;
}

FBSLockMark::FJaw FBSLockMark::Jaw(bool bLong, float R, float Open, float Rim)
{
	// Angles en degrés, 0 à droite, positif vers le bas. Le mors long part du haut et finit en crochet sous la cible.
	const float From = bLong ? -62.f : 118.f;
	const float To = bLong ? 58.f : 196.f;
	const float Side = bLong ? 1.f : -1.f;
	const FVector2D Shift(static_cast<double>(Side * Open * R * MarkSlide), static_cast<double>(-Side * Open * R * 0.12f));
	const float Lean = -Open * 16.f;
	// Rim : la bande s'épaissit et s'allonge d'autant
	const float Ends = FMath::RadiansToDegrees(Rim / FMath::Max(R, 1.f));
	FJaw Out;
	for (int32 I = 0; I <= MarkSteps; ++I)
	{
		const float T = static_cast<float>(I) / static_cast<float>(MarkSteps);
		const float Deg = FMath::Lerp(From - Ends, To + Ends, T) + Lean;
		// Épais au talon, creusé au col, fin à la pointe ; le bout du mors long rentre vers la cible
		const float Neck = 1.f - 0.45f * FMath::Exp(-FMath::Square((T - 0.34f) / 0.1f));
		const float Thick = R * FMath::Lerp(0.2f, 0.055f, T) * Neck;
		const float Hook = bLong ? 0.30f * FMath::Square(FMath::Max(T - 0.62f, 0.f) / 0.38f) : 0.16f * FMath::Square(FMath::Max(T - 0.55f, 0.f) / 0.45f);
		const float Path = R * (1.f - Hook);
		const float A = FMath::DegreesToRadians(Deg);
		const FVector2D Way(static_cast<double>(FMath::Cos(A)), static_cast<double>(FMath::Sin(A)));
		Out.Inner.Add(Way * static_cast<double>(Path - Rim) + Shift);
		Out.Outer.Add(Way * static_cast<double>(Path + Thick + Rim) + Shift);
	}
	return Out;
}

float FBSLockMark::Radius(float HalfPx) { return FMath::Clamp(HalfPx * 0.62f, MarkMinPx, MarkMaxPx); }

float FBSLockMark::Opening(float AgeS, float Grip, bool bCalm)
{
	if (bCalm) { return 0.f; }
	const float Left = 1.f - FMath::Clamp(AgeS / MarkCloseS, 0.f, 1.f);
	// Au départ, la prise se referme ; ensuite, elle ne s'ouvre que si la cible se cache
	const float Loose = AgeS < MarkCloseS ? 0.f : 0.7f * (1.f - FMath::Clamp(Grip, 0.f, 1.f));
	return FMath::Max(Left * Left, Loose);
}

float FBSLockMark::Alpha(float AgeS, float Grip)
{
	const float Seen = AgeS < MarkCloseS ? 1.f : FMath::Clamp(Grip, 0.f, 1.f);
	return FMath::Clamp(AgeS / 0.06f, 0.f, 1.f) * (0.3f + 0.7f * Seen);
}

float FBSLockMark::BeatOpening(float R, float Shown, float Gap, float Slip, bool bCalm)
{
	if (bCalm) { return 0.f; }
	const float Wide = FMath::Clamp(BeatPx / FMath::Max(R * MarkSlide, 1.f), MarkBeatOpen, 1.f);
	return FMath::Clamp(Wide * FMath::Clamp(Shown, 0.f, 1.f) * FMath::Clamp(Gap, 0.f, 1.f) + MarkSlipOpen * FMath::Clamp(Slip, 0.f, 1.f), 0.f, 1.f);
}

FVector2D FBSLockMark::Reach(float R)
{
	FVector2D Out(0.0, 0.0);
	for (const bool bLong : {false, true})
	{
		for (int32 Step = 0; Step <= 4; ++Step)
		{
			const FJaw One = Jaw(bLong, R, static_cast<float>(Step) * 0.25f, RimPx);
			for (int32 I = 0; I < One.Outer.Num(); ++I)
			{
				Out.X = FMath::Max(Out.X, FMath::Max(FMath::Abs(One.Outer[I].X), FMath::Abs(One.Inner[I].X)));
				Out.Y = FMath::Max(Out.Y, FMath::Max(FMath::Abs(One.Outer[I].Y), FMath::Abs(One.Inner[I].Y)));
			}
		}
	}
	return Out;
}
