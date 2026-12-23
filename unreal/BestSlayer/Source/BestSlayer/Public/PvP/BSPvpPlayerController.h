#pragma once

#include "CoreMinimal.h"
#include "Match/BSMatchPlayerController.h"
#include "BSPvpPlayerController.generated.h"

class FBSPvpKeyTaker;

/**
 * Commandes du Débordement : celles d'une partie (ABSMatchPlayerController), plus les menus du PvP. Une touche prise par le
 * menu des envois, la demande d'un allié ou la question d'abandon n'arrive pas au héros : A n'y fait pas sauter.
 * B / R3 : envois ; C / LB : bande de cartes, puis prendre ; Échap, P / Start : quitter.
 */
UCLASS()
class BESTSLAYER_API ABSPvpPlayerController : public ABSMatchPlayerController
{
	GENERATED_BODY()

protected:
	virtual void BeginPlay() override;
	virtual void EndPlay(const EEndPlayReason::Type EndPlayReason) override;

private:
	TSharedPtr<FBSPvpKeyTaker> Taker;
};
