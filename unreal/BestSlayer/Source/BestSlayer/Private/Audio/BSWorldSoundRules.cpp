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
	/** Un tir est « vu venir » au-delà de tant de fois la distance du frôlement. */
	constexpr float ComingShare = 1.5f;
	/** Il est passé : il s'éloigne d'autant (m), depuis autant (s), et vole toujours. */
	constexpr float PassedM = 0.35f;
	constexpr float PassedS = 0.05f;
	/** Part du budget de la musique que les coups ordinaires (P2 et moins) peuvent prendre ; part libre, sans usure. */
	constexpr float FreeShare = 0.5f;
	constexpr float SecondShare = 0.5f;

	/** Part tirée dans [0, 1[ sans hasard de jeu : même suite pour tous. */
	float Draw(double A, double B)
	{
		const double X = std::sin(A * 12.9898 + B * 78.233 + 3.7) * 43758.5453;
		return static_cast<float>(X - std::floor(X));
	}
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

bool FBSEffortCounter::Tick(float SinceAttackS, float Dt, const FBSHeroVoiceRules& Rules)
{
	SinceBreathS += Dt;
	const bool bNew = SinceAttackS < Before - 0.0001f;
	if (bNew)
	{
		Chain = Before <= Rules.ChainS ? Chain + 1 : 1;
	}
	Before = SinceAttackS;
	const float Gap = Rules.EffortMinS + (Rules.EffortMaxS - Rules.EffortMinS) * BSWorldSoundImpl::Draw(static_cast<double>(Drawn), 7.0);
	if (!Rules.bOn || !bNew || Chain < 2 || SinceBreathS < Gap) { return false; }
	SinceBreathS = 0.f;
	++Drawn;
	return true;
}

EBSReadyTell FBSReadyWatch::Tick(float LeftShare, float SinceAttackS, float Dt, const FBSReadyRules& Rules)
{
	SinceFullS += Dt;
	if (LeftShare < 0.f)
	{
		bSpent = false;
		return EBSReadyTell::None;
	}
	if (LeftShare > 0.05f && !bSpent)
	{
		bSpent = true;
		SpentS = 0.f;
	}
	SpentS += Dt;
	if (!bSpent || LeftShare > 0.f) { return EBSReadyTell::None; }
	bSpent = false;
	if (SpentS < Rules.MinS) { return EBSReadyTell::None; }
	if (SinceAttackS < Rules.QuietS || SinceFullS < Rules.GapS) { return EBSReadyTell::Soft; }
	SinceFullS = 0.f;
	return EBSReadyTell::Full;
}

void FBSMissWatch::Strike(float DistanceM, float ToHeroDot, const FBSNearMissRules& Rules)
{
	bArmed = Rules.bOn && DistanceM <= Rules.StartM && ToHeroDot >= 0.2f;
	NearestM = DistanceM;
	LeftS = Rules.WindowS;
}

bool FBSMissWatch::Tick(float DistanceM, bool bStriking, float Dt, float ReachM)
{
	if (!bArmed) { return false; }
	if (bStriking)
	{
		NearestM = FMath::Min(NearestM, DistanceM);
		return false;
	}
	LeftS -= Dt;
	if (LeftS > 0.f) { return false; }
	bArmed = false;
	return NearestM <= ReachM;
}

bool FBSPassBy::Tick(float DistanceM, bool bFlying, float Dt, float ShotM, float TouchM)
{
	using namespace BSWorldSoundImpl;
	bOver = bOver || !bFlying;
	if (bOver) { return false; }
	bComing = bComing || DistanceM > ShotM * ComingShare;
	if (!bComing) { return false; }
	if (DistanceM < NearestM)
	{
		NearestM = DistanceM;
		SinceNearS = 0.f;
		return false;
	}
	SinceNearS += Dt;
	if (NearestM > ShotM || DistanceM < NearestM + PassedM || SinceNearS < PassedS) { return false; }
	bOver = true;
	return NearestM >= TouchM;
}

void FBSMusicPush::Feed(const FBSMusicPushRules& Rules, const FString& EventId, int32 Priority, float DistanceDb)
{
	if (!Rules.bOn || DistanceDb < BSWorldSoundImpl::FarDb) { return; }
	const float Full = Rules.Events.Get(EventId, Priority <= 1 ? Rules.P1Db : (Priority == 2 ? Rules.P2Db : 0.f));
	// La distance retire sa part : à mi-chemin du silence, la moitié du creux
	float Db = Full * (1.f - DistanceDb / BSWorldSoundImpl::FarDb);
	if (Db >= 0.f) { return; }
	if (Priority >= 2 && Rules.BudgetDbS > 0.f)
	{
		// Les coups ordinaires n'entament que la moitié du budget : il en reste toujours pour une annonce
		Db *= FMath::Clamp(1.f - SpentDbS / (Rules.BudgetDbS * BSWorldSoundImpl::SecondShare), 0.f, 1.f);
	}
	WantDb = HoldS > 0.f ? FMath::Min(WantDb, Db) : Db;
	HoldS = (Rules.AttackMs + Rules.HoldMs) / 1000.f;
}

float FBSMusicPush::Tick(const FBSMusicPushRules& Rules, float Dt)
{
	if (!Rules.bOn) { return 0.f; }
	HoldS = FMath::Max(HoldS - Dt, 0.f);
	float Share = 1.f;
	if (Rules.BudgetDbS > 0.f)
	{
		// La première moitié est libre : une annonce seule a son creux entier ; ensuite chaque dB·s coûte
		const float Free = Rules.BudgetDbS * BSWorldSoundImpl::FreeShare;
		Share = FMath::Clamp(1.f - (SpentDbS - Free) / Rules.BudgetDbS, 0.f, 1.f);
	}
	const float Goal = HoldS > 0.f ? WantDb * Share : 0.f;
	const bool bDown = Goal < NowDb;
	// Le creux entier en AttackMs ; la remontée en ReleaseMs, d'un creux plein comme d'un creux usé : pas de pompage
	const float Depth = FMath::Max(-FMath::Min(Rules.P1Db, WantDb) * (bDown ? 1.f : FMath::Max(Share, 0.2f)), 0.1f);
	const float Step = Depth * Dt * 1000.f / FMath::Max(bDown ? Rules.AttackMs : Rules.ReleaseMs, 1.f);
	NowDb = bDown ? FMath::Max(NowDb - Step, Goal) : FMath::Min(NowDb + Step, Goal);
	SpentDbS = FMath::Max(SpentDbS + (-NowDb - SpentDbS / FMath::Max(Rules.BudgetS, 0.1f)) * Dt, 0.f);
	return NowDb;
}

float FBSWorldSoundRules::PushUnderFilter(float PushDb, float FilterHz, const FBSLowLifeFilter& Filter)
{
	if (Filter.Hz <= 0.f || Filter.Hz >= OpenHz) { return PushDb; }
	const float Closed = FMath::Clamp(std::log(OpenHz / FMath::Max(FilterHz, 1.f)) / std::log(OpenHz / Filter.Hz), 0.f, 1.f);
	return PushDb * (1.f + (Filter.PushShare - 1.f) * Closed) + Filter.MusicDb * Closed;
}

float FBSWorldSoundRules::LowLifeHz(float NowHz, bool bLow, const FBSLowLifeFilter& Filter, float Dt)
{
	if (Filter.Hz <= 0.f || Filter.Hz >= OpenHz) { return OpenHz; }
	const float Factor = std::pow(OpenHz / Filter.Hz, Dt / FMath::Max(Filter.RampS, 0.05f));
	return bLow ? FMath::Max(NowHz / Factor, Filter.Hz) : FMath::Min(NowHz * Factor, OpenHz);
}

FString FBSWorldSoundRules::StepEvent(const FBSBodyRules& Rules, const FString& MapId, const FBSWalkerDef& Walker)
{
	const FString Floor = Rules.Floors.Get(MapId);
	return Floor.IsEmpty() || Walker.Weight.IsEmpty() ? FString() : FString(TEXT("pas_")) + Floor + TEXT("_") + Walker.Weight;
}

bool FBSFloorPlates::Covers(const FVector& P) const
{
	if (AboveM > 0.f && P.Z > AboveM) { return true; }
	const float X = static_cast<float>(P.X), Y = static_cast<float>(FMath::Abs(P.Y));
	for (const FPart& M : Mould)
	{
		// Même forme que le motif du sol (fonderie_look.py > floor_code) : rectangle arrondi, évasé vers l'avant
		const float A = FMath::DegreesToRadians(M.AngleDeg), C = FMath::Cos(A), S = FMath::Sin(A);
		const float Dx = X - M.X, Dy = Y - M.Y;
		const float Lx = C * Dx + S * Dy, Ly = C * Dy - S * Dx;
		const float Wide = M.HalfY * (1.f + M.Flare * FMath::Clamp(Lx / M.HalfX, -1.f, 1.f));
		const float Ax = FMath::Abs(Lx) - M.HalfX + M.Round, Ay = FMath::Abs(Ly) - Wide + M.Round;
		if (FMath::Sqrt(FMath::Square(FMath::Max(Ax, 0.f)) + FMath::Square(FMath::Max(Ay, 0.f))) + FMath::Min(FMath::Max(Ax, Ay), 0.f) < M.Round) { return true; }
	}
	const float Gx = static_cast<float>(P.Y), Gz = static_cast<float>(-P.X);
	for (const FGrate& G : Grates)
	{
		if (FMath::Abs(Gx - G.X) < 0.5f * G.SizeX && FMath::Abs(Gz - G.Z) < 0.5f * G.SizeZ) { return true; }
	}
	return false;
}

FString FBSWorldSoundRules::StepEvent(const FBSBodyRules& Rules, const FString& MapId, const FBSWalkerDef& Walker, const FVector& P)
{
	const FBSFloorPlates* Iron = Rules.Plates.FindByPredicate([&MapId](const FBSFloorPlates& One) { return One.Map == MapId; });
	return Iron == nullptr || Walker.Weight.IsEmpty() || !Iron->Covers(P) ? StepEvent(Rules, MapId, Walker)
		: FString(TEXT("pas_")) + Iron->Floor + TEXT("_") + Walker.Weight;
}

float FBSWorldSoundRules::RareDelay(const FBSPlacePoint& Point, int32 Index, int32 N)
{
	const float Share = BSWorldSoundImpl::Draw(static_cast<double>(Index), static_cast<double>(N));
	const float Delay = Point.MinS + (Point.MaxS - Point.MinS) * Share;
	return N == 0 ? Delay * 0.5f : Delay;   // le lieu se présente vite
}
