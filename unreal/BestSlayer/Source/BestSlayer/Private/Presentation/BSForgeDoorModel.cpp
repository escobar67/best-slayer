#include "Presentation/BSForgeDoorModel.h"

namespace BSForgeDoorDetail
{
	/** Charnières à 3,25 m de part et d'autre du milieu. */
	constexpr float HingeCm = 325.f;
	constexpr float RadToDeg = 57.29578f;

	/** Rotation de Rodrigues : même sens que FQuat(Axis, Angle). */
	FVector Turn(const FVector& P, const FVector& Axis, float Deg)
	{
		const double A = static_cast<double>(FMath::DegreesToRadians(Deg));
		const double C = static_cast<double>(FMath::Cos(static_cast<float>(A)));
		const double S = static_cast<double>(FMath::Sin(static_cast<float>(A)));
		return P * C + FVector::CrossProduct(Axis, P) * S + Axis * (FVector::DotProduct(Axis, P) * (1.0 - C));
	}
}

// --- Piste ------------------------------------------------------------------------------------------------------------

float FBSDoorTrack::Curve(EBSDoorEase Ease, float U)
{
	const float X = FMath::Clamp(U, 0.f, 1.f);
	switch (Ease)
	{
	case EBSDoorEase::QuadIn:
		return X * X;
	case EBSDoorEase::BackOut:
	{
		constexpr float Over = 1.70158f;
		const float Y = X - 1.f;
		return Y * Y * ((Over + 1.f) * Y + Over) + 1.f;
	}
	case EBSDoorEase::ElasticOut:
		if (X <= 0.f || X >= 1.f)
		{
			return X;
		}
		return FMath::Pow(2.f, -10.f * X) * FMath::Sin((X - 0.075f) * (2.f * PI) / 0.3f) + 1.f;
	default:
		return X;
	}
}

void FBSDoorTrack::Go(float To, float DurS, EBSDoorEase Ease)
{
	Queue.Reset();
	bStarted = false;
	Then(To, DurS, Ease);
}

void FBSDoorTrack::Then(float To, float DurS, EBSDoorEase Ease)
{
	FSegment S;
	S.To = To;
	S.DurS = FMath::Max(DurS, 0.001f);
	S.Ease = Ease;
	Queue.Add(S);
}

void FBSDoorTrack::Set(float To)
{
	Queue.Reset();
	bStarted = false;
	Value = To;
}

void FBSDoorTrack::Step(float Dt)
{
	float Left = Dt;
	while (Queue.Num() > 0 && Left > 0.f)
	{
		if (!bStarted)
		{
			bStarted = true;
			From = Value;
			Age = 0.f;
		}
		const FSegment S = Queue[0];
		const float Used = FMath::Min(Left, S.DurS - Age);
		Age += Used;
		Left -= Used;
		Value = FMath::Lerp(From, S.To, Curve(S.Ease, Age / S.DurS));
		if (Age >= S.DurS - 1.0e-5f)
		{
			Value = S.To;
			Queue.RemoveAt(0);
			bStarted = false;
		}
	}
}

// --- Porte ------------------------------------------------------------------------------------------------------------

FVector FBSDoorMotion::Apply(const FVector& Point) const
{
	using namespace BSForgeDoorDetail;
	return Turn(Turn(Point - Pivot, AxisA, DegA), AxisB, DegB) + Pivot + Offset;
}

void FBSForgeDoorModel::Setup(const FBSVfxSheet& InLook)
{
	Look = InLook;
	Repair();
}

void FBSForgeDoorModel::Repair()
{
	bBroken = bBarsGone = false;
	for (FBSDoorTrack* Track : {&Bomb1, &Bomb2, &Open, &Bend, &Push, &Torn, &Hang, &Fling, &Shaft})
	{
		Track->Set(0.f);
	}
	Glow.Set(L(TEXT("glow_rest"), 0.f));
	Sill.Set(L(TEXT("sill_rest"), 0.8f));
	Back.Set(L(TEXT("back_rest"), 0.15f));
}

void FBSForgeDoorModel::Strike(float InBomb1, float InBomb2, float OpenDeg, float InGlow)
{
	if (bBroken)
	{
		return;
	}
	Bomb1.Go(InBomb1 * L(TEXT("overshoot"), 1.35f), 0.06f);
	Bomb1.Then(InBomb1, 0.45f, EBSDoorEase::ElasticOut);
	if (InBomb2 > Bomb2.Value)
	{
		Bomb2.Go(InBomb2, 0.08f);
	}
	Open.Go(OpenDeg * 2.2f, 0.05f);
	Open.Then(OpenDeg, 0.5f, EBSDoorEase::ElasticOut);
	Bend.Go(OpenDeg * 0.8f, 0.08f);
	Push.Go(5.f * InBomb1, 0.08f);
	Flare(InGlow, 0.06f, 0.5f);
}

void FBSForgeDoorModel::Burst(float FallS)
{
	bBroken = true;
	Bomb1.Go(FMath::Max(Bomb1.Value, 1.f), 0.05f);
	Bomb2.Go(1.f, 0.07f);
	Torn.Go(1.f, FallS * 0.25f);
	Torn.Then(2.f, FallS * 0.75f, EBSDoorEase::QuadIn);
	Hang.Go(1.f, 0.55f, EBSDoorEase::BackOut);
	Fling.Go(1.f, FallS * 0.7f, EBSDoorEase::QuadIn);
	Flare(L(TEXT("burst_glow"), 9.f), 0.05f, 0.f);
	Shaft.Go(L(TEXT("shaft_energy"), 6.f), 0.25f);
}

void FBSForgeDoorModel::ShowBroken()
{
	Repair();
	bBroken = bBarsGone = true;
	Bomb1.Set(1.f);
	Bomb2.Set(1.f);
	Torn.Set(2.f);
	Hang.Set(1.f);
	Fling.Set(1.f);
	Glow.Set(L(TEXT("glow_open_rest"), 2.f));
	Shaft.Set(L(TEXT("shaft_rest"), 1.2f));
	Back.Set(L(TEXT("back_open"), 2.5f));
}

void FBSForgeDoorModel::Settle(float Seconds)
{
	Shaft.Go(L(TEXT("shaft_rest"), 1.2f), Seconds);
	Glow.Go(L(TEXT("glow_open_rest"), 2.f), Seconds);
}

void FBSForgeDoorModel::Flare(float Energy, float RiseS, float SettleShare)
{
	const float Peak = L(TEXT("back_peak"), 4.f) * FMath::Clamp(Energy / 6.f, 0.3f, 1.5f);
	Glow.Go(Energy, RiseS);
	Sill.Go(Energy * L(TEXT("sill_k"), 0.9f), RiseS);
	Sill.Then(FMath::Max(Energy * 0.35f, L(TEXT("sill_rest"), 0.8f)), 0.7f);
	Back.Go(Peak, RiseS);
	if (SettleShare > 0.f)
	{
		Glow.Then(Energy * SettleShare, 0.6f);
		Back.Then(Peak * SettleShare, 0.6f);
	}
	else
	{
		Back.Then(L(TEXT("back_open"), 2.5f), 0.8f);
	}
}

void FBSForgeDoorModel::Step(float Dt)
{
	for (FBSDoorTrack* Track : {&Bomb1, &Bomb2, &Open, &Bend, &Push, &Torn, &Hang, &Fling, &Glow, &Sill, &Shaft, &Back})
	{
		Track->Step(Dt);
	}
}

FBSDoorMotion FBSForgeDoorModel::Motion(EBSDoorPart Part) const
{
	using namespace BSForgeDoorDetail;
	FBSDoorMotion M;
	const bool bLeft = Part == EBSDoorPart::LeafLeft || Part == EBSDoorPart::BarLeft;
	const float Side = bLeft ? -1.f : 1.f;
	// Repère de Godot vers Unreal (x → X, z → Y, y → Z) : une réflexion, chaque angle change de signe
	if (Part == EBSDoorPart::LeafLeft || Part == EBSDoorPart::LeafRight)
	{
		M.Pivot = FVector(Side * HingeCm, 0, 0);
		if (bLeft && bBroken)
		{
			// Il part en avant, bascule et finit à plat sur la dalle
			const float First = FMath::Clamp(Torn.Value, 0.f, 1.f);
			const float Second = FMath::Clamp(Torn.Value - 1.f, 0.f, 1.f);
			const float K = 0.25f * First + 0.75f * Second;
			M.AxisA = FVector(1, 0, 0);
			M.DegA = -FMath::Lerp(0.35f * RadToDeg * First, 90.f, Second);
			M.DegB = 9.f * K;
			M.Offset = FVector(60.f * K, FMath::Lerp(90.f * First, L(TEXT("leaf_land_m"), 2.2f) * 100.f, Second), FMath::Lerp(25.f * First, 18.f, Second));
			return M;
		}
		if (bBroken)
		{
			M.DegA = -L(TEXT("hang_deg"), 68.f) * Hang.Value;
			M.AxisB = FVector(0, 1, 0);
			M.DegB = -4.f * Hang.Value;
			M.Offset = FVector(0, 0, -35.f * Hang.Value);
			return M;
		}
		M.DegA = -Side * Open.Value;
		return M;
	}
	if (bBroken)
	{
		M.AxisA = FVector(0, 1, 0);
		M.DegA = Side * 2.4f * RadToDeg * Fling.Value;
		M.DegB = -Side * 0.6f * RadToDeg * Fling.Value;
		M.Offset = FVector(Side * 280.f, 320.f + Side * 60.f, -310.f) * static_cast<double>(Fling.Value);
		return M;
	}
	M.DegA = Side * Bend.Value;
	M.Offset = FVector(0, Push.Value, 0);
	return M;
}
