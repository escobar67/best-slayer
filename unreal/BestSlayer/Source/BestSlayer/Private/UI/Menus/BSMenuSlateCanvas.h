#pragma once

// Surface des menus réalisée avec Slate (moteur seulement). Une instance par dessin (UBSMenuWidget::NativePaint).

#include "CoreMinimal.h"
#include "Fonts/SlateFontInfo.h"
#include "Layout/Geometry.h"
#include "Rendering/DrawElements.h"
#include "UI/Menus/BSMenuCanvas.h"

class UBSMenuTextures;

class FBSMenuSlateCanvas : public IBSMenuCanvas
{
public:
	FBSMenuSlateCanvas(FSlateWindowElementList& InOut, int32 InLayer, const FGeometry& InGeo, UBSMenuTextures* InTextures);

	virtual float Width() const override { return ScreenW; }
	virtual float TextWidth(const FString& Text, const FBSMenuTextStyle& Style) const override;
	virtual FBSMenuPoint ImageSize(const FString& Path) const override;
	int32 LastLayer() const { return Layer + 1; }

	/** Lit les polices sur le fil du jeu, avant qu'un écran de chargement ne dessine depuis un autre. */
	static void WarmFonts();
	/** Police d'un style à l'échelle Px (pixels d'écran). */
	static FSlateFontInfo FontFor(const FBSMenuTextStyle& Style, float Px);

protected:
	virtual void DrawBox(const FBSMenuRect& R, const FBSMenuColor& C) override;
	virtual void DrawGradient(const FBSMenuRect& R, bool bAlongX, const TArray<FBSMenuStop>& Stops) override;
	virtual void DrawImage(const FString& Path, const FBSMenuRect& R, const FBSMenuRect& Uv, const FBSMenuColor& Tint) override;
	virtual void DrawTextLine(float X, float BaselineY, const FString& Text, const FBSMenuTextStyle& Style, float Scale) override;
	virtual void DrawGlow(const FBSMenuRect& R, float Spread, const FBSMenuColor& C) override;
	virtual void DrawPoly(const TArray<FBSMenuPoint>& Points, const FBSMenuColor& C) override;
	virtual void DrawStroke(const TArray<FBSMenuPoint>& Points, float T, const FBSMenuColor& C) override;
	virtual void DrawMesh(const FBSMenuMeshRef& M, const FBSMenuPlace& At, float Alpha) override;

private:
	FSlateWindowElementList& Out;
	const FGeometry& Geo;
	UBSMenuTextures* Textures;
	int32 Layer;
	/** Pixels locaux par pixel de la base 1080p. */
	float S = 1.f;
	float ScreenW = 1920.f;
	/** Nature du dernier dessin : Slate regroupe une même couche par ressource, l'ordre n'est sûr qu'entre dessins de même nature. */
	FString LastKind;

	void Enter(const FString& Kind);
	FVector2f Pos(float X, float Y) const { return FVector2f(X * S, Y * S); }
};
