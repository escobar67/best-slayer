#pragma once

// Aides de dessin Slate communes au HUD de combat et à l'écran des cartes (moteur seulement).
// Tout est en pixels locaux du widget ; S = échelle 1080p × réglage joueur.

#include "CoreMinimal.h"
#include "Fonts/SlateFontInfo.h"
#include "Layout/Geometry.h"
#include "Rendering/DrawElements.h"
#include "UI/BSComfort.h"
#include "UI/BSHudModels.h"

namespace BSHudPaint
{
	/** Couleurs du HUD (ui_theme.gd, combat_hud_model.gd ; code couleur de l'art bible § 4). */
	namespace Palette
	{
		const FLinearColor Ink = FLinearColor(FColor(8, 12, 18));          // verre sombre des plaques
		const FLinearColor Ivory = FLinearColor(FColor(236, 230, 218));    // #ECE6DA, texte principal
		const FLinearColor TextDim = FLinearColor(FColor(141, 153, 166));  // #8D99A6
		const FLinearColor Steel = FLinearColor(FColor(158, 198, 206));    // accent froid désaturé
		const FLinearColor Copper = FLinearColor(FColor(200, 145, 90));    // titres, boss
		const FLinearColor Gold = FLinearColor(FColor(255, 201, 60));      // #FFC93C, récompenses seulement
		const FLinearColor HpHigh = FLinearColor(FColor(76, 184, 138));    // #4cb88a vert jade mat
		const FLinearColor HpMid = FLinearColor(FColor(232, 223, 198));    // #e8dfc6 ivoire chaud
		const FLinearColor HpLow = FLinearColor(FColor(224, 51, 31));      // #e0331f rouge « danger »
		/** Traînée de vie perdue du héros : gris chaud (hud.gd > DamageTrail), lisible à côté de la vie ivoire à mi-niveau. */
		const FLinearColor Trail = FLinearColor(FColor(143, 134, 118));    // Color(0.56, 0.525, 0.463)
		/** Barre du boss (hud.json > boss_bar). */
		const FLinearColor BossFill = FLinearColor(FColor(196, 32, 26));     // #C4201A
		const FLinearColor BossGuard = FLinearColor(FColor(164, 92, 255));   // #A45CFF, violet de la Faille
		const FLinearColor BossGuardVeil = FLinearColor(FColor(74, 44, 114)); // #4A2C72
		const FLinearColor BossFillTop = FLinearColor(FColor(255, 90, 60));  // #FF5A3C
		const FLinearColor BossTrail = FLinearColor(FColor(244, 230, 200));  // #F4E6C8
		const FLinearColor BossBack = FLinearColor(FColor(18, 12, 14));      // #120C0E
		const FLinearColor BossFrame = FLinearColor(FColor(185, 168, 138));  // #B9A88A
	}

	/** Rectangle plein. */
	void Box(FSlateWindowElementList& Out, int32 Layer, const FGeometry& Geo, const FVector2f& Pos, const FVector2f& Size, const FLinearColor& Color);
	/** Cadre de filets de Thickness px (dessiné à l'intérieur du rectangle). */
	void Frame(FSlateWindowElementList& Out, int32 Layer, const FGeometry& Geo, const FVector2f& Pos, const FVector2f& Size, float Thickness, const FLinearColor& Color);
	/** Arrêt d'un dégradé : position 0..1 et couleur. */
	struct FStop { float At; FLinearColor Color; };

	/** Dégradé : bAlongX = la couleur change de gauche à droite (sinon de haut en bas). Stops : (position 0..1, couleur). */
	void Gradient(FSlateWindowElementList& Out, int32 Layer, const FGeometry& Geo, const FVector2f& Pos, const FVector2f& Size,
		bool bAlongX, std::initializer_list<FStop> Stops);
	/** Filet horizontal qui s'efface aux deux bouts (séparateurs des titres et des bannières). */
	void FadedRule(FSlateWindowElementList& Out, int32 Layer, const FGeometry& Geo, const FVector2f& Center, float Width, float Thickness, const FLinearColor& Color);

	/** Lignes brisées (anticrénelées) : contours d'emblèmes, losanges. */
	void Lines(FSlateWindowElementList& Out, int32 Layer, const FGeometry& Geo, const TArray<FVector2f>& Points, float Thickness, const FLinearColor& Color);
	/** Losange centré sur Center, demi-diagonale R : contour (Thickness > 0) ou plein (Thickness ≤ 0). */
	void Diamond(FSlateWindowElementList& Out, int32 Layer, const FGeometry& Geo, const FVector2f& Center, float R, float Thickness, const FLinearColor& Color);
	/** Halo doux autour d'un rectangle : dégradé continu (maillage) qui s'éteint sur Spread px, coins compris. */
	void Glow(FSlateWindowElementList& Out, int32 Layer, const FGeometry& Geo, const FVector2f& Pos, const FVector2f& Size, float Spread, const FLinearColor& Color);

	/** Maillage de triangles à couleurs par sommet (MakeCustomVerts sur le blanc de Slate) : dégradés, halos, polygones. */
	void Mesh(FSlateWindowElementList& Out, int32 Layer, const FGeometry& Geo, const TArray<FVector2f>& Points,
		const TArray<FLinearColor>& Colors, const TArray<uint32>& Indices);
	/** Polygone convexe plein (éventail), une couleur par sommet. */
	void ConvexFill(FSlateWindowElementList& Out, int32 Layer, const FGeometry& Geo, const TArray<FVector2f>& Points,
		const TArray<FLinearColor>& Colors);
	/** Polygone convexe coupé entre deux verticales x = MinX et x = MaxX (Sutherland-Hodgman). */
	TArray<FVector2f> ClipX(const TArray<FVector2f>& Poly, float MinX, float MaxX);
	/** Forme de la barre de boss (hud_boss_bar.gd > _shape) : bande à pointes, Inset px vers l'intérieur. */
	TArray<FVector2f> BossShape(float X0, float Y0, float W, float H, float Inset);

	/**
	 * Garde d'un boss « fermé » par-dessus sa barre (hud_boss_bar.gd > _draw_guard_hatch, _draw_guard_label) : vie voilée
	 * de violet et hachurée, cadre violet, puis éclat à l'ouverture. deux couches.
	 */
	void BossGuard(FSlateWindowElementList& Out, int32 Layer, const FGeometry& Geo, float X0, float Y0, float W, float H, float Inset,
		float S, const FBSBossBarModel& Bar, float HatchPx, float Alpha);
	/** Texte de la garde dans une pastille sombre au milieu de la barre ; à poser après les marques de phase (deux couches). */
	void BossGuardLabel(FSlateWindowElementList& Out, int32 Layer, const FGeometry& Geo, float X0, float Y0, float W, float H,
		float S, const FBSBossBarModel& Bar, const FSlateFontInfo& Font, float Alpha);

	/** Taille d'un texte dans une police. */
	FVector2f Measure(const FText& Text, const FSlateFontInfo& Font);
	/** Texte posé à Pos (coin haut gauche), avec une ombre portée douce pour rester lisible sur le décor clair. */
	void Text(FSlateWindowElementList& Out, int32 Layer, const FGeometry& Geo, const FVector2f& Pos, const FText& Text,
		const FSlateFontInfo& Font, const FLinearColor& Color, float ShadowPx = 2.f);
	/** Texte centré horizontalement sur CenterX. Renvoie sa taille. */
	FVector2f TextCentered(FSlateWindowElementList& Out, int32 Layer, const FGeometry& Geo, float CenterX, float Top, const FText& Text,
		const FSlateFontInfo& Font, const FLinearColor& Color, float ShadowPx = 2.f);
	/** Texte centré sur CenterX, grossi de Scale autour de son centre par une transformation de rendu (police fixe : pas
	 *  de nouvelle taille de glyphes à chaque image pendant une animation). */
	void TextCenteredScaled(FSlateWindowElementList& Out, int32 Layer, const FGeometry& Geo, float CenterX, float Top, const FText& Text,
		const FSlateFontInfo& Font, const FLinearColor& Color, float Scale, float ShadowPx = 2.f);
	/** Coupe un texte en lignes de largeur max Width (aux espaces). */
	TArray<FString> WrapLines(const FString& Text, const FSlateFontInfo& Font, float Width);
	/** Hauteur d'une ligne de texte pour un interligne donné. */
	inline float LineHeight(const FSlateFontInfo& Font, float LineGap) { return Font.Size / 0.75f * LineGap; }
	/** Texte coupé en lignes de largeur max Width, centrées ; renvoie la hauteur utilisée. */
	float WrappedCentered(FSlateWindowElementList& Out, int32 Layer, const FGeometry& Geo, float CenterX, float Top, float Width,
		const FString& Text, const FSlateFontInfo& Font, const FLinearColor& Color, float LineGap = 1.25f, int32 MaxLines = 6);

	/** Police d'un fichier .ttf de `unreal/BestSlayer/Fonts/` (celles du jeu, graisses figées), ou celle du moteur s'il manque. */
	FSlateFontInfo GameFont(const TCHAR* File, float SizePx, FName EngineFallback = TEXT("Regular"));
	/** Même police à une autre taille (FSlateFontInfo compte en points : 1 px de la base 1080p = 0,75 pt). */
	FSlateFontInfo Sized(const FSlateFontInfo& Font, float SizePx);
	/** Jamais sous le plancher de lisibilité (20 px à 1080p), même avec un HUD réduit ; sans la taille de texte du joueur, pour ce
	 *  qui s'agrandit déjà en bloc. Base1080 = échelle de l'écran seule, sans le réglage du joueur. */
	inline FSlateFontInfo ReadableFixed(const FSlateFontInfo& Font, float SizePx, float Scale, float Base1080)
	{
		return Sized(Font, FMath::Max(SizePx * Scale, BSComfort::FloorPx * Base1080));
	}
	/** Texte courant : la même, avec la taille de texte choisie par le joueur (100 à 150 %). */
	inline FSlateFontInfo Readable(const FSlateFontInfo& Font, float SizePx, float Scale, float Base1080)
	{
		return ReadableFixed(Font, BSComfort::Grown(SizePx), Scale, Base1080);
	}
	/** Hauteur d'une ligne fixée à Px pour la taille normale, à la taille de texte du joueur. */
	inline float Row(float Px) { return Px * BSComfort::Get().TextScale; }

	/** Pictogramme d'une touche, calé à gauche sur X et centré sur MidY (pixels du widget) ; H : hauteur. Rend sa largeur. */
	float KeyWidth(FSlateWindowElementList& Out, const FGeometry& Geo, const FString& Name, float H);
	int32 Key(FSlateWindowElementList& Out, int32 Layer, const FGeometry& Geo, float X, float MidY, const FString& Name, float H, float Alpha);

	/** Une touche et ce qu'elle fait, centrées sur Cx : l'invite d'interaction. Un seul dessin, chez l'hôte et chez l'invité. */
	int32 Prompt(FSlateWindowElementList& Out, int32 Layer, const FGeometry& Geo, float Cx, float Y, const FString& KeyName, const FString& Words,
		const FSlateFontInfo& Font, float S, float Alpha);
	/** Plusieurs touches et leurs mots sur une ligne centrée. */
	struct FKeyWord { FString KeyName; FString Words; };
	int32 KeyLine(FSlateWindowElementList& Out, int32 Layer, const FGeometry& Geo, float Cx, float Y, const TArray<FKeyWord>& Row,
		const FSlateFontInfo& Font, float S, float Alpha);

	/** Échelle de la base 1080p pour un widget de cette taille. */
	inline float Scale1080(const FGeometry& Geo) { return FMath::Max(Geo.GetLocalSize().Y / 1080.f, 0.25f); }
	inline FLinearColor WithAlpha(FLinearColor C, float A) { C.A *= A; return C; }
	/** Couleur de danger adaptée au mode daltonien (comparaison en sRGB, comme danger_palette.gd) ; alpha conservé. */
	FLinearColor AdaptDanger(const FLinearColor& C, const FBSDangerPalette& Danger, EBSColorblindMode Mode);
}
