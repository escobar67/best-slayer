#include "Audio/BSWorldSoundRules.h"

#include <cmath>

namespace BSWorldSoundImpl
{
	/** En dessous, on est à l'arrêt (m/s). */
	constexpr float StillMs = 0.6f;
	/** Un pied est au sol à moins de ça de son point le plus bas (m). */
	constexpr float ContactM = 0.05f;
	/** Deux pas ne se suivent jamais de plus près : à 8 m/s, une foulée dure encore 0,24 s. */
	constexpr float MinStepS = 0.17f;
	/** Un corps qui avance de tant de foulées sans pied posé : l'animation ne marche pas, la distance reprend la main. */
	constexpr float LostStrides = 1.5f;
	constexpr float RustleGapS = 0.5f;
	/** Un trou d'air plus court (marche, bord de dalle) n'est ni un saut ni une chute (s). */
	constexpr float MinAirS = 0.12f;
	/** Un coup que la distance étouffe de plus que ça n'écarte plus la musique (dB). */
	constexpr float FarDb = -14.f;
}

bool FBSBodyTracker::FootDown(int32 Foot, float HeightM, float Dt)
{
	const float Was = Height[Foot];
	Height[Foot] = HeightM;
	// Le plus bas remonte lentement : une pente ou un autre clip ne le fausse pas longtemps
	Lowest[Foot] = FMath::Min(HeightM, Lowest[Foot] + 0.12f * Dt);
	const bool bNowFalling = HeightM < Was - 0.0005f;
	const bool bDown = bFalling[Foot] && !bNowFalling && HeightM < Lowest[Foot] + BSWorldSoundImpl::ContactM;
	bFalling[Foot] = bNowFalling || (bFalling[Foot] && !bDown && HeightM <= Was + 0.0005f);
	return bDown;
}

FBSBodySounds FBSBodyTracker::Tick(const FBSBodyFrame& In, float StrideM, float HardLandMs, float DashMs)
{
	using namespace BSWorldSoundImpl;
	FBSBodySounds Out;
	if (In.Dt <= 0.f) { return Out; }
	if (!bStarted)
	{
		// Première image : on prend le corps comme il est, sans rien faire entendre
		bStarted = true;
		bWasGrounded = In.bGrounded;
		WasSpeed = In.SpeedMs;
		WasHeading = In.HeadingDeg;
	}
	SinceStepS += In.Dt;
	SinceRustleS += In.Dt;

	if (!In.bGrounded)
	{
		if (bWasGrounded && In.RiseMs > 2.f) { Out.bJump = true; }
		AirS = bWasGrounded ? In.Dt : AirS + In.Dt;
		FallMs = bWasGrounded ? 0.f : FMath::Max(FallMs, -In.RiseMs);
		SinceStepM = 0.f;
	}
	else if (!bWasGrounded && AirS >= MinAirS)
	{
		Out.bLand = true;
		Out.bHardLand = FallMs >= HardLandMs;
		SinceStepS = 0.f;
		SinceStepM = 0.f;
	}

	bool bFoot = false;
	if (In.bFeet)
	{
		for (int32 F = 0; F < 2; ++F)
		{
			if (!bSeenFeet) { Height[F] = Lowest[F] = In.FootM[F]; continue; }
			bFoot = FootDown(F, In.FootM[F], In.Dt) || bFoot;
		}
	}
	bSeenFeet = In.bFeet;
	const bool bWalks = In.bGrounded && !Out.bLand && In.SpeedMs > StillMs && In.SpeedMs < DashMs;
	if (bWalks)
	{
		SinceStepM += In.SpeedMs * In.Dt;
		const float Limit = In.bFeet ? StrideM * LostStrides : StrideM;
		if (SinceStepS >= MinStepS && (bFoot || SinceStepM >= Limit))
		{
			Out.bStep = true;
			SinceStepS = 0.f;
			SinceStepM = 0.f;
		}
	}
	else if (In.SpeedMs <= StillMs)
	{
		// Le premier pas d'un départ vient vite : un corps arrêté a déjà un pied en l'air
		SinceStepM = StrideM * 0.6f;
	}

	if (In.bGrounded && bWasGrounded && SinceRustleS >= RustleGapS)
	{
		const bool bMoves = In.SpeedMs > StillMs;
		const float Turn = FMath::Abs(FMath::UnwindDegrees(In.HeadingDeg - WasHeading));
		if (bMoves != (WasSpeed > StillMs) || (bMoves && Turn > 100.f))
		{
			Out.bRustle = true;
			SinceRustleS = 0.f;
		}
	}
	WasSpeed = In.SpeedMs;
	if (In.SpeedMs > StillMs) { WasHeading = In.HeadingDeg; }
	bWasGrounded = In.bGrounded;
	return Out;
}

bool FBSEffortCounter::Tick(float SinceAttackS, const FBSHeroVoiceRules& Rules)
{
	const bool bNew = SinceAttackS < Before - 0.0001f;
	if (bNew)
	{
		Chain = Before <= Rules.ChainS ? Chain + 1 : 1;
	}
	Before = SinceAttackS;
	return Rules.bOn && bNew && Chain % FMath::Max(Rules.EffortEvery, 1) == 0;
}

bool FBSReadyWatch::Tick(float LeftShare)
{
	if (LeftShare < 0.f) { bSpent = false; return false; }
	if (LeftShare > 0.05f) { bSpent = true; return false; }
	const bool bNow = bSpent && LeftShare <= 0.f;
	if (bNow) { bSpent = false; }
	return bNow;
}

void FBSMissWatch::Strike(const FVector& At, float DistanceM, float ToHeroDot, const FBSNearMissRules& Rules)
{
	if (!Rules.bOn || DistanceM > Rules.ReachM || ToHeroDot < 0.2f) { return; }
	Where = At;
	LeftS = Rules.WindowS;
}

bool FBSMissWatch::Tick(float Dt)
{
	if (LeftS <= 0.f) { return false; }
	LeftS -= Dt;
	return LeftS <= 0.f;
}

bool FBSPassBy::Tick(float DistanceM, float ShotM)
{
	const bool bLeaves = bCloser && DistanceM > Before;
	bCloser = DistanceM < Before;
	const bool bNow = !bTold && bLeaves && Before <= ShotM;
	Before = DistanceM;
	bTold = bTold || bNow;
	return bNow;
}

void FBSMusicPush::Feed(const FBSMusicPushRules& Rules, const FString& EventId, int32 Priority, float DistanceDb)
{
	if (!Rules.bOn || DistanceDb < BSWorldSoundImpl::FarDb) { return; }
	const float Full = Rules.Events.Get(EventId, Priority <= 1 ? Rules.P1Db : (Priority == 2 ? Rules.P2Db : 0.f));
	// La distance retire sa part : à mi-chemin du silence, la moitié du creux
	const float Db = Full * (1.f - DistanceDb / BSWorldSoundImpl::FarDb);
	if (Db >= 0.f) { return; }
	WantDb = HoldS > 0.f ? FMath::Min(WantDb, Db) : Db;
	HoldS = (Rules.AttackMs + Rules.HoldMs) / 1000.f;
}

float FBSMusicPush::Tick(const FBSMusicPushRules& Rules, float Dt)
{
	if (!Rules.bOn) { return 0.f; }
	HoldS = FMath::Max(HoldS - Dt, 0.f);
	const float Goal = HoldS > 0.f ? WantDb : 0.f;
	const bool bDown = Goal < NowDb;
	// Le creux entier en AttackMs, la remontée d'un creux plein en ReleaseMs
	const float Depth = FMath::Max(-FMath::Min(Rules.P1Db, WantDb), 0.1f);
	const float Step = Depth * Dt * 1000.f / FMath::Max(bDown ? Rules.AttackMs : Rules.ReleaseMs, 1.f);
	NowDb = bDown ? FMath::Max(NowDb - Step, Goal) : FMath::Min(NowDb + Step, Goal);
	return NowDb;
}

FString FBSWorldSoundRules::StepEvent(const FBSBodyRules& Rules, const FString& MapId, const FBSWalkerDef& Walker)
{
	const FString Floor = Rules.Floors.Get(MapId);
	return Floor.IsEmpty() || Walker.Weight.IsEmpty() ? FString() : FString(TEXT("pas_")) + Floor + TEXT("_") + Walker.Weight;
}

float FBSWorldSoundRules::RareDelay(const FBSPlacePoint& Point, int32 Index, int32 N)
{
	const double X = std::sin(static_cast<double>(Index) * 12.9898 + static_cast<double>(N) * 78.233 + 3.7) * 43758.5453;
	const float Share = static_cast<float>(X - std::floor(X));
	const float Delay = Point.MinS + (Point.MaxS - Point.MinS) * Share;
	return N == 0 ? Delay * 0.5f : Delay;   // le lieu se présente vite
}
