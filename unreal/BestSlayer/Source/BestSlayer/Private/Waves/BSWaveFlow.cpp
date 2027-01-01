#include "Waves/BSWaveFlow.h"

#include "Progression/BSGameRng.h"
#include "Progression/BSProgressionNum.h"

#include <cmath>

namespace
{
	/** Le jeu compte en ticks de 60 Hz (MatchServer.TICKS_PER_SECOND). */
	constexpr double WaveTicksPerSecond = 60.0;
	/** Marge des comparaisons d'horloge : un cumul de 1/60 s tombe juste sous la valeur attendue. */
	constexpr double WaveClockEps = 1.0e-6;
	/** Boss d'un combat au plus (mutateur Double Boss). */
	constexpr int32 WaveBossRoom = 2;

	bool WaveInputReady(const FBSWaveInput& In)
	{
		return In.Ground != nullptr && In.WavesRng != nullptr && In.SpawnsRng != nullptr;
	}

	/** Graine d'IA tirée de l'état du flux sans le faire avancer (les tirages restent ceux de Godot). */
	int32 WaveAISeed(const FBSGameRng& Rng, int32 GroupId, int32 Index)
	{
		uint64 X = Rng.GetState() + static_cast<uint64>(GroupId) * 0x9E3779B97F4A7C15ull + static_cast<uint64>(Index) * 0xBF58476D1CE4E5B9ull;
		X = (X ^ (X >> 30)) * 0xBF58476D1CE4E5B9ull;
		X = (X ^ (X >> 27)) * 0x94D049BB133111EBull;
		return static_cast<int32>((X ^ (X >> 31)) & 0x7FFFFFFFull);
	}
}

void FBSWaveFlow::Begin(const FBSWaveTables& InTables)
{
	*this = FBSWaveFlow();
	Tables = InTables;
	Portals.Setup(Tables, Tables.Mode.bEndless);
	Countdown = Tables.PrepTime;
	bStageToAnnounce = true;
}

void FBSWaveFlow::Restore(const FBSWaveTables& InTables, const FBSWaveSave& Save)
{
	Begin(InTables);
	Wave = Save.Wave;
	MidIndex = Save.MidIndex;
	bFinalStarted = Save.bFinalStarted;
	bAfterBoss = Save.bAfterBoss;
	Streak = Save.Streak;
	AnchorCursor = Save.AnchorCursor;
	NextGroupId = FMath::Max(Save.NextGroup, 1);
	// Une porte sauvegardée peut avoir disparu des données de la carte : elle est oubliée
	for (const int32 I : Save.PreviousGates)
	{
		if (Tables.GatePoints.IsValidIndex(I)) { PreviousGates.Add(I); }
	}
	for (const int32 I : Save.NextGates)
	{
		if (Tables.GatePoints.IsValidIndex(I)) { NextGates.Add(I); }
	}
	if (Wave > 0)
	{
		Stage = EBSWaveStage::Break;
		Countdown = Tables.BreakTime;
	}
}

FBSWaveSave FBSWaveFlow::MakeSave() const
{
	FBSWaveSave Save;
	Save.Wave = Wave;
	Save.MidIndex = MidIndex;
	Save.bFinalStarted = bFinalStarted;
	Save.bAfterBoss = bAfterBoss;
	Save.Streak = Streak;
	Save.AnchorCursor = AnchorCursor;
	Save.NextGroup = NextGroupId;
	Save.PreviousGates = PreviousGates;
	Save.NextGates = NextGates;
	return Save;
}

int32 FBSWaveFlow::GetAnnouncedCount() const
{
	int32 N = 0;
	for (const FPending& P : Pending)
	{
		N += P.Orders.Num();
	}
	return N;
}

double FBSWaveFlow::GetWaveLeft() const
{
	return Stage == EBSWaveStage::Wave && Wave < Tables.Mode.FinalWave ? FMath::Max(Tables.WaveDuration - StageSeconds, 0.0) : -1.0;
}

FString FBSWaveFlow::GetWaveName(const FString& RiftLabel) const
{
	if (Stage != EBSWaveStage::Wave) { return FString(); }
	if (bRift) { return RiftLabel; }
	const FBSWaveSpecial* Marked = Special.IsEmpty() ? nullptr : Tables.FindSpecial(Special);
	return Marked != nullptr ? Marked->Label : FString();
}

double FBSWaveFlow::GetCountdown() const
{
	return Stage == EBSWaveStage::Prep || Stage == EBSWaveStage::Break ? Countdown : -1.0;
}

bool FBSWaveFlow::IsBossNext() const
{
	return Wave >= Tables.Mode.FinalWave
		|| (Tables.Mode.MidBossAfterWaves.IsValidIndex(MidIndex) && Wave >= Tables.Mode.MidBossAfterWaves[MidIndex]);
}

FString FBSWaveFlow::GetNewcomers() const
{
	FString Out;
	if (Stage != EBSWaveStage::Break || IsBossNext()) { return Out; }
	for (const auto& Row : Tables.TypeUnlock)
	{
		if (FMath::RoundToInt(static_cast<float>(Row.Value)) == Wave + 1) { Out = Out.IsEmpty() ? Row.Id : Out + FString(TEXT(",")) + Row.Id; }
	}
	return Out.IsEmpty() && Wave + 1 == Tables.EliteFromWave ? FString(TEXT("elites")) : Out;
}

double FBSWaveFlow::QuietSeconds() const
{
	return Tables.Rhythm.LessonBreak > Tables.BreakTime && !GetNewcomers().IsEmpty() ? Tables.Rhythm.LessonBreak : Tables.BreakTime;
}

double FBSWaveFlow::SoloBreakSeconds(const FBSWaveInput& In) const
{
	return FMath::Max(QuietSeconds(), In.MinBreakSeconds);
}

double FBSWaveFlow::BreakSeconds(const FBSWaveInput& In) const
{
	return FMath::Max(UsesCoopBreak(In) ? FMath::Max(Tables.CoopBreakBase, QuietSeconds()) : QuietSeconds(), In.MinBreakSeconds);
}

void FBSWaveFlow::EnterStage(EBSWaveStage NewStage, TArray<FBSWaveEvent>& Out)
{
	Stage = NewStage;
	StageSeconds = 0.0;
	bBreakHeld = false;
	bHoldsPace = false;
	HeldUntil = 0.0;
	TailTime = 0.0;
	RestLength = Stage == EBSWaveStage::Break ? Tables.BreakTime : Tables.PrepTime;
	Countdown = Stage == EBSWaveStage::Break ? Tables.BreakTime : -1.0;
	FBSWaveEvent& E = Out.AddDefaulted_GetRef();
	E.Type = EBSWaveEventType::StageChanged;
	E.Stage = Stage;
	E.Wave = Wave;
}

void FBSWaveFlow::Step(double Dt, const FBSWaveInput& In, TArray<FBSWaveEvent>& Out)
{
	if (Stage == EBSWaveStage::Over || !WaveInputReady(In))
	{
		return;
	}
	if (bStageToAnnounce)
	{
		bStageToAnnounce = false;
		const double Left = Countdown;
		EnterStage(Stage, Out);
		Countdown = Left;
	}
	StageSeconds += Dt;
	Clock += Dt;
	bHoldsPace = false;
	bBreakHeld = false;
	if (CheckSchedule(In, Out))
	{
		return;
	}
	const bool bTimeOver = Stage == EBSWaveStage::Wave && Wave < Tables.Mode.FinalWave && StageSeconds >= Tables.WaveDuration - WaveClockEps;
	if (bTimeOver)
	{
		EndWave(Out);
		return;
	}
	AdvancePending(In, Out);
	switch (Stage)
	{
	case EBSWaveStage::Prep:
		Countdown = FMath::Max(Tables.PrepTime - StageSeconds, 0.0);
		PrepareGates(In, true, Out);
		if (StageSeconds >= Tables.PrepTime - WaveClockEps)
		{
			StartWave(In, Out);
		}
		break;
	case EBSWaveStage::Wave:
	{
		// Les ennemis sortis à ce pas ne sont pas encore dans In.AliveInWave : la vague ne peut pas finir sur ce pas
		if (Queue.Num() == 0 && Pending.Num() == 0 && ArrivedThisStep == 0 && In.AliveInWave <= 0)
		{
			EndWave(Out);
			break;
		}
		// Une vague ne traîne pas derrière un ou deux fuyards : ils restent, la suite arrive (comme au chrono).
		// La dernière vague se vide en entier
		TailTime = Tables.Rhythm.TailCount > 0 && Queue.Num() == 0 && Pending.Num() == 0 && ArrivedThisStep == 0
			&& In.AliveInWave <= Tables.Rhythm.TailCount && Wave < Tables.Mode.FinalWave ? TailTime + Dt : 0.0;
		if (TailTime > 0.0 && TailTime >= Tables.Rhythm.TailSeconds - WaveClockEps)
		{
			EndWave(Out);
			break;
		}
		if (Tables.UsesPortals())
		{
			const FBSWavePortals::FChanges Changes = Portals.Step(Dt, In.LivingHeroes, *In.SpawnsRng, *In.Ground);
			EmitGates(EBSWaveEventType::PortalsClosed, Changes.Close, Portals.GetPoints(), false, Out);
			EmitGates(EBSWaveEventType::PortalsOpened, Changes.Open, Portals.GetPoints(), false, Out);
			EmitGates(EBSWaveEventType::PortalsWarn, Changes.Warn, Portals.GetPoints(), true, Out);
		}
		StepSpawning(Dt, In, Out);
		if (Queue.Num() == 0)
		{
			CloseGates(Out); // tout est annoncé : portes et portails se referment
		}
		break;
	}
	case EBSWaveStage::Break:
	{
		if (!IsBossNext())
		{
			PrepareGates(In, true, Out);
		}
		const double Length = BreakSeconds(In);
		RestLength = Length;
		if (UsesCoopBreak(In) && In.bPlayersBusy)
		{
			HeldUntil = StageSeconds + Tables.Rhythm.ForgeGrace;
		}
		Countdown = FMath::Max(Length - StageSeconds, 0.0);
		bHoldsPace = UsesCoopBreak(In) && StageSeconds > SoloBreakSeconds(In) + WaveClockEps;
		if (StageSeconds < Length - WaveClockEps)
		{
			break;
		}
		bBreakHeld = UsesCoopBreak(In) && In.bPlayersBusy && StageSeconds < Tables.CoopBreakHoldMax - WaveClockEps;
		if (bBreakHeld)
		{
			break;
		}
		const double Grace = FMath::Min(HeldUntil, Tables.CoopBreakHoldMax);
		if (StageSeconds < Grace - WaveClockEps)
		{
			Countdown = Grace - StageSeconds;
			break;
		}
		// EnterStage remet bHoldsPace à faux : le pas qui termine la pause garde sa valeur
		const bool bKeepHold = bHoldsPace;
		if (Wave >= Tables.Mode.FinalWave)
		{
			StartBoss(true, Out);
		}
		else if (IsBossNext())
		{
			StartBoss(false, Out);
		}
		else
		{
			StartWave(In, Out);
		}
		bHoldsPace = bKeepHold;
		break;
	}
	default:
		break;
	}
}

bool FBSWaveFlow::CheckSchedule(const FBSWaveInput& In, TArray<FBSWaveEvent>& Out)
{
	const FBSWaveMode& Mode = Tables.Mode;
	if (Stage == EBSWaveStage::Boss || Stage == EBSWaveStage::Prep)
	{
		return false;
	}
	if (Stage == EBSWaveStage::Break && Wave >= Mode.FinalWave)
	{
		return false; // la pause finale réserve sa place au boss final
	}
	if (Wave < Mode.FinalWave && Mode.MidBossTimes.IsValidIndex(MidIndex) && In.PaceSeconds >= Mode.MidBossTimes[MidIndex])
	{
		StartBoss(false, Out);
		return true;
	}
	if (Mode.FinalBossDeadline > 0.0 && In.PaceSeconds >= Mode.FinalBossDeadline && !bFinalStarted
		&& (Stage != EBSWaveStage::Wave || Wave < Mode.FinalWave))
	{
		StartBoss(true, Out);
		return true;
	}
	return false;
}

void FBSWaveFlow::StartWave(const FBSWaveInput& In, TArray<FBSWaveEvent>& Out)
{
	++Wave;
	Special = BSWaveSchedule::PickSpecial(Wave, Streak, bAfterBoss, Tables, *In.WavesRng);
	bAfterBoss = false;
	bRift = In.bRiftAccepted;
	if (bRift)
	{
		Special = FString(); // une vague de Faille n'est pas aussi une vague spéciale (une seule annonce)
	}
	WaveHeroes = FMath::Max(In.HeroCount, 1);
	Queue = BSWaveCompose::Compose(Wave, Special, WaveHeroes, bRift ? BSWaveCompose::RiftTables(Tables) : Tables, *In.WavesRng, *In.SpawnsRng);
	GroupTimer = 0.0;
	PortalWait = 0.0;
	OpenGates(In, Out);
	EnterStage(EBSWaveStage::Wave, Out);
	FBSWaveEvent& E = Out.AddDefaulted_GetRef();
	E.Type = EBSWaveEventType::WaveStarted;
	E.Stage = Stage;
	E.Wave = Wave;
	E.Special = Special;
	E.bRift = bRift;
}

void FBSWaveFlow::EndWave(TArray<FBSWaveEvent>& Out)
{
	CancelSpawns(Out);
	FBSWaveEvent& E = Out.AddDefaulted_GetRef();
	E.Type = EBSWaveEventType::WaveEnded;
	E.Stage = EBSWaveStage::Break;
	E.Wave = Wave;
	E.bBossNext = IsBossNext();
	E.bRift = bRift;
	bRift = false;
	EnterStage(EBSWaveStage::Break, Out);
}

void FBSWaveFlow::StartBoss(bool bFinalBoss, TArray<FBSWaveEvent>& Out)
{
	bRift = false;
	CancelSpawns(Out);
	const int32 Index = MidIndex;
	if (bFinalBoss)
	{
		bFinalStarted = true;
	}
	else
	{
		++MidIndex;
	}
	EnterStage(EBSWaveStage::Boss, Out);
	FBSWaveEvent& E = Out.AddDefaulted_GetRef();
	E.Type = bFinalBoss ? EBSWaveEventType::StartFinalBoss : EBSWaveEventType::StartMidBoss;
	E.Stage = Stage;
	E.Wave = Wave;
	E.BossIndex = Index;
}

void FBSWaveFlow::NotifyBossDefeated(TArray<FBSWaveEvent>& Out)
{
	if (Stage != EBSWaveStage::Boss)
	{
		return;
	}
	CancelSpawns(Out);
	if (bFinalStarted)
	{
		EnterStage(EBSWaveStage::Over, Out);
		return;
	}
	bAfterBoss = true;
	EnterStage(EBSWaveStage::Break, Out);
}

void FBSWaveFlow::NotifyMatchOver(TArray<FBSWaveEvent>& Out)
{
	if (Stage == EBSWaveStage::Over)
	{
		return;
	}
	CancelSpawns(Out);
	EnterStage(EBSWaveStage::Over, Out);
}

void FBSWaveFlow::CancelSpawns(TArray<FBSWaveEvent>& Out)
{
	Queue.Reset();
	TArray<int32> Cancelled;
	for (const FPending& P : Pending)
	{
		Cancelled.Add(P.Id);
	}
	Pending.Reset();
	if (Cancelled.Num() > 0)
	{
		FBSWaveEvent& E = Out.AddDefaulted_GetRef();
		E.Type = EBSWaveEventType::GroupsCancelled;
		E.Stage = Stage;
		E.Wave = Wave;
		E.GroupIds = Cancelled;
	}
	CloseGates(Out);
	Gates.Reset();
	NextGates.Reset();
}

void FBSWaveFlow::EmitGates(EBSWaveEventType Type, const TArray<int32>& Ids, const TArray<FVector2D>& From, bool bSound, TArray<FBSWaveEvent>& Out) const
{
	if (Ids.Num() == 0)
	{
		return;
	}
	FBSWaveEvent& E = Out.AddDefaulted_GetRef();
	E.Type = Type;
	E.Stage = Stage;
	E.Wave = Wave;
	E.bRift = bRift;
	E.bWithSound = bSound;
	E.GateIds = Ids;
	for (const int32 I : Ids)
	{
		E.Points.Add(From[I]);
	}
}

void FBSWaveFlow::PrepareGates(const FBSWaveInput& In, bool bWithSound, TArray<FBSWaveEvent>& Out)
{
	if (!Tables.UsesGates() || Tables.UsesPortals())
	{
		return;
	}
	if (NextGates.Num() == 0)
	{
		const int32 N = BSWaveGates::Count(Wave + 1, In.HeroCount, Tables);
		NextGates = BSWaveGates::Pick(N, PreviousGates, In.LivingHeroes, Tables, *In.SpawnsRng, *In.Ground);
	}
	if (!bGatesShown)
	{
		bGatesShown = true;
		EmitGates(EBSWaveEventType::GatesAnnounced, NextGates, Tables.GatePoints, bWithSound, Out);
	}
}

void FBSWaveFlow::OpenGates(const FBSWaveInput& In, TArray<FBSWaveEvent>& Out)
{
	if (Tables.UsesPortals())
	{
		const TArray<int32> Lit = Portals.BeginWave(Wave, In.LivingHeroes, *In.SpawnsRng, *In.Ground);
		EmitGates(EBSWaveEventType::PortalsWarn, Lit, Portals.GetPoints(), true, Out);
		return;
	}
	if (!Tables.UsesGates())
	{
		return;
	}
	if (NextGates.Num() == 0)
	{
		// Godot (_open_gates) compte ici avec la vague déjà commencée : count(w + 1)
		PrepareGates(In, false, Out);
	}
	Gates = NextGates;
	NextGates.Reset();
	if (bRift)
	{
		const int32 N = BSWaveGates::Count(Wave, In.HeroCount, Tables, true);
		TArray<int32> Before;
		for (const int32 I : PreviousGates)
		{
			if (!Gates.Contains(I)) { Before.Add(I); }
		}
		Gates = BSWaveGates::PickMore(Gates, N, Before, In.LivingHeroes, Tables, *In.SpawnsRng, *In.Ground);
	}
	PreviousGates = Gates;
	GateCursor = 0;
	bGatesShown = true;
	EmitGates(EBSWaveEventType::GatesOpened, Gates, Tables.GatePoints, true, Out);
}

void FBSWaveFlow::CloseGates(TArray<FBSWaveEvent>& Out)
{
	if (Portals.IsRunning())
	{
		EmitGates(EBSWaveEventType::PortalsClosed, Portals.Stop(), Portals.GetPoints(), false, Out);
	}
	if (bGatesShown)
	{
		bGatesShown = false;
		FBSWaveEvent& E = Out.AddDefaulted_GetRef();
		E.Type = EBSWaveEventType::GatesClosed;
		E.Stage = Stage;
		E.Wave = Wave;
	}
}

void FBSWaveFlow::AdvancePending(const FBSWaveInput& In, TArray<FBSWaveEvent>& Out)
{
	ArrivedThisStep = 0;
	TArray<FPending> Due;
	TArray<FPending> Waiting;
	for (const FPending& P : Pending)
	{
		if (Clock >= P.DueClock - WaveClockEps)
		{
			Due.Add(P);
		}
		else
		{
			Waiting.Add(P);
		}
	}
	if (Due.Num() == 0)
	{
		return;
	}
	Pending = Waiting;
	for (FPending& P : Due)
	{
		FBSWaveEvent& E = Out.AddDefaulted_GetRef();
		E.GroupId = P.Id;
		E.Stage = Stage;
		E.Wave = Wave;
		if (!P.bAmbush && P.DueStage != Stage)
		{
			E.Type = EBSWaveEventType::GroupsCancelled;
			E.GroupIds.Add(P.Id);
			continue;
		}
		E.Type = EBSWaveEventType::GroupArrived;
		for (FBSWaveOrder& O : P.Orders)
		{
			O.Wave = Wave;
			O.HoldsWave = O.bBossAdd ? 0 : Wave; // une embuscade sortie pendant la pause ne retient pas la vague suivante
			O.HealthScale = BSWaveCompose::HealthMultiplier(Wave, Tables, WaveHeroes) * (bRift ? Tables.Rift.HealthMult : 1.0);
			O.DamageScale = BSWaveCompose::DamageMultiplier(Wave, Tables) * (bRift ? Tables.Rift.DamageMult : 1.0);
			O.XpScale = BSWaveSchedule::XpScale(In.XpTier, In.HeroCount, Tables);
			if (O.Entry.bElite && !O.bBossAdd)
			{
				O.HealthScale *= Tables.Rhythm.EliteHealth;
			}
			else if (!O.bBossAdd)
			{
				O.HealthScale *= BSWaveCompose::CrowdHealth(Wave, Tables);
				O.DamageScale *= BSWaveCompose::CrowdDamage(Wave, Tables);
				O.Share = BSWaveCompose::CrowdShare(Wave, Tables);
			}
			E.bBossAdd = O.bBossAdd;
		}
		E.Orders = P.Orders;
		ArrivedThisStep += P.Orders.Num();
	}
}

void FBSWaveFlow::StepSpawning(double Dt, const FBSWaveInput& In, TArray<FBSWaveEvent>& Out)
{
	if (Queue.Num() == 0 || In.LivingHeroes.Num() == 0)
	{
		return;
	}
	GroupTimer -= Dt;
	if (GroupTimer > WaveClockEps)
	{
		return;
	}
	const FBSWaveSpecial* Sp = Tables.FindSpecial(Special);
	const int32 Cap = BSWaveSchedule::MaxAlive(In.CrowdMinutes >= 0.0 ? In.CrowdMinutes : In.PaceSeconds / 60.0, In.HeroCount, Sp ? Sp->AliveMult : 1.0, Tables);
	int32 Room = BSWaveSchedule::FreeRoom(Cap, In.AliveTotal + ArrivedThisStep, GetAnnouncedCount());
	if (IsBossNext())
	{
		// Ce que la vague laisse debout accueille le boss : sa place reste libre sous la limite
		Room = FMath::Min(Room, HardRoom(In) - WaveBossRoom);
	}
	if (Room <= 0)
	{
		return;
	}
	// Arène dégarnie (début de vague, foule fauchée) : les groupes se suivent de près, puis reprennent leur cadence
	const bool bThin = static_cast<double>(Cap - Room) < Tables.Rhythm.RefillBelow * static_cast<double>(Cap);
	GroupTimer = bThin ? FMath::Min(Tables.Rhythm.RefillInterval, Tables.GroupInterval) : Tables.GroupInterval;
	int32 Gate = -1;
	if (Tables.UsesPortals())
	{
		Gate = Portals.ReadyGate(In.LivingHeroes);
		if (Gate < 0)
		{
			// Aucun portail libre : le groupe patiente, puis sort sur l'anneau après stall_fallback_time
			PortalWait += Dt;
			if (PortalWait < Tables.Portals.StallFallbackTime)
			{
				GroupTimer = 0.0;
				return;
			}
		}
	}
	const FBSWaveEntry First = Queue[0];
	const int32 Size = FMath::Min(First.bElite ? 1 : In.SpawnsRng->IntRange(1, Tables.GroupSizeMax), Room);
	FVector2D Center;
	if (Tables.UsesPortals())
	{
		if (!PickPortalCenter(Dt, In, Gate, Center, Out))
		{
			return;
		}
	}
	else
	{
		Center = Gates.Num() > 0 ? PickGateCenter(In) : PickRingCenter(In);
	}
	TArray<FBSWaveOrder> Orders;
	while (Orders.Num() < Size && Queue.Num() > 0)
	{
		const FBSWaveEntry Entry = Queue[0];
		if (Orders.Num() > 0 && (Entry.bElite || Entry.TypeId != First.TypeId))
		{
			break; // un groupe = un seul type ; un Élite sort seul
		}
		Queue.RemoveAt(0);
		const FVector2D At = Orders.Num() == 0 ? Center
			: BSWavePlacer::GroupMember(Center, In.LivingHeroes, In.Hazards, Tables, *In.SpawnsRng, *In.Ground);
		FBSWaveOrder Order;
		Order.Entry = Entry;
		Order.At = BSWavePlacer::ClampToArena(At, Tables);
		Order.AISeed = WaveAISeed(*In.SpawnsRng, NextGroupId, Orders.Num());
		Orders.Add(Order);
	}
	Announce(Orders, EBSWaveStage::Wave, false, true, BSWavePlacer::ClampToArena(Center, Tables), Out);
}

bool FBSWaveFlow::PickPortalCenter(double Dt, const FBSWaveInput& In, int32 Gate, FVector2D& OutCenter, TArray<FBSWaveEvent>& Out)
{
	if (Gate < 0)
	{
		OutCenter = PickRingCenter(In);
	}
	else if (!BSWaveGates::SpawnAt(Portals.GetPoints()[Gate], In.LivingHeroes, In.Hazards, Tables, *In.SpawnsRng, *In.Ground, OutCenter))
	{
		// Aucun point du portail assez loin des héros : nouvel essai au prochain intervalle
		PortalWait += FMath::Max(GroupTimer, Dt);
		if (PortalWait < Tables.Portals.StallFallbackTime)
		{
			return false;
		}
		OutCenter = PickRingCenter(In);
	}
	else if (Portals.NoteGroup(Gate))
	{
		TArray<int32> Closed;
		Closed.Add(Gate);
		EmitGates(EBSWaveEventType::PortalsClosed, Closed, Portals.GetPoints(), false, Out);
	}
	PortalWait = 0.0;
	return true;
}

FVector2D FBSWaveFlow::PickGateCenter(const FBSWaveInput& In)
{
	const int32 N = Gates.Num();
	for (int32 K = 0; K < N; ++K)
	{
		FVector2D At;
		if (BSWaveGates::SpawnAt(Tables.GatePoints[Gates[(GateCursor + K) % N]], In.LivingHeroes, In.Hazards, Tables, *In.SpawnsRng, *In.Ground, At))
		{
			++GateCursor;
			return At;
		}
	}
	++GateCursor;
	return PickRingCenter(In); // un héros campe devant chaque porte
}

FVector2D FBSWaveFlow::PickRingCenter(const FBSWaveInput& In)
{
	FVector2D Anchor(0.0, 0.0);
	if (In.LivingHeroes.Num() > 0)
	{
		In.SpawnsRng->PickIndex(In.LivingHeroes.Num()); // tirage de Godot, remplacé ensuite par le tour de rôle
		Anchor = In.LivingHeroes[BSWavePlacer::AnchorIndex(AnchorCursor, In.LivingHeroes.Num())];
		++AnchorCursor;
	}
	return BSWavePlacer::PickOnRing(Anchor, In.LivingHeroes, In.Hazards, Tables, *In.SpawnsRng, *In.Ground);
}

FVector2D FBSWaveFlow::PickBossPoint(bool bFinalBoss, const FBSWaveInput& In)
{
	if (!WaveInputReady(In))
	{
		return FVector2D(0.0, 0.0);
	}
	if (!bFinalBoss)
	{
		return PickRingCenter(In);
	}
	FVector2D Anchor(0.0, 0.0);
	FVector2D Facing(0.0, -1.0); // avant de Godot
	const int32 HeroIndex = In.SpawnsRng->PickIndex(In.LivingHeroes.Num());
	if (In.LivingHeroes.IsValidIndex(HeroIndex))
	{
		Anchor = In.LivingHeroes[HeroIndex];
		if (In.HeroFacings.IsValidIndex(HeroIndex) && In.HeroFacings[HeroIndex].Size() > 0.01)
		{
			Facing = In.HeroFacings[HeroIndex];
		}
	}
	for (int32 Attempt = 0; Attempt < Tables.BossFrontAttempts; ++Attempt)
	{
		const double Angle = std::atan2(Facing.Y, Facing.X) + In.SpawnsRng->RangeF(-Tables.BossFrontHalfAngle, Tables.BossFrontHalfAngle);
		const double Radius = In.SpawnsRng->RangeF(Tables.SpawnRingMin, Tables.SpawnRingMax);
		const FVector2D P(Anchor.X + std::cos(Angle) * Radius, Anchor.Y + std::sin(Angle) * Radius);
		if (BSWavePlacer::IsValid(P, In.LivingHeroes, In.Hazards, Tables, *In.Ground) && In.Ground->SeesPoint(Anchor, P))
		{
			return P;
		}
	}
	return BSWavePlacer::PickOnRing(Anchor, In.LivingHeroes, In.Hazards, Tables, *In.SpawnsRng, *In.Ground);
}

void FBSWaveFlow::Announce(TArray<FBSWaveOrder>& Orders, EBSWaveStage DueStage, bool bAmbush, bool bSound, const FVector2D& SoundPoint,
	TArray<FBSWaveEvent>& Out)
{
	if (Orders.Num() == 0)
	{
		return;
	}
	FPending P;
	P.Id = NextGroupId++;
	P.DueClock = Clock + static_cast<double>(BSProgressionNum::Round(Tables.MarkerTime * WaveTicksPerSecond)) / WaveTicksPerSecond;
	P.DueStage = DueStage;
	P.bAmbush = bAmbush;
	P.Orders = Orders;
	Pending.Add(P);
	FBSWaveEvent& E = Out.AddDefaulted_GetRef();
	E.Type = EBSWaveEventType::GroupAnnounced;
	E.Stage = Stage;
	E.Wave = Wave;
	E.GroupId = P.Id;
	E.bBossAdd = Orders[0].bBossAdd;
	E.MarkerSeconds = Tables.MarkerTime;
	E.bWithSound = bSound && ShouldPlayGroupSound(SoundPoint);
	E.Points.Add(SoundPoint);
	E.Orders = Orders;
}

bool FBSWaveFlow::ShouldPlayGroupSound(const FVector2D& At)
{
	if (!Tables.bGroupSound)
	{
		return false;
	}
	// Une porte qui crache plusieurs groupes à la suite ne fait pas une rafale de sons
	if (Clock - SoundClock < Tables.GroupSoundMinGap - WaveClockEps && BSWavePlacer::Distance(SoundAt, At) < Tables.GroupSoundMergeRadius)
	{
		return false;
	}
	SoundClock = Clock;
	SoundAt = At;
	return true;
}

int32 FBSWaveFlow::HardRoom(const FBSWaveInput& In) const
{
	return BSWaveSchedule::FreeRoom(Tables.MaxAliveCap, In.AliveTotal + ArrivedThisStep, GetAnnouncedCount());
}

void FBSWaveFlow::GiveForgeGrace()
{
	if (Stage != EBSWaveStage::Prep && Stage != EBSWaveStage::Break)
	{
		return;
	}
	const double Latest = FMath::Max(RestLength - Tables.Rhythm.ForgeGrace, 0.0);
	if (StageSeconds > Latest)
	{
		StageSeconds = Latest;
		Countdown = FMath::Max(RestLength - StageSeconds, 0.0);
	}
}

void FBSWaveFlow::AddAmbush(const TArray<FBSWaveEntry>& Entries, const TArray<FVector2D>& Points, const FBSWaveInput& In, TArray<FBSWaveEvent>& Out)
{
	if (Stage == EBSWaveStage::Over || In.SpawnsRng == nullptr)
	{
		return;
	}
	TArray<FBSWaveOrder> Orders;
	const int32 N = FMath::Min(FMath::Min(Entries.Num(), Points.Num()), HardRoom(In));
	for (int32 i = 0; i < N; ++i)
	{
		if (!FBSWaveTables::HasValue(Tables.TypeCosts, Entries[i].TypeId))
		{
			continue; // type pas encore porté dans Unreal
		}
		FBSWaveOrder Order;
		Order.Entry = Entries[i];
		Order.At = BSWavePlacer::ClampToArena(Points[i], Tables);
		Order.bAmbush = true;
		Order.AISeed = WaveAISeed(*In.SpawnsRng, NextGroupId, i);
		Orders.Add(Order);
	}
	if (Orders.Num() > 0)
	{
		Announce(Orders, Stage, true, false, Orders[0].At, Out);
	}
}

void FBSWaveFlow::AddBossAdd(const FString& TypeId, const FVector2D& Point, const FBSWaveInput& In, TArray<FBSWaveEvent>& Out)
{
	if (Stage != EBSWaveStage::Boss)
	{
		return;
	}
	FBSWaveEntry Entry;
	Entry.TypeId = TypeId;
	AddExtra(Entry, Point, In, Out);
}

void FBSWaveFlow::AddExtra(const FBSWaveEntry& Entry, const FVector2D& Point, const FBSWaveInput& In, TArray<FBSWaveEvent>& Out)
{
	if ((Stage != EBSWaveStage::Boss && Stage != EBSWaveStage::Wave) || In.SpawnsRng == nullptr || HardRoom(In) <= 0 || !FBSWaveTables::HasValue(Tables.TypeCosts, Entry.TypeId))
	{
		return;
	}
	FBSWaveOrder Order;
	Order.Entry = Entry;
	Order.At = BSWavePlacer::KeepAway(BSWavePlacer::ClampToArena(Point, Tables), In.LivingHeroes, Tables.BossAddMinDistance, Tables);
	Order.bBossAdd = Stage == EBSWaveStage::Boss;
	Order.AISeed = WaveAISeed(*In.SpawnsRng, NextGroupId, 0);
	TArray<FBSWaveOrder> Orders;
	Orders.Add(Order);
	Announce(Orders, Stage, false, true, Order.At, Out);
}

TArray<FBSWaveTracked> FBSWaveFlow::RecoverEscaped(double Dt, const TArray<FBSWaveTracked>& Enemies, const FBSWaveInput& In)
{
	TArray<FBSWaveTracked> Moved;
	if (Stage == EBSWaveStage::Over || !WaveInputReady(In))
	{
		return Moved;
	}
	TArray<FOutside> Still;
	for (const FBSWaveTracked& Enemy : Enemies)
	{
		if (!BSWavePlacer::Escaped(Enemy.At, Tables))
		{
			continue;
		}
		FOutside Item;
		Item.Id = Enemy.Id;
		for (const FOutside& Old : Outside)
		{
			if (Old.Id == Enemy.Id)
			{
				Item.Seconds = Old.Seconds;
			}
		}
		Item.Seconds += Dt;
		if (Item.Seconds < Tables.EscapeDelay - WaveClockEps)
		{
			Still.Add(Item);
			continue;
		}
		FBSWaveTracked Back;
		Back.Id = Enemy.Id;
		Back.At = BSWavePlacer::PickOnRing(BSWavePlacer::ClampToArena(Enemy.At, Tables), In.LivingHeroes, In.Hazards, Tables, *In.SpawnsRng, *In.Ground);
		Moved.Add(Back);
	}
	Outside = Still;
	return Moved;
}
