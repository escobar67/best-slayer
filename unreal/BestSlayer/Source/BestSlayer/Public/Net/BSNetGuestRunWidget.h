#pragma once

#include "Blueprint/UserWidget.h"
#include "Core/BSHoldLatch.h"
#include "CoreMinimal.h"
#include "Hero/Common/BSFlatJson.h"
#include "Items/BSTransformations.h"
#include "Net/BSNetGuestScreens.h"
#include "UI/Hud/BSRunHudBoard.h"
#include "UI/Hud/BSRunHudSheet.h"
#include "UI/Hud/BSRunHudStats.h"
#include "UI/Hud/BSRunOfferBoard.h"
#include "UI/Hud/BSRunOfferReserve.h"
#include "UI/Menus/BSMenuCatalog.h"
#include "UI/Menus/BSTextFit.h"
#include "Core/BSLangue.h"
#include "BSNetGuestRunWidget.generated.h"

class ABSNetGuestController;
class FBSNetGuestWorld;
class UBSMenuTextures;
class UBSNetGuestHudWidget;
class UBSOfferScreenWidget;
struct FBSItemDef;
struct FBSMenuRun;

/**
 * Progression d'un invité : niveau, bourse, objets, coéquipiers, barres des ennemis et fiche du héros, plus les cartes à
 * choisir. Le tirage, les relances et le choix sont à l'hôte : une carte prise n'est posée qu'à sa réponse.
 */
UCLASS()
class BESTSLAYER_API UBSNetGuestRunWidget : public UUserWidget
{
	GENERATED_BODY()

public:
	void Setup(UBSNetGuestHudWidget* InMain, UBSOfferScreenWidget* InOffer, UBSMenuTextures* InTextures);

protected:
	virtual void NativeOnInitialized() override;
	virtual void NativeTick(const FGeometry& MyGeometry, float InDeltaTime) override;
	virtual int32 NativePaint(const FPaintArgs& Args, const FGeometry& AllottedGeometry, const FSlateRect& MyCullingRect,
		FSlateWindowElementList& OutDrawElements, int32 LayerId, const FWidgetStyle& InWidgetStyle, bool bParentEnabled) const override;

private:
	FBSNetGuestWorld* Guest() const;
	void LoadData();
	const FBSRunHudStatBook& BookOf(FBSNetGuestWorld& World);
	/** Ouvre, nourrit et referme l'écran des cartes d'après les offres de l'hôte. */
	void WatchOffers(FBSNetGuestWorld& World, const ABSNetGuestController& PC, float Dt);
	void ShowCards(FBSNetGuestWorld& World);
	void DescribeCards(TArray<FBSRunOfferExtra>& Out, int32& OutRerolls);
	/** Relances de l'offre à l'écran. */
	static int32 RerollsFor(const FBSNetGuestWorld& World);
	void DescribeBuild(FBSMenuRun& Out);
	void FillView(FBSNetGuestWorld& World, const ABSNetGuestController& PC);
	void FillFoes(const FBSNetGuestWorld& World, const ABSNetGuestController& PC);
	void FillSheet(FBSNetGuestWorld& World, const ABSNetGuestController& PC);
	void HandleCardsNeeded(EBSOfferKind Kind, int32 Level);
	UFUNCTION() void HandleChosen(const FString& CardId, int32 Index);
	UFUNCTION() void HandleOpen(bool bOpen);

	FBSMenuFiles Files;
	FBSMenuCatalog Catalog;
	FBSFlatJson CardArt;
	/** Touches enseignées (tutorial.json), pour l'aide des premières parties. */
	FBSFlatJson Lessons;
	FBSFlatJson Loot;
	FBSTransformations Forms;
	FBSRunHudStatBook Book;
	/** Langue des noms et des libellés déjà lus (BSLangue::Revision). */
	int32 BookLangue = 1;
	FBSRunHudBoard Board;
	FBSRunHudView View;
	FBSRunHudSheetView Sheet;
	/** Cartes montrées, dans l'ordre de l'écran. */
	TArray<FBSItemDef> Shown;
	FBSNetShownOffer ShownOffer;
	int32 SeenStamp = -1;
	/** Offres données à l'écran et pas encore choisies. */
	TArray<int32> Queued;
	bool bCardsWanted = false;
	bool bOpenOwed = false;
	/** Joueur neuf : ses premières cartes s'ouvrent d'elles-mêmes, comme chez l'hôte. */
	FBSRunFirstOffers First;
	float DownFor = 0.f;
	int32 SeenPicked = -1;
	/** Ce que la pause et l'écran de fin montrent déjà : signature des cartes et niveau. */
	uint32 SentSign = 0;
	int32 SentLevel = -1;
	/** Mutateurs dont les images sont déjà demandées. */
	TArray<FString> SeenRules;
	/** XP de bourse pleine déjà annoncée. */
	int32 SeenOverflow = 0;
	bool bIconsRead = false;
	float SheetShown = 0.f;
	/** Fiche tenue, ou ouverte et fermée d'un appui (option de confort). */
	FBSKeyToggle SheetKey;
	mutable FBSTextFit::FMemory BoardFit;
	mutable FBSTextFit::FMemory SheetFit;
	float SheetWait = 0.f;
	float BaseWidth = 1920.f;
	/** Taille du héros pour les barres qui l'évitent (feedback.json > hero_readability.hero). */
	float HeroTallM = 1.9f;
	float HeroWideM = 0.9f;
	bool bLive = false;
	TWeakObjectPtr<UBSNetGuestHudWidget> Main;
	TWeakObjectPtr<UBSOfferScreenWidget> Offer;
	UPROPERTY(Transient) TObjectPtr<UBSMenuTextures> Textures;
};
