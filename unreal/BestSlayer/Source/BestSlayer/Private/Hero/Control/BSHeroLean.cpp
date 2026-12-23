#include "Hero/Control/BSHeroLean.h"

void FBSHeroLean::Load(const FBSFlatJson& Feedback)
{
	const FString Root = TEXT("crowd_variety.hero_lean");
	bEnabled = Feedback.HasObject(Root) && Feedback.BoolOr(Root + TEXT(".enabled"), true)
		&& Feedback.BoolOr(TEXT("crowd_variety.enabled"), false);
	auto Read = [&Feedback, &Root](const TCHAR* Field, float Default) { return Feedback.NumberOr(FBSFlatJson::Key(Root, FString(Field)), Default); };
	AccelK = Read(TEXT("accel_k"), AccelK);
	AccelSmooth = Read(TEXT("accel_smooth"), AccelSmooth);
	RunPitchDeg = Read(TEXT("run_pitch_deg"), RunPitchDeg);
	RunSpeedMs = Read(TEXT("run_speed"), RunSpeedMs);
	MaxPitchDeg = Read(TEXT("max_pitch_deg"), MaxPitchDeg);
	MaxRollDeg = Read(TEXT("max_roll_deg"), MaxRollDeg);
	RollMult = Read(TEXT("roll_mult"), RollMult);
	Spring = Read(TEXT("spring"), Spring);
	AttackMult = Read(TEXT("attack_mult"), AttackMult);
}

FVector2D FBSHeroLean::TargetDeg(const FVector2D& AccelLocal, float SpeedMs) const
{
	const float K = FMath::RadiansToDegrees(AccelK);
	const float Run = RunPitchDeg * FMath::Clamp(SpeedMs / FMath::Max(RunSpeedMs, 0.1f), 0.f, 1.f);
	const float Pitch = FMath::Clamp(Run + static_cast<float>(AccelLocal.X) * K, -MaxPitchDeg, MaxPitchDeg);
	const float Roll = FMath::Clamp(static_cast<float>(AccelLocal.Y) * K * RollMult, -MaxRollDeg, MaxRollDeg);
	return FVector2D(static_cast<double>(Pitch), static_cast<double>(Roll));
}

void FBSHeroLean::Tick(const FVector& PosM, float YawDeg, bool bDead, bool bAttacking, float Dt)
{
	if (!bEnabled || Dt <= 0.f)
	{
		return;
	}
	const FVector Pos(PosM.X, PosM.Y, 0.0);
	if (!bPrimed || (Pos - LastPos).SizeSquared() > 4.0)
	{
		bPrimed = true;
		LastPos = Pos;
		Velocity = Accel = FVector::ZeroVector;
		WindowS = 0.f;
	}
	WindowS += Dt;
	if (WindowS >= MeasureS)
	{
		// Mesuré sur un pas de simulation au moins : à 144 i/s, un écart de cadence d'une image à l'autre ferait trembler le corps
		const FVector Now = (Pos - LastPos) / static_cast<double>(WindowS);
		const FVector Raw = (Now - Velocity) / static_cast<double>(WindowS);
		LastPos = Pos;
		Velocity = Now;
		Accel += (Raw - Accel) * static_cast<double>(1.f - FMath::Exp(-AccelSmooth * WindowS));
		WindowS = 0.f;
	}

	const double C = static_cast<double>(FMath::Cos(FMath::DegreesToRadians(YawDeg)));
	const double S = static_cast<double>(FMath::Sin(FMath::DegreesToRadians(YawDeg)));
	const FVector2D Local(Accel.X * C + Accel.Y * S, Accel.Y * C - Accel.X * S);
	const float Share = bDead ? 0.f : (bAttacking ? AttackMult : 1.f);
	const FVector2D Want = TargetDeg(Local, static_cast<float>(Velocity.Size())) * static_cast<double>(Share);
	const float W = 1.f - FMath::Exp(-Spring * Dt);
	PitchDeg = FMath::Lerp(PitchDeg, static_cast<float>(Want.X), W);
	RollDeg = FMath::Lerp(RollDeg, static_cast<float>(Want.Y), W);
}
