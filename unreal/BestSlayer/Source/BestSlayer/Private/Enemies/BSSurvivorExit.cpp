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
	Out.SprintMS = Read(TEXT("sprint_ms"), 0.f);
	Out.Pace = FMath::Max(Read(TEXT("pace"), 0.f), 0.f);
	Out.BackMS = Read(TEXT("back_ms"), 0.f);
	Out.ShiverDeg = Read(TEXT("shiver_deg"), 0.f);
	return Out;
}

namespace BSSurvivorExitDetail
{
	/** Temps de comprendre avant de reculer (s). */
	constexpr float NoticeS = 0.25f;
	/** Part de la course passée à trouver sa vitesse. */
	constexpr float Stumble = 0.25f;
	constexpr double AtEdgeCm = 80.0;
	constexpr int32 Ways = 24;

	float Ease(float U)
	{
		const float K = FMath::Clamp(U, 0.f, 1.f);
		return K * K * (3.f - 2.f * K);
	}
}

float FBSExitArena::ToEdge(const FVector& At, const FVector& Dir) const
{
	const double X = At.X - Middle.X, Y = At.Y - Middle.Y, Half = static_cast<double>(HalfCm);
	if (bRound)
	{
		const double B = X * Dir.X + Y * Dir.Y, Out = X * X + Y * Y - Half * Half;
		return Out >= 0.0 ? 0.f : static_cast<float>(-B + FMath::Sqrt(B * B - Out));
	}
	if (FMath::Abs(X) >= Half || FMath::Abs(Y) >= Half) { return 0.f; }
	const double AlongX = FMath::Abs(Dir.X) > 1e-6 ? ((Dir.X > 0.0 ? Half : -Half) - X) / Dir.X : 1e9;
	const double AlongY = FMath::Abs(Dir.Y) > 1e-6 ? ((Dir.Y > 0.0 ? Half : -Half) - Y) / Dir.Y : 1e9;
	return static_cast<float>(FMath::Min(AlongX, AlongY));
}

FBSSurvivorExit FBSSurvivorExit::Plan(const FBSExitTuning& Tuning, const FVector& Feet, const FVector& Centre, float Rank, const FBSExitArena& Arena)
{
	FBSSurvivorExit Out;
	Out.Style = Tuning.Style;
	Out.From = Out.Edge = Feet;
	Out.Heart = Centre;
	const FVector Gap(Feet.X - Centre.X, Feet.Y - Centre.Y, 0.0);
	Out.Away = Gap.Size() > 1.0 ? Gap.GetSafeNormal() : FVector(1, 0, 0);
	Out.StartS = Tuning.StartS + Tuning.SpreadS * FMath::Clamp(Rank, 0.f, 1.f);
	Out.MoveS = Tuning.MoveS;
	Out.SpeedCm = Tuning.SpeedMS * 100.f;
	Out.LiftCm = Tuning.LiftM * 100.f;
	Out.BackCm = Tuning.BackMS * 100.f;
	Out.ShiverDeg = Tuning.ShiverDeg;
	Out.Pace = Tuning.Pace;
	if (Tuning.Style == EBSExitStyle::Flee && Arena.HalfCm > 0.f)
	{
		// Le bord le plus proche, jamais vers le boss : la vague s'éparpille au lieu de fuir en colonne
		float Best = -1.f;
		FVector Way = Out.Away;
		for (int32 I = 0; I < BSSurvivorExitDetail::Ways; ++I)
		{
			const float Turn = 2.f * PI * static_cast<float>(I) / static_cast<float>(BSSurvivorExitDetail::Ways);
			const FVector Dir(FMath::Cos(Turn), FMath::Sin(Turn), 0.0);
			const float Far = Arena.ToEdge(Feet, Dir);
			if (FVector::DotProduct(Dir, Out.Away) >= 0.1 && (Best < 0.f || Far < Best - 1.f)) { Best = Far; Way = Dir; }
		}
		Best = FMath::Max(Best, 0.f);
		Out.Edge = Feet + Way * static_cast<double>(Best);
		// Celui du milieu a le plus de chemin : il court plus vite, tous sautent à temps
		const float RunS = FMath::Max(Out.MoveS * (1.f - 0.5f * BSSurvivorExitDetail::Stumble), 0.1f);
		Out.SpeedCm = FMath::Clamp(1.12f * Best / RunS, Out.SpeedCm, FMath::Max(Out.SpeedCm, Tuning.SprintMS * 100.f));
	}
	return Out;
}

FVector FBSSurvivorExit::Run(float T, const FVector& At) const
{
	if (bGone || Style == EBSExitStyle::None) { return FVector::ZeroVector; }
	if (T < StartS)
	{
		// Il recule par à-coups devant ce qui arrive
		const float Since = T - BSSurvivorExitDetail::NoticeS;
		if (Since <= 0.f || BackCm <= 0.f) { return FVector::ZeroVector; }
		return Away * static_cast<double>(BackCm * FMath::Min(Since / 0.2f, 1.f) * (0.65f + 0.35f * FMath::Sin(Since * 9.f)));
	}
	if (Style != EBSExitStyle::Flee) { return FVector::ZeroVector; }
	// Il démarre en trébuchant, puis file droit vers son bord
	const FVector Left(Edge.X - At.X, Edge.Y - At.Y, 0.0);
	const float Up = FMath::Clamp((T - StartS) / FMath::Max(MoveS * BSSurvivorExitDetail::Stumble, 0.01f), 0.f, 1.f);
	return (Left.Size() > 1.0 ? Left.GetSafeNormal() : Away) * static_cast<double>(SpeedCm * Up);
}

float FBSSurvivorExit::Shiver(float T) const
{
	if (bGone || T <= 0.f || T >= StartS || StartS <= 0.f) { return 0.f; }
	const float K = FMath::Clamp(T / StartS, 0.f, 1.f);
	return ShiverDeg * (0.35f + 0.65f * K) * FMath::Sin(T * 58.f + static_cast<float>(From.X + From.Y) * 0.01f);
}

bool FBSSurvivorExit::Leaves(float T, const FVector& At) const
{
	if (Style != EBSExitStyle::Flee) { return T + 1e-4f >= StartS; }
	return T >= StartS && (IsOver(T) || FVector(Edge.X - At.X, Edge.Y - At.Y, 0.0).Size() < BSSurvivorExitDetail::AtEdgeCm);
}

FBSSurvivorExit FBSSurvivorExit::Gone(const FVector& Feet, const FVector& Dir) const
{
	FBSSurvivorExit Out = *this;
	Out.bGone = true;
	Out.From = Feet;
	Out.StartS = 0.f;
	if (Style == EBSExitStyle::Flee)
	{
		const FVector Flat(Dir.X, Dir.Y, 0.0);
		Out.Away = Flat.Size() > 1e-3 ? Flat.GetSafeNormal() : Away;
		Out.MoveS = VaultS;
		Out.SpeedCm = 700.f;
		Out.LiftCm = 150.f;
	}
	return Out;
}

float FBSSurvivorExit::Pulled(float U) const
{
	return Style == EBSExitStyle::Magnet ? U * U * U : Style == EBSExitStyle::Rift ? FMath::Square(FMath::Clamp((U - 0.5f) / 0.5f, 0.f, 1.f)) : 0.f;
}

FVector FBSSurvivorExit::FeetAt(float T) const
{
	const float U = PartOf(T);
	if (U <= 0.f || Style == EBSExitStyle::None) { return From; }
	if (Style == EBSExitStyle::Flee)
	{
		// Il s'élance par-dessus le bord et disparaît avant de retomber
		return From + Away * static_cast<double>(SpeedCm * MoveS * U) + FVector(0, 0, LiftCm * FMath::Sin(U * PI * 0.6f));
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
		const float Pull = Pulled(U);
		const FVector Flat = From + (Heart - From) * static_cast<double>(Pull);
		return FVector(Flat.X, Flat.Y, Flat.Z + LiftCm * FMath::Sin(U * PI));
	}
	// Faille : la moitié du temps il flotte sans poids, puis tout bascule vers la bouche
	const float Suck = Pulled(U);
	const FVector Hung = From + FVector(0, 0, LiftCm * BSSurvivorExitDetail::Ease(U / 0.55f));
	return Hung + (Heart - Hung) * static_cast<double>(Suck);
}

float FBSSurvivorExit::Undone(float T) const
{
	const float U = PartOf(T);
	// Avalé, il garde sa matière jusque dans le boss ; soufflé ou en fuite, il se défait en vol
	const bool bSwallowed = Style == EBSExitStyle::Magnet || Style == EBSExitStyle::Rift;
	return FMath::Clamp((U - (bSwallowed ? 0.85f : 0.3f)) / (bSwallowed ? 0.15f : 0.7f), 0.f, 1.f);
}

float FBSSurvivorExit::Size(float T) const
{
	if (Style != EBSExitStyle::Magnet && Style != EBSExitStyle::Rift) { return 1.f; }
	// Il rapetisse en approchant, pas avant : sinon il disparaît sur place au lieu d'être avalé
	return FMath::Lerp(1.f, 0.1f, BSSurvivorExitDetail::Ease((Pulled(PartOf(T)) - 0.35f) / 0.65f));
}

float FBSSurvivorExit::Tilt(float T) const
{
	// Il fait face au boss : soufflé il part à la renverse, tiré il pique du nez ; un fuyard plonge
	const float K = BSSurvivorExitDetail::Ease(PartOf(T) / 0.6f);
	switch (Style)
	{
	case EBSExitStyle::Blast: return 80.f * K;
	case EBSExitStyle::Magnet: return -65.f * K;
	case EBSExitStyle::Rift: return 50.f * K;
	case EBSExitStyle::Flee: return -30.f * K;
	default: return 0.f;
	}
}
