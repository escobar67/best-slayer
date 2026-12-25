#pragma once

#include "CoreMinimal.h"
#include "Enemies/BSBestiaryLines.h"

class ABSEnemyBase;

/** Premières rencontres de ce poste : une ligne par type et par profil, quand l'ennemi approche du héros de l'écran. */
class BESTSLAYER_API FBSBestiaryMeet
{
public:
	/** Un ennemi vient d'arriver. */
	void Watch(ABSEnemyBase* Foe);
	/** Vrai si une ligne est à dire maintenant ; elle est alors notée dans le profil. */
	bool Step(const FVector& Hero, FString& OutTitle, FString& OutSub);

private:
	TArray<TWeakObjectPtr<ABSEnemyBase>> Coming;
	/** Déjà dites pendant cette partie, même si le profil ne s'écrit pas. */
	TArray<FString> Told;
};
