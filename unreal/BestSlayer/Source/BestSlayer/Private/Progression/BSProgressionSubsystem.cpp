#include "Progression/BSProgressionSubsystem.h"

#include "Audio/BSAudioSubsystem.h"
#include "BestSlayer.h"
#include "Combat/BSEnemyHit.h"
#include "Components/CapsuleComponent.h"
#include "Core/BSRunSave.h"
#include "Data/BSGameDataSubsystem.h"
#include "Enemies/BSEnemyBase.h"
#include "Engine/GameInstance.h"
#include "Engine/World.h"
#include "EngineUtils.h"
#include "Game/BSAutoPilot.h"
#include "GameFramework/Character.h"
#include "GameFramework/PlayerController.h"
#include "HAL/IConsoleManager.h"
#include "Hero/Common/BSFlatJsonLoader.h"
#include "Materials/MaterialInterface.h"
#include "Misc/Paths.h"
#include "Progression/BSGroundPickup.h"
#include "Progression/BSProgressionNum.h"
#include "PvP/BSPvpJsonNumbers.h"
#include "UI/BSCombatHud.h"
#include "UI/BSOfferScreenWidget.h"

namespace BSProgressionSubsystemDetail
{
	TAutoConsoleVariable<int32> CVarProgression(TEXT("bs.Progression"),
		0,
		TEXT("1 : la partie en cours reçoit l'expérience, les cartes, l'or et les matériaux portés de Godot (Progression/). 0 : pas démarré (n'arrête pas une partie en cours)."),
		ECVF_Default);

	/** Hauteur du point visé sur le héros (cm). */
	constexpr double ChestCm = 90.0;
	/** Une image très longue ne fait pas traverser l'arène au butin. */
	/** Traînées de butin dessinées à la fois, et temps entre deux éclats de ramassage. */
	constexpr int32 TrailsMax = 12;
	constexpr float FlashEveryS = 0.07f;
	constexpr float MaxStepS = 0.1f;

	FVector Feet(const AActor& Who)
	{
		FVector At = Who.GetActorLocation();
		if (const ACharacter* Character = Cast<ACharacter>(&Who))
		{
			At.Z -= static_cast<double>(Character->GetCapsuleComponent()->GetScaledCapsuleHalfHeight());
		}
		return At;
	}

	const TCHAR* RefusalText(EBSOfferRefusal Why)
	{
		switch (Why)
		{
		case EBSOfferRefusal::Maxed: return TEXT("objet au maximum");
		case EBSOfferRefusal::MatchOver: return TEXT("partie finie");
		case EBSOfferRefusal::AlreadyResolved: return TEXT("offre déjà prise");
		default: return TEXT("demande invalide");
		}
	}
}

void UBSProgressionSubsystem::Deinitialize()
{
	if (UWorld* World = GetWorld())
	{
		World->RemoveOnActorSpawnedHandler(SpawnHandle);
	}
	if (UBSOfferScreenWidget* S = Screen.Get())
	{
		S->OnCardsNeeded.Remove(CardsNeededHandle);
		S->OnCardChosen.RemoveDynamic(this, &UBSProgressionSubsystem::HandleCardChosen);
	}
	Pickups.Reset();
	Paints.Reset();
	Run.Reset();
	Heroes.Reset();
	Super::Deinitialize();
}

bool UBSProgressionSubsystem::DoesSupportWorldType(const EWorldType::Type WorldType) const
{
	return WorldType == EWorldType::Game || WorldType == EWorldType::PIE;
}

TStatId UBSProgressionSubsystem::GetStatId() const
{
	RETURN_QUICK_DECLARE_CYCLE_STAT(UBSProgressionSubsystem, STATGROUP_Tickables);
}

void UBSProgressionSubsystem::Tick(float DeltaTime)
{
	if (!IsRunning())
	{
		// Partie finie : le butin s'efface au lieu de rester figé en l'air derrière l'écran de fin
		for (TArray<TObjectPtr<ABSGroundPickup>>* List : {&Pickups, &Ghosts})
		{
			for (int32 i = List->Num() - 1; i >= 0; --i)
			{
				ABSGroundPickup* P = (*List)[i];
				if (IsValid(P) && !P->Vanish(DeltaTime)) { continue; }
				if (IsValid(P)) { P->Destroy(); }
				List->RemoveAtSwap(i);
			}
		}
		TryConsoleStart();
		return;
	}
	PlayedS += static_cast<double>(DeltaTime);
	for (const FHeroEntry& H : Heroes)
	{
		Run->SetAlive(H.Slot, IsAlive(H.Actor.Get()));
	}
	if (!bAutoPick && !Screen.IsValid())
	{
		FindScreen();
	}
	TickPickups(FMath::Min(DeltaTime, BSProgressionSubsystemDetail::MaxStepS));
}

// --- Partie ---------------------------------------------------------------------------------------------------------

bool UBSProgressionSubsystem::LoadData()
{
	if (bDataLoaded)
	{
		return true;
	}
	TArray<FString> Errors;
	FBSFlatJson Items;
	FBSFlatJson Progression;
	FBSFlatJson Currencies;
	FBSFlatJson MutatorsJson;
	FBSFlatJson StatsJson;
	FBSFlatJson Waves;
	bool bOk = BSFlatJsonLoader::LoadDataFile(TEXT("loot_items.json"), Items, Errors);
	bOk &= BSFlatJsonLoader::LoadDataFile(TEXT("progression.json"), Progression, Errors);
	bOk &= BSFlatJsonLoader::LoadDataFile(TEXT("currencies.json"), Currencies, Errors);
	bOk &= BSFlatJsonLoader::LoadDataFile(TEXT("mutators.json"), MutatorsJson, Errors);
	bOk &= BSFlatJsonLoader::LoadDataFile(TEXT("stats.json"), StatsJson, Errors);
	bOk &= BSFlatJsonLoader::LoadDataFile(TEXT("arena_waves.json"), Waves, Errors);
	bOk = bOk && Data.Load(Items, Progression, Currencies, MutatorsJson, StatsJson, Errors);
	const FBSPvpJsonNumbers PvpItems = FBSPvpJsonNumbers::FromFile(FPaths::Combine(UBSGameDataSubsystem::ResolveDataDirectory(), TEXT("pvp_items.json")), Errors);
	Data.LoadDuel(PvpItems, Errors); // illisible : le Débordement garde les cartes du solo
	Data.CoopScalePerPlayer = BSProgressionNum::Exact(Waves.NumberOr(TEXT("coop_scale_per_player"), 0.6f));
	for (const FString& E : Errors)
	{
		UE_LOG(LogBestSlayer, Error, TEXT("Progression : %s"), *E);
	}
	for (const TCHAR* Rarity : {TEXT("commun"), TEXT("rare"), TEXT("super_rare"), TEXT("epique"), TEXT("legendaire"), TEXT("unique")})
	{
		const FString Common = Items.TextOr(TEXT("pickup_fx.commun.sound"), FString());
		TakeSounds.Add(Rarity, Items.TextOr(FString(TEXT("pickup_fx.")) + Rarity + TEXT(".sound"), Common));
	}
	bDataLoaded = bOk;
	return bOk;
}

void UBSProgressionSubsystem::ClearPickups()
{
	for (const TArray<TObjectPtr<ABSGroundPickup>>* List : {&Pickups, &Ghosts})
	{
		for (ABSGroundPickup* P : *List)
		{
			if (IsValid(P)) { P->Destroy(); }
		}
	}
	Pickups.Reset();
	Ghosts.Reset();
}

bool UBSProgressionSubsystem::BeginRun(int64 Seed, const FString& Mode)
{
	if (!LoadData())
	{
		return false;
	}
	EndRun();
	// Les mêmes héros peuvent rejouer : aucun bonus de l'ancienne partie ne reste sur leurs stats
	if (Run.IsValid()) { Run->StripStats(); }
	ClearPickups();
	for (const FHeroEntry& H : Heroes)
	{
		if (AActor* Old = H.Actor.Get()) { Old->OnEndPlay.RemoveDynamic(this, &UBSProgressionSubsystem::HandleHeroEndPlay); }
	}
	Heroes.Reset();
	EnemyLoot.Reset();
	PlayedS = 0.0;
	LastPhase = EBSMatchPhase::Prep;
	Run = MakeUnique<FBSRunProgression>(Data);
	Run->SetLocked(LockedCards, LockedMutators);
	Run->Begin(static_cast<uint64>(Seed), Mode);
	BindRunEvents();
	return true;
}

void UBSProgressionSubsystem::EndRun()
{
	if (!IsRunning())
	{
		return;
	}
	Run->End();
	Queued.Reset();
	ShownOffer = -1;
	if (UBSOfferScreenWidget* S = Screen.Get()) { S->ClearOffers(); }
}

void UBSProgressionSubsystem::BindRunEvents()
{
	Run->Events.LeveledUp = [this](int32 Slot, int32 Level)
	{
		if (Slot == LocalSlot && !bQuiet) { UBSAudioSubsystem::Cue(this, TEXT("hero.level_up"), FVector::ZeroVector, FString(), false, false); }
		OnLeveledUp.Broadcast(Slot, Level);
		QueueOffer(Slot, EBSOfferKind::Level, Level);
	};
	Run->Events.XpChanged = [this](int32 Slot) { OnXpChanged.Broadcast(Slot); };
	Run->Events.WalletChanged = [this](int32 Slot) { OnWalletChanged.Broadcast(Slot); };
	Run->Events.ItemTaken = [this](int32 Slot, const FBSItemDef& Item)
	{
		const FString* Sound = TakeSounds.Find(Item.Rarity);
		if (Slot == LocalSlot && !bQuiet && Sound && !Sound->IsEmpty()) { UBSAudioSubsystem::Cue(this, *Sound, FVector::ZeroVector, FString(), false, false); }
		OnItemTaken.Broadcast(Slot, Item);
	};
	Run->Events.ResourceGained = [this](int32 Slot, const TArray<FBSResourceAmount>& Gains, int32 OverflowXp)
	{
		OnResourceGained.Broadcast(Slot, Gains, OverflowXp);
	};
}

bool UBSProgressionSubsystem::StartSlice(int64 Seed, AActor* Hero, const FString& HeroId, FBSHeroStats* KitStats)
{
	ABSWaveDirector* Found = FindDirector();
	if (!IsValid(Hero) || !Found || !BeginRun(Seed, TEXT("tranche")))
	{
		return false;
	}
	// Le tirage a eu lieu (hasard inchangé), mais ni effets sur les ennemis ni bannière n'existent encore dans la
	// partie courte : un mutateur invisible serait injuste. Match/ garde les siens en passant par BeginRun.
	Run->SetMutators({});
	if (!RegisterHero(1, Hero, HeroId, KitStats))
	{
		EndRun();
		return false;
	}
	LocalSlot = 1;
	bAutoPick = ABSAutoPilot::Requested();
	WatchDirector(Found);
	UE_LOG(LogBestSlayer, Log, TEXT("Progression lancée (graine %lld, héros %s)"), Seed, *HeroId);
	return true;
}

ABSWaveDirector* UBSProgressionSubsystem::FindDirector() const
{
	for (TActorIterator<ABSWaveDirector> It(GetWorld()); It; ++It)
	{
		return *It;
	}
	return nullptr;
}

void UBSProgressionSubsystem::TryConsoleStart()
{
	if (bConsoleTried || BSProgressionSubsystemDetail::CVarProgression.GetValueOnGameThread() == 0)
	{
		return;
	}
	const APlayerController* PC = GetWorld()->GetFirstPlayerController();
	APawn* Pawn = PC ? PC->GetPawn() : nullptr;
	const ABSWaveDirector* Found = FindDirector();
	if (!Pawn || !Found)
	{
		return;
	}
	bConsoleTried = true;
	StartSlice(Found->Seed, Pawn, TEXT("fantassin"));
}

// --- Héros ----------------------------------------------------------------------------------------------------------

UBSProgressionSubsystem::FHeroEntry* UBSProgressionSubsystem::FindHero(int32 Slot)
{
	return Heroes.FindByPredicate([Slot](const FHeroEntry& H) { return H.Slot == Slot; });
}

bool UBSProgressionSubsystem::RegisterHero(int32 Slot, AActor* Hero, const FString& HeroId, FBSHeroStats* KitStats)
{
	if (!IsRunning() || !IsValid(Hero) || (!Run->Player(Slot) && !Run->AddPlayer(Slot, HeroId)))
	{
		return false;
	}
	FHeroEntry* Entry = FindHero(Slot);
	if (!Entry)
	{
		Entry = &Heroes.Emplace_GetRef();
		Entry->Slot = Slot;
	}
	if (AActor* Old = Entry->Actor.Get(); Old && Old != Hero)
	{
		Old->OnEndPlay.RemoveDynamic(this, &UBSProgressionSubsystem::HandleHeroEndPlay);
	}
	Entry->Actor = Hero;
	Entry->OwnStats.Reset();
	if (!KitStats)
	{
		Entry->OwnStats = MakeUnique<FBSHeroStats>();
		Entry->OwnStats->LoadCatalog(Data.Stats);
	}
	Run->AttachStats(Slot, KitStats ? KitStats : Entry->OwnStats.Get());
	Run->SetAlive(Slot, IsAlive(Hero));
	Hero->OnEndPlay.AddUniqueDynamic(this, &UBSProgressionSubsystem::HandleHeroEndPlay);
	OnXpChanged.Broadcast(Slot);
	OnWalletChanged.Broadcast(Slot);
	return true;
}

void UBSProgressionSubsystem::UnregisterHero(int32 Slot)
{
	if (FHeroEntry* Entry = FindHero(Slot))
	{
		if (AActor* Old = Entry->Actor.Get()) { Old->OnEndPlay.RemoveDynamic(this, &UBSProgressionSubsystem::HandleHeroEndPlay); }
	}
	if (Run.IsValid()) { Run->RemovePlayer(Slot); }
	Heroes.RemoveAll([Slot](const FHeroEntry& H) { return H.Slot == Slot; });
	for (int32 i = Pickups.Num() - 1; i >= 0; --i)
	{
		if (IsValid(Pickups[i]) && Pickups[i]->OwnerSlot == Slot)
		{
			Pickups[i]->Destroy();
			Pickups.RemoveAt(i);
		}
	}
	for (int32 i = Ghosts.Num() - 1; i >= 0; --i)
	{
		if (IsValid(Ghosts[i]) && Ghosts[i]->PulledBy == Slot)
		{
			Ghosts[i]->Destroy();
			Ghosts.RemoveAt(i);
		}
	}
	if (Slot == LocalSlot)
	{
		Queued.Reset();
		ShownOffer = -1;
		if (UBSOfferScreenWidget* S = Screen.Get()) { S->ClearOffers(); }
	}
}

const FBSHeroStats* UBSProgressionSubsystem::StatsOf(int32 Slot) const
{
	const FBSPlayerProgress* P = Run.IsValid() ? Run->Player(Slot) : nullptr;
	return P ? P->Stats : nullptr;
}

void UBSProgressionSubsystem::HandleHeroEndPlay(AActor* Actor, EEndPlayReason::Type Reason)
{
	for (FHeroEntry& H : Heroes)
	{
		if (H.Actor.Get(/*bEvenIfPendingKill*/ true) == Actor)
		{
			// Les stats du kit meurent avec l'acteur ; RegisterHero rendra tout au héros suivant
			if (Run.IsValid()) { Run->AttachStats(H.Slot, nullptr); }
			H.Actor.Reset();
		}
	}
}

bool UBSProgressionSubsystem::IsAlive(const AActor* Hero)
{
	if (!IsValid(Hero))
	{
		return false;
	}
	const IBSHeroDamageable* Target = Cast<IBSHeroDamageable>(Hero);
	return !Target || Target->IsTargetable();
}

FVector UBSProgressionSubsystem::ChestOf(const AActor* Hero)
{
	return BSProgressionSubsystemDetail::Feet(*Hero) + FVector(0.0, 0.0, BSProgressionSubsystemDetail::ChestCm);
}

// --- Vagues et ennemis ----------------------------------------------------------------------------------------------

void UBSProgressionSubsystem::WatchDirector(ABSWaveDirector* InDirector)
{
	Director = InDirector;
	InDirector->OnMatchPhaseChanged.AddUniqueDynamic(this, &UBSProgressionSubsystem::HandleMatchPhase);
	LastPhase = InDirector->GetMatchPhase();
	UWorld* World = GetWorld();
	for (TActorIterator<ABSEnemyBase> It(World); It; ++It)
	{
		WatchEnemy(*It);
	}
	if (!SpawnHandle.IsValid())
	{
		SpawnHandle = World->AddOnActorSpawnedHandler(FOnActorSpawned::FDelegate::CreateUObject(this, &UBSProgressionSubsystem::HandleActorSpawned));
	}
}

void UBSProgressionSubsystem::HandleActorSpawned(AActor* Actor)
{
	if (ABSEnemyBase* Enemy = Cast<ABSEnemyBase>(Actor); Enemy && IsRunning())
	{
		WatchEnemy(Enemy);
	}
}

void UBSProgressionSubsystem::WatchEnemy(ABSEnemyBase* Enemy)
{
	Enemy->OnDied.AddUniqueDynamic(this, &UBSProgressionSubsystem::HandleEnemyDied);
	if (EnemyLoot.Contains(Enemy))
	{
		return;
	}
	const UGameInstance* Game = GetWorld()->GetGameInstance();
	const UBSGameDataSubsystem* GameData = Game ? Game->GetSubsystem<UBSGameDataSubsystem>() : nullptr;
	const FBSEnemyData* Type = GameData ? GameData->FindEnemy(Enemy->EnemyId) : nullptr;
	const double Base = Type ? static_cast<double>(Type->GetNumber(TEXT("xp"), 1.f)) : 1.0;
	const double Tier = static_cast<double>(Data.Xp.ValueTier(static_cast<float>(PlayedS / 60.0)));
	const double Team = 1.0 + Data.CoopScalePerPlayer * static_cast<double>(FMath::Max(Run->LootHeroes(), 1) - 1);
	FBSKillLoot Loot;
	Loot.Xp = BSProgressionNum::Round(Base * Tier / Team);
	EnemyLoot.Add(Enemy, Loot);
}

void UBSProgressionSubsystem::SetEnemyLoot(ABSEnemyBase* Enemy, const FBSKillLoot& Loot)
{
	if (IsRunning() && IsValid(Enemy))
	{
		EnemyLoot.Add(Enemy, Loot);
		WatchEnemy(Enemy);
	}
}

void UBSProgressionSubsystem::HandleEnemyDied(ABSEnemyBase* Enemy, bool bKilledByHero)
{
	FBSKillLoot Loot;
	const bool bKnown = Enemy && EnemyLoot.RemoveAndCopyValue(Enemy, Loot);
	// Une chute hors de l'arène n'est pas une victoire : PV restants, rien au sol
	if (!bKnown || !IsRunning() || Enemy->GetHealth() > 0.f)
	{
		return;
	}
	DropForKill(BSProgressionSubsystemDetail::Feet(*Enemy), Loot, Director.IsValid() ? Director->GetCurrentWave() : 0);
}

void UBSProgressionSubsystem::HandleMatchPhase(EBSMatchPhase NewPhase, int32 WaveNumber)
{
	const EBSMatchPhase From = LastPhase;
	LastPhase = NewPhase;
	if (NewPhase == EBSMatchPhase::Victory || NewPhase == EBSMatchPhase::Defeat)
	{
		EndRun();
	}
	else if (From == EBSMatchPhase::Wave && NewPhase != EBSMatchPhase::Wave)
	{
		FinishWave(WaveNumber, true);
	}
}

void UBSProgressionSubsystem::FinishWave(int32 Wave, bool bPayPrime)
{
	if (!IsRunning())
	{
		return;
	}
	if (bPayPrime && Data.Drops.IsShortWaveRewarded(Wave))
	{
		for (const FHeroEntry& H : Heroes) { Run->Grant(H.Slot, Run->RollDrops(H.Slot, TEXT("short_wave"), Wave)); }
	}
	for (ABSGroundPickup* P : Pickups)
	{
		if (IsValid(P)) { P->Magnet.bPulled = true; }
	}
}

// --- Partie suspendue ------------------------------------------------------------------------------------------------

void UBSProgressionSubsystem::CollectAll()
{
	if (!IsRunning())
	{
		return;
	}
	bQuiet = true;
	const TArray<TObjectPtr<ABSGroundPickup>> Lying = MoveTemp(Pickups);
	Pickups.Reset();
	for (ABSGroundPickup* P : Lying)
	{
		if (!IsValid(P)) { continue; }
		if (P->PulledBy == 0) { P->PulledBy = P->OwnerSlot > 0 ? P->OwnerSlot : LocalSlot; }
		Collect(P);
		P->Destroy();
	}
	bQuiet = false;
}

void UBSProgressionSubsystem::FillSave(FBSRunSave& Out) const
{
	if (!Run.IsValid())
	{
		return;
	}
	Run->FillSave(LocalSlot, Out);
	for (const FQueuedOffer& Q : Queued)
	{
		FBSRunOfferSave Kept;
		Kept.Level = Q.Kind == EBSOfferKind::Boss ? 0 : FMath::Max(Q.Level, 1);
		Kept.MinRarity = Q.MinRarity;
		Out.Offers.Add(Kept);
	}
}

bool UBSProgressionSubsystem::Resume(const FBSRunSave& Save)
{
	if (!IsRunning())
	{
		return false;
	}
	bQuiet = true;
	const bool bOk = Run->Resume(LocalSlot, Save);
	bQuiet = false;
	PlayedS = static_cast<double>(Save.Ticks) / 60.0;
	return bOk;
}

void UBSProgressionSubsystem::ReopenOffers(const TArray<FBSRunOfferSave>& Kept)
{
	for (const FBSRunOfferSave& O : Kept)
	{
		if (IsRunning()) { QueueOffer(LocalSlot, O.Level > 0 ? EBSOfferKind::Level : EBSOfferKind::Boss, O.Level, O.MinRarity); }
	}
}

// --- Butin au sol ---------------------------------------------------------------------------------------------------

void UBSProgressionSubsystem::DropForKill(const FVector& Feet, const FBSKillLoot& Loot, int32 Wave)
{
	if (!IsRunning())
	{
		return;
	}
	SpawnGem(Feet, Loot.Xp, false);
	if (bXpOnly) { return; }
	for (const FHeroEntry& H : Heroes)
	{
		SpawnLoot(Feet, H.Slot, Run->RollDrops(H.Slot, Loot.bElite ? TEXT("elite") : TEXT("normal"), Wave, Loot.Affix), false);
	}
}

void UBSProgressionSubsystem::DropLoot(const FVector& Feet, int32 Slot, const TArray<FBSResourceAmount>& Gains)
{
	if (IsRunning()) { SpawnLoot(Feet, Slot, Gains, false); }
}

void UBSProgressionSubsystem::DropXp(const FVector& Feet, int32 Xp)
{
	if (IsRunning()) { SpawnGem(Feet, Xp, true); }
}

void UBSProgressionSubsystem::DropForTwin(const FVector& Feet, int32 Xp, int32 Wave)
{
	if (!IsRunning()) { return; }
	TGuardValue<bool> Boss(bBossDrop, true);
	SpawnGem(Feet, Xp, true);
	if (bXpOnly || !Data.Drops.Has(TEXT("twin"))) { return; }
	for (const FHeroEntry& H : Heroes)
	{
		SpawnLoot(Feet, H.Slot, Run->RollDrops(H.Slot, TEXT("twin"), Wave), true);
	}
}

void UBSProgressionSubsystem::DropForBoss(const FVector& Feet, int32 Xp, int32 Wave)
{
	if (!IsRunning())
	{
		return;
	}
	TGuardValue<bool> Boss(bBossDrop, true);
	SpawnGem(Feet, Xp, true);
	if (bXpOnly) { return; }
	for (const FHeroEntry& H : Heroes)
	{
		SpawnLoot(Feet, H.Slot, Run->RollDrops(H.Slot, TEXT("boss"), Wave), true);
	}
}

ABSGroundPickup* UBSProgressionSubsystem::SpawnPickup(const FVector& At)
{
	FActorSpawnParameters Params;
	Params.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
	Params.ObjectFlags |= RF_Transient;
	ABSGroundPickup* P = GetWorld()->SpawnActor<ABSGroundPickup>(ABSGroundPickup::StaticClass(), FTransform(At), Params);
	if (P)
	{
		P->bBossDrop = bBossDrop;
		Pickups.Add(P);
	}
	return P;
}

void UBSProgressionSubsystem::SpawnGem(const FVector& Feet, int32 Xp, bool bPull)
{
	ABSGroundPickup* P = Xp > 0 ? SpawnPickup(Feet + FVector(0.0, 0.0, static_cast<double>(BSPickupLook::GemBirthCm))) : nullptr;
	if (!P)
	{
		return;
	}
	P->Value = Xp;
	P->Magnet.AccelCm = Data.Xp.GemMagnetAccel * 100.f;
	P->Magnet.MaxSpeedCm = Data.Xp.GemMagnetMaxSpeed * 100.f;
	P->Magnet.bPulled = bPull;
	const FBSPickupModel Model = FBSPickupModel::ForXp(Xp, Data.Wallet.Pickup);
	P->Build(Model, Data.Wallet.Pickup, Paint(Model, false), Paint(Model, true));
}

void UBSProgressionSubsystem::SpawnLoot(const FVector& Feet, int32 Slot, const TArray<FBSResourceAmount>& Gains, bool bPull)
{
	const FBSPickupTuning& Tuning = Data.Wallet.Pickup;
	int32 Placed = 0;
	for (const FBSResourceDef& Def : Data.Wallet.Resources)
	{
		const int32 Amount = BSResources::Get(Gains, Def.Id);
		if (Amount <= 0)
		{
			continue;
		}
		if (!bPull)
		{
			// Seuls les lots de ressources comptent dans la limite au sol, pas les gemmes
			TArray<FBSGroundLot> Lots;
			TArray<ABSGroundPickup*> Owners;
			for (ABSGroundPickup* Other : Pickups)
			{
				if (!IsValid(Other) || Other->Resource.IsEmpty()) { continue; }
				FBSGroundLot Lot;
				Lot.At = Other->GetActorLocation();
				Lot.bCompatible = Other->Resource == Def.Id && Other->OwnerSlot == Slot && !Other->Magnet.bPulled;
				Lots.Add(Lot);
				Owners.Add(Other);
			}
			const int32 Into = BSPickupMath::MergeTarget(Feet, Lots, Tuning.MergeRadius * 100.f, Tuning.MaxOnGround);
			if (Into >= 0)
			{
				ABSGroundPickup* Lot = Owners[Into];
				Lot->Grow(Amount, FBSPickupModel::ForLoot(Def, Lot->Value + Amount, Tuning));
				continue;
			}
		}
		FVector At = Placed > 0 || Gains.Num() > 1 ? BSPickupMath::Scatter(Feet, Placed, Tuning.Scatter * 100.f) : Feet;
		At.Z += static_cast<double>(Tuning.Height * 100.f);
		++Placed;
		ABSGroundPickup* P = SpawnPickup(At);
		if (!P)
		{
			// Rien ne doit se perdre faute d'objet à l'écran
			Run->Grant(Slot, {{Def.Id, Amount}});
			continue;
		}
		P->OwnerSlot = Slot;
		P->SetActorHiddenInGame(Slot != LocalSlot); // le lot d'un autre héros ne se ramasse pas : le montrer tromperait
		P->Resource = Def.Id;
		P->Value = Amount;
		P->Magnet.AccelCm = Tuning.MagnetAccel * 100.f;
		P->Magnet.MaxSpeedCm = Tuning.MaxSpeed * 100.f;
		P->Magnet.CollectCm = Tuning.CollectDistance * 100.f;
		P->Magnet.bPulled = bPull;
		const FBSPickupModel Model = FBSPickupModel::ForLoot(Def, Amount, Tuning);
		P->Build(Model, Tuning, Paint(Model, false), Paint(Model, true));
	}
}

UMaterialInterface* UBSProgressionSubsystem::Paint(const FBSPickupModel& Model, bool bLit)
{
	const FString Key = Model.PaintKey(bLit);
	if (const TObjectPtr<UMaterialInterface>* Known = Paints.Find(Key))
	{
		return *Known;
	}
	UMaterialInterface* Made = ABSGroundPickup::MakePaint(this, Model, Data.Wallet.Pickup.Lit, bLit);
	Paints.Add(Key, Made);
	return Made;
}

void UBSProgressionSubsystem::TickPickups(float Dt)
{
	// Héros lus une fois pour tous les objets
	TArray<FBSPickupHero> Seen;
	TArray<int32> Slots;
	TArray<FVector> Chests;
	TArray<float> Radii;
	for (const FHeroEntry& H : Heroes)
	{
		const AActor* Hero = H.Actor.Get();
		if (!Hero) { continue; }
		FBSPickupHero View;
		View.At = Hero->GetActorLocation();
		View.bAlive = IsAlive(Hero);
		Seen.Add(View);
		Slots.Add(H.Slot);
		Chests.Add(ChestOf(Hero));
		Radii.Add(Run->PickupRadiusM(H.Slot) * 100.f);
	}
	TArray<ABSGroundPickup*> Taken;
	int32 Trails = BSProgressionSubsystemDetail::TrailsMax;
	for (int32 i = Pickups.Num() - 1; i >= 0; --i)
	{
		ABSGroundPickup* P = Pickups[i];
		if (!IsValid(P))
		{
			Pickups.RemoveAtSwap(i);
			continue;
		}
		int32 Who = P->OwnerSlot > 0 ? Slots.Find(P->OwnerSlot) : INDEX_NONE;
		if (P->OwnerSlot == 0)
		{
			// Une gemme attirée garde son héros, sauf s'il tombe
			Who = P->Magnet.bPulled && P->PulledBy > 0 ? Slots.Find(P->PulledBy) : INDEX_NONE;
			if (!Seen.IsValidIndex(Who) || !Seen[Who].bAlive) { Who = BSPickupMath::NearestHero(P->GetActorLocation(), Seen); }
		}
		// Sans héros debout, l'objet attend : rien ne se perd pendant une réapparition
		if (Seen.IsValidIndex(Who) && Seen[Who].bAlive)
		{
			FVector At = P->GetActorLocation();
			const bool bTaken = P->Magnet.Step(At, Chests[Who], Radii[Who], Dt);
			if (P->Magnet.bPulled)
			{
				P->PulledBy = Slots[Who];
				P->SetActorLocation(At);
				P->Aim(Chests[Who]);
			}
			if (bTaken)
			{
				Taken.Add(P);
				Pickups.RemoveAtSwap(i);
			}
		}
		// Crédité ou non : l'image ne suit jamais le saut de l'objet
		P->Animate(Dt, Trails > 0);
		if (P->IsFlying()) { --Trails; }
	}
	TickGhosts(Dt, Trails);
	// Après la boucle : un gain peut faire monter de niveau, ouvrir l'écran ou finir la partie
	for (ABSGroundPickup* P : Taken)
	{
		P->bTaken = true;
		Ghosts.Add(P);
		Collect(P);
	}
}

void UBSProgressionSubsystem::TickGhosts(float Dt, int32& Trails)
{
	FlashIn -= Dt;
	for (int32 i = Ghosts.Num() - 1; i >= 0; --i)
	{
		ABSGroundPickup* P = Ghosts[i];
		const FHeroEntry* H = IsValid(P) ? FindHero(P->PulledBy) : nullptr;
		const AActor* Hero = H ? H->Actor.Get() : nullptr;
		if (!IsValid(P) || !Hero)
		{
			if (IsValid(P)) { P->Destroy(); }
			Ghosts.RemoveAtSwap(i);
			continue;
		}
		P->Aim(ChestOf(Hero));
		P->Animate(Dt, Trails > 0);
		if (P->IsFlying()) { --Trails; }
		if (!P->HasLanded()) { continue; }
		if (P->PulledBy == LocalSlot) { PlayCollectSound(*P); }
		if (FlashIn <= 0.f && !P->IsHidden())
		{
			P->Flash();
			FlashIn = BSProgressionSubsystemDetail::FlashEveryS;
		}
		P->Finish();
		Ghosts.RemoveAtSwap(i);
	}
	SendQueued(); // cartes retenues le temps de voir arriver la gemme
}

bool UBSProgressionSubsystem::AwaitsGem() const
{
	return Ghosts.ContainsByPredicate([this](const ABSGroundPickup* P)
	{
		return IsValid(P) && P->Resource.IsEmpty() && P->PulledBy == LocalSlot && !P->bBossDrop;
	});
}

void UBSProgressionSubsystem::Collect(ABSGroundPickup* Pickup)
{
	if (!Pickup->Resource.IsEmpty())
	{
		Run->Grant(Pickup->OwnerSlot, {{Pickup->Resource, Pickup->Value}});
		return;
	}
	TArray<FBSXpReceiver> Near;
	TArray<int32> Slots;
	for (const FHeroEntry& H : Heroes)
	{
		FBSXpReceiver R;
		R.bAlive = IsAlive(H.Actor.Get());
		if (const AActor* Hero = H.Actor.Get()) { R.At = Hero->GetActorLocation(); }
		Near.Add(R);
		Slots.Add(H.Slot);
	}
	const TArray<int32> Shares = Data.Xp.Shares(Slots.Find(Pickup->PulledBy), Near, Pickup->Value);
	for (int32 i = 0; i < Shares.Num(); ++i) { Run->AddXp(Slots[i], Shares[i]); }
}

void UBSProgressionSubsystem::PlayCollectSound(const ABSGroundPickup& Pickup) const
{
	FString Sound = TEXT("pickup.gem");
	if (!Pickup.Resource.IsEmpty())
	{
		const FBSResourceDef* Def = Data.Wallet.Find(Pickup.Resource);
		const FBSPickupTuning& Tuning = Data.Wallet.Pickup;
		Sound = Pickup.Resource == TEXT("gold") ? Tuning.SoundGold : (Def && Def->bRare ? Tuning.SoundRare : Tuning.SoundMaterial);
	}
	if (!Sound.IsEmpty()) { UBSAudioSubsystem::Cue(this, Sound, FVector::ZeroVector, FString(), false, false); }
}

// --- Cartes ---------------------------------------------------------------------------------------------------------

void UBSProgressionSubsystem::OpenReward(int32 Slot, const FString& MinRarity)
{
	if (IsRunning()) { QueueOffer(Slot, EBSOfferKind::Boss, 0, MinRarity); }
}

void UBSProgressionSubsystem::QueueOffer(int32 Slot, EBSOfferKind Kind, int32 Level, const FString& MinRarity)
{
	const bool bBoss = Kind == EBSOfferKind::Boss;
	// Coop : tirée tout de suite, les cartes ne dépendent pas du moment où le joueur les regarde. Solo : à l'ouverture
	const bool bNow = bAutoPick || Slot != LocalSlot || Run->PlayerCount() > 1;
	FQueuedOffer Offer;
	Offer.Kind = Kind;
	Offer.Level = Level;
	Offer.MinRarity = MinRarity;
	Offer.OfferId = bNow ? Run->OpenOffer(Slot, bBoss, Level, MinRarity) : -1;
	if (bAutoPick)
	{
		if (Offer.OfferId > 0) { Run->Choose(Slot, Offer.OfferId, 0); }
		return;
	}
	if (Slot == LocalSlot && (!bNow || Offer.OfferId > 0))
	{
		Offer.bHeld = bQuiet || Reserve.Holds(bHoldLevelOffers, bBoss);
		Queued.Add(Offer);
		if (!bQuiet) { SendQueued(); }
	}
}

bool UBSProgressionSubsystem::OpenPending()
{
	const bool bAny = PendingCount() > 0;
	if (bAny && Reserve.OpensAfterFall()) { ReleaseHeld(); }
	return bAny;
}

bool UBSProgressionSubsystem::OpenReserve()
{
	if (!IsRunning() || PendingCount() <= 0 || !Reserve.OpensOnDemand(bHoldLevelOffers))
	{
		return false;
	}
	ReleaseHeld();
	return true;
}

void UBSProgressionSubsystem::SetOfferReserve(bool bOn)
{
	if (Reserve.bPlayer == bOn)
	{
		return;
	}
	Reserve.bPlayer = bOn;
	if (!bOn) { OpenReserve(); } // réglage coupé : ce qui attendait ne doit pas rester introuvable
}

void UBSProgressionSubsystem::ReleaseHeld()
{
	// Une récompense de boss mise de côté s'ouvre avant les niveaux (`levelup_model.gd`) ; ce qui est à l'écran reste devant
	TArray<FQueuedOffer> Ordered;
	const auto Take = [this, &Ordered](bool bHeld, bool bBoss)
	{
		for (const FQueuedOffer& O : Queued)
		{
			if (O.bHeld == bHeld && (!bHeld || (O.Kind == EBSOfferKind::Boss) == bBoss)) { Ordered.Add(O); }
		}
	};
	Take(false, false);
	Take(true, true);
	Take(true, false);
	Queued = MoveTemp(Ordered);
	for (FQueuedOffer& O : Queued) { O.bHeld = false; }
	SendQueued();
}

int32 UBSProgressionSubsystem::PendingCount() const
{
	int32 Count = 0;
	for (const FQueuedOffer& O : Queued) { Count += O.bHeld ? 1 : 0; }
	return Count;
}

int32 UBSProgressionSubsystem::PendingBossCount() const
{
	int32 Count = 0;
	for (const FQueuedOffer& O : Queued) { Count += O.bHeld && O.Kind == EBSOfferKind::Boss ? 1 : 0; }
	return Count;
}

int32 UBSProgressionSubsystem::RerollsLeft() const { return IsRunning() ? Run->RerollsLeft(LocalSlot, true) : -1; }

void UBSProgressionSubsystem::FindScreen()
{
	const APlayerController* PC = GetWorld()->GetFirstPlayerController();
	const ABSCombatHud* Hud = PC ? Cast<ABSCombatHud>(PC->GetHUD()) : nullptr;
	if (Hud && Hud->GetOfferScreen()) { BindOfferScreen(Hud->GetOfferScreen()); }
}

void UBSProgressionSubsystem::BindOfferScreen(UBSOfferScreenWidget* InScreen)
{
	if (UBSOfferScreenWidget* Old = Screen.Get())
	{
		Old->OnCardsNeeded.Remove(CardsNeededHandle);
		Old->OnCardChosen.RemoveDynamic(this, &UBSProgressionSubsystem::HandleCardChosen);
	}
	Screen = InScreen;
	if (!InScreen)
	{
		return;
	}
	CardsNeededHandle = InScreen->OnCardsNeeded.AddUObject(this, &UBSProgressionSubsystem::HandleCardsNeeded);
	InScreen->OnCardChosen.AddUniqueDynamic(this, &UBSProgressionSubsystem::HandleCardChosen);
	for (FQueuedOffer& O : Queued) { O.bSent = false; }
	SendQueued();
}

void UBSProgressionSubsystem::SendQueued()
{
	UBSOfferScreenWidget* S = Screen.Get();
	// L'écran répond pendant l'appel (HandleCardsNeeded retire l'offre de la liste) : on repart du début à chaque fois
	while (S)
	{
		// L'écran des cartes fige la partie en solo : la gemme finit d'abord son vol. Récompense de boss : aucun retard
		const bool bWait = AwaitsGem();
		FQueuedOffer* Next = Queued.FindByPredicate([bWait](const FQueuedOffer& O) { return !O.bSent && !O.bHeld && !(bWait && O.Kind == EBSOfferKind::Level); });
		if (!Next)
		{
			return;
		}
		Next->bSent = true;
		const EBSOfferKind Kind = Next->Kind;
		const int32 Level = Next->Level;
		if (Kind == EBSOfferKind::Boss) { S->EnqueueBossOffer(); }
		else { S->EnqueueLevelOffer(Level); }
	}
}

void UBSProgressionSubsystem::HandleCardsNeeded(EBSOfferKind Kind, int32 Level)
{
	// Une offre d'aperçu du HUD n'est pas dans la liste : elle ne nous concerne pas
	const int32 At = Queued.IndexOfByPredicate([Kind, Level](const FQueuedOffer& O) { return O.bSent && O.Kind == Kind && O.Level == Level; });
	if (At == INDEX_NONE || !IsRunning())
	{
		return;
	}
	const FQueuedOffer Offer = Queued[At];
	Queued.RemoveAt(At);
	if (Offer.OfferId > 0)
	{
		Run->RefreshOffer(LocalSlot, Offer.OfferId);
		ShownOffer = Offer.OfferId;
	}
	else
	{
		ShownOffer = Run->OpenOffer(LocalSlot, Kind == EBSOfferKind::Boss, Level, Offer.MinRarity);
	}
	UBSOfferScreenWidget* S = Screen.Get();
	if (!S)
	{
		return;
	}
	if (ShownOffer > 0) { S->SetCards(Run->Cards(ShownOffer)); }
	else { S->SkipOffer(); } // plus aucun objet possible : les offres suivantes ne doivent pas se perdre
}

void UBSProgressionSubsystem::HandleCardChosen(const FString& CardId, int32 Index)
{
	if (!IsRunning() || ShownOffer < 0)
	{
		return;
	}
	const int32 Offer = ShownOffer;
	ShownOffer = -1;
	const FBSOfferAnswer Answer = Run->Choose(LocalSlot, Offer, Index);
	if (!Answer.IsOk())
	{
		UE_LOG(LogBestSlayer, Warning, TEXT("Progression : carte %s refusée (%s)"), *CardId, BSProgressionSubsystemDetail::RefusalText(Answer.Refusal));
	}
}

bool UBSProgressionSubsystem::RerollShownOffer()
{
	UBSOfferScreenWidget* S = Screen.Get();
	if (!S || !IsRunning() || ShownOffer < 0 || Run->Reroll(LocalSlot, ShownOffer) != EBSOfferRefusal::None)
	{
		return false;
	}
	S->SetCards(Run->Cards(ShownOffer));
	return true;
}

const FBSItemDef* UBSProgressionSubsystem::ShownCard(int32 Index) const
{
	const FBSLootOffer* Offer = IsRunning() && ShownOffer > 0 ? Run->Offers().Find(ShownOffer) : nullptr;
	return Offer && Offer->Cards.IsValidIndex(Index) ? &Offer->Cards[Index] : nullptr;
}

int32 UBSProgressionSubsystem::ShownRerolls() const
{
	const FBSLootOffer* Offer = IsRunning() && ShownOffer > 0 ? Run->Offers().Find(ShownOffer) : nullptr;
	return Offer ? Run->RerollsLeft(LocalSlot, !Offer->bBoss) : -1;
}

AActor* UBSProgressionSubsystem::HeroOf(int32 Slot) const
{
	const FHeroEntry* H = Heroes.FindByPredicate([Slot](const FHeroEntry& E) { return E.Slot == Slot; });
	return H ? H->Actor.Get() : nullptr;
}

TArray<FBSStatDelta> UBSProgressionSubsystem::PreviewShownCard(int32 Index) const
{
	const FBSLootOffer* Offer = IsRunning() && ShownOffer > 0 ? Run->Offers().Find(ShownOffer) : nullptr;
	return Offer && Offer->Cards.IsValidIndex(Index) ? Run->PreviewCard(LocalSlot, Offer->Cards[Index]) : TArray<FBSStatDelta>();
}
