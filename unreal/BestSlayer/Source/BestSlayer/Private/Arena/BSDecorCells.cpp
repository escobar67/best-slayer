#include "Arena/BSDecorCells.h"

#include <cmath>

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
		// un décor symétrique donne des égalités exactes, que le dernier bit d'un flottant ferait basculer : marge sur chaque choix
		constexpr double Tie = 0.0137;
		const int32 Axis = Size.X + Tie >= Size.Y && Size.X + Tie >= Size.Z ? 0 : (Size.Y + Tie >= Size.Z ? 1 : 2);
		const auto Along = [Axis](const FVector& P) { return Axis == 0 ? P.X : (Axis == 1 ? P.Y : P.Z); };
		if (Items.Num() > Rule.MaxTriangles && Along(Size) > Rule.MinSizeCm + Tie)
		{
			// au milieu de la boîte, pas des triangles : une pièce très fine n'attire pas toutes les coupes.
			// Les deux côtés sont servis : le premier et le dernier triangle le long de l'axe sont de part et d'autre du milieu.
			const double Middle = (Along(Min) + Along(Max)) * 0.5 + Tie;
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

namespace BSDecorKeyImpl
{
	/** À augmenter si la façon de fabriquer les maillages change (BSDecorNanite, build_cour.py > NANITE). */
	constexpr int64 DecorKeyVersion = 1;

	struct FDecorHash
	{
		uint64 Value = 1469598103934665603ull;

		void Add(int64 X)
		{
			for (int32 Byte = 0; Byte < 8; ++Byte)
			{
				Value = (Value ^ ((static_cast<uint64>(X) >> (Byte * 8)) & 0xffull)) * 1099511628211ull;
			}
		}

		/** Moyenne arrondie. Le décalage éloigne les valeurs rondes, fréquentes ici, du bord d'un arrondi. */
		void Mean(double Sum, int32 Count, double Step) { Add(static_cast<int64>(std::floor(Sum / FMath::Max(Count, 1) / Step + 0.3183))); }
	};
}

FString BSDecorCells::Key(const TArray<FBSDecorMeshPart>& Parts)
{
	using namespace BSDecorKeyImpl;
	FDecorHash H;
	H.Add(DecorKeyVersion);
	for (const FBSDecorMeshPart& Part : Parts)
	{
		H.Add(Part.Id);
		H.Add(Part.Vertices.Num());
		H.Add(Part.Triangles.Num());
		for (const int32 T : Part.Triangles) { H.Add(T); }
		// place et forme : chaque sommet pèse selon son rang, deux sommets échangés se voient
		const auto Sum = [&H](const TArray<FVector>& From, double Step)
		{
			FVector Plain(0, 0, 0), Ranked(0, 0, 0);
			for (int32 I = 0; I < From.Num(); ++I)
			{
				Plain = Plain + From[I];
				Ranked = Ranked + From[I] * (1.0 + (I % 97) * 0.01);
			}
			for (const FVector& S : {Plain, Ranked})
			{
				H.Mean(S.X, From.Num(), Step);
				H.Mean(S.Y, From.Num(), Step);
				H.Mean(S.Z, From.Num(), Step);
			}
		};
		Sum(Part.Vertices, 1e-5);
		Sum(Part.Normals, 1e-6);
		double R = 0.0, G = 0.0, B = 0.0, A = 0.0;
		for (const FLinearColor& C : Part.Colors) { R += C.R; G += C.G; B += C.B; A += C.A; }
		for (const double Channel : {R, G, B, A}) { H.Mean(Channel, Part.Colors.Num(), 1e-5); }
	}
	TCHAR Text[17] = {};
	for (int32 I = 0; I < 16; ++I)
	{
		Text[I] = TEXT("0123456789abcdef")[(H.Value >> (60 - 4 * I)) & 0xfull];
	}
	return FString(Text);
}
