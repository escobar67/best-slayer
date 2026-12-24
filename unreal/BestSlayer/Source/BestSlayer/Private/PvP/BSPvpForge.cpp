#include "PvP/BSPvpForge.h"

#include "BestSlayer.h"
#include "Data/BSGamePaths.h"
#include "Engine/World.h"
#include "Hero/Common/BSFlatJsonLoader.h"
#include "Hub/BSForgeSubsystem.h"
#include "Match/BSMatchHeroRig.h"
#include "Misc/Paths.h"
#include "Progression/BSProgressionSubsystem.h"

void FBSPvpForge::Open(UWorld& World, int32 InLocalSlot)
{
	LocalSlot = InLocalSlot;
	Progress = World.GetSubsystem<UBSProgressionSubsystem>();
	FBSFlatJson Json;
	TArray<FString> Errors;
	BSFlatJsonLoader::LoadFile(BSGamePaths::Project(TEXT("Data/pvp_forge.json")), Json, Errors);
	for (const FString& Error : Errors) { UE_LOG(LogBestSlayer, Error, TEXT("PvP, forge : %s"), *Error); }
	Cfg = FBSPvpForgeConfig::Load(Json);
}

void FBSPvpForge::Close()
{
	Places.Reset();
	bWorth = false;
}

void FBSPvpForge::Seat(int32 Slot, const FString& HeroId, UBSMatchHeroRig& Rig, bool bAuto)
{
	UBSForgeSubsystem* Shop = Rig.GetWorld() ? Rig.GetWorld()->GetSubsystem<UBSForgeSubsystem>() : nullptr;
	TUniquePtr<FBSForgeSession> Made = Shop ? Shop->MakeSession(HeroId) : nullptr;
	if (!Made.IsValid())
	{
		UE_LOG(LogBestSlayer, Warning, TEXT("PvP : pas de forge pour l'emplacement %d"), Slot);
		return;
	}
	TUniquePtr<FPlace> P = MakeUnique<FPlace>();
	P->Rig = &Rig;
	P->Session = MoveTemp(Made);
	P->Seat = MakeUnique<FBSPvpForgeSeat>(Slot, bAuto, *P->Session, Cfg);
	Places.Add(MoveTemp(P));
}

FBSPvpForge::FPlace* FBSPvpForge::Find(int32 Slot)
{
	for (const TUniquePtr<FPlace>& P : Places)
	{
		if (P->Seat->Slot == Slot) { return P.Get(); }
	}
	return nullptr;
}

const FBSPvpForgeSeat* FBSPvpForge::SeatOf(int32 Slot) const
{
	for (const TUniquePtr<FPlace>& P : Places)
	{
		if (P->Seat->Slot == Slot) { return P->Seat.Get(); }
	}
	return nullptr;
}

const FBSPlayerProgress* FBSPvpForge::PlayerOf(int32 Slot) const
{
	const FBSRunProgression* Run = Progress.IsValid() && Progress->IsRunning() ? Progress->GetRun() : nullptr;
	const FBSPlayerProgress* Player = Run ? Run->Player(Slot) : nullptr;
	return Player && Player->Stats ? Player : nullptr;
}

FBSPvpForgeSeat::FHand FBSPvpForge::HandOf(int32 Slot, const FBSPlayerProgress& Player) const
{
	return FBSPvpForgeSeat::FHand{Player.Picked, *Player.Stats, Player.Wallet, Progress->GetRun()->Rng.Stream(TEXT("craft"), Slot)};
}

void FBSPvpForge::SetAuto(int32 Slot)
{
	if (FPlace* P = Find(Slot)) { P->Seat->bAuto = true; }
}

void FBSPvpForge::See(int32 Slot, const FBSPvpForgeSeen& Seen)
{
	if (FPlace* P = Find(Slot)) { P->Seat->See(Seen); }
}

void FBSPvpForge::NoteHurt(int32 Slot)
{
	if (FPlace* P = Find(Slot)) { P->Seat->NoteHurt(); }
}

void FBSPvpForge::Follow(FPlace& P, const FBSPlayerProgress& Player)
{
	const int32 Slot = P.Seat->Slot;
	const FBSPvpForgeSeat::FNews News = P.Seat->Follow(HandOf(Slot, Player));
	UBSMatchHeroRig* Rig = P.Rig.Get();
	if (News.bStats && Rig) { Rig->SyncStats(*Player.Stats); }
	for (const FBSTransformationDef& Form : News.Forms)
	{
		if (OnForm) { OnForm(Slot, Form); }
	}
}

void FBSPvpForge::Step(float Dt)
{
	for (const TUniquePtr<FPlace>& P : Places)
	{
		const int32 Slot = P->Seat->Slot;
		P->Seat->Age(Dt);
		const FBSPlayerProgress* Player = PlayerOf(Slot);
		if (!Player) { continue; }
		Follow(*P, *Player);
		const FString Want = P->Seat->BotWant(Dt, HandOf(Slot, *Player));
		if (!Want.IsEmpty()) { Ask(Slot, Want); }
	}
	WorthIn -= Dt;
	if (WorthIn <= 0.f)
	{
		WorthIn = Cfg.LookEveryS;
		FPlace* Mine = Find(LocalSlot);
		const FBSPlayerProgress* Player = Mine && !Mine->Seat->bAuto ? PlayerOf(LocalSlot) : nullptr;
		bWorth = Player && Mine->Seat->HasOffer(HandOf(LocalSlot, *Player));
	}
}

EBSForgeRefusal FBSPvpForge::Ask(int32 Slot, const FString& Request)
{
	FPlace* P = Find(Slot);
	const FBSPlayerProgress* Player = P ? PlayerOf(Slot) : nullptr;
	// Seul le serveur vend : ailleurs l'effet serait posé sans que la bourse soit débitée
	if (!Player || !Progress->GetRun()->Rng.IsAuthority())
	{
		return EBSForgeRefusal::Unavailable;
	}
	Follow(*P, *Player);
	FBSRunForgeTill Till(*Progress->GetRun(), Slot);
	const FBSForgeAnswer Answer = P->Seat->Ask(Request, HandOf(Slot, *Player), Till);
	if (Answer.bGivenBack) { UE_LOG(LogBestSlayer, Error, TEXT("PvP : forge de l'emplacement %d payée puis refusée, prix rendu"), Slot); }
	if (!Answer.bOk)
	{
		return Answer.Reason;
	}
	if (UBSMatchHeroRig* Rig = P->Rig.Get()) { Rig->SyncStats(*Player->Stats); }
	if (OnForged) { OnForged(Slot, !Request.StartsWith(TEXT("track"))); }
	return EBSForgeRefusal::None;
}

FBSForgeAccess FBSPvpForge::AccessOf(int32 Slot) const
{
	const FBSPvpForgeSeat* S = SeatOf(Slot);
	return S ? S->Access() : BSPvpForgeRules::Access(FBSPvpForgeSeen(), Cfg);
}

const FBSForgeSnapshot* FBSPvpForge::StateOf(int32 Slot) const
{
	const FBSPvpForgeSeat* S = SeatOf(Slot);
	return S ? &S->State() : nullptr;
}

int32 FBSPvpForge::StampOf(int32 Slot) const
{
	const FBSPvpForgeSeat* S = SeatOf(Slot);
	return S ? S->Stamp() : 0;
}

bool FBSPvpForge::SheetOf(int32 Slot, FBSForgeSheet& Out)
{
	FPlace* P = Find(Slot);
	const FBSPlayerProgress* Player = P ? PlayerOf(Slot) : nullptr;
	if (!Player)
	{
		return false;
	}
	Out = P->Seat->Look(HandOf(Slot, *Player));
	return true;
}

FString FBSPvpForge::WhyShut(int32 Slot) const
{
	const FBSPvpForgeSeat* S = SeatOf(Slot);
	return S ? S->WhyClosed() : FString();
}
