#include "Net/BSNetGuestWorld.h"

#include "Match/BSArenaShiftStage.h"

#include "Data/BSGamePaths.h"
#include "Net/BSNetPvpDesk.h"
#include "Net/BSNetPvpGuestDirector.h"
#include "PvP/BSPvpHeroes.h"

#include "Audio/BSAudioSubsystem.h"
#include "BestSlayer.h"
#include "Bosses/BSBossBase.h"
#include "Bosses/BSCrapaudEgg.h"
#include "Bosses/BSRecycleurProps.h"
#include "Combat/BSHeroCombatComponent.h"
#include "Combat/BSHittable.h"
#include "Components/CapsuleComponent.h"
#include "Core/BSProfileSubsystem.h"
#include "CoreGlobals.h"
#include "Data/BSGameDataSubsystem.h"
#include "Enemies/BSBestiary.h"
#include "Enemies/BSEnemyBase.h"
#include "Enemies/Elites/BSEliteComponent.h"
#include "Enemies/Elites/BSEliteEcho.h"
#include "Enemies/Elites/BSEliteZone.h"
#include "Engine/GameInstance.h"
#include "Engine/StaticMesh.h"
#include "Engine/World.h"
#include "EngineUtils.h"
#include "GameFramework/Character.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "Hero/Common/BSFlatJsonLoader.h"
#include "Hub/BSForgeSubsystem.h"
#include "Materials/MaterialInterface.h"
#include "Match/BSMatchAura.h"
#include "Match/BSMatchDirector.h"
#include "Match/BSMatchEvents.h"
#include "Match/BSMatchFx.h"
#include "Match/BSMatchHeroes.h"
#include "Match/BSMatchHeroRig.h"
#include "Match/BSMatchMarker.h"
#include "Match/BSMatchNight.h"
#include "Match/BSMatchRules.h"
#include "Items/BSHeroItemsComponent.h"
#include "Misc/CommandLine.h"
#include "Misc/Parse.h"
#include "Misc/Paths.h"
#include "Net/BSNetBossDangers.h"
#include "Net/BSNetBossStrikes.h"
#include "Net/BSNetGuestHud.h"
#include "Net/BSNetGuestScreens.h"
#include "Net/BSNetMateFx.h"
#include "Net/BSNetMotion.h"
#include "Net/BSNetReplicaActors.h"
#include "Net/BSNetSounds.h"
#include "Net/BSNetSpace.h"
#include "Net/BSNetTomb.h"
#include "Presentation/BSBossStage.h"
#include "Presentation/BSCombatFx.h"
#include "Progression/BSGroundPickup.h"
#include "Progression/BSProgressionSubsystem.h"
#include "Progression/BSStatTools.h"
#include "PvP/BSPvpJsonNumbers.h"
#include "Vfx/BSAaaWorld.h"
#include "Vfx/BSVfxTypes.h"
#include "UI/BSOfferScreenWidget.h"
#include "UI/Menus/BSMenuSubsystem.h"
#include "Vfx/BSVfxWorld.h"
#include "Waves/BSMatchFeed.h"
#include "Core/BSLangue.h"

namespace BSNetGuestWorldImpl
{
	constexpr float StepS = 1.f / 60.f;
	constexpr int32 MaxToasts = 3;
	/** Dernier coup reçu : au-delà, l'arc de l'écran est éteint. */
	constexpr float ForgetHurtS = 60.f;
	/** Transformation gagnée : mêmes secousse et durée de bannière que dans la partie de l'hôte. */
	constexpr float FormShake = 0.5f;
	constexpr float FormToastS = 3.f;
	constexpr float MeetToastS = 4.5f;
	/** Écart d'horloge toléré avec l'hôte : la seconde entamée et le trajet. */
	constexpr float ClockSlackS = 1.75f;

	template <typename TActor>
	TActor* Begin(UWorld& InWorld, UClass* Class, const FVector& At, float YawDeg)
	{
		TActor* Made = InWorld.SpawnActorDeferred<TActor>(Class, FTransform(FRotator(0.f, YawDeg, 0.f), At), nullptr, nullptr,
			ESpawnActorCollisionHandlingMethod::AlwaysSpawn);
		return Made;
	}

	void Finish(AActor& Actor, const FVector& At, float YawDeg)
	{
		Actor.FinishSpawning(FTransform(FRotator(0.f, YawDeg, 0.f), At));
	}

	TArray<FBSItemStat> StatsOf(const FBSNetCard& Card)
	{
		TArray<FBSItemStat> Out;
		for (const FBSNetCard::FStat& Line : Card.Stats)
		{
			FBSItemStat Stat;
			Stat.Key = Line.Key;
			Stat.Value = Line.Value;
			Out.Add(Stat);
		}
		return Out;
	}

	double HalfHeight(const ACharacter& Body) { return Body.GetCapsuleComponent()->GetScaledCapsuleHalfHeight(); }

	UStaticMesh* RecyclerMesh(const UWorld& InWorld, const TCHAR* Key)
	{
		const UGameInstance* Game = InWorld.GetGameInstance();
		const UBSGameDataSubsystem* Data = Game ? Game->GetSubsystem<UBSGameDataSubsystem>() : nullptr;
		const FBSBossData* Boss = Data ? Data->FindBoss(TEXT("grand_recycleur")) : nullptr;
		const FString* Path = Boss ? Boss->Props.Find(FName(Key)) : nullptr;
		return Path && !Path->IsEmpty() ? LoadObject<UStaticMesh>(nullptr, **Path) : nullptr;
	}

	FString EggProp(const UWorld& InWorld)
	{
		const UGameInstance* Game = InWorld.GetGameInstance();
		const UBSGameDataSubsystem* Data = Game ? Game->GetSubsystem<UBSGameDataSubsystem>() : nullptr;
		const FBSBossData* Boss = Data ? Data->FindBoss(TEXT("mere_crachat")) : nullptr;
		const FString* Path = Boss ? Boss->Props.Find(TEXT("egg")) : nullptr;
		return Path ? *Path : FString();
	}

	/** Un butin commun parti d'aussi loin (cm) n'est pas allé au héros de ce poste. */
	/** Temps entre deux éclats de ramassage. */
	constexpr float PickupFlashEveryS = 0.07f;
	constexpr double PickupHeardCm = 800.0;

	/** Un repère de vague porte son genre dans sa taille ; un genre inconnu (autre version) ne montre rien. */
	bool MarkOf(double Coded, EBSMatchMark& Out)
	{
		const int32 Kind = FMath::RoundToInt(static_cast<float>(Coded)) - 1;
		if (Kind < 0 || Kind > static_cast<int32>(EBSMatchMark::Finale))
		{
			return false;
		}
		Out = static_cast<EBSMatchMark>(Kind);
		return true;
	}
}

// --- Tableau d'affichage ----------------------------------------------------------------------------------------------

FBSNetMate& FBSNetGuestBoard::Mate(int32 Slot)
{
	for (FBSNetMate& M : Mates)
	{
		if (M.Slot == Slot) { return M; }
	}
	FBSNetMate Fresh;
	Fresh.Slot = Slot;
	Mates.Add(Fresh);
	return Mates.Last();
}

const FBSNetMate* FBSNetGuestBoard::FindMate(int32 Slot) const
{
	for (const FBSNetMate& M : Mates)
	{
		if (M.Slot == Slot) { return &M; }
	}
	return nullptr;
}

// --- Prise de l'arène ---------------------------------------------------------------------------------------------------

FBSNetGuestWorld::FBSNetGuestWorld(IBSNetGuestHooks& InHooks, const FBSNetConfig& InConfig)
	: Hooks(InHooks), Config(InConfig)
{
}

FBSNetGuestWorld::~FBSNetGuestWorld()
{
	Detach();
}

bool FBSNetGuestWorld::Attach(UWorld& InWorld, ACharacter& Body, const FBSNetSetup& InSetup)
{
	if (bAttached)
	{
		return true;
	}
	if (!Local.Take(Body))
	{
		return false;
	}
	if (!Local.IsReady())
	{
		Local.Release();
		return false;
	}
	World = &InWorld;
	Local.GetRig()->FollowToldDeaths();
	Setup = InSetup;
	Board = FBSNetGuestBoard();
	HeroId.Reset();
	for (const FBSNetPlayer& Player : Setup.Players)
	{
		FBSNetMate& M = Board.Mate(Player.Slot);
		M.HeroId = Player.HeroId;
		if (Player.Slot == Setup.MySlot)
		{
			HeroId = Player.HeroId;
		}
		else if (!SeatMate(InWorld, Player, Body))
		{
			UE_LOG(LogBestSlayer, Error, TEXT("Réseau : héros « %s » du joueur %d non créé"), *Player.HeroId, Player.Slot);
		}
	}
	BSNetMateFx::KeepEars(Body);
	TArray<FString> FeelErrors;
	FBSFlatJson Feel;
	if (BSFlatJsonLoader::LoadDataFile(TEXT("feedback.json"), Feel, FeelErrors)) { Finale.Read(Feel); }
	ResetMine();
	Zones.Reset();
	Foreseen.Reset();
	// Le critique est tiré par l'hôte : un coup deviné n'en montre jamais un faux
	Local.GetRig()->AddModifier(TEXT("crit_chance"), EBSStatLayer::Mult, 0.f, TEXT("net_guess"));
	AskedOffer = 0;
	PinnedOffer = 0;
	AskedForge.Reset();
	UBSForgeSubsystem* Smith = Setup.Options.IsPvp() ? nullptr : InWorld.GetSubsystem<UBSForgeSubsystem>(); // au Débordement, la forge est dans la bande du HUD
	if (Smith) { Smith->SetRemote(this); }
	// Contour et effets de son héros à sa couleur de joueur, pas à celle de l'hôte
	if (UBSProgressionSubsystem* Mates = InWorld.GetSubsystem<UBSProgressionSubsystem>()) { Mates->LocalSlot = FMath::Max(Setup.MySlot, 1); }
	LoadMarkModels();
	if (Setup.Options.IsPvp() && !SeatDuel(InWorld, Body)) { UE_LOG(LogBestSlayer, Error, TEXT("Réseau : Débordement ouvert sans son directeur")); }
	Local.Input = FBSNetInputFrame();
	Local.Input.Yaw = BSNetSpace::YawToRad(Body.GetActorRotation().Yaw);
	Predictor = MakeUnique<FBSNetHeroPredictor>(Local, Config);
	Predictor->Core().Ghost = &Local;
	Replica = MakeUnique<FBSNetReplica>(Config, *this, Setup.Options.IsPvp());
	bAttached = true;
	return true;
}

bool FBSNetGuestWorld::SeatMate(UWorld& InWorld, const FBSNetPlayer& Player, const ACharacter& Beside)
{
	const bool bDuel = Setup.Options.IsPvp();
	UClass* Class = bDuel ? BSPvpHeroes::ClassFor(Player.HeroId) : BSMatchHeroes::ClassFor(Player.HeroId);
	if (!Class)
	{
		return false;
	}
	// Place d'attente jusqu'au premier instantané : en file derrière le joueur
	const FRotator Facing(0.f, Beside.GetActorRotation().Yaw, 0.f);
	const FTransform At(Facing, Beside.GetActorLocation() + Facing.RotateVector(FVector(-160.0 * Player.Slot, 0.0, 2.0)));
	ACharacter* Body = InWorld.SpawnActorDeferred<ACharacter>(Class, At, nullptr, nullptr, ESpawnActorCollisionHandlingMethod::AdjustIfPossibleButAlwaysSpawn);
	if (!Body)
	{
		return false;
	}
	Body->AutoPossessAI = EAutoPossessAI::Disabled;
	Body->FinishSpawning(At);
	FActorSpawnParameters Params;
	Params.ObjectFlags |= RF_Transient;
	ABSNetPuppetController* Holder = InWorld.SpawnActor<ABSNetPuppetController>(ABSNetPuppetController::StaticClass(), At, Params);
	if (Holder)
	{
		Holder->Possess(Body);
	}
	TUniquePtr<FPuppet> Mate = MakeUnique<FPuppet>();
	Mate->Slot = Player.Slot;
	Mate->Body = Body;
	Mate->Holder = Holder;
	if (!Mate->Driver.Take(*Body))
	{
		Body->Destroy();
		if (Holder) { Holder->Destroy(); }
		return false;
	}
	// Sa place vient de l'hôte : il ne pousse pas le héros du joueur, qui est prédit sans lui
	Body->GetCapsuleComponent()->SetCollisionResponseToChannel(ECC_Pawn, ECR_Ignore);
	if (UBSMatchHeroRig* Rig = Mate->Driver.GetRig())
	{
		// Un adversaire garde ses effets entiers : le directeur du Débordement les pose
		if (!bDuel || BSPvpTeams::ForSlot(Player.Slot) == BSPvpTeams::ForSlot(Setup.MySlot)) { BSNetMateFx::Follow(*Body, *Rig, Config); }
		Rig->FollowToldDeaths(); // ici seulement : l'hôte, lui, décide si la cape de ses invités les sauve
	}
	Puppets.Add(MoveTemp(Mate));
	return true;
}

void FBSNetGuestWorld::DropMate(FPuppet& Mate)
{
	Mate.Driver.Release();
	if (APlayerController* Holder = Mate.Holder.Get()) { Holder->Destroy(); }
	if (ACharacter* Body = Mate.Body.Get()) { Body->Destroy(); }
}

void FBSNetGuestWorld::Detach()
{
	UWorld* Old = World.Get();
	LeaveDuel();
	if (UBSForgeSubsystem* Smith = Old ? Old->GetSubsystem<UBSForgeSubsystem>() : nullptr) { Smith->SetRemote(nullptr); }
	if (UBSProgressionSubsystem* Mates = Old ? Old->GetSubsystem<UBSProgressionSubsystem>() : nullptr) { Mates->LocalSlot = 1; }
	if (bAttached && Old && !Old->bIsTearingDown)
	{
		for (const TUniquePtr<FPuppet>& Mate : Puppets) { DropMate(*Mate); }
		for (const FCopy& Copy : Copies)
		{
			if (AActor* Actor = Copy.Actor.Get()) { Actor->Destroy(); }
		}
		for (const TWeakObjectPtr<ABSGroundPickup>& Pickup : Leaving)
		{
			if (Pickup.IsValid()) { Pickup->Destroy(); }
		}
		Local.Release();
	}
	Puppets.Reset();
	Copies.Reset();
	Leaving.Reset();
	Zones.Reset();
	NightInS = ChimeInS = -1.f;
	Board = FBSNetGuestBoard();
	World = nullptr;
	bAttached = false;
}

FBSNetGuestWorld::FPuppet* FBSNetGuestWorld::FindMate(int32 Slot)
{
	for (const TUniquePtr<FPuppet>& Mate : Puppets)
	{
		if (Mate->Slot == Slot) { return Mate.Get(); }
	}
	return nullptr;
}

const FBSNetGuestWorld::FPuppet* FBSNetGuestWorld::FindMate(int32 Slot) const
{
	for (const TUniquePtr<FPuppet>& Mate : Puppets)
	{
		if (Mate->Slot == Slot) { return Mate.Get(); }
	}
	return nullptr;
}

FBSNetGuestWorld::FCopy* FBSNetGuestWorld::FindCopy(int32 Id)
{
	for (FCopy& Copy : Copies)
	{
		if (Copy.Id == Id) { return &Copy; }
	}
	return nullptr;
}

ACharacter* FBSNetGuestWorld::GetHeroOf(int32 Slot) const
{
	if (Slot == Setup.MySlot)
	{
		return Local.GetHero();
	}
	const FPuppet* Mate = FindMate(Slot);
	return Mate ? Mate->Body.Get() : nullptr;
}

AActor* FBSNetGuestWorld::ActorOf(int32 Id) const
{
	for (const FCopy& Copy : Copies)
	{
		if (Copy.Id == Id) { return Copy.Actor.Get(); }
	}
	return nullptr;
}

int32 FBSNetGuestWorld::IdOf(const AActor* Actor) const
{
	for (const FCopy& Copy : Copies)
	{
		if (Actor != nullptr && Copy.Actor.Get() == Actor) { return Copy.Id; }
	}
	return 0;
}

TArray<AActor*> FBSNetGuestWorld::SignalObjects() const
{
	TArray<AActor*> Out;
	for (const FCopy& Copy : Copies)
	{
		const ABSMatchMarker* Mark = Copy.Type == EBSNetEvent::Deco ? Cast<ABSMatchMarker>(Copy.Actor.Get()) : nullptr;
		const bool bPlace = Mark && (Mark->GetKind() == EBSMatchMark::Altar || Mark->GetKind() == EBSMatchMark::Merchant || Mark->GetKind() == EBSMatchMark::Rift);
		const bool bShows = bPlace || Copy.Type == EBSNetEvent::Loot || Copy.Type == EBSNetEvent::Marker || Copy.Type == EBSNetEvent::Poi;
		if (bShows && Copy.Actor.IsValid()) { Out.Add(Copy.Actor.Get()); }
	}
	return Out;
}

TArray<const ABSBossBase*> FBSNetGuestWorld::GetBosses() const
{
	TArray<const ABSBossBase*> Up;
	for (const FCopy& Copy : Copies)
	{
		const ABSBossBase* Big = Cast<ABSBossBase>(Copy.Actor.Get());
		if (Big && !Big->IsDead()) { Up.Add(Big); }
	}
	return Up;
}

ABSBossBase* FBSNetGuestWorld::GetBoss() const
{
	ABSBossBase* Fallen = nullptr;
	for (const FCopy& Copy : Copies)
	{
		if (ABSBossBase* Big = Cast<ABSBossBase>(Copy.Actor.Get()))
		{
			if (!Big->IsDead()) { return Big; }
			Fallen = Big;
		}
	}
	return Fallen;
}

const FBSProgressionData* FBSNetGuestWorld::GetProgression()
{
	if (!bProgressionTried)
	{
		bProgressionTried = true;
		TArray<FString> Errors;
		FBSFlatJson Items, Rules, Currencies, Twists, Stats;
		bool bOk = BSFlatJsonLoader::LoadDataFile(TEXT("loot_items.json"), Items, Errors);
		bOk &= BSFlatJsonLoader::LoadDataFile(TEXT("progression.json"), Rules, Errors);
		bOk &= BSFlatJsonLoader::LoadDataFile(TEXT("currencies.json"), Currencies, Errors);
		bOk &= BSFlatJsonLoader::LoadDataFile(TEXT("mutators.json"), Twists, Errors);
		bOk &= BSFlatJsonLoader::LoadDataFile(TEXT("stats.json"), Stats, Errors);
		bProgressionOk = bOk && Progression.Load(Items, Rules, Currencies, Twists, Stats, Errors);
		const FBSPvpJsonNumbers DuelJson = FBSPvpJsonNumbers::FromFile(FPaths::Combine(UBSGameDataSubsystem::ResolveDataDirectory(), TEXT("pvp_items.json")), Errors);
		Progression.LoadDuel(DuelJson, Errors); // les cartes du Débordement arrivent par leur identifiant
		Forms.Load(Items, Errors);
		const FString Common = Items.TextOr(TEXT("pickup_fx.commun.sound"), FString());
		for (const TCHAR* Rarity : {TEXT("commun"), TEXT("rare"), TEXT("super_rare"), TEXT("epique"), TEXT("legendaire"), TEXT("unique")})
		{
			TakeSounds.Add(Rarity, Items.TextOr(FString(TEXT("pickup_fx.")) + Rarity + TEXT(".sound"), Common));
		}
		for (const FString& Error : Errors)
		{
			UE_LOG(LogBestSlayer, Error, TEXT("Réseau, cartes de l'invité : %s"), *Error);
		}
	}
	return bProgressionOk ? &Progression : nullptr;
}

// --- Tick et image ------------------------------------------------------------------------------------------------------

void FBSNetGuestWorld::Step()
{
	if (!bAttached || !World.IsValid())
	{
		return;
	}
	if (Session && Predictor && Board.bRunning && !Board.bEnded)
	{
		// Le temps de ce pas, ses gestes touchent tout de suite ; l'hôte confirmera
		const FBSNetForeseen::FScope Guess(Foreseen, NowS());
		for (const FBSNetInputFrame& Frame : Predictor->Tick()) { Session->SubmitFrame(Frame); }
	}
}

void FBSNetGuestWorld::Present(double Alpha, float DeltaSeconds, int64 NowMs)
{
	UWorld* W = World.Get();
	if (!bAttached || !W)
	{
		return;
	}
	if (Replica && Board.bRunning)
	{
		Replica->Advance(DeltaSeconds, NowMs);
	}
	if (NightInS >= 0.f && (NightInS -= DeltaSeconds) < 0.f) { FallNight(); }
	if (ChimeInS >= 0.f && (ChimeInS -= DeltaSeconds) < 0.f)
	{
		// Le bandeau du mutateur vient de l'hôte ; son carillon se joue ici
		if (UBSAudioSubsystem* Audio = W->GetSubsystem<UBSAudioSubsystem>()) { Audio->PlayEvent(TEXT("transformation"), FVector::ZeroVector, false); }
	}
	if (Predictor)
	{
		Local.Present(Alpha, Predictor->Offset());
	}
	Zones.Advance(DeltaSeconds);
	for (const FCopy& Copy : Copies)
	{
		AActor* Actor = Copy.Actor.Get();
		if (FBSNetReplicaBoss* Big = FBSNetReplicaBoss::Of(Actor))
		{
			if (Big->Dangers) { Big->Dangers->Show(Zones.All(), Copy.Id, DeltaSeconds); }
		}
		else if (ABSGroundPickup* Pickup = Cast<ABSGroundPickup>(Actor))
		{
			Pickup->Animate(DeltaSeconds);
		}
	}
	PickupFlashIn -= DeltaSeconds;
	for (int32 I = Leaving.Num() - 1; I >= 0; --I)
	{
		ABSGroundPickup* Pickup = Leaving[I].Get();
		if (!Pickup) { Leaving.RemoveAt(I); continue; }
		// Happé par le héros le plus proche, comme sous l'aimant de l'hôte
		FVector Toward = Pickup->GetActorLocation();
		double Best = 1.0e12;
		bool bCaught = false;
		for (const FBSNetMate& M : Board.Mates)
		{
			// Un lot n'est qu'à son héros ; effacé par l'hôte (fin de partie), il ne va à personne
			if (!Pickup->bTaken || (Pickup->OwnerSlot > 0 && M.Slot != Pickup->OwnerSlot)) { continue; }
			const ACharacter* Hero = GetHeroOf(M.Slot);
			const double Far = Hero && !M.bDown ? FVector::DistSquared(Hero->GetActorLocation(), Pickup->GetActorLocation()) : Best;
			if (Far < Best) { Best = Far; Toward = Hero->GetActorLocation(); bCaught = true; }
		}
		if (bCaught)
		{
			Pickup->Aim(Toward + FVector(0.0, 0.0, 10.0));
			Pickup->Animate(DeltaSeconds, I < 12);
		}
		if (bCaught ? Pickup->HasLanded() : Pickup->Vanish(DeltaSeconds))
		{
			if (bCaught)
			{
				PlayPickup(*Pickup);
				if (PickupFlashIn <= 0.f)
				{
					Pickup->Flash();
					PickupFlashIn = BSNetGuestWorldImpl::PickupFlashEveryS;
				}
			}
			Pickup->Destroy();
			Leaving.RemoveAt(I);
		}
	}
	FString MetTitle, MetSub;
	if (const ACharacter* Me = Local.GetHero(); Me && Meet.Step(Me->GetActorLocation(), MetTitle, MetSub))
	{
		FBSNetToast Met;
		Met.Title = MetTitle;
		Met.Sub = MetSub;
		Met.Color = FLinearColor(0.72f, 0.78f, 0.84f);
		Met.LifeS = BSNetGuestWorldImpl::MeetToastS;
		AddToast(Met);
	}
	for (int32 I = Board.Toasts.Num() - 1; I >= 0; --I)
	{
		Board.Toasts[I].AgeS += DeltaSeconds;
		if (Board.Toasts[I].AgeS >= Board.Toasts[I].LifeS) { Board.Toasts.RemoveAt(I); }
	}
	Board.HurtAgeS = FMath::Min(Board.HurtAgeS + DeltaSeconds, BSNetGuestWorldImpl::ForgetHurtS);
	Board.RefusalAgeS += DeltaSeconds;
	if (Board.bEnded) { Board.EndAgeS += DeltaSeconds; }
	else if (Board.bRunning) { Board.PlayedS += DeltaSeconds; }
	if (Board.bRunning && World.IsValid()) { Fade.Follow(*World, Board.PlayedS); }
	for (FBSNetMate& M : Board.Mates)
	{
		if (M.Seconds > 0.f) { M.Seconds = FMath::Max(M.Seconds - DeltaSeconds, 0.f); }
	}
	StepDuel(DeltaSeconds);
	Board.StreakS = FMath::Max(Board.StreakS - DeltaSeconds, 0.f);
	BSNetPlaces::Elapse(Board.Places, DeltaSeconds);
	if (Board.Countdown > 0.f) { Board.Countdown = FMath::Max(Board.Countdown - DeltaSeconds, 0.f); }
	TellFeed();
}

void FBSNetGuestWorld::TellFeed()
{
	UBSMatchFeed* Feed = UBSMatchFeed::Of(World.Get());
	const UBSMatchHeroRig* Rig = Local.GetRig();
	// Au Débordement, son directeur tient déjà le fil des menus, du son et des vagues (Publish)
	if (!Feed || !Rig || Setup.Options.IsPvp() || !Board.bRunning || Board.bEnded)
	{
		return;
	}
	Feed->SetCounts(Board.Alive, Board.FinalWave, Board.Countdown);
	Feed->SetHero(Rig->GetMaxHealth() > 0.f ? Rig->GetHealth() / Rig->GetMaxHealth() : 0.f, Rig->IsDead());
	FBSMatchFeedRun Run;
	Run.HeroId = HeroId;
	Run.MapId = Setup.Options.Map;
	Run.Health = Rig->GetHealth();
	Run.MaxHealth = Rig->GetMaxHealth();
	if (const ABSBossBase* Big = GetBoss()) { Run.BossName = Big->GetBossData().Name; }
	if (Session)
	{
		const FBSNetSlotState& State = Session->GetSlotState();
		Run.Level = State.HeroLevel;
		for (const FBSNetAmount& Coins : State.Purse)
		{
			if (Coins.Id == TEXT("gold")) { Run.Gold = Coins.Count; }
		}
	}
	Feed->SetRun(Run);
}

// --- Session ------------------------------------------------------------------------------------------------------------

void FBSNetGuestWorld::LoadArena(const FBSNetSetup& InSetup)
{
	Detach();
	Replica.Reset();
	Predictor.Reset();
	Hooks.OpenGuestArena(InSetup);
}

void FBSNetGuestWorld::ShowLobby()
{
	Replica.Reset(); // la session ne s'en sert plus ; l'arène figée reste derrière l'écran de fin
	Hooks.GuestLobbyReady();
}

void FBSNetGuestWorld::ShowMenu()
{
	Replica.Reset();
	AbandonRun(); // une partie finie ou perdue est déjà comptée : il ne reste que le départ volontaire
	Hooks.GuestSessionOver(bAttached && Board.bEnded);
}

void FBSNetGuestWorld::BeginMatch(const FBSNetGo& Go)
{
	for (int32 I = Puppets.Num() - 1; I >= 0; --I)
	{
		if (!Go.Slots.Contains(Puppets[I]->Slot))
		{
			const int32 Gone = Puppets[I]->Slot;
			DropMate(*Puppets[I]);
			Puppets.RemoveAt(I);
			Board.Mates.RemoveAll([Gone](const FBSNetMate& M) { return M.Slot == Gone; });
		}
	}
	Board.bRunning = true;
	Board.bResumed = Go.bResume;
	if (Duel.IsValid()) { Duel->bResumed = Go.bResume; }
	if (const FBSProgressionData* Data = GetProgression())
	{
		Mutators = FBSMutatorSet(Data->Mutators, Go.Mutators);
		Mutators.ApplyTo(ShownStats, EBSMutatorSide::Players);
		// Au retour en cours de partie, la nuit est déjà tombée chez l'hôte
		NightInS = !Mutators.HasHook(TEXT("neon_night")) ? -1.f : Go.bResume ? 0.f : Data->Mutators.BannerDelay;
		ChimeInS = Mutators.Active().Num() > 0 && !Go.bResume ? Data->Mutators.BannerDelay : -1.f;
	}
	OpenRun(Setup);
	if (Go.bResume)
	{
		// Retour à froid : le kit retrouve ses cartes, puis sa vie et ses jauges
		for (const FBSNetCard& Card : Go.Hero.Items) { TakeCard(Card, true); }
		Local.Restore(Go.Hero);
		Board.PlayedS = Go.Hero.PlayedS;
	}
	if (Predictor) { Predictor->Restart(); }
	UBSMatchFeed* Feed = Setup.Options.IsPvp() ? nullptr : UBSMatchFeed::Of(World.Get());
	if (Feed) { Feed->SetPhase(EBSMatchPhase::Prep, 0); }
}

void FBSNetGuestWorld::OnAck(const FBSNetAck& Ack)
{
	if (Predictor) { Predictor->QueueAck(Ack); }
}

void FBSNetGuestWorld::RestartPrediction()
{
	if (Predictor) { Predictor->Restart(); }
}

void FBSNetGuestWorld::OnSlotState(const FBSNetSlotState& State, int32 Groups)
{
	if ((Groups & FBSNetSlotState::Motion) != 0) { Local.SetMotion(State.MotionValues); }
	const int32 Before = Mine.Level;
	SyncMine();
	if (UBSProfileSubsystem* Profile = UBSProfileSubsystem::Get(); Profile && (Groups & FBSNetSlotState::Run) != 0)
	{
		Profile->DuringPlay([this, &State](FBSProfileStore& Store) { Career.Note(Store, State.RunStats); });
	}
	if (bLevelSeen && Mine.Level > Before && !Board.bEnded)
	{
		UBSAudioSubsystem::Cue(World.Get(), TEXT("hero.level_up"), FVector::ZeroVector, FString(), false, false);
		ABSAaaWorld::LevelUp(Local.GetHero(), Mine.Level - Before);
	}
	bLevelSeen = true;
	if ((Groups & (FBSNetSlotState::Forge | FBSNetSlotState::Wallet)) != 0) { ++ForgeSerial; }
}

void FBSNetGuestWorld::ResetMine()
{
	const FBSProgressionData* Data = GetProgression();
	Mine = FBSPlayerProgress();
	Mine.Slot = Setup.MySlot;
	Mine.HeroId = HeroId;
	ShownStats = FBSHeroStats();
	Mutators = FBSMutatorSet();
	FormsGained.Reset();
	bLevelSeen = false;
	if (Data)
	{
		Mine.Wallet = FBSWallet(Data->Wallet);
		ShownStats.LoadCatalog(Data->Stats);
	}
	Mine.Stats = &ShownStats;
	++ForgeSerial;
	SyncMine();
}

void FBSNetGuestWorld::SyncMine()
{
	if (!Session) { return; }
	const FBSNetSlotState& State = Session->GetSlotState();
	Mine.Level = FMath::Max(State.HeroLevel, 1);
	Mine.Xp = State.Xp;
	for (const FBSResourceDef& Def : Mine.Wallet.GetConfig().Resources)
	{
		const FBSNetAmount* Held = State.Purse.FindByPredicate([&Def](const FBSNetAmount& A) { return A.Id == Def.Id; });
		Mine.Wallet.SetAmount(Def.Id, Held ? Held->Count : 0);
	}
}

TArray<FBSTransformationDef> FBSNetGuestWorld::NoteItem(const FBSItemDef& Item)
{
	TArray<FBSTransformationDef> Reached;
	Mine.Picked.Add(Item);
	++ForgeSerial;
	Mine.Inventory.Add(Item.Id);
	if (!Item.Special.IsEmpty()) { Mine.Specials.Add(Item.Special); }
	const FBSProgressionData* Data = GetProgression();
	if (!Data) { return Reached; }
	BSStatTools::ApplyItem(ShownStats, Data->Stats, Item, FString(TEXT("item:")) + Item.Id);
	Reached = Forms.NewlyReached(Mine.Picked, HeroId, FormsGained);
	for (const FBSTransformationDef& Form : Reached)
	{
		FormsGained.Add(Form.Id);
		FBSItemDef Gift;
		Gift.Id = Form.Id;
		Gift.Stats = Form.Stats;
		BSStatTools::ApplyItem(ShownStats, Data->Stats, Gift, Form.Source());
	}
	return Reached;
}

FBSItemDef FBSNetGuestWorld::ItemOf(const FBSNetCard& Card)
{
	const FBSProgressionData* Data = GetProgression();
	if (const FBSItemDef* Known = Data ? Data->Items.Find(Card.Id) : nullptr)
	{
		FBSItemDef Item = *Known;
		if (Card.bAltered)
		{
			// Malédiction du Marchand : mêmes nom et effet, d'autres chiffres
			Item.Stats = BSNetGuestWorldImpl::StatsOf(Card);
			Item.Description = Data->Items.Describe(Item.Stats, Item.Special);
		}
		return Item;
	}
	// Unique : tiré par l'hôte, décrit en entier par la carte
	FBSItemDef Drawn;
	Drawn.Id = Card.Id;
	Drawn.Name = Card.Name;
	Drawn.Rarity = TEXT("unique");
	Drawn.Family = Card.Family;
	Drawn.Special = Card.Special;
	Drawn.Budget = Card.Budget;
	Drawn.Stats = BSNetGuestWorldImpl::StatsOf(Card);
	if (Data) { Drawn.Description = Data->Items.Describe(Drawn.Stats, Drawn.Special); }
	return Drawn;
}

void FBSNetGuestWorld::OnOffer(const FBSNetOffer& Offer)
{
	++Board.OffersStamp;
	if (AskedOffer == Offer.Id) { AskedOffer = 0; }
	for (FBSNetOffer& Known : Board.Offers)
	{
		if (Known.Id == Offer.Id)
		{
			if (Offer.Cards.Num() > 0) { Known = Offer; }
			else { Board.Offers.RemoveAll([&Offer](const FBSNetOffer& O) { return O.Id == Offer.Id; }); }
			return;
		}
	}
	if (Offer.Cards.Num() > 0) { BSNetGuestScreens::PutOffer(Board.Offers, Offer, AskedOffer, PinnedOffer); }
}

bool FBSNetGuestWorld::ChooseFrom(int32 OfferId, int32 Index)
{
	const FBSNetOffer* Offer = Board.Offers.FindByPredicate([OfferId](const FBSNetOffer& O) { return O.Id == OfferId; });
	if (!Session || !Offer || !Offer->Cards.IsValidIndex(Index) || AskedOffer == OfferId)
	{
		return false;
	}
	AskedOffer = Offer->Id;
	AskedCard = Offer->Cards[Index];
	FBSNetRequest Ask;
	Ask.Kind = FBSNetRequest::EKind::OfferChoice;
	Ask.Id = Offer->Id;
	Ask.Index = Index;
	Ask.Text = AskedCard.Id; // l'hôte refuse si l'offre a changé entre-temps
	Session->Request(Ask);
	return true;
}

bool FBSNetGuestWorld::RerollFrom(int32 OfferId)
{
	if (!Session || OfferId == 0 || AskedOffer != 0)
	{
		return false;
	}
	FBSNetRequest Ask;
	Ask.Kind = FBSNetRequest::EKind::Reroll;
	Ask.Id = OfferId;
	Session->Request(Ask);
	return true;
}

bool FBSNetGuestWorld::IsForgeReachable() const { return Session && BSNetGuestScreens::ForgeReachable(*Session); }

void FBSNetGuestWorld::TellOfferShown(bool bShown)
{
	if (!Session || (bShown && Board.Offers.Num() == 0))
	{
		return;
	}
	FBSNetRequest Tell;
	Tell.Kind = FBSNetRequest::EKind::OfferShown;
	Tell.Id = Board.Offers.Num() > 0 ? Board.Offers[0].Id : 0;
	Tell.bOn = bShown;
	Session->Request(Tell);
}

void FBSNetGuestWorld::OnShop(const FBSNetShop& Shop)
{
	Board.Shop = Shop;
	Board.ShopItems.Reset();
	for (const FBSNetShop::FItem& Item : Shop.Stock) { Board.ShopItems.Add(ItemOf(Item.Card)); }
}

void FBSNetGuestWorld::AskBuy(int32 Index)
{
	if (!Session || !Board.Shop.bOpen || !Board.Shop.Stock.IsValidIndex(Index) || Board.Shop.Stock[Index].bSold)
	{
		return;
	}
	FBSNetRequest Ask;
	Ask.Kind = FBSNetRequest::EKind::MerchantBuy;
	Ask.Index = Index;
	Ask.Text = Board.Shop.Stock[Index].Card.Id;
	Session->Request(Ask);
}

bool FBSNetGuestWorld::AskInteract()
{
	if (!Session || !Board.Shop.bPromptActs || Board.bEnded)
	{
		return false;
	}
	FBSNetRequest Ask;
	Ask.Kind = FBSNetRequest::EKind::Interact;
	Session->Request(Ask);
	return true;
}

// --- Forge -------------------------------------------------------------------------------------------------------------

FBSForgeAccess FBSNetGuestWorld::ForgeAccess() const
{
	const FBSNetSlotState* State = GetSlotState();
	FBSForgeAccess A;
	A.bSolo = false;
	A.bForgeInMatch = bAttached && Board.bRunning && State && BSNetGuestScreens::ForgeReachable(*Session);
	A.bMatchOver = Board.bEnded;
	A.bBetweenWaves = State && State->bForgeOpen;
	A.bHeroAlive = Local.GetRig() && !Local.IsDead();
	const APlayerController* PC = World.IsValid() ? World->GetFirstPlayerController() : nullptr;
	const ABSNetGuestHud* Screen = PC ? PC->GetHUD<ABSNetGuestHud>() : nullptr;
	const UBSOfferScreenWidget* Cards = Screen ? Screen->GetOfferScreen() : nullptr;
	A.bOfferOpen = Cards && Cards->IsOfferOpen();
	return A;
}

const FBSForgeSnapshot& FBSNetGuestWorld::ForgeState() const
{
	static const FBSForgeSnapshot Empty;
	const FBSNetSlotState* State = GetSlotState();
	return State ? State->Forged : Empty;
}

void FBSNetGuestWorld::WearForge(const TArray<FString>& Gifts)
{
	if (UBSMatchHeroRig* Rig = Duel.IsValid() ? nullptr : Local.GetRig()) { Rig->FollowForge(Gifts); }
}

void FBSNetGuestWorld::TellForgeShown(bool bShown)
{
	if (!Session) { return; }
	FBSNetRequest Tell;
	Tell.Kind = FBSNetRequest::EKind::ForgeShown;
	Tell.bOn = bShown;
	Session->Request(Tell);
}

bool FBSNetGuestWorld::AskForge(const FString& Request)
{
	if (!Session || !AskedForge.IsEmpty()) { return false; }
	FBSNetRequest Ask;
	Ask.Kind = FBSNetRequest::EKind::ForgeBuy;
	if (!Request.Split(TEXT("|"), &Ask.Text, &Ask.Extra)) { Ask.Text = Request; }
	AskedForge = Request;
	Session->Request(Ask);
	return true;
}

void FBSNetGuestWorld::TellPlayer(const FString& Title, const FString& Sub)
{
	FBSNetToast Toast;
	Toast.Title = Title;
	Toast.Sub = Sub;
	Toast.Color = FLinearColor(0.83f, 0.7f, 0.42f);
	Toast.LifeS = 3.6f;
	AddToast(Toast);
}

void FBSNetGuestWorld::SayForge(const FString& Text)
{
	FBSNetToast Toast;
	Toast.Title = Text;
	Toast.bSmall = true;
	AddToast(Toast);
}

void FBSNetGuestWorld::OnItems(const TArray<FBSNetCard>& Items, bool bFresh)
{
	TArray<FString> Have;
	for (const FBSItemDef& Item : Mine.Picked) { Have.Add(Item.Id); }
	for (const FBSNetCard& Card : BSNetCards::Missing(Have, Items)) { TakeCard(Card); }
	if (bFresh)
	{
		// Retour : la réponse à un choix a pu se perdre, les offres encore ouvertes suivent cette liste
		Board.Offers.Reset();
		++Board.OffersStamp;
		AskedOffer = 0;
		AskedForge.Reset();
		Board.Refusal.Reset();
		if (Counter) { Counter->Forget(); }
	}
}

void FBSNetGuestWorld::OnAnswer(const FBSNetAnswer& Answer)
{
	if (Counter)
	{
		// La bande du Débordement dit elle-même oui ou non ; un envoi refusé arrive comme message d'équipe
		if (Answer.Kind == FBSNetRequest::EKind::ForgeBuy) { AskedForge.Reset(); }
		Counter->Hear(Answer);
	}
	else if (Answer.Kind == FBSNetRequest::EKind::ForgeBuy)
	{
		// L'écran du Forgeron dit lui-même oui ou non
		const FString Request = AskedForge;
		AskedForge.Reset();
		const int32 Code = Answer.IsOk() ? 0 : FMath::Clamp(FCString::Atoi(*Answer.Reason), 1, static_cast<int32>(EBSForgeRefusal::Count) - 1);
		UBSForgeSubsystem* Smith = World.IsValid() && !Request.IsEmpty() ? World->GetSubsystem<UBSForgeSubsystem>() : nullptr;
		if (Smith) { Smith->TakeAnswer(Request, static_cast<EBSForgeRefusal>(Code)); }
		return;
	}
	if (!Answer.IsOk() && !Counter)
	{
		// « stale » au marchand : c'est l'étal qui a changé, pas ses cartes
		const bool bStall = Answer.Kind == FBSNetRequest::EKind::MerchantBuy && Answer.Reason == TEXT("stale");
		Board.Refusal = bStall ? FString(TEXT("stale_stall")) : Answer.Reason;
		Board.RefusalAgeS = 0.f;
		UBSAudioSubsystem::Cue(World.Get(), TEXT("ui.refuse"), FVector::ZeroVector, FString(), false, false);
	}
	if (Answer.Kind != FBSNetRequest::EKind::OfferChoice)
	{
		return;
	}
	if (Answer.IsOk())
	{
		Board.Refusal.Reset();
		// La carte prise est celle que l'hôte confirme : une offre relancée entre-temps ne trompe pas le kit
		if (Answer.Id == AskedOffer) { TakeCard(AskedCard); }
		Board.Offers.RemoveAll([&Answer](const FBSNetOffer& O) { return O.Id == Answer.Id; });
	}
	if (Answer.Id == AskedOffer) { AskedOffer = 0; }
	++Board.OffersStamp;
}

void FBSNetGuestWorld::AddToast(const FBSNetToast& Toast)
{
	Board.Toasts.Add(Toast);
	Board.Toasts.Last().Serial = ++LastToast;
	if (Board.Toasts.Num() > BSNetGuestWorldImpl::MaxToasts) { Board.Toasts.RemoveAt(0); }
}

void FBSNetGuestWorld::PlayWhisper(const FString& Cue) const
{
	UWorld* W = World.Get();
	if (!W || Cue.IsEmpty()) { return; }
	if (Cue == TEXT("boss.vocal"))
	{
		// La voix du boss accompagne sa réplique
		for (const FCopy& Copy : Copies)
		{
			const ABSBossBase* Boss = Cast<ABSBossBase>(Copy.Actor.Get());
			if (Boss && !Boss->IsDead()) { UBSAudioSubsystem::Cue(W, Cue, Boss->GetActorLocation(), Boss->BossId.ToString(), true); return; }
		}
		return;
	}
	if (UBSAudioSubsystem* Audio = W->GetSubsystem<UBSAudioSubsystem>()) { Audio->PlayEvent(Cue, FVector::ZeroVector, false); }
}

void FBSNetGuestWorld::PlayTeamSound(const FBSNetEvent& Event) const
{
	UWorld* W = World.Get();
	FBSNetSound Heard;
	if (!W || Board.bEnded || !FBSNetSound::FromEvent(Event, Heard)) { return; }
	const bool bPlaced = (Heard.Flags & FBSNetSound::Placed) != 0;
	const FVector At = bPlaced ? BSNetSpace::ToCm(Heard.At) : FVector::ZeroVector;
	if ((Heard.Flags & FBSNetSound::Event) != 0)
	{
		if (UBSAudioSubsystem* Audio = W->GetSubsystem<UBSAudioSubsystem>()) { Audio->PlayEvent(Heard.Name, At, bPlaced); }
	}
	else
	{
		UBSAudioSubsystem::Cue(W, Heard.Name, At, Heard.Who, (Heard.Flags & FBSNetSound::Boss) != 0, bPlaced);
	}
	if ((Heard.Flags & FBSNetSound::Finale) != 0)
	{
		PunchFinale(FCString::Atoi(*Heard.Who) == Setup.MySlot, At);
		return;
	}
	ABSArenaShift::ShowCatch(W, Heard.Name, At);
	ABSVfxWorld::BossCorpse(W, Heard.Name, At, FMath::Min(Heard.Shake, 1.f)); // chute d'un boss : même poussière et même gerbe que chez l'hôte
	if (Heard.Shake > 0.f)
	{
		if (UBSBossStage* Stage = W->GetSubsystem<UBSBossStage>()) { Stage->AddShake(Heard.Shake); }
		if (UBSMatchHeroRig* Rig = Local.GetRig()) { Rig->RumbleBy(Heard.Shake); }
	}
}

void FBSNetGuestWorld::PunchFinale(bool bMine, const FVector& Feet) const
{
	// Jugé ici, comme chez l'hôte (ABSMatchDirector::PlayFinale) : l'éclat entier à qui a vidé la vague, une part aux autres
	const float Trauma = Finale.Trauma * (bMine ? 1.f : Finale.AllyShare);
	if (UBSBossStage* Stage = World.IsValid() ? World->GetSubsystem<UBSBossStage>() : nullptr)
	{
		Stage->AddShake(Trauma);
		if (bMine) { Stage->AddKick(Finale.KickM, Feet); }
	}
	if (UBSMatchHeroRig* Rig = Local.GetRig()) { Rig->RumbleBy(Trauma); }
	if (ACharacter* Hero = bMine ? Local.GetHero() : nullptr) { BSNetMateFx::HoldPose(*Hero, Finale.StopMs); }
}

void FBSNetGuestWorld::PlayPickup(const ABSGroundPickup& Pickup)
{
	const ACharacter* Hero = Local.GetHero();
	if (!Hero || Board.bEnded) { return; }
	if (Pickup.OwnerSlot != Setup.MySlot)
	{
		// Butin commun : l'hôte le donne au héros le plus proche
		if (Local.IsDead()) { return; }
		const double Mine2 = FVector::DistSquared(Hero->GetActorLocation(), Pickup.GetActorLocation());
		if (Mine2 > FMath::Square(BSNetGuestWorldImpl::PickupHeardCm)) { return; }
		for (const TUniquePtr<FPuppet>& Mate : Puppets)
		{
			const ACharacter* Body = Mate->Body.Get();
			if (Body && !Mate->Driver.IsDead() && FVector::DistSquared(Body->GetActorLocation(), Pickup.GetActorLocation()) < Mine2) { return; }
		}
	}
	FString Sound = TEXT("pickup.gem");
	if (!Pickup.Resource.IsEmpty())
	{
		const FBSProgressionData* Data = GetProgression();
		const FBSResourceDef* Def = Data ? Data->Wallet.Find(Pickup.Resource) : nullptr;
		if (!Def) { return; }
		const FBSPickupTuning& Tuning = Data->Wallet.Pickup;
		Sound = Pickup.Resource == TEXT("gold") ? Tuning.SoundGold : (Def->bRare ? Tuning.SoundRare : Tuning.SoundMaterial);
	}
	if (!Sound.IsEmpty()) { UBSAudioSubsystem::Cue(World.Get(), Sound, FVector::ZeroVector, FString(), false, false); }
}

void FBSNetGuestWorld::TakeCard(const FBSNetCard& Card, bool bQuiet)
{
	UBSMatchHeroRig* Rig = Local.GetRig();
	if (!Rig) { return; }
	const FBSItemDef Item = ItemOf(Card);
	Rig->TakeItem(Item);
	const FString* Sound = bQuiet ? nullptr : TakeSounds.Find(Item.Rarity);
	if (Sound && !Sound->IsEmpty()) { UBSAudioSubsystem::Cue(World.Get(), *Sound, FVector::ZeroVector, FString(), false, false); }
	for (const FBSTransformationDef& Form : NoteItem(Item))
	{
		if (Duel.IsValid())
		{
			if (IsNewForm(Setup.MySlot, Form.Id)) { Duel->HearForm(Setup.MySlot, Form, bQuiet); }
			continue;
		}
		Rig->TakeSpecial(Form.Special, Form.Source());
		const FLinearColor Color = BSVfxMath::HexToLinear(Form.Color, FLinearColor(0.7f, 0.8f, 0.9f));
		if (ACharacter* Hero = Local.GetHero()) { UBSMatchAuraComponent::Gain(*Hero, Color, Form.Scale); }
		if (bQuiet)
		{
			continue;
		}
		FBSNetToast Toast;
		Toast.Title = Form.bAwakening ? BS_PACK("ÉVEIL : %S", Form.Name) : BS_PACK("TRANSFORMATION : %S", Form.Name);
		Toast.Sub = Form.Sub;
		Toast.Color = Color;
		Toast.LifeS = BSNetGuestWorldImpl::FormToastS;
		Toast.Kind = EBSAnnounce::Gain;
		AddToast(Toast);
		if (UBSAudioSubsystem* Audio = World.IsValid() ? World->GetSubsystem<UBSAudioSubsystem>() : nullptr) { Audio->PlayEvent(TEXT("transformation"), FVector::ZeroVector, false); }
		if (UBSBossStage* Stage = World.IsValid() ? World->GetSubsystem<UBSBossStage>() : nullptr) { Stage->AddShake(BSNetGuestWorldImpl::FormShake); }
		Rig->RumbleBy(BSNetGuestWorldImpl::FormShake);
	}
}

void FBSNetGuestWorld::OnSignal(const FBSNetSignal& Signal)
{
	Hooks.ShowTeamSignal(Signal);
}

void FBSNetGuestWorld::OnEnded(const FBSNetEnded& Ended)
{
	Board.Result = Ended;
	// Revenu après un redémarrage, il chargeait encore : la partie finie est la sienne quand même
	if (Session && !Career.IsOpen()) { OpenRun(Session->GetSetup()); }
	const bool bWon = Setup.Options.IsPvp() ? DuelWon(Ended) : Ended.Result == FBSNetEnded::EResult::Won;
	CountRun(bWon ? EBSMatchResult::Won : EBSMatchResult::Lost, Ended.Run); // une partie arrêtée par l'hôte garde ses gains
	ShowEnd(bWon, Ended.Reason);
}

void FBSNetGuestWorld::OpenRun(const FBSNetSetup& Match)
{
	UBSProfileSubsystem* Profile = UBSProfileSubsystem::Get();
	if (!Profile || Match.MySlot <= 0 || FParse::Param(FCommandLine::Get(), TEXT("BSAutoPlay"))) { return; }
	for (const FBSNetPlayer& Player : Match.Players)
	{
		if (Player.Slot == Match.MySlot) { Career.Begin(Profile->GetStore(), Match.RunId(), Player.HeroId); }
	}
}

void FBSNetGuestWorld::CountRun(EBSMatchResult Result, const FBSNetRun& Run)
{
	UBSProfileSubsystem* Profile = Career.IsOpen() ? UBSProfileSubsystem::Get() : nullptr;
	if (Profile && Career.Finish(Profile->GetStore(), Result, Run)) { Profile->OnMatchRecorded.Broadcast(Profile->GetStore().GetLastReport()); }
}

void FBSNetGuestWorld::FallNight()
{
	NightInS = -1.f;
	ACharacter* Body = GetHeroOf(Setup.MySlot);
	if (!Body || !World.IsValid()) { return; }
	FBSFlatJson MutatorsJson;
	FBSFlatJson BossesJson;
	TArray<FString> Errors;
	BSFlatJsonLoader::LoadDataFile(TEXT("mutators.json"), MutatorsJson, Errors);
	BSFlatJsonLoader::LoadDataFile(TEXT("bosses.json"), BossesJson, Errors);
	for (const FString& Error : Errors) { UE_LOG(LogBestSlayer, Error, TEXT("Nuit Néon : %s"), *Error); }
	ABSMatchNight::FallFor(*World, *Body, MutatorsJson, BossesJson);
}

void FBSNetGuestWorld::SettleLost(const FBSNetRun& Run)
{
	CountRun(EBSMatchResult::Lost, Run);
	if (Board.bEnded)
	{
		return;
	}
	Board.Result = FBSNetEnded();
	Board.Result.Result = FBSNetEnded::EResult::Abandoned;
	Board.Result.Run = Run;
	ShowEnd(false, TEXT("connexion"));
}

void FBSNetGuestWorld::ShowEnd(bool bWon, const FString& Cause)
{
	if (!bAttached || Board.bEnded)
	{
		return;
	}
	TellFeed();
	Board.bEnded = true;
	if (ABSArenaShift* Traps = ABSArenaShift::Find(World.Get())) { Traps->SetAwake(false); }
	Board.bWon = bWon;
	Board.EndAgeS = 0.f;
	OnShop(FBSNetShop());
	Board.Offers.Reset();
	Board.Places.Reset();
	++Board.OffersStamp;
	Zones.Reset();
	Local.Settle();
	if (UBSMatchHeroRig* Rig = Local.GetRig())
	{
		Rig->SetMove(FVector::ZeroVector);
		Rig->AbandonCharge();
	}
	if (Duel.IsValid() && Board.Result.Result != FBSNetEnded::EResult::Abandoned)
	{
		// Écran, musique et ralenti de fin sont ceux du Débordement
		Duel->Conclude(static_cast<EBSPvpWinner>(FMath::Clamp(Board.Result.PvpWinner, 0, 2)), Board.Result.PvpReason);
		return;
	}
	if (Duel.IsValid()) { Duel->Freeze(); }
	UBSMatchFeed* Feed = UBSMatchFeed::Of(World.Get());
	if (!Feed)
	{
		return;
	}
	FBSMatchFeedRun Run = Feed->GetRun();
	Run.Cause = Cause;
	Run.BossId = UTF8_TO_TCHAR(FBSNetCareer::NameOf(Board.Result.Boss).c_str());
	Run.BossLeft = bWon ? 0 : Board.Result.BossLeft;
	Feed->Team.Set(Board.Result.Team);
	Run.Level = FMath::Max(Run.Level, Board.Result.Run.Level);
	Feed->SetRun(Run);
	// Temps et éliminations de l'hôte : un joueur revenu en cours de partie n'en a vu que la fin, et son record serait faux
	UBSMenuSubsystem* Menus = World.IsValid() ? World->GetSubsystem<UBSMenuSubsystem>() : nullptr;
	if (Menus && Board.Result.Run.DurationS > 0.f) { Menus->ResumeRun(FMath::Max(Board.Kills, Board.Result.Run.Kills), Board.Result.Run.DurationS); }
	Feed->SetPhase(bWon ? EBSMatchPhase::Victory : EBSMatchPhase::Defeat, FMath::Max(Board.Wave, Board.Result.Run.Wave));
}

void FBSNetGuestWorld::StoreTicket(const FBSNetTicket* Ticket)
{
	Hooks.KeepTicket(Ticket);
}

// --- Copies ---------------------------------------------------------------------------------------------------------------

AActor* FBSNetGuestWorld::MakeFoe(UWorld& InWorld, int32 Id, const FBSNetEvent& E)
{
	const int32 Kind = E.IntAt(1);
	const TArray<FString>& Names = BSNetEvents::EntityKinds();
	if (!Names.IsValidIndex(Kind) || Names[Kind].IsEmpty())
	{
		return nullptr;
	}
	const FVector Feet = BSNetSpace::ToCm(E.VecAt(2));
	// Il fait face au joueur en arrivant ; l'instantané suivant donne sa vraie direction
	const ACharacter* Own = Local.GetHero();
	const float YawDeg = Own ? static_cast<float>((Own->GetActorLocation() - Feet).Rotation().Yaw) : 0.f;
	if (BSNetEvents::IsBossKind(Kind))
	{
		UClass* Class = FBSNetReplicaBoss::ClassFor(Names[Kind]);
		ABSBossBase* Big = Class ? BSNetGuestWorldImpl::Begin<ABSBossBase>(InWorld, Class, Feet, YawDeg) : nullptr;
		FBSNetReplicaBoss* Face = FBSNetReplicaBoss::Of(Big);
		if (!Face)
		{
			return nullptr;
		}
		Big->AutoPossessAI = EAutoPossessAI::Disabled;
		const double Up = Big->GetCapsuleComponent()->GetScaledCapsuleHalfHeight();
		Face->PrepareBoss(E.NumAt(3), E.FlagAt(4));
		Big->bShortArrival = E.IntAt(8) == 1; // l'hôte choisit : même durée chez tous
		if (E.TextAt(5) == UBSBossStage::TwinTag) { Big->Tags.Add(UBSBossStage::TwinTag); } // la porte et la caméra restent au premier
		BSNetGuestWorldImpl::Finish(*Big, Feet + FVector(0.0, 0.0, Up), YawDeg);
		Big->SetActorLocation(Feet + FVector(0.0, 0.0, BSNetGuestWorldImpl::HalfHeight(*Big)));
		if (const FBSExitTuning Retreat = !Duel.IsValid() ? RetreatFor(*Big) : FBSExitTuning(); Retreat.IsOn())
		{
			// L'hôte vient de couper tout ce que la vague préparait : ici non plus, aucune fissure ne s'ouvre pendant l'entrée
			for (const FCopy& One : Copies)
			{
				if (FBSNetFoe* Left = FBSNetFoe::Of(One.Actor.Get())) { Left->Body().FeelBoss(Retreat); }
			}
		}
		if (UBSMatchFeed* Feed = UBSMatchFeed::Of(&InWorld)) { Feed->NotifyBoss(Big); }
		return Big;
	}
	UClass* Class = FBSNetFoe::ClassFor(Names[Kind]);
	ABSEnemyBase* Foe = Class ? BSNetGuestWorldImpl::Begin<ABSEnemyBase>(InWorld, Class, Feet, YawDeg) : nullptr;
	FBSNetFoe* Face = FBSNetFoe::Of(Foe);
	if (!Face)
	{
		return nullptr;
	}
	Foe->AutoPossessAI = EAutoPossessAI::Disabled;
	Foe->LookId = E.IntAt(8); // même teinte et même carrure que chez l'hôte
	Face->Prepare(E.FlagAt(4), E.TextAt(5), E.TextAt(6), E.NumAt(3), E.NumAt(7));
	BSNetGuestWorldImpl::Finish(*Foe, Feet + FVector(0.0, 0.0, BSNetGuestWorldImpl::HalfHeight(*Foe)), YawDeg);
	Foe->SetActorLocation(Feet + FVector(0.0, 0.0, BSNetGuestWorldImpl::HalfHeight(*Foe)));
	Meet.Watch(Foe);
	return Foe;
}

AActor* FBSNetGuestWorld::MakePickup(UWorld& InWorld, const FBSNetEvent& E)
{
	const FVector At = BSNetSpace::ToCm(E.VecAt(1));
	const bool bGem = E.Type == EBSNetEvent::Gem;
	const FBSProgressionData* Data = GetProgression();
	const FBSResourceDef* Def = !bGem && Data ? Data->Wallet.Find(E.TextAt(2)) : nullptr;
	const int32 OwnerSlot = bGem ? 0 : E.IntAt(4);
	// Le butin d'un coéquipier ne se voit que chez lui
	if ((!bGem && !Def) || (OwnerSlot != 0 && OwnerSlot != Setup.MySlot))
	{
		return nullptr;
	}
	FActorSpawnParameters Params;
	Params.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
	Params.ObjectFlags |= RF_Transient;
	ABSGroundPickup* Pickup = InWorld.SpawnActor<ABSGroundPickup>(ABSGroundPickup::StaticClass(), FTransform(At), Params);
	if (!Pickup)
	{
		return nullptr;
	}
	Pickup->OwnerSlot = OwnerSlot;
	Pickup->bBossDrop = E.FlagAt(bGem ? 3 : 5);
	if (bGem)
	{
		const int32 Xp = FMath::Max(E.IntAt(2), 1);
		Pickup->Value = Xp;
	}
	else
	{
		Pickup->Resource = Def->Id;
		Pickup->Value = FMath::Max(E.IntAt(3), 1);
	}
	const FBSPickupTuning Tuning = Data ? Data->Wallet.Pickup : FBSPickupTuning();
	const FBSPickupModel Model = bGem ? FBSPickupModel::ForXp(Pickup->Value, Tuning) : FBSPickupModel::ForLoot(*Def, Pickup->Value, Tuning);
	// Une matière par teinte, partagée tant qu'un objet la porte
	const auto PaintOf = [this, &InWorld, &Model, &Tuning](bool bLit)
	{
		TWeakObjectPtr<UMaterialInterface>& Known = PickupPaints.FindOrAdd(Model.PaintKey(bLit));
		if (!Known.IsValid()) { Known = ABSGroundPickup::MakePaint(&InWorld, Model, Tuning.Lit, bLit); }
		return Known.Get();
	};
	Pickup->Build(Model, Tuning, PaintOf(false), PaintOf(true));
	return Pickup;
}

void FBSNetGuestWorld::LoadMarkModels()
{
	// Chargés avec l'arène, pas à l'image où l'événement apparaît ; absents, le repère garde ses formes simples
	MarkModels.Empty();
	FBSFlatJson EventJson;
	FBSFlatJson ModelJson;
	FBSEventsConfig Events;
	TArray<FString> Errors;
	if (!BSFlatJsonLoader::LoadDataFile(TEXT("events.json"), EventJson, Errors) || !Events.Load(EventJson, Errors)) { return; }
	BSFlatJsonLoader::LoadFile(BSGamePaths::Project(TEXT("Data/match_models.json")), ModelJson, Errors);
	const FBSMatchModels Models = FBSMatchModels::Read(ModelJson);
	for (const FBSEventDef& Def : Events.Events)
	{
		if (Def.Type != EBSMatchEventType::Altar && Def.Type != EBSMatchEventType::Merchant) { continue; }
		const EBSMatchMark Kind = Def.Type == EBSMatchEventType::Altar ? EBSMatchMark::Altar : EBSMatchMark::Merchant;
		if (UStaticMesh* Mesh = ABSMatchDirector::LoadMarkModel(Models.ForEvent(Def))) { MarkModels.Add(static_cast<int32>(Kind), TStrongObjectPtr<UStaticMesh>(Mesh)); }
	}
	if (UStaticMesh* Gate = ABSMatchDirector::LoadMarkModel(Models.Gate)) { MarkModels.Add(static_cast<int32>(EBSMatchMark::Gate), TStrongObjectPtr<UStaticMesh>(Gate)); }
}

AActor* FBSNetGuestWorld::MakeProp(UWorld& InWorld, const FBSNetEvent& E)
{
	const FString Shape = E.TextAt(1);
	const FVector Size = E.VecAt(2);
	const FVector At = BSNetSpace::ToCm(E.VecAt(4));
	const float YawDeg = static_cast<float>(BSNetSpace::YawToDeg(E.NumAt(5)));
	if (Shape == TEXT("prop"))
	{
		EBSMatchMark Kind;
		if (!BSNetGuestWorldImpl::MarkOf(Size.X, Kind))
		{
			return nullptr;
		}
		const FLinearColor Tint = E.ColorAt(3);
		const bool bRift = Tint.R > 0.5f && Tint.G < 0.5f && Tint.B > 0.5f;
		const TStrongObjectPtr<UStaticMesh>* Model = MarkModels.Find(static_cast<int32>(Kind));
		ABSMatchMarker* Mark = ABSMatchMarker::Drop(InWorld, Kind, At, YawDeg, static_cast<float>(Size.Z), bRift, static_cast<float>(Size.Y), Model ? Model->Get() : nullptr);
		if (Mark && Kind == EBSMatchMark::Spawn) { Mark->AnnounceTint(Tint); }
		return Mark;
	}
	if (Shape == TEXT("box"))
	{
		if (!E.FlagAt(6))
		{
			return nullptr; // déjà cassé
		}
		ABSNetCube* Cube = BSNetGuestWorldImpl::Begin<ABSNetCube>(InWorld, ABSNetCube::StaticClass(), At, YawDeg);
		if (Cube)
		{
			Cube->Setup(static_cast<float>(Size.X), 1.f, BSNetGuestWorldImpl::RecyclerMesh(InWorld, TEXT("cube")));
			BSNetGuestWorldImpl::Finish(*Cube, At, YawDeg);
			Cube->SetActorLocation(At);
		}
		return Cube;
	}
	if (Shape == TEXT("cyl"))
	{
		ABSRecycleurSaw* Saw = BSNetGuestWorldImpl::Begin<ABSRecycleurSaw>(InWorld, ABSRecycleurSaw::StaticClass(), At, YawDeg);
		if (Saw)
		{
			Saw->Setup(static_cast<float>(Size.X), BSNetGuestWorldImpl::RecyclerMesh(InWorld, TEXT("saw")));
			BSNetGuestWorldImpl::Finish(*Saw, At, YawDeg);
			Saw->SetActorLocation(At);
		}
		return Saw;
	}
	return nullptr;
}

AActor* FBSNetGuestWorld::MakeCopy(UWorld& InWorld, int32 Id, const FBSNetEvent& E)
{
	const FVector At = BSNetSpace::ToCm(E.VecAt(1));
	switch (E.Type)
	{
	case EBSNetEvent::Enemy:
		return MakeFoe(InWorld, Id, E);
	case EBSNetEvent::Gem:
	case EBSNetEvent::Loot:
		return MakePickup(InWorld, E);
	case EBSNetEvent::Deco:
		return MakeProp(InWorld, E);
	case EBSNetEvent::Shot:
	{
		ABSNetOrb* Orb = BSNetGuestWorldImpl::Begin<ABSNetOrb>(InWorld, ABSNetOrb::StaticClass(), At, 0.f);
		if (Orb)
		{
			Orb->PrepareOrb(BSNetSpace::DirToUnreal(E.VecAt(2)), E.NumAt(3) * 100.f, E.NumAt(4) * 100.f, E.FlagAt(7));
			BSNetGuestWorldImpl::Finish(*Orb, At, 0.f);
			// Partie il y a un demi-aller-retour : elle rattrape ce retard au lieu de partir en retard sur l'hôte
			if (Session) { Orb->Advance(static_cast<float>(FMath::Clamp(Session->RttMs() * 0.0005, 0.0, 0.15))); }
		}
		return Orb;
	}
	case EBSNetEvent::Hazard:
	{
		FBSEliteZoneSpec Spec;
		Spec.Radius = E.NumAt(2);
		Spec.Warn = E.NumAt(3);
		Spec.Duration = E.NumAt(4);
		Spec.Dps = 0.0;
		Spec.Burst = E.FlagAt(5) ? 1.0e-60 : 0.0; // un éclat se dessine autrement qu'une flaque ; il ne blesse pas ici
		Spec.Knockback = 0.0;
		Spec.DamageType = E.TextAt(9);
		ABSEliteZone* Zone = ABSEliteZone::SpawnZone(&InWorld, Spec, At, nullptr);
		if (Zone && E.NumAt(8) > 0.f) { Zone->StepZone(E.NumAt(8)); }
		return Zone;
	}
	case EBSNetEvent::Egg:
	{
		ABSNetEgg* Egg = BSNetGuestWorldImpl::Begin<ABSNetEgg>(InWorld, ABSNetEgg::StaticClass(), At, static_cast<float>((Id * 47) % 360));
		if (Egg)
		{
			Egg->Setup(1.f, FMath::Max(E.NumAt(4) - E.NumAt(5), 0.1f), E.NumAt(3), BSNetGuestWorldImpl::EggProp(InWorld));
			BSNetGuestWorldImpl::Finish(*Egg, At, static_cast<float>((Id * 47) % 360));
			Egg->SetActorLocation(At);
		}
		return Egg;
	}
	case EBSNetEvent::Marker:
		return ABSNetTomb::Plant(InWorld, At, E.ColorAt(2));
	default:
		return nullptr;
	}
}

void FBSNetGuestWorld::SpawnReplica(int32 Id, const FBSNetEvent& Create, bool bLive)
{
	UWorld* W = World.Get();
	if (!W)
	{
		return;
	}
	FCopy* Known = FindCopy(Id);
	if (Known && Create.Type == EBSNetEvent::Shot)
	{
		// Orbe renvoyée : même identifiant, nouvelle course
		if (AActor* Old = Known->Actor.Get()) { Old->Destroy(); }
		Known->Actor = MakeCopy(*W, Id, Create);
		return;
	}
	if (Known && Create.Type == EBSNetEvent::Loot)
	{
		// Tas regroupé chez l'hôte : même objet, plus fourni
		ABSGroundPickup* Pile = Cast<ABSGroundPickup>(Known->Actor.Get());
		const FBSProgressionData* Rules = Pile ? GetProgression() : nullptr;
		const FBSResourceDef* Def = Rules ? Rules->Wallet.Find(Pile->Resource) : nullptr;
		const int32 Now = Create.IntAt(3);
		if (Def && Now > Pile->Value) { Pile->Grow(Now - Pile->Value, FBSPickupModel::ForLoot(*Def, Now, Rules->Wallet.Pickup)); }
		return;
	}
	if (!Known)
	{
		FCopy Fresh;
		Fresh.Id = Id;
		Fresh.Type = Create.Type;
		Fresh.Actor = MakeCopy(*W, Id, Create);
		Copies.Add(Fresh);
		Known = &Copies.Last();
	}
	if (Duel.IsValid())
	{
		if (ABSBossBase* Big = Cast<ABSBossBase>(Known->Actor.Get())) { Duel->HearBoss(Big); }
	}
	if (ABSNetTomb* Tomb = Cast<ABSNetTomb>(Known->Actor.Get())) { Tomb->SetProgress(Create.NumAt(4), Create.FlagAt(5)); }
}

void FBSNetGuestWorld::RemoveReplica(int32 Id, bool bDying)
{
	for (int32 I = 0; I < Copies.Num(); ++I)
	{
		if (Copies[I].Id != Id)
		{
			continue;
		}
		AActor* Actor = Copies[I].Actor.Get();
		Copies.RemoveAt(I);
		if (!Actor)
		{
			return;
		}
		if (FBSNetReplicaBoss* Big = FBSNetReplicaBoss::Of(Actor))
		{
			Zones.Forget(Id);
			if (Big->Dangers) { Big->Dangers->Show(Zones.All(), Id, 0.f); }
			if (!bDying && !(Duel.IsValid() && Duel->KeepsLeaving(*Actor))) { Actor->Destroy(); }
		}
		else if (FBSNetFoe::Of(Actor))
		{
			if (!bDying) { Actor->Destroy(); } // sinon sa mort se joue jusqu'au bout et l'efface
		}
		else if (ABSGroundPickup* Pickup = Cast<ABSGroundPickup>(Actor))
		{
			// Ramassé, il décolle comme chez l'hôte ; son et éclat à l'arrivée
			Pickup->bTaken = Pickup->Magnet.bPulled = bDying;
			Leaving.Add(Pickup);
		}
		else if (ABSEliteZone* Zone = Cast<ABSEliteZone>(Actor)) { Zone->Extinguish(); }
		else if (ABSCrapaudEgg* Egg = Cast<ABSCrapaudEgg>(Actor)) { Egg->Vanish(); }
		else if (ABSMatchMarker* Mark = Cast<ABSMatchMarker>(Actor)) { Mark->Leave(); }
		else if (ABSRecycleurSaw* Saw = Cast<ABSRecycleurSaw>(Actor)) { Saw->Retire(); }
		else if (ABSRecycleurCube* Cube = Cast<ABSRecycleurCube>(Actor))
		{
			if (!Cube->IsBroken()) { Cube->Break(true); }
		}
		else { Actor->Destroy(); }
		return;
	}
}

void FBSNetGuestWorld::ForgetReplica(int32 Id)
{
	for (int32 I = 0; I < Copies.Num(); ++I)
	{
		if (Copies[I].Id != Id)
		{
			continue;
		}
		// Parti pendant l'absence du joueur : il disparaît sans mort, ni éclat, ni ramassage
		AActor* Actor = Copies[I].Actor.Get();
		Copies.RemoveAt(I);
		Zones.Forget(Id);
		if (Actor) { Actor->Destroy(); }
		return;
	}
}

FBSExitTuning FBSNetGuestWorld::RetreatFor(const ABSBossBase& Boss)
{
	if (!ExitRules.IsValid())
	{
		ExitRules = MakeShared<FBSFlatJson>();
		TArray<FString> Errors;
		BSFlatJsonLoader::LoadDataFile(TEXT("bosses.json"), *ExitRules, Errors);
		for (const FString& Error : Errors) { UE_LOG(LogBestSlayer, Error, TEXT("Départ des survivants : %s"), *Error); }
	}
	return FBSExitTuning::Load(*ExitRules, Boss.BossId.ToString(), Boss.bShortArrival);
}

void FBSNetGuestWorld::ShowLeaver(ABSEnemyBase& Leaver, EBSExitStyle Style)
{
	// Le boss qui les chasse est déjà là : même élan, même durée et même point d'arrivée que chez l'hôte
	const ABSBossBase* Boss = nullptr;
	for (const FCopy& One : Copies)
	{
		FBSNetReplicaBoss* Big = FBSNetReplicaBoss::Of(One.Actor.Get());
		if (Big && (!Boss || Big->Body().GetBossState() == EBSBossState::Intro)) { Boss = &Big->Body(); }
	}
	FBSExitTuning Tuning = Boss ? RetreatFor(*Boss) : FBSExitTuning();
	Tuning.Style = Style;
	const FVector Feet = Leaver.GetFeet();
	const FVector Heart = Boss ? Tuning.HeartOver(Boss->GetActorLocation() - FVector(0.0, 0.0, BSNetGuestWorldImpl::HalfHeight(*Boss))) : Feet - Leaver.GetActorForwardVector() * 1000.0;
	Leaver.ShowLeaving(FBSSurvivorExit::Plan(Tuning, Feet, Heart, 0.f, FBSExitArena()).Gone(Feet, Leaver.GetVelocity()));
}

void FBSNetGuestWorld::KillReplica(int32 Id, int32 Killer, EBSNetKill How)
{
	const FCopy* Copy = FindCopy(Id);
	AActor* Actor = Copy ? Copy->Actor.Get() : nullptr;
	if (FBSNetFoe* Leaver = BSNetExit::FromNet(How) != EBSExitStyle::None ? FBSNetFoe::Of(Actor) : nullptr)
	{
		ShowLeaver(Leaver->Body(), BSNetExit::FromNet(How));
		return;
	}
	const FPuppet* Mate = FindMate(Killer);
	if (Duel.IsValid() && FBSNetFoe::Of(Actor)) { Duel->NoteKill(Killer); }
	const UBSMatchHeroRig* Rig = Killer == Setup.MySlot ? Local.GetRig() : Mate ? Mate->Driver.GetRig() : nullptr;
	if (UBSHeroItemsComponent* Items = Rig && Actor ? Rig->GetItems() : nullptr) { Items->HearKill(*Actor, Copy->bLastByItem); }
	if (FBSNetReplicaBoss* Big = FBSNetReplicaBoss::Of(Actor))
	{
		Zones.Forget(Id);
		if (Big->Dangers) { Big->Dangers->Show(Zones.All(), Id, 0.f); }
		Big->ShowDeath();
	}
	else if (FBSNetFoe* Foe = FBSNetFoe::Of(Actor))
	{
		Foe->ShowDeath(How == EBSNetKill::Fuse, Killer > 0);
	}
}

void FBSNetGuestWorld::PlaceReplica(int32 Id, const FVector& Pos, double Yaw, const FVector& Vel)
{
	const FCopy* Copy = FindCopy(Id);
	ACharacter* Body = Copy ? Cast<ACharacter>(Copy->Actor.Get()) : nullptr;
	if (!Body || (Duel.IsValid() && Duel->KeepsLeaving(*Body)))
	{
		return;
	}
	const FVector At = BSNetSpace::ToCm(Pos) + FVector(0.0, 0.0, BSNetGuestWorldImpl::HalfHeight(*Body));
	Body->SetActorLocationAndRotation(At, FRotator(0.f, static_cast<float>(BSNetSpace::YawToDeg(Yaw)), 0.f), false, nullptr, ETeleportType::TeleportPhysics);
	Body->GetCharacterMovement()->Velocity = BSNetSpace::ToCm(Vel); // lue par l'animation
}

void FBSNetGuestWorld::UpdateReplica(int32 Id, float HpRatio, int32 State)
{
	const FCopy* Copy = FindCopy(Id);
	AActor* Actor = Copy ? Copy->Actor.Get() : nullptr;
	if (FBSNetReplicaBoss* Big = FBSNetReplicaBoss::Of(Actor))
	{
		Big->FollowHealth(HpRatio);
		Big->FollowBossPhase(State);
	}
	else if (FBSNetFoe* Foe = FBSNetFoe::Of(Actor))
	{
		Foe->FollowHealth(HpRatio);
		const FBSNetFoeState Now = FBSNetFoeState::Unpack(State);
		if (Now.Phase <= static_cast<int32>(EBSEnemyPhase::Dead)) { Foe->FollowPhase(static_cast<EBSEnemyPhase>(Now.Phase), Now.bLate); }
		Foe->FollowPlates(Now.LostPlates);
		Foe->FollowFlinch(Now.bFlinch);
	}
}

void FBSNetGuestWorld::MoveProp(const FBSNetPropState& State)
{
	const FCopy* Copy = FindCopy(State.Id);
	AActor* Actor = Copy ? Copy->Actor.Get() : nullptr;
	if (!Actor)
	{
		return;
	}
	if (ABSMatchMarker* Mark = Cast<ABSMatchMarker>(Actor))
	{
		// Un repère ne bouge pas : seule sa lumière change, portée par l'opacité (BSNetProps::MarkOpen)
		bool bWasRift = false;
		const bool bWasOpen = Mark->IsOpen(bWasRift);
		bool bOpen = false;
		bool bRift = false;
		if (BSNetProps::ReadMark(State.Alpha, bOpen, bRift) && (bOpen != bWasOpen || bRift != bWasRift)) { Mark->SetOpen(bOpen, bRift); }
		return;
	}
	if (ABSRecycleurCube* Cube = Cast<ABSRecycleurCube>(Actor))
	{
		if (Cube->IsBroken())
		{
			return;
		}
		if (!State.bVisible)
		{
			Cube->Break(true);
			return;
		}
	}
	const FRotator Turn = FRotationMatrix::MakeFromXZ(BSNetSpace::DirToUnreal(State.AxisX), BSNetSpace::DirToUnreal(State.AxisZ)).Rotator();
	Actor->SetActorLocationAndRotation(BSNetSpace::ToCm(State.Origin), Turn, false, nullptr, ETeleportType::TeleportPhysics);
}

// --- Héros ----------------------------------------------------------------------------------------------------------------

void FBSNetGuestWorld::PlaceHero(int32 Slot, const FVector& Pos, double Yaw, const FVector& Vel)
{
	FPuppet* Mate = FindMate(Slot);
	if (!Mate)
	{
		return;
	}
	Mate->Pos = Pos;
	Mate->Yaw = Yaw;
	Mate->bPlaced = true;
	Mate->Driver.SetPosition(Pos);
}

void FBSNetGuestWorld::PuppetFrame(int32 Slot, const FBSNetInputFrame& Frame)
{
	FPuppet* Mate = FindMate(Slot);
	if (!Mate)
	{
		return;
	}
	// Le kit joue ses coups avec ses vraies commandes ; la place, elle, reste celle de l'hôte
	Mate->Driver.Play(Frame);
	if (Mate->bPlaced) { Mate->Driver.SetPosition(Mate->Pos); }
}

void FBSNetGuestWorld::HeroAct(int32 Slot, EBSNetHeroAct Act, const FBSNetValue& Arg)
{
	FPuppet* Mate = FindMate(Slot);
	if (Act == EBSNetHeroAct::Breath)
	{
		const UBSMatchHeroRig* Saved = Slot == Setup.MySlot ? Local.GetRig() : Mate ? Mate->Driver.GetRig() : nullptr;
		if (UBSHeroItemsComponent* Items = Saved ? Saved->GetItems() : nullptr) { Items->Breathe(); }
		return;
	}
	if (Act == EBSNetHeroAct::Overflow)
	{
		if (Slot == Setup.MySlot) { Board.OverflowXp += FMath::Clamp(Arg.I, 0, 1000000); }
		return;
	}
	if (!Mate)
	{
		return; // les siennes viennent de ses objets (TakeCard)
	}
	UBSMatchHeroRig* Rig = Mate->Driver.GetRig();
	if (Act == EBSNetHeroAct::Pace)
	{
		int32 Index = 0;
		float Value = 1.f;
		if (!BSNetMotion::Unpack(Arg.I, FBSNetSlotState::MotionStats, Index, Value)) { return; }
		Mate->Paces[Index] = Value;
		Mate->Driver.SetMotion(Mate->Paces);
		return;
	}
	if (Act == EBSNetHeroAct::Item)
	{
		// Rang sur deux chiffres : l'image du monde répète la liste, chaque objet ne se pose qu'une fois
		const int32 Rank = FCString::Atoi(*Arg.T.Left(2));
		if (!Rig || Rank <= Mate->Items) { return; }
		Mate->Items = Rank;
		const FString Id = Arg.T.RightChop(2);
		const FBSProgressionData* Data = GetProgression();
		if (Id.StartsWith(TEXT("*"))) { Rig->TakeSpecial(Id.RightChop(1), Id); }
		else if (const FBSItemDef* Item = Data ? Data->Items.Find(Id) : nullptr) { Rig->TakeItem(*Item); }
		return;
	}
	if (Act != EBSNetHeroAct::Transform || Duel.IsValid()) { return; } // ses gestes arrivent par ses commandes (PuppetFrame) ; au Débordement, DuelEvent
	const FBSTransformationDef* Form = GetProgression() ? Forms.Find(Arg.T) : nullptr;
	ACharacter* Body = Mate->Body.Get();
	if (!Form || !Body || Mate->Forms.Contains(Arg.T)) { return; }
	Mate->Forms.Add(Arg.T);
	if (Rig) { Rig->TakeSpecial(Form->Special, Form->Source()); }
	UBSMatchAuraComponent::Gain(*Body, BSVfxMath::HexToLinear(Form->Color, FLinearColor(0.7f, 0.8f, 0.9f)), Form->Scale);
}

void FBSNetGuestWorld::FollowReturn(ACharacter& Body)
{
	UWorld* W = World.Get();
	constexpr float ShownS = 3.f;
	const FVector Feet = Body.GetActorLocation() - FVector(0.0, 0.0, BSNetGuestWorldImpl::HalfHeight(Body));
	if (ABSMatchMarker* Mark = W ? ABSMatchMarker::Drop(*W, EBSMatchMark::Return, Feet, Body.GetActorRotation().Yaw, ShownS) : nullptr)
	{
		Mark->AttachToActor(&Body, FAttachmentTransformRules::KeepWorldTransform);
	}
}

void FBSNetGuestWorld::UpdateHero(const FBSNetHeroState& State)
{
	const bool bMine = State.Slot == Setup.MySlot;
	FPuppet* Mate = bMine ? nullptr : FindMate(State.Slot);
	FBSNetHeroDriver* Driver = bMine ? &Local : (Mate ? &Mate->Driver : nullptr);
	if (!Driver || !Driver->IsReady() || Board.bEnded)
	{
		return;
	}
	const bool bWasDead = Driver->IsDead();
	Driver->FollowHost(State, bMine);
	if (bWasDead && !Driver->IsDead())
	{
		if (bMine && Predictor) { Predictor->Restart(); }
		if (ACharacter* Body = Duel.IsValid() ? nullptr : Driver->GetHero()) { FollowReturn(*Body); }
		if (UBSMatchFeed* Feed = bMine ? UBSMatchFeed::Of(World.Get()) : nullptr) { Feed->NotifyHeroReturn(); }
	}
	FBSNetMate& M = Board.Mate(State.Slot);
	M.Health = State.Hp;
	M.MaxHealth = State.HpMax;
	M.bDown = (State.Flags & FBSNetHeroState::Dead) != 0;
	const bool bWasAway = M.bAway;
	M.bAway = (State.Flags & FBSNetHeroState::Absent) != 0;
	if (Mate && M.bAway && !bWasAway) { Mate->Driver.Rest(); } // plus aucune commande ne vient : sa charge ne reste pas figée
}

void FBSNetGuestWorld::HeroLeft(int32 Slot)
{
	for (int32 I = 0; I < Puppets.Num(); ++I)
	{
		if (Puppets[I]->Slot == Slot)
		{
			DropMate(*Puppets[I]);
			Puppets.RemoveAt(I);
			break;
		}
	}
	Board.Mates.RemoveAll([Slot](const FBSNetMate& M) { return M.Slot == Slot; });
}

// --- Coups et événements --------------------------------------------------------------------------------------------------

void FBSNetGuestWorld::ShowHit(const FBSNetHit& Hit)
{
	if ((Hit.Flags & FBSNetHit::TargetHero) != 0)
	{
		if (Duel.IsValid() && Hit.Attacker > 0)
		{
			ShowDuelHit(Hit);
			return;
		}
		if (Counter && -Hit.Target == Setup.MySlot && Hit.Amount > 0) { Counter->NoteHurt(); }
		if (-Hit.Target == Setup.MySlot && Hit.Amount > 0) { ABSAaaWorld::HeroHurt(Local.GetHero(), (Hit.Flags & FBSNetHit::Soft) != 0); }
		if (-Hit.Target == Setup.MySlot && (Hit.Flags & FBSNetHit::Soft) == 0)
		{
			Board.HurtFrom = BSNetSpace::ToCm(Hit.Origin);
			Board.HurtAgeS = 0.f;
			if (ABSNetPvpGuestDirector* Lead = Duel.Get()) { Lead->HearHurt(Board.HurtFrom); }
			// Sans étourdissement (super-armure, Ténacité, coup léger), aucun accusé ne le racontera : il se dit ici
			UBSMatchHeroRig* Rig = Local.GetRig();
			if (Rig) { Rig->SoundHurt(FBSNetHurtTeller::ShareOf(Hit.Amount, Rig->GetMaxHealth())); }
			if (Rig && (Hit.Flags & FBSNetHit::Plain) != 0) { Rig->TellHurt(Board.HurtFrom, !Duel.IsValid()); }
		}
		else if ((Hit.Flags & FBSNetHit::Soft) == 0)
		{
			const FPuppet* Hurt = FindMate(-Hit.Target);
			const UBSMatchHeroRig* Theirs = Hurt && Hurt->Body.IsValid() ? Hurt->Driver.GetRig() : nullptr;
			if (Theirs) { BSNetMateFx::Hurt(*Theirs, Hit.Amount); }
		}
		return;
	}
	FCopy* Copy = FindCopy(Hit.Target);
	AActor* Target = Copy ? Copy->Actor.Get() : nullptr;
	if (!Target || Hit.Amount <= 0)
	{
		return;
	}
	const TArray<FString>& Tags = BSNetEvents::HitTags();
	Copy->bLastByItem = Tags.IsValidIndex(Hit.Tag) && Tags[Hit.Tag] == TEXT("item");
	if (Hit.Attacker == Setup.MySlot)
	{
		PlayOwnHit(*Target, Hit);
	}
	else
	{
		// Chaque joueur voit ses propres chiffres ; le corps, lui, accuse les coups de toute l'équipe
		const FPuppet* Mate = FindMate(Hit.Attacker);
		ACharacter* Body = Mate ? Mate->Body.Get() : nullptr;
		if (ABSEnemyBase* Foe = Cast<ABSEnemyBase>(Target)) { ABSAaaWorld::EnemyHit(Foe, BSNetSpace::ToCm(Hit.Origin), static_cast<float>(Hit.Amount), false, Body); }
		UBSMatchHeroRig* Rig = Mate ? Mate->Driver.GetRig() : nullptr;
		if (Body && Rig) { BSNetMateFx::Landed(*Body, *Rig, HitOf(*Body, *Target, Hit), (Hit.Flags & FBSNetHit::Heavy) != 0); }
	}
}

FBSMatchHit FBSNetGuestWorld::HitOf(const ACharacter& Hero, AActor& Target, const FBSNetHit& Hit)
{
	const TArray<FString>& Types = BSNetEvents::DamageTypes();
	const TArray<FString>& Tags = BSNetEvents::HitTags();
	const FString Tag = Tags.IsValidIndex(Hit.Tag) ? Tags[Hit.Tag] : Tags[0];
	FBSMatchHit Out;
	Out.Target = &Target;
	Out.Damage = Hit.Amount;
	Out.bCrit = (Hit.Flags & FBSNetHit::Crit) != 0;
	Out.bArea = (Hit.Flags & FBSNetHit::Area) != 0;
	Out.bEmpowered = (Hit.Flags & FBSNetHit::Empowered) != 0;
	Out.bItem = Tag == TEXT("item");
	Out.Tag = FName(*Tag);
	Out.DamageType = FName(Types.IsValidIndex(Hit.DamageType) ? *Types[Hit.DamageType] : TEXT("physique"));
	Out.Direction = (Target.GetActorLocation() - Hero.GetActorLocation()).GetSafeNormal2D();
	return Out;
}

void FBSNetGuestWorld::PlayOwnHit(AActor& Target, const FBSNetHit& Hit)
{
	ACharacter* Hero = Local.GetHero();
	UBSMatchHeroRig* Rig = Local.GetRig();
	if (!Hero || !Rig)
	{
		return;
	}
	const FBSMatchHit Landed = HitOf(*Hero, Target, Hit);
	if (!Landed.bItem && Foreseen.Confirm(Target.GetUniqueID(), Landed.Tag.ToString(), NowS()))
	{
		// Éclat, son et vibration sont partis au contact : il manque le chiffre, et le critique que l'hôte a tiré
		Rig->NoteDealt(Landed.Tag.ToString(), Hit.Amount);
		const UBSAudioSubsystem::FAside Aside(Hero, Rig->GetAsideDb());
		if (Landed.bCrit) { UBSAudioSubsystem::Cue(Hero, TEXT("hero.crit"), Target.GetActorLocation(), HeroId); }
		ShowOwnNumber(Target, Hit);
		return;
	}
	if (ABSEnemyBase* Foe = Cast<ABSEnemyBase>(&Target)) { ABSAaaWorld::EnemyHit(Foe, Hero->GetActorLocation(), static_cast<float>(Hit.Amount), false); }
	BSNetMateFx::Landed(*Hero, *Rig, Landed, (Hit.Flags & FBSNetHit::Heavy) != 0);
}

void FBSNetGuestWorld::ShowOwnNumber(const AActor& Target, const FBSNetHit& Hit) const
{
	const ACharacter* Hero = Local.GetHero();
	UWorld* W = World.Get();
	if (!Hero || !W)
	{
		return;
	}
	const bool bCrit = (Hit.Flags & FBSNetHit::Crit) != 0;
	const TArray<FString>& Types = BSNetEvents::DamageTypes();
	const FName Type(Types.IsValidIndex(Hit.DamageType) ? *Types[Hit.DamageType] : TEXT("physique"));
	constexpr float ParrySeenS = 0.4f; // le bouclier a répondu au contact, la confirmation arrive après
	if (Hero->FindComponentByClass<UBSHeroCombatComponent>())
	{
		for (TActorIterator<ABSCombatFx> It(W); It; ++It) { It->ShowNumber(Target, Hit.Amount, bCrit, Type, ParrySeenS); return; }
		return;
	}
	for (TActorIterator<ABSMatchFx> It(W); It; ++It) { It->ShowNumber(Target, Hit.Amount, bCrit, Type, ParrySeenS); return; }
}

double FBSNetGuestWorld::NowS() const
{
	return World.IsValid() ? World->GetTimeSeconds() : 0.0;
}

void FBSNetGuestWorld::MatchEvent(const FBSNetEvent& Event, bool bLive)
{
	switch (Event.Type)
	{
	case EBSNetEvent::Status: ApplyStatus(Event); return;
	case EBSNetEvent::Boss: ApplyBossState(Event); return;
	case EBSNetEvent::Fx: ApplyFx(Event); return;
	case EBSNetEvent::Downs: ApplyDowns(Event); return;
	case EBSNetEvent::Pvp:
	case EBSNetEvent::PvpEvent: DuelEvent(Event, bLive); return;
	case EBSNetEvent::Team:
		for (int32 I = 0; I + 2 < Event.Fields.Num(); I += 3)
		{
			if (Board.FindMate(Event.IntAt(I)))
			{
				FBSNetMate& M = Board.Mate(Event.IntAt(I));
				const int32 Gained = Event.IntAt(I + 1) - M.Level;
				// Les siens se fêtent à la réception de son état (OnSlotState) ; un premier niveau connu n'est pas un gain
				if (bLive && M.Level > 0 && Gained > 0 && M.Slot != Setup.MySlot && !Board.bEnded) { ABSAaaWorld::LevelUp(GetHeroOf(M.Slot), Gained); }
				M.Level = Event.IntAt(I + 1);
				M.Offers = Event.IntAt(I + 2);
			}
		}
		return;
	case EBSNetEvent::Places:
		if (!Board.bEnded) { BSNetPlaces::FromEvent(Event, Board.Places); }
		return;
	case EBSNetEvent::Match:
	{
		const FString Kind = Event.TextAt(0);
		if (bLive && Kind == TEXT("sound"))
		{
			PlayTeamSound(Event);
			return;
		}
		if (Kind == TEXT("mue"))
		{
			// Pièges laissés par les boss : l'hôte porte les coups, ce poste montre les mêmes au même moment
			UWorld* W = Board.bEnded ? nullptr : World.Get();
			if (ABSArenaShift* Traps = W ? ABSArenaShift::Ensure(*W, BSNetSpace::ToCm(Event.VecAt(4)), false, Setup.Options.Map) : nullptr)
			{
				Traps->Take(Event.TextAt(1), Event.FlagAt(2), Event.NumAt(3));
			}
			return;
		}
		if (!bLive || (Kind != TEXT("announced") && Kind != TEXT("rift_announced") && Kind != TEXT("rift_wave")))
		{
			return;
		}
		FBSNetToast Toast;
		Toast.Title = Event.TextAt(1);
		Toast.Sub = Event.TextAt(2);
		if (Kind == TEXT("announced"))
		{
			const FBSNetWhisper To = FBSNetWhisper::From(Event.TextAt(4));
			if (!To.IsFor(Setup.MySlot))
			{
				return;
			}
			Toast.bSmall = !To.bBig;
			Toast.Kind = static_cast<EBSAnnounce>(To.Rank);
			PlayWhisper(To.Cue);
			Toast.Color = FLinearColor::FromSRGBColor(FColor::FromHex(Event.TextAt(3)));
			Toast.LifeS = FMath::Clamp(Event.NumAt(5), 0.5f, 10.f);
		}
		else
		{
			Toast.Color = FLinearColor(0.42f, 0.13f, 1.f);
		}
		AddToast(Toast);
		return;
	}
	default:
		return;
	}
}

void FBSNetGuestWorld::ApplyStatus(const FBSNetEvent& E)
{
	FBSNetStatus S;
	if (Board.bEnded || !FBSNetStatus::FromEvent(E, S) || S.Phase < 0 || S.Phase > static_cast<int32>(EBSMatchPhase::Defeat))
	{
		return;
	}
	const EBSMatchPhase Next = static_cast<EBSMatchPhase>(S.Phase);
	const bool bMoved = Next != Board.Phase || S.Wave != Board.Wave;
	Board.Phase = Next;
	Board.Wave = S.Wave;
	Board.FinalWave = S.FinalWave;
	if (S.Streak != Board.Streak || S.Kills != Board.Kills) { Board.StreakS = S.Streak > 0 && Board.bStatusSeen ? BSMatchRules::StreakGap : 0.f; }
	Board.bStatusSeen = true;
	Board.Kills = S.Kills;
	Board.Streak = S.Streak;
	Board.Countdown = S.Countdown > 0 ? static_cast<float>(S.Countdown) : -1.f;
	Board.bFinalBoss = S.bFinalBoss;
	Board.bBossNext = S.bBossNext;
	Board.Alive = S.Alive;
	Board.WaveLeft = S.WaveLeft;
	Board.Special = S.Special;
	// Elle court seule entre deux états ; un écart visible (partie figée pendant une coupure) se rattrape d'un coup
	if (FMath::Abs(Board.PlayedS - static_cast<float>(S.Clock)) > BSNetGuestWorldImpl::ClockSlackS) { Board.PlayedS = static_cast<float>(S.Clock); }
	Board.Escort = S.Escort;
	Board.bEscorted = S.bEscorted;
	// La fin de partie arrive avec son bilan (OnEnded) : c'est lui qui l'annonce
	if (bMoved && Next != EBSMatchPhase::Victory && Next != EBSMatchPhase::Defeat)
	{
		if (UBSMatchFeed* Feed = UBSMatchFeed::Of(World.Get())) { Feed->SetPhase(Next, Board.Wave); }
	}
}

void FBSNetGuestWorld::ApplyBossState(const FBSNetEvent& E)
{
	const FCopy* Copy = FindCopy(E.IntAt(0));
	FBSNetReplicaBoss* Big = FBSNetReplicaBoss::Of(Copy ? Copy->Actor.Get() : nullptr);
	if (Big && E.IntAt(1) >= 0 && E.IntAt(1) <= static_cast<int32>(EBSBossState::Dead))
	{
		Big->FollowState(static_cast<EBSBossState>(E.IntAt(1)), FName(*E.TextAt(2)), E.NumAt(3));
	}
}

void FBSNetGuestWorld::ApplyFx(const FBSNetEvent& E)
{
	FBSNetFissure Crack;
	if (FBSNetFissure::FromEvent(E, Crack))
	{
		const FCopy* Copy = FindCopy(Crack.Foe);
		if (FBSNetFoe* Foe = FBSNetFoe::Of(Copy ? Copy->Actor.Get() : nullptr)) { Foe->ShowFissure(Crack); }
		return;
	}
	FBSNetFoeMark Told;
	if (FBSNetFoeMark::FromEvent(E, Told))
	{
		const FCopy* Copy = FindCopy(Told.Foe);
		const FCopy* Second = FindCopy(Told.Other);
		ABSEnemyBase* Foe = Cast<ABSEnemyBase>(Copy ? Copy->Actor.Get() : nullptr);
		const FVector From = BSNetSpace::ToCm(Told.Origin), Span = BSNetSpace::ToCm(Told.Span);
		if (Told.What == FBSNetFoeMark::Echo)
		{
			FBSEliteEchoSpec Cut;
			Cut.Zone = FBSAttackZone::Strip(From, Span, 0.f, static_cast<float>(Span.Size()), Told.Width * 50.f);
			Cut.WarnS = Told.WarnS;
			Cut.Damage = 0.f; // l'hôte seul blesse
			ABSEliteEcho::Leave(World.Get(), Cut, Foe);
		}
		else if (Told.What == FBSNetFoeMark::Strike || Told.What == FBSNetFoeMark::Gauge)
		{
			ABSBestiaryFoe* Odd = Cast<ABSBestiaryFoe>(Foe);
			if (Odd && Told.What == FBSNetFoeMark::Strike && Told.Other < static_cast<int32>(EBSBestiaryAttack::KindCount)) { Odd->FollowAttack(static_cast<EBSBestiaryAttack>(Told.Other), From, Span, Told.WarnS); }
			else if (Odd && Told.What == FBSNetFoeMark::Gauge) { Odd->FollowGauge(Told.Other, From, Told.WarnS); }
		}
		else if (Foe && Told.What == FBSNetFoeMark::Wire) { Foe->TieWire(Cast<ABSEnemyBase>(Second ? Second->Actor.Get() : nullptr)); }
		else if (Foe) { UBSEliteComponent::ShowSwap(*Foe, From, From + Span); }
		return;
	}
	FBSNetShock Wave;
	if (FBSNetShock::FromEvent(E, Wave))
	{
		const ABSBossBase* Big = GetBoss();
		if (!Big)
		{
			return;
		}
		if (Wave.bEnd)
		{
			ABSVfxWorld::ShockwaveEnd(Big, Wave.Id);
			return;
		}
		// Reprise en route : elle repart du rayon déjà atteint
		const float Done = Wave.DurationS > 0.f ? FMath::Clamp(Wave.AgeS / Wave.DurationS, 0.f, 0.99f) : 0.f;
		ABSVfxWorld::Shockwave(Big, Wave.Id, BSNetSpace::ToCm(Wave.Center), FMath::Lerp(Wave.R0, Wave.R1, Done) * 100.f, Wave.R1 * 100.f,
			Wave.DurationS * (1.f - Done), Wave.Width * 100.f, Wave.Crest * 100.f);
		return;
	}
	FBSNetStrike Strike;
	if (FBSNetStrike::FromEvent(E, Strike))
	{
		const FCopy* Copy = FindCopy(Strike.Boss);
		if (const ABSBossBase* Big = Cast<ABSBossBase>(Copy ? Copy->Actor.Get() : nullptr)) { BSNetBossStrikes::Replay(*Big, Strike); }
		return;
	}
	FBSNetStagger Gauge;
	if (FBSNetStagger::FromEvent(E, Gauge))
	{
		const FCopy* Copy = FindCopy(Gauge.Boss);
		if (FBSNetReplicaBoss* Big = FBSNetReplicaBoss::Of(Copy ? Copy->Actor.Get() : nullptr)) { Big->FollowStagger(Gauge.Share); }
		return;
	}
	Zones.Apply(E);
}

void FBSNetGuestWorld::ApplyDowns(const FBSNetEvent& E)
{
	for (FBSNetMate& M : Board.Mates)
	{
		M.Seconds = -1.f;
		M.Revive = 0.f;
	}
	for (int32 I = 0; I + 4 < E.Fields.Num(); I += 5)
	{
		if (Board.FindMate(E.IntAt(I)))
		{
			FBSNetMate& M = Board.Mate(E.IntAt(I));
			M.Seconds = E.NumAt(I + 1);
			M.Revive = E.NumAt(I + 2);
			M.Foe = UTF8_TO_TCHAR(FBSNetCareer::NameOf(E.IntAt(I + 4)).c_str());
		}
	}
}
