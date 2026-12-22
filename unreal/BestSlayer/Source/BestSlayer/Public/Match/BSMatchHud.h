#pragma once

#include "Blueprint/UserWidget.h"
#include "CoreMinimal.h"
#include "Fonts/SlateFontInfo.h"
#include "UI/BSCombatHud.h"
#include "UI/BSHudModels.h"
#include "BSMatchHud.generated.h"

class ABSBossBase;
class ABSMatchDirector;
class UBSMatchHeroRig;
class UBSMatchHudWidget;

/**
 * HUD d'une partie complète : garde l'écran des cartes de ABSCombatHud et remplace son HUD de combat, écrit pour le
 * Fantassin et la mini-version, par UBSMatchHudWidget, qui lit n'importe quel héros et le directeur de partie.
 */
UCLASS()
class BESTSLAYER_API ABSMatchHud : public ABSCombatHud
{
	GENERATED_BODY()

protected:
	virtual void BeginPlay() override;

private:
	UPROPERTY() TObjectPtr<UBSMatchHudWidget> MatchHud;
};

/** Affichage de la partie, dessiné avec les aides et les réglages du HUD de combat (hud.json, polices du jeu). */
UCLASS()
class BESTSLAYER_API UBSMatchHudWidget : public UUserWidget
{
	GENERATED_BODY()

public:
	void Setup(UBSOfferScreenWidget* InOffer);

protected:
	virtual void NativeOnInitialized() override;
	virtual void NativeTick(const FGeometry& MyGeometry, float InDeltaTime) override;
	virtual int32 NativePaint(const FPaintArgs& Args, const FGeometry& AllottedGeometry, const FSlateRect& MyCullingRect,
		FSlateWindowElementList& OutDrawElements, int32 LayerId, const FWidgetStyle& InWidgetStyle, bool bParentEnabled) const override;

private:
	/** Capacité du bas à droite : part de recharge (1 = vient de partir), ou jauge à remplir. */
	struct FSlot
	{
		FString Name;
		FString Key;
		float Ready = 1.f;
		bool bShown = false;
		bool bGauge = false;
		float SinceReady = 100.f;
	};

	ABSMatchDirector* Director() const;
	void WatchBoss(float Dt);
	static EBSHudPhase PhaseOf(const ABSMatchDirector& D);
	void FeedSlot(int32 Index, const TCHAR* Name, const TCHAR* Key, const TCHAR* Pad, float ReadyShare, bool bGauge, float Dt);

	int32 PaintVitals(const FGeometry& Geo, FSlateWindowElementList& Out, int32 Layer, float S) const;
	int32 PaintSlots(const FGeometry& Geo, FSlateWindowElementList& Out, int32 Layer, float S) const;
	int32 PaintTop(const FGeometry& Geo, FSlateWindowElementList& Out, int32 Layer, float S, const ABSMatchDirector& D) const;
	int32 PaintBanner(const FGeometry& Geo, FSlateWindowElementList& Out, int32 Layer, float S, const ABSMatchDirector& D) const;
	int32 PaintGains(const FGeometry& Geo, FSlateWindowElementList& Out, int32 Layer, float S, const ABSMatchDirector& D) const;
	int32 PaintPrompt(const FGeometry& Geo, FSlateWindowElementList& Out, int32 Layer, float S, const ABSMatchDirector& D) const;
	int32 PaintEnd(const FGeometry& Geo, FSlateWindowElementList& Out, int32 Layer, float S, const ABSMatchDirector& D) const;
	int32 PaintEdges(const FGeometry& Geo, FSlateWindowElementList& Out, int32 Layer) const;
	/** Bandeau centré, qui s'efface sur les côtés : titre et sous-titre. */
	void Band(const FGeometry& Geo, FSlateWindowElementList& Out, int32 Layer, float S, float Top, const FString& Title,
		const FString& Sub, const FLinearColor& Color, float Alpha, float Scale) const;
	bool OnPad() const;

	static constexpr int32 SlotCount = 3;
	FSlot Slots[SlotCount];
	FBSHudTuning Tuning;
	FBSHealthBarModel Health;
	FBSWaveHudModel Wave;
	FBSBossBarModel BossBar;
	FBSHudFadeModel Fade;
	TWeakObjectPtr<ABSBossBase> Boss;
	TWeakObjectPtr<UBSOfferScreenWidget> Offer;
	int32 SeenPhase = 1;
	FString BossName;
	FString BossEpithet;
	float EndAge = 0.f;
	float Clock = 0.f;
	FSlateFontInfo TitleFont;
	FSlateFontInfo BodyFont;
	FSlateFontInfo NumberFont;
};
