#pragma once

#include "CoreMinimal.h"
#include "Net/BSNetEvents.h"
#include "PvP/BSPvpMatch.h"

/** Le Débordement sur le réseau : l'état de la partie (FBSPvpMirrorState) et ses évènements, de l'hôte vers les invités. */
namespace BSNetPvpMirror
{
	constexpr int32 Version = 3;
	constexpr int32 BytesMax = 1024;
	constexpr int32 MenuMax = 16;
	constexpr int32 GiftsMax = 16;
	constexpr int32 CursesMax = 8;

	BESTSLAYER_API TArray<uint8> Encode(const FBSPvpMirrorState& State);
	/** Faux si un octet manque, dépasse ou sort des bornes ; Out n'est alors pas touché. */
	BESTSLAYER_API bool Decode(const TArray<uint8>& Bytes, FBSPvpMirrorState& Out);
	/** Mêmes octets sans l'horloge : égaux, il n'y a rien à renvoyer. */
	BESTSLAYER_API TArray<uint8> KeyOf(const FBSPvpMirrorState& State);

	/** Évènement raconté (FBSPvpMatch::IsTold), en évènement du réseau. */
	BESTSLAYER_API FBSNetEvent Fact(const FBSPvpEvent& Event);
	BESTSLAYER_API bool ReadFact(const FBSNetEvent& Event, FBSPvpEvent& Out);
	/** Objet déjà pris, ou état encore porté : une image du monde le redit à un joueur qui revient (ABSPvpDirector::RecallItems). */
	BESTSLAYER_API bool IsRecall(const FBSPvpEvent& Event);
}
