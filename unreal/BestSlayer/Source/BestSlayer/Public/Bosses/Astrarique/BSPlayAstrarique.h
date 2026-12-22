#pragma once

#include "Bosses/Astrarique/BSAstrarique.h"
#include "CoreMinimal.h"
#include "BSPlayAstrarique.generated.h"

class UBSDangerZoneDecals;
class UBSModelPresenter;

/**
 * L'Astrarique en jeu : son modèle animé (UBSModelPresenter), son corps de collision (presentation.json > body) et les
 * zones au sol. Ses règles et ses effets restent ceux d'ABSAstrarique.
 */
UCLASS()
class BESTSLAYER_API ABSPlayAstrarique : public ABSAstrarique
{
	GENERATED_BODY()

public:
	ABSPlayAstrarique();
	UPROPERTY(VisibleAnywhere, Category = "Best Slayer|Présentation") TObjectPtr<UBSModelPresenter> Model;
	UPROPERTY(VisibleAnywhere, Category = "Best Slayer|Présentation") TObjectPtr<UBSDangerZoneDecals> ZoneDecals;

protected:
	/** Elle vole en éclats : le corps entier disparaît sous la gerbe de débris. */
	virtual void OnShattered() override;
};
