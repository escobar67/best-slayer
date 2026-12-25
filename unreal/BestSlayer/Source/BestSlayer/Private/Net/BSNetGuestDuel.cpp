// Débordement chez l'invité : ce que FBSNetGuestWorld donne à son directeur (ABSNetPvpGuestDirector) et au comptoir du HUD.
#include "Net/BSNetGuestWorld.h"

#include "Enemies/BSEnemyBase.h"
#include "Bosses/BSBossBase.h"
#include "EngineUtils.h"
#include "GameFramework/Character.h"
#include "Match/BSMatchHeroRig.h"
#include "Net/BSNetMateFx.h"
#include "Net/BSNetPvpDesk.h"
#include "Net/BSNetPvpGuestDirector.h"
#include "Net/BSNetPvpMirror.h"
#include "Net/BSNetReplicaActors.h"
#include "Net/BSNetSpace.h"
#include "PvP/BSDebordementRules.h"
#include "PvP/BSPvpFanalActor.h"

bool FBSNetGuestWorld::SeatDuel(UWorld& InWorld, ACharacter& Body)
{
	for (TActorIterator<ABSNetPvpGuestDirector> It(&InWorld); It; ++It) { Duel = *It; break; }
	ABSNetPvpGuestDirector* Lead = Duel.Get();
	if (!Lead) { return false; }
	Counter = MakeUnique<FBSNetPvpDesk>(*this);
	Counter->Open(InWorld, HeroId, Setup.MySlot);
	Lead->NetDesk = Counter.Get();
	Lead->HostTick = [this]() { return Session && Predictor && Board.bRunning ? Session->PredictedHostTick(Predictor->LastTick()) : 0.0; };
	Lead->OnAbandon = [this]() { Hooks.LeaveGuestMatch(); };
	Lead->OnAsk = [this](const FBSPvpAsk& Ask)
	{
		if (!Session) { return; }
		FBSNetRequest Send;
		Send.Kind = FBSNetRequest::EKind::PvpSend;
		Send.Text = Ask.Kind;
		Send.Extra = Ask.Affix;
		Session->Request(Send);
	};
	int32 Count[2] = {0, 0};
	int32 Rank[2] = {0, 0};
	for (const FBSNetPlayer& P : Setup.Players) { ++Count[BSPvpTeams::Index(BSPvpTeams::ForSlot(P.Slot))]; }
	for (const FBSNetPlayer& P : Setup.Players)
	{
		const int32 Team = BSPvpTeams::Index(BSPvpTeams::ForSlot(P.Slot));
		if (ACharacter* Hero = P.Slot == Setup.MySlot ? &Body : GetHeroOf(P.Slot))
		{
			Lead->SeatFromNet(P.Slot, P.HeroId, P.bBot, *Hero, Rank[Team], Count[Team]);
			if (FPuppet* Mate = FindMate(P.Slot)) { Mate->Yaw = BSNetSpace::YawToRad(Hero->GetActorRotation().Yaw); }
		}
		++Rank[Team];
	}
	return true;
}

void FBSNetGuestWorld::LeaveDuel()
{
	if (ABSNetPvpGuestDirector* Lead = Duel.Get())
	{
		Lead->HostTick = nullptr;
		Lead->OnAbandon = nullptr;
		Lead->OnAsk = nullptr;
		Lead->NetDesk = nullptr;
	}
	Duel.Reset();
	Counter.Reset();
	DuelForms.Reset();
}

void FBSNetGuestWorld::StepDuel(float DeltaSeconds)
{
	ABSNetPvpGuestDirector* Lead = Duel.Get();
	if (!Lead) { return; }
	for (const FBSNetMate& M : Board.Mates) { Lead->NoteMate(M.Slot, M.Slot == Setup.MySlot ? Mine.Level : M.Level, M.bAway); }
	const ACharacter* Hero = Local.GetHero();
	const FBSPvpFighter* Me = Lead->Local();
	if (Counter && Hero && Me)
	{
		const double Side = static_cast<double>(BSDebordementRules::Side(Me->Team));
		Counter->Step(DeltaSeconds, !Local.IsDead(), (Hero->GetActorLocation().X - Lead->GetActorLocation().X) * Side > 0.0);
	}
}

bool FBSNetGuestWorld::IsNewForm(int32 Slot, const FString& Id)
{
	const FString Key = FString::Printf(TEXT("%d|%s"), Slot, *Id);
	if (DuelForms.Contains(Key)) { return false; }
	DuelForms.Add(Key);
	return true;
}

void FBSNetGuestWorld::DuelEvent(const FBSNetEvent& E, bool bLive)
{
	ABSNetPvpGuestDirector* Lead = Duel.Get();
	if (!Lead) { return; }
	if (E.Type == EBSNetEvent::Pvp)
	{
		FBSPvpMirrorState State;
		if (E.Fields.Num() > 0 && BSNetPvpMirror::Decode(E.Fields[0].X, State)) { Lead->HearState(State); }
		return;
	}
	const FString Kind = E.TextAt(0);
	if (Kind == TEXT("foe"))
	{
		ABSEnemyBase* Enemy = Cast<ABSEnemyBase>(ActorOf(E.IntAt(1)));
		if (!Enemy) { return; }
		FBSPvpMonster M;
		M.Id = E.IntAt(2);
		M.Entry.TypeId = Enemy->EnemyId.ToString();
		if (const FBSNetFoe* Face = FBSNetFoe::Of(Enemy)) { M.Entry.bElite = Face->IsElite(); }
		M.Zone = E.FlagAt(3) ? EBSPvpTeam::Bleu : EBSPvpTeam::Rouge;
		M.bSent = E.FlagAt(4);
		M.Sender = BSDebordementRules::Other(M.Zone);
		M.bMiniboss = E.FlagAt(5);
		M.VisualScale = FMath::Clamp(E.NumAt(6), 0.2f, 5.f);
		Lead->HearFoe(*Enemy, M, bLive);
		return;
	}
	if (Kind == TEXT("form"))
	{
		const FBSTransformationDef* Form = GetProgression() ? Forms.Find(E.TextAt(2)) : nullptr;
		if (Form && IsNewForm(E.IntAt(1), Form->Id)) { Lead->HearForm(E.IntAt(1), *Form, !bLive); }
		return;
	}
	if (!bLive)
	{
		// Une image du monde ne rejoue pas ce qui est passé ; elle rappelle les objets pris et les états encore portés
		FBSPvpEvent Recall;
		if (BSNetPvpMirror::ReadFact(E, Recall) && BSNetPvpMirror::IsRecall(Recall)) { Lead->HearFact(Recall); }
		return;
	}
	if (Kind == TEXT("forge")) { Lead->HearForge(E.IntAt(1), E.FlagAt(2)); }
	else if (Kind == TEXT("home"))
	{
		if (E.IntAt(1) == Setup.MySlot && Predictor) { Predictor->Restart(); } // il a été déplacé par l'hôte, pas par ses commandes
		Lead->HearHome(E.IntAt(1), E.NumAt(2));
	}
	else if (Kind == TEXT("fact"))
	{
		FBSPvpEvent Fact;
		if (!BSNetPvpMirror::ReadFact(E, Fact)) { return; }
		if (Fact.Type == EBSPvpEventType::FanalHit && Fact.Slot == Setup.MySlot)
		{
			// Ses coups sur la pierre ne passent pas par les coups répliqués : le chiffre suit la perte jugée par l'hôte
			FBSNetHit Mine1;
			Mine1.Amount = 1;
			if (const ABSPvpFanal* Tower = Lead->GetFanal(Fact.Team)) { ShowOwnNumber(*Tower, Mine1); }
		}
		Lead->HearFact(Fact);
	}
}

void FBSNetGuestWorld::ShowDuelHit(const FBSNetHit& Hit)
{
	// Coup entre héros, vu de son auteur ; ce que perd la victime arrive à part, sans auteur
	ACharacter* Struck = GetHeroOf(-Hit.Target);
	if (!Struck || Hit.Amount <= 0) { return; }
	if (Hit.Attacker == Setup.MySlot)
	{
		PlayOwnHit(*Struck, Hit);
		return;
	}
	const FPuppet* By = FindMate(Hit.Attacker);
	ACharacter* Body = By ? By->Body.Get() : nullptr;
	UBSMatchHeroRig* Rig = By ? By->Driver.GetRig() : nullptr;
	if (Body && Rig) { BSNetMateFx::Landed(*Body, *Rig, HitOf(*Body, *Struck, Hit), (Hit.Flags & FBSNetHit::Heavy) != 0); }
}

bool FBSNetGuestWorld::DuelWon(const FBSNetEnded& Ended) const
{
	return Ended.PvpWinner != 0 && Ended.PvpWinner == static_cast<int32>(BSPvpTeams::ForSlot(Setup.MySlot) == EBSPvpTeam::Rouge ? EBSPvpWinner::Rouge : EBSPvpWinner::Bleu);
}
