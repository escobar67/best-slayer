#pragma once

#include "CoreMinimal.h"
#include "GameFramework/HUD.h"
#include "UI/BSHudModels.h"
#include "UI/BSOfferModels.h"
#include "BSCombatHud.generated.h"

class UBSCombatHudWidget;
class UBSOfferScreenWidget;

/**
 * HUD de la partie courte : crée le HUD de combat et l'écran des cartes, leur donne les réglages de hud.json et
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
	/** Rend clavier, manette et curseur aux cartes encore ouvertes, quand un menu passé par-dessus se ferme. */
	void HoldOfferInput();

	/** Montre ou cache le HUD de combat (menus, fin de partie mise en scène) ; l'écran des cartes n'est pas touché. */
	virtual void SetCombatHudVisible(bool bShow);

	/**
	 * Aperçu de l'écran des cartes (console : BSHudPreviewOffer 2) : trois cartes de loot_items.json tirées d'une
	 * graine fixe. Ce n'est PAS le tirage du jeu (rareté, chance, kit) : il reste à porter avec la progression.
	 */
	UFUNCTION(Exec, BlueprintCallable, Category = "Best Slayer|HUD") void BSHudPreviewOffer(int32 Level = 2);
	/**
	 * Aperçu d'une offre avec une carte Unique FACTICE (console : BSHudPreviewUnique) : les Uniques du jeu sont générés
	 * en partie (aucun dans loot_items.json) ; celle-ci ne sert qu'à voir la lumière qui tourne et un long texte d'effets.
	 */
	UFUNCTION(Exec, BlueprintCallable, Category = "Best Slayer|HUD") void BSHudPreviewUnique();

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
	/** La partie était-elle déjà en pause à l'ouverture (menu) : on ne la relance pas à la fermeture. */
	bool bPausedBefore = false;
	int32 PreviewDraws = 0;
	int32 PreviewUniquePending = 0;

	UFUNCTION() void HandleOfferOpenChanged(bool bOpen);
	void HandleCardsNeeded(EBSOfferKind Kind, int32 Level);
};
