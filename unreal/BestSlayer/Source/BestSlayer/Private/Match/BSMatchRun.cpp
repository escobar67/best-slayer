// Partie complète en logique pure : enchaînement de match_server.gd et wave_manager.gd autour de FBSWaveFlow.

#include "Match/BSMatchRun.h"
#include "Core/BSLangue.h"

#include "Waves/BSWaveCompose.h"
#include "Core/BSRunSave.h"

namespace
{
	/** Ennemis d'une Faille Instable : budget de vague × danger_budget_mult (event_rules.gd > breach_danger). */
	const TCHAR* const MatchBreachSpecial = TEXT("faille_instable");

	/** Seul mode qui verse la prime des vagues courtes (match_server.gd > reward_short_wave). */
	const TCHAR* const MatchShortMode = TEXT("tranche");

	EBSMatchStage MatchStageOf(EBSWaveStage Stage)
	{
		switch (Stage)
		{
		case EBSWaveStage::Prep: return EBSMatchStage::Prep;
		case EBSWaveStage::Wave: return EBSMatchStage::Wave;
		case EBSWaveStage::Break: return EBSMatchStage::Break;
		case EBSWaveStage::Boss: return EBSMatchStage::Boss;
		case EBSWaveStage::Over: break;
		}
		return EBSMatchStage::Over;
	}
}

bool FBSMatchRun::Begin(const FBSMatchFiles& Files, const FBSMatchChoice& InChoice, IBSMatchHost& InHost, TArray<FString>& OutErrors)
{
	Host = nullptr;
	const int32 ErrorsBefore = OutErrors.Num();
	Choice = InChoice;

	FBSMatchConfig MatchConfig;
	MatchConfig.Load(Files.ArenaWaves, Choice.Mode, Choice.Difficulty, OutErrors);
	FBSWaveSelection Selection;
	Selection.Mode = MatchConfig.Mode.Id;
	Selection.Difficulty = MatchConfig.Difficulty;
	Selection.Map = Choice.Map;
	Selection.AvailableTypes = Choice.EnemyTypes;
	Selection.Seed = Choice.Seed;
	FBSWaveTables Tables;
	FBSWaveTables::Build(Files.ArenaWaves, Files.Enemies, Files.ArenaMaps, Selection, Tables, OutErrors);
	FBSEventsConfig EventsConfig;
	EventsConfig.Load(Files.Events, OutErrors);
	FBSRiftConfig RiftConfig;
	RiftConfig.Load(Files.ArenaWaves, OutErrors);
	if (OutErrors.Num() > ErrorsBefore)
	{
		return false;
	}
	// La carte peut changer la taille de l'arène : les points de réapparition la suivent
	MatchConfig.ArenaHalfSize = static_cast<float>(Tables.ArenaHalfSize);
	MatchConfig.ArenaRadius = static_cast<float>(Tables.ArenaRadius);
	const FString MapRules = FBSFlatJson::Key(FBSFlatJson::Key(TEXT("maps"), Choice.Map), TEXT("arena_overrides"));
	MatchConfig.BossArenaEdge = Files.ArenaMaps.NumberOr(FBSFlatJson::Key(MapRules, TEXT("boss_arena_edge")),
		Files.ArenaWaves.NumberOr(TEXT("boss_arena_edge"), MatchConfig.ArenaHalfSize + 3.f));
	Choice.Mode = MatchConfig.Mode.Id;
	Choice.Difficulty = MatchConfig.Difficulty;

	Host = &InHost;
	Rng.BeginMatch(Choice.Seed);
	State.Start(MatchConfig, Choice.Team);
	Flow.Begin(Tables);
	Events.Setup(EventsConfig, Choice.Mode, State.IsSolo(), &Rng, this);
	Rift.Setup(RiftConfig, EventsConfig.Placement, Choice.Mode, &Rng, this);
	FinalBoss = !Choice.FinalBoss.IsEmpty() ? Choice.FinalBoss
		: BSMatchRules::FinalBossFor(MatchConfig.Mode, Files.Bosses.Texts(TEXT("final_boss_pool")), Choice.Seed);
	UsedMidBosses.Reset();
	bFinalBossUp = false;
	BossCount = 1;
	BossHealthMult = 1.f;
	Twist = FBSMatchTwist();
	BossesUp = 0;
	bFinished = false;
	Input = FBSWaveInput();
	Heroes.Reset();
	WaveEvents.Reset();
	BossOrders.Reset();
	Notices.Reset();
	return true;
}

EBSSuspendBar FBSMatchRun::SuspendBar() const
{
	const EBSMatchStage Stage = State.GetStage();
	if (!Host || bFinished || !State.IsSolo() || Stage == EBSMatchStage::Over)
	{
		return EBSSuspendBar::Never;
	}
	if (Stage == EBSMatchStage::Boss || BossesUp > 0)
	{
		return bFinalBossUp ? EBSSuspendBar::FinalBoss : EBSSuspendBar::Boss;
	}
	if (Stage == EBSMatchStage::Wave)
	{
		return EBSSuspendBar::Wave;
	}
	for (const FBSEventHero& H : Heroes)
	{
		if (!H.bAlive || State.IsDown(H.Slot)) { return EBSSuspendBar::HeroDown; }
	}
	return EBSSuspendBar::None;
}

void FBSMatchRun::FillSave(FBSRunSave& Out) const
{
	const FBSMatchRunStats& Stats = State.GetRunStats();
	Out.Seed = static_cast<int64>(Choice.Seed);
	Out.Mode = BSSaveJson::ToUtf8(Choice.Mode);
	Out.Map = BSSaveJson::ToUtf8(Choice.Map);
	Out.Difficulty = BSSaveJson::ToUtf8(Choice.Difficulty);
	Out.FinalBoss = BSSaveJson::ToUtf8(FinalBoss);
	Out.Rng = Rng.Snapshot();
	Out.Waves = Flow.MakeSave();
	Out.Ticks = State.GetTick();
	Out.Kills = State.GetKills();
	Out.DamageDealt = State.GetDamageDealt();
	Out.RespawnsUsed = State.GetRespawnsUsed();
	Out.MaxStreak = Stats.MaxStreak;
	Out.BossesKilled = Stats.BossesKilled;
	Out.BestBossTime = Stats.BestBossTime;
	Out.Pace = SlowestPace;
	Out.UsedBosses.clear();
	for (const FString& Id : UsedMidBosses) { Out.UsedBosses.push_back(BSSaveJson::ToUtf8(Id)); }
	Out.Pacts = Events.Pacts();
	Out.Rift = Rift.Counters();
	Out.RelayCount = RelayCount;
	Out.WordCount = WordCount;
}

void FBSMatchRun::Resume(const FBSRunSave& Save)
{
	if (!Host || bFinished)
	{
		return;
	}
	const auto Whole = [](int64 V) { return static_cast<int32>(FMath::Clamp<int64>(V, 0, 2147483647LL)); };
	FBSMatchStateSave Counters;
	Counters.Tick = Whole(Save.Ticks);
	Counters.Kills = Save.Kills;
	Counters.DamageDealt = Whole(Save.DamageDealt);
	Counters.DamageTaken = Whole(Save.DamageTaken);
	Counters.RespawnsUsed = Save.RespawnsUsed;
	Counters.Wave = Save.Waves.Wave;
	Counters.MaxStreak = Save.MaxStreak;
	Counters.BossesKilled = Save.BossesKilled;
	Counters.BestBossTime = Save.BestBossTime;
	State.Restore(Counters, SoloSlot);
	NotePace(Save.Pace);
	const FBSWaveTables Tables = Flow.GetTables(); // copie : Restore vide le déroulé avant de la relire
	Flow.Restore(Tables, Save.Waves);
	UsedMidBosses.Reset();
	for (const std::string& Id : Save.UsedBosses) { UsedMidBosses.Add(BSSaveJson::FromUtf8(Id)); }
	Rift.RestoreCounters(Save.Rift);
	Events.RestorePacts(Save.Pacts);
	RelayCount = FMath::Max(Save.RelayCount, 0);
	WordCount = FMath::Max(Save.WordCount, 0);
	// En dernier : rien de ce qui précède ne doit décaler un flux
	Rng.Restore(Save.Rng);
}

void FBSMatchRun::FillWaveInput(const FBSMatchWorldInput& World)
{
	Input.PaceSeconds = State.PaceClock();
	Input.CrowdMinutes = ProgressMinutes();
	Input.LivingHeroes.Reset();
	Input.HeroFacings.Reset();
	Input.HeroCount = 0;
	Heroes.Reset();
	for (int32 i = 0; i < World.Heroes.Num(); ++i)
	{
		const FBSMatchHero& H = World.Heroes[i];
		if (!H.bConnected)
		{
			continue;
		}
		++Input.HeroCount;
		FBSEventHero E;
		E.Slot = H.Slot;
		E.bAlive = H.bAlive;
		E.Pos = H.Pos;
		Heroes.Add(E);
		if (H.bAlive)
		{
			Input.LivingHeroes.Add(H.Pos);
			Input.HeroFacings.Add(World.Facings.IsValidIndex(i) ? World.Facings[i] : FVector2D(0.0, 0.0));
		}
	}
	Input.HeroCount = FMath::Max(Input.HeroCount, 1);
	Input.bCoop = !State.IsSolo();
	Input.bPlayersBusy = World.bPlayersBusy;
	Input.AliveTotal = World.AliveTotal;
	Input.AliveInWave = World.AliveInWave;
	Input.Hazards = World.Hazards;
	Input.MinBreakSeconds = static_cast<double>(Rift.BreakTime(0.f));
	Input.bRiftAccepted = Rift.IsAccepted();
	Input.XpTier = World.XpTier;
	Input.Ground = World.Ground;
	Input.WavesRng = Rng.Stream(TEXT("waves"));
	Input.SpawnsRng = Rng.Stream(TEXT("spawns"));
}

void FBSMatchRun::Tick(const FBSMatchWorldInput& World)
{
	if (!Host || bFinished)
	{
		return;
	}
	State.Tick(World.Heroes);
	FillWaveInput(World);
	if (State.IsOver())
	{
		Finish();
		return;
	}
	const int32 From = WaveEvents.Num();
	const bool bEventRunning = Events.IsActive();
	Flow.Step(StepSeconds, Input, WaveEvents);
	if (Flow.IsFinalBoss()) { State.NoteFinalBoss(); }
	if (Flow.HoldsPaceClock())
	{
		State.NoteBreakBonusTick();
	}
	FollowWaves(From);
	// Un événement ouvert à ce pas commence à compter au suivant : durée pleine
	if (bEventRunning)
	{
		Events.Tick(static_cast<float>(StepSeconds), Heroes);
	}
	for (int32 i = Events.Chests().Num() - 1; i >= 0; --i)
	{
		const FBSBreachChest Chest = Events.Chests().IsValidIndex(i) ? Events.Chests()[i] : FBSBreachChest();
		for (const FBSEventHero& H : Heroes)
		{
			if (Chest.Id > 0 && H.bAlive && Touches(H.Pos, Chest.Pos, ChestRadius))
			{
				Events.OpenChest(Chest.Id, H);
				break;
			}
		}
	}
	if (State.IsOver())
	{
		Finish();
	}
}

void FBSMatchRun::FollowWaves(int32 From)
{
	// La liste grandit pendant la boucle (embuscade, fin de partie) : bornes relues, copies plutôt que références
	for (int32 i = From; i < WaveEvents.Num(); ++i)
	{
		const EBSWaveEventType Type = WaveEvents[i].Type;
		const EBSWaveStage Stage = WaveEvents[i].Stage;
		const int32 Wave = WaveEvents[i].Wave;
		const int32 BossIndex = WaveEvents[i].BossIndex;
		const bool bBossNext = WaveEvents[i].bBossNext;
		switch (Type)
		{
		case EBSWaveEventType::StageChanged:
			State.SetStage(MatchStageOf(Stage)); // même phase (départ, reprise) : refusé sans effet
			break;
		case EBSWaveEventType::WaveStarted:
			State.NoteWaveStarted(Wave);
			Rift.OnWaveStarting();
			break;
		case EBSWaveEventType::WaveEnded:
			if (Choice.Mode == MatchShortMode)
			{
				Host->RewardWave(Wave);
			}
			Host->CollectLoot();
			Rift.OnWaveCleared(Heroes);
			Events.OnWaveCleared(Wave, bBossNext, Heroes);
			Rift.OnBreakStarted(Wave, bBossNext, Events.HasPoi(), Heroes);
			break;
		case EBSWaveEventType::StartMidBoss:
			OrderBoss(false, BossIndex);
			break;
		case EBSWaveEventType::StartFinalBoss:
			OrderBoss(true, BossIndex);
			break;
		default:
			break;
		}
	}
}

void FBSMatchRun::SetBossRules(int32 Count, float HealthMult)
{
	BossCount = FMath::Max(Count, 1);
	BossHealthMult = BossCount > 1 && HealthMult > 0.f ? HealthMult : 1.f;
}

void FBSMatchRun::SetTwist(const FBSMatchTwist& InTwist)
{
	Twist = InTwist;
	FBSWaveTables Tables = Flow.GetTables();
	Twist.Apply(Tables);
	Flow.Begin(Tables);
	Rift.Tune(Twist.RiftChance, Twist.RiftMax);
	if (Twist.bNoLives)
	{
		FBSMatchConfig Rules = State.GetConfig();
		Rules.SoloRespawns = 0;
		Rules.bCoopAutoRespawn = false; // en coop : seul un allié relève
		State.Start(Rules, Choice.Team);
	}
}

void FBSMatchRun::OrderBoss(bool bFinal, int32 MidIndex)
{
	FBSGameRng* BossRng = Rng.Stream(TEXT("boss"));
	FBSGameRng* SpawnsRng = Rng.Stream(TEXT("spawns"));
	if (!BossRng || !SpawnsRng)
	{
		return;
	}
	FBSMatchBossOrder Order;
	Order.bFinal = bFinal;
	const FBSMatchConfig& Rules = State.GetConfig();
	if (bFinal)
	{
		Order.Id = FinalBoss;
		const float* Health = Rules.Mode.FinalBossHealth.Find(FinalBoss);
		const float* Damage = Rules.Mode.FinalBossDamageMult.Find(FinalBoss);
		Order.Health = Health ? *Health : 0.f;
		Order.DamageMult = Damage ? *Damage : 1.f;
	}
	else
	{
		// Le boss final de la partie ne se montre jamais avant sa vague
		FBSMatchModeRules MidRules = Rules.Mode;
		MidRules.MidBossPool.RemoveAll([this](const FString& Id) { return Id == FinalBoss; });
		const FBSMidBossPick Pick = BSMatchRules::MidBossSlot(MidIndex, MidRules, UsedMidBosses, *BossRng);
		UsedMidBosses.Add(Pick.Id);
		Order.Id = Pick.Id;
		Order.Health = Pick.Health;
		Order.DamageMult = Pick.DamageMult;
		Order.XpScale = MidIndex + 1;
	}
	// Jamais d'événement ni de Faille pendant un boss (GDD Événements R4)
	Events.Clear(TEXT("boss"));
	Rift.Clear();
	// Tiré même si le boss a sa porte : le flux de hasard reste le même
	Order.At = Flow.PickBossPoint(bFinal, Input);
	// Graine du boss dérivée de la partie : ne décale aucun flux
	const FString SeedKey = FString(TEXT("boss_ai")) + FString::FromInt(bFinal ? 99 : MidIndex);
	const auto SeedOf = [this](const FString& Key) { return static_cast<int32>(FBSRngStreams::DeriveSeed(Choice.Seed, Key) & 0x7fffffffULL); };
	Order.AISeed = SeedOf(SeedKey);
	Order.HealthMult = BossHealthMult * Rules.BossHealthMult * static_cast<float>(Twist.BossHealth);
	Order.DamageMult *= Rules.BossDamageMult;
	Order.PatienceMult = Rules.BossPatienceMult;
	const float* StaggerCap = Rules.BossStaggerCap.Find(Order.Id);
	Order.StaggerCap = StaggerCap ? *StaggerCap : 0.f;
	Order.RiposteCooldownMult = Rules.BossRiposteCooldownMult;
	Order.RecoverMult = Rules.BossRecoverMult;
	Order.HitCapShare = Rules.BossHitCap;
	Order.bChains = Rules.bBossChains;
	bFinalBossUp = bFinal;
	BossesUp = BossCount;
	State.NoteBossSpawned();
	BossOrders.Add(Order);
	// Jumeaux (wave_manager.gd > _spawn_twin_bosses) : mêmes réglages, chacun sur l'anneau, jamais devant le héros
	for (int32 i = 1; i < BossCount; ++i)
	{
		FBSMatchBossOrder Twin = Order;
		Twin.bTwin = true;
		Twin.At = Flow.PickBossPoint(false, Input);
		Twin.AISeed = SeedOf(SeedKey + TEXT(":jumeau") + FString::FromInt(i));
		BossOrders.Add(Twin);
	}
}

void FBSMatchRun::NoteBossKilled(int32 Slot)
{
	if (!Host || State.IsOver() || Flow.GetStage() != EBSWaveStage::Boss)
	{
		return;
	}
	if (--BossesUp > 0)
	{
		State.NoteKill(Slot);
		return;
	}
	State.NoteBossKilled(Slot, bFinalBossUp);
	const int32 From = WaveEvents.Num();
	Flow.NotifyBossDefeated(WaveEvents);
	FollowWaves(From);
	if (State.IsOver())
	{
		Finish();
		return;
	}
	Host->RewardMidBoss(Flow.GetWave());
	Host->CollectLoot();
	for (const FBSEventHero& H : Heroes)
	{
		Host->OpenRewardOffer(H.Slot, TEXT("epique")); // chacun la sienne, à terre ou debout
	}
	Host->NoteBossReward(TEXT("epique"));
}

void FBSMatchRun::NoteBossMissing()
{
	if (!Host || State.IsOver() || Flow.GetStage() != EBSWaveStage::Boss)
	{
		return;
	}
	if (--BossesUp > 0)
	{
		return;
	}
	if (bFinalBossUp)
	{
		State.Lose(TEXT("boss_missing"));
		Finish();
		return;
	}
	const int32 From = WaveEvents.Num();
	Flow.NotifyBossDefeated(WaveEvents);
	FollowWaves(From);
}

void FBSMatchRun::NoteHeroDied(int32 Slot, const FVector2D& Pos)
{
	State.NoteHeroDied(Slot, Pos);
	if (State.IsOver())
	{
		Finish();
	}
}

void FBSMatchRun::Abandon()
{
	State.Abandon();
	Finish();
}

void FBSMatchRun::Finish()
{
	if (bFinished || !Host)
	{
		return;
	}
	bFinished = true;
	Events.Clear(TEXT("match_over"));
	Rift.Clear();
	Flow.NotifyMatchOver(WaveEvents);
}

void FBSMatchRun::AddBossAdd(const FString& TypeId, const FVector2D& Point)
{
	if (Host && !State.IsOver())
	{
		Flow.AddBossAdd(TypeId, Point, Input, WaveEvents);
	}
}

void FBSMatchRun::Relay(const FString& TypeId, const FVector2D& Point)
{
	if (!Host || State.IsOver() || Twist.RelayEvery <= 0 || Flow.GetStage() != EBSWaveStage::Wave || ++RelayCount < Twist.RelayEvery)
	{
		return;
	}
	RelayCount = 0;
	FBSWaveEntry Entry;
	Entry.TypeId = TypeId;
	Flow.AddExtra(Entry, Point, Input, WaveEvents);
}

bool FBSMatchRun::LastWord()
{
	if (State.IsOver() || Twist.LastWordEvery <= 0 || ++WordCount < Twist.LastWordEvery) { return false; }
	WordCount = 0;
	return true;
}

void FBSMatchRun::CallGuard(const FVector2D& BossAt, bool bPhase)
{
	FBSGameRng* Spawns = Rng.Stream(TEXT("spawns"));
	const int32 Count = bPhase ? Twist.GuardPhase : Twist.GuardStart;
	if (!Host || State.IsOver() || !Spawns || Count <= 0 || Flow.GetStage() != EBSWaveStage::Boss)
	{
		return;
	}
	const FBSWaveTables& Tables = Flow.GetTables();
	const TArray<FString> Types = BSWaveCompose::UnlockedTypes(Flow.GetWave(), Tables);
	for (int32 I = 0; I < Count && Types.Num() > 0; ++I)
	{
		FBSWaveEntry Entry;
		Entry.bElite = true;
		Entry.TypeId = Types[Spawns->PickIndex(Types.Num())];
		if (Tables.Affixes.Num() > 0) { Entry.Affix = Tables.Affixes[Spawns->PickIndex(Tables.Affixes.Num())]; }
		Flow.AddExtra(Entry, FVector2D(BossAt.X + (I % 2 == 0 ? Twist.GuardSide : -Twist.GuardSide), BossAt.Y), Input, WaveEvents);
	}
}

// --- Interactions -----------------------------------------------------------------------------------------------------

const FBSEventHero* FBSMatchRun::FindHero(int32 Slot) const
{
	for (const FBSEventHero& H : Heroes)
	{
		if (H.Slot == Slot)
		{
			return &H;
		}
	}
	return nullptr;
}

FString FBSMatchRun::Interact(int32 Slot)
{
	const FBSEventHero* Found = FindHero(Slot);
	if (!Found || State.IsOver())
	{
		return TEXT("not_in_match");
	}
	const FBSEventHero Hero = *Found;
	if (Events.HasPoi() && Touches(Hero.Pos, Events.PoiPos(), PoiRadius))
	{
		return Events.Interact(Hero);
	}
	if (Rift.IsPortalOpen() && Touches(Hero.Pos, Rift.PortalPos(), PoiRadius))
	{
		return Rift.Interact(Hero);
	}
	return TEXT("out_of_reach");
}

FString FBSMatchRun::Prompt(int32 Slot) const
{
	const FBSEventHero* Hero = FindHero(Slot);
	if (!Hero || !Hero->bAlive || State.IsOver())
	{
		return FString();
	}
	if (Events.HasPoi() && Touches(Hero->Pos, Events.PoiPos(), PoiRadius))
	{
		return Events.Prompt(*Hero);
	}
	return Rift.IsPortalOpen() && Touches(Hero->Pos, Rift.PortalPos(), PoiRadius) ? Rift.Prompt() : FString();
}

bool FBSMatchRun::PromptActs(int32 Slot) const
{
	const FBSEventHero* Hero = FindHero(Slot);
	return Hero && (!Events.HasPoi() || !Touches(Hero->Pos, Events.PoiPos(), PoiRadius) || Events.PromptActs(*Hero));
}

bool FBSMatchRun::IsInteractTaken(int32 Slot) const
{
	// Un pacte refusé garde la touche : le joueur lit pourquoi, au lieu de voir la forge s'ouvrir devant l'autel
	return !Prompt(Slot).IsEmpty() && (PromptActs(Slot) || Events.Active().Type == EBSMatchEventType::Altar);
}

FString FBSMatchRun::BuyFromMerchant(int32 Slot, int32 Index)
{
	const FBSEventHero* Hero = FindHero(Slot);
	return Hero && !State.IsOver() ? Events.Buy(*Hero, Index) : FString(BS_N("Acheteur absent de la partie"));
}

FVector2D FBSMatchRun::SafePoint(int32 Slot, const TArray<FVector2D>& Enemies, const TArray<FVector2D>& Hazards, const IBSWaveGround* Ground) const
{
	TArray<FVector2D> Candidates;
	for (const FVector2D& P : BSMatchRules::RespawnCandidates(State.GetConfig()))
	{
		if (!Ground || Ground->IsCalm(P))
		{
			Candidates.Add(P);
		}
	}
	TArray<FVector2D> Allies;
	for (const FBSEventHero& H : Heroes)
	{
		if (H.bAlive && H.Slot != Slot)
		{
			Allies.Add(H.Pos);
		}
	}
	const int32 Best = BSMatchRules::ChooseSafePoint(Candidates, Enemies, Hazards, Allies);
	return Candidates.IsValidIndex(Best) ? Candidates[Best] : FVector2D(0.0, 0.0);
}

// --- Sorties ----------------------------------------------------------------------------------------------------------

TArray<FBSWaveEvent> FBSMatchRun::TakeWaveEvents()
{
	TArray<FBSWaveEvent> Out = WaveEvents;
	WaveEvents.Reset();
	return Out;
}

TArray<FBSMatchBossOrder> FBSMatchRun::TakeBossOrders()
{
	TArray<FBSMatchBossOrder> Out = BossOrders;
	BossOrders.Reset();
	return Out;
}

TArray<FBSEventNotice> FBSMatchRun::TakeNotices()
{
	TArray<FBSEventNotice> Out = Events.TakeNotices();
	for (const FBSEventNotice& N : Rift.TakeNotices())
	{
		Out.Add(N);
	}
	return Out;
}

// --- Relais des événements --------------------------------------------------------------------------------------------

bool FBSMatchRun::IsFree(const FVector2D& Pos) const
{
	return !Input.Ground || Input.Ground->IsCalm(Pos);
}

TArray<FBSAmbushEntry> FBSMatchRun::ComposeDanger(int32 Wave, float BudgetMult, FBSGameRng& InRng)
{
	FBSWaveTables Tables = Flow.GetTables();
	FBSWaveSpecial Special;
	Special.Id = MatchBreachSpecial;
	Special.BudgetMult = static_cast<double>(BudgetMult);
	Tables.Specials.Add(Special);
	TArray<FBSAmbushEntry> Out;
	for (const FBSWaveEntry& E : BSWaveCompose::Compose(FMath::Max(Wave, 1), Special.Id, 1, Tables, InRng, InRng))
	{
		FBSAmbushEntry A;
		A.Type = E.TypeId;
		A.bElite = E.bElite;
		A.Affix = E.Affix;
		Out.Add(A);
	}
	return Out;
}

void FBSMatchRun::SpawnAmbush(const TArray<FBSAmbushEntry>& Entries, const TArray<FVector2D>& Positions)
{
	TArray<FBSWaveEntry> Wanted;
	for (const FBSAmbushEntry& A : Entries)
	{
		FBSWaveEntry E;
		E.TypeId = A.Type;
		E.bElite = A.bElite;
		E.Affix = A.Affix;
		Wanted.Add(E);
	}
	Flow.AddAmbush(Wanted, Positions, Input, WaveEvents);
}
