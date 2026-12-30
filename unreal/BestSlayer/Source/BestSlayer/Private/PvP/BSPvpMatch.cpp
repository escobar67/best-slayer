#include "PvP/BSPvpMatch.h"

#include "PvP/BSPvpEconomy.h"
#include "Waves/BSWaveSchedule.h"
#include "Waves/BSWavePlacer.h"

namespace BSPvpMatchImpl
{
	const TCHAR* const HeavyKind = TEXT("curse_heavy");

	EBSPvpZone ZoneFor(EBSPvpTeam Team) { return Team == EBSPvpTeam::Rouge ? EBSPvpZone::Rouge : EBSPvpZone::Bleu; }
	EBSPvpWinner WinnerFor(EBSPvpTeam Team) { return Team == EBSPvpTeam::Rouge ? EBSPvpWinner::Rouge : EBSPvpWinner::Bleu; }

	/** Point Index d'un anneau de Count points autour de Center ; Center s'il n'y en a qu'un. */
	FVector2D OnRing(const FVector2D& Center, int32 Index, int32 Count, float Radius)
	{
		if (Count <= 1)
		{
			return Center;
		}
		const float A = 2.f * PI * static_cast<float>(Index) / static_cast<float>(Count);
		return FVector2D(Center.X + FMath::Cos(A) * Radius, Center.Y + FMath::Sin(A) * Radius);
	}
}

FBSPvpMatch::FBSPvpMatch(const FBSPvpMatchSetup& InSetup)
	: Setup(InSetup)
	, Pacer(InSetup.Waves, InSetup.Debordement, InSetup.Match, InSetup.Half)
	, State(InSetup.Debordement, InSetup.Economy)
{
	Rng.BeginMatch(Setup.Seed);
	Fanals[0].Hp = Setup.Debordement.FanalHealth;
	Fanals[1].Hp = Setup.Debordement.FanalHealth;
	ClockS = Setup.ClockOffsetS;
	Breaches = BSDebordementRules::BreachState(0.f, Setup.Debordement);
}

FBSPvpEvent& FBSPvpMatch::Emit(EBSPvpEventType Type)
{
	FBSPvpEvent& E = Events.AddDefaulted_GetRef();
	E.Type = Type;
	return E;
}

TArray<FBSPvpEvent> FBSPvpMatch::TakeEvents()
{
	TArray<FBSPvpEvent> Out = Events;
	Events.Reset();
	return Out;
}

void FBSPvpMatch::SetHeroes(const TArray<FBSPvpHero>& InHeroes)
{
	Party = InHeroes;
	Party.Sort([](const FBSPvpHero& A, const FBSPvpHero& B) { return A.Slot < B.Slot; });
}

// --- Lecture ----------------------------------------------------------------------------------------

const FBSPvpHero* FBSPvpMatch::FindHero(int32 Slot) const
{
	for (const FBSPvpHero& H : Party)
	{
		if (H.Slot == Slot) { return &H; }
	}
	return nullptr;
}

const FBSPvpMonster* FBSPvpMatch::FindMonster(int32 Id) const
{
	for (const FBSPvpMonster& M : Alive)
	{
		if (M.Id == Id) { return &M; }
	}
	return nullptr;
}

int32 FBSPvpMatch::TeamCount(EBSPvpTeam Team) const
{
	int32 N = 0;
	for (const FBSPvpHero& H : Party)
	{
		if (H.Team == Team) { ++N; }
	}
	return N;
}

int32 FBSPvpMatch::BiggestTeam() const
{
	return FMath::Max(1, FMath::Max(TeamCount(EBSPvpTeam::Rouge), TeamCount(EBSPvpTeam::Bleu)));
}

float FBSPvpMatch::AvgLevel(EBSPvpTeam Team) const
{
	float Sum = 0.f;
	for (const FBSPvpHero& H : Party)
	{
		if (H.Team == Team) { Sum += H.Level; }
	}
	const int32 N = TeamCount(Team);
	return N > 0 ? Sum / static_cast<float>(N) : 1.f;
}

int32 FBSPvpMatch::PriceWave(EBSPvpTeam Team) const
{
	return FMath::Max(Pacer.Wave(BSDebordementRules::Other(Team)), 1);
}

float FBSPvpMatch::SuddenElapsed() const
{
	return bSudden ? FMath::Max(0.f, Clock() - Setup.Debordement.SuddenDeathS) : 0.f;
}

float FBSPvpMatch::ThresholdNow() const
{
	return BSDebordementRules::OverflowThreshold(SuddenElapsed(), Setup.Debordement);
}

float FBSPvpMatch::WeightedAlive(EBSPvpTeam Zone) const
{
	if (bMirror) { return MirrorWeight[BSPvpTeams::Index(Zone)]; }
	float Sum = 0.f;
	for (const FBSPvpMonster& M : Alive)
	{
		if (M.Zone == Zone) { Sum += BSDebordementRules::OverflowWeight(M.Entry.bElite, M.bMiniboss, Setup.Debordement); }
	}
	return Sum;
}

float FBSPvpMatch::Pressure(EBSPvpTeam Zone) const
{
	return BSDebordementRules::Pressure(WeightedAlive(Zone), ThresholdNow());
}

float FBSPvpMatch::FanalRatio(EBSPvpTeam Team) const
{
	return Setup.Debordement.FanalHealth > 0.f ? FanalHealth(Team) / Setup.Debordement.FanalHealth : 0.f;
}

int32 FBSPvpMatch::AnnouncedIn(EBSPvpTeam Zone, bool bNativeOnly) const
{
	int32 N = 0;
	for (const FAnnounced& A : Announced)
	{
		if (A.Monster.Zone == Zone && !(bNativeOnly && A.Monster.bSent)) { ++N; }
	}
	return N;
}

int32 FBSPvpMatch::Room(EBSPvpTeam Zone) const
{
	int32 N = 0;
	for (const FBSPvpMonster& M : Alive)
	{
		if (M.Zone == Zone) { ++N; }
	}
	return BSWaveSchedule::FreeRoom(Pacer.MaxAlive(Zone, Clock(), BiggestTeam()), N, AnnouncedIn(Zone, false));
}

float FBSPvpMatch::BreachSecondsLeft() const
{
	return FMath::Max(0.f, (Breaches.bOpen ? Breaches.ClosesAt : Breaches.NextOpen) - Clock());
}

int32 FBSPvpMatch::NextBreachBoss() const
{
	if (Breaches.bOpen)
	{
		return -1;
	}
	const int32 Slot = BSDebordementRules::CentreBossSlot(Breaches.NextOpen, Setup.Debordement);
	return Slot < 0 || BossSlots.Contains(Slot) ? -1 : Slot;
}

float FBSPvpMatch::CurseLeft(EBSPvpTeam Team, const FString& Kind) const
{
	for (const FBSPvpCurse& C : Curses(Team))
	{
		if (C.Kind == Kind) { return FMath::Max(0.f, C.Until - Clock()); }
	}
	return 0.f;
}

float FBSPvpMatch::FuseRatio(const FBSPvpGift& Gift) const
{
	return FMath::Clamp((Gift.Until - Clock()) / FMath::Max(Gift.Until - Gift.Born, 0.01f), 0.f, 1.f);
}

float FBSPvpMatch::RespawnSeconds(int32 Slot) const
{
	const FBSPvpHero* H = FindHero(Slot);
	const FBSPvpMatchConfig& M = Setup.Match;
	const float Raw = M.RespawnBase + M.RespawnPerLevel * (H ? H->Level : 1.f) + M.RespawnPerMinute * Clock() / 60.f;
	return FMath::Min(Raw, M.RespawnMax) * BSDebordementRules::RespawnMult(bSudden, Breaches.bOpen, Setup.Debordement);
}

FVector2D FBSPvpMatch::RespawnPoint(int32 Slot) const
{
	const FBSPvpHero* Me = FindHero(Slot);
	const EBSPvpTeam Team = Me ? Me->Team : BSPvpTeams::ForSlot(Slot);
	int32 Rank = 0;
	for (const FBSPvpHero& H : Party)
	{
		if (H.Team == Team && H.Slot < Slot) { ++Rank; }
	}
	const TArray<FVector2D> Points = BSDebordementRules::SpawnPoints(Team, FMath::Max(TeamCount(Team), 1), Setup.Debordement);
	return Points.IsEmpty() ? BSDebordementRules::FanalPos(Team, Setup.Debordement) : Points[FMath::Min(Rank, Points.Num() - 1)];
}

bool FBSPvpMatch::IsDefended(EBSPvpTeam Team) const
{
	const FVector2D F = BSDebordementRules::FanalPos(Team, Setup.Debordement);
	for (const FBSPvpHero& H : Party)
	{
		if (H.Team == Team && H.bAlive && (H.At - F).Size() < Setup.Match.DefendedRadius) { return true; }
	}
	return false;
}

bool FBSPvpMatch::IsDueling() const
{
	for (const FBSPvpHero& H : Party)
	{
		if (Breaches.bOpen && H.bAlive && BSDebordementRules::ZoneOf(H.At, Setup.Debordement) != BSPvpMatchImpl::ZoneFor(H.Team))
		{
			return true;
		}
	}
	return false;
}

// --- Boucle -----------------------------------------------------------------------------------------

void FBSPvpMatch::Step(float Dt, const IBSWaveGround& Ground, const TArray<FVector2D>& Hazards)
{
	if (bFinished || bMirror)
	{
		return;
	}
	ClockS += Dt;
	++TickCount;
	const float T = Clock();
	for (const FBSPvpHero& H : Party)
	{
		VictimFor(H.Slot).HpSeen = H.Health;
	}

	StepAnnounced(Dt);
	FBSPvpPacerOutput Out;
	if (bWavesBegun)
	{
		Pacer.Step(Dt, PacerInput(Ground, Hazards), Out);
	}
	else if (ClockS - Setup.ClockOffsetS >= Setup.Waves.PrepTime)
	{
		bWavesBegun = true;
		Pacer.Begin(PacerInput(Ground, Hazards), Out);
	}
	PlayPacer(Out);

	State.AdvanceClock(T);
	StepBreaches(T);
	StepOverflow(T, Dt);
	const FBSFallVerdict Fall = BSDebordementRules::FallVerdict(Fanals[0].FellAt, Fanals[1].FellAt, T, Setup.Debordement);
	if (Fall.bDecided)
	{
		Finish(Fall.Winner, TEXT("fanal"));
		return;
	}
	StepCurses(T);
	StepGifts(T);
	StepPending(T);
	WatchRancune();
	TierTimer -= Dt;
	if (TierTimer <= 0.f)
	{
		TierTimer += 1.f;
		State.UpdateTiers(FanalRatio(EBSPvpTeam::Rouge) * 100.f, FanalRatio(EBSPvpTeam::Bleu) * 100.f,
			AvgLevel(EBSPvpTeam::Rouge), AvgLevel(EBSPvpTeam::Bleu));
		AutoSend(T);
	}
	CheckEnd(T);
}

FBSPvpPacerInput FBSPvpMatch::PacerInput(const IBSWaveGround& Ground, const TArray<FVector2D>& Hazards)
{
	FBSPvpPacerInput In;
	for (int32 I = 0; I < 2; ++I)
	{
		const EBSPvpTeam Zone = BSPvpTeams::At(I);
		In.Room[I] = Room(Zone);
		In.AnnouncedOfWave[I] = AnnouncedIn(Zone, true);
		for (const FBSPvpMonster& M : Alive)
		{
			if (M.Zone == Zone && !M.bSent && M.Wave == Pacer.Wave(Zone)) { ++In.AliveOfWave[I]; }
		}
	}
	for (const FBSPvpHero& H : Party)
	{
		if (H.bAlive)
		{
			In.LivingHeroes.Add(H.At);
			In.HeroZones.Add(BSDebordementRules::ZoneOf(H.At, Setup.Debordement));
		}
	}
	In.Hazards = Hazards;
	In.TeamSize = BiggestTeam();
	In.Ground = &Ground;
	In.WavesRng = Rng.Stream(TEXT("waves"));
	In.SpawnsRng = Rng.Stream(TEXT("spawns"));
	return In;
}

void FBSPvpMatch::PlayPacer(const FBSPvpPacerOutput& Out)
{
	for (const FBSPvpPacerOutput::FCleared& C : Out.Cleared)
	{
		FBSPvpEvent& E = Emit(EBSPvpEventType::ZoneCleared);
		E.Team = C.Zone;
		E.Count = C.Wave;
	}
	for (const FBSPvpPacerOutput::FStarted& S : Out.Started)
	{
		FBSPvpEvent& E = Emit(EBSPvpEventType::WaveStarted);
		E.Team = S.Zone;
		E.Count = S.Wave;
		E.Kind = S.Special;
	}
	for (const FBSPvpWaveOrder& O : Out.Orders)
	{
		FBSPvpMonster M;
		M.Entry = O.Entry;
		M.Zone = O.Zone;
		M.At = O.At;
		M.Wave = O.Wave;
		M.MarkerS = static_cast<float>(Setup.Waves.MarkerTime);
		Announce(M);
	}
	for (const FVector2D& Center : Out.GroupCenters)
	{
		Emit(EBSPvpEventType::GroupSound).At = Center;
	}
}

void FBSPvpMatch::Announce(const FBSPvpMonster& Monster)
{
	FAnnounced A;
	A.Monster = Monster;
	A.Monster.Id = NextId++;
	// PV et dégâts de SA vague ; un envoi y ajoute déjà son rattrapage et son renfort de mini-boss
	A.Monster.HealthScale *= BSWaveCompose::HealthMultiplier(Monster.Wave, Setup.Waves, BiggestTeam());
	A.Monster.DamageScale *= BSWaveCompose::DamageMultiplier(Monster.Wave, Setup.Waves);
	A.Monster.AISeed = static_cast<int32>((Setup.Seed * 1000003ull + static_cast<uint64>(A.Monster.Id) * 7919ull) & 0x7fffffffull);
	A.Left = A.Monster.MarkerS;
	Announced.Add(A);
	Emit(EBSPvpEventType::MonsterAnnounced).Monster = A.Monster;
}

void FBSPvpMatch::StepAnnounced(float Dt)
{
	for (int32 i = 0; i < Announced.Num();)
	{
		Announced[i].Left -= Dt;
		if (Announced[i].Left > 0.0001f)
		{
			++i;
			continue;
		}
		FBSPvpMonster M = Announced[i].Monster;
		Announced.RemoveAt(i);
		M.SpawnedAt = Clock();
		Alive.Add(M);
		if (!M.bSent)
		{
			FWaveTrack* Track = nullptr;
			for (FWaveTrack& Known : Tracks)
			{
				if (Known.Zone == M.Zone && Known.Wave == M.Wave) { Track = &Known; }
			}
			if (!Track)
			{
				Track = &Tracks.AddDefaulted_GetRef();
				Track->Zone = M.Zone;
				Track->Wave = M.Wave;
				Track->Start = Clock();
			}
			++Track->AliveCount;
		}
		Emit(EBSPvpEventType::MonsterArrived).Monster = M;
	}
}

void FBSPvpMatch::StepBreaches(float T)
{
	const FBSBreachState Before = Breaches;
	Breaches = BSDebordementRules::BreachState(T, Setup.Debordement);
	const bool bToggled = Breaches.bOpen != Before.bOpen;
	if (bToggled || Breaches.bWarn != Before.bWarn)
	{
		FBSPvpEvent& E = Emit(EBSPvpEventType::BreachesChanged);
		E.bOn = Breaches.bOpen;
		E.bWarn = Breaches.bWarn;
	}
	if (bToggled && !Breaches.bOpen)
	{
		ReturnAt = T + Setup.Match.ReturnGraceS;
		if (bBoss) { WithdrawBoss(); }
	}
	// Vérifié à chaque pas : une partie qui démarre en pleine Brèche sort aussi son boss
	if (Breaches.bOpen && !bBoss)
	{
		const int32 Slot = BSDebordementRules::CentreBossSlot(Breaches.OpensAt, Setup.Debordement);
		if (Slot >= 0 && !BossSlots.Contains(Slot)) { OpenBoss(Slot); }
	}
	if (ReturnAt >= 0.f && T >= ReturnAt && !Breaches.bOpen)
	{
		ReturnAt = -1.f;
		ReturnInvaders();
	}
}

void FBSPvpMatch::ReturnInvaders()
{
	for (FBSPvpHero& H : Party)
	{
		if (H.bAlive && BSDebordementRules::ZoneOf(H.At, Setup.Debordement) != BSPvpMatchImpl::ZoneFor(H.Team))
		{
			H.At = RespawnPoint(H.Slot);
			FBSPvpEvent& E = Emit(EBSPvpEventType::ReturnHero);
			E.Slot = H.Slot;
			E.Team = H.Team;
			E.At = H.At;
		}
	}
}

void FBSPvpMatch::StepOverflow(float T, float Dt)
{
	for (int32 I = 0; I < 2; ++I)
	{
		const EBSPvpTeam Team = BSPvpTeams::At(I);
		LoseFanal(Team, BSDebordementRules::OverflowLossPerS(WeightedAlive(Team), bSudden, Setup.Debordement, SuddenElapsed()) * Dt, T);
	}
}

void FBSPvpMatch::LoseFanal(EBSPvpTeam Team, float Amount, float T)
{
	FFanal& F = Fanals[BSPvpTeams::Index(Team)];
	if (F.FellAt >= 0.f || Amount <= 0.f)
	{
		return;
	}
	F.Hp = BSDebordementRules::ApplyLoss(F.Hp, Amount, Setup.Debordement.FanalHealth, T, Setup.Debordement);
	if (F.Hp <= 0.f)
	{
		F.Hp = 0.f;
		F.FellAt = T;
		Emit(EBSPvpEventType::FanalDestroyed).Team = Team;
	}
}

void FBSPvpMatch::WatchRancune()
{
	for (int32 I = 0; I < 2; ++I)
	{
		const EBSPvpTeam Team = BSPvpTeams::At(I);
		const float Now = State.GetRancune(Team);
		if (Now > RancuneSeen[I] + 0.001f)
		{
			FBSPvpEvent& E = Emit(EBSPvpEventType::RancuneGained);
			E.Team = Team;
			E.Amount = Now - RancuneSeen[I];
		}
		RancuneSeen[I] = Now;
	}
}

void FBSPvpMatch::CheckEnd(float T)
{
	if (!bSudden && T >= Setup.Debordement.SuddenDeathS)
	{
		bSudden = true;
		Emit(EBSPvpEventType::SuddenDeath);
	}
	if (T >= Setup.Match.TimeoutS)
	{
		Finish(BSDebordementRules::WinnerOnTimeout(FanalRatio(EBSPvpTeam::Rouge), FanalRatio(EBSPvpTeam::Bleu)), TEXT("timeout"));
	}
}

void FBSPvpMatch::Abandon(EBSPvpTeam Team)
{
	Finish(BSPvpMatchImpl::WinnerFor(BSDebordementRules::Other(Team)), TEXT("abandoned"));
}

void FBSPvpMatch::Finish(EBSPvpWinner InWinner, const FString& Reason)
{
	if (bFinished || bMirror)
	{
		return;
	}
	bFinished = true;
	Winner = InWinner;
	EndReason = Reason;
	for (int32 I = 0; I < 2; ++I)
	{
		const EBSPvpTeam Team = BSPvpTeams::At(I);
		for (const FBSPvpCurse& C : CurseLists[I])
		{
			FBSPvpEvent& E = Emit(EBSPvpEventType::CurseChanged);
			E.Team = Team;
			E.Kind = C.Kind;
		}
		CurseLists[I].Reset();
		CancelPending(Team);
	}
	for (const FBSPvpGift& G : GiftList)
	{
		Emit(EBSPvpEventType::GiftRemoved).Id = G.Id;
	}
	GiftList.Reset();
	Announced.Reset();
	FBSPvpEvent& E = Emit(EBSPvpEventType::Decided);
	E.Winner = InWinner;
	E.Text = Reason;
}

// --- Monstres et héros ------------------------------------------------------------------------------

void FBSPvpMatch::MoveMonster(int32 Id, const FVector2D& At, float RadiusM)
{
	for (FBSPvpMonster& M : Alive)
	{
		if (M.Id == Id)
		{
			M.At = At;
			M.RadiusM = RadiusM;
			return;
		}
	}
}

TArray<FBSWaveTracked> FBSPvpMatch::RecoverEscaped(float Dt, const IBSWaveGround& Ground, const TArray<FVector2D>& Hazards)
{
	TArray<FBSWaveTracked> Moved;
	// La cour du Débordement est plus grande que celle des tables de vagues : son vrai demi-côté fait foi
	const double Limit = Setup.Half + Setup.Waves.EscapeMargin;
	for (FBSPvpMonster& M : Alive)
	{
		const bool bOut = FMath::Abs(M.At.X) > Limit || FMath::Abs(M.At.Y) > Limit;
		M.OutS = bOut ? M.OutS + Dt : 0.f;
		if (bFinished || M.OutS < Setup.Waves.EscapeDelay)
		{
			continue;
		}
		const FBSPvpPacerInput In = PacerInput(Ground, Hazards);
		const FVector2D Near = BSDebordementRules::Fold(M.At, M.Zone, Setup.Debordement, Setup.Half);
		FBSWaveTracked Back;
		Back.Id = M.Id;
		// Le repli dans sa moitié peut tomber sur un obstacle : quelques essais, puis tant pis (il sera encore dans la cour)
		for (int32 Try = 0; Try < 8; ++Try)
		{
			const FVector2D Spot = BSWavePlacer::PickOnRing(Near, In.LivingHeroes, Hazards, Setup.Waves, *In.SpawnsRng, Ground);
			Back.At = BSDebordementRules::Fold(Spot, M.Zone, Setup.Debordement, Setup.Half);
			if (Ground.IsFree(Back.At)) { break; }
		}
		M.At = Back.At;
		M.OutS = 0.f;
		Moved.Add(Back);
	}
	return Moved;
}

void FBSPvpMatch::ReleaseNative(const FBSPvpMonster& Monster, float Value)
{
	for (FWaveTrack& Track : Tracks)
	{
		if (Track.Zone != Monster.Zone || Track.Wave != Monster.Wave)
		{
			continue;
		}
		Track.AliveCount = FMath::Max(Track.AliveCount - 1, 0);
		Track.Sum += Value;
		if (Track.AliveCount == 0 && !Track.bDone && Pacer.DoneSpawning(Monster.Zone, AnnouncedIn(Monster.Zone, true))
			&& Pacer.Wave(Monster.Zone) == Monster.Wave)
		{
			Track.bDone = true;
			State.AddCleanWave(Monster.Zone, Track.Sum, Clock() - Track.Start);
		}
		return;
	}
}

bool FBSPvpMatch::OnMonsterKilled(int32 Id, int32 KillerSlot, EBSPvpTeam* OutZone)
{
	const FBSPvpMonster* Found = FindMonster(Id);
	if (!Found || bMirror)
	{
		return false;
	}
	const FBSPvpMonster M = *Found;
	if (OutZone) { *OutZone = M.Zone; }
	Alive.RemoveAll([Id](const FBSPvpMonster& Other) { return Other.Id == Id; });
	if (bFinished)
	{
		return true;
	}
	if (M.bSent)
	{
		State.OnSentKilled(M.Sender, M.PriceShare, M.Tier);
		return true;
	}
	const FBSPvpHero* Killer = FindHero(KillerSlot);
	const float Xp = BSPvpFindNamed(Setup.Match.EnemyXp, M.Entry.TypeId, 1.f);
	State.AddKill(Killer ? Killer->Team : M.Zone, Xp, M.Entry.bElite, Clock() - M.SpawnedAt);
	ReleaseNative(M, Xp * (M.Entry.bElite ? Setup.Economy.RancuneEliteMult : 1.f));
	return true;
}

void FBSPvpMatch::OnMonsterGone(int32 Id)
{
	const FBSPvpMonster* Found = FindMonster(Id);
	if (!Found || bMirror)
	{
		return;
	}
	const FBSPvpMonster M = *Found;
	Alive.RemoveAll([Id](const FBSPvpMonster& Other) { return Other.Id == Id; });
	if (M.bSent)
	{
		State.ReleaseSent(M.Sender);
	}
	else if (!bFinished)
	{
		ReleaseNative(M, 0.f);
	}
}

void FBSPvpMatch::OnHeroKilled(int32 VictimSlot, int32 KillerSlot)
{
	const FBSPvpHero* Victim = FindHero(VictimSlot);
	if (bFinished || bMirror || !Victim)
	{
		return;
	}
	const FBSPvpHero* Killer = FindHero(KillerSlot);
	const int32 By = Killer && Killer->Team != Victim->Team ? KillerSlot : 0;
	Summary.AddKo(By, VictimSlot);
	FBSPvpEvent& E = Emit(EBSPvpEventType::HeroDown);
	E.Team = Victim->Team;
	E.Slot = VictimSlot;
	E.Id = By;
}

FBSPvpMatch::FVictim& FBSPvpMatch::VictimFor(int32 Slot)
{
	for (FVictim& V : Victims)
	{
		if (V.Slot == Slot) { return V; }
	}
	FVictim& Fresh = Victims.AddDefaulted_GetRef();
	Fresh.Slot = Slot;
	return Fresh;
}

void FBSPvpMatch::OnHeroRespawned(int32 Slot)
{
	VictimFor(Slot).Duel.Reset();
}

float FBSPvpMatch::HitFanal(EBSPvpTeam Team, int32 AttackerSlot)
{
	const int32 I = BSPvpTeams::Index(Team);
	const FBSPvpHero* Attacker = FindHero(AttackerSlot);
	const float T = Clock();
	if (bFinished || bMirror || !Breaches.bOpen || !Attacker || Attacker->Team == Team || Fanals[I].FellAt >= 0.f
		|| !HitLimiters[I].Admit(AttackerSlot, T, Setup.Match.FanalHitsPerS))
	{
		return 0.f;
	}
	const float Before = Fanals[I].Hp;
	LoseFanal(Team, BSDebordementRules::HeroHitLoss(IsDefended(Team), Setup.Debordement), T);
	const float Lost = Before - Fanals[I].Hp;
	if (Lost > 0.f)
	{
		Summary.AddFanalDamage(AttackerSlot, Lost);
		FBSPvpEvent& E = Emit(EBSPvpEventType::FanalHit);
		E.Team = Team;
		E.Slot = AttackerSlot;
		E.Amount = Lost;
	}
	return Lost;
}

float FBSPvpMatch::SlowScale(int32 Slot) { return VictimFor(Slot).Duel.SlowScale(TickCount, 60, Setup.Combat); }

int32 FBSPvpMatch::ControlHero(int32 Slot, int32 BaseTicks) { return VictimFor(Slot).Duel.Control(BaseTicks, TickCount, 60, Setup.Combat); }

FBSPvpDuelOutcome FBSPvpMatch::HitHero(int32 VictimSlot, const FBSPvpDuelHit& Hit)
{
	const FBSPvpHero* Victim = FindHero(VictimSlot);
	const FBSPvpHero* Attacker = FindHero(Hit.AttackerSlot);
	if (bFinished || bMirror || !Victim || !Attacker || !Victim->bAlive || !BSPvpDuel::IsDuel(Breaches.bOpen || Hit.bSeenOpen, Attacker->Team, Victim->Team))
	{
		FBSPvpDuelOutcome None;
		None.bCapped = true;
		return None;
	}
	FVictim& V = VictimFor(VictimSlot);
	const FBSPvpDuelOutcome Out = V.Duel.Take(Hit, Victim->MaxHealth, TickCount, 60, Setup.Combat, Setup.Match);
	// Le coup fatal ne gonfle pas le bilan
	Summary.AddHeroDamage(Hit.AttackerSlot, FMath::Min(Out.Shown, FMath::CeilToInt(V.HpSeen)));
	V.HpSeen = FMath::Max(V.HpSeen - Out.Damage, 0.f);
	return Out;
}

// --- Envois -----------------------------------------------------------------------------------------

float FBSPvpMatch::ReadyIn(EBSPvpTeam Team, const FString& Kind) const
{
	const int32 I = BSPvpTeams::Index(Team);
	return BSDebordementSends::SendReadyIn(Kind, Clock(), LastSend[I], BSPvpFindNamed(LastKind[I], Kind, -1.0e9f), Setup.Debordement);
}

TArray<FBSPvpMenuEntry> FBSPvpMatch::Menu(EBSPvpTeam Team) const
{
	TArray<FBSPvpMenuEntry> Out;
	const EBSPvpTeam Foe = BSDebordementRules::Other(Team);
	const int32 W = PriceWave(Team);
	const int32 Free = Room(Foe);
	int32 At = -1;
	for (const FString& Kind : Setup.Match.Menu)
	{
		++At;
		FBSPvpMenuEntry E;
		E.Kind = Kind;
		E.Nature = BSDebordementSends::SendNature(Kind, Setup.Debordement);
		if (E.Nature == EBSPvpSendNature::Unknown)
		{
			continue;
		}
		E.Price = BSPvpEconomy::SendPrice(Kind, W, Setup.Economy);
		E.Units = State.SendMonsters(Kind, W);
		E.CooldownLeft = ReadyIn(Team, Kind);
		E.UnlockS = Kind == TEXT("miniboss") ? Setup.Economy.UnlockMinibossS
			: Kind == TEXT("champion") ? Setup.Economy.UnlockChampionS : Setup.Economy.UnlockSmallS;
		if (!BSPvpEconomy::SendUnlocked(Kind, Clock(), Setup.Economy)) { E.Reason = EBSPvpRefusal::Locked; }
		else if (E.Nature == EBSPvpSendNature::Curse && CurseLeft(Foe, Kind) > 0.f) { E.Reason = EBSPvpRefusal::Active; }
		else if (E.CooldownLeft > 0.f) { E.Reason = EBSPvpRefusal::Cooldown; }
		else if (Pending(Team).bActive) { E.Reason = EBSPvpRefusal::Pending; }
		else { E.Reason = State.SendRefusal(Team, Kind, Clock(), W, Free); }
		if (bMirror)
		{
			// Le motif et la recharge viennent de l'hôte : lui seul connaît les plafonds
			const TArray<FBSPvpMirrorState::FLine>& Told = MirrorMenu[BSPvpTeams::Index(Team)];
			E.Reason = Told.IsValidIndex(At) ? Told[At].Reason : EBSPvpRefusal::Unknown;
			E.CooldownLeft = Told.IsValidIndex(At) ? FMath::Max(Told[At].ReadyAt - Clock(), 0.f) : 0.f;
			if (E.Reason == EBSPvpRefusal::Cooldown && E.CooldownLeft <= 0.f) { E.Reason = EBSPvpRefusal::None; }
		}
		E.bOk = E.Reason == EBSPvpRefusal::None;
		E.bConfirm = BSDebordementSends::SendNeedsConfirm(static_cast<float>(E.Price), TeamCount(Team), Setup.Debordement);
		E.Affixes = BSDebordementSends::SendAffixes(Kind, Setup.Debordement);
		Out.Add(E);
	}
	return Out;
}

FBSPvpSendResult FBSPvpMatch::Refuse(EBSPvpTeam Team, const FString& Kind, EBSPvpRefusal Reason)
{
	FBSPvpEvent& E = Emit(EBSPvpEventType::SendResolved);
	E.Team = Team;
	E.Kind = Kind;
	E.Reason = Reason;
	FBSPvpSendResult R;
	R.Reason = Reason;
	return R;
}

FBSPvpSendResult FBSPvpMatch::RequestSend(EBSPvpTeam Team, const FString& Kind, const FString& Affix, int32 BySlot)
{
	if (bMirror)
	{
		Asks.Add({Kind, Affix});
		return FBSPvpSendResult(); // la réponse arrive avec l'état et les évènements de l'hôte
	}
	return Request(Team, Kind, Affix, BySlot, false);
}

FBSPvpSendResult FBSPvpMatch::ConfirmSend(EBSPvpTeam Team, int32 BySlot)
{
	if (bMirror)
	{
		Asks.Add(FBSPvpAsk());
		return FBSPvpSendResult();
	}
	FBSPvpPending& P = Pendings[BSPvpTeams::Index(Team)];
	FBSPvpSendResult R;
	const FBSPvpHero* By = FindHero(BySlot);
	if (!P.bActive || !BSDebordementSends::ConfirmOpen(P.AskedAt, Clock(), Setup.Debordement) || (By && By->Team != Team))
	{
		R.Reason = EBSPvpRefusal::Nothing;
		return R;
	}
	if (BySlot != 0 && BySlot == P.BySlot)
	{
		R.Reason = EBSPvpRefusal::Self;
		return R;
	}
	const FBSPvpPending Asked = P;
	CancelPending(Team);
	return Request(Team, Asked.Kind, Asked.Affix, Asked.BySlot, true);
}

void FBSPvpMatch::CancelPending(EBSPvpTeam Team)
{
	FBSPvpPending& P = Pendings[BSPvpTeams::Index(Team)];
	if (P.bActive)
	{
		P = FBSPvpPending();
		Emit(EBSPvpEventType::PendingChanged).Team = Team;
	}
}

FBSPvpSendResult FBSPvpMatch::Request(EBSPvpTeam Team, const FString& Kind, const FString& Affix, int32 BySlot, bool bConfirmed)
{
	const FBSDebordementConfig& Deb = Setup.Debordement;
	const int32 I = BSPvpTeams::Index(Team);
	const EBSPvpTeam Foe = BSDebordementRules::Other(Team);
	const EBSPvpSendNature Nature = BSDebordementSends::SendNature(Kind, Deb);
	const float T = Clock();
	if (bFinished || Nature == EBSPvpSendNature::Unknown || !Setup.Match.Menu.Contains(Kind))
	{
		return Refuse(Team, Kind, EBSPvpRefusal::Unknown);
	}
	if (ReadyIn(Team, Kind) > 0.f)
	{
		return Refuse(Team, Kind, EBSPvpRefusal::Cooldown);
	}
	if (Nature == EBSPvpSendNature::Curse && CurseLeft(Foe, Kind) > 0.f)
	{
		return Refuse(Team, Kind, EBSPvpRefusal::Active);
	}
	const int32 W = PriceWave(Team);
	const int32 Free = Room(Foe);
	if (!bConfirmed)
	{
		if (Pendings[I].bActive)
		{
			return Refuse(Team, Kind, EBSPvpRefusal::Pending);
		}
		const int32 Price = BSPvpEconomy::SendPrice(Kind, W, Setup.Economy);
		if (!Setup.bAutoSend[I] && BSDebordementSends::SendNeedsConfirm(static_cast<float>(Price), TeamCount(Team), Deb)
			&& State.SendRefusal(Team, Kind, T, W, Free) == EBSPvpRefusal::None)
		{
			FBSPvpPending& P = Pendings[I];
			P.bActive = true;
			P.Kind = Kind;
			P.Affix = BSDebordementSends::SendAffix(Kind, Affix, Deb);
			P.BySlot = BySlot;
			P.Price = static_cast<float>(Price);
			P.AskedAt = T;
			P.Until = T + Deb.ConfirmWindowS;
			P.BotAt = T + Setup.Match.BotConfirmDelayS;
			for (const FBSPvpHero& H : Party)
			{
				if (P.BotSlot == 0 && H.Team == Team && H.bBot && H.Slot != BySlot) { P.BotSlot = H.Slot; }
			}
			FBSPvpEvent& E = Emit(EBSPvpEventType::PendingChanged);
			E.Team = Team;
			E.bOn = true;
			E.Kind = Kind;
			E.Slot = BySlot;
			E.Amount = P.Price;
			FBSPvpSendResult R;
			R.Reason = EBSPvpRefusal::Confirm;
			R.Price = Price;
			return R;
		}
	}
	FBSPvpSendResult R = State.TrySend(Team, Kind, T, W, Free);
	if (!R.bOk)
	{
		return Refuse(Team, Kind, R.Reason);
	}
	{
		FBSPvpEvent& E = Emit(EBSPvpEventType::SendResolved);
		E.Team = Team;
		E.Kind = Kind;
		E.bOn = true;
		E.Amount = static_cast<float>(R.Price);
	}
	Summary.AddSend(Team, R.Price);
	LastSend[I] = T;
	bool bKnown = false;
	for (FBSPvpNamed& K : LastKind[I])
	{
		if (K.Name == Kind) { K.Value = T; bKnown = true; }
	}
	if (!bKnown)
	{
		FBSPvpNamed& K = LastKind[I].AddDefaulted_GetRef();
		K.Name = Kind;
		K.Value = T;
	}

	int32 Launched = 0;
	if (Nature == EBSPvpSendNature::Curse)
	{
		FBSPvpCurse C;
		C.Kind = Kind;
		C.Until = T + BSDebordementSends::CurseDuration(Kind, Deb);
		C.Sender = Team;
		CurseLists[BSPvpTeams::Index(Foe)].Add(C);
		FBSPvpEvent& E = Emit(EBSPvpEventType::CurseChanged);
		E.Team = Foe;
		E.Kind = Kind;
		E.bOn = true;
		E.Amount = C.Until - T;
	}
	else if (Nature == EBSPvpSendNature::Gift)
	{
		DropGift(Team, R.Tier, T);
		Launched = 1;
	}
	else
	{
		LaunchMonsters(Team, Kind, Affix, R);
		Launched = R.Units;
	}
	FBSPvpEvent& Gone = Emit(EBSPvpEventType::SendLaunched);
	Gone.Team = Team;
	Gone.Kind = Kind;
	Gone.Count = Launched;
	if (!BSDebordementSends::SendAffixes(Kind, Deb).IsEmpty())
	{
		R.Affix = BSDebordementSends::SendAffix(Kind, Affix, Deb);
		FBSPvpEvent& E = Emit(EBSPvpEventType::AffixAnnounced);
		E.Team = Team;
		E.Kind = Kind;
		E.Text = R.Affix;
	}
	return R;
}

void FBSPvpMatch::LaunchMonsters(EBSPvpTeam Team, const FString& Kind, const FString& Affix, const FBSPvpSendResult& Sent)
{
	const FBSDebordementConfig& Deb = Setup.Debordement;
	const int32 I = BSPvpTeams::Index(Team);
	const EBSPvpTeam Foe = BSDebordementRules::Other(Team);
	const int32 Tier = FMath::Clamp(Sent.Tier, 0, 2);
	const TArray<FBSPvpSendEntry> Entries = BSDebordementSends::SendEntries(Kind, Sent.Units, Deb, Affix);
	const FVector2D Center = BSDebordementSends::SendArrivalFor(Kind, Foe, SendIndex[I]++, Deb, Setup.Half);
	for (int32 k = Entries.Num(); k < Sent.Units; ++k)
	{
		State.ReleaseSent(Team);
	}
	for (int32 k = 0; k < Entries.Num(); ++k)
	{
		const FBSPvpSendEntry& Row = Entries[k];
		FBSPvpMonster M;
		M.Entry.TypeId = Row.Type;
		M.Entry.bElite = Row.bElite;
		M.Entry.Affix = Row.Affix;
		M.Entry.Affix2 = Row.Affix2;
		M.Zone = Foe;
		M.At = BSDebordementRules::Fold(BSPvpMatchImpl::OnRing(Center, k, Entries.Num(), Deb.SendsSpread), Foe, Deb, Setup.Half);
		M.Wave = FMath::Max(Pacer.Wave(Foe), 1);
		M.bSent = true;
		M.Sender = Team;
		M.PriceShare = static_cast<float>(Sent.Price) / static_cast<float>(Entries.Num());
		M.Tier = Tier;
		M.HealthScale = Setup.Match.CatchupHp[Tier] * (Row.bMiniboss ? Row.MinibossHp : 1.f);
		M.DamageScale = Setup.Match.CatchupDmg[Tier];
		M.bMiniboss = Row.bMiniboss;
		M.VisualScale = Row.bMiniboss ? Row.MinibossScale : 1.f;
		M.MarkerS = Row.MarkerTime > 0.f ? Row.MarkerTime : (Deb.SendsArriveDelayS > 0.f ? Deb.SendsArriveDelayS : static_cast<float>(Setup.Waves.MarkerTime));
		M.bNoPool = Row.bNoPool;
		Announce(M);
		if (Row.bMiniboss)
		{
			FBSPvpEvent& E = Emit(EBSPvpEventType::MinibossIncoming);
			E.Team = Team;
			E.At = M.At;
			E.Amount = M.MarkerS;
		}
	}
}

void FBSPvpMatch::StepPending(float T)
{
	for (int32 I = 0; I < 2; ++I)
	{
		const EBSPvpTeam Team = BSPvpTeams::At(I);
		const FBSPvpPending P = Pendings[I];
		if (!P.bActive)
		{
			continue;
		}
		if (!BSDebordementSends::ConfirmOpen(P.AskedAt, T, Setup.Debordement))
		{
			CancelPending(Team);
			Refuse(Team, P.Kind, EBSPvpRefusal::Unconfirmed);
		}
		else if (P.BotSlot != 0 && T >= P.BotAt)
		{
			ConfirmSend(Team, P.BotSlot);
		}
	}
}

void FBSPvpMatch::AutoSend(float T)
{
	const FBSPvpBotConfig& Bots = Setup.Match.Bots;
	for (int32 I = 0; I < 2; ++I)
	{
		if (!Setup.bAutoSend[I] || !Bots.bLoaded)
		{
			continue;
		}
		const EBSPvpTeam Team = BSPvpTeams::At(I);
		FBSPvpSendPlanInput In;
		In.Rancune = State.GetRancune(Team);
		for (const FBSPvpMenuEntry& M : Menu(Team))
		{
			FBSPvpBotMenuItem Item;
			Item.Kind = M.Kind;
			Item.Price = static_cast<float>(M.Price);
			Item.bOk = M.bOk;
			Item.bFundsOnly = M.Reason == EBSPvpRefusal::Funds;
			In.Menu.Add(Item);
		}
		In.EnemyPressure = Pressure(BSDebordementRules::Other(Team));
		In.bDuel = IsDueling();
		In.bHeavyUsed = AutoHeavyBreach[I] == Breaches.Index;
		In.SendIndex = AutoCount[I];
		In.Now = T;
		In.LastSend = AutoLast[I];
		const FString Kind = BSPvpBotBrain::PlanSend(In, Bots);
		if (Kind.IsEmpty() || !RequestSend(Team, Kind).bOk)
		{
			continue;
		}
		AutoLast[I] = T;
		// La Chair lourde du duel ne décale pas la suite tournante
		if (Bots.DuelKinds.Contains(Kind)) { AutoHeavyBreach[I] = Breaches.Index; }
		else { ++AutoCount[I]; }
	}
}

// --- Malédictions et cadeaux ------------------------------------------------------------------------

void FBSPvpMatch::StepCurses(float T)
{
	for (int32 I = 0; I < 2; ++I)
	{
		TArray<FBSPvpCurse>& List = CurseLists[I];
		for (int32 k = 0; k < List.Num();)
		{
			if (T < List[k].Until)
			{
				++k;
				continue;
			}
			FBSPvpEvent& E = Emit(EBSPvpEventType::CurseChanged);
			E.Team = BSPvpTeams::At(I);
			E.Kind = List[k].Kind;
			List.RemoveAt(k);
		}
	}
}

void FBSPvpMatch::DropGift(EBSPvpTeam Team, int32 Tier, float T)
{
	const int32 I = BSPvpTeams::Index(Team);
	FBSPvpGift G;
	G.Id = NextId++;
	G.Sender = Team;
	G.Target = BSDebordementRules::Other(Team);
	G.At = BSDebordementSends::GiftDrop(G.Target, SendIndex[I]++, Setup.Debordement, Setup.Half);
	G.Born = T;
	G.Until = T + Setup.Match.GiftFuseS;
	G.Tier = FMath::Clamp(Tier, 0, 2);
	GiftList.Add(G);
	FBSPvpEvent& E = Emit(EBSPvpEventType::GiftDropped);
	E.Id = G.Id;
	E.Team = G.Target;
	E.At = G.At;
}

int32 FBSPvpMatch::GiftFit(EBSPvpTeam Target, int32 Count) const
{
	const int32 Cap = FMath::Max(Setup.Economy.MaxSentAlive - State.GetSentAlive(Target), 0);
	return FMath::Min(FMath::Min(Count, Cap), Room(Target));
}

bool FBSPvpMatch::OpenGift(int32 GiftId, int32 Slot)
{
	int32 Index = -1;
	for (int32 k = 0; k < GiftList.Num(); ++k)
	{
		if (GiftList[k].Id == GiftId) { Index = k; }
	}
	const FBSPvpHero* Hero = FindHero(Slot);
	if (bFinished || bMirror || Index < 0 || !Hero || !Hero->bAlive || Hero->Team != GiftList[Index].Target)
	{
		return false;
	}
	const FBSPvpGift G = GiftList[Index];
	FBSGameRng* Stream = Rng.Stream(TEXT("events"));
	const float Roll = Stream ? static_cast<float>(Stream->Float01()) : 0.f;
	const FBSPvpGiftOutcome Outcome = BSDebordementSends::GiftOutcome(Roll, AvgLevel(G.Target), Setup.Debordement);
	if (!Outcome.bGold && GiftFit(G.Target, Outcome.Petards) < Outcome.Petards)
	{
		// Moitié pleine : il saute au visage de qui l'ouvre plutôt que de ne rien faire
		ExplodeGift(Index);
		return true;
	}
	GiftList.RemoveAt(Index);
	{
		FBSPvpEvent& E = Emit(EBSPvpEventType::GiftOpened);
		E.Id = G.Id;
		E.Team = G.Target;
		E.Slot = Slot;
		E.At = G.At;
		E.Count = Outcome.bGold ? 0 : Outcome.Petards;
		E.Amount = static_cast<float>(Outcome.Gold);
	}
	if (Outcome.bGold)
	{
		FBSPvpEvent& E = Emit(EBSPvpEventType::GrantGold);
		E.Slot = Slot;
		E.At = G.At;
		E.Count = Outcome.Gold;
		return true;
	}
	State.ReserveSent(G.Target, Outcome.Petards);
	for (int32 k = 0; k < Outcome.Petards; ++k)
	{
		FBSPvpMonster M;
		M.Entry.TypeId = TEXT("petard");
		M.Zone = G.Target;
		M.At = BSDebordementRules::Fold(BSPvpMatchImpl::OnRing(G.At, k, Outcome.Petards, Setup.Match.GiftPetardSpread), G.Target, Setup.Debordement, Setup.Half);
		M.Wave = FMath::Max(Pacer.Wave(G.Target), 1);
		M.bSent = true;
		M.Sender = G.Sender;
		M.Tier = G.Tier;
		M.HealthScale = Setup.Match.CatchupHp[G.Tier];
		M.DamageScale = Setup.Match.CatchupDmg[G.Tier];
		M.MarkerS = static_cast<float>(Setup.Waves.MarkerTime);
		Announce(M);
	}
	return true;
}

void FBSPvpMatch::ExplodeGift(int32 Index)
{
	const FBSPvpGift G = GiftList[Index];
	GiftList.RemoveAt(Index);
	const int32 W = FMath::Max(Pacer.Wave(G.Target), 1);
	FBSPvpEvent& E = Emit(EBSPvpEventType::GiftExploded);
	E.Id = G.Id;
	E.Team = G.Target;
	E.At = G.At;
	E.Amount = Setup.Match.PetardDamage * static_cast<float>(BSWaveCompose::DamageMultiplier(W, Setup.Waves)) * Setup.Match.CatchupDmg[G.Tier];
	E.Extra = Setup.Match.GiftRadius;
	E.Extra2 = Setup.Match.PetardKnockback;
}

void FBSPvpMatch::StepGifts(float T)
{
	for (int32 k = 0; k < GiftList.Num();)
	{
		if (T >= GiftList[k].Until) { ExplodeGift(k); }
		else { ++k; }
	}
}

// --- Boss commun ------------------------------------------------------------------------------------

void FBSPvpMatch::OpenBoss(int32 Slot)
{
	BossSlots.Add(Slot);
	bBoss = true;
	BossMax = BSDebordementRules::CentreBossHp(static_cast<float>(BSWaveCompose::HealthMultiplier(FMath::Max(Pacer.MaxWave(), 1), Setup.Waves, 1)), Setup.Debordement);
	BossHp = BossMax;
	BossDealt[0] = 0.f;
	BossDealt[1] = 0.f;
	BossLast = EBSPvpWinner::Nul;
	FBSPvpEvent& E = Emit(EBSPvpEventType::BossSpawned);
	E.Kind = Setup.Match.CentreBossId;
	E.Count = Slot;
	E.Amount = BossMax;
	E.Extra = Setup.Debordement.PitRadius * Setup.Match.CentreEdgeShare;
}

void FBSPvpMatch::OnBossDamaged(EBSPvpTeam Team, float Amount)
{
	if (bBoss && !bMirror && Amount > 0.f)
	{
		BossDealt[BSPvpTeams::Index(Team)] += Amount;
		BossLast = BSPvpMatchImpl::WinnerFor(Team);
	}
}

void FBSPvpMatch::WithdrawBoss()
{
	bBoss = false;
	Emit(EBSPvpEventType::BossWithdrawn).Extra = Setup.Match.CentreVanishS;
	const float S = BSPvpEconomy::Scale(FMath::Max(Pacer.MaxWave(), 1), Setup.Economy);
	for (int32 I = 0; I < 2; ++I)
	{
		const float Part = BSDebordementRules::CentreBossPartial(BossDealt[I], BossMax, S, Setup.Debordement);
		if (Part > 0.f)
		{
			State.AddRancune(BSPvpTeams::At(I), Part);
			FBSPvpEvent& E = Emit(EBSPvpEventType::BossPartial);
			E.Team = BSPvpTeams::At(I);
			E.Amount = Part;
		}
	}
}

void FBSPvpMatch::AddBossAdds(const FString& TypeId, const TArray<FVector2D>& Points)
{
	if (!bBoss || bFinished)
	{
		return;
	}
	TArray<FVector2D> Feet;
	for (const FBSPvpHero& H : Party)
	{
		if (H.bAlive) { Feet.Add(H.At); }
	}
	for (int32 I = 0; I < Points.Num(); ++I)
	{
		FBSPvpMonster M;
		M.Entry.TypeId = TypeId;
		// Chacun son tour : aucune équipe ne reçoit plus de renforts que l'autre
		M.Zone = BSPvpTeams::At(AddsCalled++ % 2);
		M.At = BSDebordementRules::Fold(BSWavePlacer::KeepAway(Points[I], Feet, Setup.Waves.BossAddMinDistance, Setup.Waves), M.Zone, Setup.Debordement, Setup.Half);
		M.Wave = FMath::Max(Pacer.Wave(M.Zone), 1);
		M.MarkerS = static_cast<float>(Setup.Waves.MarkerTime);
		Announce(M);
		Emit(EBSPvpEventType::GroupSound).At = M.At;
	}
}

void FBSPvpMatch::OnBossKilled()
{
	if (!bBoss || bFinished || bMirror)
	{
		return;
	}
	bBoss = false;
	BossHp = 0.f;
	const FBSDebordementConfig& Deb = Setup.Debordement;
	const EBSPvpWinner By = BSDebordementRules::CentreBossWinner(BossDealt[0], BossDealt[1], BossLast, Deb);
	FBSCentreBossReward Reward;
	if (By != EBSPvpWinner::Nul)
	{
		const EBSPvpTeam Team = By == EBSPvpWinner::Rouge ? EBSPvpTeam::Rouge : EBSPvpTeam::Bleu;
		float Lead = BSPvpEconomy::LeadIndex(FanalRatio(EBSPvpTeam::Rouge) * 100.f, FanalRatio(EBSPvpTeam::Bleu) * 100.f,
			AvgLevel(EBSPvpTeam::Rouge), AvgLevel(EBSPvpTeam::Bleu), Setup.Economy);
		if (Team == EBSPvpTeam::Bleu) { Lead = -Lead; }
		Reward = BSDebordementRules::CentreBossReward(BSPvpEconomy::Scale(FMath::Max(Pacer.MaxWave(), 1), Setup.Economy), State.GetTier(Team), Lead, Deb);
		State.AddRancune(Team, Reward.Rancune);
		FFanal& F = Fanals[BSPvpTeams::Index(Team)];
		if (F.FellAt < 0.f)
		{
			F.Hp = FMath::Min(Deb.FanalHealth, F.Hp + Reward.Repair * Deb.FanalHealth);
		}
		Summary.AddBoss(By);
		for (const FBSPvpHero& H : Party)
		{
			if (H.Team == Team) { Emit(EBSPvpEventType::BossOffer).Slot = H.Slot; }
		}
	}
	FBSPvpEvent& E = Emit(EBSPvpEventType::BossDefeated);
	E.Winner = By;
	E.Amount = Reward.Rancune;
	E.Extra = Reward.Repair;
}

// --- Photographies ----------------------------------------------------------------------------------

FBSPvpSensed FBSPvpMatch::Sense(const FVector2D& BossAt, float BossRadiusM) const
{
	FBSPvpSensed Out;
	for (const FBSPvpHero& H : Party)
	{
		FBSPvpSensedHero& S = Out.Heroes.AddDefaulted_GetRef();
		S.Id = HeroIdBase + H.Slot;
		S.Slot = H.Slot;
		S.Team = H.Team;
		S.At = H.At;
		S.HpRatio = H.MaxHealth > 0.f ? FMath::Clamp(H.Health / H.MaxHealth, 0.f, 1.f) : 0.f;
		S.RadiusM = H.RadiusM;
		S.bDead = !H.bAlive;
		S.bBot = H.bBot;
	}
	for (const FBSPvpMonster& M : Alive)
	{
		FBSPvpSensedMonster& S = Out.Monsters.AddDefaulted_GetRef();
		S.Id = M.Id;
		S.Zone = M.Zone;
		S.At = M.At;
		S.Type = M.Entry.TypeId;
		S.Weight = BSDebordementRules::OverflowWeight(M.Entry.bElite, M.bMiniboss, Setup.Debordement);
		S.RadiusM = M.RadiusM;
	}
	Out.bFinished = bFinished;
	Out.bBreachOpen = Breaches.bOpen;
	Out.BreachLeftS = Breaches.bOpen ? BreachSecondsLeft() : 0.f;
	for (int32 I = 0; I < 2; ++I)
	{
		Out.Pressure[I] = Pressure(BSPvpTeams::At(I));
		Out.bFog[I] = CurseLeft(BSPvpTeams::At(I), TEXT("curse_fog")) > 0.f;
		Out.FanalId[I] = Fanals[I].FellAt < 0.f ? FanalIdBase + I : -1;
	}
	Out.bBoss = bBoss;
	Out.BossId = BossTargetId;
	Out.BossAt = BossAt;
	Out.BossRadiusM = BossRadiusM;
	return Out;
}
