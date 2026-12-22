#include "Progression/BSPickupMath.h"

namespace BSPickupMathDetail
{
	double FlatSquared(const FVector& A, const FVector& B)
	{
		return FMath::Square(A.X - B.X) + FMath::Square(A.Y - B.Y);
	}
}

bool FBSMagnet::Step(FVector& Position, const FVector& Target, float RadiusCm, float Dt)
{
	const FVector To = Target - Position;
	const double Distance = To.Size();
	if (!bPulled && Distance < static_cast<double>(RadiusCm)) { bPulled = true; }
	if (!bPulled)
	{
		return false;
	}
	Speed = FMath::Min(Speed + AccelCm * Dt, MaxSpeedCm);
	const double Move = static_cast<double>(Speed * Dt);
	// Jamais au-delà de la cible : à 30 images/s l'objet ne tourne pas autour du héros
	Position = Move >= Distance ? Target : Position + To * (Move / Distance);
	return (Target - Position).Size() < static_cast<double>(CollectCm);
}

int32 BSPickupMath::NearestHero(const FVector& From, const TArray<FBSPickupHero>& Heroes)
{
	int32 Best = -1;
	double BestD = 0.0;
	for (int32 i = 0; i < Heroes.Num(); ++i)
	{
		const double D = BSPickupMathDetail::FlatSquared(Heroes[i].At, From);
		if (Best < 0 || (Heroes[i].bAlive && !Heroes[Best].bAlive) || (Heroes[i].bAlive == Heroes[Best].bAlive && D < BestD))
		{
			Best = i;
			BestD = D;
		}
	}
	return Best;
}

int32 BSPickupMath::MergeTarget(const FVector& Origin, const TArray<FBSGroundLot>& Lots, float RadiusCm, int32 MaxOnGround)
{
	const bool bFull = Lots.Num() >= MaxOnGround;
	int32 Best = -1;
	double BestD = static_cast<double>(RadiusCm) * static_cast<double>(RadiusCm);
	for (int32 i = 0; i < Lots.Num(); ++i)
	{
		const double D = BSPickupMathDetail::FlatSquared(Lots[i].At, Origin);
		if (Lots[i].bCompatible && (D <= BestD || (bFull && Best < 0)))
		{
			Best = i;
			BestD = D;
		}
	}
	return Best;
}

FVector BSPickupMath::Scatter(const FVector& Origin, int32 Index, float RadiusCm)
{
	const float Angle = 2.399963f * static_cast<float>(Index + 1) + static_cast<float>(Origin.X * 0.017 + Origin.Y * 0.023);
	return FVector(Origin.X + static_cast<double>(FMath::Cos(Angle) * RadiusCm), Origin.Y + static_cast<double>(FMath::Sin(Angle) * RadiusCm), Origin.Z);
}
