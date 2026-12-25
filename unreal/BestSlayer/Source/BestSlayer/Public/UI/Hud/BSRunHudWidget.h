#pragma once

#include "Blueprint/UserWidget.h"
#include "Core/BSHoldLatch.h"
#include "CoreMinimal.h"
#include "Hero/Common/BSFlatJson.h"
#include "Items/BSTransformations.h"
#include "UI/Hud/BSRunHudBoard.h"
#include "UI/Hud/BSRunHudSheet.h"
#include "UI/Hud/BSRunHudStats.h"
#include "UI/Hud/BSRunOfferBoard.h"
#include "UI/Hud/BSRunOfferReserve.h"
#include "UI/Menus/BSMenuCatalog.h"
#include "UI/Menus/BSTextFit.h"
#include "Core/BSLangue.h"
#include "BSRunHudWidget.generated.h"

class ABSMatchDirector;
class ABSMatchPlayerController;
class UBSMatchHudWidget;
class UBSMenuTextures;
class UBSOfferScreenWidget;
class UBSProgressionSubsystem;
struct FBSItemDef;
struct FBSMenuRun;
struct FBSResourceAmount;

/**
 * HUD de progression d'une partie : niveau, XP, or et matériaux, objets portés, offres en réserve, coéquipiers, barres de
 * vie des ennemis blessés et des Élites, fiche du héros (Tab, ou Vue à la manette, tenue). Se pose au-dessus de
 * UBSMatchHudWidget, dont il suit l'opacité. Ouvre aussi la réserve : C, Souris 4 ou LB.
 */
UCLASS()
class BESTSLAYER_API UBSRunHudWidget : public UUserWidget
{
	GENERATED_BODY()

public:
	/** Textures : partagées avec le HUD de combat et l'écran des cartes. */
	void Setup(UBSMatchHudWidget* InMain, UBSOfferScreenWidget* InOffer, UBSMenuTextures* InTextures);

protected:
	virtual void NativeOnInitialized() override;
	virtual void NativeTick(const FGeometry& MyGeometry, float InDeltaTime) override;
	virtual int32 NativePaint(const FPaintArgs& Args, const FGeometry& AllottedGeometry, const FSlateRect& MyCullingRect,
		FSlateWindowElementList& OutDrawElements, int32 LayerId, const FWidgetStyle& InWidgetStyle, bool bParentEnabled) const override;

private:
	void LoadData();
	void Listen(UBSProgressionSubsystem& Progress);
	void HandleItemTaken(int32 PlayerSlot, const FBSItemDef& Item);
	void HandleResourceGained(int32 PlayerSlot, const TArray<FBSResourceAmount>& Gains, int32 OverflowXp);
	/** Emblèmes, valeurs avant et après et relances des cartes affichées. */
	void DescribeCards(TArray<FBSRunOfferExtra>& Out, int32& OutRerolls);
	/** Stats, transformations et mutateurs de la pause : mêmes noms et mêmes valeurs que la fiche. */
	void DescribeBuild(FBSMenuRun& Out);
	const FBSRunHudStatBook& BookOf(const FString& HeroId, const UBSProgressionSubsystem& Progress);
	/** Ce que le joueur a construit : transformations gagnées, puis mutations, braises et dettes de la forge. */
	TArray<FBSRunHudMutator> FormsOf(const FBSHeroStats& HeroStats, const FBSFlatJson& StatsJson) const;
	/** Touche de la réserve, et mort du héros qui l'ouvre. */
	void WatchReserve(const ABSMatchDirector& D, const ABSMatchPlayerController& PC, UBSProgressionSubsystem& Progress, float Dt);
	void FillView(const ABSMatchDirector& D, const ABSMatchPlayerController& PC, const UBSProgressionSubsystem& Progress);
	void FillAllies(const UBSProgressionSubsystem& Progress);
	void FillFoes(const ABSMatchDirector& D, const ABSMatchPlayerController& PC);
	void FillSheet(const ABSMatchDirector& D, const UBSProgressionSubsystem& Progress);

	FBSMenuFiles Files;
	FBSMenuCatalog Catalog;
	FBSFlatJson CardArt;
	/** tutorial.json : gestes de l'aide des touches ; vide après les premières parties. */
	FBSFlatJson Lessons;
	FBSFlatJson Loot;
	FBSTransformations Forms;
	FBSRunHudStatBook Book;
	/** Langue des noms et des libellés déjà lus (BSLangue::Revision). */
	int32 BookLangue = 1;
	FBSRunHudBoard Board;
	FBSRunHudView View;
	FBSRunHudSheetView Sheet;
	float SheetShown = 0.f;
	/** Fiche tenue, ou ouverte et fermée d'un appui (option de confort). */
	FBSKeyToggle SheetKey;
	mutable FBSTextFit::FMemory BoardFit;
	mutable FBSTextFit::FMemory SheetFit;
	float SheetWait = 0.f;
	/** Objets déjà rangés dans la vue, pour ne la refaire que quand ils changent. */
	int32 SeenPicked = -1;
	float DownFor = 0.f;
	/** Le héros est tombé avec des offres en réserve : elles s'ouvriront dès que possible. */
	bool bOpenOwed = false;
	/** Joueur neuf : ses premières cartes s'ouvrent d'elles-mêmes. */
	FBSRunFirstOffers First;
	float BaseWidth = 1920.f;
	/** Taille du héros pour les barres qui l'évitent (feedback.json > hero_readability.hero). */
	float HeroTallM = 1.9f;
	float HeroWideM = 0.9f;
	bool bLive = false;
	TWeakObjectPtr<UBSMatchHudWidget> Main;
	TWeakObjectPtr<UBSOfferScreenWidget> Offer;
	TWeakObjectPtr<UBSProgressionSubsystem> Heard;
	UPROPERTY(Transient) TObjectPtr<UBSMenuTextures> Textures;
};
