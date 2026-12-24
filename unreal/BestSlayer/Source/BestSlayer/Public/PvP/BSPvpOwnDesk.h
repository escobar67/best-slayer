#pragma once

#include "CoreMinimal.h"
#include "PvP/BSPvpDesk.h"

class FBSPvpForge;
class FBSRunProgression;
class UBSProgressionSubsystem;

/** Comptoir de la machine qui tient la partie : tout est servi à l'instant par la progression et les forges du directeur. */
class BESTSLAYER_API FBSPvpOwnDesk : public IBSPvpDesk
{
public:
	/** InForges doit vivre autant que lui. */
	FBSPvpOwnDesk(UWorld& World, FBSPvpForge& InForges, int32 InSlot);

	virtual const FBSPlayerProgress* Player() const override;
	virtual const FBSProgressionData* Data() const override;
	virtual int32 XpNeeded() const override;
	virtual int32 OfferCount() const override;
	virtual int32 NextOffer() override;
	virtual bool HasOffer(int32 OfferId) const override;
	virtual bool ReadOffer(int32 OfferId, FBSPvpDeskOffer& Out) override;
	virtual EBSPvpAnswer Choose(int32 OfferId, int32 Index) override;
	virtual EBSPvpAnswer Reroll(int32 OfferId) override;
	virtual const FBSPvpForgeConfig& ForgeConfig() const override;
	virtual bool IsForgeWorthOpening() const override;
	virtual FBSForgeAccess ForgeAccess() const override;
	virtual FString WhyForgeShut() const override;
	virtual int32 ForgeStamp() const override;
	virtual bool ForgeSheet(FBSForgeSheet& Out) override;
	virtual EBSPvpAnswer Buy(const FString& Request) override;

private:
	/** Nul hors partie. */
	FBSRunProgression* Run() const;

	TWeakObjectPtr<UBSProgressionSubsystem> Progress;
	FBSPvpForge& Forges;
	const int32 Slot;
};
