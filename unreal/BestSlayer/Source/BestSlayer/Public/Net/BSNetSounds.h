#pragma once

#include "CoreMinimal.h"
#include "Net/BSNetEvents.h"

/** Son du jeu entendu par toute l'équipe (portes, Faille, autel, mort d'un boss, alertes d'attaque), avec sa secousse. */
struct BESTSLAYER_API FBSNetSound
{
	/** Finale : coup qui vide la vague ; Who est l'emplacement de son auteur, la secousse se règle sur chaque poste. */
	enum : int32 { Event = 1, Placed = 2, Boss = 4, Finale = 8 };

	/** Nom d'un événement d'audio.json (Event) ou d'une réplique d'audio_cues.json : jamais un chemin. */
	FString Name;
	/** Boss qui parle, pour ses variantes ; vide sinon. */
	FString Who;
	int32 Flags = 0;
	/** Mètres, repère du protocole ; lu seulement s'il est placé. */
	FVector At = FVector::ZeroVector;
	/** Secousse de l'écran, 0 à 1. */
	float Shake = 0.f;

	/** Événement de partie « sound ». */
	FBSNetEvent ToEvent() const;
	static bool FromEvent(const FBSNetEvent& Sent, FBSNetSound& Out);
};

namespace BSNetSounds
{
	/**
	 * Alerte propre à une attaque de boss (coup de sifflet, harpon planté, jet verrouillé, voix d'Astrarique), que l'invité
	 * ne peut pas déduire de l'état du boss. Les sons qu'il joue déjà seul (préparation, impacts, mort) n'en sont pas.
	 */
	BESTSLAYER_API bool IsBossAlert(const FString& Name);
	/** Caractères d'un nom de son : minuscules, chiffres, point et soulignés, 1 à 64. */
	BESTSLAYER_API bool SafeName(const FString& Name, bool bMayBeEmpty);
}
