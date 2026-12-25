#include "Enemies/BSSurvivorExit.h"

#include "Hero/Common/BSFlatJson.h"

FBSExitTuning FBSExitTuning::Load(const FBSFlatJson& Bosses, const FString& BossId, bool bShort)
{
	FBSExitTuning Out;
	const FString Head = BossId + TEXT(".retreat.");
	const FString Name = Bosses.TextOr(Head + TEXT("style"), FString());
	Out.Style = Name == TEXT("flee") ? EBSExitStyle::Flee : Name == TEXT("blast") ? EBSExitStyle::Blast
		: Name == TEXT("magnet") ? EBSExitStyle::Magnet : Name == TEXT("rift") ? EBSExitStyle::Rift : EBSExitStyle::None;
	const auto Read = [&Bosses, &Head, bShort](const TCHAR* Key, float Default)
	{
		const float Whole = Bosses.NumberOr(Head + Key, Default);
		return bShort ? Bosses.NumberOr(Head + TEXT("short.") + Key, Whole) : Whole;
	};
	Out.StartS = FMath::Max(Read(TEXT("start_s"), 0.f), 0.f);
	Out.SpreadS = FMath::Max(Read(TEXT("spread_s"), 0.f), 0.f);
	Out.MoveS = FMath::Max(Read(TEXT("move_s"), 1.f), 0.1f);
	Out.SpeedMS = Read(TEXT("speed_ms"), 8.f);
	Out.LiftM = Read(TEXT("lift_m"), 0.f);
	return Out;
}

FBSSurvivorExit FBSSurvivorExit::Plan(const FBSExitTuning& Tuning, const FVector& Feet, const FVector& Centre, float Rank)
{
	FBSSurvivorExit Out;
	Out.Style = Tuning.Style;
	Out.From = Feet;
	Out.Heart = Centre;
	const FVector Gap(Feet.X - Centre.X, Feet.Y - Centre.Y, 0.0);
	Out.Away = Gap.Size() > 1.0 ? Gap.GetSafeNormal() : FVector(1, 0, 0);
	Out.StartS = Tuning.StartS + Tuning.SpreadS * FMath::Clamp(Rank, 0.f, 1.f);
	Out.MoveS = Tuning.MoveS;
	Out.SpeedCm = Tuning.SpeedMS * 100.f;
	Out.LiftCm = Tuning.LiftM * 100.f;
	return Out;
}

FVector FBSSurvivorExit::Run(float T) const
{
	if (Style != EBSExitStyle::Flee || T < StartS)
	{
		return FVector::ZeroVector;
	}
	// Il démarre en trébuchant : pleine vitesse au quart de la course
	const float Up = FMath::Clamp((T - StartS) / FMath::Max(MoveS * 0.25f, 0.01f), 0.f, 1.f);
	return Away * static_cast<double>(SpeedCm * Up);
}

FVector FBSSurvivorExit::FeetAt(float T) const
{
	const float U = FMath::Clamp((T - StartS) / FMath::Max(MoveS, 0.01f), 0.f, 1.f);
	if (U <= 0.f || Style == EBSExitStyle::Flee || Style == EBSExitStyle::None)
	{
		return From;
	}
	if (Style == EBSExitStyle::Blast)
	{
		// Le souffle part fort et retombe ; il culmine à mi-vol
		const float Out = 1.f - (1.f - U) * (1.f - U);
		return From + Away * static_cast<double>(SpeedCm * MoveS * 0.5f * Out) + FVector(0, 0, LiftCm * 4.f * U * (1.f - U));
	}
	if (Style == EBSExitStyle::Magnet)
	{
		// Traîné d'abord, puis arraché : la traction croît quand il approche
		const float Pull = U * U * U;
		const FVector Flat = From + (Heart - From) * static_cast<double>(Pull);
		return FVector(Flat.X, Flat.Y, Flat.Z + LiftCm * FMath::Sin(U * PI));
	}
	// Faille : la moitié du temps il flotte sans poids, puis tout bascule vers la bouche
	const float Float = FMath::Clamp(U / 0.55f, 0.f, 1.f);
	const float Rise = Float * Float * (3.f - 2.f * Float);
	const float Suck = FMath::Square(FMath::Clamp((U - 0.5f) / 0.5f, 0.f, 1.f));
	const FVector Hung = From + FVector(0, 0, LiftCm * Rise);
	return Hung + (Heart - Hung) * static_cast<double>(Suck);
}
