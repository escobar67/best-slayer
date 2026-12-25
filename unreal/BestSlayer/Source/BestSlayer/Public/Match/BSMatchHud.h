#pragma once

#include "Blueprint/UserWidget.h"
#include "CoreMinimal.h"
#include "Fonts/SlateFontInfo.h"
#include "Hero/Common/BSFlatJson.h"
#include "Match/BSMatchPlay.h"
#include "UI/BSCombatHud.h"
#include "UI/BSHudModels.h"
#include "UI/BSHudReading.h"
#include "UI/Hud/BSRunHudGauges.h"
#include "BSMatchHud.generated.h"

namespace BSHudGuides { struct FStyle; }
class ABSBossBase;
class ABSMatchDirector;
class UBSMatchHeroRig;
struct FBSMerchantStall;
class UBSMatchHudWidget;
class UBSMenuTextures;
class UBSRunHudWidget;

/**
 * HUD d'une partie complète : garde l'écran des cartes de ABSCombatHud et remplace son HUD de combat, écrit pour le
 * Fantassin et la partie courte, par UBSMatchHudWidget, qui lit n'importe quel héros et le directeur de partie.
 */
UCLASS()
class BESTSLAYER_API ABSMatchHud : public ABSCombatHud
{
	GENERATED_BODY()

public:
	/** Le HUD de la partie s'efface ou revient en fondu (0,25 s). */
	virtual void SetCombatHudVisible(bool bShow) override;
	/** Haut de l'écran, pour les marques d'équipe : une annonce s'y lit, et taille du HUD. */
	void ReadTop(bool& bOutBanner, float& OutScale) const;
	/** Opacité du HUD de combat : nulle derrière un menu et pendant l'entrée d'un boss. */
	float ReadAlpha() const;

protected:
	virtual void BeginPlay() override;

private:
	UPROPERTY() TObjectPtr<UBSMatchHudWidget> MatchHud;
	/** Niveau, or, objets, coéquipiers, barres des ennemis, fiche du héros. */
	UPROPERTY() TObjectPtr<UBSRunHudWidget> RunHud;
	/** Images communes au HUD, aux cartes et à la fiche. */
	UPROPERTY() TObjectPtr<UBSMenuTextures> Pictures;
};

/** Affichage de la partie, dessiné avec les aides et les réglages du HUD de combat (hud.json, polices du jeu). */
UCLASS()
class BESTSLAYER_API UBSMatchHudWidget : public UUserWidget
{
	GENERATED_BODY()

public:
	void Setup(UBSOfferScreenWidget* InOffer, UBSMenuTextures* InPictures);
	/** Efface ou rend le HUD de combat, en fondu ; sans effet sur le bilan de fin ni sur les menus. */
	void SetShown(bool bShow);
	/** Opacité à suivre par le HUD de progression ; 0 derrière un menu et en fin de partie. */
	float RunAlpha() const;
	float GetHudScale() const { return HudScale; }
	/** Objets ramassés à l'écran (base 1080), que les repères de porte évitent ; largeur nulle : aucun. */
	void SetFeedBox(const FBSMenuRect& Box)
	{
		bFeed = Box.W > 0.f;
		if (bFeed) { FeedBox = Box; } // gardée à la disparition : le repère redescend en glissant
	}
	bool IsAnnouncing() const { return Reading.News.IsShowing() || Show.CardAge < Show.CardS; }
	/** Part du HUD de progression encore montrée : il s'efface avec le calme. */
	float CalmAlpha() const { return Reading.Calm.Alpha(); }
	/** Part gardée pendant un coup de boss : niveau, ressources et objets attendent. */
	float StillAlpha() const { return Reading.Still(); }
	/** Place de la vie et des capacités (hud.json), et confort choisi par le joueur. */
	FBSRunHudGaugeLayout GaugeLayout() const;
	/** Plaques du haut de l'écran, que les barres d'ennemis laissent libres. */
	const TArray<FBSMenuRect>& TopPlates() const { return Reading.TopPlates(); }
	bool WantsOfferReserve() const { return bOfferReserve; }
	/** Part de la fiche du héros à l'écran : le HUD lui laisse la place. */
	void SetCovered(float Share) { Covered = Share; }
	/** Relit les options du joueur : HUD, daltonisme, mouvements et flashs réduits, sensibilité du regard. */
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
		FBSMatchCooldown Clock;
	};

	/** Entrée des boss (feedback.json > boss_show) : bandes noires, HUD effacé, puis éclat et carte-titre à l'impact. */
	struct FBossShow
	{
		float CardS = 3.f, BandPx = 64.f, BandS = 0.35f, NamePx = 64.f, EpithetPx = 20.f;
		float IntroFlash = 0.5f, PhaseFlash = 0.55f, DeathFlash = 0.7f;
		/** Part des bandes noires à l'écran, temps depuis l'apparition et instant de la carte (s). */
		float Bands = 0.f, Age = 0.f, RevealS = 0.f;
		bool bRevealed = false;
		/** UBSBossStage joue l'arrivée, secousse comprise. */
		bool bStaged = false;
		float CardAge = 100.f, FlashAge = 100.f, FlashAlpha = 0.f;
		FLinearColor Accent = FLinearColor::Red;
	};

	/** Viseur au centre (hud.json > aim_cursor), mêmes réglages que le jeu Godot ; px à 1080p. */
	struct FAim
	{
		bool bOn = true;
		FLinearColor Color = FLinearColor(0.96f, 0.93f, 0.86f);
		float Size = 1.f, Alpha = 0.7f, FadeS = 0.15f;
		float Dot = 1.5f, Tick = 6.f, Gap = 4.f, Width = 1.5f, Outline = 0.75f, OutlineAlpha = 0.45f;
		float Spread = 7.f, SpreadHoldS = 0.08f, SpreadBackS = 0.15f;
		float Target = 16.f, TargetWidth = 1.5f, TargetAlpha = 0.85f, TargetMarginM = 0.5f, TargetRangeM = 40.f, TargetFadeS = 0.08f;
	};

	void ReadAim();
	void ReadShow();
	/** Chemins des icônes de capacités du héros (hud.json > forged_hud). */
	void ReadIcons(const FString& Hero);
	/** Viseur : apparition, écart à l'attaque, et coins quand un ennemi est visé à portée. */
	void WatchAim(const ABSMatchDirector& D, const UBSMatchHeroRig* Rig, float Dt);
	bool IsFoeAimed(const UBSMatchHeroRig& Rig) const;
	int32 PaintAim(const FGeometry& Geo, FSlateWindowElementList& Out, int32 Layer, float S) const;
	/** Flèches au bord de l'image vers les événements et la Faille hors du cadre. */
	int32 PaintGuides(const FGeometry& Geo, FSlateWindowElementList& Out, int32 Layer, float S, const ABSMatchDirector& D) const;
	/** Polices, taille et opacité de ce HUD, pour les dessins communs (UI/BSHudGuides.h). */
	BSHudGuides::FStyle GuideStyle(float S) const;
	/** Dangers hors de l'image : boss, coup qui se prépare, tir qui arrive, ennemi proche (hud_danger.gd). */
	void WatchThreats(const ABSMatchDirector& D);
	int32 PaintThreats(const FGeometry& Geo, FSlateWindowElementList& Out, int32 Layer, float S) const;
	/** Bandes noires, éclat et carte-titre du boss. */
	int32 PaintBossShow(const FGeometry& Geo, FSlateWindowElementList& Out, int32 Layer, float S) const;
	void TickBossShow(const ABSBossBase* Now, float Dt, float LiveDt);
	/** Direction au bord de l'image d'un point du monde (nulle s'il est visible), et sa place dans l'image (0 à 1). */
	bool AimAt(const FVector& World, float Aspect, float Safe, FVector2D& OutWay, FVector2f* OutSpot = nullptr) const;
	ABSMatchDirector* Director() const;
	/** HUD demandé par les menus du jeu : caché derrière un écran, options relues à sa fermeture. */
	void WatchMenus();
	/** Opacité du HUD de combat : écran des cartes, réglage du joueur, puis entrée d'un boss. */
	float HudAlpha() const { return Fade.Alpha() * HudOpacity * ShownK * (1.f - Show.Bands) * (1.f - Covered); }
	/** Rouge de danger, adapté au mode daltonien. */
	FLinearColor Danger(const FLinearColor& C) const;
	int32 PaintStall(const FGeometry& Geo, FSlateWindowElementList& Out, int32 Layer, float S, const ABSMatchDirector& D, const FBSMerchantStall& Stall) const;
	/** Dt : temps de jeu, nul en pause et ralenti avec le monde ; LiveDt : temps réel hors pause, pour les éclats et la carte. */
	void WatchBoss(float Dt, float LiveDt);
	static EBSHudPhase PhaseOf(const ABSMatchDirector& D);
	void FeedSlot(int32 Index, const FString& Name, const TCHAR* ActionId, float ReadyShare, bool bGauge, float Dt);

	int32 PaintVitals(const FGeometry& Geo, FSlateWindowElementList& Out, int32 Layer) const;
	int32 PaintSlots(const FGeometry& Geo, FSlateWindowElementList& Out, int32 Layer) const;
	/** OutBottom : bas du bloc du haut, sous lequel la bannière se place. */
	int32 PaintTop(const FGeometry& Geo, FSlateWindowElementList& Out, int32 Layer, float S, const ABSMatchDirector& D, float& OutBottom) const;
	int32 PaintBanner(const FGeometry& Geo, FSlateWindowElementList& Out, int32 Layer, float S, const ABSMatchDirector& D, float Above) const;
	int32 PaintGains(const FGeometry& Geo, FSlateWindowElementList& Out, int32 Layer, float S, const ABSMatchDirector& D) const;
	int32 PaintPrompt(const FGeometry& Geo, FSlateWindowElementList& Out, int32 Layer, float S, const ABSMatchDirector& D) const;
	int32 PaintEnd(const FGeometry& Geo, FSlateWindowElementList& Out, int32 Layer, float S, const ABSMatchDirector& D) const;
	/** Choix du héros et du boss, avec les touches (départ, pause, fin). */
	int32 PaintChoice(const FGeometry& Geo, FSlateWindowElementList& Out, int32 Layer, float S, float Top, float A) const;
	int32 PaintDown(const FGeometry& Geo, FSlateWindowElementList& Out, int32 Layer, float S, const ABSMatchDirector& D) const;
	int32 PaintHurt(const FGeometry& Geo, FSlateWindowElementList& Out, int32 Layer, float S) const;
	UFUNCTION() void HandleStagger(float Value, float Maximum);
	UFUNCTION() void HandleStaggered();
	void HandleHurt(const FVector& From);
	int32 PaintEdges(const FGeometry& Geo, FSlateWindowElementList& Out, int32 Layer) const;
	/** Bandeau centré, qui s'efface sur les côtés : titre et sous-titre. */
	void Band(const FGeometry& Geo, FSlateWindowElementList& Out, int32 Layer, float S, float Top, const FString& Title,
		const FString& Sub, const FLinearColor& Color, float Alpha, float Scale) const;
	/** Touche choisie par le joueur pour cette action, sur l'appareil qu'il tient. */
	FString KeyLabel(const TCHAR* ActionId) const;
	bool OnPad() const;

	/** Calme, viseur, annonces et sons écrits : les mêmes que chez l'invité. */
	void WatchReading(const ABSMatchDirector& D, float Dt);
	FBSHudReading Reading;
	/** Dernière annonce de la partie déjà lue (FBSMatchToast::Serial). */
	int32 HeardToast = 0;

	static constexpr int32 SlotCount = 3;
	FSlot Slots[SlotCount];
	FBSHudTuning Tuning;
	FBSHealthBarModel Health;
	FBSWaveHudModel Wave;
	FBSBossBarModel BossBar;
	FBSHudFadeModel Fade;
	/** Demandé par les menus ou la mise en scène de fin, et part encore visible (0 à 1). */
	bool bShown = true;
	float ShownK = 1.f;
	/** Compétences visibles : 0 pendant le K.O. du héros. */
	float SkillsK = 1.f;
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
	FBossShow Show;
	FBSFlatJson BossJson;
	TArray<FBSMatchThreat> Threats;
	/** Icônes des capacités (dash, compétence, ultime), relatives à assets/ui. */
	FString SlotIcons[SlotCount];
	UPROPERTY(Transient) TObjectPtr<UBSMenuTextures> Pictures;
	/** Second appui possible sur la compétence. */
	FString Again;
	float AgainS = 0.f;
	float AgainShare = 0.f;
	FBSRunHudCrescents Crescents;
	FBSMenuRect FeedBox;
	bool bFeed = false;
	float FeedK = 0.f;
	float Covered = 0.f;
	bool bOfferReserve = true;
	FString IconHero;
	FAim Aim;
	float AimShown = 0.f;
	float AimSpread = 0.f;
	float AimTarget = 0.f;
	/** Options poussées au héros, à la caméra et aux effets, posés après ce HUD. */
	bool bOptionsPushed = false;
	bool bReduceMotion = false;
	bool bPhotosensitive = false;
	bool bMenuOver = false;
	EBSColorblindMode ColorMode = EBSColorblindMode::None;
	FBSDangerPalette DangerPalette;
	/** Échelle de l'écran seule : plancher de taille des textes, posé à chaque dessin. */
	mutable float BasePx = 1.f;
	FSlateFontInfo TitleFont;
	FSlateFontInfo BodyFont;
	FSlateFontInfo NumberFont;
};
