#pragma once

// Surface de dessin des menus, SANS moteur. Les écrans (accueil, pause, fin de partie, hub) mesurent et dessinent sur
// IBSMenuCanvas en pixels de la base 1080p ; Unreal la réalise avec Slate (BSMenuSlateCanvas), le cloud avec un
// enregistreur (Private/Tests/BSMenusTest.cpp). Le même code de mise en page tourne donc dans le jeu, les tests et les aperçus.

#include "CoreMinimal.h"

#include <memory>

/** Couleur sRGB (0..1), convertie en linéaire par la réalisation moteur. */
struct FBSMenuColor
{
	float R = 1.f;
	float G = 1.f;
	float B = 1.f;
	float A = 1.f;
	/** Même couleur, opacité multipliée. */
	FBSMenuColor Fade(float K) const { return FBSMenuColor{R, G, B, A * K}; }
	/** Même couleur, opacité remplacée. */
	FBSMenuColor WithA(float NewA) const { return FBSMenuColor{R, G, B, NewA}; }
	static FBSMenuColor Hex(uint32 Rgb, float InA = 1.f)
	{
		return FBSMenuColor{static_cast<float>((Rgb >> 16) & 255u) / 255.f, static_cast<float>((Rgb >> 8) & 255u) / 255.f,
			static_cast<float>(Rgb & 255u) / 255.f, InA};
	}
};

struct FBSMenuPoint
{
	float X = 0.f;
	float Y = 0.f;
};

struct FBSMenuRect
{
	float X = 0.f;
	float Y = 0.f;
	float W = 0.f;
	float H = 0.f;
	float Right() const { return X + W; }
	float Bottom() const { return Y + H; }
	bool Contains(const FBSMenuPoint& P) const { return P.X >= X && P.X <= X + W && P.Y >= Y && P.Y <= Y + H; }
	FBSMenuRect Grow(float D) const { return FBSMenuRect{X - D, Y - D, W + 2.f * D, H + 2.f * D}; }
};

/** Triangles colorés par sommet, calculés une fois et redessinés tels quels : un seul dessin, quel que soit leur nombre. */
struct FBSMenuMesh
{
	TArray<FBSMenuPoint> Points;
	TArray<FBSMenuColor> Colors;
	TArray<uint32> Tris;
	/** Quatre coins dans l'ordre du tour, une couleur par coin. */
	void Quad(const FBSMenuPoint& A, const FBSMenuPoint& B, const FBSMenuPoint& C, const FBSMenuPoint& D, const FBSMenuColor& Ca, const FBSMenuColor& Cb, const FBSMenuColor& Cc, const FBSMenuColor& Cd)
	{
		const uint32 At = static_cast<uint32>(Points.Num());
		for (const FBSMenuPoint& P : {A, B, C, D}) { Points.Add(P); }
		for (const FBSMenuColor& P : {Ca, Cb, Cc, Cd}) { Colors.Add(P); }
		for (const uint32 I : {0u, 1u, 2u, 0u, 2u, 3u}) { Tris.Add(At + I); }
	}
	void Quad(const FBSMenuPoint& A, const FBSMenuPoint& B, const FBSMenuPoint& C, const FBSMenuPoint& D, const FBSMenuColor& Tint) { Quad(A, B, C, D, Tint, Tint, Tint, Tint); }
};

using FBSMenuMeshRef = std::shared_ptr<const FBSMenuMesh>;

/** Place d'un maillage : agrandi de K autour de (0, 0), puis posé en (X, Y). */
struct FBSMenuPlace
{
	float K = 1.f;
	float X = 0.f;
	float Y = 0.f;
};

/** Polices du jeu : Cormorant (titres, noms, entrées de menu) et Source Sans 3 (tout le reste). */
enum class EBSMenuFont : uint8 { Title, Body, Label, Number };
enum class EBSMenuAlign : uint8 { Left, Center, Right };

struct FBSMenuTextStyle
{
	EBSMenuFont Font = EBSMenuFont::Body;
	/** Taille en pixels à 1080p. */
	float Px = 20.f;
	FBSMenuColor Color;
	EBSMenuAlign Align = EBSMenuAlign::Left;
	/** Espacement des lettres (millièmes de cadratin). */
	float Tracking = 0.f;
	/** Ombre portée (px) ; 0 : aucune. */
	float Shadow = 2.f;
	FBSMenuTextStyle Tint(const FBSMenuColor& C) const { FBSMenuTextStyle S = *this; S.Color = C; return S; }
	FBSMenuTextStyle At(float NewPx) const { FBSMenuTextStyle S = *this; S.Px = NewPx; return S; }
	FBSMenuTextStyle Aligned(EBSMenuAlign NewAlign) const { FBSMenuTextStyle S = *this; S.Align = NewAlign; return S; }
};

/** Arrêt d'un dégradé : position 0..1 et couleur. */
struct FBSMenuStop
{
	float At = 0.f;
	FBSMenuColor Color;
};

/**
 * Surface de dessin : hauteur fixe de 1080, largeur selon l'écran. Les méthodes publiques appliquent l'opacité et le
 * décalage courants (BSMenuLayer) puis appellent la réalisation.
 */
class BESTSLAYER_API IBSMenuCanvas
{
public:
	virtual ~IBSMenuCanvas() = default;

	static constexpr float Height = 1080.f;
	virtual float Width() const = 0;
	/** Largeur d'une ligne de texte. */
	virtual float TextWidth(const FString& Text, const FBSMenuTextStyle& Style) const = 0;
	/** Dimensions d'une image d'assets/ui (0 si absente). */
	virtual FBSMenuPoint ImageSize(const FString& Path) const = 0;

	void Box(const FBSMenuRect& R, const FBSMenuColor& C);
	/** Cadre de T px, dessiné à l'intérieur. */
	void Frame(const FBSMenuRect& R, float T, const FBSMenuColor& C);
	/** bAlongX : la couleur change de gauche à droite, sinon de haut en bas. */
	void Gradient(const FBSMenuRect& R, bool bAlongX, const TArray<FBSMenuStop>& Stops);
	/** Image d'assets/ui (chemin relatif) ; Uv en fractions 0..1 de l'image. Absente : rien. */
	void Image(const FString& Path, const FBSMenuRect& R, const FBSMenuRect& Uv, const FBSMenuColor& Tint);
	/** Image qui remplit R sans déformation (recadrée au point Focus 0..1). */
	void ImageCover(const FString& Path, const FBSMenuRect& R, const FBSMenuPoint& Focus, const FBSMenuColor& Tint);
	/** Texte dont la LIGNE DE BASE est à Y (deux polices posées à la même Y s'alignent). Scale : autour du point (X, Y). */
	void Text(float X, float BaselineY, const FString& Text, const FBSMenuTextStyle& Style, float Scale = 1.f);
	/** Lueur douce autour d'un rectangle, éteinte à Spread px. */
	void Glow(const FBSMenuRect& R, float Spread, const FBSMenuColor& C);
	/** Polygone convexe plein, bord adouci (pictogrammes du HUD). */
	void Poly(const TArray<FBSMenuPoint>& Points, const FBSMenuColor& C);
	/** Ligne brisée de T px ; fermée si le dernier point est aussi le premier. */
	void Stroke(const TArray<FBSMenuPoint>& Points, float T, const FBSMenuColor& C);
	/** Maillage préparé, posé en At. */
	void Mesh(const FBSMenuMeshRef& M, const FBSMenuPlace& At = FBSMenuPlace(), float Alpha = 1.f);
	/** Cercle de rayon Radius : plein (T ≤ 0) ou trait de T px. */
	void Circle(const FBSMenuPoint& Center, float Radius, float T, const FBSMenuColor& C);

	/** Coupe un texte aux espaces pour tenir dans MaxWidth (« \n » respecté). */
	TArray<FString> Wrap(const FString& Text, const FBSMenuTextStyle& Style, float MaxWidth) const;
	/** Texte coupé, une ligne tous les Leading px ; renvoie la ligne de base suivante. Au-delà de MaxLines : « … ». */
	virtual float Paragraph(float X, float BaselineY, float MaxWidth, const FString& Text, const FBSMenuTextStyle& Style, float Leading, int32 MaxLines = 99);
	/** Texte ramené à MaxWidth : taille réduite jusqu'à MinPx, puis « … ». */
	virtual void TextFit(float X, float BaselineY, float MaxWidth, const FString& Text, const FBSMenuTextStyle& Style, float MinPx = 18.f);

	float Opacity() const { return CurrentAlpha; }

	/** Part de la taille d'origine gardée à l'écran : moins de 1 sur un HUD réduit. */
	virtual float Reduction() const { return 1.f; }

	/** Vrai : les textes gardent la taille demandée (lettre gravée sur une touche, dessinée avec elle). Voir FBSTextFit. */
	mutable bool bExactText = false;

protected:
	virtual void DrawBox(const FBSMenuRect& R, const FBSMenuColor& C) = 0;
	virtual void DrawGradient(const FBSMenuRect& R, bool bAlongX, const TArray<FBSMenuStop>& Stops) = 0;
	virtual void DrawImage(const FString& Path, const FBSMenuRect& R, const FBSMenuRect& Uv, const FBSMenuColor& Tint) = 0;
	virtual void DrawTextLine(float X, float BaselineY, const FString& Text, const FBSMenuTextStyle& Style, float Scale) = 0;
	virtual void DrawGlow(const FBSMenuRect& R, float Spread, const FBSMenuColor& C) = 0;
	/** Formes libres : une surface qui ne sert qu'à des boîtes et du texte n'a pas à les réaliser. */
	virtual void DrawPoly(const TArray<FBSMenuPoint>&, const FBSMenuColor&) {}
	virtual void DrawStroke(const TArray<FBSMenuPoint>&, float, const FBSMenuColor&) {}
	/** Sans réalisation propre : un polygone par triangle, à la couleur moyenne de ses coins. */
	virtual void DrawMesh(const FBSMenuMeshRef& M, const FBSMenuPlace& At, float Alpha);

private:
	friend class FBSMenuLayer;
	float CurrentAlpha = 1.f;
	float ShiftX = 0.f;
	float ShiftY = 0.f;
	TArray<FBSMenuPoint> Shifted(const TArray<FBSMenuPoint>& Points) const;
	FBSMenuRect Shifted(const FBSMenuRect& R) const { return FBSMenuRect{R.X + ShiftX, R.Y + ShiftY, R.W, R.H}; }
};

/** Opacité et décalage appliqués à tout ce qui est dessiné tant que l'objet existe (entrées animées, fondus). */
class BESTSLAYER_API FBSMenuLayer
{
public:
	FBSMenuLayer(IBSMenuCanvas& InCanvas, float Alpha, float Dx = 0.f, float Dy = 0.f);
	~FBSMenuLayer();
	FBSMenuLayer(const FBSMenuLayer&) = delete;
	FBSMenuLayer& operator=(const FBSMenuLayer&) = delete;

private:
	IBSMenuCanvas& Canvas;
	float SavedAlpha;
	float SavedX;
	float SavedY;
};
