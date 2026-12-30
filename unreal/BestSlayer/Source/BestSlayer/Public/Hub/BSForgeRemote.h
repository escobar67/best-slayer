#pragma once

#include "CoreMinimal.h"
#include "Items/BSWeaponForge.h"

struct FBSPlayerProgress;

/**
 * Forge d'un joueur dont la partie est tenue par un autre poste (coop en ligne). UBSForgeSubsystem garde son écran, son avis
 * et ses calculs d'affichage ; l'hôte reste seul à payer, à poser et à tirer les renforts.
 */
class IBSForgeRemote
{
public:
	virtual ~IBSForgeRemote() = default;
	/** Ce poste sait de son héros : bourse, objets pris, stats affichées. Nul : pas de partie. */
	virtual const FBSPlayerProgress* ForgePlayer() const = 0;
	/** Ouverture dite par l'hôte ; fermée pendant une coupure. */
	virtual FBSForgeAccess ForgeAccess() const = 0;
	/** Rangs, mutations, renforts et propositions tenus par l'hôte. */
	virtual const FBSForgeSnapshot& ForgeState() const = 0;
	/** Change dès que la forge, la bourse ou les objets changent. */
	virtual int32 ForgeStamp() const = 0;
	/** Au contact d'un étal ouvert : l'avis de la forge lui laisse la place. */
	virtual bool IsAtStall() const = 0;
	/** [Interagir] sert ici même (coffre, pacte, portail). */
	virtual bool IsInteractTaken() const = 0;
	/** L'écran s'ouvre ou se ferme : la pause entre deux vagues l'attend. */
	virtual void TellForgeShown(bool bShown) = 0;
	/** Demande un achat ; faux si le précédent attend encore sa réponse. Elle revient par UBSForgeSubsystem::TakeAnswer. */
	virtual bool AskForge(const FString& Request) = 0;
	/** Petite annonce pour ce joueur seul. */
	virtual void SayForge(const FString& Text) = 0;
	/** Mutations, braises et dettes de ce joueur, à poser sur son héros ici. */
	virtual void WearForge(const TArray<FString>& Gifts) {}
};
