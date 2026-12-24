#include "Net/BSNetPvpGuestDirector.h"

#include "Arena/BSArenaLayout.h"
#include "Audio/BSAudioSubsystem.h"
#include "BestSlayer.h"
#include "Bosses/BSBossBase.h"
#include "Combat/BSHittable.h"
#include "Components/CapsuleComponent.h"
#include "Enemies/BSEnemyBase.h"
#include "Engine/World.h"
#include "GameFramework/Character.h"
#include "GameFramework/Controller.h"
#include "Hero/Control/BSHeroControlSeat.h"
#include "Hero/Control/BSHeroEntranceComponent.h"
#include "Hero/Control/BSHeroViewComponent.h"
#include "Items/BSTransformations.h"
#include "Kismet/GameplayStatics.h"
#include "Match/BSMatchAura.h"
#include "Match/BSMatchHeroRig.h"
#include "Match/BSMatchMarker.h"
#include "Net/BSNetEvents.h"
#include "Net/BSNetForeseen.h"
#include "Presentation/BSBossStage.h"
#include "PvP/BSPvpArenaActor.h"
#include "PvP/BSPvpEffects.h"
#include "PvP/BSPvpEnd.h"
#include "PvP/BSPvpFanalActor.h"
#include "PvP/BSPvpFighterEcho.h"
#include "PvP/BSPvpGiftActor.h"
#include "PvP/BSPvpHeroes.h"
#include "PvP/BSPvpTeamOutline.h"
#include "Vfx/BSVfxTypes.h"
#include "Vfx/BSVfxWorld.h"

namespace BSNetPvpGuestImpl
{
	/** Écart accepté entre un coup senti et son origine racontée (s) : l'accusé peut suivre de quelques instantanés. */
	constexpr double HurtSlackS = 0.25;
	constexpr double TickS = 1.0 / 60.0;
	/** Un recul plus grand que cela (ticks) n'est plus une secousse : l'hôte a repris ailleurs. */
	constexpr double SlackTicks = 60.0;
	/** Même sortie du boss commun que chez l'hôte (ABSPvpDirector::SpawnBoss). */
	constexpr float BossMarkYaw = 35.f;
	constexpr float BossMarkScale = 3.6f;
	constexpr float BossMarkS = 1.4f;
	/** Souffle du cadeau, comme chez l'hôte (ABSPvpDirector::BlastGift). */
	constexpr double BlastUpCm = 40.0;
	const TCHAR* const Heavy = TEXT("curse_heavy");
	const TCHAR* const Fog = TEXT("curse_fog");
}

// --- Ce que le réseau apporte -----------------------------------------------------------------------------------------

void ABSNetPvpGuestDirector::SeatFromNet(int32 Slot, const FString& HeroId, bool bBot, ACharacter& Body, int32 Rank, int32 Count)
{
	if (Fighter(Slot)) { return; }
	FBSPvpFighter F;
	F.Slot = Slot;
	F.Team = BSPvpTeams::ForSlot(Slot);
	F.HeroId = HeroId;
	F.bBot = bBot;
	F.Body = &Body;
	F.Rig = UBSMatchHeroRig::Of(&Body);
	if (UBSPvpHeroTag* Tag = UBSPvpHeroTag::Of(&Body))
	{
		Tag->Slot = Slot;
		Tag->Team = F.Team;
		Tag->bBot = bBot;
		F.Badge = Tag;
	}
	const TArray<FVector2D> Starts = bRulesRead ? BSDebordementRules::SpawnPoints(F.Team, Count, Setup.Debordement) : TArray<FVector2D>();
	if (Starts.IsValidIndex(Rank))
	{
		const float Yaw = BSArenaSpace::YawToUnreal(FMath::RadiansToDegrees(BSDebordementRules::FacingWallYaw(F.Team)));
		const FVector Up(0.0, 0.0, Body.GetCapsuleComponent()->GetScaledCapsuleHalfHeight() + 2.0);
		Body.SetActorLocationAndRotation(FloorAt(Starts[Rank]) + Up, FRotator(0.f, Yaw, 0.f), false, nullptr, ETeleportType::TeleportPhysics);
		if (AController* Hand = Slot == LocalSlot ? Body.GetController() : nullptr) { Hand->SetControlRotation(FRotator(0.f, Yaw, 0.f)); }
	}
	BSHeroControl::Seat(Body);
	if (Arena.IsValid()) { Arena->LetThrough(Body.GetCapsuleComponent()); }
	Fighters.Add(MoveTemp(F));
}

void ABSNetPvpGuestDirector::HearState(const FBSPvpMirrorState& State)
{
	Told = State;
	bTold = bFresh = true;
}

void ABSNetPvpGuestDirector::HearFact(const FBSPvpEvent& Fact) { Facts.Add(Fact); }

void ABSNetPvpGuestDirector::HearFoe(ABSEnemyBase& Enemy, const FBSPvpMonster& M, bool bLive)
{
	for (int32 I = Marks.Num() - 1; I >= 0; --I)
	{
		if (Marks[I].Id != M.Id) { continue; }
		if (ABSMatchMarker* Mark = Marks[I].Mark.Get()) { Mark->Leave(0.3f); }
		Marks.RemoveAt(I);
	}
	if (Bodies.ContainsByPredicate([&M](const FBody& B) { return B.Id == M.Id; })) { return; } // image du monde : déjà connu
	FBody Body;
	Body.Id = M.Id;
	Body.Enemy = &Enemy;
	Bodies.Add(Body);
	Foes.Add(M);
	if (!FMath::IsNearlyEqual(M.VisualScale, 1.f) && M.VisualScale > 0.f) { Enemy.SetActorScale3D(Enemy.GetActorScale3D() * M.VisualScale); }
	if (bEnded) { Enemy.CustomTimeDilation = 0.f; }
	else if (M.bMiniboss && bLive) { SoundAt(TEXT("pvp_miniboss_emerge"), Enemy.GetActorLocation()); }
}

void ABSNetPvpGuestDirector::HearForm(int32 Slot, const FBSTransformationDef& Form, bool bQuiet)
{
	if (!bQuiet)
	{
		TakeForm(Slot, Form);
		return;
	}
	FBSPvpFighter* F = Fighter(Slot);
	if (!F || !F->Rig.IsValid() || !F->Body.IsValid()) { return; }
	F->Rig->TakeSpecial(Form.Special, Form.Source());
	UBSMatchAuraComponent::Gain(*F->Body, BSVfxMath::HexToLinear(Form.Color, FLinearColor(0.7f, 0.8f, 0.9f)), Form.Scale);
}

void ABSNetPvpGuestDirector::HearHome(int32 Slot, float GuardS)
{
	FBSPvpFighter* F = Fighter(Slot);
	ACharacter* Body = F ? F->Body.Get() : nullptr;
	if (!Body || bEnded) { return; }
	if (GuardS > 0.f)
	{
		F->bDown = false;
		if (F->Badge.IsValid()) { F->Badge->Forget(); }
	}
	if (Slot == LocalSlot)
	{
		const float Yaw = BSArenaSpace::YawToUnreal(FMath::RadiansToDegrees(BSDebordementRules::FacingWallYaw(F->Team)));
		if (AController* Hand = Body->GetController()) { Hand->SetControlRotation(FRotator(F->Rig.IsValid() ? F->Rig->GetStartPitchDeg() : 0.f, Yaw, 0.f)); }
		if (UBSHeroViewComponent* Look = Body->FindComponentByClass<UBSHeroViewComponent>()) { Look->NotePlacedLook(); }
	}
	// Le corps suit l'hôte : les éclats lui sont attachés et arrivent avec lui
	const FVector Feet = Body->GetActorLocation() - FVector(0.0, 0.0, Body->GetCapsuleComponent()->GetScaledCapsuleHalfHeight());
	if (ABSMatchMarker* Mark = ABSMatchMarker::Drop(*GetWorld(), EBSMatchMark::Return, Feet, 0.f, FMath::Max(GuardS, 1.f)))
	{
		Mark->Tint(TeamColor(F->Team));
		Mark->AttachToActor(Body, FAttachmentTransformRules::KeepWorldTransform);
		const UBSHeroEntranceComponent* Show = Body->FindComponentByClass<UBSHeroEntranceComponent>();
		if (Show && Show->GetShow().IsPlaying()) { Mark->HideBeam(); }
		if (GuardS > 0.f && F->Badge.IsValid()) { F->Badge->GuardMark = Mark; }
	}
	UBSAudioSubsystem::Cue(this, TEXT("hero.arrival"), Feet, F->HeroId);
}

void ABSNetPvpGuestDirector::HearBoss(ABSBossBase* Big)
{
	if (!Big || Big == Leaving.Get()) { return; }
	Boss = Big;
	bBossLull = false;
	const FBSPvpFighter* Me = Local();
	if (UBSMatchHeroRig* MyRig = Me ? Me->Rig.Get() : nullptr) { Big->OnShake.AddUniqueDynamic(MyRig, &UBSMatchHeroRig::HandleBossShake); }
}

bool ABSNetPvpGuestDirector::KeepsLeaving(const AActor& Actor) const { return Leaving.IsValid() && Leaving.Get() == &Actor; }

void ABSNetPvpGuestDirector::NoteKill(int32 Slot)
{
	if (FBSPvpFighter* F = Fighter(Slot)) { ++F->Kills; }
}

void ABSNetPvpGuestDirector::HearHurt(const FVector& From)
{
	HurtFrom = From;
	HurtAt = GetWorld()->GetTimeSeconds();
}

bool ABSNetPvpGuestDirector::HurtOrigin(float AgeS, FVector& Out) const
{
	// La réaction prédite ne connaît que le recul : le récit de l'hôte dit d'où venait le coup
	if (HurtAt < 0.0 || GetWorld()->GetTimeSeconds() - HurtAt > static_cast<double>(AgeS) + BSNetPvpGuestImpl::HurtSlackS) { return false; }
	Out = HurtFrom;
	return true;
}

void ABSNetPvpGuestDirector::NoteMate(int32 Slot, int32 Level, bool bAway)
{
	FKnown* Row = Known.FindByPredicate([Slot](const FKnown& K) { return K.Slot == Slot; });
	if (!Row)
	{
		Row = &Known.AddDefaulted_GetRef();
		Row->Slot = Slot;
	}
	Row->Level = FMath::Max(Level, 1);
	if (FBSPvpFighter* F = Fighter(Slot); F && !F->bBot) { F->bRelief = bAway; }
}

void ABSNetPvpGuestDirector::Conclude(EBSPvpWinner Winner, const FString& Reason)
{
	if (bEnded || !Match) { return; }
	if (!Told.bFinished)
	{
		// L'état final s'est perdu : le dernier connu, avec l'issue que dit le bilan
		Told.bFinished = true;
		Told.Winner = Winner;
		Told.Reason = Reason;
	}
	bFresh = true;
	FBSPvpEvent End;
	End.Type = EBSPvpEventType::Decided;
	End.Winner = Told.Winner;
	End.Text = Told.Reason;
	const bool bHeard = Facts.ContainsByPredicate([](const FBSPvpEvent& E) { return E.Type == EBSPvpEventType::Decided; });
	if (!bHeard) { Facts.Add(End); }
	Step(static_cast<float>(BSNetPvpGuestImpl::TickS)); // l'arène se fige tout de suite, sans attendre une image
}

void ABSNetPvpGuestDirector::Freeze()
{
	SetActorTickEnabled(false);
	for (const FBody& B : Bodies)
	{
		if (B.Enemy.IsValid()) { B.Enemy->CustomTimeDilation = 0.f; }
	}
	if (Boss.IsValid()) { Boss->CustomTimeDilation = 0.f; }
}

IBSPvpDesk& ABSNetPvpGuestDirector::Desk() { return NetDesk ? *NetDesk : Super::Desk(); }

void ABSNetPvpGuestDirector::Abandon()
{
	if (OnAbandon) { OnAbandon(); }
}

// --- Déroulé ----------------------------------------------------------------------------------------------------------

void ABSNetPvpGuestDirector::BeginPlay()
{
	Super::BeginPlay();
	for (int32 I = 0; I < 2; ++I)
	{
		ABSPvpFanal* Tower = Fanals[I].Get();
		if (!Tower) { continue; }
		// La pierre répond au contact, à la cadence de l'hôte ; ce qu'elle perd vient de lui
		Tower->OnStruck.Unbind();
		Tower->OnStruck.BindWeakLambda(this, [this, I](EBSPvpTeam Team, AActor* Attacker)
		{
			const UBSPvpHeroTag* Tag = UBSPvpHeroTag::Of(Attacker);
			const bool bCounts = Match && !bEnded && Tag && Tag->Team != Team && Match->Breach().bOpen
				&& Taps[I].Admit(Tag->Slot, Match->Clock(), Setup.Match.FanalHitsPerS);
			return bCounts ? 1.f : 0.f;
		});
	}
}

void ABSNetPvpGuestDirector::Tick(float DeltaSeconds)
{
	if (!Match && (!bTold || Fighters.Num() == 0))
	{
		return; // les autres chargent encore : rien ne presse, et ce n'est pas une panne
	}
	if (SlowUntil >= 0.0 && GetWorld()->GetRealTimeSeconds() < SlowUntil) { UGameplayStatics::SetGlobalTimeDilation(this, BSPvpEndModel::SlowK); }
	Super::Tick(DeltaSeconds);
}

bool ABSNetPvpGuestDirector::TryStart()
{
	for (FBSPvpFighter& F : Fighters)
	{
		if (!F.Rig.IsValid() && F.Body.IsValid()) { F.Rig = UBSMatchHeroRig::Of(F.Body.Get()); }
		if (!F.Rig.IsValid() || !F.Rig->IsReady()) { return false; }
	}
	Match = MakeUnique<FBSPvpMatch>(Setup);
	for (FBSPvpFighter& F : Fighters) { WireGuest(F); }
	Outline->Prepare(TeamColor(LocalTeam()));
	for (const FBSPvpFighter& F : Fighters)
	{
		if (F.Slot != LocalSlot && F.Body.IsValid()) { Outline->Follow(*F.Body, F.Team == LocalTeam()); }
	}
	if (UBSBossStage* Stage = GetWorld()->GetSubsystem<UBSBossStage>())
	{
		Stage->bUseDoor = false;
		Stage->FocusWithinCm = Setup.Debordement.PitRadius * 100.f;
	}
	UE_LOG(LogBestSlayer, Log, TEXT("PvP : partie de l'hôte suivie, emplacement %d"), LocalSlot);
	return true;
}

void ABSNetPvpGuestDirector::WireGuest(FBSPvpFighter& F)
{
	const int32 Slot = F.Slot;
	if (UBSPvpHeroTag* Tag = F.Badge.Get())
	{
		Tag->Rules = Setup.Combat;
		Tag->Mirror = [Weak = TWeakObjectPtr<ABSNetPvpGuestDirector>(this), Slot](const FBSHitPacket& Packet)
		{
			return Weak.IsValid() ? Weak->Foresee(Slot, Packet) : 0;
		};
	}
	if (Slot == LocalSlot || !F.Body.IsValid()) { return; } // son arrivée est jouée par ses commandes (ABSNetGuestController)
	UBSHeroEntranceComponent* Show = bResumed ? nullptr : F.Body->FindComponentByClass<UBSHeroEntranceComponent>();
	if (Show) { Show->BeginEntrance(); }
	if (F.Team == LocalTeam()) { return; } // un allié a déjà ses effets, en retrait (BSNetMateFx::Follow)
	ABSVfxWorld::Accompany(*GetWorld(), *F.Body);
	UBSPvpFighterEcho::Attach(*F.Body, *F.Rig);
}

int32 ABSNetPvpGuestDirector::Foresee(int32 Slot, const FBSHitPacket& Packet) const
{
	const UBSPvpHeroTag* By = UBSPvpHeroTag::Of(Packet.Source.Get());
	const FBSPvpFighter* Struck = FindFighter(Slot);
	FBSNetForeseen* Book = FBSNetForeseen::Current();
	if (bEnded || !Book || !By || By->Slot != LocalSlot || !Struck || !Struck->Body.IsValid()) { return 0; }
	const FString Tag = Packet.TagName.IsNone() ? FString(BSHeroTags::Name(Packet.Tag)) : Packet.TagName.ToString();
	if (!FBSNetForeseen::IsGesture(Tag)) { return 0; }
	// Sous le nom que l'hôte emploiera pour le confirmer
	Book->Note(Struck->Body->GetUniqueID(), BSNetEvents::HitTags()[BSNetEvents::HitTagOf(Tag, false)]);
	return 1;
}

void ABSNetPvpGuestDirector::Step(float Dt)
{
	using namespace BSNetPvpGuestImpl;
	if (bEnded || !Match) { return; }
	if (bFresh)
	{
		bFresh = false;
		Match->FollowMirror(Told);
		for (FBSPvpFighter& F : Fighters)
		{
			// Le compte de l'hôte : un joueur revenu en cours de partie n'a pas vu toutes les éliminations
			if (Told.bFinished && !Told.Players.IsEmpty() && F.Slot >= 1 && F.Slot <= 4) { F.Kills = Told.Kills[F.Slot - 1]; }
		}
	}
	const double Now = HostTick ? HostTick() : 0.0;
	if (Now > 0.0)
	{
		Reached = Now < Reached - SlackTicks ? Now : FMath::Max(Now, Reached);
		Match->GlideTo(Reached);
		if (!bGlided)
		{
			bGlided = true;
			const FBSBreachState& B = Match->Breach();
			if ((B.bOpen || B.bWarn) && Arena.IsValid()) { Arena->SetBreaches(B.bOpen, B.bWarn); }
		}
	}
	ShowParty();
	ShowFoes();
	const TArray<FBSPvpEvent> Heard = MoveTemp(Facts);
	Facts.Reset();
	for (const FBSPvpEvent& E : Heard) { Match->HearFact(E); }
	PlayAll(Match->TakeEvents());
	if (bEnded) { return; }
	SyncTags();
	SyncCourt();
	for (const FBSPvpAsk& Ask : Match->TakeAsks())
	{
		if (OnAsk) { OnAsk(Ask); }
	}
}

void ABSNetPvpGuestDirector::ShowParty()
{
	TArray<FBSPvpHero> Party;
	for (FBSPvpFighter& F : Fighters)
	{
		const ACharacter* Body = F.Body.Get();
		const UBSMatchHeroRig* Rig = F.Rig.Get();
		if (!Body || !Rig) { continue; }
		const bool bWasDown = F.bDown;
		F.bDown = Rig->IsDead();
		if (F.bDown && !bWasDown && F.Badge.IsValid()) { F.Badge->Fall(); }
		const float Back = F.Slot >= 1 && F.Slot <= 4 ? Told.BackAt[F.Slot - 1] : -1.f;
		if (F.bDown) { F.BackAt = Back >= 0.f ? Back : Match->Clock() + Match->RespawnSeconds(F.Slot); }
		const FKnown* Row = Known.FindByPredicate([&F](const FKnown& K) { return K.Slot == F.Slot; });
		FBSPvpHero H;
		H.Slot = F.Slot;
		H.Team = F.Team;
		H.At = GroundOf(*Body);
		H.bAlive = !F.bDown;
		H.bBot = F.IsDriven();
		H.Level = Row ? static_cast<float>(Row->Level) : 1.f;
		H.Health = Rig->GetHealth();
		H.MaxHealth = Rig->GetMaxHealth();
		H.RadiusM = Body->GetCapsuleComponent()->GetScaledCapsuleRadius() / 100.f;
		Party.Add(H);
	}
	Match->SetHeroes(Party);
}

void ABSNetPvpGuestDirector::ShowFoes()
{
	for (int32 I = Bodies.Num() - 1; I >= 0; --I)
	{
		const ABSEnemyBase* Enemy = Bodies[I].Enemy.Get();
		if (!Enemy || Enemy->IsDead())
		{
			const int32 Gone = Bodies[I].Id;
			Foes.RemoveAll([Gone](const FBSPvpMonster& M) { return M.Id == Gone; });
			Bodies.RemoveAt(I);
			continue;
		}
		if (FBSPvpMonster* M = Foes.FindByPredicate([this, I](const FBSPvpMonster& X) { return X.Id == Bodies[I].Id; }))
		{
			M->At = GroundOf(*Enemy);
			M->RadiusM = Enemy->GetCapsuleComponent()->GetScaledCapsuleRadius() / 100.f;
		}
	}
	Match->ShowMonsters(Foes);
}

void ABSNetPvpGuestDirector::SyncTags()
{
	const bool bOpen = Match->Breach().bOpen;
	for (FBSPvpFighter& F : Fighters)
	{
		UBSPvpHeroTag* Tag = F.Badge.Get();
		if (!Tag || !F.Body.IsValid()) { continue; }
		Tag->bDuelOpen = bOpen && !F.bDown;
		Tag->Watch(static_cast<int32>(Reached));
	}
}

void ABSNetPvpGuestDirector::SyncCourt()
{
	using namespace BSNetPvpGuestImpl;
	ABSPvpEffects* Fx = ABSPvpEffects::Ensure(*GetWorld());
	for (int32 I = 0; I < 2; ++I)
	{
		const EBSPvpTeam Team = BSPvpTeams::At(I);
		const bool bHeavy = Match->CurseLeft(Team, Heavy) > 0.f;
		if (bHeavy != bHeavyShown[I])
		{
			bHeavyShown[I] = bHeavy;
			for (const FBSPvpFighter& F : Fighters)
			{
				// Le joug se voit ; la lourdeur elle-même arrive avec les vitesses que l'hôte donne aux héros
				if (Fx && F.Team == Team) { Fx->SetYoke(F.Body.Get(), bHeavy, TeamColor(BSDebordementRules::Other(Team))); }
			}
		}
	}
	const bool bFog = Match->CurseLeft(LocalTeam(), Fog) > 0.f;
	if (bFog != bFogShown)
	{
		bFogShown = bFog;
		SetCurse(LocalTeam(), Fog, bFog);
	}
	for (const FBSPvpGift& G : Match->Gifts())
	{
		const bool bLaid = Gifts.ContainsByPredicate([&G](const TWeakObjectPtr<ABSPvpGift>& Box) { return Box.IsValid() && Box->GetGiftId() == G.Id; });
		if (bLaid || GiftsGone.Contains(G.Id)) { continue; }
		FBSPvpEvent Laid;
		Laid.Type = EBSPvpEventType::GiftDropped;
		Laid.Id = G.Id;
		Laid.Team = G.Target;
		Laid.At = G.At;
		DropGift(Laid);
	}
	bSpotOn = Match->IsBossAlive();
}

void ABSNetPvpGuestDirector::Play(const FBSPvpEvent& E)
{
	using namespace BSNetPvpGuestImpl;
	switch (E.Type)
	{
	case EBSPvpEventType::WaveStarted:
		if (E.Team == LocalTeam()) { bBossLull = false; }
		return;
	case EBSPvpEventType::ZoneCleared:  // le butin et la prime arrivent de l'hôte
	case EBSPvpEventType::CurseChanged: // SyncCourt
	case EBSPvpEventType::MonsterArrived:
	case EBSPvpEventType::ReturnHero:
	case EBSPvpEventType::BossOffer:
	case EBSPvpEventType::GrantGold:
		return;
	case EBSPvpEventType::GiftDropped:
		if (!GiftsGone.Contains(E.Id) && !Gifts.ContainsByPredicate([&E](const TWeakObjectPtr<ABSPvpGift>& Box) { return Box.IsValid() && Box->GetGiftId() == E.Id; })) { DropGift(E); }
		return;
	case EBSPvpEventType::GiftOpened:
	case EBSPvpEventType::GiftRemoved:
		GiftsGone.Add(E.Id);
		Super::Play(E);
		return;
	case EBSPvpEventType::GiftExploded:
	{
		GiftsGone.Add(E.Id);
		ShowBlast(E);
		FBSPvpEvent Gone;
		Gone.Type = EBSPvpEventType::GiftRemoved;
		Gone.Id = E.Id;
		Super::Play(Gone);
		return;
	}
	case EBSPvpEventType::BossSpawned:
	{
		const FVector Feet = FloorAt(FVector2D::ZeroVector);
		if (ABSMatchMarker* Mark = ABSMatchMarker::Drop(*GetWorld(), EBSMatchMark::Spawn, Feet, BossMarkYaw, 0.f, false, BossMarkScale)) { Mark->Leave(BossMarkS); }
		SoundAt(TEXT("boss_spawn"), Feet);
		bSpotOn = true;
		return;
	}
	case EBSPvpEventType::BossDefeated:
		if (UBSBossStage* Stage = GetWorld()->GetSubsystem<UBSBossStage>()) { Stage->AddShake(Stage->Felt(0.7f, FloorAt(FVector2D::ZeroVector))); }
		Super::Play(E);
		return;
	default:
		Super::Play(E);
	}
}

void ABSNetPvpGuestDirector::ShowBlast(const FBSPvpEvent& E)
{
	// Souffle, son et secousse d'ici ; les blessures et le recul sont ceux de l'hôte
	const FVector Feet = FloorAt(E.At);
	const FVector At = Feet + FVector(0.0, 0.0, BSNetPvpGuestImpl::BlastUpCm);
	const float Radius = E.Extra * 100.f;
	ABSVfxWorld::PetardExplode(this, At, Radius);
	if (ABSPvpEffects* Fx = ABSPvpEffects::Ensure(*GetWorld())) { Fx->PlayDust(Feet, Radius, 1.1f); }
	SoundAt(TEXT("petard_explosion"), At);
	const FBSPvpFighter* Me = Local();
	UBSBossStage* Stage = GetWorld()->GetSubsystem<UBSBossStage>();
	if (Stage && Me && Me->Body.IsValid() && FVector::Dist2D(Me->Body->GetActorLocation(), At) < Radius * 5.f) { Stage->AddShake(0.45f); }
}
