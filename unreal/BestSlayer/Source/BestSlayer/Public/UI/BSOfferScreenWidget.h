#pragma once

#include "CoreMinimal.h"
#include "Blueprint/UserWidget.h"
#include "UI/BSOfferModels.h"
#include "BSOfferScreenWidget.generated.h"

DECLARE_DYNAMIC_MULTICAST_DELEGATE_TwoParams(FBSOnOfferCardChosen, const FString&, CardId, int32, Index);
/** Une offre vient de s'ouvrir sans cartes : le propriétaire (partie, ou aperçu) doit appeler SetCards. */
DECLARE_MULTICAST_DELEGATE_TwoParams(FBSOnOfferCardsNeeded, EBSOfferKind /*Kind*/, int32 /*Level*/);
DECLARE_DYNAMIC_MULTICAST_DELEGATE_OneParam(FBSOnOfferOpenChanged, bool, bOpen);

/** Textes d'une carte déjà coupés en lignes (cache de l'écran des cartes). */
struct FBSOfferCardLayout
{
	TArray<FString> NameLines;
	TArray<FString> EffectLines;
	float EffectPx = 20.f;
	/** Effets qui ne tiennent pas sur la carte (« … +N », détail complet sous la rangée). */
	int32 HiddenEffects = 0;
};

/**
 * Écran des cartes d'amélioration (GDD Écran d'amélioration ; maquette levelup v3) : titre « NIVEAU 2 ! », trois
 * cartes au cadre de leur famille de rareté (fer, argent violet, or ; lumière qui tourne autour d'un Unique),
 * étiquettes, effets en clair, « Nouveau » ou « ×2 → ×3 ». Choix à la souris, aux touches 1/2/3, aux flèches ou à la
 * manette ; verrou anti-clic (progression.json > offer_lock_*). Dessiné en C++ (NativePaint), sans .uasset.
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
	/** Cartes de l'offre ouverte (ignoré si aucune offre n'est ouverte). */
	void SetCards(const TArray<FBSOfferCard>& Cards);
	/** Fin de partie pendant une offre : tout est abandonné, l'écran se ferme sans choix. */
	UFUNCTION(BlueprintCallable, Category = "Best Slayer|Cartes") void ClearOffers();

	UFUNCTION(BlueprintPure, Category = "Best Slayer|Cartes") bool IsOfferOpen() const { return Queue.IsOpen() || ExitAge >= 0.f; }
	/**
	 * Délai de secours (s) : une offre ouverte qui n'a reçu aucune carte est abandonnée (erreur au journal) au lieu de
	 * laisser la partie figée en pause. Le serveur de partie répond en quelques images ; 3 s, c'est une panne.
	 */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Best Slayer|Cartes") float NoCardsTimeoutS = 3.f;
	/** Réduire les mouvements : pas de lévitation, de respiration ni de lumière qui tourne. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Best Slayer|Cartes") bool bReduceMotion = false;

	UPROPERTY(BlueprintAssignable) FBSOnOfferCardChosen OnCardChosen;
	UPROPERTY(BlueprintAssignable) FBSOnOfferOpenChanged OnOpenChanged;
	FBSOnOfferCardsNeeded OnCardsNeeded;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Best Slayer|Cartes") FSlateFontInfo TitleFont;
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Best Slayer|Cartes") FSlateFontInfo BodyFont;
	/** Ligne de rareté, étiquettes, aide (Source Sans 3 demi-gras, `ui_fonts.gd > celeste_tech`). */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Best Slayer|Cartes") FSlateFontInfo LabelFont;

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
	int32 ExitChosen = -1;
	TArray<FBSOfferCard> ExitCards;
	EBSOfferKind ExitKind = EBSOfferKind::Level;
	int32 ExitLevel = 0;
	int32 ExitBatchIndex = 1;
	int32 ExitBatchTotal = 0;
	/** Choix refusé (verrou) : petite secousse de la carte visée (celle de la touche 1/2/3, ou la sélection). */
	float RefusedAge = 1.0e9f;
	int32 RefusedIndex = -1;
	/** Mise en page des textes des cartes (coupures de lignes), refaite seulement quand les cartes ou l'échelle changent. */
	mutable TArray<FBSOfferCardLayout> Layouts;
	mutable float LayoutScale = -1.f;
	mutable int32 LayoutSerial = -1;
	int32 CardsSerial = 0;
	int32 Hovered = -1;
	/** Lévitation lissée de chaque carte (0 = posée, 1 = sélectionnée). */
	float Lift[8] = {};
	bool bShownEventSent = false;
	bool bWasOpen = false;

	void OpenIfIdle();
	void TryChoose(int32 Index);
	void Move(int32 Step);
	void SetOpenState(bool bOpen);

	/** Rectangle de la carte Index (pixels locaux), décalages d'animation compris. */
	FBox2f CardRect(const FGeometry& Geo, int32 Index, int32 Count) const;
	int32 CardAt(const FGeometry& Geo, const FVector2f& Local) const;
	int32 PaintCard(const FGeometry& Geo, FSlateWindowElementList& Out, int32 Layer, const FBSOfferCard& Card, const FBSOfferCardLayout& L,
		int32 Index, int32 Count, float Appear, bool bSelected, bool bChosen, bool bExit, float ExitT, float S) const;
	/** Ligne de détail sous la rangée : tous les effets de la carte visée (rien n'est coupé). */
	int32 PaintDetail(const FGeometry& Geo, FSlateWindowElementList& Out, int32 Layer, const FBSOfferCard& Card, float Top, float S, float A) const;
	void EnsureLayouts(const TArray<FBSOfferCard>& Cards, float S) const;
};
