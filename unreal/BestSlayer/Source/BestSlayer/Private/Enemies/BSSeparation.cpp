#include "Enemies/BSSeparation.h"

namespace
{
	/** Angle d'or (rad) : direction de repli, toujours la même, quand deux centres sont confondus. */
	constexpr double SeparationGoldenAngle = 2.39996;
	/** Sous cette distance (cm), deux centres sont confondus. */
	constexpr double SeparationSameSpotCm = 0.01;
}

bool FBSSeparation::IsSameSpot(const FVector& A, const FVector& B)
{
	return FVector(A.X - B.X, A.Y - B.Y, 0.0).Size() <= SeparationSameSpotCm;
}

void FBSSeparation::Sense(const FVector& Pos, const TArray<FVector>& Neighbours, double MinDist, double Lookahead, const TArray<int32>* Ranks)
{
	Aways.Reset();
	Push = FVector(0, 0, 0);
	const double Look = MinDist * FMath::Max(Lookahead, 1.0);
	for (int32 i = 0; i < Neighbours.Num(); ++i)
	{
		const FVector Off(Pos.X - Neighbours[i].X, Pos.Y - Neighbours[i].Y, 0.0);
		const double Dist = Off.Size();
		if (Dist >= Look)
		{
			continue;
		}
		const double Angle = SeparationGoldenAngle * static_cast<double>((Ranks != nullptr ? (*Ranks)[i] : i) + 1);
		const FVector Away = Dist > SeparationSameSpotCm ? Off / Dist : FVector(FMath::Cos(Angle), -FMath::Sin(Angle), 0.0);
		Aways.Add(Away);
		if (Dist < MinDist)
		{
			Push += Away * (MinDist - Dist);
		}
	}
}

FVector FBSSeparation::Apply(const FVector& Desired, double Gain) const
{
	if (Aways.IsEmpty())
	{
		return Desired;
	}
	FVector V(Desired.X, Desired.Y, 0.0);
	// Deux passes : retirer une composante peut en réintroduire une autre
	for (int32 Pass = 0; Pass < 2; ++Pass)
	{
		for (const FVector& Away : Aways)
		{
			const double Into = -FVector::DotProduct(V, Away);
			if (Into > 0.0)
			{
				V += Away * Into;
			}
		}
	}
	return V + Push * Gain;
}
