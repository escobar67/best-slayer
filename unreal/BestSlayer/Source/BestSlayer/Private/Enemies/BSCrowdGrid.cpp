#include "Enemies/BSCrowdGrid.h"

namespace BSCrowdGridDetail
{
	/** Côté d'une case (cm) : un peu plus que la portée des voisins, pour ne lire que neuf cases. */
	constexpr double CellCm = 300.0;
	/** Une puissance de deux : une vague de 60 ennemis remplit rarement deux fois la même entrée. */
	constexpr int32 Buckets = 256;
}

FBSCrowdGrid::FBSCrowdGrid()
{
	Heads.Reserve(BSCrowdGridDetail::Buckets);
	for (int32 I = 0; I < BSCrowdGridDetail::Buckets; ++I) { Heads.Add(-1); }
}

int32 FBSCrowdGrid::CellOf(double DistCm)
{
	return static_cast<int32>(FMath::FloorToInt(DistCm / BSCrowdGridDetail::CellCm));
}

int32 FBSCrowdGrid::BucketOf(int32 X, int32 Y)
{
	const uint32 Mixed = static_cast<uint32>(X) * 73856093u ^ static_cast<uint32>(Y) * 19349663u;
	return static_cast<int32>(Mixed & static_cast<uint32>(BSCrowdGridDetail::Buckets - 1));
}

void FBSCrowdGrid::Link(int32 Id)
{
	const int32 Bucket = BucketOf(Slots[Id].CellX, Slots[Id].CellY);
	Slots[Id].Prev = -1;
	Slots[Id].Next = Heads[Bucket];
	if (Heads[Bucket] >= 0) { Slots[Heads[Bucket]].Prev = Id; }
	Heads[Bucket] = Id;
}

void FBSCrowdGrid::Unlink(int32 Id)
{
	const FSlot& Slot = Slots[Id];
	if (Slot.Prev >= 0) { Slots[Slot.Prev].Next = Slot.Next; }
	else { Heads[BucketOf(Slot.CellX, Slot.CellY)] = Slot.Next; }
	if (Slot.Next >= 0) { Slots[Slot.Next].Prev = Slot.Prev; }
}

int32 FBSCrowdGrid::Add(const FVector& Pos)
{
	int32 Id = Slots.Num();
	if (Free.Num() > 0)
	{
		Id = Free.Last();
		Free.RemoveAt(Free.Num() - 1);
	}
	else
	{
		Slots.Add(FSlot());
	}
	Slots[Id].Arrival = Arrivals++;
	Slots[Id].CellX = CellOf(Pos.X);
	Slots[Id].CellY = CellOf(Pos.Y);
	Link(Id);
	++Live;
	return Id;
}

void FBSCrowdGrid::Move(int32 Id, const FVector& Pos)
{
	const int32 X = CellOf(Pos.X);
	const int32 Y = CellOf(Pos.Y);
	if (Id < 0 || Id >= Slots.Num() || Slots[Id].Arrival < 0 || (Slots[Id].CellX == X && Slots[Id].CellY == Y)) { return; }
	Unlink(Id);
	Slots[Id].CellX = X;
	Slots[Id].CellY = Y;
	Link(Id);
}

void FBSCrowdGrid::Remove(int32 Id)
{
	if (Id < 0 || Id >= Slots.Num() || Slots[Id].Arrival < 0) { return; }
	Unlink(Id);
	Slots[Id].Arrival = -1;
	Free.Add(Id);
	--Live;
}

void FBSCrowdGrid::Around(int32 Self, const FVector& Pos, double RadiusCm, TArray<int32>& OutIds) const
{
	OutIds.Reset();
	const int32 X0 = CellOf(Pos.X - RadiusCm), X1 = CellOf(Pos.X + RadiusCm);
	const int32 Y0 = CellOf(Pos.Y - RadiusCm), Y1 = CellOf(Pos.Y + RadiusCm);
	for (int32 X = X0; X <= X1; ++X)
	{
		for (int32 Y = Y0; Y <= Y1; ++Y)
		{
			for (int32 Id = Heads[BucketOf(X, Y)]; Id >= 0; Id = Slots[Id].Next)
			{
				if (Id != Self && Slots[Id].CellX == X && Slots[Id].CellY == Y) { OutIds.Add(Id); }
			}
		}
	}
	OutIds.Sort([this](int32 A, int32 B) { return Slots[A].Arrival < Slots[B].Arrival; });
}
