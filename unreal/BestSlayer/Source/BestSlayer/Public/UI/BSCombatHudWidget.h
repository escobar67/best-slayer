#pragma once

#include "CoreMinimal.h"
#include "Blueprint/UserWidget.h"
#include "UI/BSHudModels.h"
#include "BSCombatHudWidget.generated.h"

class ABSWaveDirector;
class ABSHeroCharacter;
class UBSOfferScreenWidget;

/**
 * HUD de combat de la mini-version (HUD v3 sobre, `hud.json > forged_hud`) : barre de vie du héros en bas à gauche
 * (chiffres, traînée de vie perdue, bande de couleur, éclats de coup et de soin, bord rouge pulsé en vie basse),
 * compteur de vague en haut au centre (vague, pauses, boss final) et bannière « VAGUE 2 ».
 * Tout est dessiné en C++ (NativePaint) : aucun .uasset nécessaire. Logique dans FBSHealthBarModel / FBSWaveHudModel.
 * Le widget lit le héros possédé et la boucle de vagues chaque image ; il ne modifie jamais l'état du jeu.
 */
UCLASS()
class BESTSLAYER_API UBSCombatHudWidget : public UUserWidget
{
	GENERATED_BODY()

public:
	/** Réglages lus dans hud.json / progression.json (fait par ABSCombatHud à la création). */
	void SetTuning(const FBSHudTuning& InTuning);
	/** Écran des cartes à suivre : le HUD s'efface dessous (hud.json > offer_screen). */
	void SetOfferScreen(UBSOfferScreenWidget* InOffer) { Offer = InOffer; }

	/** Taille du HUD choisie par le joueur (bornée par hud_scale_min / max). */
	UFUNCTION(BlueprintCallable, Category = "Best Slayer|HUD") void SetHudScale(float InScale);
	/** Opacité du HUD choisie par le joueur (bornée par hud_opacity_min / max). */
	UFUNCTION(BlueprintCallable, Category = "Best Slayer|HUD") void SetHudOpacity(float InOpacity);

	/** Polices (celles du jeu par défaut : Cormorant demi-gras pour les titres, Source Sans 3 pour le reste). */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Best Slayer|HUD") FSlateFontInfo TitleFont;
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Best Slayer|HUD") FSlateFontInfo BodyFont;
	/** Chiffres de vie (Source Sans 3 gras, comme `ui_fonts.gd > number`). */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Best Slayer|HUD") FSlateFontInfo NumberFont;

protected:
	virtual void NativeOnInitialized() override;
	virtual void NativeTick(const FGeometry& MyGeometry, float InDeltaTime) override;
	virtual int32 NativePaint(const FPaintArgs& Args, const FGeometry& AllottedGeometry, const FSlateRect& MyCullingRect,
		FSlateWindowElementList& OutDrawElements, int32 LayerId, const FWidgetStyle& InWidgetStyle, bool bParentEnabled) const override;

private:
	FBSHudTuning Tuning;
	FBSHealthBarModel Health;
	FBSWaveHudModel Wave;
	FBSHudFadeModel Fade;
	float HudScale = 1.f;
	float HudOpacity = 1.f;
	float Clock = 0.f;
	bool bHasHero = false;
	bool bHasDirector = false;
	/** Nom du boss pour la bannière (bosses.json > name), lu quand il apparaît. */
	FText BossName;

	TWeakObjectPtr<ABSWaveDirector> Director;
	TWeakObjectPtr<UBSOfferScreenWidget> Offer;

	ABSWaveDirector* FindDirector();

	int32 PaintVitals(const FGeometry& Geo, FSlateWindowElementList& Out, int32 Layer, float S, float A) const;
	int32 PaintWaveLine(const FGeometry& Geo, FSlateWindowElementList& Out, int32 Layer, float S, float A) const;
	int32 PaintBanner(const FGeometry& Geo, FSlateWindowElementList& Out, int32 Layer, float S, float A) const;
	int32 PaintLowHealthEdges(const FGeometry& Geo, FSlateWindowElementList& Out, int32 Layer) const;
};
