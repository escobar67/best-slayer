#pragma once

#include "CoreMinimal.h"
#include "Net/BSNetGuestGameMode.h"
#include "PvP/BSPvpGameMode.h"
#include "BSNetPvpGameMode.generated.h"

class FBSPvpKeyTaker;

/**
 * Débordement en ligne chez l'hôte : la partie contre des bots, avec les invités à leur emplacement. Ouvert par
 * UBSNetSubsystem, jamais à la main :
 *   <carte>?game=/Script/BestSlayer.BSNetPvpHostGameMode?BSPvpSeats=…?BSPvpHumans=1,2?BSPvpSlot=1?BSSeed=…?BSNetMatch=N
 */
UCLASS()
class BESTSLAYER_API ABSNetPvpHostGameMode : public ABSPvpGameMode
{
	GENERATED_BODY()

public:
	virtual void Tick(float DeltaSeconds) override;

protected:
	virtual bool TakeLeave(bool bToHome) override;
};

/** Débordement en ligne chez un invité : même cour et même HUD ; ABSNetPvpGuestDirector suit la partie de l'hôte. */
UCLASS()
class BESTSLAYER_API ABSNetPvpGuestGameMode : public ABSPvpGameMode
{
	GENERATED_BODY()

public:
	ABSNetPvpGuestGameMode();

protected:
	virtual TSubclassOf<ABSPvpDirector> LeadClass() const override;
	virtual bool DrivesHero() const override { return false; }
	virtual bool TakeLeave(bool bToHome) override;
};

/** Commandes d'un invité, plus les menus du Débordement (FBSPvpKeyTaker) : envois, cartes, question d'abandon. */
UCLASS()
class BESTSLAYER_API ABSNetPvpGuestController : public ABSNetGuestController
{
	GENERATED_BODY()

protected:
	virtual void BeginPlay() override;
	virtual void EndPlay(const EEndPlayReason::Type EndPlayReason) override;
	virtual bool MayPlay() const override;
	/** La forge est dans la bande du HUD, qui prend sa touche elle-même. */
	virtual bool OpensForge() const override { return false; }

private:
	TSharedPtr<FBSPvpKeyTaker> Taker;
};
