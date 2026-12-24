#pragma once

#include "CoreMinimal.h"
#include "Core/BSSaveJson.h"

/** Palier d'un ouvrage du Foyer : une chose qui s'ouvre ou se rallume. */
struct FBSHearthPiece
{
	/** Genre de l'ouvrage (« lame »…) ; vide pour un palier du Banc d'épreuve. */
	std::string Genre;
	/** Rang dans l'ouvrage, de 0. */
	int32 Index = -1;
	/** carte, mutateur, arene, lueur, voile, titre ou page. */
	std::string Kind;
	std::string Target;
	std::string Name;
	bool IsValid() const { return Index >= 0; }
	/** Identité gardée dans le profil. */
	std::string Id() const { return Kind + ":" + Target; }
};

/** Une braise gagnée et sa raison. */
struct FBSHearthEmber
{
	/** Ouvrage qui la reçoit. */
	std::string Genre;
	/** chute, deja_chaud (même mort que la dernière fois), victoire, boss ou record. */
	std::string Why;
};

/** Ce qu'une partie a apporté au Foyer, pour l'écran de fin. */
struct FBSHearthReport
{
	bool bValid = false;
	/** « un Tireur » ; vide après une victoire. */
	std::string KillerName;
	/** Troisième chute de suite à la première vague, ou plus : aucune braise (« max_expediees »). */
	bool bRushed = false;
	std::vector<FBSHearthEmber> Embers;
	std::vector<FBSHearthPiece> Lit;
	/** Palier le plus proche : celui auquel il manque le moins de braises. */
	FBSHearthPiece Next;
	int32 NextHave = 0;
	int32 NextCost = 0;
};

/** Un ouvrage tel que l'écran le montre. */
struct FBSHearthWork
{
	std::string Genre;
	/** Nom du genre (« Lame ») et de l'ouvrage (« Le Râtelier »). */
	std::string Label;
	std::string Name;
	std::string Color;
	std::string How;
	int32 Lit = 0;
	int32 Total = 0;
	/** Braises posées sur le prochain palier, et son prix (0 : ouvrage terminé). */
	int32 Have = 0;
	int32 Cost = 0;
	bool bStoked = false;
	std::vector<FBSHearthPiece> Pieces;
	/** Un par palier. */
	std::vector<bool> Owned;
};

/**
 * Le Foyer : la forge morte du hub se rallume avec ce qui met fin aux parties. Mourir d'un tir chauffe la Cible, d'une
 * explosion le Fourneau ; gagner chauffe la Couronne. Deux fois la même mort de suite : l'ouvrage est encore chaud, la braise
 * va à celui que le joueur attise. Un boss vaincu ou un record ajoute une braise à l'ouvrage attisé.
 *
 * Logique pure sur le bloc « foyer » du profil ; Cfg est Data/foyer.json. Cfg vide : rien ne se gagne, rien n'est verrouillé.
 * Aucune puissance : les paliers ouvrent des cartes, des mutateurs et des arènes, ou se voient et se lisent.
 */
namespace BSHearth
{
	BESTSLAYER_API bool IsOn(const FBSSaveValue& Cfg);
	/** Bloc du profil complété ; un profil qui a déjà joué garde tout ce qu'il avait (cartes, mutateurs et arènes d'avant). */
	BESTSLAYER_API FBSSaveValue Block(const FBSSaveValue& Profile, const FBSSaveValue& Cfg);
	/**
	 * Compte une partie finie dans le profil. Run : result, wave, killer (type de l'ennemi), bosses (« a,b »), banc.
	 * killer « duel » : partie PvP, hors du Foyer.
	 */
	BESTSLAYER_API FBSHearthReport Apply(FBSSaveValue& Profile, const FBSSaveValue& Run, const FBSSaveValue& Cfg);

	/** Prix du palier à venir quand Paid paliers sont déjà payés dans l'ouvrage. */
	BESTSLAYER_API int32 Cost(int32 Paid, const FBSSaveValue& Cfg);
	/** Genre chauffé par ce tueur ; un inconnu compte comme le décor. */
	BESTSLAYER_API std::string GenreOf(const std::string& Killer, const FBSSaveValue& Cfg);
	BESTSLAYER_API std::vector<FBSHearthWork> Works(const FBSSaveValue& Profile, const FBSSaveValue& Cfg);
	/** Paliers du Banc d'épreuve, du plus petit nombre de poinçons au plus grand ; Out : combien en demande chacun. */
	BESTSLAYER_API std::vector<FBSHearthPiece> BenchSteps(const FBSSaveValue& Cfg, std::vector<int32>& OutStamps);
	/** Cartes, mutateurs… de ce genre pas encore ouverts : à retirer des tirages. Vide si le Foyer est éteint. */
	BESTSLAYER_API std::vector<std::string> Locked(const std::string& Kind, const FBSSaveValue& Profile, const FBSSaveValue& Cfg);
	BESTSLAYER_API bool Owns(const std::string& Kind, const std::string& Target, const FBSSaveValue& Profile);
	/** Le joueur a déjà gagné une partie : le Banc d'épreuve lui est ouvert. */
	BESTSLAYER_API bool HasWon(const FBSSaveValue& Profile);

	/** Attise un ouvrage ; genre inconnu ou déjà attisé : revient à « le plus froid ». */
	BESTSLAYER_API void Stoke(FBSSaveValue& Profile, const std::string& Genre, const FBSSaveValue& Cfg);
	/** Porte (ou retire, si déjà portée) une lueur ou un voile possédé. */
	BESTSLAYER_API void Wear(FBSSaveValue& Profile, const std::string& Kind, const std::string& Target);
	/** Couleurs « #rrggbb » de la lueur portée, ou celle du voile porté ; vide : aucune. */
	BESTSLAYER_API std::vector<std::string> WornColors(const std::string& Kind, const FBSSaveValue& Profile, const FBSSaveValue& Cfg);

	/** Phrase de la Veilleuse depuis la dernière partie. */
	BESTSLAYER_API std::string Line(const FBSSaveValue& Profile, const FBSSaveValue& Cfg);
}
