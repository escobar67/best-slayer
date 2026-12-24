#pragma once

#include "Blueprint/UserWidget.h"
#include "CoreMinimal.h"
#include "Net/BSNetPlates.h"
#include "Fonts/SlateFontInfo.h"
#include "Net/BSNetPlay.h"
#include "UI/Hud/BSRunHudSignals.h"
#include "BSNetOverlayWidget.generated.h"

class UBSMenuTextures;
class UBSNetSubsystem;

/**
 * Ce que le jeu en ligne ajoute à l'écran pendant une partie, chez l'hôte comme chez l'invité (hud_signals.gd) : signaux
 * d'équipe, nom des alliés au-dessus d'eux, allées et venues des joueurs, qualité de la liaison. Le salon et la reconnexion sont des menus
 * (UI/Menus/BSMenuOnline). Créé et retiré par UBSNetSubsystem.
 */
UCLASS()
class BESTSLAYER_API UBSNetOverlayWidget : public UUserWidget
{
	GENERATED_BODY()

public:
	void Setup(UBSNetSubsystem* InNet);
	/** Montre une phrase quelques secondes ; Slot : joueur concerné (0 : aucun), pour sa couleur. */
	void Say(const FString& Line, int32 FromSlot);
	/** Une phrase est encore à l'écran. */
	bool IsTalking() const { return Lines.Num() > 0; }
	/** Couleur d'un joueur, la même que sur sa stèle et dans la liste de l'équipe (arena_waves.json > revive.marker_colors). */
	static FLinearColor SlotColor(int32 Slot);

protected:
	virtual void NativeOnInitialized() override;
	virtual void NativeTick(const FGeometry& MyGeometry, float InDeltaTime) override;
	virtual int32 NativePaint(const FPaintArgs& Args, const FGeometry& AllottedGeometry, const FSlateRect& MyCullingRect,
		FSlateWindowElementList& OutDrawElements, int32 LayerId, const FWidgetStyle& InWidgetStyle, bool bParentEnabled) const override;

private:
	struct FLine
	{
		FString Text;
		int32 Slot = 0;
		float AgeS = 0.f;
	};
	/** Le jeu répond : ni menu, ni voile de chargement, ni partie figée. */
	bool IsPlaying() const;
	/** Nom d'un allié au-dessus de son héros, à sa couleur ; sa vie dessous quand il est blessé. */
	struct FPlate
	{
		int32 Slot = 0;
		FString Name;
		FVector2f At = FVector2f(0.f, 0.f);
		float Alpha = 1.f;
		/** À terre : sa stèle, sa distance (m) et plus de barre de vie. */
		bool bDown = false;
		int32 FarM = 0;
		/** Part de vie ; ≥ 1 : pas de barre. */
		float Health = 1.f;
		/** Remontée en cours (px), pour ne pas toucher le nom d'un autre. */
		float Lift = 0.f;
	};
	/** Allié hors de l'image : une flèche nommée s'il est à terre, un simple chevron sinon. */
	struct FEdge
	{
		int32 Slot = 0;
		FString Name;
		FVector2D Way = FVector2D(0.0, 1.0);
		bool bDown = false;
		int32 FarM = 0;
		float Alpha = 0.f;
		/** Écart (rad) pris pour ne couvrir aucun autre repère. */
		float Turn = 0.f;
		/** Haut de son nom sous sa flèche (px, négatif au-dessus), rejoint en glissant. */
		float DropPx = 0.f;
		/** Place de son nom (BSNetPlates::EdgeLabels). */
		FBSNetPlateBox Words;
	};
	void SendSignal(const FGeometry& Geo);
	/** S : échelle 1080p de l'écran. */
	void PlacePlates(const FVector2f& Screen, float S, float Dt);
	FSlateFontInfo PlateFont(float S) const;
	void PaintPlates(const FGeometry& Geo, FSlateWindowElementList& Out, int32 Layer, float S) const;
	void PaintEdges(const FGeometry& Geo, FSlateWindowElementList& Out, int32 Layer, float S) const;
	void PlaceMarks();
	/** Point du monde à l'écran (px locaux) ; faux s'il est derrière la caméra ou hors du cadre. OutWay : direction du bord. */
	bool Project(const FVector& World, const FVector2f& Screen, FVector2f& OutSpot, FVector2D& OutWay, float Safe = 0.94f) const;
	void PaintLines(const FGeometry& Geo, FSlateWindowElementList& Out, int32 Layer, float S) const;
	void PaintPing(const FGeometry& Geo, FSlateWindowElementList& Out, int32 Layer, float S) const;

	TWeakObjectPtr<UBSNetSubsystem> Net;
	TArray<FLine> Lines;
	TArray<FBSRunHudSignalMark> Marks;
	TArray<FPlate> Plates;
	TArray<FEdge> Edges;
	float Clock = 0.f;
	/** Opacité du HUD de combat, suivie par les noms et les signaux. */
	float HudShown = 1.f;
	FBSRunHudSignalEye Eye;
	FBSRunHudSignalGlide Glide;
	FBSRunHudSignalTuning Drawing;
	UPROPERTY() TObjectPtr<UBSMenuTextures> Pictures;
	bool bReduceMotion = false;
	FSlateFontInfo BodyFont;
	FSlateFontInfo NumberFont;
};
