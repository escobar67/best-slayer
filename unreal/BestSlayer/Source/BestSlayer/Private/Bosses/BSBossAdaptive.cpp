#include "Bosses/BSBossAdaptive.h"

#include "Hero/Common/BSFlatJson.h"

namespace BSBossAdaptiveDetail
{
	/** Ordre fixe : à part égale, le résultat ne dépend pas de l'ordre des esquives. */
	constexpr EBSDodgeHabit Habits[] = {EBSDodgeHabit::Left, EBSDodgeHabit::Right, EBSDodgeHabit::Back, EBSDodgeHabit::Forward};
	constexpr double Slack = 0.0001;
}

const TCHAR* FBSBossAdaptive::HabitKey(EBSDodgeHabit Habit)
{
	switch (Habit)
	{
	case EBSDodgeHabit::Left: return TEXT("dodge_left");
	case EBSDodgeHabit::Right: return TEXT("dodge_right");
	case EBSDodgeHabit::Back: return TEXT("dodge_back");
	case EBSDodgeHabit::Forward: return TEXT("dodge_forward");
	default: return TEXT("");
	}
}

bool FBSBossCounters::HasAny() const
{
	for (const FName& Attack : Attacks)
	{
		if (!Attack.IsNone()) { return true; }
	}
	return false;
}

FBSBossCounters FBSBossCounters::Load(const FBSFlatJson& Bosses, const FString& BossKey)
{
	FBSBossCounters Out;
	for (const EBSDodgeHabit Habit : BSBossAdaptiveDetail::Habits)
	{
		const FString Attack = Bosses.TextOr(BossKey + TEXT(".adaptive.counters.") + FBSBossAdaptive::HabitKey(Habit), FString());
		if (!Attack.IsEmpty()) { Out.Attacks[static_cast<int32>(Habit)] = FName(*Attack); }
	}
	return Out;
}

FBSBossAdaptiveConfig FBSBossAdaptiveConfig::Load(const FBSFlatJson& Bosses)
{
	FBSBossAdaptiveConfig Out;
	if (!Bosses.HasObject(TEXT("adaptive")))
	{
		return Out;
	}
	Out.bEnabled = Bosses.BoolOr(TEXT("adaptive.enabled"), true);
	Out.MinObservations = Bosses.NumberOr(TEXT("adaptive.min_observations"), 12.f);
	Out.Threshold = Bosses.NumberOr(TEXT("adaptive.threshold"), 0.55f);
	Out.ForceMax = Bosses.NumberOr(TEXT("adaptive.force_max"), 1.f);
	Out.SecondForce = Bosses.NumberOr(TEXT("adaptive.second_force"), 0.6f);
	Out.MaxHabits = Bosses.IntOr(TEXT("adaptive.max_habits"), 2);
	Out.DecayPeriodS = Bosses.NumberOr(TEXT("adaptive.decay_period"), 180.f);
	Out.DecayFactor = Bosses.NumberOr(TEXT("adaptive.decay_factor"), 0.5f);
	Out.DeadZone = Bosses.NumberOr(TEXT("adaptive.dead_zone"), 0.3f);
	return Out;
}

EBSDodgeHabit FBSBossAdaptive::Classify(const FVector2D& Move, double DeadZone)
{
	if (Move.Size() < DeadZone)
	{
		return EBSDodgeHabit::None;
	}
	if (FMath::Abs(Move.X) > FMath::Abs(Move.Y))
	{
		return Move.X > 0.0 ? EBSDodgeHabit::Right : EBSDodgeHabit::Left;
	}
	return Move.Y > 0.0 ? EBSDodgeHabit::Back : EBSDodgeHabit::Forward;
}

FVector2D FBSBossAdaptive::CameraMove(const FVector& WorldMove, float YawDeg)
{
	const double Yaw = FMath::DegreesToRadians(static_cast<double>(YawDeg));
	const double C = FMath::Cos(Yaw);
	const double S = FMath::Sin(Yaw);
	return FVector2D(WorldMove.Y * C - WorldMove.X * S, -(WorldMove.X * C + WorldMove.Y * S));
}

double FBSBossAdaptive::ForceFor(double Share, double Threshold, double ForceMax)
{
	return Threshold >= 1.0 ? 0.0 : FMath::Clamp((Share - Threshold) / (1.0 - Threshold), 0.0, 1.0) * ForceMax;
}

double FBSBossAdaptive::WeightMult(const TArray<FBSBossHabit>& Known, const FBSBossCounters& Counters, FName Attack)
{
	double Out = 1.0;
	for (const FBSBossHabit& H : Known)
	{
		if (!Attack.IsNone() && Counters.Of(H.Habit) == Attack) { Out = FMath::Max(Out, 1.0 + H.Force); }
	}
	return Out;
}

const FBSBossAdaptive::FEntry* FBSBossAdaptive::Find(int32 Slot) const
{
	for (const FEntry& E : Entries)
	{
		if (E.Slot == Slot) { return &E; }
	}
	return nullptr;
}

FBSBossAdaptive::FEntry& FBSBossAdaptive::Entry(int32 Slot)
{
	for (FEntry& E : Entries)
	{
		if (E.Slot == Slot) { return E; }
	}
	FEntry& New = Entries.AddDefaulted_GetRef();
	New.Slot = Slot;
	return New;
}

EBSDodgeHabit FBSBossAdaptive::RecordDodge(int32 Slot, const FVector2D& Move)
{
	const EBSDodgeHabit Habit = Slot < 1 ? EBSDodgeHabit::None : Classify(Move, Config.DeadZone);
	if (Habit != EBSDodgeHabit::None) { Entry(Slot).Counts[static_cast<int32>(Habit)] += 1.0; }
	return Habit;
}

void FBSBossAdaptive::Advance(double Seconds)
{
	if (Config.DecayPeriodS <= 0.0)
	{
		return;
	}
	ClockS += Seconds;
	while (ClockS >= Config.DecayPeriodS)
	{
		ClockS -= Config.DecayPeriodS;
		for (FEntry& E : Entries)
		{
			for (double& Count : E.Counts) { Count *= Config.DecayFactor; }
		}
	}
}

double FBSBossAdaptive::Total(int32 Slot) const
{
	double Sum = 0.0;
	if (const FEntry* E = Find(Slot))
	{
		for (const double Count : E->Counts) { Sum += Count; }
	}
	return Sum;
}

TArray<FBSBossHabit> FBSBossAdaptive::Profile(int32 Slot) const
{
	TArray<FBSBossHabit> Out;
	const FEntry* E = Find(Slot);
	const double Sum = Total(Slot);
	if (!Config.bEnabled || !E || Sum <= 0.0 || Sum < Config.MinObservations - BSBossAdaptiveDetail::Slack)
	{
		return Out;
	}
	for (const EBSDodgeHabit Habit : BSBossAdaptiveDetail::Habits)
	{
		const double Share = E->Counts[static_cast<int32>(Habit)] / Sum;
		if (Share < Config.Threshold - BSBossAdaptiveDetail::Slack)
		{
			continue;
		}
		FBSBossHabit H;
		H.Habit = Habit;
		H.Share = Share;
		H.Force = ForceFor(Share, Config.Threshold, Config.ForceMax);
		int32 At = Out.Num();
		while (At > 0 && Share > Out[At - 1].Share + BSBossAdaptiveDetail::Slack) { --At; }
		Out.Insert(H, At);
	}
	while (Out.Num() > FMath::Max(Config.MaxHabits, 0)) { Out.RemoveAt(Out.Num() - 1); }
	for (int32 i = 1; i < Out.Num(); ++i) { Out[i].Force *= Config.SecondForce; }
	return Out;
}

TArray<int32> FBSBossAdaptive::Slots() const
{
	TArray<int32> Out;
	for (const FEntry& E : Entries) { Out.Add(E.Slot); }
	return Out;
}

FBSBossMemorySave FBSBossAdaptive::MakeSave() const
{
	FBSBossMemorySave Out;
	Out.Clock = ClockS;
	for (const FEntry& E : Entries)
	{
		FBSBossMemorySave::FSeat Seat;
		Seat.Slot = E.Slot;
		for (int32 i = 0; i < 5; ++i)
		{
			Seat.Counts.Add(E.Counts[i]);
			if (E.bAnnounced[i]) { Seat.Announced.Add(i); }
		}
		Out.Seats.Add(Seat);
	}
	return Out;
}

void FBSBossAdaptive::Restore(const FBSBossMemorySave& Save)
{
	Entries.Reset();
	ClockS = Save.Clock > 0.0 ? Save.Clock : 0.0;
	for (const FBSBossMemorySave::FSeat& Seat : Save.Seats)
	{
		if (Seat.Slot <= 0) { continue; }
		FEntry& E = Entry(Seat.Slot);
		for (int32 i = 0; i < 5; ++i)
		{
			E.Counts[i] = Seat.Counts.IsValidIndex(i) && Seat.Counts[i] > 0.0 ? Seat.Counts[i] : 0.0;
			E.bAnnounced[i] = Seat.Announced.Contains(i);
		}
	}
}

bool FBSBossAdaptive::TakeAnnouncement(int32 Slot, EBSDodgeHabit Habit)
{
	bool& bDone = Entry(Slot).bAnnounced[static_cast<int32>(Habit)];
	const bool bFirst = !bDone && Habit != EBSDodgeHabit::None;
	bDone = true;
	return bFirst;
}
