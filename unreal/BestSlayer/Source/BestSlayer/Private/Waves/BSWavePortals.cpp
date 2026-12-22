#include "Waves/BSWavePortals.h"

#include "Progression/BSGameRng.h"

void FBSWavePortals::Setup(const FBSWaveTables& Tables, bool bInEndless)
{
	*this = FBSWavePortals();
	Tuning = Tables.Portals;
	bEndless = bInEndless;
	Points = bEndless && Tuning.EndlessPoints.Num() > 0 ? Tuning.EndlessPoints : Tables.GatePoints;
	for (int32 i = 0; i < Points.Num(); ++i)
	{
		LastUsed.Add(0);
	}
}

int32 FBSWavePortals::MaxVisible() const
{
	const int32 Cap = bEndless ? Tuning.EndlessMaxCount : Tuning.MaxCount;
	return FMath::Clamp(Tier.MaxVisible >= 0 ? Tier.MaxVisible : Tuning.MaxVisible, 1, FMath::Max(Cap, 1));
}

TArray<int32> FBSWavePortals::BeginWave(int32 Wave, const TArray<FVector2D>& Heroes, FBSGameRng& Spawns, const IBSWaveGround& Ground)
{
	UsedLastWave = UsedThisWave;
	UsedThisWave.Reset();
	bRunning = true;
	Tier = FBSWavePortalStep();
	int32 BestFrom = -1;
	const TArray<FBSWavePortalStep>& Tiers = bEndless && Tuning.EndlessByWave.Num() > 0 ? Tuning.EndlessByWave : Tuning.ByWave;
	for (const FBSWavePortalStep& S : Tiers)
	{
		if (S.FromWave <= Wave && S.FromWave > BestFrom)
		{
			Tier = S;
			BestFrom = S.FromWave;
		}
	}
	const int32 Lo = Tier.ActiveMin >= 0 ? Tier.ActiveMin : Tuning.ActiveMin;
	const int32 Hi = FMath::Max(Tier.ActiveMax >= 0 ? Tier.ActiveMax : Tuning.ActiveMax, Lo);
	Target = FMath::Clamp(Spawns.IntRange(Lo, Hi), 1, MaxVisible());
	return Fill(Heroes, Spawns, Ground);
}

TArray<int32> FBSWavePortals::Stop()
{
	bRunning = false;
	TArray<int32> Out;
	for (FPortal& P : Portals)
	{
		if (P.State != EState::Closing)
		{
			P.State = EState::Closing;
			P.Time = 0.0;
			Out.Add(P.Id);
		}
	}
	return Out;
}

FBSWavePortals::FChanges FBSWavePortals::Step(double Dt, const TArray<FVector2D>& Heroes, FBSGameRng& Spawns, const IBSWaveGround& Ground)
{
	FChanges Out;
	for (FPortal& P : Portals)
	{
		P.Time += Dt;
		if (P.State == EState::Warn)
		{
			if (P.Time >= Tuning.WarnTime)
			{
				P.State = EState::Open;
				P.Time = 0.0;
				Out.Open.Add(P.Id);
			}
		}
		else if (P.State == EState::Open)
		{
			P.Life += Dt;
			P.Blocked = HeroNear(P.Id, Heroes, Tuning.HeroWaitDistance) ? P.Blocked + Dt : 0.0;
			if (bRunning && (P.Life >= P.MaxLife || P.Blocked >= Tuning.BlockedCloseTime))
			{
				P.State = EState::Closing;
				P.Time = 0.0;
				Out.Close.Add(P.Id);
			}
		}
	}
	const double CloseTime = Tuning.CloseTime;
	Portals.RemoveAll([CloseTime](const FPortal& P) { return P.State == EState::Closing && P.Time >= CloseTime; });
	if (bRunning)
	{
		Out.Warn = Fill(Heroes, Spawns, Ground);
	}
	return Out;
}

int32 FBSWavePortals::ReadyGate(const TArray<FVector2D>& Heroes)
{
	TArray<int32> Open;
	for (const FPortal& P : Portals)
	{
		if (P.State == EState::Open)
		{
			Open.Add(P.Id);
		}
	}
	for (int32 K = 0; K < Open.Num(); ++K)
	{
		const int32 Id = Open[(Cursor + K) % Open.Num()];
		if (!HeroNear(Id, Heroes, Tuning.HeroWaitDistance))
		{
			Cursor += K + 1;
			return Id;
		}
	}
	return -1;
}

bool FBSWavePortals::NoteGroup(int32 Id)
{
	for (FPortal& P : Portals)
	{
		if (P.Id == Id && P.State == EState::Open)
		{
			++P.Groups;
			if (P.Groups >= Tuning.GroupsPerGate)
			{
				P.State = EState::Closing;
				P.Time = 0.0;
				return true;
			}
		}
	}
	return false;
}

TArray<int32> FBSWavePortals::Fill(const TArray<FVector2D>& Heroes, FBSGameRng& Spawns, const IBSWaveGround& Ground)
{
	TArray<int32> Out;
	int32 Living = 0;
	for (const FPortal& P : Portals)
	{
		Living += P.State != EState::Closing ? 1 : 0;
	}
	while (Living < Target && Portals.Num() < MaxVisible())
	{
		const int32 Id = Choose(Heroes, Spawns, Ground);
		if (Id < 0)
		{
			break;
		}
		FPortal P;
		P.Id = Id;
		P.MaxLife = Tuning.MaxLife * (1.0 - FMath::Clamp(Tuning.MaxLifeJitter, 0.0, 0.9) * Spawns.Float01());
		Portals.Add(P);
		UsedThisWave.Add(Id);
		LastUsed[Id] = ++OpenedCount;
		Out.Add(Id);
		++Living;
	}
	return Out;
}

int32 FBSWavePortals::Choose(const TArray<FVector2D>& Heroes, FBSGameRng& Spawns, const IBSWaveGround& Ground) const
{
	TArray<int32> Base;
	for (int32 i = 0; i < Points.Num(); ++i)
	{
		bool bShown = false;
		for (const FPortal& P : Portals)
		{
			bShown = bShown || P.Id == i;
		}
		if (!bShown && !HeroNear(i, Heroes, Tuning.HeroMinDistance) && Ground.IsFree(Points[i]))
		{
			Base.Add(i);
		}
	}
	if (Base.Num() == 0)
	{
		return -1;
	}
	// Ni dans la vague ni dans la précédente, puis pas dans la vague, puis les moins récents
	TArray<int32> Fresh;
	for (const int32 I : Base)
	{
		if (!UsedThisWave.Contains(I) && !UsedLastWave.Contains(I)) { Fresh.Add(I); }
	}
	if (Fresh.Num() == 0)
	{
		for (const int32 I : Base)
		{
			if (!UsedThisWave.Contains(I)) { Fresh.Add(I); }
		}
	}
	if (Fresh.Num() == 0)
	{
		int32 Oldest = LastUsed[Base[0]];
		for (const int32 I : Base) { Oldest = FMath::Min(Oldest, LastUsed[I]); }
		for (const int32 I : Base)
		{
			if (LastUsed[I] == Oldest) { Fresh.Add(I); }
		}
	}
	TArray<int32> Apart;
	for (const int32 I : Fresh)
	{
		bool bApart = true;
		for (const FPortal& P : Portals)
		{
			bApart = bApart && BSWavePlacer::Distance(Points[I], Points[P.Id]) >= Tuning.MinSeparation;
		}
		if (bApart) { Apart.Add(I); }
	}
	const TArray<int32>& From = Apart.Num() > 0 ? Apart : Fresh;
	return From[Spawns.PickIndex(From.Num())];
}

bool FBSWavePortals::HeroNear(int32 Id, const TArray<FVector2D>& Heroes, double Distance) const
{
	return BSWavePlacer::Nearest(Points[Id], Heroes) < Distance;
}
