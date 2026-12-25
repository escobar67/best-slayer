// État d'une partie : portage de src/gameplay/match/match_server.gd, revive_rules.gd et match_run_stats.gd.

#include "Match/BSMatchState.h"

// --- Réanimation ------------------------------------------------------------------------------------------------------

float FBSReviveState::Ratio() const
{
	return FMath::Clamp(static_cast<float>(Progress) / static_cast<float>(FMath::Max(Duration, 1)), 0.f, 1.f);
}

namespace BSReviveRules
{
	float DurationSeconds(const FBSReviveTuning& Tuning, int32 RevivesReceived)
	{
		return FMath::Min(Tuning.Time + Tuning.TimeGrowth * static_cast<float>(FMath::Max(RevivesReceived, 0)), Tuning.TimeMax);
	}

	int32 PickRescuer(int32 Current, const TArray<int32>& InRadius)
	{
		if (Current > 0 && InRadius.Contains(Current))
		{
			return Current;
		}
		int32 Best = 0;
		for (const int32 Slot : InRadius)
		{
			if (Slot > 0 && (Best == 0 || Slot < Best))
			{
				Best = Slot;
			}
		}
		return Best;
	}

	FBSReviveState Step(const FBSReviveState& State, const TArray<int32>& InRadius, int32 RescuerHits, int32 PausePerHit, bool bLocked)
	{
		FBSReviveState Out = State;
		if (Out.bDone)
		{
			return Out;
		}
		const int32 Rescuer = PickRescuer(Out.Rescuer, InRadius);
		if (Rescuer != Out.Rescuer)
		{
			// Sorti du rayon, mort, ou relais par un autre : le compteur repart de 0
			Out.Progress = 0;
			Out.Pause = 0;
			Out.Rescuer = Rescuer;
		}
		if (Rescuer == 0)
		{
			return Out;
		}
		Out.Pause += FMath::Max(RescuerHits, 0) * FMath::Max(PausePerHit, 0);
		if (bLocked)
		{
			return Out;
		}
		if (Out.Pause > 0)
		{
			--Out.Pause;
			return Out;
		}
		++Out.Progress;
		Out.bDone = Out.Progress >= Out.Duration;
		return Out;
	}
}

// --- Mesures ----------------------------------------------------------------------------------------------------------

void FBSMatchRunStats::NoteWave(int32 W)
{
	Wave = FMath::Max(Wave, W);
}

void FBSMatchRunStats::NoteBossSpawn(double Clock)
{
	BossStarted = Clock;
}

void FBSMatchRunStats::NoteBossKill(double Clock)
{
	++BossesKilled;
	if (BossStarted >= 0.0)
	{
		const double T = FMath::Max(Clock - BossStarted, 0.01);
		if (BestBossTime <= 0.0 || T < BestBossTime)
		{
			BestBossTime = T;
		}
	}
	BossStarted = -1.0;
}

// --- Partie -----------------------------------------------------------------------------------------------------------

void FBSMatchState::Start(const FBSMatchConfig& InConfig, EBSTeamMode InTeam)
{
	*this = FBSMatchState();
	Config = InConfig;
	Team = InTeam;
	Emit(EBSMatchEventKind::StageChanged);
}

void FBSMatchState::Restore(const FBSMatchStateSave& Save, int32 Slot)
{
	TickCount = FMath::Max(Save.Tick, 0);
	Kills = FMath::Max(Save.Kills, 0);
	DamageDealt = FMath::Max(Save.DamageDealt, 0);
	RespawnsUsed = FMath::Clamp(Save.RespawnsUsed, 0, Config.SoloRespawns);
	Stats = FBSMatchRunStats();
	Stats.Wave = FMath::Max(Save.Wave, 0);
	Stats.MaxStreak = FMath::Max(Save.MaxStreak, 0);
	Stats.BossesKilled = FMath::Max(Save.BossesKilled, 0);
	Stats.BestBossTime = Save.BestBossTime > 0.0 ? Save.BestBossTime : 0.0;
	FBSMatchPlayerStats& Mine = StatsOf(Slot);
	Mine.Kills = Kills;
	Mine.Damage = DamageDealt;
	Mine.Taken = FMath::Max(Save.DamageTaken, 0);
	if (Stats.Wave > 0)
	{
		// Pas de vague rejouée : la partie reprend dans la pause qui suivait
		Stage = EBSMatchStage::Break;
		Emit(EBSMatchEventKind::StageChanged);
	}
}

FBSMatchEvent& FBSMatchState::Emit(EBSMatchEventKind Kind, int32 Slot)
{
	FBSMatchEvent& E = Events.AddDefaulted_GetRef();
	E.Kind = Kind;
	E.Slot = Slot;
	return E;
}

TArray<FBSMatchEvent> FBSMatchState::TakeEvents()
{
	TArray<FBSMatchEvent> Out = Events;
	Events.Reset();
	return Out;
}

bool FBSMatchState::CanEnter(EBSMatchStage From, EBSMatchStage To)
{
	switch (From)
	{
	case EBSMatchStage::Prep:
		return To == EBSMatchStage::Wave || To == EBSMatchStage::Over;
	case EBSMatchStage::Wave:
		return To == EBSMatchStage::Break || To == EBSMatchStage::Boss || To == EBSMatchStage::Over;
	case EBSMatchStage::Break:
		return To == EBSMatchStage::Wave || To == EBSMatchStage::Boss || To == EBSMatchStage::Over;
	case EBSMatchStage::Boss:
		return To == EBSMatchStage::Break || To == EBSMatchStage::Over;
	case EBSMatchStage::Over:
		break;
	}
	return false;
}

bool FBSMatchState::SetStage(EBSMatchStage Next)
{
	// Over ne vient que d'une fin de partie (End)
	if (IsOver() || Next == EBSMatchStage::Over || !CanEnter(Stage, Next))
	{
		return false;
	}
	Stage = Next;
	Emit(EBSMatchEventKind::StageChanged);
	return true;
}

void FBSMatchState::End(EBSMatchOutcome NewOutcome, const FString& InReason)
{
	if (IsOver() || NewOutcome == EBSMatchOutcome::None)
	{
		return; // le premier résultat gagne
	}
	Outcome = NewOutcome;
	Reason = InReason;
	Stage = EBSMatchStage::Over;
	Downs.Reset(); // plus de réapparition ni de stèle après la fin
	Emit(EBSMatchEventKind::StageChanged);
	Emit(EBSMatchEventKind::Ended);
}

void FBSMatchState::Tick(const TArray<FBSMatchHero>& Heroes)
{
	if (IsOver())
	{
		return;
	}
	++TickCount;
	const int32 EventsBefore = Events.Num();
	TickDowns(Heroes);
	HitsThisTick.Reset();
	// Décompté après les stèles : phase_lock s = exactement autant de ticks gelés
	ReviveLockTicks = FMath::Max(ReviveLockTicks - 1, 0);

	if (Team == EBSTeamMode::Coop)
	{
		// Un héros qui revient à ce tick compte comme vivant (CA-09)
		int32 Connected = 0;
		bool bAnyAlive = false;
		for (const FBSMatchHero& H : Heroes)
		{
			Connected += H.bConnected ? 1 : 0;
			bAnyAlive |= H.bConnected && H.bAlive;
		}
		for (int32 i = EventsBefore; i < Events.Num(); ++i)
		{
			bAnyAlive |= Events[i].Kind == EBSMatchEventKind::HeroRespawn || Events[i].Kind == EBSMatchEventKind::HeroRevived;
		}
		if (Connected > 0 && !bAnyAlive)
		{
			Lose(TEXT("team_wiped"));
			return;
		}
	}
	if (Streak > 0 && BSMatchRules::StreakExpired(LastKillClock, Clock()))
	{
		Streak = 0;
		ApplyStreak();
	}
	if (Config.Mode.HardCap > 0.f && PaceClock() >= static_cast<double>(Config.Mode.HardCap))
	{
		Lose(TEXT("time"));
	}
}

void FBSMatchState::TickDowns(const TArray<FBSMatchHero>& Heroes)
{
	for (int32 i = 0; i < Downs.Num();)
	{
		FDown& Down = Downs[i];
		bool bGone = true;
		for (const FBSMatchHero& H : Heroes)
		{
			bGone &= H.Slot != Down.Slot;
		}
		if (bGone)
		{
			Downs.RemoveAt(i); // joueur parti pendant son attente
			continue;
		}
		if (Down.bCanRevive && StepRevive(Down, Heroes))
		{
			Downs.RemoveAt(i);
			continue;
		}
		if (Down.Ticks >= 0)
		{
			Down.Ticks = BSMatchRules::AdvanceRespawn(Down.Ticks, bOfferOpen && IsSolo());
			if (Down.Ticks == 0)
			{
				const int32 Slot = Down.Slot;
				Downs.RemoveAt(i);
				Emit(EBSMatchEventKind::HeroRespawn, Slot).Seconds = Config.RespawnInvulnerability;
				continue;
			}
		}
		++i;
	}
}

bool FBSMatchState::StepRevive(FDown& Down, const TArray<FBSMatchHero>& Heroes)
{
	TArray<int32> InRadius;
	for (const FBSMatchHero& H : Heroes)
	{
		if (H.bAlive && H.bConnected && H.Slot != Down.Slot && (H.Pos - Down.Pos).Size() <= static_cast<double>(Config.Revive.Radius))
		{
			InRadius.Add(H.Slot);
		}
	}
	const int32 Rescuer = BSReviveRules::PickRescuer(Down.Revive.Rescuer, InRadius);
	Down.Revive = BSReviveRules::Step(Down.Revive, InRadius, CountOf(HitsThisTick, Rescuer),
		BSMatchRules::ToTicks(Config.Revive.HitPause), ReviveLockTicks > 0);
	if (!Down.Revive.bDone)
	{
		return false;
	}
	AddCount(RevivesReceived, Down.Slot);
	AddCount(RevivesGiven, Down.Revive.Rescuer);
	FBSMatchEvent& E = Emit(EBSMatchEventKind::HeroRevived, Down.Slot);
	E.Other = Down.Revive.Rescuer;
	E.Pos = Down.Pos;
	E.Seconds = Config.Revive.Invuln;
	E.HealthRatio = FMath::Clamp(Config.Revive.Health, 0.01f, 1.f);
	return true;
}

void FBSMatchState::NoteHeroDied(int32 Slot, const FVector2D& Pos)
{
	if (IsOver() || IsDown(Slot))
	{
		return;
	}
	AddCount(Falls, Slot);
	FDown Down;
	Down.Slot = Slot;
	Down.Pos = Pos;
	float Seconds = 0.f;
	if (IsSolo())
	{
		if (RespawnsLeft() <= 0)
		{
			Lose(TEXT("no_lives"));
			return;
		}
		++RespawnsUsed;
		Seconds = Config.RespawnDelay;
	}
	else
	{
		Seconds = BSMatchRules::CoopRespawnSeconds(static_cast<float>(PaceClock() / 60.0), Config);
		Down.bCanRevive = true;
		Down.Revive.Duration = FMath::Max(
			BSMatchRules::ToTicks(BSReviveRules::DurationSeconds(Config.Revive, CountOf(RevivesReceived, Slot))), 1);
	}
	Down.Ticks = Seconds >= 0.f ? BSMatchRules::ToTicks(Seconds) : -1;
	int32 At = 0;
	while (At < Downs.Num() && Downs[At].Slot < Slot)
	{
		++At;
	}
	Downs.Insert(Down, At);
	FBSMatchEvent& E = Emit(EBSMatchEventKind::HeroDown, Slot);
	E.Seconds = Seconds;
	E.Pos = Pos;
	E.Count = RespawnsLeft();
}

void FBSMatchState::NoteHeroHurt(int32 Slot, int32 Damage, bool bSoft)
{
	if (IsOver() || Slot <= 0)
	{
		return;
	}
	StatsOf(Slot).Taken += FMath::Max(Damage, 0);
	if (!bSoft)
	{
		AddCount(HitsThisTick, Slot);
	}
}

void FBSMatchState::NoteDamageDealt(int32 Slot, int32 Damage)
{
	if (IsOver())
	{
		return;
	}
	DamageDealt += FMath::Max(Damage, 0);
	if (Slot > 0)
	{
		StatsOf(Slot).Damage += FMath::Max(Damage, 0);
	}
}

void FBSMatchState::NoteKill(int32 Slot)
{
	if (IsOver())
	{
		return;
	}
	++Kills;
	if (Slot > 0)
	{
		++StatsOf(Slot).Kills;
	}
	Streak = BSMatchRules::NextStreak(Streak, LastKillClock, Clock());
	LastKillClock = Clock();
	Stats.MaxStreak = FMath::Max(Stats.MaxStreak, Streak);
	ApplyStreak();
}

void FBSMatchState::NoteBossKilled(int32 Slot, bool bFinalBoss)
{
	if (IsOver())
	{
		return;
	}
	Stats.NoteBossKill(Clock());
	NoteKill(Slot);
	if (bFinalBoss)
	{
		End(BSMatchRules::ResolveTick(true, false), FString());
	}
}

void FBSMatchState::LockRevives()
{
	ReviveLockTicks = BSMatchRules::ToTicks(Config.Revive.PhaseLock);
}

void FBSMatchState::ApplyStreak()
{
	FBSMatchEvent& E = Emit(EBSMatchEventKind::StreakChanged);
	E.Count = Streak;
	E.Value = BSMatchRules::StreakDamageBonus(Streak);
}

const FBSMatchState::FDown* FBSMatchState::FindDown(int32 Slot) const
{
	for (const FDown& D : Downs)
	{
		if (D.Slot == Slot)
		{
			return &D;
		}
	}
	return nullptr;
}

bool FBSMatchState::IsDown(int32 Slot) const
{
	return FindDown(Slot) != nullptr;
}

float FBSMatchState::SecondsToRespawn(int32 Slot) const
{
	const FDown* D = FindDown(Slot);
	return D && D->Ticks >= 0 ? static_cast<float>(D->Ticks) / static_cast<float>(BSMatchRules::TicksPerSecond) : -1.f;
}

float FBSMatchState::ReviveRatio(int32 Slot) const
{
	const FDown* D = FindDown(Slot);
	return D && D->bCanRevive ? D->Revive.Ratio() : 0.f;
}

FBSMatchPlayerStats& FBSMatchState::StatsOf(int32 Slot)
{
	for (FBSMatchPlayerStats& P : Players)
	{
		if (P.Slot == Slot)
		{
			return P;
		}
	}
	FBSMatchPlayerStats& New = Players.AddDefaulted_GetRef();
	New.Slot = Slot;
	return New;
}

FBSMatchPlayerStats FBSMatchState::PlayerStats(int32 Slot) const
{
	for (const FBSMatchPlayerStats& P : Players)
	{
		if (P.Slot == Slot)
		{
			return P;
		}
	}
	FBSMatchPlayerStats None;
	None.Slot = Slot;
	return None;
}

int32 FBSMatchState::CountOf(const TArray<FSlotCount>& List, int32 Slot)
{
	for (const FSlotCount& C : List)
	{
		if (C.Slot == Slot)
		{
			return C.Count;
		}
	}
	return 0;
}

void FBSMatchState::AddCount(TArray<FSlotCount>& List, int32 Slot)
{
	for (FSlotCount& C : List)
	{
		if (C.Slot == Slot)
		{
			++C.Count;
			return;
		}
	}
	FSlotCount New;
	New.Slot = Slot;
	New.Count = 1;
	List.Add(New);
}
