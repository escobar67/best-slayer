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
struct FBSMerchantStall;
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
	/** Relit les options du joueur (taille et opacité du HUD, mode daltonien, mouvements réduits). */
	void ReadOptions();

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
	/** HUD demandé par les menus du jeu : caché derrière un écran, options relues à sa fermeture. */
	void WatchMenus();
	/** Opacité du HUD de combat : écran des cartes, puis réglage du joueur. */
	float HudAlpha() const { return Fade.Alpha() * HudOpacity; }
	/** Rouge de danger, adapté au mode daltonien. */
	FLinearColor Danger(const FLinearColor& C) const;
	int32 PaintStall(const FGeometry& Geo, FSlateWindowElementList& Out, int32 Layer, float S, const ABSMatchDirector& D, const FBSMerchantStall& Stall) const;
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
	/** Choix du héros et du boss, avec les touches (départ, pause, fin). */
	int32 PaintChoice(const FGeometry& Geo, FSlateWindowElementList& Out, int32 Layer, float S, float Top, float A) const;
	int32 PaintDown(const FGeometry& Geo, FSlateWindowElementList& Out, int32 Layer, float S, const ABSMatchDirector& D) const;
	int32 PaintHurt(const FGeometry& Geo, FSlateWindowElementList& Out, int32 Layer, float S) const;
	int32 PaintStagger(const FGeometry& Geo, FSlateWindowElementList& Out, int32 Layer, float S, float Top) const;
	UFUNCTION() void HandleStagger(float Value, float Maximum);
	UFUNCTION() void HandleStaggered();
	void HandleHurt(const FVector& From);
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
	TWeakObjectPtr<UBSMatchHeroRig> HurtRig;
	FVector HurtFrom = FVector::ZeroVector;
	float HurtAge = 100.f;
	float BossDeadAge = 0.f;
	bool bBarClosed = false;
	int32 SeenPhase = 1;
	FString BossName;
	FString BossEpithet;
	float EndAge = 0.f;
	float Clock = 0.f;
	float HudScale = 1.f;
	float HudOpacity = 1.f;
	bool bReduceMotion = false;
	bool bMenuOver = false;
	EBSColorblindMode ColorMode = EBSColorblindMode::None;
	FBSDangerPalette DangerPalette;
	/** Échelle de l'écran seule : plancher de taille des textes, posé à chaque dessin. */
	mutable float BasePx = 1.f;
	FSlateFontInfo TitleFont;
	FSlateFontInfo BodyFont;
	FSlateFontInfo NumberFont;
};
