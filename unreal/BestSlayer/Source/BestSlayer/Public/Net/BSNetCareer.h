#pragma once

#include "CoreMinimal.h"
#include "Core/BSProfileStore.h"
#include "Net/BSNetMessages.h"

/**
 * Partie en ligne d'un joueur, hôte ou invité, dans son profil : ouverte au départ, notée à chaque vague (jeu coupé : les gains de la
 * dernière vague restent), comptée une seule fois à la fin. Mesures données par l'hôte, bornées par le profil. Sans moteur.
 */
class BESTSLAYER_API FBSNetCareer
{
public:
	/** Mesures de l'hôte, dans la forme lue par la maîtrise. */
	static FBSSaveValue RunOf(const FBSNetRun& Run, const FString& HeroId);

	/** Partie PvP : hors du Foyer, elle ne donne aucune braise. */
	static constexpr int32 DuelMark = 255;
	/** Numéro du premier boss dans la liste des ennemis envoyés sur le réseau. */
	static constexpr int32 FirstBoss = 11;
	/** Numéro d'un ennemi ou d'un boss (0 : décor ou inconnu), et l'inverse. */
	static int32 CodeOf(const FString& Foe);
	static std::string NameOf(int32 Code);
	/** Boss vaincus, un bit chacun. */
	static int32 MaskOf(const TArray<FString>& BossIds);

	/** Départ, ou retour après un redémarrage : la partie notée sous ce nom reprend. Sans effet si elle est déjà ouverte. */
	void Begin(FBSProfileStore& Store, const FString& RunId, const FString& HeroId);
	/** État reçu de l'hôte : noté sur le disque quand la vague ou le nombre de boss vaincus change. */
	void Note(FBSProfileStore& Store, const FBSNetRun& Run);
	/** Fin : vrai si la partie vient d'être comptée ; son bilan est alors dans Store.GetLastReport(). */
	bool Finish(FBSProfileStore& Store, EBSMatchResult Result, const FBSNetRun& Run);
	bool IsOpen() const { return bOpen; }

private:
	FString Id;
	FString Hero;
	bool bOpen = false;
	int32 NotedWave = -1;
	int32 NotedBosses = -1;
};
