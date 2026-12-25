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
	/** Nom raccourci d'une brique étroite ; vide quand le nom entier y tient. */
	std::string Short;
	bool IsValid() const { return Index >= 0; }
	/** Identité gardée dans le profil. */
	std::string Id() const { return Kind + ":" + Target; }
};

/** Des braises de même raison, reçues par un même ouvrage. */
struct FBSHearthEmber
{
	/** Ouvrage qui la reçoit ; « bougie » : tout est rallumé, elle va aux bougies de la Couronne. */
	std::string Genre;
	/** chute, deja_chaud (même mort que la dernière fois), chemin (vagues tenues), victoire, boss ou record. */
	std::string Why;
	int32 Count = 1;
};

/** Ce qu'une partie a apporté au Foyer, pour l'écran de fin. */
struct FBSHearthReport
{
	bool bValid = false;
	/** « un Tireur » ; vide après une victoire. */
	std::string KillerName;
	/** « Ton bourreau » : nom français de la carte qu'il garde, et fois où il a gagné ; vide et 0 : la partie n'a rien changé. */
	std::string Stolen;
	int32 Beaten = 0;
	/** Aucune braise n'a pris : vagues à tenir la prochaine fois pour que celle-ci prenne ; 0 : au moins une a pris. */
	int32 WavesShort = 0;
	/** Graine déjà jouée : la partie a payé moitié moins. */
	bool bReplayed = false;
	/** Bougies allumées par cette partie ; bNight : la vingt-quatrième en fait partie, une nuit est passée. */
	int32 Candles = 0;
	bool bNight = false;
	std::vector<FBSHearthEmber> Embers;
	std::vector<FBSHearthPiece> Lit;
	/** Paliers payés mais gardés pour les parties suivantes : une partie en ouvre paliers_par_partie au plus. */
	int32 Waiting = 0;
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
	/** Braises posées sur le prochain palier, et son prix (0 : ouvrage terminé). Au prix ou plus : il s'ouvre à la prochaine partie. */
	int32 Have = 0;
	int32 Cost = 0;
	bool bStoked = false;
	/** Seules les victoires le chauffent : il ne s'attise pas. */
	bool bWinsOnly = false;
	std::vector<FBSHearthPiece> Pieces;
	/** Un par palier. */
	std::vector<bool> Owned;
};

/** Bougie de la Couronne : la partie qui l'a allumée. */
struct FBSHearthCandle
{
	std::string Hero;
	/** Nom de ce qui a tué (« un Tireur ») ; vide : partie gagnée. */
	std::string Killer;
	int32 Wave = 0;
};

/** Bougies de la Couronne : elles s'allument une fois tous les ouvrages terminés. */
struct FBSHearthCrown
{
	bool bOpen = false;
	std::vector<FBSHearthCandle> Lit;
	int32 Total = 0;
	int32 Have = 0;
	int32 Cost = 0;
	/** Couronnes entières déjà brûlées. */
	int32 Nights = 0;
};

/**
 * Le Foyer : la forge morte du hub se rallume avec ce qui met fin aux parties. Mourir d'un tir chauffe la Cible, d'une
 * explosion le Fourneau ; gagner, et gagner seulement, chauffe la Couronne. Deux fois la même mort de suite : l'ouvrage est
 * encore chaud, la braise va à celui que le joueur attise (à défaut, le plus près de rallumer quelque chose).
 *
 * Les braises suivent le chemin parcouru : chaque vague tenue compte, les dernières comptent double, la première ne compte pas ;
 * ce qui ne fait pas une braise entière reste pour la partie suivante. Continuer rapporte donc toujours plus que recommencer.
 * Un boss vaincu ou un record en ajoute. Une partie n'ouvre que quelques paliers ; le reste, déjà payé, attend la suivante. Tout est rallumé : les braises vont aux vingt-quatre bougies de la Couronne.
 *
 * Logique pure sur le bloc « foyer » du profil ; Cfg est Data/foyer.json. Cfg vide : rien ne se gagne, rien n'est verrouillé.
 * Aucune puissance : les paliers ouvrent des cartes, des mutateurs et des arènes, ou se voient et se lisent.
 */
namespace BSHearth
{
	BESTSLAYER_API bool IsOn(const FBSSaveValue& Cfg);
	/**
	 * Complète le bloc « foyer » du profil ; un profil qui a déjà joué garde tout ce qu'il avait (cartes, mutateurs et arènes
	 * d'avant). Tout titre ouvert au Foyer est aussi rangé avec les titres du joueur, même s'il s'y était perdu.
	 */
	BESTSLAYER_API void Settle(FBSSaveValue& Profile, const FBSSaveValue& Cfg);
	/**
	 * Compte une partie finie dans le profil. Run : result, wave, killer (type de l'ennemi), bosses
	 * (« a,b »), banc, seed, hero, essais (« carte:x,arene:y » : ce que le joueur vient d'essayer).
	 * killer « duel » : partie PvP, hors du Foyer.
	 */
	BESTSLAYER_API FBSHearthReport Apply(FBSSaveValue& Profile, const FBSSaveValue& Run, const FBSSaveValue& Cfg);

	/** Prix du palier à venir quand Paid paliers sont déjà payés dans cet ouvrage. */
	BESTSLAYER_API int32 Cost(const std::string& Genre, int32 Paid, const FBSSaveValue& Cfg);
	/** Chemin que valent Waves vagues terminées, et combien en demande une braise. */
	BESTSLAYER_API int32 Path(int32 Waves, const FBSSaveValue& Cfg);
	BESTSLAYER_API int32 PathPerEmber(const FBSSaveValue& Cfg);
	BESTSLAYER_API FBSHearthCrown Crown(const FBSSaveValue& Profile, const FBSSaveValue& Cfg);
	/** Genre chauffé par ce tueur ; un inconnu compte comme le décor. */
	BESTSLAYER_API std::string GenreOf(const std::string& Killer, const FBSSaveValue& Cfg);
	BESTSLAYER_API std::vector<FBSHearthWork> Works(const FBSSaveValue& Profile, const FBSSaveValue& Cfg);
	/** Paliers du Banc d'épreuve, du plus petit nombre de poinçons au plus grand ; Out : combien en demande chacun. */
	BESTSLAYER_API std::vector<FBSHearthPiece> BenchSteps(const FBSSaveValue& Cfg, std::vector<int32>& OutStamps);
	/** Poinçons comptés pour une victoire à cette vague : une partie courte en compte peu, quel que soit le nombre pris. */
	BESTSLAYER_API int32 BenchCount(int32 Taken, int32 Wave, const FBSSaveValue& Cfg);
	/** Cartes, mutateurs… de ce genre pas encore ouverts : à retirer des tirages. Vide si le Foyer est éteint. */
	BESTSLAYER_API std::vector<std::string> Locked(const std::string& Kind, const FBSSaveValue& Profile, const FBSSaveValue& Cfg);
	BESTSLAYER_API bool Owns(const std::string& Kind, const std::string& Target, const FBSSaveValue& Profile);
	/** Ouvert depuis peu et pas encore essayé (Run > essais) : l'écran le marque « Nouveau ». */
	BESTSLAYER_API bool IsNew(const std::string& Kind, const std::string& Target, const FBSSaveValue& Profile);
	/** Carte tendue par la Veilleuse, due à la première offre de la prochaine partie ; vide : aucune. */
	BESTSLAYER_API std::string Promised(const FBSSaveValue& Profile);
	/** La même, sur le fil : rang dans `secours` à partir de 1, 0 pour aucune. */
	BESTSLAYER_API int32 PromiseRank(const std::string& Target, const FBSSaveValue& Cfg);
	BESTSLAYER_API std::string PromiseAt(int32 Rank, const FBSSaveValue& Cfg);
	/** Le joueur a déjà gagné une partie : le Banc d'épreuve lui est ouvert. */
	BESTSLAYER_API bool HasWon(const FBSSaveValue& Profile);

	/** Attise un ouvrage ; genre inconnu, déjà attisé ou réservé aux victoires : les braises vont au plus proche. */
	BESTSLAYER_API void Stoke(FBSSaveValue& Profile, const std::string& Genre, const FBSSaveValue& Cfg);
	/** Porte (ou retire, si déjà portée) une lueur ou un voile possédé. */
	BESTSLAYER_API void Wear(FBSSaveValue& Profile, const std::string& Kind, const std::string& Target);
	/** Couleurs « #rrggbb » de la lueur portée, ou celle du voile porté ; vide : aucune. */
	BESTSLAYER_API std::vector<std::string> WornColors(const std::string& Kind, const FBSSaveValue& Profile, const FBSSaveValue& Cfg);

	/** Phrase de la Veilleuse depuis la dernière partie. */
	BESTSLAYER_API std::string Line(const FBSSaveValue& Profile, const FBSSaveValue& Cfg);
}
