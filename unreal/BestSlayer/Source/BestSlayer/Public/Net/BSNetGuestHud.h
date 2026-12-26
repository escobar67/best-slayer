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
#include "BSNetGuestHud.generated.h"

class ABSBossBase;
class FBSNetGuestWorld;
class UBSMatchHeroRig;
class UBSMenuTextures;
class UBSNetGuestHudWidget;
class UBSNetGuestRunWidget;

namespace BSHudGuides { struct FStyle; }

/**
 * HUD d'un invité : mêmes dessins, mêmes réglages et même écran des cartes que la partie seule, nourris par ce que l'hôte
 * envoie (FBSNetGuestBoard). Le jeu ne se fige jamais pendant un choix de cartes : les autres continuent.
 */
UCLASS()
class BESTSLAYER_API ABSNetGuestHud : public ABSCombatHud
{
	GENERATED_BODY()

public:
	ABSNetGuestHud();
	virtual void SetCombatHudVisible(bool bShow) override;
	/** Haut de l'écran, pour les marques d'équipe : une annonce s'y lit, et taille du HUD. */
	void ReadTop(bool& bOutBanner, float& OutScale) const;
	/** Opacité du HUD de combat : nulle derrière un menu et pendant l'entrée d'un boss. */
	float ReadAlpha() const;

protected:
	virtual void BeginPlay() override;

private:
	UPROPERTY() TObjectPtr<UBSNetGuestHudWidget> Fight;
	/** Niveau, bourse, objets, coéquipiers, barres des ennemis, cartes et fiche du héros. */
	UPROPERTY() TObjectPtr<UBSNetGuestRunWidget> Run;
	UPROPERTY() TObjectPtr<UBSMenuTextures> Pictures;
};

/** HUD de combat d'un invité : vie, capacités, vague, boss, bannières, viseur, dangers hors champ, mise à terre. */
UCLASS()
class BESTSLAYER_API UBSNetGuestHudWidget : public UUserWidget
{
	GENERATED_BODY()

public:
	void Setup(UBSOfferScreenWidget* InOffer, UBSMenuTextures* InPictures);
	void SetShown(bool bShow);
	/** Opacité à suivre par le HUD de progression ; 0 derrière un menu et en fin de partie. */
	float RunAlpha() const;
	float GetHudScale() const { return HudScale; }
	bool IsAnnouncing() const { return Reading.News.IsShowing() || Entry.CardAge < Entry.CardS; }
	/** Part du HUD de progression encore montrée : il s'efface avec le calme. */
	float CalmAlpha() const { return Reading.Calm.Alpha(); }
	/** Part gardée pendant un coup de boss : niveau, ressources et objets attendent. */
	float StillAlpha() const { return Reading.Still(); }
	FBSRunHudGaugeLayout GaugeLayout() const;
	/** Plaques du haut de l'écran, que les barres d'ennemis laissent libres. */
	const TArray<FBSMenuRect>& TopPlates() const { return Reading.TopPlates(); }
	bool WantsOfferReserve() const { return bOfferReserve; }
	void SetCovered(float Share) { Covered = Share; }

protected:
	virtual void NativeOnInitialized() override;
	virtual void NativeTick(const FGeometry& MyGeometry, float InDeltaTime) override;
	virtual int32 NativePaint(const FPaintArgs& Args, const FGeometry& AllottedGeometry, const FSlateRect& MyCullingRect,
		FSlateWindowElementList& OutDrawElements, int32 LayerId, const FWidgetStyle& InWidgetStyle, bool bParentEnabled) const override;

private:
	/** Capacité du bas à droite. */
	struct FCell
	{
		FString Name;
		FString Key;
		float Ready = 1.f;
		bool bShown = false;
		bool bGauge = false;
		float SinceReady = 100.f;
		FBSMatchCooldown Clock;
	};
	/** Entrée d'un boss (feedback.json > boss_show). */
	struct FEntry
	{
		float CardS = 3.f, BandPx = 64.f, BandS = 0.35f, NamePx = 64.f, EpithetPx = 20.f;
		float IntroFlash = 0.5f, PhaseFlash = 0.55f, DeathFlash = 0.7f, Shake = 0.f, PhaseShake = 0.f, DeathShake = 0.f;
		float Bands = 0.f, Age = 0.f, RevealS = 0.f;
		bool bRevealed = true;
		bool bStaged = false;
		float CardAge = 1000.f, FlashAge = 1000.f, FlashAlpha = 0.f;
		FLinearColor Accent = FLinearColor::Red;
	};
	/** Viseur (hud.json > aim_cursor), px à 1080p. */
	struct FSight
	{
		bool bOn = true;
		FLinearColor Color = FLinearColor(0.96f, 0.93f, 0.86f);
		float Size = 1.f, Alpha = 0.7f, FadeS = 0.15f;
		float Dot = 1.5f, Tick = 6.f, Gap = 4.f, Width = 1.5f, Outline = 0.75f, OutlineAlpha = 0.45f;
		float Spread = 7.f, SpreadHoldS = 0.08f, SpreadBackS = 0.15f;
		float Target = 16.f, TargetWidth = 1.5f, TargetAlpha = 0.85f, TargetMarginM = 0.5f, TargetRangeM = 40.f, TargetFadeS = 0.08f;
	};

	FBSNetGuestWorld* Guest() const;
	void ReadSight();
	void ReadEntry();
	void Shake(float Trauma) const;
	void ReadIcons(const FString& Hero);
	/** Options du joueur : HUD, daltonisme, mouvements et flashs réduits, aide à la visée. */
	void ReadOptions();
	void WatchMenus();
	void WatchBoss(const FBSNetGuestWorld& World, float Dt);
	void WatchSight(const FBSNetGuestWorld& World, bool bDown, float Dt);
	bool IsFoeAimed(const UBSMatchHeroRig& Rig) const;
	void WatchThreats(const FBSNetGuestWorld& World, bool bDown);
	void Feed(int32 Index, const FString& Name, const TCHAR* ActionId, float ReadyShare, bool bGauge, float Dt);
	float HudAlpha() const { return Fade.Alpha() * HudOpacity * ShownK * (1.f - Entry.Bands) * (1.f - Covered); }
	FLinearColor Danger(const FLinearColor& C) const;

	int32 PaintEdges(const FGeometry& Geo, FSlateWindowElementList& Out, int32 Layer) const;
	int32 PaintSight(const FGeometry& Geo, FSlateWindowElementList& Out, int32 Layer, float S) const;
	int32 PaintThreats(const FGeometry& Geo, FSlateWindowElementList& Out, int32 Layer, float S) const;
	int32 PaintEntry(const FGeometry& Geo, FSlateWindowElementList& Out, int32 Layer, float S) const;
	int32 PaintGauges(const FGeometry& Geo, FSlateWindowElementList& Out, int32 Layer, bool bDown) const;
	/** Flèches, noms et distances des lieux à rejoindre. */
	int32 PaintGuides(const FGeometry& Geo, FSlateWindowElementList& Out, int32 Layer, float S, const FBSNetGuestWorld& World) const;
	/** Polices, taille et opacité de ce HUD, pour les dessins communs (UI/BSHudGuides.h). */
	BSHudGuides::FStyle GuideStyle(float S) const;
	int32 PaintTop(const FGeometry& Geo, FSlateWindowElementList& Out, int32 Layer, float S, const FBSNetGuestWorld& World, float& OutBottom) const;
	/** Jauge du convoi et ce qu'elle demande ; rend le bas du dessin. */
	float PaintEscort(const FGeometry& Geo, FSlateWindowElementList& Out, int32 Layer, float S, float Top, const FBSNetGuestWorld& World) const;
	int32 PaintBossBar(const FGeometry& Geo, FSlateWindowElementList& Out, int32 Layer, float& OutBottom) const;
	int32 PaintBanners(const FGeometry& Geo, FSlateWindowElementList& Out, int32 Layer, float S, const FBSNetGuestWorld& World, float Above) const;
	/** Étal du Marchand Louche, ou invite d'interaction : ce que ce joueur a au contact. */
	int32 PaintStall(const FGeometry& Geo, FSlateWindowElementList& Out, int32 Layer, float S, const FBSNetGuestWorld& World) const;
	int32 PaintPrompt(const FGeometry& Geo, FSlateWindowElementList& Out, int32 Layer, float S, const FBSNetGuestWorld& World) const;
	/** Petites nouvelles (achat, coffre, Faille), empilées au-dessus de la vie. */
	int32 PaintNotes(const FGeometry& Geo, FSlateWindowElementList& Out, int32 Layer, float S, const FBSNetGuestWorld& World) const;
	int32 PaintHurt(const FGeometry& Geo, FSlateWindowElementList& Out, int32 Layer, float S, const FBSNetGuestWorld& World) const;
	int32 PaintDown(const FGeometry& Geo, FSlateWindowElementList& Out, int32 Layer, float S, const FBSNetGuestWorld& World) const;
	/** Bandeau centré qui s'efface sur les côtés. */
	void Ribbon(const FGeometry& Geo, FSlateWindowElementList& Out, int32 Layer, float S, float Top, const FString& Title,
		const FString& Sub, const FLinearColor& Color, float Alpha, float Scale) const;
	UFUNCTION() void HandleStagger(float Value, float Maximum);
	UFUNCTION() void HandleStaggered();

	/** Calme, viseur, annonces et sons écrits : les mêmes que chez l'hôte. */
	void WatchReading(const FBSNetGuestWorld& World, bool bDown, float Dt);
	FBSHudReading Reading;
	/** Numéro de la dernière grande annonce déjà mise en file. */
	int32 HeardToast = 0;

	static constexpr int32 CellCount = 3;
	FCell Cells[CellCount];
	FString CellIcons[CellCount];
	FBSHudTuning Tuning;
	FBSHealthBarModel Health;
	FBSWaveHudModel Wave;
	FBSBossBarModel BossBar;
	FBSHudFadeModel Fade;
	FEntry Entry;
	FSight Sight;
	FBSFlatJson BossJson;
	FBSDangerPalette DangerPalette;
	TArray<FBSMatchThreat> Threats;
	FBSRunHudCrescents Crescents;
	FString Again;
	float AgainS = 0.f;
	float AgainShare = 0.f;
	TWeakObjectPtr<ABSBossBase> Foe;
	TWeakObjectPtr<UBSOfferScreenWidget> Offer;
	UPROPERTY(Transient) TObjectPtr<UBSMenuTextures> Pictures;
	FString IconHero;
	FString BossName;
	FString BossEpithet;
	int32 SeenPhase = 1;
	float BossDeadAge = 0.f;
	bool bBarClosed = false;
	bool bShown = true;
	bool bMenuOver = false;
	bool bOptionsPushed = false;
	bool bOfferReserve = true;
	bool bReduceMotion = false;
	bool bPhotosensitive = false;
	float ShownK = 1.f;
	/** Barre des compétences : 1 montrée, 0 effacée (à terre). */
	float SkillsK = 1.f;
	float Covered = 0.f;
	float HudScale = 1.f;
	float HudOpacity = 1.f;
	float SightShown = 0.f;
	float SightSpread = 0.f;
	float SightTarget = 0.f;
	float Clock = 0.f;
	EBSColorblindMode ColorMode = EBSColorblindMode::None;
	mutable float BasePx = 1.f;
	FSlateFontInfo TitleFont;
	FSlateFontInfo BodyFont;
	FSlateFontInfo NumberFont;
};
