#pragma once

#include "CoreMinimal.h"
#include "Blueprint/UserWidget.h"
#include "UI/BSOfferModels.h"
#include "UI/Hud/BSRunOfferBoard.h"
#include "UI/Menus/BSMenuWidget.h"
#include "BSOfferScreenWidget.generated.h"

DECLARE_DYNAMIC_MULTICAST_DELEGATE_TwoParams(FBSOnOfferCardChosen, const FString&, CardId, int32, Index);
/** Une offre vient de s'ouvrir sans cartes : le propriétaire (partie, ou aperçu) doit appeler SetCards. */
DECLARE_MULTICAST_DELEGATE_TwoParams(FBSOnOfferCardsNeeded, EBSOfferKind /*Kind*/, int32 /*Level*/);
DECLARE_DYNAMIC_MULTICAST_DELEGATE_OneParam(FBSOnOfferOpenChanged, bool, bOpen);

/**
 * Écran des cartes d'amélioration (GDD Écran d'amélioration ; maquette levelup v3) : titre « NIVEAU 2 ! », trois
 * cartes au cadre de leur famille de rareté (fer, argent violet, or ; lumière qui tourne autour d'un Unique),
 * emblème peint, effets en clair, valeurs avant et après, transformation, « ×2 → ×3 », « Nouveau » si le Foyer vient de l'ouvrir. Choix à la souris, aux touches 1/2/3, aux flèches ou à la
 * manette ; relance (R, Y, clic) ; verrou anti-clic (progression.json > offer_lock_*). Dessin : BSRunOfferBoard, sans .uasset.
 * Le tirage des cartes n'est pas fait ici : l'écran les reçoit (SetCards) et annonce le choix (OnCardChosen).
 */
UCLASS()
class BESTSLAYER_API UBSOfferScreenWidget : public UUserWidget
{
	GENERATED_BODY()

public:
	void SetTuning(const FBSHudTuning& InTuning);

	UFUNCTION(BlueprintCallable, Category = "Best Slayer|Cartes") void EnqueueLevelOffer(int32 Level);
	UFUNCTION(BlueprintCallable, Category = "Best Slayer|Cartes") void EnqueueBossOffer();
	/** Titre de l'offre ouverte, quand celle montrée n'est pas celle de la file (invité en ligne). */
	void Retitle(bool bBoss, int32 Level) { Queue.Retitle(bBoss ? EBSOfferKind::Boss : EBSOfferKind::Level, Level); }
	/** Cartes de l'offre ouverte (ignoré si aucune offre n'est ouverte). */
	void SetCards(const TArray<FBSOfferCard>& Cards);
	/** Fin de partie pendant une offre : tout est abandonné, l'écran se ferme sans choix. */
	UFUNCTION(BlueprintCallable, Category = "Best Slayer|Cartes") void ClearOffers();
	/** Aucune carte possible pour l'offre ouverte : passe à la suivante, ou rend la main au jeu. */
	void SkipOffer();

	UFUNCTION(BlueprintPure, Category = "Best Slayer|Cartes") bool IsOfferOpen() const { return Queue.IsOpen() || ExitAge >= 0.f; }
	/**
	 * Délai de secours (s) : une offre ouverte qui n'a reçu aucune carte est abandonnée (erreur au journal) au lieu de
	 * laisser la partie figée en pause. Le serveur de partie répond en quelques images ; 3 s, c'est une panne.
	 */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Best Slayer|Cartes") float NoCardsTimeoutS = 3.f;
	/** Réduire les mouvements : pas de lévitation, de respiration ni de lumière qui tourne. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Best Slayer|Cartes") bool bReduceMotion = false;
	/** Attenuer les flashs : pas d'éclat blanc ni de lumière qui tourne vite. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Best Slayer|Cartes") bool bPhotosensitive = false;

	UPROPERTY(BlueprintAssignable) FBSOnOfferCardChosen OnCardChosen;
	UPROPERTY(BlueprintAssignable) FBSOnOfferOpenChanged OnOpenChanged;
	FBSOnOfferCardsNeeded OnCardsNeeded;

	/**
	 * Posés par la partie. DescribeCards : emblèmes, valeurs avant et après des cartes affichées, relances restantes
	 * (−1 : pas de relance). AskReroll : demande de nouvelles cartes, faux si refus.
	 */
	TFunction<void(TArray<FBSRunOfferExtra>& /*OutExtras*/, int32& /*OutRerolls*/)> DescribeCards;
	TFunction<bool()> AskReroll;
	/** Images partagées avec le HUD : les emblèmes ne se chargent qu'une fois. */
	void ShareTextures(UBSMenuTextures* InTextures) { Textures = InTextures; }

protected:
	/** Sons et effets (banque de sons, Niagara) : branchés dans un Blueprint dérivé. BestRarity : 0 commun … 5 unique. */
	UFUNCTION(BlueprintImplementableEvent, Category = "Best Slayer|Présentation") void BP_OnOfferShown(int32 BestRarity);
	UFUNCTION(BlueprintImplementableEvent, Category = "Best Slayer|Présentation") void BP_OnSelectionMoved(int32 Index);
	UFUNCTION(BlueprintImplementableEvent, Category = "Best Slayer|Présentation") void BP_OnCardChosen(int32 Index, int32 Rarity);
	UFUNCTION(BlueprintImplementableEvent, Category = "Best Slayer|Présentation") void BP_OnChoiceRefused();
	/** Le verrou anti-clic vient de s'ouvrir (petit son « prêt »). */
	UFUNCTION(BlueprintImplementableEvent, Category = "Best Slayer|Présentation") void BP_OnUnlocked();

	virtual void NativeOnInitialized() override;
	virtual void NativeTick(const FGeometry& MyGeometry, float InDeltaTime) override;
	virtual int32 NativePaint(const FPaintArgs& Args, const FGeometry& AllottedGeometry, const FSlateRect& MyCullingRect,
		FSlateWindowElementList& OutDrawElements, int32 LayerId, const FWidgetStyle& InWidgetStyle, bool bParentEnabled) const override;
	virtual FReply NativeOnKeyDown(const FGeometry& InGeometry, const FKeyEvent& InKeyEvent) override;
	virtual FReply NativeOnAnalogValueChanged(const FGeometry& InGeometry, const FAnalogInputEvent& InAnalogEvent) override;
	virtual FReply NativeOnMouseMove(const FGeometry& InGeometry, const FPointerEvent& InMouseEvent) override;
	virtual FReply NativeOnMouseButtonDown(const FGeometry& InGeometry, const FPointerEvent& InMouseEvent) override;

private:
	FBSHudTuning Tuning;
	FBSOfferQueue Queue;
	FBSStickStepper Stick;
	/** Sticks gauche et droit lus séparément (relâcher l'un n'annule pas l'autre). */
	float StickLeftX = 0.f;
	float StickRightX = 0.f;
	/** Dernière entrée venue d'une manette : l'aide parle de la manette. */
	bool bGamepadLast = false;
	bool bUnlockSent = false;
	float Clock = 0.f;
	/** Fond assombri 0..1 (entrée et sortie de l'écran). */
	float Scrim = 0.f;
	/** Animation de sortie après un choix : cartes gardées pour l'afficher, −1 = aucune. */
	float ExitAge = -1.f;
	/** Une carte prise face cachée se montre : on la lit avant de rendre la main. */
	bool IsRevealing() const;
	int32 ExitChosen = -1;
	TArray<FBSOfferCard> ExitCards;
	TArray<FBSRunOfferExtra> ExitExtras;
	EBSOfferKind ExitKind = EBSOfferKind::Level;
	int32 ExitLevel = 0;
	int32 ExitBatchIndex = 1;
	int32 ExitBatchTotal = 0;
	/** Choix refusé (verrou) : petite secousse de la carte visée (celle de la touche 1/2/3, ou la sélection). */
	float RefusedAge = 1.0e9f;
	int32 RefusedIndex = -1;
	/** Compléments des cartes affichées et relances restantes. */
	TArray<FBSRunOfferExtra> Extras;
	int32 Rerolls = -1;
	bool bRerollHover = false;
	float RerollDeniedAge = 1.0e9f;
	UPROPERTY(Transient) TObjectPtr<UBSMenuTextures> Textures;
	/** Lévitation lissée de chaque carte (0 = posée, 1 = sélectionnée). */
	float Lift[8] = {};
	bool bShownEventSent = false;
	bool bWasOpen = false;

	void OpenIfIdle();
	void TryChoose(int32 Index);
	void Move(int32 Step);
	void SetOpenState(bool bOpen);

	void TryReroll();
	/** Point de la souris et largeur de l'écran dans la base 1080p. */
	FBSMenuPoint ToBase(const FGeometry& Geo, const FPointerEvent& Event) const;
	static float BaseWidth(const FGeometry& Geo);
	int32 CardAt(const FGeometry& Geo, const FBSMenuPoint& At) const;
};
