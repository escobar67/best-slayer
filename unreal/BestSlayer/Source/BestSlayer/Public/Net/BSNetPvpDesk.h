#pragma once

#include "CoreMinimal.h"
#include "PvP/BSPvpDesk.h"
#include "PvP/BSPvpForgeSeat.h"

class FBSNetGuestWorld;
class UWorld;
struct FBSNetAnswer;

/**
 * Comptoir d'un invité au Débordement : il lit ce que l'hôte lui a dit de ses cartes, de sa bourse et de sa forge, et lui
 * porte ses demandes. Rien n'est donné ni payé ici. Tenu par FBSNetGuestWorld, lu par le HUD du Débordement.
 */
class BESTSLAYER_API FBSNetPvpDesk : public IBSPvpDesk
{
public:
	explicit FBSNetPvpDesk(FBSNetGuestWorld& InGuest) : Guest(InGuest) {}

	/** Prépare la forge du héros ; sans elle, les cartes marchent quand même. */
	void Open(UWorld& World, const FString& HeroId, int32 Slot);
	/** Une image : où est le héros, ce que l'hôte a changé à sa forge. */
	void Step(float Dt, bool bAlive, bool bHome);
	void NoteHurt();
	/** Réponse de l'hôte à une carte, une relance ou un achat. */
	void Hear(const FBSNetAnswer& Answer);
	/** Liaison reprise : une réponse en route est perdue, l'état qui suit dit ce qui a été fait. */
	void Forget();

	virtual const FBSPlayerProgress* Player() const override;
	virtual const FBSProgressionData* Data() const override;
	virtual int32 XpNeeded() const override;
	virtual int32 OfferCount() const override;
	virtual int32 NextOffer() override;
	virtual bool HasOffer(int32 OfferId) const override;
	virtual bool ReadOffer(int32 OfferId, FBSPvpDeskOffer& Out) override;
	virtual EBSPvpAnswer Choose(int32 OfferId, int32 Index) override;
	virtual EBSPvpAnswer Reroll(int32 OfferId) override;
	virtual EBSPvpAnswer TakeOfferAnswer() override;
	virtual const FBSPvpForgeConfig& ForgeConfig() const override { return Cfg; }
	virtual bool IsForgeWorthOpening() const override { return bWorth; }
	virtual FBSForgeAccess ForgeAccess() const override;
	virtual FString WhyForgeShut() const override;
	virtual int32 ForgeStamp() const override;
	virtual bool ForgeSheet(FBSForgeSheet& Out) override;
	virtual EBSPvpAnswer Buy(const FString& Request) override;
	virtual EBSPvpAnswer TakeBuyAnswer() override;

private:
	/** Objets, bourse et stats affichées du joueur ; nul hors partie. */
	bool Hand(TFunctionRef<void(const FBSPvpForgeSeat::FHand&)> Use) const;
	/** Pose sur la copie des stats ce que l'hôte a déjà forgé. */
	void Follow();

	FBSNetGuestWorld& Guest;
	FBSPvpForgeConfig Cfg;
	TUniquePtr<FBSForgeSession> Session;
	TUniquePtr<FBSPvpForgeSeat> Seat;
	int32 Followed = -1;
	float WorthIn = 0.f;
	bool bWorth = false;
	/** Offre dont une demande est partie, et cartes qu'elle montrait. */
	int32 AskedOffer = 0;
	bool bReroll = false;
	TArray<FString> Before;
	EBSPvpAnswer OfferSaid = EBSPvpAnswer::None;
	EBSPvpAnswer BuySaid = EBSPvpAnswer::None;
};
