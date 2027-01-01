#pragma once

// Surface du HUD et des écrans du PvP réalisée avec Slate (moteur seulement). Une instance par dessin ; appeler Flush()
// puis LastLayer() à la fin.

#include "CoreMinimal.h"
#include "Layout/Geometry.h"
#include "PvP/BSPvpCanvas.h"
#include "Rendering/DrawElements.h"

class UBSMenuTextures;

class FBSPvpSlateCanvas : public IBSPvpCanvas
{
public:
	FBSPvpSlateCanvas(FSlateWindowElementList& InOut, int32 InLayer, const FGeometry& InGeo, UBSMenuTextures* InTextures);

	virtual float Width() const override { return ScreenW; }
	virtual float TextWidth(const FString& Text, EBSMenuFont Font, float Px) const override;
	int32 LastLayer() const { return Layer + 1; }

protected:
	virtual void EmitMesh(const FBSPvpMesh& Mesh) override;
	virtual void EmitText(float X, float BaselineY, const FString& Text, EBSMenuFont Font, float Px, const FBSMenuColor& C, float Gap) override;
	virtual void EmitImage(const FString& Path, const FBSMenuRect& R, const FBSMenuRect& Uv, const FBSMenuColor& Tint) override;

private:
	/** Nature du dernier dessin : Slate ne garantit l'ordre qu'entre couches différentes. */
	enum class EKind : uint8 { None, Mesh, Text, Image };
	void Enter(EKind Kind);
	FVector2f Pos(float X, float Y) const { return FVector2f(X * S, Y * S); }

	FSlateWindowElementList& Out;
	const FGeometry& Geo;
	UBSMenuTextures* Textures;
	int32 Layer;
	/** Pixels locaux par pixel de la base 1080p. */
	float S = 1.f;
	float ScreenW = 1920.f;
	EKind Last = EKind::None;
};

/** Surface qui mesure sans rien dessiner : où tombe un clic, hors de l'image en cours. */
class FBSPvpMeasureCanvas : public IBSPvpCanvas
{
public:
	explicit FBSPvpMeasureCanvas(const FGeometry& InGeo);
	virtual float Width() const override { return ScreenW; }
	virtual float TextWidth(const FString& Text, EBSMenuFont Font, float Px) const override;

protected:
	virtual void EmitMesh(const FBSPvpMesh& Mesh) override {}
	virtual void EmitText(float X, float BaselineY, const FString& Text, EBSMenuFont Font, float Px, const FBSMenuColor& C, float Gap) override {}
	virtual void EmitImage(const FString& Path, const FBSMenuRect& R, const FBSMenuRect& Uv, const FBSMenuColor& Tint) override {}

private:
	float S = 1.f;
	float ScreenW = 1920.f;
};
