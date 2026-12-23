#include "PvP/BSPvpWavePacer.h"

#include "Progression/BSGameRng.h"
#include "PvP/BSPvpMatchState.h"

bool FBSPvpWavePacer::NextDue(float AgeS, float ClearS, float EarlyS, float MaxS)
{
	return (ClearS >= 0.f && ClearS >= EarlyS) || AgeS >= MaxS;
}

int32 FBSPvpWavePacer::Wave(EBSPvpTeam Zone) const
{
	return Zones[BSPvpTeams::Index(Zone)].Wave;
}

int32 FBSPvpWavePacer::MaxWave() const
{
	return FMath::Max(Zones[0].Wave, Zones[1].Wave);
}

int32 FBSPvpWavePacer::Queued(EBSPvpTeam Zone) const
{
	return Zones[BSPvpTeams::Index(Zone)].Queue.Num();
}

bool FBSPvpWavePacer::DoneSpawning(EBSPvpTeam Zone, int32 AnnouncedOfWave) const
{
	return Queued(Zone) == 0 && AnnouncedOfWave == 0;
}

const FString& FBSPvpWavePacer::Special(EBSPvpTeam Zone) const
{
	static const FString None;
	const int32 W = Wave(Zone);
	return Drawn.IsValidIndex(W - 1) ? Drawn[W - 1].Special : None;
}

int32 FBSPvpWavePacer::MaxAlive(EBSPvpTeam Zone, float ClockS, int32 TeamSize) const
{
	const FBSWaveSpecial* Row = Tables.FindSpecial(Special(Zone));
	const int32 Cap = BSWaveSchedule::MaxAlive(static_cast<double>(ClockS) / 60.0, TeamSize, Row ? Row->AliveMult : 1.0, Tables);
	return FMath::Min(Cap, Match.MaxAlivePerHalf);
}

FVector2D FBSPvpWavePacer::ReleaseSpot(EBSPvpTeam Zone, const FVector2D& Point, const FBSPvpPacerInput& In) const
{
	TArray<FVector2D> Near;
	const EBSPvpZone Mine = Zone == EBSPvpTeam::Rouge ? EBSPvpZone::Rouge : EBSPvpZone::Bleu;
	for (int32 i = 0; i < In.LivingHeroes.Num(); ++i)
	{
		if (In.HeroZones.IsValidIndex(i) && In.HeroZones[i] == Mine)
		{
			Near.Add(In.LivingHeroes[i]);
		}
	}
	const FVector2D Folded = BSDebordementRules::Fold(Point, Zone, Deb, Half);
	return BSDebordementRules::Fold(BSWavePlacer::KeepAway(Folded, Near, Tables.SpawnMinDistance, Tables), Zone, Deb, Half);
}

void FBSPvpWavePacer::Begin(const FBSPvpPacerInput& In, FBSPvpPacerOutput& Out)
{
	Next(EBSPvpTeam::Rouge, In, Out);
	Next(EBSPvpTeam::Bleu, In, Out);
}

void FBSPvpWavePacer::Next(EBSPvpTeam Zone, const FBSPvpPacerInput& In, FBSPvpPacerOutput& Out)
{
	if (!In.WavesRng || !In.SpawnsRng)
	{
		return;
	}
	FZone& Z = Zones[BSPvpTeams::Index(Zone)];
	const int32 W = Z.Wave + 1;
	while (Drawn.Num() < W)
	{
		const int32 N = Drawn.Num() + 1;
		FDrawn Fresh;
		Fresh.Special = BSWaveSchedule::PickSpecial(N, Streak, false, Tables, *In.WavesRng);
		Fresh.Queue = BSWaveCompose::Compose(N, Fresh.Special, In.TeamSize, Tables, *In.WavesRng, *In.SpawnsRng);
		Drawn.Add(Fresh);
	}
	Z.Queue = Drawn[W - 1].Queue;
	Z.Wave = W;
	Z.Age = 0.f;
	Z.ClearAge = -1.f;
	Z.GroupTimer = 0.f;
	FBSPvpPacerOutput::FStarted Started;
	Started.Zone = Zone;
	Started.Wave = W;
	Started.Special = Drawn[W - 1].Special;
	Out.Started.Add(Started);
}

int32 FBSPvpWavePacer::SpawnStep(EBSPvpTeam Zone, float Dt, const FBSPvpPacerInput& In, FBSPvpPacerOutput& Out)
{
	const int32 I = BSPvpTeams::Index(Zone);
	FZone& Z = Zones[I];
	if (Z.Queue.IsEmpty() || In.LivingHeroes.IsEmpty() || !In.SpawnsRng || !In.Ground)
	{
		return 0;
	}
	Z.GroupTimer -= Dt;
	if (Z.GroupTimer > 0.f || In.Room[I] <= 0)
	{
		return 0;
	}
	Z.GroupTimer = Match.GroupIntervalS;
	const FBSWaveEntry First = Z.Queue[0];
	const int32 Size = FMath::Min(First.bElite ? 1 : In.SpawnsRng->IntRange(1, Match.GroupSizeMax), In.Room[I]);
	const FVector2D Anchor = In.LivingHeroes[BSWavePlacer::AnchorIndex(AnchorCursor, In.LivingHeroes.Num())];
	++AnchorCursor;
	const FVector2D Center = ReleaseSpot(Zone,
		BSWavePlacer::PickOnRing(Anchor, In.LivingHeroes, In.Hazards, Tables, *In.SpawnsRng, *In.Ground), In);
	int32 Placed = 0;
	while (Placed < Size && !Z.Queue.IsEmpty())
	{
		const FBSWaveEntry Entry = Z.Queue[0];
		if (Placed > 0 && (Entry.bElite || Entry.TypeId != First.TypeId))
		{
			break;
		}
		Z.Queue.RemoveAt(0);
		FVector2D At = Center;
		if (Placed > 0)
		{
			At = ReleaseSpot(Zone,
				BSWavePlacer::GroupMember(Center, In.LivingHeroes, In.Hazards, Tables, *In.SpawnsRng, *In.Ground), In);
		}
		FBSPvpWaveOrder Order;
		Order.Entry = Entry;
		Order.Zone = Zone;
		Order.Wave = Z.Wave;
		Order.At = BSWavePlacer::ClampToArena(At, Tables);
		Out.Orders.Add(Order);
		++Placed;
	}
	if (Placed > 0)
	{
		Out.GroupCenters.Add(BSWavePlacer::ClampToArena(Center, Tables));
	}
	return Placed;
}

void FBSPvpWavePacer::Step(float Dt, const FBSPvpPacerInput& In, FBSPvpPacerOutput& Out)
{
	for (int32 I = 0; I < 2; ++I)
	{
		const EBSPvpTeam Zone = BSPvpTeams::At(I);
		FZone& Z = Zones[I];
		Z.Age += Dt;
		const int32 Fresh = SpawnStep(Zone, Dt, In, Out);
		if (Z.ClearAge >= 0.f)
		{
			Z.ClearAge += Dt;
		}
		else if (Z.Wave > 0 && DoneSpawning(Zone, In.AnnouncedOfWave[I] + Fresh) && In.AliveOfWave[I] == 0)
		{
			Z.ClearAge = 0.f;
			FBSPvpPacerOutput::FCleared Cleared;
			Cleared.Zone = Zone;
			Cleared.Wave = Z.Wave;
			Out.Cleared.Add(Cleared);
		}
		if (NextDue(Z.Age, Z.ClearAge, Match.EarlyBreakS, Match.MaxWaveTimeS))
		{
			Next(Zone, In, Out);
		}
	}
}
