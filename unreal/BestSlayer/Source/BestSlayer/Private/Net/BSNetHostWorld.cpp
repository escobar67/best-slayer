#include "Net/BSNetHostWorld.h"

#include "Match/BSArenaShiftStage.h"
#include "Net/BSNetMateFx.h"

#include "Arena/BSArenaStage.h"
#include "Audio/BSAudioSubsystem.h"
#include "BestSlayer.h"
#include "Bosses/BSBossBase.h"
#include "Bosses/BSBossObserver.h"
#include "Bosses/BSCrapaudEgg.h"
#include "Bosses/BSRecycleurProps.h"
#include "Core/BSHearth.h"
#include "Core/BSProfileSubsystem.h"
#include "Core/BSSaveJson.h"
#include "Combat/BSHittable.h"
#include "Combat/BSHeroCombatComponent.h"
#include "Components/CapsuleComponent.h"
#include "Data/BSGameDataTypes.h"
#include "Enemies/BSEnemyBase.h"
#include "Enemies/BSEnemyCues.h"
#include "Enemies/BSEnemyProjectile.h"
#include "Enemies/Elites/BSEliteComponent.h"
#include "Enemies/Elites/BSEliteZone.h"
#include "Engine/World.h"
#include "EngineUtils.h"
#include "GameFramework/Character.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "GameFramework/PlayerController.h"
#include "Hero/Common/BSFlatJsonLoader.h"
#include "Hero/Common/BSHeroDuelState.h"
#include "Match/BSMatchAura.h"
#include "Hub/BSForgeSubsystem.h"
#include "Match/BSMatchDirector.h"
#include "Match/BSMatchHeroes.h"
#include "Match/BSMatchHeroRig.h"
#include "Match/BSMatchMarker.h"
#include "Match/BSMatchRun.h"
#include "Match/BSMatchPlay.h"
#include "Net/BSNetBossDangers.h"
#include "Net/BSNetBossStrikes.h"
#include "Net/BSNetCareer.h"
#include "Net/BSNetMotion.h"
#include "Net/BSNetPvpMirror.h"
#include "Net/BSNetReplicator.h"
#include "Net/BSNetSounds.h"
#include "Net/BSNetFixedZone.h"
#include "Net/BSNetOverlayWidget.h"
#include "Net/BSNetSpace.h"
#include "Net/BSNetTomb.h"
#include "Presentation/BSBossStage.h"
#include "Progression/BSGroundPickup.h"
#include "Progression/BSProgressionSubsystem.h"
#include "PvP/BSPvpDirector.h"
#include "UI/BSCombatHud.h"
#include "UI/BSOfferScreenWidget.h"
#include "Vfx/BSVfxTypes.h"
#include "Vfx/BSVfxWorld.h"
#include "Waves/BSWaveWorld.h"

namespace BSNetHostWorldImpl
{
	/** Ce qui change sur un héros : transformation et objet en texte, vitesse en entier. */
	inline FBSNetEvent HeroEvent(int32 Slot, EBSNetHeroAct Act, const FString& Text, int32 Number)
	{
		FBSNetEvent E(EBSNetEvent::Hero);
		E.Int(Slot).Int(static_cast<int32>(Act));
		if (Text.IsEmpty()) { E.Int(Number); } else { E.Text(Text); }
		return E;
	}

	/** Descriptions gardées pour un invité qui revient : rafraîchies à ce rythme. */
	constexpr int64 RefreshEvery = 15;
	/** Un coup d'au moins ceci (PV) se montre ; en dessous, c'est l'arrondi d'un soin ou d'une régénération. */
	constexpr float HurtShown = 0.5f;
	/** Paliers de progression d'une stèle montrés aux invités. */
	constexpr int32 TombSteps = 20;
	/** Durée annoncée d'une orbe : l'hôte dit lui-même quand elle disparaît. */
	constexpr double ShotLifeS = 30.0;
	constexpr double WindupReadShare = 0.05;
	/** Un étal ou une invite ne se relit que dix fois par seconde. */
	constexpr int64 ShopEvery = 6;
	/** Durées des petits messages et des répliques de boss, celles de l'écran de l'hôte (s). */
	constexpr float SmallSayS = 2.8f;
	constexpr float HabitSayS = 3.f;
	/** Cuivre des répliques de boss (BSMatchDirector). */
	const FLinearColor HabitColor = FLinearColor(FColor(200, 145, 90));

	FBSNetEvent Create(EBSNetEvent Type) { return FBSNetEvent(Type).Int(0); }

	/** Hauteur des pieds (cm). */
	double FeetZ(const ACharacter& Body)
	{
		return Body.GetActorLocation().Z - static_cast<double>(Body.GetCapsuleComponent()->GetScaledCapsuleHalfHeight());
	}

	/** From : d'où vient le coup, pour la garde. */
	FBSNetHeroNow HeroNow(const UBSMatchHeroRig& Rig, const ACharacter& Body, const FVector& From)
	{
		FBSHeroDuelState State;
		FBSNetHeroNow Now;
		Now.bEvading = Rig.DescribeDuel(From, State) && (State.bDodging || State.bGuarding);
		Now.FeetZ = FeetZ(Body);
		return Now;
	}

	FVector FeetNet(const ACharacter& Body)
	{
		return BSNetSpace::ToNet(Body.GetActorLocation() - FVector(0.0, 0.0, Body.GetCapsuleComponent()->GetScaledCapsuleHalfHeight()));
	}

	double YawNet(const AActor& Actor) { return BSNetSpace::YawToRad(Actor.GetActorRotation().Yaw); }

	FString RefusalCode(EBSOfferRefusal Refusal)
	{
		switch (Refusal)
		{
		case EBSOfferRefusal::None: return FString();
		case EBSOfferRefusal::Maxed: return FString(TEXT("maxed"));
		case EBSOfferRefusal::NoRerolls: return FString(TEXT("no_rerolls"));
		case EBSOfferRefusal::MatchOver: return FString(TEXT("match_over"));
		case EBSOfferRefusal::NoHero: return FString(TEXT("no_hero"));
		default: return FString(TEXT("stale"));
		}
	}

	bool StatsDiffer(const TArray<FBSItemStat>& A, const TArray<FBSItemStat>& B)
	{
		if (A.Num() != B.Num()) { return true; }
		for (int32 I = 0; I < A.Num(); ++I)
		{
			if (A[I].Key != B[I].Key || !FMath::IsNearlyEqual(A[I].Value, B[I].Value, 1.0e-6)) { return true; }
		}
		return false;
	}

	/** Indice dans une petite liste de noms, 0 si le nom manque. */
	int32 IndexOf(const TArray<FString>& Names, const FString& Name) { return FMath::Max(Names.IndexOfByKey(Name), 0); }

	int32 PhaseOf(const FBSMatchState& State)
	{
		switch (State.GetStage())
		{
		case EBSMatchStage::Wave: return static_cast<int32>(EBSMatchPhase::Wave);
		case EBSMatchStage::Break: return static_cast<int32>(EBSMatchPhase::Break);
		case EBSMatchStage::Boss: return static_cast<int32>(EBSMatchPhase::Boss);
		case EBSMatchStage::Over:
			return static_cast<int32>(State.GetOutcome() == EBSMatchOutcome::Victory ? EBSMatchPhase::Victory : EBSMatchPhase::Defeat);
		default: return static_cast<int32>(EBSMatchPhase::Prep);
		}
	}
}

FBSNetHostWorld::FBSNetHostWorld(IBSNetHostHooks& InHooks) : Hooks(InHooks)
{
}

FBSNetHostWorld::~FBSNetHostWorld()
{
	Detach();
}

FBSNetHostWorld::FSeat* FBSNetHostWorld::FindSeat(int32 Slot)
{
	for (const TUniquePtr<FSeat>& S : Seats)
	{
		if (S->Slot == Slot) { return S.Get(); }
	}
	return nullptr;
}

const FBSNetHostWorld::FSeat* FBSNetHostWorld::FindSeat(int32 Slot) const
{
	return const_cast<FBSNetHostWorld*>(this)->FindSeat(Slot);
}

UBSProgressionSubsystem* FBSNetHostWorld::Progress() const
{
	const UWorld* W = World.Get();
	UBSProgressionSubsystem* P = W ? W->GetSubsystem<UBSProgressionSubsystem>() : nullptr;
	return P && P->IsRunning() ? P : nullptr;
}

// --- Entrée et sortie -------------------------------------------------------------------------------------------------

bool FBSNetHostWorld::Attach(UWorld& InWorld, const FBSNetSetup& InSetup)
{
	Detach();
	Setup = InSetup;
	if (!(Setup.Options.IsPvp() ? JoinDuel(InWorld) : JoinMatch(InWorld))) { return false; }
	ListenWorld(InWorld);
	return true;
}

void FBSNetHostWorld::ListenLoot()
{
	UBSProgressionSubsystem* P = Progress();
	if (!P) { return; }
	ItemHandle = P->OnItemTaken.AddLambda([this](int32 Slot, const FBSItemDef& Item) { HandleItem(Slot, Item); });
	GainHandle = P->OnResourceGained.AddLambda([this](int32 Slot, const TArray<FBSResourceAmount>&, int32 OverflowXp)
	{
		if (FSeat* Full = Slot != LocalSlot && OverflowXp > 0 ? FindSeat(Slot) : nullptr) { Full->OverflowXp += OverflowXp; }
	});
}

bool FBSNetHostWorld::JoinMatch(UWorld& InWorld)
{
	ABSMatchDirector* Found = nullptr;
	for (TActorIterator<ABSMatchDirector> It(&InWorld); It; ++It)
	{
		Found = *It;
	}
	UBSMatchHeroRig* Local = Found ? Found->GetRig() : nullptr;
	ACharacter* LocalBody = Local ? Cast<ACharacter>(Local->GetOwner()) : nullptr;
	if (!Found || !Found->IsRunning() || !LocalBody)
	{
		return false;
	}
	World = &InWorld;
	Director = Found;
	bAttached = true;
	bDropsTold = false;
	LoadLoot();

	TUniquePtr<FSeat> Host = MakeUnique<FSeat>();
	Host->Slot = LocalSlot;
	Host->HeroId = Local->HeroId.ToString();
	Host->Body = LocalBody;
	Host->Driver.Watch(*LocalBody);
	Subscribe(*Host);
	Local->TakeCommands(); // ce qu'il a fait avant la partie ne regarde personne
	Seats.Add(MoveTemp(Host));

	ListenLoot();
	for (const FBSNetPlayer& Player : Setup.Players)
	{
		if (Player.Slot != LocalSlot && !SeatGuest(InWorld, Player))
		{
			UE_LOG(LogBestSlayer, Error, TEXT("Réseau : héros « %s » du joueur %d non créé"), *Player.HeroId, Player.Slot);
		}
	}
	BSNetMateFx::KeepEars(*LocalBody);
	Found->ReadAllies = [this](FBSMatchWorldInput& Out) { ListGuests(Out); };
	AllyHandle = Found->OnAllyEvent.AddLambda([this](const FBSMatchEvent& Event) { HandleAlly(Event); });
	Found->RigOfAlly = [this](int32 Slot) -> UBSMatchHeroRig*
	{
		const FSeat* S = Slot != LocalSlot ? FindSeat(Slot) : nullptr;
		return S ? S->Driver.GetRig() : nullptr;
	};
	if (UBSMatchFeed* Feed = UBSMatchFeed::Of(World.Get())) { Feed->Team.Count = [this]() { return TeamNow(); }; }
	Found->AlliesKnowBoss = [this](const FString& BossId)
	{
		const int32 Bit = FBSNetCareer::MaskOf({BossId});
		for (const FBSNetPlayer& Player : Setup.Players)
		{
			if (Player.Slot != LocalSlot && !Player.bBot && (Player.SeenBosses & Bit) == 0) { return false; }
		}
		return Bit != 0;
	};
	Found->SlotOfAlly = [this](const AActor* Actor) { return SlotOf(Actor); };
	SayHandle = Found->OnAllySay.AddLambda([this](int32 Slot, const FString& Title, const FString& Sub, const FLinearColor& Color, const FString& Cue)
	{
		FBSNetWhisper To;
		To.Slot = Slot;
		To.bBig = false;
		To.Cue = Cue;
		Whisper(To, Title, Sub, Color, BSNetHostWorldImpl::SmallSayS);
	});
	BossRewardHandle = Found->OnBossReward.AddLambda([this](const FString& MinRarity)
	{
		// La partie sert chaque joueur présent. Un joueur coupé à cet instant a contribué au combat : la sienne l'attend à son retour
		UBSProgressionSubsystem* Gifts = Progress();
		for (const TUniquePtr<FSeat>& S : Seats)
		{
			if (Gifts && S->bAbsent) { Gifts->OpenReward(S->Slot, MinRarity); }
		}
	});
	SoundHandle = Found->OnTeamSound.AddLambda([this](const FString& Name, bool bEvent, const FVector& At, bool bPlaced, float Shake)
	{
		if (!Session || !Session->World()) { return; }
		FBSNetSound Heard;
		Heard.Name = Name;
		Heard.Flags = (bEvent ? FBSNetSound::Event : 0) | (bPlaced ? FBSNetSound::Placed : 0);
		if (bPlaced) { Heard.At = BSNetSpace::ToNet(At); }
		Heard.Shake = FMath::Clamp(Shake, 0.f, 1.f);
		Session->World()->Push(Heard.ToEvent());
	});
	FinaleHandle = Found->OnWaveFinale.AddLambda([this](int32 Slot, const FVector& Feet)
	{
		if (!Session || !Session->World()) { return; }
		const FSeat* Mine = FindSeat(FBSNetSlots::HostSlot);
		const ABSMatchDirector* D = Director.Get();
		// Seul en ligne, il a gardé l'arrêt sur image du solo (UBSNetSubsystem::KeepWorldRunning) : pas les deux
		const bool bShared = Session->GetSlots().Guests().Num() > 0;
		if (bShared && Slot == FBSNetSlots::HostSlot && Mine && Mine->Body.IsValid() && D) { BSNetMateFx::HoldPose(*Mine->Body.Get(), D->GetFinale().StopMs); }
		FBSNetSound Heard;
		Heard.Name = TEXT("wall_slam");
		Heard.Who = FString::FromInt(Slot);
		Heard.Flags = FBSNetSound::Event | FBSNetSound::Placed | FBSNetSound::Finale;
		Heard.At = BSNetSpace::ToNet(Feet);
		Session->World()->Push(Heard.ToEvent());
	});
	if (UBSBossObserver* Habits = UBSBossObserver::Of(Found))
	{
		HabitHandle = Habits->OnHabitAnnounced.AddLambda([this](int32 Slot, const FString& BossName, const FString& Line)
		{
			if (Slot == LocalSlot) { return; } // le directeur le dit lui-même
			FBSNetWhisper To;
			To.Slot = Slot;
			To.Cue = FString(TEXT("boss.vocal"));
			To.Rank = static_cast<int32>(EBSAnnounce::Line);
			Whisper(To, BossName, Line, BSNetHostWorldImpl::HabitColor, BSNetHostWorldImpl::HabitSayS);
		});
	}
	return true;
}

void FBSNetHostWorld::ListenWorld(UWorld& InWorld)
{
	TArray<FString> FeelErrors;
	FBSFlatJson Feel;
	if (BSFlatJsonLoader::LoadDataFile(TEXT("feedback.json"), Feel, FeelErrors)) { HeavyTags = Feel.Texts(TEXT("impact.heavy_tags")); }
	if (UBSAudioSubsystem* Audio = InWorld.GetSubsystem<UBSAudioSubsystem>())
	{
		BossCueHandle = Audio->OnBossCue.AddLambda([this](const FString& Name, const FVector& At, const FString& Who)
		{
			if (!Session || !Session->World() || !World.IsValid()) { return; }
			// Un nouvel appel en pleine attaque (charge enchaînée) : l'état du boss ne change pas, sa copie resterait muette
			bool bAgain = false;
			if (Name == TEXT("boss.windup"))
			{
				for (TActorIterator<ABSBossBase> It(World.Get()); It && !bAgain; ++It)
				{
					bAgain = It->BossId.ToString() == Who && It->GetBossState() == EBSBossState::Active;
				}
			}
			if (!bAgain && !BSNetSounds::IsBossAlert(Name)) { return; }
			FBSNetSound Heard;
			Heard.Name = Name;
			Heard.Who = Who;
			Heard.Flags = FBSNetSound::Placed | FBSNetSound::Boss;
			Heard.At = BSNetSpace::ToNet(At);
			Session->World()->Push(Heard.ToEvent());
		});
	}

	for (TActorIterator<AActor> It(&InWorld); It; ++It)
	{
		Arrivals.Add(*It);
	}
	SpawnHandle = InWorld.AddOnActorSpawnedHandler(FOnActorSpawned::FDelegate::CreateLambda([this](AActor* Actor) { HandleSpawned(Actor); }));
	CueHandle = BSEnemyCues::OnCue().AddLambda([this](const FBSEnemyCue& Cue) { HandleCue(Cue); });
	StrikeHandle = BSNetBossStrikes::OnStrike().AddLambda([this](const BSNetBossStrikes::FStrike& Strike)
	{
		// Le délégué est commun à tous les mondes
		if (!Session || !Session->World() || Strike.Boss->GetWorld() != World.Get()) { return; }
		if (const int32 Id = IdOf(Strike.Boss)) { Session->World()->Push(BSNetBossStrikes::ToNet(Strike, Id).ToEvent()); }
	});
}

void FBSNetHostWorld::LoadLoot()
{
	TArray<FString> Errors;
	FBSFlatJson Items, Forge, Stats;
	bLootReady = BSFlatJsonLoader::LoadDataFile(TEXT("loot_items.json"), Items, Errors) && BSFlatJsonLoader::LoadDataFile(TEXT("forge.json"), Forge, Errors)
		&& BSFlatJsonLoader::LoadDataFile(TEXT("stats.json"), Stats, Errors) && LootModel.Load(Items, Forge, Stats, Errors);
	Forms = FBSTransformations();
	if (bLootReady) { Forms.Load(Items, Errors); }
	for (const FString& Error : Errors)
	{
		UE_LOG(LogBestSlayer, Error, TEXT("Réseau, objets des invités : %s"), *Error);
	}
}

bool FBSNetHostWorld::SeatGuest(UWorld& InWorld, const FBSNetPlayer& Player)
{
	UClass* Class = BSMatchHeroes::ClassFor(Player.HeroId);
	FSeat* Host = FindSeat(LocalSlot);
	const ACharacter* Beside = Host ? Host->Body.Get() : nullptr;
	if (!Class || !Beside)
	{
		return false;
	}
	// Épaule contre épaule avec l'hôte : à droite, à gauche, puis derrière
	const FRotator Look(0.f, Beside->GetActorRotation().Yaw, 0.f);
	const FVector Side = Look.RotateVector(Player.Slot == 2 ? FVector(0.0, 160.0, 0.0) : (Player.Slot == 3 ? FVector(0.0, -160.0, 0.0) : FVector(-160.0, 0.0, 0.0)));
	const FTransform At(Look, Beside->GetActorLocation() + Side + FVector(0.0, 0.0, 2.0));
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
	TUniquePtr<FSeat> Seat = MakeUnique<FSeat>();
	Seat->Slot = Player.Slot;
	Seat->bRemote = true;
	Seat->HeroId = Player.HeroId;
	Seat->Body = Body;
	Seat->Holder = Holder;
	if (!Seat->Driver.Take(*Body))
	{
		Body->Destroy();
		if (Holder) { Holder->Destroy(); }
		return false;
	}
	Seat->Last.Yaw = BSNetSpace::YawToRad(Look.Yaw);
	if (UBSProgressionSubsystem* P = Progress())
	{
		P->RegisterHero(Player.Slot, Body, Player.HeroId);
		if (UBSProfileSubsystem* Rules = Player.Promise > 0 && P->GetRun() ? UBSProfileSubsystem::Get() : nullptr)
		{
			P->GetRun()->Promise(Player.Slot, BSSaveJson::FromUtf8(BSHearth::PromiseAt(Player.Promise, Rules->GetStore().HearthData())));
		}
		if (bLootReady && P->GetRun())
		{
			Seat->Loot = LootModel;
			Seat->Loot.Begin(*P->GetRun(), Player.HeroId);
		}
	}
	Subscribe(*Seat);
	if (UBSMatchHeroRig* Rig = Seat->Driver.GetRig(); Rig && Session) { BSNetMateFx::Follow(*Body, *Rig, Session->GetConfig()); }
	Seats.Add(MoveTemp(Seat));
	return true;
}

void FBSNetHostWorld::Subscribe(FSeat& Seat)
{
	UBSMatchHeroRig* Rig = Seat.Driver.GetRig();
	if (!Rig)
	{
		return;
	}
	const int32 Slot = Seat.Slot;
	Seat.HitHandle = Rig->OnHit.AddLambda([this, Slot](const FBSMatchHit& Hit)
	{
		NoteHit(Slot, Hit);
	});
	Seat.HurtHandle = Rig->OnHurt.AddLambda([this, Slot](const FVector& From)
	{
		if (FSeat* S = FindSeat(Slot)) { NoteStruck(*S, From); }
	});
	if (Seat.bRemote)
	{
		Rig->HoldHit = [this, Slot](const FBSEnemyHitPacket& Packet) { return HoldHit(Slot, Packet); };
		if (Setup.Options.IsPvp()) { return; } // le boss commun n'apprend de personne
		// Les boss apprennent aussi de ses esquives, comme de celles de l'hôte
		if (UBSBossObserver* Habits = UBSBossObserver::Of(Seat.Body.Get())) { Habits->RegisterHero(Slot, Seat.Body.Get()); }
		Seat.DodgeHandle = Rig->OnDodge.AddLambda([this, Slot](const FVector2D& Move)
		{
			UBSBossObserver* Habits = World.IsValid() ? World->GetSubsystem<UBSBossObserver>() : nullptr;
			if (Habits && Director.IsValid() && !Director->IsOver()) { Habits->RecordDodge(Slot, Move); }
		});
	}
}

void FBSNetHostWorld::NoteStruck(FSeat& Seat, const FVector& From)
{
	const UBSMatchHeroRig* Rig = Seat.Driver.GetRig();
	Seat.HurtFrom = From;
	const bool bStaggered = Rig && Rig->WasStaggered();
	Seat.Hurt.Strike(bStaggered);
	if (bStaggered) { Seat.Driver.RestartStagger(); }
}

void FBSNetHostWorld::Unsubscribe(FSeat& Seat)
{
	if (UBSMatchHeroRig* Rig = Seat.Driver.GetRig())
	{
		Rig->OnHit.Remove(Seat.HitHandle);
		Rig->OnHurt.Remove(Seat.HurtHandle);
		Rig->OnDodge.Remove(Seat.DodgeHandle);
		if (Seat.bRemote) { Rig->HoldHit = nullptr; }
	}
}

void FBSNetHostWorld::Detach(bool bKeepAllies)
{
	if (!bAttached)
	{
		return;
	}
	bAttached = false;
	BSEnemyCues::OnCue().Remove(CueHandle);
	BSNetBossStrikes::OnStrike().Remove(StrikeHandle);
	if (UBSMatchFeed* Feed = UBSMatchFeed::Of(World.Get())) { Feed->Team.Count = nullptr; }
	if (ABSMatchDirector* D = Director.Get())
	{
		D->ReadAllies = nullptr;
		D->AlliesKnowBoss = nullptr;
		D->OnAllyEvent.Remove(AllyHandle);
		D->OnAllySay.Remove(SayHandle);
		D->OnTeamSound.Remove(SoundHandle);
		D->OnWaveFinale.Remove(FinaleHandle);
		D->OnBossReward.Remove(BossRewardHandle);
		D->RigOfAlly = nullptr;
		D->SlotOfAlly = nullptr;
	}
	UWorld* W = World.Get();
	if (W)
	{
		if (UBSBossObserver* Habits = W->GetSubsystem<UBSBossObserver>()) { Habits->OnHabitAnnounced.Remove(HabitHandle); }
		if (UBSAudioSubsystem* Audio = W->GetSubsystem<UBSAudioSubsystem>()) { Audio->OnBossCue.Remove(BossCueHandle); }
		W->RemoveOnActorSpawnedHandler(SpawnHandle);
		if (UBSProgressionSubsystem* P = W->GetSubsystem<UBSProgressionSubsystem>())
		{
			P->OnItemTaken.Remove(ItemHandle);
			P->OnResourceGained.Remove(GainHandle);
		}
	}
	const bool bAlive = W && !W->bIsTearingDown;
	const bool bPvp = Setup.Options.IsPvp();
	if (bPvp) { QuitDuel(bKeepAllies, bAlive); }
	for (const TUniquePtr<FSeat>& S : Seats)
	{
		if (bPvp) { break; }
		Unsubscribe(*S);
		if (bAlive && S->Slot != LocalSlot)
		{
			// Le héros d'un invité parti en route ne survit pas à la session : personne ne le tient plus
			if (UBSProgressionSubsystem* P = Progress()) { P->UnregisterHero(S->Slot); }
			if (UBSMatchHeroRig* Rig = bKeepAllies ? S->Driver.GetRig() : nullptr)
			{
				// Partie finie : il s'arrête où il est, à côté de l'hôte, jusqu'au changement de carte
				Rig->SetMove(FVector::ZeroVector);
				Rig->SetAttackHeld(false);
				S->Driver.Release();
				// Sans contrôleur, son mouvement continue seul : pris en plein saut, il retombe
				if (S->Holder.IsValid())
				{
					S->Holder->UnPossess();
					S->Holder->Destroy();
				}
				continue;
			}
			S->Driver.Release();
			if (S->Holder.IsValid()) { S->Holder->Destroy(); }
			if (S->Body.IsValid()) { S->Body->Destroy(); }
		}
	}
	Seats.Reset();
	Foes.Reset();
	Bosses.Reset();
	Things.Reset();
	for (const FTomb& T : Tombs)
	{
		if (bAlive && T.Stone.IsValid()) { T.Stone->Destroy(); }
	}
	Tombs.Reset();
	Arrivals.Reset();
	Cracks.Reset();
	Marks.Reset();
	Zones.Reset();
	ShownWaves.Reset();
	RunningWaves.Reset();
	SeenToast = 0;
	Director = nullptr;
	Duel = nullptr;
	World = nullptr;
}

void FBSNetHostWorld::HandleSpawned(AActor* Actor)
{
	Arrivals.Add(Actor);
}

void FBSNetHostWorld::HandleCue(const FBSEnemyCue& Cue)
{
	// Le délégué est commun à tous les mondes
	if (!Cue.Enemy.IsValid() || Cue.Enemy->GetWorld() != World.Get())
	{
		return;
	}
	if (Cue.Kind == EBSEnemyCue::WallSlam && Session && Session->World())
	{
		// Un corps jeté contre un mur : sa copie chez l'invité ne connaît pas le choc
		FBSNetSound Heard;
		Heard.Name = TEXT("enemy.wall_slam");
		Heard.Who = Cue.Enemy->EnemyId.ToString();
		Heard.Flags = FBSNetSound::Placed;
		Heard.At = BSNetSpace::ToNet(Cue.At);
		Session->World()->Push(Heard.ToEvent());
		return;
	}
	const bool bWire = Cue.Kind == EBSEnemyCue::LateOpen && Cue.Other.IsValid(), bEcho = Cue.Kind == EBSEnemyCue::Echo;
	if (bWire || bEcho || Cue.Kind == EBSEnemyCue::Swap)
	{
		FFoeMark Told;
		Told.Enemy = Cue.Enemy;
		Told.Other = Cue.Other;
		Told.Mark.What = bWire ? FBSNetFoeMark::Wire : bEcho ? FBSNetFoeMark::Echo : FBSNetFoeMark::Swap;
		Told.Mark.Origin = BSNetSpace::ToNet(Cue.At);
		Told.Mark.Span = bWire ? FVector::ZeroVector : BSNetSpace::ToNet(bEcho ? Cue.Dir * static_cast<double>(Cue.LengthCm) : Cue.Dir);
		Told.Mark.Width = static_cast<float>(Cue.WidthCm / BSNetSpace::CmPerM);
		Told.Mark.WarnS = Cue.Seconds;
		Marks.Add(Told);
		return;
	}
	if (Cue.Kind == EBSEnemyCue::BestiaryOpen || Cue.Kind == EBSEnemyCue::BestiaryGauge)
	{
		FFoeMark Told;
		Told.Enemy = Cue.Enemy;
		Told.Mark.What = Cue.Kind == EBSEnemyCue::BestiaryOpen ? FBSNetFoeMark::Strike : FBSNetFoeMark::Gauge;
		Told.Mark.Other = Cue.Zone;
		Told.Mark.Origin = BSNetSpace::ToNet(Cue.At);
		Told.Mark.Span = BSNetSpace::ToNet(Cue.Dir * static_cast<double>(Cue.LengthCm));
		Told.Mark.WarnS = Cue.Seconds;
		Marks.Add(Told);
		return;
	}
	if (Cue.Kind != EBSEnemyCue::FissureWarn)
	{
		return;
	}
	FBSNetFissure Crack;
	Crack.Seed = Cue.Zone;
	Crack.Origin = BSNetSpace::ToNet(Cue.At);
	Crack.Dir = BSNetSpace::DirToNet(Cue.Dir);
	Crack.Length = static_cast<float>(Cue.LengthCm / BSNetSpace::CmPerM);
	Crack.Width = static_cast<float>(Cue.WidthCm / BSNetSpace::CmPerM);
	Crack.WarnS = Cue.Seconds;
	Cracks.Emplace(Cue.Enemy, Crack);
}

// --- Relevé du monde --------------------------------------------------------------------------------------------------

bool FBSNetHostWorld::Scan(int64 Tick)
{
	const ABSMatchDirector* D = Director.Get();
	if (!bAttached || !Session || !Session->World() || !(D || Duel.IsValid()) || !World.IsValid())
	{
		return bAttached;
	}
	ScanNewActors(Tick);
	ScanFoes();
	ScanBosses(Tick);
	ScanThings(Tick);
	ScanHeroes(Tick);
	if (!D)
	{
		ScanDuel(Tick);
		return !EndDuel();
	}
	StepRescue();
	ScanOffers();
	ScanShops(Tick);
	ScanPaces(Tick);
	PublishMatch(Tick);
	if (D->IsOver() && !D->IsBossFalling())
	{
		EndMatch(D->IsVictory(), D->GetRun().GetState().GetReason());
		return false;
	}
	return true;
}

AActor* FBSNetHostWorld::ActorOf(int32 Id) const
{
	for (const FFoe& F : Foes) { if (F.Id == Id) { return F.bDead ? nullptr : F.Enemy.Get(); } }
	for (const FBoss& B : Bosses) { if (B.Id == Id) { return B.bDead ? nullptr : B.Actor.Get(); } }
	for (const FThing& T : Things) { if (T.Id == Id) { return T.Actor.Get(); } }
	for (const FTomb& T : Tombs) { if (T.Id == Id) { return T.Stone.Get(); } }
	return nullptr;
}

int32 FBSNetHostWorld::IdOf(const AActor* Actor) const
{
	if (Actor == nullptr) { return 0; }
	for (const FFoe& F : Foes) { if (F.Enemy.Get() == Actor) { return F.Id; } }
	for (const FBoss& B : Bosses) { if (B.Actor.Get() == Actor) { return B.Id; } }
	for (const FThing& T : Things) { if (T.Actor.Get() == Actor) { return T.Id; } }
	for (const FTomb& T : Tombs) { if (T.Stone.Get() == Actor) { return T.Id; } }
	return 0;
}

TArray<AActor*> FBSNetHostWorld::SignalObjects() const
{
	TArray<AActor*> Out;
	for (const FThing& T : Things)
	{
		if (T.Actor.IsValid() && (T.Type == EBSNetEvent::Loot || IsPlaceMark(T.Actor.Get()))) { Out.Add(T.Actor.Get()); }
	}
	for (const FTomb& T : Tombs)
	{
		if (T.Stone.IsValid()) { Out.Add(T.Stone.Get()); }
	}
	return Out;
}

bool FBSNetHostWorld::IsPlaceMark(const AActor* Actor)
{
	const ABSMatchMarker* Mark = Cast<ABSMatchMarker>(Actor);
	return Mark && (Mark->GetKind() == EBSMatchMark::Altar || Mark->GetKind() == EBSMatchMark::Merchant || Mark->GetKind() == EBSMatchMark::Rift);
}

bool FBSNetHostWorld::HoldHit(int32 Slot, const FBSEnemyHitPacket& Packet)
{
	FSeat* S = FindSeat(Slot);
	UBSMatchHeroRig* Rig = S ? S->Driver.GetRig() : nullptr;
	if (!Rig || !Session || !World.IsValid() || !S->Body.IsValid() || S->bAbsent || Packet.Damage <= 0.f || S->Driver.IsDead())
	{
		return false;
	}
	const FBSNetConfig& Rules = Session->GetConfig();
	const FBSNetHold Hold = BSNetFairPlay::HoldFor(Session->RttOf(Slot), Session->GetSnapshotHz(), Rules, Rig->HeroId == TEXT("breche"));
	// Garde parfaite : jugée contre l'impact tel qu'il le voit, pas contre l'heure où sa garde arrive ici
	Rig->SetGuardLead(BSNetFairPlay::GuardLead(Hold, S->Grace.GetWaited()));
	if (!BSNetFairPlay::MayHold(Packet.Tag.ToString(), Packet.bSoft, Packet.bDuel)) { return false; }
	TFunction<bool()> Inside;
	if (const FBSNetFixedZone::FInside& Zone = FBSNetFixedZone::Current())
	{
		Inside = [Zone, Hero = S->Body]() { return Hero.IsValid() && Zone(*Hero.Get()); };
	}
	const double Jump = BSNetFairPlay::CanJumpOver(Packet.Tag.ToString()) ? BSUnits::Meters(Rules.JumpOverM) : 0.0;
	return S->Grace.Take(Packet, BSNetHostWorldImpl::HeroNow(*Rig, *S->Body.Get(), Packet.From), Packet.From.Z, Jump,
		Hold.Ticks, World->GetTimeSeconds(), Inside);
}

void FBSNetHostWorld::LandHeldHits(FSeat& Seat, bool bAll)
{
	if (!Seat.Grace.IsWaiting()) { return; }
	ACharacter* Body = Seat.Body.Get();
	IBSHeroDamageable* Hurt = Cast<IBSHeroDamageable>(Body);
	const UBSMatchHeroRig* Rig = Seat.Driver.GetRig();
	if (!Hurt || !Rig || Seat.Driver.IsDead())
	{
		Seat.Grace.Clear();
		return;
	}
	Seat.Grace.Step(BSNetHostWorldImpl::HeroNow(*Rig, *Body, Body->GetActorLocation()), bAll, [Hurt](const FBSEnemyHitPacket& Packet) { Hurt->ReceiveEnemyHit(Packet); });
}

int32 FBSNetHostWorld::SlotOf(const AActor* Actor) const
{
	if (!Actor) { return 0; }
	const AActor* const Faces[] = {Actor, Actor->GetOwner(), Actor->GetInstigator()};
	for (const AActor* Face : Faces)
	{
		for (const TUniquePtr<FSeat>& S : Seats)
		{
			if (Face && S->Body.Get() == Face) { return S->Slot; }
		}
	}
	return 0;
}

ACharacter* FBSNetHostWorld::GetHeroOf(int32 Slot) const
{
	const FSeat* S = FindSeat(Slot);
	return S ? S->Body.Get() : nullptr;
}

TArray<FBSTeamMate> FBSNetHostWorld::TeamNow() const
{
	TArray<FBSTeamMate> Out;
	const ABSMatchDirector* D = Director.Get();
	if (!D || !D->IsRunning()) { return Out; }
	const FBSMatchState& State = D->GetRun().GetState();
	for (const TUniquePtr<FSeat>& S : Seats)
	{
		FBSTeamMate M;
		M.Slot = S->Slot;
		M.HeroId = S->HeroId;
		M.Kills = S->Kills;
		// Tombés dans cette image, avant le relevé du réseau : le dernier coup de la partie compte
		for (const FFoe& F : Foes)
		{
			const ABSEnemyBase* Enemy = F.Enemy.Get();
			M.Kills += !F.bDead && F.LastHitter == S->Slot && Enemy && Enemy->IsDead() && !Enemy->HasLeft() && !(Enemy->EnemyId == TEXT("petard") && Enemy->GetHealth() > 0.f) ? 1 : 0;
		}
		for (const FBoss& B : Bosses) { M.Kills += !B.bDead && B.LastHitter == S->Slot && B.Actor.IsValid() && B.Actor->IsDead() ? 1 : 0; }
		M.Damage = S->Slot == LocalSlot ? State.GetDamageDealt() : S->Damage;
		M.Revives = State.RevivesGivenBy(S->Slot);
		M.Falls = State.FallsOf(S->Slot);
		if (Out.Num() < FBSNetEnded::TeamMax) { Out.Add(M); }
	}
	return Out;
}

void FBSNetHostWorld::EndMatch(bool bWon, const FString& Reason)
{
	FBSNetEnded Result;
	Result.Result = bWon ? FBSNetEnded::EResult::Won : FBSNetEnded::EResult::Lost;
	Result.Reason = Reason;
	// L'écran de fin de l'hôte a pu s'ouvrir avant, à l'annonce du directeur : c'est son bilan qui part
	UBSMatchFeed* Feed = UBSMatchFeed::Of(World.Get());
	Result.Team = Feed ? Feed->Team.Close() : TeamNow();
	if (const ABSMatchDirector* D = bWon ? nullptr : Director.Get())
	{
		FString BossId;
		Result.BossLeft = D->GetBossLeft(BossId);
		Result.Boss = FBSNetCareer::CodeOf(BossId);
	}
	Session->MatchEnded(Result);
	Detach(true);
}

void FBSNetHostWorld::ScanNewActors(int64 Tick)
{
	FBSNetReplicator& R = *Session->World();
	TArray<TWeakObjectPtr<AActor>> Waiting;
	for (const TWeakObjectPtr<AActor>& Weak : Arrivals)
	{
		AActor* Actor = Weak.Get();
		if (!Actor)
		{
			continue;
		}
		if (!Actor->HasActorBegunPlay())
		{
			Waiting.Add(Weak);
			continue;
		}
		if (ABSEnemyBase* Enemy = Cast<ABSEnemyBase>(Actor))
		{
			const int32 Kind = BSNetEvents::EntityKinds().IndexOfByKey(Enemy->EnemyId.ToString());
			if (Kind <= 0 || Enemy->IsDead())
			{
				continue;
			}
			const UBSEliteComponent* Elite = Enemy->FindComponentByClass<UBSEliteComponent>();
			const bool bElite = Elite && Elite->IsPromoted();
			FFoe Foe;
			Foe.Enemy = Enemy;
			Foe.Id = R.Announce(BSNetHostWorldImpl::Create(EBSNetEvent::Enemy).Int(Kind).Vec(BSNetHostWorldImpl::FeetNet(*Enemy))
				.Num(Enemy->GetMaxHealth()).Flag(bElite).Text(bElite ? Elite->Affix : FString()).Text(bElite ? Elite->Affix2 : FString())
				.Num(FMath::Max(Enemy->HealthScale, 0.01f)).Int(Enemy->LookId != 0 ? Enemy->LookId : static_cast<int32>(Enemy->GetUniqueID())));
			if (Foe.Id > 0 && Duel.IsValid())
			{
				Foe.Known = DescribeFoe(Foe.Id, *Enemy);
				if (Foe.Known.Type != EBSNetEvent::None) { R.Push(Foe.Known); }
			}
			if (Foe.Id > 0) { Foes.Add(Foe); }
			continue;
		}
		if (ABSBossBase* Boss = Cast<ABSBossBase>(Actor))
		{
			const int32 Kind = BSNetEvents::EntityKinds().IndexOfByKey(Boss->BossId.ToString());
			if (Kind <= 0)
			{
				continue;
			}
			FBoss Seen;
			Seen.Actor = Boss;
			Seen.Id = R.Announce(BSNetHostWorldImpl::Create(EBSNetEvent::Enemy).Int(Kind).Vec(BSNetHostWorldImpl::FeetNet(*Boss))
				.Num(FMath::Max(Boss->GetMaxHealth(), 1.f)).Flag(Boss->bFinalBoss).Text(Boss->ActorHasTag(UBSBossStage::TwinTag) ? FString(UBSBossStage::TwinTag) : FString()).Text(FString()).Num(1.0).Int(Boss->bShortArrival ? 1 : 0));
			if (Seen.Id > 0) { Bosses.Add(Seen); }
			continue;
		}
		FThing Thing;
		Thing.Actor = Actor;
		Thing.BornTick = Tick;
		if (Cast<ABSEnemyProjectile>(Actor)) { Thing.Type = EBSNetEvent::Shot; }
		else if (const ABSGroundPickup* Pickup = Cast<ABSGroundPickup>(Actor)) { Thing.Type = Pickup->Resource.IsEmpty() ? EBSNetEvent::Gem : EBSNetEvent::Loot; }
		else if (Cast<ABSEliteZone>(Actor)) { Thing.Type = EBSNetEvent::Hazard; }
		else if (Cast<ABSCrapaudEgg>(Actor)) { Thing.Type = EBSNetEvent::Egg; }
		else if (const ABSMatchMarker* Mark = Cast<ABSMatchMarker>(Actor))
		{
			// Le retour d'un héros se rejoue chez l'invité quand il le voit revenir
			// (au Débordement, l'invité pose lui-même tous ses repères, d'après les évènements de la partie)
			Thing.Type = Duel.IsValid() || Mark->GetKind() == EBSMatchMark::Return ? EBSNetEvent::None : EBSNetEvent::Deco;
		}
		else if (Cast<ABSRecycleurCube>(Actor) || Cast<ABSRecycleurSaw>(Actor)) { Thing.Type = EBSNetEvent::Deco; }
		if (Thing.Type != EBSNetEvent::None)
		{
			Things.Add(Thing);
		}
	}
	Arrivals = Waiting;
}

void FBSNetHostWorld::NoteHit(int32 Slot, const FBSMatchHit& Landed)
{
	AActor* Struck = Landed.Target.Get();
	FBSNetReplicator* R = bAttached && Session ? Session->World() : nullptr;
	if (!R || !Struck || Landed.Damage <= 0)
	{
		return;
	}
	int32 Target = 0;
	for (FFoe& F : Foes)
	{
		if (F.Enemy.Get() == Struck)
		{
			Target = F.Id;
			F.LastHitter = Slot;
		}
	}
	for (FBoss& B : Bosses)
	{
		if (B.Actor.Get() == Struck)
		{
			Target = B.Id;
			B.LastHitter = Slot;
		}
	}
	for (const FThing& T : Things)
	{
		if (T.Actor.Get() == Struck) { Target = T.Id; }
	}
	bool bHero = false;
	for (const TUniquePtr<FSeat>& S : Seats)
	{
		// Coup entre héros : son auteur y lit son chiffre ; la perte de la victime part avec ScanHeroes
		if (S->Body.Get() == Struck) { Target = -S->Slot; bHero = true; }
	}
	if (Target == 0)
	{
		return;
	}
	FBSNetHit Hit;
	Hit.Target = Target;
	const FString Tag = Landed.Tag.ToString();
	Hit.Amount = Landed.Damage;
	Hit.DamageType = BSNetHostWorldImpl::IndexOf(BSNetEvents::DamageTypes(), Landed.DamageType.ToString());
	Hit.Tag = BSNetEvents::HitTagOf(Tag, Landed.bItem);
	Hit.Flags = FBSNetHit::HeroTeam | (bHero ? FBSNetHit::TargetHero : 0) | (Landed.bCrit ? FBSNetHit::Crit : 0) | (Landed.bArea ? FBSNetHit::Area : 0)
		| (Landed.bEmpowered ? FBSNetHit::Empowered : 0) | (!Landed.bItem && HeavyTags.Contains(Tag) ? FBSNetHit::Heavy : 0);
	Hit.Attacker = Slot;
	const FSeat* Seat = FindSeat(Slot);
	const ACharacter* Body = Seat ? Seat->Body.Get() : nullptr;
	Hit.Origin = BSNetSpace::ToNet(Body ? Body->GetActorLocation() : Struck->GetActorLocation());
	R->AddHit(Hit);
}

void FBSNetHostWorld::ScanFoes()
{
	FBSNetReplicator& R = *Session->World();
	for (TPair<TWeakObjectPtr<ABSEnemyBase>, FBSNetFissure>& Crack : Cracks)
	{
		for (const FFoe& F : Foes)
		{
			if (F.Enemy == Crack.Key && !F.bDead) { Crack.Value.Foe = F.Id; }
		}
		if (Crack.Value.Foe > 0) { R.Push(Crack.Value.ToEvent()); }
	}
	Cracks.Reset();
	for (FFoeMark& Told : Marks)
	{
		for (const FFoe& F : Foes)
		{
			if (F.Enemy == Told.Enemy) { Told.Mark.Foe = F.Id; }
			if (Told.Other.IsValid() && F.Enemy == Told.Other) { Told.Mark.Other = F.Id; }
		}
		if (Told.Mark.What == FBSNetFoeMark::Echo || (Told.Mark.Foe > 0 && (Told.Mark.Other > 0 || Told.Mark.What == FBSNetFoeMark::Gauge))) { R.Push(Told.Mark.ToEvent()); }
	}
	Marks.Reset();
	for (int32 I = Foes.Num() - 1; I >= 0; --I)
	{
		FFoe& F = Foes[I];
		const ABSEnemyBase* Enemy = F.Enemy.Get();
		if (!Enemy)
		{
			R.Remove(F.Id);
			Foes.RemoveAt(I);
			continue;
		}
		if (!F.bDead && Enemy->IsDead())
		{
			F.bDead = true;
			if (Enemy->HasLeft())
			{
				R.Kill(F.Id, 0, BSNetExit::ToNet(Enemy->GetExit().Style));
				continue;
			}
			const bool bFuse = Enemy->EnemyId == TEXT("petard") && Enemy->GetHealth() > 0.f;
			FSeat* Seat = bFuse ? nullptr : FindSeat(F.LastHitter);
			if (Seat) { ++Seat->Kills; }
			R.Kill(F.Id, Seat ? -F.LastHitter : 0, bFuse ? EBSNetKill::Fuse : EBSNetKill::Hit);
		}
	}
}

void FBSNetHostWorld::ScanBosses(int64 Tick)
{
	FBSNetReplicator& R = *Session->World();
	TArray<FBSNetZone> Present;
	for (int32 I = Bosses.Num() - 1; I >= 0; --I)
	{
		FBoss& B = Bosses[I];
		const ABSBossBase* Boss = B.Actor.Get();
		if (!Boss)
		{
			R.Remove(B.Id);
			Bosses.RemoveAt(I);
			continue;
		}
		if (const int32 Step = static_cast<int32>(Boss->GetExecutionStep()); Step != B.Execution.Step)
		{
			// Avant sa mort : le coup qui l'achève se voit aussi, et le héros reprend ses mains partout
			const FSeat* By = nullptr;
			for (const TUniquePtr<FSeat>& Each : Seats)
			{
				if (Each->Body.IsValid() && Each->Body.Get() == Boss->GetExecutioner()) { By = Each.Get(); }
			}
			B.Execution = FBSNetExecution{B.Id, Step, By ? By->Slot : -1};
			R.Push(B.Execution.ToEvent());
		}
		if (Boss->IsDead())
		{
			if (!B.bDead)
			{
				B.bDead = true;
				if (FSeat* Seat = FindSeat(B.LastHitter)) { ++Seat->Kills; }
				R.Kill(B.Id, -B.LastHitter, EBSNetKill::Hit);
			}
			continue;
		}
		const int32 State = static_cast<int32>(Boss->GetBossState());
		if (State != B.State || Boss->GetCurrentAttack() != B.Attack)
		{
			// Un coup enchaîné (pilon du grappin, plus lent à plusieurs) : sa durée exacte part avec le changement d'attaque
			const int32 Active = static_cast<int32>(EBSBossState::Active);
			B.WindupS = B.State == Active && State == Active ? Boss->FollowUpWindupS(B.Attack, Boss->GetCurrentAttack()) : 0.f;
			B.State = State;
			B.Attack = Boss->GetCurrentAttack();
			B.StateTick = Tick;
		}
		if (B.WindupS <= 0.f && Boss->GetBossState() == EBSBossState::Windup && Boss->GetWindupAmount() > BSNetHostWorldImpl::WindupReadShare)
		{
			// La durée vient des données, des contres et de la phase : elle se lit sur la jauge déjà remplie
			B.WindupS = FMath::Clamp(static_cast<float>(Tick - B.StateTick + 1) / 60.f / Boss->GetWindupAmount(), 0.f, 20.f);
		}
		R.SetBoss(B.Id, State, B.Attack.IsNone() ? FString() : B.Attack.ToString(), B.WindupS);
		B.StaggerShare = Boss->GetStaggerRatio();
		if (B.Stagger.Due(B.StaggerShare, Tick)) { R.Push(FBSNetStagger{B.Id, B.StaggerShare}.ToEvent()); }
		BSNetBossDangers::Gather(*Boss, B.Id, Present);
	}
	TArray<FBSNetEvent> Changes;
	Zones.Scan(Tick, Present, Changes);

	// Ondes de choc : les boss les gardent pour eux, mais leur effet visible porte tout ce qu'il faut pour les rejouer
	TArray<int32> Running;
	RunningWaves.Reset();
	if (const ABSVfxWorld* Vfx = ABSVfxWorld::Find(World.Get()))
	{
		for (const FBSVfxWave& Wave : Vfx->GetSim().GetWaves())
		{
			if (Wave.Retired >= 0.f)
			{
				continue;
			}
			Running.Add(Wave.Id);
			FBSNetShock Shock;
			Shock.Id = Wave.Id;
			Shock.Center = BSNetSpace::ToNet(Wave.Center);
			Shock.R0 = static_cast<float>(Wave.R0 / BSNetSpace::CmPerM);
			Shock.R1 = static_cast<float>(Wave.R1 / BSNetSpace::CmPerM);
			Shock.Width = static_cast<float>(Wave.WidthCm / BSNetSpace::CmPerM);
			Shock.Crest = static_cast<float>(Wave.CrestCm / BSNetSpace::CmPerM);
			Shock.DurationS = Wave.Dur;
			Shock.AgeS = Wave.Age;
			RunningWaves.Add(Shock.ToEvent());
			if (!ShownWaves.Contains(Wave.Id))
			{
				ShownWaves.Add(Wave.Id);
				Changes.Add(RunningWaves.Last());
			}
		}
	}
	for (int32 I = ShownWaves.Num() - 1; I >= 0; --I)
	{
		if (!Running.Contains(ShownWaves[I]))
		{
			FBSNetShock End;
			End.Id = ShownWaves[I];
			End.bEnd = true;
			Changes.Add(End.ToEvent());
			ShownWaves.RemoveAt(I);
		}
	}
	for (const FBSNetEvent& E : Changes)
	{
		R.Push(E);
	}
	PublishLasting(Tick);
}

void FBSNetHostWorld::PublishLasting(int64 Tick)
{
	TArray<FBSNetEvent> Lasting = Zones.Present(Tick);
	Lasting.Append(RunningWaves);
	for (const FFoe& F : Foes)
	{
		if (!F.bDead && F.Known.Type != EBSNetEvent::None) { Lasting.Add(F.Known); }
	}
	for (const FBoss& B : Bosses)
	{
		if (!B.bDead) { Lasting.Add(FBSNetStagger{B.Id, B.StaggerShare}.ToEvent()); }
		if (!B.bDead && B.Execution.Step == static_cast<int32>(EBSExecutionStep::Open)) { Lasting.Add(B.Execution.ToEvent()); }
	}
	for (const TUniquePtr<FSeat>& S : Seats)
	{
		for (const FString& Id : S->Forms) { Lasting.Add(BSNetHostWorldImpl::HeroEvent(S->Slot, EBSNetHeroAct::Transform, Id, 0)); }
		for (const FString& Id : S->ShownItems) { Lasting.Add(BSNetHostWorldImpl::HeroEvent(S->Slot, EBSNetHeroAct::Item, Id, 0)); }
		for (int32 I = 0; I < FBSNetSlotState::MotionStats; ++I)
		{
			if (S->Paces[I] != 0 && S->Paces[I] != BSNetMotion::Pack(I, 1.f)) { Lasting.Add(BSNetHostWorldImpl::HeroEvent(S->Slot, EBSNetHeroAct::Pace, FString(), S->Paces[I])); }
		}
	}
	if (const ABSPvpDirector* Lead = Duel.Get())
	{
		for (const FBSPvpEvent& E : Lead->RecallItems()) { Lasting.Add(BSNetPvpMirror::Fact(E)); }
	}
	// Qui arrive ou revient voit les pièges tout de suite, sans attendre le prochain rappel
	if (FBSNetEvent Traps; ShiftNow(Traps)) { Lasting.Add(Traps); }
	Session->World()->SetLasting(Lasting);
	TellDrops();
}

void FBSNetHostWorld::TellDrops()
{
	const FBSNetReplicator& R = *Session->World();
	if (R.DroppedEvents > 0 && !bDropsTold)
	{
		bDropsTold = true; // une fois par partie : le même défaut reviendrait à chaque tick
		UE_LOG(LogBestSlayer, Error, TEXT("Réseau : événement de type %d (« %s ») refusé, les invités ne le verront pas"), R.DroppedType, *R.DroppedName);
	}
}

bool FBSNetHostWorld::Describe(const FThing& Thing, int64 Tick, FBSNetEvent& Out, bool& bLater) const
{
	bLater = false;
	const AActor* Actor = Thing.Actor.Get();
	if (!Actor)
	{
		return false;
	}
	const FVector At = BSNetSpace::ToNet(Actor->GetActorLocation());
	const double AgeS = static_cast<double>(Tick - Thing.BornTick) / 60.0;
	Out = BSNetHostWorldImpl::Create(Thing.Type);
	if (const ABSEnemyProjectile* Orb = Cast<ABSEnemyProjectile>(Actor))
	{
		Out.Vec(At).Vec(BSNetSpace::DirToNet(Orb->GetDirection())).Num(Orb->GetSpeed() / BSNetSpace::CmPerM)
			.Num(Orb->VisualRadiusCm / BSNetSpace::CmPerM).Text(TEXT("faille")).Num(BSNetHostWorldImpl::ShotLifeS).Flag(Orb->IsReflected());
		return true;
	}
	if (const ABSGroundPickup* Pickup = Cast<ABSGroundPickup>(Actor))
	{
		Out.Vec(At);
		if (Thing.Type == EBSNetEvent::Loot) { Out.Text(Pickup->Resource).Int(Pickup->Value).Int(Pickup->OwnerSlot); }
		else { Out.Int(Pickup->Value); }
		return true;
	}
	if (const ABSEliteZone* Zone = Cast<ABSEliteZone>(Actor))
	{
		const FBSEliteZoneSpec& Spec = Zone->GetSpec();
		Out.Vec(At).Num(Spec.Radius).Num(Spec.Warn).Num(Spec.Duration).Flag(Spec.IsBurst()).Color(FLinearColor::White).Num(1.0).Num(AgeS).Text(Spec.DamageType);
		return true;
	}
	if (const ABSCrapaudEgg* Egg = Cast<ABSCrapaudEgg>(Actor))
	{
		const float Progress = Egg->GetHatchProgress();
		if (Progress < 0.01f || AgeS <= 0.0)
		{
			bLater = true; // le délai d'éclosion se lit sur la part déjà écoulée
			return false;
		}
		const double Radius = Egg->GetSimpleCollisionRadius() / BSNetSpace::CmPerM;
		Out.Vec(At).Num(Radius * 2.0).Num(Radius).Num(FMath::Clamp(AgeS / Progress, 0.1, 60.0)).Num(AgeS).Text(TEXT("oeuf"));
		return true;
	}
	if (const ABSMatchMarker* Mark = Cast<ABSMatchMarker>(Actor))
	{
		const ABSMatchDirector* D = Director.Get();
		const FBSWaveFlow* Flow = D && D->IsRunning() ? &D->GetRun().GetFlow() : nullptr;
		const bool bRift = Mark->GetKind() == EBSMatchMark::Rift || (Flow && Flow->IsRiftWave());
		const double Life = Mark->GetKind() == EBSMatchMark::Spawn && Flow ? Flow->GetTables().MarkerTime : 0.0;
		// « prop » : genre du repère + 1, gabarit, durée de l'annonce ; la couleur dit s'il est de la Faille, sinon le genre d'ennemi annoncé
		Out.Text(TEXT("prop")).Vec(FVector(static_cast<double>(Mark->GetKind()) + 1.0, 1.0, Life))
			.Color(bRift ? FLinearColor(1.f, 0.f, 1.f, 1.f) : Mark->GetArrival()).Vec(At).Num(BSNetHostWorldImpl::YawNet(*Mark)).Flag(true).Num(1.0);
		return true;
	}
	if (const ABSRecycleurCube* Cube = Cast<ABSRecycleurCube>(Actor))
	{
		const double Side = 2.0 * Cube->GetHalfSizeCm() / BSNetSpace::CmPerM;
		Out.Text(TEXT("box")).Vec(FVector(Side, Side, Side)).Color(FLinearColor::White).Vec(At).Num(BSNetHostWorldImpl::YawNet(*Cube))
			.Flag(!Cube->IsBroken()).Num(Cube->GetHealthFraction());
		return true;
	}
	if (Cast<ABSRecycleurSaw>(Actor))
	{
		const double Radius = Actor->GetComponentsBoundingBox(true).GetExtent().GetMax() / BSNetSpace::CmPerM;
		Out.Text(TEXT("cyl")).Vec(FVector(FMath::Clamp(Radius, 0.1, 20.0), 0.12, 0.0)).Color(FLinearColor::White).Vec(At)
			.Num(BSNetHostWorldImpl::YawNet(*Actor)).Flag(true).Num(1.0);
		return true;
	}
	return false;
}

void FBSNetHostWorld::MoveProp(const FThing& Thing)
{
	const AActor* Actor = Thing.Actor.Get();
	FBSNetPropState P;
	P.Id = Thing.Id;
	P.Origin = BSNetSpace::ToNet(Actor->GetActorLocation());
	const FQuat Turn = Actor->GetActorQuat();
	P.AxisX = BSNetSpace::DirToNet(Turn.GetAxisX());
	P.AxisY = BSNetSpace::DirToNet(Turn.GetAxisY());
	P.AxisZ = BSNetSpace::DirToNet(Turn.GetAxisZ());
	if (const ABSRecycleurCube* Cube = Cast<ABSRecycleurCube>(Actor))
	{
		P.bVisible = !Cube->IsBroken();
		P.Alpha = Cube->GetHealthFraction();
	}
	if (const ABSMatchMarker* Mark = Cast<ABSMatchMarker>(Actor))
	{
		bool bRift = false;
		const bool bOpen = Mark->IsOpen(bRift);
		P.Alpha = BSNetProps::MarkAlpha(bOpen, bRift);
	}
	Session->World()->MoveProp(P);
}

void FBSNetHostWorld::ScanThings(int64 Tick)
{
	FBSNetReplicator& R = *Session->World();
	for (int32 I = Things.Num() - 1; I >= 0; --I)
	{
		FThing& T = Things[I];
		const AActor* Actor = T.Actor.Get();
		const ABSCrapaudEgg* Egg = Cast<ABSCrapaudEgg>(Actor);
		const ABSEliteZone* Zone = Cast<ABSEliteZone>(Actor);
		const ABSEnemyProjectile* Orb = Cast<ABSEnemyProjectile>(Actor);
		const ABSMatchMarker* Mark = Cast<ABSMatchMarker>(Actor);
		// Œuf cassé, zone éteinte, orbe éclatée, repère qui s'efface : la fin compte tout de suite, pas quand l'acteur disparaît
		const bool bSpent = (Egg && !Egg->CanReceiveHeroHit()) || (Zone && !Zone->IsDangerous())
			|| (Orb && !Orb->CanReceiveHeroHit() && !Orb->IsReflected()) || (Mark && Mark->IsLeaving());
		if (!Actor || Actor->IsActorBeingDestroyed() || bSpent)
		{
			if (T.Id > 0) { R.Remove(T.Id); }
			Things.RemoveAt(I);
			continue;
		}
		FBSNetEvent Create;
		bool bLater = false;
		if (T.Id == 0)
		{
			if (Describe(T, Tick, Create, bLater))
			{
				T.Id = R.Announce(Create);
				T.bReflected = Orb && Orb->IsReflected();
				T.bHeld = Orb && Orb->GetSpeed() <= 0.f;
			}
			if (T.Id == 0 && !bLater)
			{
				Things.RemoveAt(I);
			}
			continue;
		}
		if (Orb && (Orb->IsReflected() != T.bReflected || (Orb->GetSpeed() <= 0.f) != T.bHeld))
		{
			T.bReflected = Orb->IsReflected();
			T.bHeld = Orb->GetSpeed() <= 0.f;
			if (Describe(T, Tick, Create, bLater)) { R.Reannounce(T.Id, Create); }
		}
		else if ((Tick + T.Id) % BSNetHostWorldImpl::RefreshEvery == 0 && Describe(T, Tick, Create, bLater))
		{
			R.Refresh(T.Id, Create);
		}
		if (T.Type == EBSNetEvent::Deco)
		{
			MoveProp(T);
		}
	}
}

void FBSNetHostWorld::ScanHeroes(int64 Tick)
{
	FBSNetReplicator& R = *Session->World();
	for (const TUniquePtr<FSeat>& S : Seats)
	{
		UBSMatchHeroRig* Rig = S->Driver.GetRig();
		if (!Rig || !Rig->IsReady())
		{
			continue;
		}
		const float Health = Rig->IsDead() ? 0.f : Rig->GetHealth();
		if (S->SeenHealth - Health >= BSNetHostWorldImpl::HurtShown)
		{
			const int32 Lost = FBSNetHurtTeller::LossOf(S->SeenHealth, Health);
			FBSNetHit Hit;
			Hit.Target = -S->Slot;
			Hit.Amount = Lost;
			Hit.Flags = FBSNetHit::TargetHero | (!S->Hurt.WasStruck() ? FBSNetHit::Soft : (S->Hurt.IsPlain() ? FBSNetHit::Plain : 0));
			Hit.Origin = BSNetSpace::ToNet(S->HurtFrom);
			R.AddHit(Hit);
			if (Director.IsValid()) { Director->NoteAllyHurt(S->Slot, Lost, !S->Hurt.WasStruck()); }
		}
		S->SeenHealth = Health;
		S->Hurt.EndTick();
		// Sa Cape du Dernier Souffle vient de le sauver : ce poste seul en décide, les autres la montrent
		const int32 Breaths = Rig->GetBreaths();
		if (Breaths > S->Breaths) { PushHero(S->Slot, EBSNetHeroAct::Breath, FString()); }
		S->Breaths = Breaths;
		if (!S->bRemote || (S->bAbsent && Duel.IsValid()))
		{
			S->bDown = Rig->IsDead();
			NoteHostFrame(S->Slot, *Rig);
		}
		else if (Duel.IsValid())
		{
			// Stats, jauges et retours sont au directeur
			S->bDown = Rig->IsDead();
			S->Damage += Rig->TakeDamageDealt();
			Rig->TakeCommands();
		}
		else
		{
			S->Damage += Rig->TakeDamageDealt();
			Rig->TakeHealthLost();
			// Même rythme que le directeur pour son propre héros
			const UBSProgressionSubsystem* P = Progress();
			const FBSHeroStats* Stats = P && Tick % BSNetHostWorldImpl::RefreshEvery == 0 ? P->StatsOf(S->Slot) : nullptr;
			if (Stats) { Rig->SyncStats(*Stats); }
			if (!S->bSeated)
			{
				S->bSeated = true;
				Director->NoteAllySeated(S->Slot, Rig->GetMaxHealth());
			}
		}
	}
}

void FBSNetHostWorld::NoteHostFrame(int32 Slot, UBSMatchHeroRig& Rig)
{
	const FBSMatchCommands Asked = Rig.TakeCommands();
	static constexpr int32 Pairs[][2] = {
		{FBSMatchCommands::Attack, FBSNetInputFrame::Attack}, {FBSMatchCommands::Dash, FBSNetInputFrame::Dash},
		{FBSMatchCommands::Jump, FBSNetInputFrame::Jump}, {FBSMatchCommands::Skill, FBSNetInputFrame::Skill},
		{FBSMatchCommands::Ultimate, FBSNetInputFrame::Ultimate}, {FBSMatchCommands::Abandon, FBSNetInputFrame::Drop}};
	FBSNetInputFrame Frame;
	for (const int32 (&Pair)[2] : Pairs)
	{
		if ((Asked.Pressed & Pair[0]) != 0) { Frame.Buttons |= Pair[1]; }
	}
	Frame.Held = Asked.bAttackHeld ? static_cast<int32>(FBSNetInputFrame::Attack) : 0;
	Frame.Yaw = Frame.AimYaw = BSNetSpace::YawToRad(Asked.AimYaw);
	Frame.AimPitch = BSNetSpace::PitchToRad(Asked.AimPitch);
	Frame.bHasAim = true;
	Frame.Move = BSNetSpace::MoveToNet(Asked.Move, Frame.Yaw);
	Session->World()->NoteFrame(Slot, Frame);
}

// --- Chutes et retours ------------------------------------------------------------------------------------------------

FVector FBSNetHostWorld::SafeFeet(int32 Slot) const
{
	const ABSMatchDirector* D = Director.Get();
	const FVector Origin = D->GetActorLocation();
	const FBSMatchRun& Run = D->GetRun();
	TArray<FVector2D> Threats;
	for (const FFoe& F : Foes)
	{
		if (F.Enemy.IsValid() && !F.bDead) { Threats.Add(BSWaveWorld::ToArena(F.Enemy->GetActorLocation(), Origin)); }
	}
	for (const FBoss& B : Bosses)
	{
		if (B.Actor.IsValid() && !B.bDead) { Threats.Add(BSWaveWorld::ToArena(B.Actor->GetActorLocation(), Origin)); }
	}
	const FBSWaveWorldGround Ground(World.Get(), Origin, Run.GetFlow().GetTables());
	const FVector2D Point = Run.SafePoint(Slot, Threats, BSWaveWorld::CollectHazards(World.Get(), Origin), &Ground);
	FVector Feet;
	return Ground.FindFloor(Point, Feet) ? Feet : BSWaveWorld::ToWorld(Point, Origin);
}

void FBSNetHostWorld::ReturnGuest(FSeat& Seat, const FVector& FeetCm, float ProtectionS, float HealthRatio)
{
	Seat.Driver.Respawn(FeetCm, ProtectionS, HealthRatio);
	if (World.IsValid()) { Seat.Grace.Protect(World->GetTimeSeconds() + ProtectionS); }
	Seat.bDown = false;
	Seat.SeenHealth = Seat.Driver.GetRig() ? Seat.Driver.GetRig()->GetHealth() : -1.f;
	const UBSProgressionSubsystem* P = Progress();
	if (FBSRunProgression* Run = P ? P->GetRun() : nullptr) { Run->SetAlive(Seat.Slot, true); }
	if (ABSMatchMarker* Mark = ABSMatchMarker::Drop(*World.Get(), EBSMatchMark::Return, FeetCm, 0.f, FMath::Max(ProtectionS, 1.f)))
	{
		if (ACharacter* Body = Seat.Body.Get()) { Mark->AttachToActor(Body, FAttachmentTransformRules::KeepWorldTransform); }
	}
}

void FBSNetHostWorld::ListGuests(FBSMatchWorldInput& Out) const
{
	const ABSMatchDirector* D = Director.Get();
	if (!D) { return; }
	for (const TUniquePtr<FSeat>& S : Seats)
	{
		const ACharacter* Body = S->Body.Get();
		if (S->Slot == LocalSlot || !Body) { continue; }
		const UBSMatchHeroRig* Rig = S->Driver.GetRig();
		FBSMatchHero H;
		H.Slot = S->Slot;
		H.bConnected = !S->bAbsent;
		H.bAlive = Rig && !Rig->IsDead();
		H.Pos = BSWaveWorld::ToArena(Body->GetActorLocation(), D->GetActorLocation());
		Out.Heroes.Add(H);
		Out.Facings.Add(BSWaveWorld::ToArena(Body->GetActorForwardVector(), FVector::ZeroVector));
		// La pause attend ceux qui choisissent ; un absent ou un héros à terre ne retient personne
		if (H.bConnected && H.bAlive && (S->bChoosing || S->bAtForge)) { Out.bPlayersBusy = true; }
	}
	const APlayerController* Mine = World.IsValid() ? World->GetFirstPlayerController() : nullptr;
	const ABSCombatHud* Screen = Mine ? Mine->GetHUD<ABSCombatHud>() : nullptr;
	const UBSOfferScreenWidget* Cards = Screen ? Screen->GetOfferScreen() : nullptr;
	const UBSForgeSubsystem* Forge = World.IsValid() ? World->GetSubsystem<UBSForgeSubsystem>() : nullptr;
	if ((Cards && Cards->IsOfferOpen()) || (Forge && Forge->IsForgeOpen())) { Out.bPlayersBusy = true; }
}

void FBSNetHostWorld::HandleAlly(const FBSMatchEvent& Event)
{
	FSeat* Seat = FindSeat(Event.Slot);
	if (!Seat || Event.Slot == LocalSlot || !World.IsValid()) { return; }
	if (Event.Kind == EBSMatchEventKind::HeroRevived)
	{
		ReturnGuest(*Seat, BSNetSpace::ToCm(Seat->Driver.Position()), Event.Seconds, Event.HealthRatio);
	}
	else if (Event.Kind == EBSMatchEventKind::HeroRespawn)
	{
		ReturnGuest(*Seat, SafeFeet(Event.Slot), Event.Seconds, 1.f);
	}
}

void FBSNetHostWorld::StepRescue()
{
	FBSNetReplicator& R = *Session->World();
	ABSMatchDirector& D = *Director;
	const FBSMatchState& Rescue = D.GetRun().GetState();
	for (const TUniquePtr<FSeat>& S : Seats)
	{
		const UBSMatchHeroRig* Rig = S->Driver.GetRig();
		if (S->Slot != LocalSlot && Rig && Rig->IsReady() && Rig->IsDead() && !S->bDown)
		{
			S->bDown = true;
			const UBSProgressionSubsystem* P = Progress();
			if (FBSRunProgression* Run = P ? P->GetRun() : nullptr) { Run->SetAlive(S->Slot, false); }
			D.NoteAllyDown(S->Slot, BSWaveWorld::ToArena(BSNetSpace::ToCm(S->Driver.Position()), D.GetActorLocation()));
		}
	}

	// Stèles et comptes à rebours montrés à tous
	FBSNetEvent Downs(EBSNetEvent::Downs);
	for (const TUniquePtr<FSeat>& S : Seats)
	{
		int32 At = INDEX_NONE;
		for (int32 I = 0; I < Tombs.Num(); ++I)
		{
			if (Tombs[I].Slot == S->Slot) { At = I; }
		}
		if (!Rescue.IsDown(S->Slot))
		{
			if (At != INDEX_NONE)
			{
				R.Remove(Tombs[At].Id);
				if (Tombs[At].Stone.IsValid()) { Tombs[At].Stone->Destroy(); }
				Tombs.RemoveAt(At);
			}
			continue;
		}
		const float Ratio = Rescue.ReviveRatio(S->Slot);
		const float Wait = Rescue.SecondsToRespawn(S->Slot);
		const FVector Feet = S->Driver.Position();
		Downs.Int(S->Slot).Num(Wait < 0.f ? -1.0 : FMath::CeilToDouble(Wait)).Num(FMath::RoundToDouble(Ratio * BSNetHostWorldImpl::TombSteps) / BSNetHostWorldImpl::TombSteps).Vec(Feet)
			.Int(S->Driver.GetRig() ? FBSNetCareer::CodeOf(S->Driver.GetRig()->GetStriker()) : 0);
		const int32 Step = FMath::RoundToInt(Ratio * static_cast<float>(BSNetHostWorldImpl::TombSteps));
		const FLinearColor Hue = UBSNetOverlayWidget::SlotColor(S->Slot);
		const FBSNetEvent Create = BSNetHostWorldImpl::Create(EBSNetEvent::Marker).Vec(Feet).Color(Hue)
			.Num(Rescue.GetConfig().Revive.Radius).Num(FMath::Clamp(Ratio, 0.f, 1.f)).Flag(Ratio > 0.f);
		if (At == INDEX_NONE)
		{
			FTomb Tomb;
			Tomb.Slot = S->Slot;
			Tomb.Id = R.Announce(Create);
			Tomb.ShownStep = Step;
			if (UWorld* W = World.Get()) { Tomb.Stone = ABSNetTomb::Plant(*W, BSNetSpace::ToCm(Feet), Hue); }
			Tombs.Add(Tomb);
		}
		else if (Tombs[At].ShownStep != Step)
		{
			Tombs[At].ShownStep = Step;
			R.Reannounce(Tombs[At].Id, Create);
			if (Tombs[At].Stone.IsValid()) { Tombs[At].Stone->SetProgress(Ratio, Ratio > 0.f); }
		}
	}
	R.SetDowns(Downs);
}

// --- Partie et butin --------------------------------------------------------------------------------------------------

void FBSNetHostWorld::ScanOffers()
{
	UBSProgressionSubsystem* P = Progress();
	FBSRunProgression* Run = P ? P->GetRun() : nullptr;
	if (!Run)
	{
		return;
	}
	for (const TUniquePtr<FSeat>& S : Seats)
	{
		if (!S->bRemote)
		{
			continue;
		}
		const TArray<int32> Open = Run->Offers().Queue(S->Slot);
		for (const int32 Id : Open)
		{
			if (!S->KnownOffers.Contains(Id)) { Session->OfferChanged(S->Slot, Id); }
		}
		S->KnownOffers = Open;
		if (Open.Num() == 0) { S->bChoosing = false; } // sa dernière carte est prise : son écran se ferme
		if (S->OverflowXp > 0 && !S->bAbsent) // coupé, il le lira à son retour
		{
			PushHero(S->Slot, EBSNetHeroAct::Overflow, FString(), S->OverflowXp);
			S->OverflowXp = 0;
		}
		if (S->bItemsDue)
		{
			S->bItemsDue = false;
			Session->ItemsChanged(S->Slot);
		}
	}
}

void FBSNetHostWorld::PushHero(int32 Slot, EBSNetHeroAct Act, const FString& Text, int32 Number)
{
	if (FBSNetReplicator* R = Session ? Session->World() : nullptr) { R->Push(BSNetHostWorldImpl::HeroEvent(Slot, Act, Text, Number)); }
}

void FBSNetHostWorld::ScanPaces(int64 Tick)
{
	const UBSProgressionSubsystem* P = Progress();
	if (!P || Tick % BSNetHostWorldImpl::ShopEvery != 0) { return; }
	for (const TUniquePtr<FSeat>& S : Seats)
	{
		const FBSHeroStats* Stats = P->StatsOf(S->Slot);
		if (!Stats) { continue; }
		const bool bKitReadsItems = S->HeroId == TEXT("breche");
		for (int32 I = 0; I < FBSNetSlotState::MotionStats; ++I)
		{
			const int32 Now = BSNetMotion::Pack(I, BSNetMotion::Share(*Stats, FString(FBSNetHeroDriver::MotionStat(I)), bKitReadsItems));
			const bool bNews = S->Paces[I] != Now && (S->Paces[I] != 0 || Now != BSNetMotion::Pack(I, 1.f));
			S->Paces[I] = Now;
			if (bNews) { PushHero(S->Slot, EBSNetHeroAct::Pace, FString(), Now); }
		}
	}
}

void FBSNetHostWorld::ShowItem(FSeat& Seat, const FBSItemDef& Item)
{
	const bool bForged = FBSMatchLoot::IsForged(Item.Id);
	const bool bKitReads = Seat.HeroId == TEXT("breche") && !bForged; // son kit relit l'objet entier, stats comprises
	if (Item.Special.IsEmpty() && !bKitReads) { return; }
	Seat.ShownItems.Add(FString::Printf(TEXT("%02d"), Seat.ShownItems.Num() + 1) + (bForged ? FString(TEXT("*")) + Item.Special : Item.Id));
	PushHero(Seat.Slot, EBSNetHeroAct::Item, Seat.ShownItems.Last());
}

void FBSNetHostWorld::ShowGifts(FSeat& Seat)
{
	if (Duel.IsValid()) { return; } // le Débordement n'en vend pas
	const bool bMine = Seat.Slot == LocalSlot;
	const UBSForgeSubsystem* Smith = bMine && World.IsValid() ? World->GetSubsystem<UBSForgeSubsystem>() : nullptr;
	const TArray<FString> Gifts = Smith ? Smith->LocalGifts() : (Seat.Forge.IsValid() ? Seat.Forge->GetForge().Snapshot().Gifts : TArray<FString>());
	UBSMatchHeroRig* Rig = bMine ? nullptr : Seat.Driver.GetRig();
	if (Rig) { Rig->FollowForge(Gifts); }
	for (; Seat.ShownGifts < Gifts.Num(); ++Seat.ShownGifts)
	{
		Seat.ShownItems.Add(FString::Printf(TEXT("%02d*"), Seat.ShownItems.Num() + 1) + Gifts[Seat.ShownGifts]);
		PushHero(Seat.Slot, EBSNetHeroAct::Item, Seat.ShownItems.Last());
	}
}

void FBSNetHostWorld::ScanShops(int64 Tick)
{
	if (Tick % BSNetHostWorldImpl::ShopEvery != 0) { return; }
	for (const TUniquePtr<FSeat>& S : Seats)
	{
		ShowGifts(*S);
		if (!S->bRemote || S->bAbsent) { continue; }
		FBSNetShop Now = ReadShop(S->Slot);
		if (Now == S->Shop) { continue; }
		S->Shop = MoveTemp(Now);
		Session->ShopChanged(S->Slot);
	}
}

FBSNetShop FBSNetHostWorld::ReadShop(int32 Slot)
{
	FBSNetShop Out;
	const ABSMatchDirector* D = Director.Get();
	if (!bAttached || !D) { return Out; }
	Out.Prompt = D->PromptOf(Slot, Out.bPromptActs);
	const FBSMerchantStall* Stall = D->StallOf(Slot);
	Out.bPromptTaken = D->IsRunning() && D->GetRun().IsInteractTaken(Slot);
	if (!Stall) { return Out; }
	Out.bOpen = true;
	for (const FBSMerchantEntry& Entry : Stall->Entries)
	{
		if (Out.Stock.Num() >= FBSNetShop::StockMax) { break; }
		FBSNetShop::FItem Item;
		Item.Card = CardOf(Entry.Item);
		Item.Price = Entry.Price;
		Item.bSold = Entry.bSold;
		Item.Curse = Entry.Curse;
		Item.Pitch = Entry.Pitch;
		Item.Discount = FMath::RoundToInt(static_cast<float>(Entry.Discount * 100.0));
		Out.Stock.Add(Item);
	}
	return Out;
}

FString FBSNetHostWorld::BuyAtMerchant(int32 Slot, int32 Index)
{
	ABSMatchDirector* D = Director.Get();
	return bAttached && D ? D->BuyAs(Slot, Index).Left(BSNetEvents::TextMax) : FString(TEXT("match_over"));
}

FString FBSNetHostWorld::PressInteract(int32 Slot)
{
	ABSMatchDirector* D = Director.Get();
	return bAttached && D ? D->InteractAs(Slot).Left(BSNetEvents::TextMax) : FString(TEXT("match_over"));
}

FBSForgeAccess FBSNetHostWorld::ForgeAccessOf(const FSeat& Seat) const
{
	const ABSMatchDirector* D = Director.Get();
	FBSForgeAccess A;
	A.bSolo = false;
	A.bForgeInMatch = bAttached && D && D->IsRunning();
	if (!A.bForgeInMatch) { return A; }
	const EBSMatchStage Stage = D->GetRun().GetState().GetStage();
	A.bMatchOver = D->IsOver();
	A.bBetweenWaves = Stage == EBSMatchStage::Prep || Stage == EBSMatchStage::Break;
	A.bHeroAlive = !Seat.bAbsent && !Seat.Driver.IsDead();
	return A;
}

FBSForgeSession* FBSNetHostWorld::ForgeOf(FSeat& Seat)
{
	const UBSProgressionSubsystem* P = Progress();
	FBSRunProgression* Run = P ? P->GetRun() : nullptr;
	const FBSPlayerProgress* Player = Run ? Run->Player(Seat.Slot) : nullptr;
	UBSForgeSubsystem* Smith = World.IsValid() ? World->GetSubsystem<UBSForgeSubsystem>() : nullptr;
	if (!Player || !Player->Stats || !Smith) { return nullptr; }
	if (!Seat.Forge.IsValid())
	{
		if (Seat.ForgeItems == -2) { return nullptr; } // données illisibles : déjà dit
		Seat.Forge = Smith->MakeSession(Seat.HeroId);
		Seat.ForgeItems = Seat.Forge.IsValid() ? -1 : -2;
		Seat.ForgeStats = Player->Stats;
		if (!Seat.Forge.IsValid()) { return nullptr; }
	}
	Seat.Forge->NoteAll(Player->Picked);
	if (Seat.ForgeStats != Player->Stats)
	{
		Seat.ForgeStats = Player->Stats;
		Seat.Forge->Reattach(*Player->Stats);
		if (UBSMatchHeroRig* Rig = Seat.Driver.GetRig()) { Rig->SyncStats(*Player->Stats); }
	}
	const FBSForgeAccess Now = ForgeAccessOf(Seat);
	if (Now.IsOpen() && Seat.ForgeItems != Player->Picked.Num())
	{
		// Propositions tirées à l'avance, une fois par objet : son écran s'ouvre complet
		Seat.ForgeItems = Player->Picked.Num();
		Seat.Forge->Build(Now, *Player->Stats, Player->Wallet, Run->Rng.Stream(TEXT("craft"), Seat.Slot));
	}
	return Seat.Forge.Get();
}

FString FBSNetHostWorld::BuyAtForge(int32 Slot, const FString& Request)
{
	FSeat* Seat = Slot != LocalSlot ? FindSeat(Slot) : nullptr;
	if (ABSPvpDirector* P = Duel.Get())
	{
		const EBSForgeRefusal Why = Seat && Seat->bRemote ? P->Forges().Ask(Slot, Request) : EBSForgeRefusal::Unavailable;
		return Why == EBSForgeRefusal::None ? FString() : FString::FromInt(static_cast<int32>(Why));
	}
	FBSForgeSession* Forge = Seat && bAttached ? ForgeOf(*Seat) : nullptr;
	if (!Forge) { return FString::FromInt(static_cast<int32>(EBSForgeRefusal::Unavailable)); }
	FBSRunProgression* Run = Progress()->GetRun();
	const FBSPlayerProgress* Player = Run->Player(Slot);
	FBSRunForgeTill Till(*Run, Slot);
	const FBSForgeAnswer Answer = Forge->Ask(Request, ForgeAccessOf(*Seat), *Player->Stats, Till);
	if (Answer.bGivenBack) { UE_LOG(LogBestSlayer, Error, TEXT("Forge : « %s » payé puis refusé, prix rendu"), *Request); }
	if (!Answer.bOk) { return FString::FromInt(static_cast<int32>(Answer.Reason)); }
	if (UBSMatchHeroRig* Rig = Seat->Driver.GetRig()) { Rig->SyncStats(*Player->Stats); }
	return FString();
}

void FBSNetHostWorld::SetScreenOpen(int32 Slot, bool bForge, bool bOpen)
{
	FSeat* S = Slot != LocalSlot ? FindSeat(Slot) : nullptr;
	if (!S) { return; }
	(bForge ? S->bAtForge : S->bChoosing) = bOpen;
}

void FBSNetHostWorld::Whisper(const FBSNetWhisper& To, const FString& Title, const FString& Sub, const FLinearColor& Color, float LifeS)
{
	FBSNetReplicator* R = bAttached && Session ? Session->World() : nullptr;
	if (!R || Title.IsEmpty()) { return; }
	R->Push(FBSNetEvent(EBSNetEvent::Match).Text(TEXT("announced")).Text(Title.Left(BSNetEvents::TextMax)).Text(Sub.Left(BSNetEvents::TextMax))
		.Text(Color.ToFColorSRGB().ToHex()).Text(To.ToText()).Num(LifeS));
}

void FBSNetHostWorld::HandleItem(int32 Slot, const FBSItemDef& Item)
{
	FSeat* Seat = FindSeat(Slot);
	const UBSProgressionSubsystem* P = Progress();
	const FBSRunProgression* Run = P ? P->GetRun() : nullptr;
	const FBSPlayerProgress* Player = Run ? Run->Player(Slot) : nullptr;
	if (!Seat || !Player)
	{
		return;
	}
	ShowItem(*Seat, Item);
	if (Duel.IsValid())
	{
		Seat->bItemsDue = Seat->bRemote; // son directeur sert les quatre héros ; les transformations viennent de lui (PvpFormed)
		return;
	}
	if (Slot == LocalSlot)
	{
		// Le directeur sert lui-même le joueur 1 : il ne reste qu'à montrer ses transformations aux autres
		for (const FBSTransformationDef& Form : Forms.NewlyReached(Player->Picked, Seat->HeroId, Seat->Forms)) { ShowForm(*Seat, Form); }
		return;
	}
	Seat->bItemsDue = true;
	UBSMatchHeroRig* Rig = Seat->Driver.GetRig();
	const TArray<FBSTransformationDef> Gained = bLootReady && Player->Stats ? Seat->Loot.Take(Item, *Player->Stats) : TArray<FBSTransformationDef>();
	if (!Rig)
	{
		return;
	}
	if (Player->Stats) { Rig->SyncStats(*Player->Stats); }
	Rig->TakeItem(Item);
	for (const FBSTransformationDef& Form : Gained)
	{
		Rig->TakeSpecial(Form.Special, Form.Source());
		if (ACharacter* Body = Seat->Body.Get())
		{
			UBSMatchAuraComponent::Gain(*Body, BSVfxMath::HexToLinear(Form.Color, FLinearColor(0.7f, 0.8f, 0.9f)), Form.Scale);
		}
		ShowForm(*Seat, Form);
	}
}

void FBSNetHostWorld::ShowForm(FSeat& Seat, const FBSTransformationDef& Form)
{
	Seat.Forms.Add(Form.Id);
	PushHero(Seat.Slot, EBSNetHeroAct::Transform, Form.Id);
}

bool FBSNetHostWorld::ShiftNow(FBSNetEvent& Out) const
{
	const ABSArenaShift* Traps = ABSArenaShift::Find(World.Get());
	if (!Traps || Traps->GetRules().GetSets().Num() == 0) { return false; }
	const FBSArenaShift& Now = Traps->GetRules();
	Out = FBSNetEvent(EBSNetEvent::Match).Text(TEXT("mue")).Text(Now.Pack()).Flag(Now.IsAwake()).Num(Now.GetClock()).Vec(BSNetSpace::ToNet(Traps->GetActorLocation()));
	return true;
}

void FBSNetHostWorld::PublishShift(int64 Tick)
{
	constexpr int64 RepeatTicks = 180; // trois secondes
	const ABSArenaShift* Traps = ABSArenaShift::Find(World.Get());
	FBSNetEvent Event;
	if (!Traps || (Traps->GetSerial() == ShiftSerial && Tick - ShiftTick < RepeatTicks) || !ShiftNow(Event)) { return; }
	ShiftSerial = Traps->GetSerial();
	ShiftTick = Tick;
	Session->World()->Push(Event);
}

void FBSNetHostWorld::PublishMatch(int64 Tick)
{
	PublishShift(Tick);
	FBSNetReplicator& R = *Session->World();
	const ABSMatchDirector* D = Director.Get();
	const FBSMatchRun& Run = D->GetRun();
	const FBSMatchState& State = Run.GetState();
	const FBSWaveFlow& Flow = Run.GetFlow();
	FBSNetStatus Status;
	Status.Phase = D->IsBossFalling() ? static_cast<int32>(EBSMatchPhase::Boss) : BSNetHostWorldImpl::PhaseOf(State);
	Status.Wave = Flow.GetWave();
	Status.FinalWave = Flow.GetFinalWave();
	Status.Kills = State.GetKills();
	Status.Streak = State.GetStreak();
	Status.Countdown = FMath::Max(FMath::CeilToInt(static_cast<float>(Flow.GetCountdown())), 0);
	Status.bFinalBoss = Flow.IsFinalBoss();
	Status.Alive = D->GetAliveEnemies();
	Status.bBossNext = Flow.IsBossNext();
	const double Left = Flow.GetWaveLeft();
	Status.WaveLeft = Left < 0.0 ? -1 : FMath::CeilToInt(static_cast<float>(Left));
	// En pause, ce champ dit ce que la vague suivante amène de neuf : chaque poste en fait sa phrase
	Status.Special = Flow.GetStage() == EBSWaveStage::Break ? Flow.GetNewcomers() : Flow.GetWaveName(Run.GetRift().GetConfig().WaveLabel);
	float Trip = 0.f;
	if (D->GetEscort(Trip, Status.bEscorted)) { Status.Escort = FMath::Clamp(FMath::FloorToInt(Trip * 100.f), 0, 100); }
	Status.Clock = FMath::FloorToInt(static_cast<float>(State.Clock()));
	R.SetStatus(Status.Values(), Status.Special);
	R.SetPlaces(static_cast<uint32>(Tick), ReadPlaces());

	const UBSProgressionSubsystem* P = Progress();
	const FBSRunProgression* Prog = P ? P->GetRun() : nullptr;
	FBSNetEvent Team(EBSNetEvent::Team);
	for (const TUniquePtr<FSeat>& S : Seats)
	{
		const FBSPlayerProgress* Player = Prog ? Prog->Player(S->Slot) : nullptr;
		Team.Int(S->Slot).Int(Player ? FMath::Clamp(Player->Level, 0, 999) : 0).Int(Prog ? FMath::Clamp(Prog->Offers().OpenCount(S->Slot), 0, 99) : 0);
	}
	R.SetTeam(Team);

	for (const FBSMatchToast& Toast : D->GetToasts())
	{
		if (Toast.Serial <= SeenToast)
		{
			continue;
		}
		SeenToast = Toast.Serial;
		if (Toast.bBig && !Toast.bPersonal)
		{
			FBSNetWhisper ToAll;
			ToAll.Rank = static_cast<int32>(Toast.Kind);
			Whisper(ToAll, Toast.Title, Toast.Sub, Toast.Color, static_cast<float>(Toast.LifeS));
		}
	}
}

TArray<FBSNetPlace> FBSNetHostWorld::ReadPlaces() const
{
	TArray<FBSNetPlace> Out;
	const ABSMatchDirector* D = Director.Get();
	if (!D || !D->IsRunning() || D->IsOver()) { return Out; }
	const FBSEventDirector& Events = D->GetRun().GetEvents();
	const FBSRiftDirector& Rift = D->GetRun().GetRift();
	if (Events.IsActive())
	{
		FBSNetPlace P;
		P.bSpot = Events.HasPoi();
		P.Title = Events.Active().Label;
		if (P.bSpot) { P.At = BSNetSpace::ToNet(D->GuideSpot(Events.PoiPos())); }
		P.Color = ABSMatchDirector::GuideColor(Events.Active().Type);
		P.Seconds = FMath::Max(Events.TimeLeft(), 0.f);
		Out.Add(P);
	}
	if (Rift.IsPortalOpen())
	{
		FBSNetPlace P;
		P.Title = Rift.GetConfig().Label;
		P.At = BSNetSpace::ToNet(D->GuideSpot(Rift.PortalPos()));
		P.Color = ABSMatchDirector::GuideColor(EBSMatchEventType::Breach);
		Out.Add(P);
	}
	return Out;
}

// --- IBSNetHostGame ---------------------------------------------------------------------------------------------------

void FBSNetHostWorld::LoadArena(const FBSNetSetup& InSetup)
{
	Detach();
	Hooks.OpenHostArena(InSetup);
}

void FBSNetHostWorld::ShowLobby()
{
	Hooks.HostLobbyReady();
}

TArray<int32> FBSNetHostWorld::HeroSlots() const
{
	TArray<int32> Out;
	for (const TUniquePtr<FSeat>& S : Seats) { Out.Add(S->Slot); }
	return Out;
}

FString FBSNetHostWorld::HeroOf(int32 Slot) const
{
	const FSeat* S = FindSeat(Slot);
	return S ? S->HeroId : FString();
}

TArray<FString> FBSNetHostWorld::Mutators() const
{
	TArray<FString> Out;
	const UBSProgressionSubsystem* P = Progress();
	if (const FBSRunProgression* Run = P ? P->GetRun() : nullptr)
	{
		for (const FBSMutatorDef& Def : Run->Mutators().Active()) { Out.Add(Def.Id); }
	}
	return Out;
}

void FBSNetHostWorld::SubmitInput(int32 Slot, const FBSNetHostInputs& Inputs)
{
	FSeat* S = FindSeat(Slot);
	if (!S || Slot == LocalSlot)
	{
		return;
	}
	if (S->bAbsent)
	{
		return; // son héros attend, hors d'atteinte ; au Débordement, un bot le mène
	}
	for (const FBSNetInputFrame& Frame : Inputs.Frames)
	{
		PlayPast(*S, Frame);
		S->Last = Frame;
	}
	if (Inputs.Frames.Num() == 0 && !Inputs.bHold)
	{
		// Rien reçu : le héros continue sur sa lancée, sans inventer d'appui
		S->Last.Buttons = 0;
		PlayPast(*S, S->Last);
	}
	if (Inputs.Frames.Num() > 0 || !Inputs.bHold) { S->Hurt.Publish(); } // avant les coups retenus : eux se racontent au tick suivant
	LandHeldHits(*S);
}

bool FBSNetHostWorld::IsAbsent(int32 Slot) const
{
	if (const ABSPvpDirector* P = Duel.Get())
	{
		// Au Débordement, un bot tient toute place sans joueur : ni nom ni flèche de joueur au-dessus de lui
		const FBSPvpFighter* F = P->FindFighter(Slot);
		return F && F->IsDriven();
	}
	for (const TUniquePtr<FSeat>& S : Seats)
	{
		if (S->Slot == Slot) { return S->bAbsent; }
	}
	return false;
}

void FBSNetHostWorld::SetAbsent(int32 Slot, bool bAbsent)
{
	FSeat* S = FindSeat(Slot);
	if (!S || !S->bRemote || S->bAbsent == bAbsent)
	{
		return;
	}
	if (Duel.IsValid())
	{
		RelieveSeat(*S, bAbsent);
		return;
	}
	if (bAbsent) { LandHeldHits(*S, true); } // un coup déjà porté reste porté
	S->bAbsent = bAbsent;
	S->Grace.Clear();
	S->bChoosing = S->bAtForge = false; // il redira ce qu'il a d'ouvert en revenant
	S->Last.Move = FVector2D(0.0, 0.0);
	S->Last.Buttons = S->Last.Held = 0;
	ACharacter* Body = S->Body.Get();
	APlayerController* Holder = S->Holder.Get();
	if (!Body || !Holder)
	{
		return;
	}
	S->Driver.Settle();
	if (bAbsent) { S->Driver.Rest(); }
	// Sans contrôleur, plus personne ne le prend pour cible ; sans collision, aucune zone ne le touche
	if (bAbsent)
	{
		Holder->UnPossess();
		Body->GetCharacterMovement()->StopMovementImmediately();
	}
	else
	{
		Holder->Possess(Body);
	}
	Body->SetActorEnableCollision(!bAbsent);
	const ABSMatchDirector* D = Director.Get();
	if (!bAbsent && D && !S->Driver.IsDead())
	{
		// Il revoit son héros avant que quoi que ce soit ne puisse le toucher : même abri qu'après une relève, une fois par période
		const float ForS = D->GetRun().GetState().GetConfig().RespawnInvulnerability;
		if (S->Grace.Return(World->GetTimeSeconds(), Session ? Session->GetConfig().ReturnShelterEveryS : 0.0, ForS)) { S->Driver.Shelter(ForS); }
	}
}

void FBSNetHostWorld::LeaveMatch(int32 Slot)
{
	if (Slot == LocalSlot)
	{
		return;
	}
	for (int32 I = 0; I < Seats.Num(); ++I)
	{
		FSeat& S = *Seats[I];
		if (S.Slot != Slot)
		{
			continue;
		}
		if (ABSPvpDirector* P = Duel.Get())
		{
			// Son équipe garde un combattant : le directeur le confie à un bot, sans changer de corps
			RelieveSeat(S, true);
			Unsubscribe(S);
			S.bRemote = S.bAbsent = false;
			if (S.Holder.IsValid()) { S.Holder->Destroy(); }
			P->SetBot(Slot);
			Subscribe(S);
			return;
		}
		Unsubscribe(S);
		if (UBSProgressionSubsystem* P = Progress()) { P->UnregisterHero(Slot); }
		S.Driver.Release();
		if (S.Holder.IsValid()) { S.Holder->Destroy(); }
		if (S.Body.IsValid()) { S.Body->Destroy(); }
		Seats.RemoveAt(I);
		break;
	}
	for (int32 I = Tombs.Num() - 1; I >= 0; --I)
	{
		if (Tombs[I].Slot == Slot)
		{
			if (Session && Session->World()) { Session->World()->Remove(Tombs[I].Id); }
			if (Tombs[I].Stone.IsValid()) { Tombs[I].Stone->Destroy(); }
			Tombs.RemoveAt(I);
		}
	}
}

void FBSNetHostWorld::ReadWorld(TArray<FBSNetHeroState>& Heroes, TArray<FBSNetEntityState>& Entities)
{
	for (const TUniquePtr<FSeat>& S : Seats)
	{
		FBSNetHeroState State = S->Driver.ReadState();
		State.Slot = S->Slot;
		State.Flags |= IsAbsent(S->Slot) ? FBSNetHeroState::Absent : 0;
		Heroes.Add(State);
	}
	const auto Put = [&Entities](int32 Id, const ACharacter& Body, float Health, float MaxHealth, int32 State)
	{
		FBSNetEntityState E;
		E.Id = Id;
		E.Pos = BSNetHostWorldImpl::FeetNet(Body);
		E.Yaw = BSNetHostWorldImpl::YawNet(Body);
		E.HpRatio = FMath::Clamp(Health / FMath::Max(MaxHealth, 1.f), 0.f, 1.f);
		E.HpQ = BSNetSnapshotCodec::HpQ(E.HpRatio);
		E.State = State;
		Entities.Add(E);
	};
	for (const FBoss& B : Bosses)
	{
		if (const ABSBossBase* Boss = B.bDead ? nullptr : B.Actor.Get()) { Put(B.Id, *Boss, Boss->GetHealth(), Boss->GetMaxHealth(), Boss->GetBossPhase()); }
	}
	for (const FFoe& F : Foes)
	{
		if (const ABSEnemyBase* Enemy = F.bDead ? nullptr : F.Enemy.Get()) 
		{
			FBSNetFoeState Now;
			Now.Phase = static_cast<int32>(Enemy->GetPhase());
			Now.bLate = Enemy->IsLateAttacking();
			Now.LostPlates = Enemy->GetLostPlates();
			Now.bFlinch = Enemy->IsFlinching();
			Put(F.Id, *Enemy, Enemy->GetHealth(), Enemy->GetMaxHealth(), Now.Pack());
		}
	}
}

bool FBSNetHostWorld::ReadAck(int32 Slot, FBSNetAck& Out)
{
	const FSeat* S = FindSeat(Slot);
	if (!S || Slot == LocalSlot || !S->Driver.IsReady())
	{
		return false;
	}
	S->Driver.ReadAck(Out);
	Out.SetHitSerial(S->Hurt.GetSerial());
	return true;
}

FBSNetSlotState FBSNetHostWorld::ReadSlot(int32 Slot)
{
	FBSNetSlotState Out;
	UBSProgressionSubsystem* P = Progress();
	const FBSRunProgression* Run = P ? P->GetRun() : nullptr;
	const FBSPlayerProgress* Player = Run ? Run->Player(Slot) : nullptr;
	if (Player)
	{
		Out.Xp = Player->Xp;
		Out.XpNeeded = Run->XpNeeded(Slot);
		Out.HeroLevel = Player->Level;
		Out.bEconomy = true;
		for (const FBSResourceAmount& A : Player->Wallet.All())
		{
			FBSNetAmount Held;
			Held.Id = A.Id;
			Held.Count = A.Amount;
			Out.Purse.Add(Held);
		}
		Out.RerollsLeft = Run->RerollsLeft(Slot);
		Out.BossRerolls = Run->RerollsLeft(Slot, false);
		if (const FBSHeroStats* Stats = P->StatsOf(Slot))
		{
			const FSeat* Seat = FindSeat(Slot);
			const bool bKitReadsItems = Seat && Seat->HeroId == TEXT("breche"); // comme UBSMatchHeroRig::SyncStats
			for (int32 I = 0; I < FBSNetSlotState::MotionStats; ++I)
			{
				Out.MotionValues[I] = BSNetMotion::Share(*Stats, FString(FBSNetHeroDriver::MotionStat(I)), bKitReadsItems);
			}
		}
	}
	if (FSeat* Smithing = Slot != LocalSlot ? FindSeat(Slot) : nullptr)
	{
		if (ABSPvpDirector* P2 = Duel.Get())
		{
			Out.bForgeOpen = P2->Forges().AccessOf(Slot).IsOpen();
			if (const FBSForgeSnapshot* Mine = P2->Forges().StateOf(Slot)) { Out.Forged = *Mine; }
		}
		else if (const FBSForgeSession* Forge = ForgeOf(*Smithing))
		{
			Out.bForgeOpen = ForgeAccessOf(*Smithing).IsOpen();
			Out.Forged = Forge->GetForge().Snapshot();
			if (const UBSMatchHeroRig* Debtor = Smithing->Driver.GetRig()) { Out.Forged.DebtsSpent = Debtor->GetDebtsUsed(); }
		}
	}
	Out.RunStats = ReadRun(Slot);
	// Une horloge qui change à chaque lecture enverrait ce groupe sans arrêt : elle ne compte qu'à la fin
	Out.RunStats.DurationS = 0.f;
	return Out;
}

TArray<FBSNetMark> FBSNetHostWorld::ReadMarks(int32 Slot)
{
	TArray<FBSNetMark> Out;
	const FSeat* S = FindSeat(Slot);
	const UBSHeroCombatComponent* Combat = S && S->Body.IsValid() ? S->Body->FindComponentByClass<UBSHeroCombatComponent>() : nullptr;
	if (!Combat || !Combat->HasKit())
	{
		return Out; // seul le Fantassin pose des marques d'Emprise
	}
	const auto Put = [&Out, Combat](int32 Id, const AActor* Actor)
	{
		const int32 Count = Actor ? Combat->GetKit().MarksOn(static_cast<uint64>(Actor->GetUniqueID())) : 0;
		if (Count > 0 && Out.Num() < BSNetMarks::MaxEntries)
		{
			FBSNetMark Mark;
			Mark.Id = Id;
			Mark.Count = FMath::Min(Count, BSNetMarks::MaxMarks);
			Out.Add(Mark);
		}
	};
	for (const FFoe& F : Foes) { if (!F.bDead) { Put(F.Id, F.Enemy.Get()); } }
	for (const FBoss& B : Bosses) { if (!B.bDead) { Put(B.Id, B.Actor.Get()); } }
	return Out;
}

FBSNetRun FBSNetHostWorld::ReadRun(int32 Slot)
{
	FBSNetRun Out;
	const ABSMatchDirector* D = Director.Get();
	const FSeat* S = FindSeat(Slot);
	if (const ABSPvpDirector* P2 = Duel.Get(); P2 && P2->GetMatch() && S)
	{
		const UBSProgressionSubsystem* Prog = Progress();
		const FBSRunProgression* Sheets = Prog ? Prog->GetRun() : nullptr;
		const FBSPlayerProgress* Sheet = Sheets ? Sheets->Player(Slot) : nullptr;
		const FBSPvpFighter* F = P2->FindFighter(Slot);
		Out.Wave = P2->GetMatch()->WaveOf(BSPvpTeams::ForSlot(Slot));
		Out.Kills = F ? F->Kills : 0;
		Out.Damage = S->Damage;
		Out.Level = Sheet ? Sheet->Level : 0;
		Out.DurationS = P2->GetMatch()->Clock();
		Out.Killer = FBSNetCareer::DuelMark;
		return Out;
	}
	if (!D || !D->IsRunning() || !S)
	{
		return Out;
	}
	Out.Wave = D->GetRun().GetFlow().GetWave();
	Out.Kills = S->Kills;
	Out.Damage = Slot == LocalSlot ? D->GetRun().GetState().GetDamageDealt() : S->Damage;
	Out.RespawnsUsed = D->GetRun().GetState().GetRespawnsUsed(); // 0 à plusieurs : relèves et retours n'en consomment pas
	Out.DurationS = static_cast<float>(D->GetRun().GetState().Clock());
	const FBSMatchRunStats& Team = D->GetRun().GetState().GetRunStats();
	Out.MaxStreak = Team.MaxStreak;
	Out.BossesKilled = Team.BossesKilled;
	Out.BestBossS = static_cast<float>(Team.BestBossTime);
	const UBSMatchHeroRig* Rig = S->Driver.GetRig();
	Out.Killer = Rig ? FBSNetCareer::CodeOf(Rig->GetStriker()) : 0;
	Out.Bosses = FBSNetCareer::MaskOf(D->GetFallenBosses());
	const UBSProgressionSubsystem* P = Progress();
	const FBSRunProgression* Run = P ? P->GetRun() : nullptr;
	if (Run) { Out.Stamps = Run->Mutators().Stamps(); }
	if (const FBSPlayerProgress* Player = Run ? Run->Player(Slot) : nullptr) { Out.Level = Player->Level; }
	return Out;
}

FBSNetHeroSave FBSNetHostWorld::SaveHero(int32 Slot)
{
	const FSeat* S = FindSeat(Slot);
	FBSNetHeroSave Out = S ? S->Driver.ReadSave() : FBSNetHeroSave();
	const ABSMatchDirector* D = Director.Get();
	if (const ABSPvpDirector* P2 = Duel.Get(); P2 && P2->GetMatch()) { Out.PlayedS = P2->GetMatch()->Clock(); }
	if (D && D->IsRunning()) { Out.PlayedS = static_cast<float>(D->GetRun().GetState().Clock()); }
	const UBSProgressionSubsystem* P = Progress();
	const FBSRunProgression* Run = P ? P->GetRun() : nullptr;
	if (const FBSPlayerProgress* Player = Run ? Run->Player(Slot) : nullptr)
	{
		for (const FBSItemDef& Item : Player->Picked)
		{
			if (Out.Items.Num() < FBSNetHeroSave::ItemsMax) { Out.Items.Add(CardOf(Item)); }
		}
	}
	return Out;
}

FBSNetCard FBSNetHostWorld::CardOf(const FBSItemDef& Item) const
{
	FBSNetCard Card;
	Card.Id = Item.Id;
	const UBSProgressionSubsystem* P = Progress();
	if (const FBSItemDef* Known = P && !Card.IsUnique() ? P->GetData().Items.Find(Item.Id) : nullptr)
	{
		Card.bAltered = BSNetHostWorldImpl::StatsDiffer(Known->Stats, Item.Stats);
	}
	Card.Name = Item.Name;
	Card.Special = Item.Special;
	Card.Family = Item.Family;
	Card.Budget = Item.Budget;
	for (const FBSItemStat& Stat : Item.Stats)
	{
		FBSNetCard::FStat Line;
		Line.Key = Stat.Key;
		Line.Value = static_cast<float>(Stat.Value);
		Card.Stats.Add(Line);
	}
	return Card;
}

TArray<FBSNetOffer> FBSNetHostWorld::OpenOffers(int32 Slot)
{
	TArray<FBSNetOffer> Out;
	const UBSProgressionSubsystem* P = Progress();
	const FBSRunProgression* Run = P ? P->GetRun() : nullptr;
	if (!Run)
	{
		return Out;
	}
	for (const int32 Id : Run->Offers().Queue(Slot))
	{
		if (const FBSLootOffer* Offer = Run->Offers().Find(Id))
		{
			FBSNetOffer Sent;
			Sent.Id = Id;
			Sent.bBoss = Offer->bBoss;
			Sent.Level = Offer->Level;
			for (const FBSItemDef& Item : Offer->Cards) { Sent.Cards.Add(CardOf(Item)); }
			Out.Add(Sent);
		}
	}
	return Out;
}

FString FBSNetHostWorld::ChooseOffer(int32 Slot, int32 OfferId, int32 Index)
{
	const UBSProgressionSubsystem* P = Progress();
	FBSRunProgression* Run = P ? P->GetRun() : nullptr;
	return Run ? BSNetHostWorldImpl::RefusalCode(Run->Choose(Slot, OfferId, Index).Refusal) : FString(TEXT("match_over"));
}

FString FBSNetHostWorld::Reroll(int32 Slot, int32 OfferId)
{
	const UBSProgressionSubsystem* P = Progress();
	FBSRunProgression* Run = P ? P->GetRun() : nullptr;
	return Run ? BSNetHostWorldImpl::RefusalCode(Run->Reroll(Slot, OfferId)) : FString(TEXT("match_over"));
}

void FBSNetHostWorld::RefreshOffer(int32 Slot, int32 OfferId)
{
	const UBSProgressionSubsystem* P = Progress();
	if (FBSRunProgression* Run = P ? P->GetRun() : nullptr) { Run->RefreshOffer(Slot, OfferId); }
}

void FBSNetHostWorld::ShowSignal(const FBSNetSignal& Signal)
{
	Hooks.ShowTeamSignal(Signal);
}

void FBSNetHostWorld::Present(double Alpha)
{
	for (const TUniquePtr<FSeat>& S : Seats)
	{
		if (S->bRemote && !S->bAbsent) { S->Driver.Present(Alpha, FVector::ZeroVector); }
	}
}
