#pragma once

#include "CoreMinimal.h"
#include "Net/BSNetHostSession.h"
#include "Net/BSNetLan.h"
#include "Net/BSNetMessages.h"
#include "Net/BSNetUpnp.h"
#include "UI/Menus/BSMenuOnline.h"

/** Ce que la session sait, au moment de remplir l'écran « Coop en ligne ». */
struct FBSNetMenuFacts
{
	EBSNetState State = EBSNetState::Offline;
	bool bHost = false;
	int32 MySlot = 0;
	/** Nul hors ligne. */
	const FBSNetLobby* Lobby = nullptr;
	/** Listes jouables en ligne ; nul si les données manquent. */
	const FBSNetCatalog* Catalog = nullptr;
	/** Hôte : adresses à donner, port compris s'il n'est pas celui par défaut. */
	TArray<FString> Addresses;
	/** Codes de ces adresses, au même rang ; vide : pas de code. */
	TArray<FString> Codes;
	/** Hors ligne : salons du réseau local, et recherche en marche. */
	TArray<FBSNetLanFound> Found;
	bool bSearching = false;
	/** Hors ligne : place encore gardée après une coupure (s), et l'hôte à rappeler. */
	int32 ResumeS = 0;
	FString ResumeAddress;
	EBSNetNat Nat = EBSNetNat::None;
	/** 0 : inconnu. */
	double PingMs = 0.0;
	/** Invité : adresse visée, ou la dernière. */
	FString Address;
	/** Nom choisi sur ce poste ; vide : « J2 ». */
	FString Name;
	FBSMenuOnlineNotice Notice;
};

/** Pont SANS moteur entre la session et l'écran du salon (FBSMenuOnlineView). */
namespace BSNetMenuView
{
	/** Pas de la latence montrée : l'écran ne se refait pas pour une milliseconde. */
	constexpr double PingStepMs = 5.0;

	BESTSLAYER_API FBSMenuOnlineView Build(const FBSNetMenuFacts& Facts);
	/** Rien à redessiner. */
	BESTSLAYER_API bool Same(const FBSMenuOnlineView& A, const FBSMenuOnlineView& B);
	/** « net.refuse.full » → « refuse.full », la forme qu'attend l'écran. */
	BESTSLAYER_API FString NoticeKey(const FString& TextKey);
	BESTSLAYER_API EBSMenuOnlineReach ReachOf(const FString& Address);
}
