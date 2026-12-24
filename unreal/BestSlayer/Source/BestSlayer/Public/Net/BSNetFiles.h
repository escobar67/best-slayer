#pragma once

#include "CoreMinimal.h"
#include "Net/BSNetConfig.h"
#include "Net/BSNetHandshake.h"
#include "Net/BSNetMessages.h"
#include "Net/BSNetSlots.h"

/** Fichiers du réseau : réglages, listes connues, identité du jeu et billet de retour. */
namespace BSNetFiles
{
	/** Version de génération de l'arène (`arena_layout.gd > GEN_VERSION`). À changer avec toute règle qui déplace un mur. */
	inline constexpr int32 ArenaGenVersion = 1;

	/** Lit net.json et les listes connues ; faux et des erreurs nommées si une valeur manque. */
	BESTSLAYER_API bool Load(FBSNetConfig& OutConfig, FBSNetCatalog& OutCatalog, TArray<FString>& OutErrors);
	/**
	 * Identité de ce jeu : version et empreinte de tous les JSON du manifeste (fins de ligne ramenées à LF, pour que
	 * Windows et Linux tombent d'accord), version de l'arène et du projet.
	 */
	BESTSLAYER_API bool LoadBuild(FBSNetBuild& Out, TArray<FString>& OutErrors);

	/** Billet de retour d'un jeu relancé, dans Saved/ : il porte un secret, il n'est jamais écrit au journal. */
	BESTSLAYER_API bool ReadTicket(FBSNetTicket& Out);
	/** Écrit le billet d'un bloc (fichier voisin puis renommage) ; nul : l'efface. */
	BESTSLAYER_API void WriteTicket(const FBSNetTicket* Ticket);

	/** Nom choisi par le joueur, gardé d'un lancement à l'autre ; vide s'il n'en a pas. */
	BESTSLAYER_API FString ReadName();
	BESTSLAYER_API void WriteName(const FString& Name);
}
