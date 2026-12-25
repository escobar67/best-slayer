#pragma once

#include "CoreMinimal.h"
#include "UI/Menus/BSMenuCanvas.h"
#include "UI/Menus/BSMenuPage.h"

/** Couleurs des menus (ui_theme.gd, design/ux/style-interface.md). L'or est réservé aux récompenses. */
namespace BSMenuTint
{
	inline constexpr FBSMenuColor InkGround{0.031f, 0.036f, 0.046f, 1.f};
	inline constexpr FBSMenuColor Ink{0.929f, 0.902f, 0.839f, 1.f};
	inline constexpr FBSMenuColor Soft{0.776f, 0.757f, 0.706f, 1.f};
	inline constexpr FBSMenuColor Dim{0.682f, 0.659f, 0.608f, 1.f};
	/** Acier pâle : focus et choix retenu. */
	inline constexpr FBSMenuColor Steel{0.663f, 0.776f, 0.8f, 1.f};
	inline constexpr FBSMenuColor SteelLight{0.812f, 0.89f, 0.902f, 1.f};
	/** Cuivre : l'action principale de l'écran. */
	inline constexpr FBSMenuColor Copper{0.784f, 0.569f, 0.353f, 1.f};
	inline constexpr FBSMenuColor CopperDeep{0.42f, 0.27f, 0.145f, 1.f};
	inline constexpr FBSMenuColor Gold{0.788f, 0.643f, 0.361f, 1.f};
	inline constexpr FBSMenuColor GoldLight{0.98f, 0.871f, 0.588f, 1.f};
	inline constexpr FBSMenuColor Red{0.898f, 0.29f, 0.212f, 1.f};
}

/** Dessins partagés par tous les écrans de menu. */
namespace BSMenuDraw
{
	/** Styles de texte : titre (Cormorant), entrée, corps, étiquette (petites capitales espacées), nombre. */
	BESTSLAYER_API FBSMenuTextStyle Title(float Px, const FBSMenuColor& C = BSMenuTint::Ink);
	BESTSLAYER_API FBSMenuTextStyle Body(float Px = 20.f, const FBSMenuColor& C = BSMenuTint::Soft);
	BESTSLAYER_API FBSMenuTextStyle Label(float Px = 18.f, const FBSMenuColor& C = BSMenuTint::Dim);
	BESTSLAYER_API FBSMenuTextStyle Strong(float Px = 20.f, const FBSMenuColor& C = BSMenuTint::Ink);
	BESTSLAYER_API FBSMenuTextStyle Number(float Px, const FBSMenuColor& C = BSMenuTint::Ink);

	/** Verre sombre mat, filet fin, barre d'accent sur le bord gauche (Accent transparent : aucune). */
	BESTSLAYER_API void Panel(IBSMenuCanvas& C, const FBSMenuRect& R, const FBSMenuColor& Accent, float Alpha = 0.8f);
	/** Filet horizontal qui s'éteint vers la droite. */
	BESTSLAYER_API void Rule(IBSMenuCanvas& C, float X, float Y, float W, const FBSMenuColor& Tint);
	/** Titre de section : étiquette en capitales et filet. */
	BESTSLAYER_API void Section(IBSMenuCanvas& C, float X, float BaselineY, float W, const FString& Text);
	/** Jauge plate : fond, part, tranche claire au bout. */
	BESTSLAYER_API void Bar(IBSMenuCanvas& C, const FBSMenuRect& R, float Ratio, const FBSMenuColor& Fill);
	/** Une touche et son action, alignées à droite sur X ; renvoie le bord gauche. */
	BESTSLAYER_API float KeyHintRight(IBSMenuCanvas& C, float RightX, float BaselineY, const FString& Key, const FString& Action);
	/** Largeur d'une pastille de touche. */
	BESTSLAYER_API float KeyWidth(const IBSMenuCanvas& C, const FString& Key);
	BESTSLAYER_API void Key(IBSMenuCanvas& C, float X, float BaselineY, const FString& Name);
	/** Hauteur d'une touche dessinée au fil d'un texte ; suit la taille des textes choisie par le joueur. */
	BESTSLAYER_API float KeyHeight(const IBSMenuCanvas& C);
	/** Hauteur H, ou plus si la surface est réduite : la lettre d'une touche fait toujours 18 px à l'écran. */
	BESTSLAYER_API float KeyHeight(const IBSMenuCanvas& C, float H);
	/** Étiquette au bout d'une entrée de menu : une touche dessinée si c'en est une, sinon un mot encadré (« NOUVEAU »). */
	BESTSLAYER_API void Tag(IBSMenuCanvas& C, float X, float MidY, const FString& Text, const FBSMenuColor& Tint);
	/** Rangée de losanges de difficulté : Filled pleins sur Total. */
	BESTSLAYER_API void Pips(IBSMenuCanvas& C, float X, float BaselineY, int32 Filled, int32 Total, const FBSMenuColor& Tint);

	/** Dessine un élément selon sa nature (Custom : rien, l'écran s'en charge). */
	BESTSLAYER_API void Item(IBSMenuCanvas& C, const FBSMenuItem& Item, bool bFocused, float Time);
	/** Zone de réglage (curseur ou valeur) d'une ligne Option / Slider. */
	BESTSLAYER_API FBSMenuRect SliderTrack(const FBSMenuRect& Row);

	BESTSLAYER_API FBSMenuRect ConfirmBox(float Width);
	BESTSLAYER_API void ConfirmWindow(IBSMenuCanvas& C, const FBSMenuConfirm& Confirm, const FBSMenuTexts& Texts, const FBSMenuEnv& Env);

	/** Pierre de la forge (Data/forge/pierre.png), un morceau différent par Cut ; Shade : lumière reçue ; Fire : couleur de ses fissures, éteintes si transparente. */
	BESTSLAYER_API void Stone(IBSMenuCanvas& C, const FBSMenuRect& R, int32 Cut, const FBSMenuColor& Shade, const FBSMenuColor& Fire);
	/** Coup de poinçon : creux tant que l'épreuve n'est pas prise, métal frappé ensuite (Lit : 0 à 1). */
	BESTSLAYER_API void Punch(IBSMenuCanvas& C, const FBSMenuPoint& Center, float Size, float Lit);

	/** Étiquette « Nouveau » du Foyer : une braise et le mot, son bord droit à RightX. */
	BESTSLAYER_API void NewTag(IBSMenuCanvas& C, float RightX, float BaselineY);

	/** Entrée en scène : départ rapide, arrivée douce (1 − (1 − t)³). */
	BESTSLAYER_API float Ease(float T, float Start, float Duration);
}
