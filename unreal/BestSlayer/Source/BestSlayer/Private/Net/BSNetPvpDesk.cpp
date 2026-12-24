#include "Net/BSNetPvpDesk.h"

#include "BSNetOfferCards.h"
#include "BestSlayer.h"
#include "Engine/World.h"
#include "Hero/Common/BSFlatJsonLoader.h"
#include "Hub/BSForgeSubsystem.h"
#include "Misc/Paths.h"
#include "Net/BSNetGuestScreens.h"
#include "Net/BSNetGuestWorld.h"

namespace BSNetPvpDeskImpl
{
	const FBSNetOffer* Find(const FBSNetGuestWorld& Guest, int32 Id)
	{
		return Guest.GetBoard().Offers.FindByPredicate([Id](const FBSNetOffer& O) { return O.Id == Id; });
	}

	TArray<FString> IdsOf(const FBSNetOffer& Offer)
	{
		TArray<FString> Out;
		for (const FBSNetCard& Card : Offer.Cards) { Out.Add(Card.Id); }
		return Out;
	}
}

void FBSNetPvpDesk::Open(UWorld& World, const FString& HeroId, int32 Slot)
{
	FBSFlatJson Json;
	TArray<FString> Errors;
	BSFlatJsonLoader::LoadFile(FPaths::Combine(FPaths::ProjectDir(), TEXT("Data/pvp_forge.json")), Json, Errors);
	for (const FString& Error : Errors) { UE_LOG(LogBestSlayer, Error, TEXT("Réseau, forge du Débordement : %s"), *Error); }
	Cfg = FBSPvpForgeConfig::Load(Json);
	UBSForgeSubsystem* Shop = World.GetSubsystem<UBSForgeSubsystem>();
	Session = Shop ? Shop->MakeSession(HeroId) : nullptr;
	Seat = Session.IsValid() ? MakeUnique<FBSPvpForgeSeat>(Slot, false, *Session, Cfg) : nullptr;
	Followed = -1;
}

// --- Joueur ----------------------------------------------------------------------------------------------------------

const FBSPlayerProgress* FBSNetPvpDesk::Player() const { return Guest.GetBoard().bRunning ? &Guest.GetMine() : nullptr; }
const FBSProgressionData* FBSNetPvpDesk::Data() const { return Guest.GetProgression(); }

int32 FBSNetPvpDesk::XpNeeded() const
{
	const FBSNetSlotState* State = Guest.GetSlotState();
	return State ? FMath::Max(State->XpNeeded, 1) : 1;
}

// --- Cartes ----------------------------------------------------------------------------------------------------------

int32 FBSNetPvpDesk::OfferCount() const
{
	const int32 Asked = Guest.GetAskedOffer();
	int32 Count = 0;
	for (const FBSNetOffer& O : Guest.GetBoard().Offers) { Count += O.Id != Asked ? 1 : 0; }
	return Count;
}

int32 FBSNetPvpDesk::NextOffer() { return BSNetGuestScreens::NextOffer(Guest.GetBoard().Offers, Guest.GetAskedOffer()); }
bool FBSNetPvpDesk::HasOffer(int32 OfferId) const { return BSNetPvpDeskImpl::Find(Guest, OfferId) != nullptr; }

bool FBSNetPvpDesk::ReadOffer(int32 OfferId, FBSPvpDeskOffer& Out)
{
	const FBSNetOffer* Offer = BSNetPvpDeskImpl::Find(Guest, OfferId);
	const FBSNetSlotState* State = Guest.GetSlotState();
	if (!Offer) { return false; }
	Out.bBoss = Offer->bBoss;
	Out.Level = Offer->Level;
	Out.Rerolls = !State ? 0 : Offer->bBoss ? State->BossRerolls : State->RerollsLeft;
	Out.Cards.Reset();
	Out.Items.Reset();
	for (const FBSNetCard& Card : Offer->Cards)
	{
		Out.Items.Add(Guest.ItemOf(Card));
		Out.Cards.Add(BSNetOfferCards::CardOf(Out.Items.Last(), Guest.GetMine()));
	}
	return true;
}

EBSPvpAnswer FBSNetPvpDesk::Choose(int32 OfferId, int32 Index)
{
	if (!Guest.ChooseFrom(OfferId, Index)) { return EBSPvpAnswer::Denied; }
	AskedOffer = OfferId;
	bReroll = false;
	OfferSaid = EBSPvpAnswer::None;
	return EBSPvpAnswer::Waiting;
}

EBSPvpAnswer FBSNetPvpDesk::Reroll(int32 OfferId)
{
	const FBSNetOffer* Offer = BSNetPvpDeskImpl::Find(Guest, OfferId);
	if (!Offer || !Guest.RerollFrom(OfferId)) { return EBSPvpAnswer::Denied; }
	AskedOffer = OfferId;
	bReroll = true;
	Before = BSNetPvpDeskImpl::IdsOf(*Offer);
	OfferSaid = EBSPvpAnswer::None;
	return EBSPvpAnswer::Waiting;
}

EBSPvpAnswer FBSNetPvpDesk::TakeOfferAnswer()
{
	if (AskedOffer == 0) { return EBSPvpAnswer::None; }
	const FBSNetOffer* Offer = BSNetPvpDeskImpl::Find(Guest, AskedOffer);
	EBSPvpAnswer Said = OfferSaid;
	if (!Offer) { Said = EBSPvpAnswer::Done; }
	// Les cartes relancées arrivent par l'offre elle-même, avant ou après le « oui »
	else if (bReroll && Said != EBSPvpAnswer::Denied) { Said = BSNetPvpDeskImpl::IdsOf(*Offer) == Before ? EBSPvpAnswer::None : EBSPvpAnswer::Done; }
	if (Said == EBSPvpAnswer::None) { return Said; }
	AskedOffer = 0;
	OfferSaid = EBSPvpAnswer::None;
	return Said;
}

void FBSNetPvpDesk::Hear(const FBSNetAnswer& Answer)
{
	const EBSPvpAnswer Said = Answer.IsOk() ? EBSPvpAnswer::Done : EBSPvpAnswer::Denied;
	if (Answer.Kind == FBSNetRequest::EKind::ForgeBuy) { BuySaid = Said; }
	else if (Answer.Id == AskedOffer && Answer.Kind == (bReroll ? FBSNetRequest::EKind::Reroll : FBSNetRequest::EKind::OfferChoice)) { OfferSaid = Said; }
}

void FBSNetPvpDesk::Forget()
{
	if (AskedOffer != 0) { OfferSaid = EBSPvpAnswer::Denied; }
	if (BuySaid == EBSPvpAnswer::Waiting) { BuySaid = EBSPvpAnswer::Denied; }
}

// --- Forge -----------------------------------------------------------------------------------------------------------

bool FBSNetPvpDesk::Hand(TFunctionRef<void(const FBSPvpForgeSeat::FHand&)> Use) const
{
	const FBSPlayerProgress* Mine = Seat.IsValid() ? Player() : nullptr;
	if (!Mine || !Mine->Stats) { return false; }
	Use(FBSPvpForgeSeat::FHand{Mine->Picked, *Mine->Stats, Mine->Wallet, nullptr}); // les propositions sont tirées par l'hôte
	return true;
}

void FBSNetPvpDesk::Follow()
{
	const FBSNetSlotState* State = Guest.GetSlotState();
	const FBSPlayerProgress* Mine = Seat.IsValid() ? Player() : nullptr;
	if (!State || !Mine || !Mine->Stats || Followed == Guest.ForgeStamp()) { return; }
	Followed = Guest.ForgeStamp();
	Session->NoteAll(Mine->Picked);
	Session->Restore(State->Forged, *Mine->Stats);
}

void FBSNetPvpDesk::Step(float Dt, bool bAlive, bool bHome)
{
	if (!Seat.IsValid()) { return; }
	FBSPvpForgeSeen Seen;
	Seen.bRunning = Guest.GetBoard().bRunning && Guest.GetSlotState() != nullptr && Guest.IsForgeReachable();
	Seen.bOver = Guest.GetBoard().bEnded;
	Seen.bAlive = bAlive;
	Seen.bHome = bHome;
	Seat->See(Seen);
	Seat->Age(Dt);
	Follow();
	WorthIn -= Dt;
	if (WorthIn > 0.f) { return; }
	WorthIn = Cfg.LookEveryS;
	bWorth = false;
	Hand([this](const FBSPvpForgeSeat::FHand& Now) { bWorth = Seat->HasOffer(Now); });
}

void FBSNetPvpDesk::NoteHurt()
{
	if (Seat.IsValid()) { Seat->NoteHurt(); }
}

FBSForgeAccess FBSNetPvpDesk::ForgeAccess() const
{
	if (Seat.IsValid()) { return Seat->Access(); }
	FBSForgeAccess Shut;
	Shut.bForgeInMatch = false;
	return Shut;
}

FString FBSNetPvpDesk::WhyForgeShut() const { return Seat.IsValid() ? Seat->WhyClosed() : FString(); }
int32 FBSNetPvpDesk::ForgeStamp() const { return Guest.ForgeStamp(); }

bool FBSNetPvpDesk::ForgeSheet(FBSForgeSheet& Out)
{
	Follow();
	return Hand([this, &Out](const FBSPvpForgeSeat::FHand& Now) { Out = Seat->Look(Now); });
}

EBSPvpAnswer FBSNetPvpDesk::Buy(const FString& Request)
{
	if (!ForgeAccess().IsOpen() || !Guest.AskForge(Request)) { return EBSPvpAnswer::Denied; }
	BuySaid = EBSPvpAnswer::Waiting;
	return EBSPvpAnswer::Waiting;
}

EBSPvpAnswer FBSNetPvpDesk::TakeBuyAnswer()
{
	if (BuySaid == EBSPvpAnswer::None || BuySaid == EBSPvpAnswer::Waiting) { return EBSPvpAnswer::None; }
	const EBSPvpAnswer Said = BuySaid;
	BuySaid = EBSPvpAnswer::None;
	return Said;
}
