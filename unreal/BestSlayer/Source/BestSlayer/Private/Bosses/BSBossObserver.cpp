#include "Bosses/BSBossObserver.h"

#include "Engine/World.h"

UBSBossObserver* UBSBossObserver::Of(const UObject* Context)
{
	const UWorld* World = Context ? Context->GetWorld() : nullptr;
	return World ? World->GetSubsystem<UBSBossObserver>() : nullptr;
}

void UBSBossObserver::Begin(const FBSFlatJson& BossesJson)
{
	Model = FBSBossAdaptive(FBSBossAdaptiveConfig::Load(BossesJson));
	Seats.Reset();
	Json = FBSFlatJson();
	for (const FBSFlatJson::FEntry& E : BossesJson.Entries)
	{
		if (E.Key.Contains(TEXT("adaptive."))) { Json.Entries.Add(E); }
	}
}

void UBSBossObserver::RegisterHero(int32 Slot, AActor* Hero)
{
	for (FSeat& Seat : Seats)
	{
		if (Seat.Slot == Slot)
		{
			Seat.Hero = Hero;
			return;
		}
	}
	FSeat& New = Seats.AddDefaulted_GetRef();
	New.Slot = Slot;
	New.Hero = Hero;
}

int32 UBSBossObserver::SlotOf(const AActor* Hero) const
{
	for (const FSeat& Seat : Seats)
	{
		if (Hero && Seat.Hero.Get() == Hero) { return Seat.Slot; }
	}
	return 0;
}

TMap<int32, TArray<FBSBossHabit>> UBSBossObserver::Profiles() const
{
	TMap<int32, TArray<FBSBossHabit>> Out;
	for (const int32 Slot : Model.Slots())
	{
		const TArray<FBSBossHabit> Habits = Model.Profile(Slot);
		if (Habits.Num() > 0) { Out.Add(Slot, Habits); }
	}
	return Out;
}

FBSBossCounters UBSBossObserver::CountersOf(FName BossId) const { return FBSBossCounters::Load(Json, BossId.ToString()); }

void UBSBossObserver::Announce(int32 Slot, EBSDodgeHabit Habit, FName BossId, const FString& BossName)
{
	if (!Model.TakeAnnouncement(Slot, Habit))
	{
		return;
	}
	const FString Key = FString(TEXT("adaptive.lines.")) + FBSBossAdaptive::HabitKey(Habit);
	const FString Line = Json.TextOr(BossId.ToString() + TEXT(".") + Key, Json.TextOr(Key, FString()));
	if (!Line.IsEmpty()) { OnHabitAnnounced.Broadcast(Slot, BossName, Line); }
}
