#pragma once

#include "CoreMinimal.h"
#include "Templates/SharedPointer.h"

class USkeletalMeshComponent;
class UWorld;
struct FBSClothWind;
struct FBSHeroPoseSetup;

/**
 * Pose légère de tout corps de héros : étoffe, bras sous la cape et vent de l'arène ; ni caméra, ni entrées, ni mise en
 * scène. UBSModelPresenter la pose dès qu'il habille un héros : le tien, tes alliés chez l'hôte et chez l'invité, le hub,
 * le tutoriel et l'entraînement. UBSHeroEntranceComponent y ajoute ensuite les entrées en scène.
 */
namespace BSHeroDress
{
	/** Étoffe et cape du héros d'après ses données ; signale au journal les os d'étoffe absents du modèle. */
	BESTSLAYER_API TSharedPtr<FBSHeroPoseSetup> Build(const FString& Hero, const USkeletalMeshComponent& Mesh);
	/** Vent de l'arène posée dans ce monde ; faux s'il n'y en a pas (encore) : Out reçoit alors le vent par défaut. */
	BESTSLAYER_API bool ReadWind(UWorld* World, FBSClothWind& Out);
	/** Pose le lecteur du héros (UBSHeroPoseAnimInstance) sur un maillage qui a déjà son modèle. */
	BESTSLAYER_API void Dress(USkeletalMeshComponent& Mesh, FName Hero);
}
