#include "Arena/BSDecorCells.h"

int32 FBSDecorCell::TriangleCount() const
{
	int32 Count = 0;
	for (const FBSDecorPart& Part : Parts) { Count += Part.Triangles.Num() / 3; }
	return Count;
}

namespace BSDecorCellsImpl
{
	struct FItem
	{
		FVector Center = FVector(0, 0, 0);
		int32 Source = 0;
		/** Premier indice du triangle dans sa section. */
		int32 First = 0;
	};

	void Grow(FVector& Min, FVector& Max, const FVector& P)
	{
		Min = FVector(FMath::Min(Min.X, P.X), FMath::Min(Min.Y, P.Y), FMath::Min(Min.Z, P.Z));
		Max = FVector(FMath::Max(Max.X, P.X), FMath::Max(Max.Y, P.Y), FMath::Max(Max.Z, P.Z));
	}

	/** Items : triangles de la cellule, rangés par section puis dans leur ordre d'origine. Slots : -1 partout, rendu pareil. */
	FBSDecorCell Close(const TArray<FBSDecorSource>& Sources, const TArray<FItem>& Items, TArray<TArray<int32>>& Slots)
	{
		FBSDecorCell Cell;
		bool bFirst = true;
		for (int32 I = 0; I < Items.Num();)
		{
			const int32 S = Items[I].Source;
			const FBSDecorSource& From = Sources[S];
			FBSDecorPart Part;
			Part.Id = From.Id;
			for (; I < Items.Num() && Items[I].Source == S; ++I)
			{
				for (int32 K = 0; K < 3; ++K)
				{
					const int32 Old = (*From.Triangles)[Items[I].First + K];
					int32& Slot = Slots[S][Old];
					if (Slot < 0)
					{
						Slot = Part.Vertices.Num();
						Part.Vertices.Add(Old);
						const FVector& P = (*From.Vertices)[Old];
						if (bFirst) { Cell.Min = P; Cell.Max = P; bFirst = false; }
						Grow(Cell.Min, Cell.Max, P);
					}
					Part.Triangles.Add(Slot);
				}
			}
			for (const int32 Old : Part.Vertices) { Slots[S][Old] = -1; }
			Cell.Parts.Add(Part);
		}
		return Cell;
	}

	void Cut(const TArray<FBSDecorSource>& Sources, const FBSDecorCellRule& Rule, TArray<FItem>& Items, TArray<TArray<int32>>& Slots, TArray<FBSDecorCell>& Out)
	{
		FVector Min = Items[0].Center, Max = Items[0].Center;
		for (const FItem& Item : Items) { Grow(Min, Max, Item.Center); }
		const FVector Size = Max - Min;
		const int32 Axis = Size.X >= Size.Y && Size.X >= Size.Z ? 0 : (Size.Y >= Size.Z ? 1 : 2);
		const auto Along = [Axis](const FVector& P) { return Axis == 0 ? P.X : (Axis == 1 ? P.Y : P.Z); };
		if (Items.Num() > Rule.MaxTriangles && Along(Size) > Rule.MinSizeCm)
		{
			// au milieu de la boîte, pas des triangles : une pièce très fine n'attire pas toutes les coupes.
			// Les deux côtés sont servis : le premier et le dernier triangle le long de l'axe sont de part et d'autre du milieu.
			const double Middle = (Along(Min) + Along(Max)) * 0.5;
			TArray<FItem> Low, High;
			for (const FItem& Item : Items) { (Along(Item.Center) < Middle ? Low : High).Add(Item); }
			Items.Empty();
			Cut(Sources, Rule, Low, Slots, Out);
			Cut(Sources, Rule, High, Slots, Out);
			return;
		}
		Out.Add(Close(Sources, Items, Slots));
	}
}

TArray<FBSDecorCell> BSDecorCells::Split(const TArray<FBSDecorSource>& Sources, const FBSDecorCellRule& Rule)
{
	using namespace BSDecorCellsImpl;
	TArray<FBSDecorCell> Out;
	TArray<TArray<int32>> Slots;
	TArray<FItem> Items;
	for (int32 S = 0; S < Sources.Num(); ++S)
	{
		const TArray<FVector>& V = *Sources[S].Vertices;
		const TArray<int32>& T = *Sources[S].Triangles;
		TArray<int32> Unused;
		Unused.Reserve(V.Num());
		for (int32 I = 0; I < V.Num(); ++I) { Unused.Add(-1); }
		Slots.Add(Unused);
		for (int32 I = 0; I + 2 < T.Num(); I += 3)
		{
			FItem Item;
			Item.Center = (V[T[I]] + V[T[I + 1]] + V[T[I + 2]]) / 3.0;
			Item.Source = S;
			Item.First = I;
			Items.Add(Item);
		}
	}
	if (Items.Num() > 0) { Cut(Sources, Rule, Items, Slots, Out); }
	return Out;
}
