#include "Presentation/BSAssembleModel.h"

namespace BSAssembleDetail
{
	constexpr float BuildCm = 100.f;
	constexpr float BuildTau = 6.2831853f;

	float BuildSmooth(float U)
	{
		const float X = FMath::Clamp(U, 0.f, 1.f);
		return X * X * (3.f - 2.f * X);
	}
}

void FBSAssembleModel::Setup(const FBSVfxSheet& Arrival, const TArray<FBSScrapHome>& InHomes, const FVector& InSpot, const FVector& Facing)
{
	using namespace BSAssembleDetail;
	Cfg = Arrival;
	Spot = InSpot;
	Front = BSVfxMath::Flat(Facing);
	Timing.LiftT = Cfg.N(TEXT("lift_t"), Timing.LiftT);
	Timing.FlightS = Cfg.N(TEXT("flight_s"), Timing.FlightS);
	Timing.SnapEveryS = Cfg.N(TEXT("snap_every_s"), Timing.SnapEveryS);
	Timing.SnapMinS = Cfg.N(TEXT("snap_min_s"), Timing.SnapMinS);
	Timing.BuildEndT = Cfg.N(TEXT("build_end_t"), Timing.BuildEndT);
	Timing.JoinDelayS = Cfg.N(TEXT("join_delay_s"), Timing.JoinDelayS);
	Timing.RevealDelayS = Cfg.N(TEXT("reveal_delay_s"), Timing.RevealDelayS);
	Timing.SpinInS = Cfg.N(TEXT("spin.in_s"), Timing.SpinInS);
	Timing.SpinRampS = Cfg.N(TEXT("spin.ramp_s"), Timing.SpinRampS);
	Timing.SpinRampPow = Cfg.N(TEXT("spin.ramp_pow"), Timing.SpinRampPow);
	Timing.SpinOutS = Cfg.N(TEXT("spin.out_s"), Timing.SpinOutS);
	TrembleLeadS = FMath::Max(Cfg.N(TEXT("tremble_lead_s"), 1.2f), 0.1f);
	ShakeCm = Cfg.N(TEXT("shake_m"), 0.05f) * BuildCm;
	SlotScale = Cfg.N(TEXT("slot_scale"), 0.85f);
	SlotCm = Cfg.N(TEXT("slot_radius_m"), 0.9f) * BuildCm;
	ApexCm = Cfg.N(TEXT("apex_m"), 7.f) * BuildCm;
	AbsorbS = FMath::Max(Cfg.N(TEXT("absorb_s"), 0.18f), 0.01f);
	DropS = FMath::Max(Cfg.N(TEXT("lego.drop_s"), 0.16f), 0.01f);
	HeatS = FMath::Max(Cfg.N(TEXT("lego.heat_s"), 0.6f), 0.01f);
	Parts = FMath::Max(Cfg.Json.ArrayNum(TEXT("lego.parts")), 1);
	Centers.Reset();

	TArray<FVector> Places;
	for (const FBSScrapHome& H : InHomes) { Places.Add(H.At); }
	Order = FBSAssembleTiming::ArrivalOrder(Places, Spot, FMath::Atan2(static_cast<float>(Front.Y), static_cast<float>(Front.X)));
	Homes.Reset();
	Dirs.Reset();
	for (const int32 Source : Order)
	{
		Homes.Add(InHomes[Source]);
		const FVector D(InHomes[Source].At.X - Spot.X, InHomes[Source].At.Y - Spot.Y, 0.0);
		Dirs.Add(D.Size() > 10.0 ? D.GetSafeNormal() : Front);
	}
}

FVector FBSAssembleModel::PartCenter(int32 Part) const
{
	return Centers.IsValidIndex(Part) ? Centers[Part] : Spot + FVector(0, 0, static_cast<double>(Cfg.N(TEXT("body_height_m"), 4.6f)) * 50.0);
}

FVector FBSAssembleModel::Slot(int32 Rank) const
{
	return PartCenter(FBSAssembleTiming::PartOfPiece(Rank, Homes.Num(), Parts)) + Dirs[Rank] * static_cast<double>(SlotCm);
}

FBSScrapPose FBSAssembleModel::Pose(int32 Rank, float T) const
{
	using namespace BSAssembleDetail;
	FBSScrapPose P;
	const FVector& Home = Homes[Rank].At;
	const float Up = LiftTime(Rank);
	const float Land = LandTime(Rank);
	const float Seed = static_cast<float>(Rank);
	if (T < Up)
	{
		// Tremble de plus en plus à l'approche de son envol
		const float Amp = ShakeCm * FMath::Clamp(1.f - (Up - T) / TrembleLeadS, 0.15f, 1.f);
		P.At = Home + FVector(FMath::Sin(T * 53.f + Seed), FMath::Cos(T * 47.f + Seed), FMath::Abs(FMath::Sin(T * 41.f + Seed * 2.f))) * static_cast<double>(Amp);
		P.TurnRad = FMath::Sin(T * 37.f + Seed) * Amp / BuildCm * 0.5f;
		return P;
	}
	const FVector To = Slot(Rank);
	if (T < Land)
	{
		const float U = BuildSmooth((T - Up) / FMath::Max(Land - Up, 0.05f));
		const float Apex = ApexCm * (Rank % 2 == 1 ? 0.6f : 1.f);
		P.At = Home + (To - Home) * static_cast<double>(U) + FVector(0, 0, static_cast<double>(4.f * Apex * U * (1.f - U)));
		P.Axis = FVector(0.3, 0.2, 1.0).GetSafeNormal();
		P.TurnRad = BuildTau * U * (1.f + 0.5f * static_cast<float>(Rank % 3));
		P.Scale = FMath::Lerp(1.f, SlotScale, U);
		P.bFlying = true;
		return P;
	}
	// Accroché contre sa pièce jusqu'à ce qu'elle se pose, puis il s'y fond
	const int32 Mine = FBSAssembleTiming::PartOfPiece(Rank, Homes.Num(), Parts);
	const float PlacedAt = LandTime(FBSAssembleTiming::LastPieceOfPart(Mine, Homes.Num(), Parts));
	const float K = FMath::Clamp((T - PlacedAt) / AbsorbS, 0.f, 1.f);
	P.At = To + (PartCenter(Mine) - To) * static_cast<double>(K);
	P.Scale = FMath::Lerp(SlotScale, 0.05f, K * K);
	P.bVisible = K < 1.f;
	return P;
}

float FBSAssembleModel::DropCurve(float U)
{
	if (U <= 0.f) { return 1.f; }
	if (U < 1.f) { return (1.f - U) * (1.f - U); }
	return U < 1.4f ? -0.12f * FMath::Sin((U - 1.f) / 0.4f * PI) : 0.f;
}

FBSBuildPart FBSAssembleModel::Part(int32 Index, float T) const
{
	FBSBuildPart P;
	const float Since = T - LandTime(FBSAssembleTiming::LastPieceOfPart(Index, Homes.Num(), Parts));
	if (Since < 0.f)
	{
		return P;
	}
	P.bOn = true;
	P.Drop = DropCurve(Since / DropS);
	P.Heat = FMath::Clamp(1.f - Since / HeatS, 0.f, 1.f);
	return P;
}

int32 FBSAssembleModel::Built(float T) const
{
	int32 N = 0;
	for (int32 I = 0; I < Parts; ++I) { N += Part(I, T).bOn ? 1 : 0; }
	return N;
}

void FBSAssembleModel::PartsLandingWith(int32 Rank, int32& Out0, int32& Out1) const
{
	Out0 = Out1 = 0;
	for (int32 P = 0; P < Parts; ++P)
	{
		if (FBSAssembleTiming::LastPieceOfPart(P, Homes.Num(), Parts) == Rank)
		{
			Out0 = Out1 > 0 ? Out0 : P;
			Out1 = P + 1;
		}
	}
}

bool FBSAssembleModel::SawShot(float T, const FVector& Saws, FVector& OutEye) const
{
	if (T < JoinTime() || T >= RoarTime())
	{
		return false;
	}
	const float Push = FMath::Clamp((T - SpinStart()) / FMath::Max(SpinEnd() - SpinStart(), 0.01f), 0.f, 1.f);
	const double Dist = static_cast<double>(FMath::Lerp(Cfg.N(TEXT("spin.dist_m"), 4.4f), Cfg.N(TEXT("spin.dist_end_m"), 3.4f), Push)) * 100.0;
	const FVector Side(-Front.Y, Front.X, 0.0);
	OutEye = Saws + Front * Dist + Side * (static_cast<double>(Cfg.N(TEXT("spin.side_m"), 1.f)) * 100.0)
		+ FVector(0, 0, static_cast<double>(Cfg.N(TEXT("spin.up_m"), 0.5f)) * 100.0);
	return true;
}

float FBSAssembleModel::FrameM(float T) const
{
	return FMath::Lerp(Cfg.N(TEXT("frame_gather_m"), 22.f), Cfg.N(TEXT("frame_join_m"), 9.f), static_cast<float>(Built(T)) / static_cast<float>(Parts));
}
