#include "PvP/BSPvpForge.h"

#include "BestSlayer.h"
#include "Engine/World.h"
#include "Hero/Common/BSFlatJsonLoader.h"
#include "Hub/BSForgeSubsystem.h"
#include "Match/BSMatchHeroRig.h"
#include "Misc/Paths.h"
#include "Progression/BSProgressionSubsystem.h"

namespace BSPvpForgeImpl
{
	constexpr float WorthEveryS = 0.25f;

	int64 Worth(const FBSWallet& Purse)
	{
		int64 Sum = 0;
		for (const FBSResourceAmount& A : Purse.Snapshot().Amounts) { Sum = Sum * 10007 + A.Amount; }
		return Sum;
	}
}

void FBSPvpForge::Open(UWorld& World, int32 InLocalSlot)
{
	LocalSlot = InLocalSlot;
	Progress = World.GetSubsystem<UBSProgressionSubsystem>();
	Shop = World.GetSubsystem<UBSForgeSubsystem>();
	FBSFlatJson Json;
	TArray<FString> Errors;
	BSFlatJsonLoader::LoadFile(FPaths::Combine(FPaths::ProjectDir(), TEXT("Data/pvp_forge.json")), Json, Errors);
	for (const FString& Error : Errors) { UE_LOG(LogBestSlayer, Error, TEXT("PvP, forge : %s"), *Error); }
	Cfg = FBSPvpForgeConfig::Load(Json);
	if (Shop.IsValid()) { Shop->SetRemote(this); }
}

void FBSPvpForge::Close()
{
	if (Shop.IsValid()) { Shop->SetRemote(nullptr); }
	Shop.Reset();
	Seats.Reset();
	bWorth = false;
}

void FBSPvpForge::Seat(int32 Slot, const FString& HeroId, UBSMatchHeroRig& Rig, bool bAuto)
{
	TUniquePtr<FBSForgeSession> Made = Shop.IsValid() ? Shop->MakeSession(HeroId) : nullptr;
	if (!Made.IsValid())
	{
		UE_LOG(LogBestSlayer, Warning, TEXT("PvP : pas de forge pour l'emplacement %d"), Slot);
		return;
	}
	TUniquePtr<FSeat> S = MakeUnique<FSeat>();
	S->Slot = Slot;
	S->bAuto = bAuto;
	S->Rig = &Rig;
	S->Session = MoveTemp(Made);
	S->BotIn = Cfg.BotEveryS * (1.f + 0.25f * static_cast<float>(Slot)); // jamais tous au même pas
	Seats.Add(MoveTemp(S));
}

FBSPvpForge::FSeat* FBSPvpForge::Find(int32 Slot)
{
	for (const TUniquePtr<FSeat>& S : Seats)
	{
		if (S->Slot == Slot) { return S.Get(); }
	}
	return nullptr;
}

const FBSPvpForge::FSeat* FBSPvpForge::Find(int32 Slot) const
{
	for (const TUniquePtr<FSeat>& S : Seats)
	{
		if (S->Slot == Slot) { return S.Get(); }
	}
	return nullptr;
}

const FBSPlayerProgress* FBSPvpForge::PlayerOf(int32 Slot) const
{
	const FBSRunProgression* Run = Progress.IsValid() && Progress->IsRunning() ? Progress->GetRun() : nullptr;
	const FBSPlayerProgress* Player = Run ? Run->Player(Slot) : nullptr;
	return Player && Player->Stats ? Player : nullptr;
}

void FBSPvpForge::See(int32 Slot, const FBSPvpForgeSeen& Seen)
{
	if (FSeat* S = Find(Slot))
	{
		const float Since = S->Seen.SinceHurtS;
		S->Seen = Seen;
		S->Seen.SinceHurtS = Since;
	}
}

void FBSPvpForge::NoteHurt(int32 Slot)
{
	if (FSeat* S = Find(Slot)) { S->Seen.SinceHurtS = 0.f; }
}

FBSForgeSheet FBSPvpForge::Look(FSeat& S, const FBSPlayerProgress& Player)
{
	return S.Session->Build(AccessOf(S.Slot), *Player.Stats, Player.Wallet, Progress->GetRun()->Rng.Stream(TEXT("craft"), S.Slot));
}

void FBSPvpForge::Follow(FSeat& S)
{
	const FBSPlayerProgress* Player = PlayerOf(S.Slot);
	if (!Player)
	{
		return;
	}
	if (S.Noted != Player->Picked.Num())
	{
		S.Noted = Player->Picked.Num();
		S.Session->NoteAll(Player->Picked);
		Look(S, *Player); // les renforts proposés pour un objet neuf se tirent une fois, ici
		++S.Stamp;
	}
	if (S.Stats != Player->Stats)
	{
		const bool bAgain = S.Stats != nullptr;
		S.Stats = Player->Stats;
		if (bAgain)
		{
			// Héros recréé : ce qu'il avait forgé lui est rendu sans rien repayer
			S.Session->Reattach(*Player->Stats);
			if (UBSMatchHeroRig* Rig = S.Rig.Get()) { Rig->SyncStats(*Player->Stats); }
		}
		++S.Stamp;
	}
	const int64 Purse = BSPvpForgeImpl::Worth(Player->Wallet);
	if (S.Purse != Purse)
	{
		S.Purse = Purse;
		++S.Stamp;
	}
}

void FBSPvpForge::Step(float Dt)
{
	for (const TUniquePtr<FSeat>& Each : Seats)
	{
		FSeat& S = *Each;
		S.Seen.SinceHurtS += Dt;
		Follow(S);
		if (!S.bAuto)
		{
			continue;
		}
		S.BotIn -= Dt;
		if (S.BotIn > 0.f || !AccessOf(S.Slot).IsOpen())
		{
			continue;
		}
		S.BotIn = Cfg.BotEveryS;
		const FBSPlayerProgress* Player = PlayerOf(S.Slot);
		const FString Want = Player ? BSPvpForgeRules::NextBuy(Look(S, *Player)) : FString();
		if (!Want.IsEmpty()) { Ask(S.Slot, Want); }
	}
	WorthIn -= Dt;
	if (WorthIn > 0.f)
	{
		return;
	}
	WorthIn = BSPvpForgeImpl::WorthEveryS;
	FSeat* Mine = Find(LocalSlot);
	const FBSPlayerProgress* Player = Mine && !Mine->bAuto ? PlayerOf(LocalSlot) : nullptr;
	// Un coup reçu ferme la forge, pas son repère : il clignoterait dans la mêlée
	FBSPvpForgeSeen Calm = Mine ? Mine->Seen : FBSPvpForgeSeen();
	Calm.SinceHurtS = Cfg.CalmS;
	const FBSForgeAccess Then = BSPvpForgeRules::Access(Calm, Cfg);
	bWorth = Player && Then.IsOpen() && Mine->Session->CanAffordSomething(Then, *Player->Stats, Player->Wallet);
}

EBSForgeRefusal FBSPvpForge::Ask(int32 Slot, const FString& Request)
{
	FSeat* S = Find(Slot);
	const FBSPlayerProgress* Player = S ? PlayerOf(Slot) : nullptr;
	if (!Player)
	{
		return EBSForgeRefusal::Unavailable;
	}
	Follow(*S);
	const FBSForgeAnswer Answer = S->Session->Ask(Request, AccessOf(Slot), *Player->Stats, Player->Wallet);
	if (!Answer.bOk)
	{
		return Answer.Reason;
	}
	FString Why;
	if (!Progress->GetRun()->Spend(Slot, Answer.Paid, &Why)) { UE_LOG(LogBestSlayer, Error, TEXT("PvP : forge de l'emplacement %d accordée mais non payée (%s)"), Slot, *Why); }
	if (UBSMatchHeroRig* Rig = S->Rig.Get()) { Rig->SyncStats(*Player->Stats); }
	++S->Stamp;
	return EBSForgeRefusal::None;
}

FBSForgeAccess FBSPvpForge::AccessOf(int32 Slot) const
{
	const FSeat* S = Find(Slot);
	return BSPvpForgeRules::Access(S ? S->Seen : FBSPvpForgeSeen(), Cfg);
}

const FBSForgeSnapshot* FBSPvpForge::StateOf(int32 Slot) const
{
	const FSeat* S = Find(Slot);
	return S ? &S->Session->GetForge().Snapshot() : nullptr;
}

int32 FBSPvpForge::StampOf(int32 Slot) const
{
	const FSeat* S = Find(Slot);
	return S ? S->Stamp : 0;
}

const FBSForgeSnapshot& FBSPvpForge::ForgeState() const
{
	static const FBSForgeSnapshot Nothing;
	const FBSForgeSnapshot* Mine = StateOf(LocalSlot);
	return Mine ? *Mine : Nothing;
}

bool FBSPvpForge::AskForge(const FString& Request)
{
	const EBSForgeRefusal Reason = Ask(LocalSlot, Request);
	if (Shop.IsValid()) { Shop->TakeAnswer(Request, Reason); }
	return true;
}

void FBSPvpForge::SayForge(const FString& Text)
{
	// « Entre les vagues » serait faux ici : le HUD dit la vraie raison
	Word = WhyShut();
}

FString FBSPvpForge::WhyShut() const
{
	const FSeat* Mine = Find(LocalSlot);
	return Mine ? BSPvpForgeRules::WhyClosed(Mine->Seen, Cfg) : FString();
}

FString FBSPvpForge::TakeWord()
{
	const FString Out = Word;
	Word.Reset();
	return Out;
}
