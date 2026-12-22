#include "Presentation/BSScrapPlan.h"

#include "Progression/BSGameRng.h"

namespace BSScrapPlanDetail
{
	constexpr double ScrapTau = 6.283185307179586;
	constexpr double ScrapPi = 3.141592653589793;

	FString Sub(const TCHAR* Array, int32 Index, const TCHAR* Field)
	{
		return FBSFlatJson::Key(FString(Array), Index) + TEXT(".") + Field;
	}

	FVector2D Polar(double Angle, double Radius)
	{
		return FVector2D(FMath::Cos(Angle) * Radius, FMath::Sin(Angle) * Radius);
	}

	double Gap(const FVector2D& A, const FVector2D& B)
	{
		const double X = A.X - B.X, Y = A.Y - B.Y;
		return FMath::Sqrt(X * X + Y * Y);
	}

	double Foot(const FVector& SizeM)
	{
		return FMath::Sqrt(SizeM.X * SizeM.X + SizeM.Y * SizeM.Y) * 0.5;
	}

	FVector2D Flat(const FBSScrapSpot& Spot)
	{
		return FVector2D(Spot.AtM.X, Spot.AtM.Y);
	}

	bool FarFrom(const TArray<FBSScrapSpot>& Others, const FVector2D& Pos, double Spacing)
	{
		for (const FBSScrapSpot& O : Others)
		{
			if (Gap(Pos, Flat(O)) < Spacing) { return false; }
		}
		return true;
	}
}

namespace BSScrapPlan
{
	using namespace BSScrapPlanDetail;

	uint64 SeedOf(uint64 MatchSeed)
	{
		return FBSRngStreams::DeriveSeed(MatchSeed, TEXT("recycleur"));
	}

	TArray<FBSScrapSpot> PlanBig(uint64 Seed, const FBSVfxSheet& Scraps, const FAround& Around, FFree IsFree)
	{
		FBSGameRng Rng(Seed);
		TArray<FBSScrapSpot> Out;
		const double Passage = Scraps.N(TEXT("passage_m"), 3.f);
		const int32 Attempts = Scraps.I(TEXT("attempts"), 60);
		const int32 Count = Scraps.Json.ArrayNum(TEXT("big"));
		for (int32 I = 0; I < Count; ++I)
		{
			FBSScrapSpot S;
			S.bBig = true;
			S.Model = Scraps.Json.TextOr(Sub(TEXT("big"), I, TEXT("model")), FString());
			// JSON Godot (x, y haut, z) → m Unreal (x, y à plat, z haut)
			S.SizeM = FVector(Scraps.N(Sub(TEXT("big"), I, TEXT("size.0")), 2.f), Scraps.N(Sub(TEXT("big"), I, TEXT("size.2")), 1.2f),
				Scraps.N(Sub(TEXT("big"), I, TEXT("size.1")), 0.8f));
			const double R0 = Around.R1 > 0.f ? Around.R0 : Scraps.N(Sub(TEXT("big"), I, TEXT("radius.0")), 8.f);
			const double R1 = Around.R1 > 0.f ? Around.R1 : Scraps.N(Sub(TEXT("big"), I, TEXT("radius.1")), 15.f);
			const double Half = Foot(S.SizeM);
			for (int32 Try = 0; Try < Attempts; ++Try)
			{
				const double A = Rng.RangeF(0.0, ScrapTau);
				const FVector2D Step = Polar(A, Rng.RangeF(R0, R1));
				const FVector2D Pos(Around.CenterM.X + Step.X, Around.CenterM.Y + Step.Y);
				S.YawRad = static_cast<float>(Rng.RangeF(0.0, ScrapPi));
				bool bOk = Gap(Pos, FVector2D(0.0, 0.0)) - Half >= Around.ClearM;
				for (const FBSScrapSpot& O : Out)
				{
					bOk = bOk && Gap(Pos, Flat(O)) >= Half + Foot(O.SizeM) + Passage;
				}
				for (const FVector2D& P : Around.Avoid)
				{
					bOk = bOk && Gap(Pos, P) >= Half + Around.AvoidM;
				}
				if (bOk && IsFree(Pos, S.SizeM, S.YawRad))
				{
					S.AtM = FVector(Pos.X, Pos.Y, 0.0);
					Out.Add(S);
					break;
				}
			}
		}
		return Out;
	}

	TArray<FBSScrapSpot> PlanFloor(uint64 Seed, const FBSVfxSheet& Scraps, const TArray<FVector2D>& Avoid, FFree IsFree)
	{
		TArray<FBSScrapSpot> Out;
		const int32 Models = Scraps.Json.ArrayNum(TEXT("floor.models"));
		if (Models == 0)
		{
			return Out;
		}
		FBSGameRng Rng(Seed ^ 0xF1002ull);
		const int32 Count = Rng.IntRange(Scraps.I(TEXT("floor.count_min"), 6), Scraps.I(TEXT("floor.count_max"), 8));
		const double Spacing = Scraps.N(TEXT("floor.spacing_m"), 4.f);
		const double Print = Scraps.N(TEXT("floor.footprint_m"), 1.f);
		const double R0 = FMath::Max(static_cast<double>(Scraps.N(TEXT("floor.radius.0"), 13.f)), Scraps.N(TEXT("center_clear_m"), 0.f) + Print);
		const double R1 = Scraps.N(TEXT("floor.radius.1"), 22.f);
		const double S0 = Scraps.N(TEXT("floor.scale.0"), 0.4f);
		const double S1 = Scraps.N(TEXT("floor.scale.1"), 0.55f);
		const int32 Tries = FMath::Max(Scraps.I(TEXT("floor.attempts_per_sector"), 20), 1);
		const double Turn = Rng.RangeF(0.0, ScrapTau);
		const auto TryAt = [&](double Angle)
		{
			const FVector2D Pos = Polar(Angle, Rng.RangeF(R0, R1));
			FBSScrapSpot S;
			S.YawRad = static_cast<float>(Rng.RangeF(0.0, ScrapTau));
			S.Scale = static_cast<float>(Rng.RangeF(S0, S1));
			S.Model = Scraps.Json.TextOr(FBSFlatJson::Key(TEXT("floor.models"), Rng.IntRange(0, Models - 1)), FString());
			bool bOk = FarFrom(Out, Pos, Spacing);
			for (const FVector2D& P : Avoid)
			{
				bOk = bOk && Gap(Pos, P) >= Spacing;
			}
			if (!bOk || !IsFree(Pos, FVector(Print, Print, 0.5), S.YawRad))
			{
				return false;
			}
			S.AtM = FVector(Pos.X, Pos.Y, 0.0);
			Out.Add(S);
			return true;
		};
		for (int32 Sector = 0; Sector < Count; ++Sector)
		{
			for (int32 Try = 0; Try < Tries; ++Try)
			{
				if (TryAt(Turn + ScrapTau * (static_cast<double>(Sector) + Rng.RangeF(0.1, 0.9)) / static_cast<double>(Count))) { break; }
			}
		}
		// Un secteur bouché ne fait pas tomber le compte : rattrapage n'importe où dans l'anneau
		for (int32 Spare = Tries * Count; Out.Num() < Count && Spare > 0; --Spare)
		{
			TryAt(Rng.RangeF(0.0, ScrapTau));
		}
		return Out;
	}

	TArray<FBSScrapSpot> PlanDecor(uint64 Seed, const FBSVfxSheet& Scraps, float EdgeM, FTop TopAt)
	{
		TArray<FBSScrapSpot> Out;
		const int32 Models = Scraps.Json.ArrayNum(TEXT("decor.models"));
		if (Models == 0)
		{
			return Out;
		}
		FBSGameRng Rng(Seed ^ 0x5EEDull);
		const int32 Count = Rng.IntRange(Scraps.I(TEXT("decor.count_min"), 6), Scraps.I(TEXT("decor.count_max"), 8));
		const double Reach0 = Scraps.N(TEXT("decor.beyond_edge_m.0"), 1.f);
		const double Reach1 = Scraps.N(TEXT("decor.beyond_edge_m.1"), 12.f);
		const float MinHeight = Scraps.N(TEXT("decor.min_height_m"), 1.4f);
		const double Spacing = Scraps.N(TEXT("decor.spacing_m"), 5.f);
		const int32 Tries = FMath::Max(Scraps.I(TEXT("decor.attempts_per_sector"), 24), 2);
		const double Turn = Rng.RangeF(0.0, ScrapTau);
		for (int32 Sector = 0; Sector < Count; ++Sector)
		{
			for (int32 Try = 0; Try < Tries; ++Try)
			{
				const double A = Turn + ScrapTau * (static_cast<double>(Sector) + Rng.RangeF(0.1, 0.9)) / static_cast<double>(Count);
				const double R = static_cast<double>(EdgeM) + Rng.RangeF(Reach0, Reach1);
				// Aire carrée : la distance se compte au bord du carré, sinon un morceau tomberait dedans en diagonale
				const FVector2D Pos = Polar(A, R / FMath::Max(FMath::Abs(FMath::Cos(A)), FMath::Abs(FMath::Sin(A))));
				FBSScrapSpot S;
				S.Model = Scraps.Json.TextOr(FBSFlatJson::Key(TEXT("decor.models"), Rng.IntRange(0, Models - 1)), FString());
				S.YawRad = static_cast<float>(Rng.RangeF(0.0, ScrapTau));
				S.Scale = static_cast<float>(Rng.RangeF(Scraps.N(TEXT("decor.scale.0"), 0.5f), Scraps.N(TEXT("decor.scale.1"), 0.75f)));
				S.TiltRad = static_cast<float>(Rng.RangeF(-0.25, 0.25));
				float Height = 0.f;
				// Une surface basse ne passe qu'en dernier recours : perchés, ils se voient de loin
				if (!TopAt(Pos, Height) || (Height < MinHeight && Try < Tries / 2) || !FarFrom(Out, Pos, Spacing))
				{
					continue;
				}
				S.AtM = FVector(Pos.X, Pos.Y, Height);
				Out.Add(S);
				break;
			}
		}
		return Out;
	}
}
