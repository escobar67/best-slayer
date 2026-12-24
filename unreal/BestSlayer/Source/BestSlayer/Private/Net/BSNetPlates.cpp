#include "Net/BSNetPlates.h"

void BSNetPlates::Stack(TArray<FBSNetPlateBox>& Boxes, float KeepPx, const TArray<FBSNetPlateBox>& Taken)
{
	// Du plus bas au plus haut ; celui qui était monté compte comme un peu plus haut
	const auto Rank = [&Boxes, KeepPx](int32 I) { return Boxes[I].Y - (Boxes[I].Lift > 0.5f ? KeepPx : 0.f); };
	TArray<int32> Order;
	TArray<float> Ranks;
	for (int32 I = 0; I < Boxes.Num(); ++I)
	{
		Ranks.Add(Rank(I));
		Order.Add(I);
		for (int32 K = I; K > 0 && Ranks[Order[K]] > Ranks[Order[K - 1]]; --K)
		{
			const int32 Swap = Order[K];
			Order[K] = Order[K - 1];
			Order[K - 1] = Swap;
		}
	}
	for (int32 A = 0; A < Order.Num(); ++A)
	{
		FBSNetPlateBox& Box = Boxes[Order[A]];
		float Bottom = Box.Y;
		const int32 Set = A + Taken.Num();
		for (int32 Pass = 0; Pass < Set; ++Pass) // au plus un saut par place déjà prise
		{
			bool bMoved = false;
			for (int32 B = 0; B < Set && !bMoved; ++B)
			{
				const FBSNetPlateBox& Other = B < A ? Boxes[Order[B]] : Taken[B - A];
				const float OtherBottom = Other.Y - Other.Lift;
				if (FMath::Abs(Box.X - Other.X) < (Box.W + Other.W) * 0.5f && Bottom - Box.H < OtherBottom && Bottom > OtherBottom - Other.H)
				{
					Bottom = OtherBottom - Other.H;
					bMoved = true;
				}
			}
			if (!bMoved) { break; }
		}
		Box.Lift = Box.Y - Bottom;
	}
}

void BSNetPlates::Fan(TArray<FVector2D>& Ways, float GapDeg, int32 Fixed)
{
	const double Gap = FMath::DegreesToRadians(static_cast<double>(GapDeg));
	const auto Between = [](const FVector2D& From, const FVector2D& To)
	{
		return FMath::Atan2(From.X * To.Y - From.Y * To.X, From.X * To.X + From.Y * To.Y);
	};
	for (int32 I = FMath::Max(Fixed, 1); I < Ways.Num(); ++I)
	{
		double Turn = 0.0; // toujours du même côté : écarté d'un voisin, il ne retombe pas sur l'autre
		for (int32 Pass = 0; Pass < I; ++Pass)
		{
			for (int32 K = 0; K < I; ++K)
			{
				const double Off = Between(Ways[K], Ways[I]);
				if (FMath::Abs(Off) >= Gap - 1.e-6) { continue; }
				if (Turn == 0.0) { Turn = Off < 0.0 ? -1.0 : 1.0; }
				const double By = Turn * Gap - Off;
				Ways[I] = FVector2D(Ways[I].X * FMath::Cos(By) - Ways[I].Y * FMath::Sin(By), Ways[I].X * FMath::Sin(By) + Ways[I].Y * FMath::Cos(By));
			}
		}
	}
}

FVector2D BSNetPlates::EdgeSpot(const FVector2D& Way, const FEdgeFrame& Frame)
{
	const double Reach = FMath::Min(Frame.Screen.X * Frame.Wide / FMath::Max(FMath::Abs(Way.X), 0.001), Frame.Screen.Y * Frame.High / FMath::Max(FMath::Abs(Way.Y), 0.001));
	return FVector2D(Frame.Screen.X * 0.5 + Way.X * Reach, Frame.Screen.Y * 0.5 + Way.Y * Reach);
}

void BSNetPlates::EdgeLabels(TArray<FBSNetPlateBox>& Labels, const TArray<FVector2D>& Ways, const FEdgeFrame& Frame, float KeepPx,
	const TArray<FVector2D>& Avoid, float AvoidPx)
{
	// Moitié haute vue dans un miroir : Stack pousse toujours vers le haut, ici ce sera vers le centre
	for (const bool bHigh : {false, true})
	{
		TArray<FBSNetPlateBox> Half;
		TArray<int32> Who;
		for (int32 I = 0; I < Labels.Num(); ++I)
		{
			const FVector2D& Way = Ways[I];
			if ((Way.Y < 0.0) != bHigh) { continue; }
			FBSNetPlateBox Box = Labels[I];
			const FVector2D At = EdgeSpot(Way, Frame);
			const double Back = Frame.Inset + FMath::Abs(Way.X) * Box.W * 0.5 + FMath::Abs(Way.Y) * Box.H * 0.5;
			const double Middle = At.Y - Way.Y * Back;
			Box.X = static_cast<float>(At.X - Way.X * Back);
			Box.Y = static_cast<float>((bHigh ? -Middle : Middle) + Box.H * 0.5);
			Half.Add(Box);
			Who.Add(I);
		}
		TArray<FBSNetPlateBox> Taken;
		for (const FVector2D& Spot : Avoid)
		{
			FBSNetPlateBox Box;
			Box.X = static_cast<float>(Spot.X);
			Box.Y = static_cast<float>(bHigh ? -Spot.Y : Spot.Y) + AvoidPx;
			Box.W = Box.H = 2.f * AvoidPx;
			Taken.Add(Box);
		}
		Stack(Half, KeepPx, Taken);
		for (int32 K = 0; K < Who.Num(); ++K) { Labels[Who[K]] = Half[K]; }
	}
}

double BSNetPlates::LabelTop(const FBSNetPlateBox& Label, const FVector2D& Way)
{
	const double Low = static_cast<double>(Label.Y) - static_cast<double>(Label.Lift);
	return Way.Y < 0.0 ? -Low : Low - static_cast<double>(Label.H);
}
