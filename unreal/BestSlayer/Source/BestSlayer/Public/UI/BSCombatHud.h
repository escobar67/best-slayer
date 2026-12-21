#pragma once

#include "CoreMinimal.h"
#include "GameFramework/HUD.h"
#include "UI/BSHudModels.h"
#include "UI/BSOfferModels.h"
#include "BSCombatHud.generated.h"

class UBSCombatHudWidget;
class UBSOfferScreenWidget;

/**
 * HUD de la mini-version : crée le HUD de combat et l'écran des cartes, leur donne les réglages de hud.json et
 * progression.json, met la partie en pause pendant une offre (solo, ADR-0011) et rend la main au jeu après le choix.
 * À poser comme « HUD Class » du mode de jeu. Les classes de widgets peuvent être remplacées par des Blueprints
 * dérivés (sons, polices importées) sans toucher au C++.
 */
UCLASS()
class BESTSLAYER_API ABSCombatHud : public AHUD
{
	GENERATED_BODY()

public:
	ABSCombatHud();

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Best Slayer|HUD") TSubclassOf<UBSCombatHudWidget> CombatHudClass;
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Best Slayer|HUD") TSubclassOf<UBSOfferScreenWidget> OfferScreenClass;
	/** Solo : la partie se fige pendant le choix (vrai dans le jeu Godot). */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Best Slayer|HUD") bool bPauseDuringOffer = true;

	UFUNCTION(BlueprintPure, Category = "Best Slayer|HUD") UBSCombatHudWidget* GetCombatHud() const { return CombatHud; }
	UFUNCTION(BlueprintPure, Category = "Best Slayer|HUD") UBSOfferScreenWidget* GetOfferScreen() const { return OfferScreen; }

	/**
	 * Aperçu de l'écran des cartes (console : BSHudPreviewOffer 2) : trois cartes de loot_items.json tirées d'une
	 * graine fixe. Ce n'est PAS le tirage du jeu (rareté, chance, kit) : il reste à porter avec la progression.
	 */
	UFUNCTION(Exec, BlueprintCallable, Category = "Best Slayer|HUD") void BSHudPreviewOffer(int32 Level = 2);

protected:
	virtual void BeginPlay() override;
	virtual void EndPlay(const EEndPlayReason::Type Reason) override;

private:
	UPROPERTY() TObjectPtr<UBSCombatHudWidget> CombatHud;
	UPROPERTY() TObjectPtr<UBSOfferScreenWidget> OfferScreen;
	FBSHudTuning Tuning;
	TArray<FBSOfferCard> AllCards;
	/** Offres d'aperçu en attente de leurs cartes. */
	int32 PreviewPending = 0;
	bool bCursorBefore = false;
	int32 PreviewDraws = 0;

	UFUNCTION() void HandleOfferOpenChanged(bool bOpen);
	void HandleCardsNeeded(EBSOfferKind Kind, int32 Level);
};
