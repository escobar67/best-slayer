#include "Net/BSNetPlates.h"

void BSNetPlates::Stack(TArray<FBSNetPlateBox>& Boxes, float KeepPx)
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
		for (int32 Pass = 0; Pass < A; ++Pass) // au plus un saut par nom déjà posé
		{
			bool bMoved = false;
			for (int32 B = 0; B < A && !bMoved; ++B)
			{
				const FBSNetPlateBox& Other = Boxes[Order[B]];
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
