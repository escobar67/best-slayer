#pragma once

#include "Blueprint/UserWidget.h"
#include "CoreMinimal.h"
#include "Fonts/SlateFontInfo.h"
#include "Net/BSNetPlay.h"
#include "BSNetOverlayWidget.generated.h"

class UBSNetSubsystem;

/**
 * Ce que le jeu en ligne ajoute à l'écran, chez l'hôte comme chez l'invité (portage de hud_signals.gd, reconnect_overlay.gd
 * et net_lobby_panel.gd) : signaux d'équipe, allées et venues des joueurs, reconnexion en cours, qualité de la liaison, et
 * la table du salon tant qu'on n'est pas en partie. Créé et retiré par UBSNetSubsystem.
 */
UCLASS()
class BESTSLAYER_API UBSNetOverlayWidget : public UUserWidget
{
	GENERATED_BODY()

public:
	void Setup(UBSNetSubsystem* InNet, bool bMatch);
	/** Montre une phrase quelques secondes ; Slot : joueur concerné (0 : aucun), pour sa couleur. */
	void Say(const FString& Line, int32 FromSlot);
	/** Une phrase est encore à l'écran. */
	bool IsTalking() const { return Lines.Num() > 0; }
	/** Couleur d'un joueur, la même que sur sa stèle et dans la liste de l'équipe (arena_waves.json > revive.marker_colors). */
	static FLinearColor SlotColor(int32 Slot);

	bool bInMatch = false;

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
	/** Signal prêt à dessiner : point montré, haut et bas de la cible (cm). */
	struct FMark
	{
		EBSNetSignal Kind = EBSNetSignal::Rally;
		int32 Slot = 0;
		float AgeS = 0.f;
		FVector Anchor = FVector::ZeroVector;
		FVector Feet = FVector::ZeroVector;
		float DistM = 0.f;
	};

	/** Le jeu répond : ni menu, ni voile de chargement, ni partie figée. */
	bool IsPlaying() const;
	void SendSignal(const FGeometry& Geo);
	void PlaceMarks();
	/** Point du monde à l'écran (px locaux) ; faux s'il est derrière la caméra ou hors du cadre. OutWay : direction du bord. */
	bool Project(const FVector& World, const FVector2f& Screen, FVector2f& OutSpot, FVector2D& OutWay) const;
	void PaintGlyph(const FGeometry& Geo, FSlateWindowElementList& Out, int32 Layer, EBSNetSignal Kind, const FVector2f& At, float R, float U, const FLinearColor& Tone, const FLinearColor& Dark) const;
	void PaintMark(const FGeometry& Geo, FSlateWindowElementList& Out, int32 Layer, const FMark& Mark) const;
	void PaintLines(const FGeometry& Geo, FSlateWindowElementList& Out, int32 Layer, float S) const;
	void PaintReconnect(const FGeometry& Geo, FSlateWindowElementList& Out, int32 Layer, float S) const;
	void PaintLobby(const FGeometry& Geo, FSlateWindowElementList& Out, int32 Layer, float S) const;
	void PaintPing(const FGeometry& Geo, FSlateWindowElementList& Out, int32 Layer, float S) const;

	TWeakObjectPtr<UBSNetSubsystem> Net;
	TArray<FLine> Lines;
	TArray<FMark> Marks;
	bool bReduceMotion = false;
	/** Reprise en cours : apparition du voile, 0 à 1. */
	float LostK = 0.f;
	float Clock = 0.f;
	FSlateFontInfo TitleFont;
	FSlateFontInfo BodyFont;
	FSlateFontInfo NumberFont;
};
