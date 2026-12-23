#pragma once

#include "Core/BSSettingsModel.h"
#include "CoreMinimal.h"
#include "InputModifiers.h"
#include "BSStickSideModifier.generated.h"

/**
 * Un seul sens d'un stick, progressif, porté sur le sens d'axe voulu. Sert quand le joueur a déplacé un des quatre sens
 * sur un bouton : les trois autres gardent la marche lente et la visée fine. À poser après la zone morte.
 */
UCLASS(NotBlueprintable)
class BESTSLAYER_API UBSStickSideModifier : public UInputModifier
{
	GENERATED_BODY()

public:
	/** Enhanced Input copie ses modificateurs à chaque reconstruction des touches : seul ce qui est UPROPERTY suit la copie. */
	void Set(EBSMapKind InFrom, EBSMapKind InTo);

	/** Sens lu et sens rendu, en EBSMapKind (le modèle des touches ne dépend pas d'Unreal : pas de UENUM). */
	UPROPERTY()
	uint8 From = 0;
	UPROPERTY()
	uint8 To = 0;

protected:
	virtual FInputActionValue ModifyRaw_Implementation(const UEnhancedPlayerInput* PlayerInput, FInputActionValue CurrentValue, float DeltaTime) override;
};
