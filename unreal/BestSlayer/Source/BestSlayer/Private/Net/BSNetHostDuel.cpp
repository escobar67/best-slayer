// Débordement en ligne, côté hôte (portage de debordement_host.gd et de net_tick.gd > relève). La partie reste celle du directeur PvP :
// ici, on prête ses héros aux invités, on juge leurs coups là où ils voyaient l'adversaire, et on leur raconte la partie.
#include "Net/BSNetHostWorld.h"

#include "BestSlayer.h"
#include "Enemies/BSEnemyBase.h"
#include "Engine/World.h"
#include "EngineUtils.h"
#include "GameFramework/Character.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "Match/BSMatchHeroRig.h"
#include "Net/BSNetMateFx.h"
#include "Net/BSNetPvp.h"
#include "Net/BSNetPvpMirror.h"
#include "Net/BSNetReplicator.h"
#include "Net/BSNetSpace.h"
#include "Progression/BSProgressionSubsystem.h"
#include "PvP/BSPvpDirector.h"
#include "PvP/BSPvpHeroes.h"

namespace BSNetHostDuelImpl
{
	/** Fermeture de Brèche : ticks pardonnés au coup d'un invité. */
	constexpr int32 BreachSlackTicks = 2;
	/** Écart (cm) sous lequel la place passée vaut la place présente. */
	constexpr double SameCm = 1.0;
	FBSNetEvent PvpEvent(const TCHAR* Kind) { return FBSNetEvent(EBSNetEvent::PvpEvent).Text(Kind); }
}

// --- Entrée et sortie -------------------------------------------------------------------------------------------------

bool FBSNetHostWorld::JoinDuel(UWorld& InWorld)
{
	ABSPvpDirector* Found = nullptr;
	for (TActorIterator<ABSPvpDirector> It(&InWorld); It; ++It) { Found = *It; }
	const FBSPvpFighter* Mine = Found && Found->GetMatch() ? Found->Local() : nullptr;
	if (!Mine || !Mine->Body.IsValid() || !Mine->Rig.IsValid())
	{
		return false; // le voile, ou des héros pas encore prêts
	}
	World = &InWorld;
	Duel = Found;
	bAttached = true;
	bDropsTold = false;
	for (const FBSPvpFighter& F : Found->GetFighters()) { SeatFighter(F); }
	ListenLoot();
	BSNetMateFx::KeepEars(*Mine->Body);
	Found->Witness = this;
	return true;
}

void FBSNetHostWorld::SeatFighter(const FBSPvpFighter& Fighter)
{
	ACharacter* Body = Fighter.Body.Get();
	if (!Body) { return; }
	TUniquePtr<FSeat> Seat = MakeUnique<FSeat>();
	Seat->Slot = Fighter.Slot;
	Seat->HeroId = Fighter.HeroId;
	Seat->Body = Body;
	Seat->bRemote = !Fighter.bBot && Fighter.Slot != LocalSlot;
	Seat->Last.Yaw = BSNetSpace::YawToRad(Body->GetActorRotation().Yaw);
	if (!Seat->bRemote || !HoldFighter(*Seat, true)) { Seat->Driver.Watch(*Body); }
	Subscribe(*Seat);
	UBSMatchHeroRig* Rig = Seat->Driver.GetRig();
	if (Rig)
	{
		Rig->TakeCommands(); // ce qu'il a fait avant la partie ne regarde personne
		Seat->SeenHealth = Rig->GetHealth();
	}
	Seats.Add(MoveTemp(Seat));
}

bool FBSNetHostWorld::HoldFighter(FSeat& Seat, bool bHold)
{
	ACharacter* Body = Seat.Body.Get();
	if (!Body) { return false; }
	if (!bHold)
	{
		Seat.Driver.Release();
		if (Seat.Holder.IsValid()) { Seat.Holder->UnPossess(); }
		Body->GetCharacterMovement()->bRunPhysicsWithNoController = true;
		return Seat.Driver.Watch(*Body);
	}
	if (!Seat.Holder.IsValid() && World.IsValid())
	{
		FActorSpawnParameters Params;
		Params.ObjectFlags |= RF_Transient;
		Seat.Holder = World->SpawnActor<ABSNetPuppetController>(ABSNetPuppetController::StaticClass(), Body->GetActorTransform(), Params);
	}
	if (!Seat.Holder.IsValid()) { return false; }
	Seat.Holder->Possess(Body);
	return Seat.Driver.Take(*Body);
}

void FBSNetHostWorld::RelieveSeat(FSeat& Seat, bool bAbsent)
{
	if (Seat.bAbsent == bAbsent) { return; }
	if (bAbsent) { LandHeldHits(Seat, true); } // un coup déjà porté reste porté
	Seat.bAbsent = bAbsent;
	Seat.Grace.Clear();
	Seat.bChoosing = Seat.bAtForge = false;
	Seat.Last = FBSNetInputFrame();
	if (const ACharacter* Body = Seat.Body.Get()) { Seat.Last.Yaw = BSNetSpace::YawToRad(Body->GetActorRotation().Yaw); }
	// Ni abri ni invulnérabilité : au Débordement, se couper ne doit jamais sauver personne
	if (!HoldFighter(Seat, !bAbsent)) { UE_LOG(LogBestSlayer, Error, TEXT("Réseau : le héros du joueur %d ne change pas de main"), Seat.Slot); }
	if (UBSMatchHeroRig* Rig = Seat.Driver.GetRig()) { Rig->TakeCommands(); }
	if (ABSPvpDirector* P = Duel.Get()) { P->SetRelief(Seat.Slot, bAbsent); }
}

void FBSNetHostWorld::QuitDuel(bool bOver, bool bAlive)
{
	ABSPvpDirector* P = Duel.Get();
	if (P) { P->Witness = nullptr; }
	for (const TUniquePtr<FSeat>& S : Seats)
	{
		Unsubscribe(*S);
		if (!bAlive || !S->bRemote) { continue; }
		HoldFighter(*S, false);
		if (S->Holder.IsValid()) { S->Holder->Destroy(); }
		// Session fermée en pleine partie : l'hôte la finit, un bot à la place de chaque invité
		if (P && !bOver) { P->SetBot(S->Slot); }
	}
}

// --- Gestes des invités -----------------------------------------------------------------------------------------------

void FBSNetHostWorld::PlayPast(FSeat& Seat, const FBSNetInputFrame& Frame)
{
	const ABSPvpDirector* P = Duel.Get();
	const FBSNetPvpRewind* Past = P && Session ? Session->Rewind() : nullptr;
	if (!Past || Past->TicksOf(Seat.Slot) <= 0)
	{
		Seat.Driver.Play(Frame);
		return;
	}
	struct FMoved
	{
		TWeakObjectPtr<ACharacter> Body;
		TWeakObjectPtr<UBSPvpHeroTag> Badge;
		FVector ShiftCm = FVector::ZeroVector;
		bool bOpen = false;
	};
	TArray<FMoved> Back;
	const EBSPvpTeam Mine = BSPvpTeams::ForSlot(Seat.Slot);
	for (const TUniquePtr<FSeat>& S : Seats)
	{
		UBSPvpHeroTag* Badge = BSPvpTeams::ForSlot(S->Slot) != Mine ? UBSPvpHeroTag::Of(S->Body.Get()) : nullptr;
		if (!Badge || S->bDown) { continue; }
		FMoved M;
		M.Body = S->Body;
		M.Badge = Badge;
		M.bOpen = Badge->bDuelOpen;
		const FVector Now = S->Driver.Position();
		const FVector Shift = BSNetSpace::ToCm(Past->PastPosition(S->Slot, Seat.Slot, Now)) - BSNetSpace::ToCm(Now);
		if (Shift.Size() > BSNetHostDuelImpl::SameCm)
		{
			M.ShiftCm = Shift;
			S->Body->SetActorLocation(S->Body->GetActorLocation() + Shift, false, nullptr, ETeleportType::TeleportPhysics);
		}
		Badge->bSeenOpen = M.bOpen || Past->WasOpenLately(BSNetHostDuelImpl::BreachSlackTicks); // son horloge vise ce tick, à la gigue près
		Badge->bDuelOpen = Badge->bSeenOpen;
		Back.Add(M);
	}
	Seat.Driver.Play(Frame);
	for (const FMoved& M : Back)
	{
		if (UBSPvpHeroTag* Badge = M.Badge.Get())
		{
			Badge->bSeenOpen = false;
			Badge->bDuelOpen = M.bOpen;
		}
		// Ce que le coup lui a fait (recul) reste : seul le décalage est repris
		if (M.Body.IsValid() && !M.ShiftCm.IsZero()) { M.Body->SetActorLocation(M.Body->GetActorLocation() - M.ShiftCm, false, nullptr, ETeleportType::TeleportPhysics); }
	}
}

bool FBSNetHostWorld::IsDuelOver() const
{
	const ABSPvpDirector* P = Duel.Get();
	return P && P->GetMatch() && P->GetMatch()->IsFinished();
}

FString FBSNetHostWorld::SendPvp(int32 Slot, const FString& Kind, const FString& Affix)
{
	const ABSPvpDirector* P = Duel.Get();
	const FSeat* S = FindSeat(Slot);
	if (!P || !P->GetMatch() || !S || !S->bRemote || S->bAbsent) { return FString(TEXT("match_over")); }
	// L'équipe vient de son emplacement, jamais de son message
	const EBSPvpTeam Team = BSPvpTeams::ForSlot(Slot);
	const FBSPvpSendResult Sent = Kind.IsEmpty() ? P->GetMatch()->ConfirmSend(Team, Slot) : P->GetMatch()->RequestSend(Team, Kind, Affix, Slot);
	return Sent.bOk || Sent.Reason == EBSPvpRefusal::None ? FString() : FString::FromInt(static_cast<int32>(Sent.Reason));
}

// --- Relevé -----------------------------------------------------------------------------------------------------------

FBSNetEvent FBSNetHostWorld::DescribeFoe(int32 Id, const ABSEnemyBase& Enemy) const
{
	const ABSPvpDirector* P = Duel.Get();
	const FBSPvpMonster* M = P ? P->MonsterOf(Enemy) : nullptr;
	if (!M) { return FBSNetEvent(); }
	return BSNetHostDuelImpl::PvpEvent(TEXT("foe")).Int(Id).Int(M->Id).Flag(M->Zone == EBSPvpTeam::Bleu).Flag(M->bSent).Flag(M->bMiniboss).Num(M->VisualScale);
}

void FBSNetHostWorld::ScanDuel(int64 Tick)
{
	FBSNetReplicator& R = *Session->World();
	const FBSPvpMatch* Match = Duel.IsValid() ? Duel->GetMatch() : nullptr;
	if (!Match) { return; }
	ScanOffers();
	ScanPaces(Tick);

	TArray<FBSNetPositionHistory::FEntry> Places;
	const UBSProgressionSubsystem* P = Progress();
	const FBSRunProgression* Run = P ? P->GetRun() : nullptr;
	FBSNetEvent Team(EBSNetEvent::Team);
	for (const TUniquePtr<FSeat>& S : Seats)
	{
		FBSNetPositionHistory::FEntry At;
		At.Id = S->Slot;
		At.Pos = S->Driver.Position();
		if (!S->bDown) { Places.Add(At); }
		const FBSPlayerProgress* Player = Run ? Run->Player(S->Slot) : nullptr;
		Team.Int(S->Slot).Int(Player ? FMath::Clamp(Player->Level, 0, 999) : 0).Int(Run ? FMath::Clamp(Run->Offers().OpenCount(S->Slot), 0, 99) : 0);
	}
	if (Run) { R.SetTeam(Team); }
	if (FBSNetPvpRewind* Past = Session->Rewind()) { Past->Record(Tick, Places, Match->Breach().bOpen); }

	const uint32 Now = static_cast<uint32>(Tick);
	if (R.IsPvpDue(Now) || Match->IsFinished())
	{
		FBSPvpMirrorState State = Match->ReadMirror(Tick);
		for (const FBSPvpFighter& F : Duel->GetFighters())
		{
			if (F.Slot < 1 || F.Slot > 4) { continue; }
			// Le directeur seul sait quand un héros à terre revient, et qui a éliminé quoi
			if (F.bDown) { State.BackAt[F.Slot - 1] = F.BackAt; }
			if (State.bFinished) { State.Kills[F.Slot - 1] = F.Kills; }
		}
		R.SetPvp(Now, BSNetPvpMirror::Encode(State), BSNetPvpMirror::KeyOf(State), State.bFinished);
	}
}

bool FBSNetHostWorld::EndDuel()
{
	const FBSPvpMatch* Match = Duel.IsValid() ? Duel->GetMatch() : nullptr;
	if (!Match || !Match->IsFinished()) { return false; }
	FBSNetEnded Result;
	const EBSPvpWinner Winner = Match->GetWinner();
	// Résultat lu par l'hôte ; chaque invité tire le sien de l'équipe gagnante
	Result.Result = Winner == EBSPvpWinner::Rouge ? FBSNetEnded::EResult::Won : FBSNetEnded::EResult::Lost;
	Result.PvpWinner = static_cast<int32>(Winner);
	Result.PvpReason = Match->GetEndReason();
	Result.Reason = Result.PvpReason;
	Session->MatchEnded(Result);
	Detach(true);
	return true;
}

// --- Ce que le directeur vient de jouer -------------------------------------------------------------------------------

void FBSNetHostWorld::PvpPlayed(const FBSPvpEvent& E)
{
	FBSNetReplicator* R = Session ? Session->World() : nullptr;
	if (R && FBSPvpMatch::IsTold(E.Type)) { R->Push(BSNetPvpMirror::Fact(E)); }
}

void FBSNetHostWorld::PvpForged(int32 Slot, bool bGreat)
{
	if (FBSNetReplicator* R = Session ? Session->World() : nullptr) { R->Push(BSNetHostDuelImpl::PvpEvent(TEXT("forge")).Int(Slot).Flag(bGreat)); }
}

void FBSNetHostWorld::PvpFormed(int32 Slot, const FBSTransformationDef& Form)
{
	FSeat* S = FindSeat(Slot);
	if (!S) { return; }
	S->Forms.Add(Form.Id); // redite à un joueur qui revient (PublishLasting)
	if (FBSNetReplicator* R = Session ? Session->World() : nullptr) { R->Push(BSNetHostDuelImpl::PvpEvent(TEXT("form")).Int(Slot).Text(Form.Id)); }
}

void FBSNetHostWorld::PvpPlaced(int32 Slot, float GuardS)
{
	FSeat* S = FindSeat(Slot);
	if (!S) { return; }
	S->Grace.Clear(); // un coup reçu ailleurs ne le suit pas chez lui
	if (GuardS > 0.f && World.IsValid())
	{
		S->Grace.Protect(World->GetTimeSeconds() + GuardS);
		S->bDown = false;
		if (const UBSMatchHeroRig* Rig = S->Driver.GetRig()) { S->SeenHealth = Rig->GetHealth(); }
	}
	S->Last.Yaw = S->Body.IsValid() ? BSNetSpace::YawToRad(S->Body->GetActorRotation().Yaw) : S->Last.Yaw;
	if (FBSNetReplicator* R = Session ? Session->World() : nullptr) { R->Push(BSNetHostDuelImpl::PvpEvent(TEXT("home")).Int(Slot).Num(GuardS)); }
}
