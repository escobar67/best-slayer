#include "PvP/BSPvpOwnDesk.h"

#include "BestSlayer.h"
#include "Engine/World.h"
#include "Progression/BSProgressionSubsystem.h"
#include "PvP/BSPvpForge.h"

FBSPvpOwnDesk::FBSPvpOwnDesk(UWorld& World, FBSPvpForge& InForges, int32 InSlot)
	: Progress(World.GetSubsystem<UBSProgressionSubsystem>()), Forges(InForges), Slot(InSlot)
{
}

FBSRunProgression* FBSPvpOwnDesk::Run() const { return Progress.IsValid() && Progress->IsRunning() ? Progress->GetRun() : nullptr; }

const FBSPlayerProgress* FBSPvpOwnDesk::Player() const
{
	const FBSRunProgression* R = Progress.IsValid() ? Progress->GetRun() : nullptr; // niveau et bourse restent lisibles une fois la partie finie
	return R ? R->Player(Slot) : nullptr;
}

const FBSProgressionData* FBSPvpOwnDesk::Data() const { return Progress.IsValid() ? &Progress->GetData() : nullptr; }

int32 FBSPvpOwnDesk::XpNeeded() const
{
	const FBSRunProgression* R = Progress.IsValid() ? Progress->GetRun() : nullptr;
	return R ? FMath::Max(R->XpNeeded(Slot), 1) : 1;
}

int32 FBSPvpOwnDesk::OfferCount() const
{
	const FBSRunProgression* R = Run();
	return R ? R->Offers().OpenCount(Slot) : 0;
}

int32 FBSPvpOwnDesk::NextOffer()
{
	FBSRunProgression* R = Run();
	const TArray<int32> Reserve = R ? R->Offers().Queue(Slot) : TArray<int32>();
	if (Reserve.Num() == 0) { return 0; }
	R->RefreshOffer(Slot, Reserve[0]); // un objet arrivé au maximum entre-temps laisse sa place
	return Reserve[0];
}

bool FBSPvpOwnDesk::HasOffer(int32 OfferId) const
{
	const FBSRunProgression* R = Run();
	const FBSLootOffer* Offer = R ? R->Offers().Find(OfferId) : nullptr;
	return Offer && !Offer->bResolved;
}

bool FBSPvpOwnDesk::ReadOffer(int32 OfferId, FBSPvpDeskOffer& Out)
{
	const FBSRunProgression* R = Run();
	const FBSLootOffer* Offer = R ? R->Offers().Find(OfferId) : nullptr;
	if (!Offer || Offer->bResolved) { return false; }
	Out.bBoss = Offer->bBoss;
	Out.Level = Offer->Level;
	Out.Rerolls = R->RerollsLeft(Slot, !Offer->bBoss);
	Out.Cards = R->Cards(OfferId);
	Out.Items = Offer->Cards;
	return true;
}

EBSPvpAnswer FBSPvpOwnDesk::Choose(int32 OfferId, int32 Index)
{
	FBSRunProgression* R = Run();
	if (!R) { return EBSPvpAnswer::Denied; }
	const FBSOfferAnswer Answer = R->Choose(Slot, OfferId, Index);
	if (Answer.IsOk()) { return EBSPvpAnswer::Done; }
	UE_LOG(LogBestSlayer, Warning, TEXT("PvP : carte %d de l'offre %d refusée (%d)"), Index, OfferId, static_cast<int32>(Answer.Refusal));
	return EBSPvpAnswer::Denied;
}

EBSPvpAnswer FBSPvpOwnDesk::Reroll(int32 OfferId)
{
	FBSRunProgression* R = Run();
	return R && R->Reroll(Slot, OfferId) == EBSOfferRefusal::None ? EBSPvpAnswer::Done : EBSPvpAnswer::Denied;
}

const FBSPvpForgeConfig& FBSPvpOwnDesk::ForgeConfig() const { return Forges.GetConfig(); }
bool FBSPvpOwnDesk::IsForgeWorthOpening() const { return Forges.IsWorthOpening(); }
FBSForgeAccess FBSPvpOwnDesk::ForgeAccess() const { return Forges.AccessOf(Slot); }
FString FBSPvpOwnDesk::WhyForgeShut() const { return Forges.WhyShut(Slot); }
int32 FBSPvpOwnDesk::ForgeStamp() const { return Forges.StampOf(Slot); }
bool FBSPvpOwnDesk::ForgeSheet(FBSForgeSheet& Out) { return Forges.SheetOf(Slot, Out); }
EBSPvpAnswer FBSPvpOwnDesk::Buy(const FString& Request) { return Forges.Ask(Slot, Request) == EBSForgeRefusal::None ? EBSPvpAnswer::Done : EBSPvpAnswer::Denied; }
