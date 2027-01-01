#pragma once

// Repères des lieux à rejoindre (autel, marchand, Faille) : même dessin en solo, chez l'hôte et chez l'invité.

#include "BSHudPaint.h"
#include "Match/BSMatchDirector.h"

class APlayerController;

namespace BSHudGuides
{
	/** Ce que le HUD qui dessine impose : polices, taille, animation. */
	struct FStyle
	{
		FSlateFontInfo Title;
		FSlateFontInfo Body;
		FSlateFontInfo Number;
		/** Échelle 1080p seule, et celle du HUD choisie par le joueur. */
		float BasePx = 1.f;
		float S = 1.f;
		float Alpha = 1.f;
		float Clock = 0.f;
		bool bReduceMotion = false;
		/** Zone des objets ramassés, évitée par les repères de porte (pixels de l'écran) ; nulle : aucune. */
		FVector2D FeedMin = FVector2D(0.0, 0.0);
		FVector2D FeedMax = FVector2D(0.0, 0.0);
		/** 0 à 1 : part du chemin faite pour les éviter, animée pour que le repère glisse. */
		float FeedK = 1.f;
		/** Plaques d'annonce déjà à l'écran (pixels, X/Y puis largeur/hauteur) : le nom d'un lieu s'efface dessous. */
		TArray<FVector4f> Shut;
	};

	/** Direction au bord de l'image d'un point du monde (nulle s'il est visible), et sa place dans l'image (0 à 1). Faux s'il est visible. */
	bool AimAt(const APlayerController* PC, const FVector& World, float Aspect, float Safe, FVector2D& OutWay, FVector2f* OutSpot = nullptr);
	/** Directions des lieux fléchés au bord par la dernière image de ce joueur : les repères d'alliés s'en écartent. */
	TArray<FVector2D> EdgeWays(const APlayerController* PC);
	/** Pointes de danger de cette image (px), à redire à chaque dessin : le nom d'un allié à terre ne les couvre pas. */
	void NoteThreats(const APlayerController* PC, const TArray<FVector2D>& Spots);
	TArray<FVector2D> ThreatSpots(const APlayerController* PC);
	/** Flèche, distance et nom de chaque lieu. Renvoie le calque suivant. */
	int32 Paint(const FGeometry& Geo, FSlateWindowElementList& Out, int32 Layer, const APlayerController* PC, const TArray<FBSMatchGuide>& Guides, const FStyle& Look);
	/** Sous le K.O. : qui, et comment le battre, sur la largeur du bandeau, deux lignes au besoin. Rien si Line est vide. */
	void PaintLesson(const FGeometry& Geo, FSlateWindowElementList& Out, int32 Layer, float Top, const FString& Line, const FStyle& Look);
	/** Sous « Vague suivante » : les nouveaux de la vague (FBSWaveFlow::GetNewcomers) ; renvoie la hauteur prise. */
	float PaintComing(const FGeometry& Geo, FSlateWindowElementList& Out, int32 Layer, float Top, const FString& NewIds, float Alpha, const FStyle& Look);
	/** Événement et temps restant, sous la ligne de vague ; bUrgent : les dernières secondes, en blanc qui bat. Renvoie la hauteur prise. */
	float PaintEvent(const FGeometry& Geo, FSlateWindowElementList& Out, int32 Layer, float Top, const FString& Line, bool bUrgent, const FStyle& Look);
	/** Voile d'encre du haut de l'écran : vague, horloge et série se lisent devant un ciel clair ou une verrière. */
	void PaintTopShade(const FGeometry& Geo, FSlateWindowElementList& Out, int32 Layer, float S, float Alpha);
	/** Série : compte, temps qui reste pour la prolonger (Left, 0 à 1) et bonus de dégâts, en haut à droite. */
	void PaintStreak(const FGeometry& Geo, FSlateWindowElementList& Out, int32 Layer, int32 Streak, float Left, const FStyle& Look);
}
