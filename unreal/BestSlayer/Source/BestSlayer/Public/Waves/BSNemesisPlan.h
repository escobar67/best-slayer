#pragma once

#include "CoreMinimal.h"

/** Où en est le bourreau dans la partie en cours. */
enum class EBSNemesisStage : uint8
{
	/** Personne n'attend le joueur. */
	None,
	/** Il viendra à la première vague ordinaire à partir de Wave. */
	Waiting,
	/** Il est sorti : il ne sortira plus de la partie, même s'il est parti sans se battre. */
	Out,
	/** Tué, carte rendue. */
	Avenged
};

/** « Ton bourreau » dans une partie : ton dernier tueur, avec une de tes cartes (BSNemesis lit et écrit sa place au profil). */
struct BESTSLAYER_API FBSNemesisPlan
{
	EBSNemesisStage Stage = EBSNemesisStage::None;
	/** Type de l'ennemi (« tireur »). */
	FString TypeId;
	/** Première vague où il peut venir. */
	int32 Wave = 0;
	/** Fois où il a tué le joueur : affiché, ne le renforce jamais. */
	int32 Times = 0;
	FString Card;
	/** Nom de la carte, en français (BSLangue::Tr au dessin). */
	FString CardName;
	/** Rareté minimale de l'offre rendue : celle de la carte. */
	FString Rarity;
	/** Partie hors du compte (graine saisie) : y mourir ne change pas la place gardée au profil. */
	bool bOffBook = false;

	bool IsWaiting() const { return Stage == EBSNemesisStage::Waiting && !TypeId.IsEmpty(); }
};
