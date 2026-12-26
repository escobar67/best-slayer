#pragma once

// Surface de dessin du HUD et des écrans du PvP, SANS moteur : formes (polygones, traits, disques) anticrénelées en
// maillages de triangles, textes et images, en pixels de la base 1080p. Unreal la réalise avec Slate
// (Private/PvP/BSPvpSlateCanvas), le cloud avec un enregistreur (tests et aperçus de unreal/tools/pvp_previews.py).

#include "CoreMinimal.h"
#include "UI/Menus/BSMenuCanvas.h"
#include "UI/Menus/BSMenuTexts.h"

/** Maillage de triangles, une couleur sRGB par sommet. */
struct BESTSLAYER_API FBSPvpMesh
{
	TArray<FBSMenuPoint> Points;
	TArray<FBSMenuColor> Colors;
	TArray<uint32> Indices;
	bool IsEmpty() const { return Indices.Num() == 0; }
	void Reset() { Points.Reset(); Colors.Reset(); Indices.Reset(); }
};

/**
 * Surface de dessin. Les formes sont regroupées dans un seul maillage jusqu'au prochain texte ou à la prochaine image
 * (Flush) : quelques appels de dessin par image, pas un par trait.
 */
class BESTSLAYER_API IBSPvpCanvas
{
public:
	virtual ~IBSPvpCanvas() = default;

	static constexpr float Height = 1080.f;
	virtual float Width() const = 0;
	virtual float TextWidth(const FString& Text, EBSMenuFont Font, float Px) const = 0;

	/** Polygone simple (convexe ou non), une couleur ou une par sommet, bord fondu sur un pixel. */
	void Fill(const TArray<FBSMenuPoint>& Points, const FBSMenuColor& C);
	void Fill(const TArray<FBSMenuPoint>& Points, const TArray<FBSMenuColor>& Colors);
	/** Rectangle droit, bords nets. */
	void Rect(const FBSMenuRect& R, const FBSMenuColor& C) { RectV(R, C, C); }
	/** Dégradé de haut (A) en bas (B). */
	void RectV(const FBSMenuRect& R, const FBSMenuColor& A, const FBSMenuColor& B);
	/** Dégradé de gauche (A) à droite (B). */
	void RectH(const FBSMenuRect& R, const FBSMenuColor& A, const FBSMenuColor& B);
	void Line(const FBSMenuPoint& A, const FBSMenuPoint& B, float W, const FBSMenuColor& C) { LineTo(A, B, W, C, C); }
	/** Trait dont la couleur va de Ca à Cb. */
	void LineTo(const FBSMenuPoint& A, const FBSMenuPoint& B, float W, const FBSMenuColor& Ca, const FBSMenuColor& Cb);
	/** Ligne brisée à angles joints ; bClosed : contour fermé. */
	void Outline(const TArray<FBSMenuPoint>& Points, float W, const FBSMenuColor& C, bool bClosed = true);
	void Disc(const FBSMenuPoint& Center, float Radius, const FBSMenuColor& C);
	/** Halo : plein au centre, transparent à Radius. */
	void Halo(const FBSMenuPoint& Center, float Radius, const FBSMenuColor& C);
	void Arc(const FBSMenuPoint& Center, float Radius, float FromRad, float ToRad, float W, const FBSMenuColor& C);

	/**
	 * Ligne de texte avec ombre ; Top = haut de la ligne (comme `draw_string` posé à l'ascendante). AreaW > 0 : aligné
	 * dans cette largeur à partir de X.
	 */
	void Text(float X, float Top, const FString& Text, EBSMenuFont Font, float Px, const FBSMenuColor& C,
		EBSMenuAlign Align = EBSMenuAlign::Left, float AreaW = 0.f);
	/** Image d'assets/ui étirée dans R. */
	void Image(const FString& Path, const FBSMenuRect& R, float Alpha = 1.f) { ImageUv(Path, R, FBSMenuRect{0.f, 0.f, 1.f, 1.f}, Alpha); }
	/** Partie Uv (fractions) d'une image. */
	void ImageUv(const FString& Path, const FBSMenuRect& R, const FBSMenuRect& Uv, float Alpha = 1.f) { ImageTinted(Path, R, Uv, FBSMenuColor{1.f, 1.f, 1.f, Alpha}); }
	/** La même, multipliée par une couleur : un étendard teint, une plaque dans l'ombre. */
	void ImageTinted(const FString& Path, const FBSMenuRect& R, const FBSMenuRect& Uv, const FBSMenuColor& Tint);
	/** Image à neuf parts : marges fixes MarginX, MarginY (px) aux coins, milieu étiré. Source : taille SrcW × SrcH. */
	void NineSlice(const FString& Path, const FBSMenuRect& R, float MarginX, float MarginY, float SrcW, float SrcH, float Alpha = 1.f);

	/** Haut de ligne → ligne de base, en part de la taille (tables hhea des polices du jeu). */
	static float Ascent(EBSMenuFont Font) { return Font == EBSMenuFont::Title ? 0.924f : 1.024f; }

	/** Décalage vertical et opacité appliqués aux dessins suivants (entrées animées). */
	void SetLayer(float InAlpha, float InShiftY) { Alpha01 = InAlpha * Master * Dim; ShiftY = InShiftY; }
	/** Opacité d'un écran entier, par-dessus celle de ses couches ; vaut à partir du prochain SetLayer. */
	void SetMaster(float InMaster) { Master = InMaster; SetLayer(1.f, 0.f); }
	/** Opacité du HUD choisie par le joueur ; les menus ouverts et les questions la remettent à 1. */
	void SetDim(float InDim) { Dim = InDim; SetLayer(1.f, 0.f); }
	/** Espace ajouté entre les lettres des textes suivants, en px (titres gravés des menus) ; 0 : aucun. */
	void SetLetterGap(float Px) { LetterGap = Px; }
	/** Largeur dessinée, espace entre les lettres compris. */
	float DrawnWidth(const FString& Text, EBSMenuFont Font, float Px) const;
	/** Triangles déjà calculés (lame de vie, plaques), agrandis et posés en At, avec l'opacité et le décalage courants. */
	void Mesh(const FBSMenuMesh& M, const FBSMenuPlace& At, float MeshAlpha);
	/** Lueur autour d'un rectangle : pleine dedans, éteinte à Spread px. */
	void Glow(const FBSMenuRect& R, float Spread, const FBSMenuColor& C);
	/** Émet les formes en attente ; à appeler en fin de dessin. */
	void Flush();

	/** Dessins déjà prêts, sans décalage ni opacité (FBSPvpFitCanvas). */
	void PutMesh(const FBSPvpMesh& Mesh) { EmitMesh(Mesh); }
	void PutText(float X, float BaselineY, const FString& Text, EBSMenuFont Font, float Px, const FBSMenuColor& C, float Gap) { EmitText(X, BaselineY, Text, Font, Px, C, Gap); }
	void PutImage(const FString& Path, const FBSMenuRect& R, const FBSMenuRect& Uv, const FBSMenuColor& Tint) { EmitImage(Path, R, Uv, Tint); }
	/** Vrai : la lettre d'une touche dessinée garde sa taille quand les textes grandissent. */
	bool bExactText = false;

protected:
	virtual void EmitMesh(const FBSPvpMesh& Mesh) = 0;
	/** Texte aligné à gauche, ligne de base à BaselineY ; Gap : px entre deux lettres. */
	virtual void EmitText(float X, float BaselineY, const FString& Text, EBSMenuFont Font, float Px, const FBSMenuColor& C, float Gap) = 0;
	virtual void EmitImage(const FString& Path, const FBSMenuRect& R, const FBSMenuRect& Uv, const FBSMenuColor& Tint) = 0;
	/** Alignement demandé pour le texte en cours d'émission ; EmitText reçoit toujours son bord gauche. */
	EBSMenuAlign Aligned = EBSMenuAlign::Left;
	/** Vrai : cet alignement est voulu ; faux : un texte posé à la main, peut-être centré à l'œil. */
	bool bAnchored = false;

private:
	uint32 Vertex(float X, float Y, const FBSMenuColor& C);
	void Tri(uint32 A, uint32 B, uint32 C);
	void Quad(uint32 A, uint32 B, uint32 C, uint32 D);
	FBSPvpMesh Batch;
	float Alpha01 = 1.f;
	float Master = 1.f;
	float Dim = 1.f;
	float ShiftY = 0.f;
	float LetterGap = 0.f;
};

/**
 * Taille de texte réglable et plancher de lecture (FBSTextFit) pour les écrans du PvP, mis en page au pixel : on dessine
 * ici, puis Finish pose tout sur la vraie surface, chaque texte aussi grand que sa plaque et ses voisins le permettent.
 */
class BESTSLAYER_API FBSPvpFitCanvas final : public IBSPvpCanvas
{
public:
	explicit FBSPvpFitCanvas(IBSPvpCanvas& InInner) : Inner(InInner) {}
	virtual float Width() const override { return Inner.Width(); }
	virtual float TextWidth(const FString& Text, EBSMenuFont Font, float Px) const override { return Inner.TextWidth(Text, Font, Px); }
	void Finish();

protected:
	virtual void EmitMesh(const FBSPvpMesh& Mesh) override;
	virtual void EmitText(float X, float BaselineY, const FString& Text, EBSMenuFont Font, float Px, const FBSMenuColor& C, float Gap) override;
	virtual void EmitImage(const FString& Path, const FBSMenuRect& R, const FBSMenuRect& Uv, const FBSMenuColor& Tint) override;

private:
	struct FPart
	{
		/** 0 : maillage, 1 : texte, 2 : image. */
		int32 Kind = 0;
		FBSPvpMesh Mesh;
		/** Une plaque par forme du maillage, pour que les textes restent dedans. */
		TArray<FBSMenuRect> Plates;
		TArray<float> Solid;
		FString Text;
		FBSMenuTextStyle Style;
		FBSMenuRect R;
		FBSMenuRect Uv;
		bool bExact = false;
		bool bAnchored = false;
	};
	IBSPvpCanvas& Inner;
	TArray<FPart> Parts;
};

/** Textes à trous nommés de `fr.po` (« {send} ×{n} »). */
struct BESTSLAYER_API FBSPvpArg
{
	FString Key;
	FString Value;
};

namespace BSPvpText
{
	/** Nombre de lettres (texte UTF-8 au cloud, UTF-16 dans Unreal). */
	BESTSLAYER_API int32 Letters(const FString& Text);
	/** Sans le losange de tête de certains textes du jeu (« ◆ DÉSÉQUILIBRE »). */
	BESTSLAYER_API FString Bare(const FString& Text);
	/** Remplace chaque {clé} ; une clé inconnue reste telle quelle. */
	BESTSLAYER_API FString Fill(const FString& Template, const TArray<FBSPvpArg>& Args);
	/** Mots séparés par des espaces (espaces insécables gardées). */
	BESTSLAYER_API TArray<FString> Words(const FString& Text);
	/** Ce qui précède le premier « : » (tout le texte s'il n'y en a pas). */
	BESTSLAYER_API FString Head(const FString& Text);
}

/** Palette du HUD PvP (`hud.json > pvp_hud`). */
struct BESTSLAYER_API FBSPvpPalette
{
	FBSMenuColor Ink = FBSMenuColor::Hex(0xEDE6D6);
	FBSMenuColor Iron = FBSMenuColor::Hex(0x2B2723);
	FBSMenuColor IronLight = FBSMenuColor::Hex(0x7A7064);
	FBSMenuColor IronDark = FBSMenuColor::Hex(0x0B0A09);
	/** Rouge d'alerte : celui de la vie basse du HUD de combat (combat_hud_model.gd > HP_LOW_COLOR). */
	FBSMenuColor Alert = FBSMenuColor::Hex(0xE0331F);
};

/**
 * Trousse de dessin du PvP (portage de `pvp_forge_draw.gd`) : plaques à pans coupés, biseau des capacités, formes
 * d'équipe (écusson = allié, losange = adversaire, GDD D6), glyphes des envois et des affixes, cabochons de touche.
 */
namespace BSPvpDraw
{
	/** Couleur « #RRGGBB » ; Default si le texte n'en est pas une. */
	BESTSLAYER_API FBSMenuColor Hex(const FString& Text, const FBSMenuColor& Default);
	BESTSLAYER_API FBSMenuColor Mix(const FBSMenuColor& A, const FBSMenuColor& B, float T);

	/** Plaque sombre dégradée, filet d'encre discret ; Line : filet de couleur (choisi, possible). */
	BESTSLAYER_API void Plate(IBSPvpCanvas& C, const FBSMenuRect& R, float Cut, const FBSPvpPalette& Pal, float Alpha = 1.f, const FBSMenuColor* Line = nullptr);
	/** Biseau de fer des capacités ; rend le carré intérieur. */
	BESTSLAYER_API FBSMenuRect Bezel(IBSPvpCanvas& C, const FBSMenuRect& R, float Alpha = 1.f);
	/** Voile d'attente sur un carré : la part Ratio reste couverte, depuis midi. */
	BESTSLAYER_API void Sector(IBSPvpCanvas& C, const FBSMenuRect& R, float Ratio, const FBSMenuColor& Color);
	/** Forme d'équipe pleine, ou contour seul (héros à terre). */
	BESTSLAYER_API void TeamShape(IBSPvpCanvas& C, bool bAlly, const FBSMenuRect& R, const FBSMenuColor& Color, bool bHollow = false);
	/** Glyphe de fer : envois, « caltrop » (Rancune), « herse » / « herse_open », affixes, « lock ». Inconnu : un losange. */
	BESTSLAYER_API void Glyph(IBSPvpCanvas& C, const FString& Id, const FBSMenuRect& R, const FBSMenuColor& Color);
	/** Filet horizontal fondu aux deux bouts. */
	BESTSLAYER_API void Rule(IBSPvpCanvas& C, float CenterX, float Y, float Half, const FBSMenuColor& Color, float W = 1.f);
	/** Cabochon de touche ; Line : filet épais de cette couleur. Rend sa largeur. */
	/** Pictogrammes d'une étiquette du jeu : « CLIC D » → « Clic droit », « MOLETTE, 1 2 3 » → deux dessins, « C TENU » → « C » (bHeld). */
	/** Dessine avec le code des menus et du HUD solo sur la surface du PvP. */
	BESTSLAYER_API void OnMenus(IBSPvpCanvas& C, TFunctionRef<void(IBSMenuCanvas&)> Paint);
	BESTSLAYER_API TArray<FString> KeyNames(const FString& Label, bool& bHeld);
	/** Touche dessinée (BSKeyGlyph), dans la hauteur KeycapHeight ; Line : soulignée de cette couleur. Rend la largeur. */
	BESTSLAYER_API float Keycap(IBSPvpCanvas& C, float X, float Y, const FString& Label, float Px, const FBSPvpPalette& Pal, float Alpha = 1.f, const FBSMenuColor* Line = nullptr);
	BESTSLAYER_API float KeycapWidth(const IBSPvpCanvas& C, const FString& Label, float Px);
	inline float KeycapHeight(float Px) { return Px * 1.45f; }
	/** Lignes coupées au mot d'au plus Width px. */
	BESTSLAYER_API TArray<FString> Wrap(const IBSPvpCanvas& C, EBSMenuFont Font, const FString& Text, float Px, float Width);
	/** Texte coupé au mot, suivi de « … » s'il ne tient pas. */
	BESTSLAYER_API FString Fit(const IBSPvpCanvas& C, EBSMenuFont Font, const FString& Text, float Px, float Width);
	/** Une ligne, ou deux à la coupe la plus équilibrée. */
	BESTSLAYER_API TArray<FString> TwoLines(const IBSPvpCanvas& C, EBSMenuFont Font, const FString& Text, float Px, float Width);
}
