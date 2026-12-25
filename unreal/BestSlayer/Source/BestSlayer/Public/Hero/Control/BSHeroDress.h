#pragma once

#include "CoreMinimal.h"
#include "Templates/SharedPointer.h"

class USkeletalMeshComponent;
struct FBSHeroPoseSetup;

/**
 * Pose légère de tout corps de héros : étoffe, bras sous la cape et vent de l'arène ; ni caméra, ni entrées, ni mise en
 * scène. UBSModelPresenter la pose dès qu'il habille un héros : le tien, tes alliés chez l'hôte et chez l'invité, le hub,
 * le tutoriel et l'entraînement. UBSHeroEntranceComponent y ajoute ensuite les entrées en scène.
 */
namespace BSHeroDress
{
	/** Étoffe, cape et vent du héros d'après ses données ; signale au journal les os d'étoffe absents du modèle. */
	BESTSLAYER_API TSharedPtr<FBSHeroPoseSetup> Build(const FString& Hero, const USkeletalMeshComponent& Mesh);
	/** Pose le lecteur du héros (UBSHeroPoseAnimInstance) sur un maillage qui a déjà son modèle. */
	BESTSLAYER_API void Dress(USkeletalMeshComponent& Mesh, FName Hero);
}
