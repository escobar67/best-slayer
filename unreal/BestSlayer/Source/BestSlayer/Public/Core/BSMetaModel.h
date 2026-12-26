#pragma once

#include "CoreMinimal.h"
#include "Core/BSHearth.h"
#include "Core/BSSaveJson.h"

/** Fin d'une partie. */
enum class EBSMatchResult : uint8 { Won, Lost, Abandoned };

/** Objectif de maîtrise atteint. */
struct FBSMetaObjective
{
	std::string Id;
	std::string Label;
	int32 Pm = 0;
};

/** Héros ou titre débloqué. */
struct FBSMetaUnlock
{
	std::string Id;
	/** « hero » ou « title ». */
	std::string Kind;
	std::string Name;
};

/** Avancement vers le rang suivant ; Ratio vaut 1 au rang maximal. */
struct FBSRankProgress
{
	int32 Rank = 0;
	int32 Floor = 0;
	int32 Next = 0;
	double Ratio = 0.0;
};

/** Points de maîtrise d'une partie. */
struct FBSMatchPm
{
	int32 Raw = 0;
	int32 Gained = 0;
	bool bCapped = false;
	int32 VictoryBonus = 0;
};

/** Meilleur temps de la longueur jouée (partie complète ou courte), une fois la partie comptée. */
struct FBSRunRecord
{
	bool bShort = false;
	/** Cette victoire vient de le poser. */
	bool bNew = false;
	/** Secondes ; 0 : aucune victoire de cette longueur. */
	double Time = 0.0;
	double Pace = 1.0;
};

/** Bilan de maîtrise d'une partie, pour l'écran de fin. bValid faux : aucune partie enregistrée. */
struct FBSMetaReport
{
	bool bValid = false;
	FBSMatchPm Pm;
	int32 PmTotal = 0;
	int32 RankBefore = 0;
	int32 RankAfter = 0;
	FBSRankProgress Progress;
	std::vector<FBSMetaObjective> Accomplished;
	std::vector<FBSMetaUnlock> Unlocked;
	/** Objectifs actifs après la partie. */
	std::vector<std::string> Active;
	/** Braises et paliers du Foyer (bValid faux : Foyer éteint, abandon ou PvP). */
	FBSHearthReport Hearth;
	FBSRunRecord Record;
};

/** Objectifs actifs, accomplis, et place dans la liste. */
struct FBSMetaRotation
{
	std::vector<std::string> Active;
	std::vector<std::string> Completed;
	int32 Cursor = 0;
};

/**
 * Maîtrise du joueur (meta_model.gd, GDD Méta-progression) : points, rang, objectifs tournants, déblocages. Aucune
 * puissance. Logique pure : Cfg est meta.json, Profile le profil, aucun fichier lu ni écrit.
 */
namespace BSMetaModel
{
	/** « won », « lost » ou « abandoned ». */
	BESTSLAYER_API std::string ResultId(EBSMatchResult Result);

	/** F1 : min(pm_max, objectifs + bonus de victoire) ; un abandon ne rapporte rien. */
	BESTSLAYER_API FBSMatchPm MatchPm(const std::string& Result, int32 ObjectivesPm, const FBSSaveValue& Cfg);
	/** F2 : points cumulés pour atteindre Rank, base × rang^exposant arrondi. */
	BESTSLAYER_API int32 RankThreshold(int32 Rank, const FBSSaveValue& Cfg);
	BESTSLAYER_API int32 RankFor(int32 PmTotal, const FBSSaveValue& Cfg);
	BESTSLAYER_API FBSRankProgress RankProgress(int32 PmTotal, const FBSSaveValue& Cfg);

	/** Mesure d'une partie ; faux si elle n'existe pas (l'objectif échoue). */
	BESTSLAYER_API bool MetricValue(const FBSSaveValue& Run, const std::string& Metric, double& Out);
	BESTSLAYER_API bool ConditionMet(const FBSSaveValue& Condition, const FBSSaveValue& Run);

	BESTSLAYER_API int32 StartCursor(const std::string& ProfileId, const FBSSaveValue& Cfg);
	/** Complète les objectifs actifs en parcourant la liste ; recommence un cycle quand tout est accompli. */
	BESTSLAYER_API FBSMetaRotation Refill(const FBSMetaRotation& In, const FBSSaveValue& Cfg);

	/** Bloc « meta » d'un profil neuf, puis celui d'un profil, complété des champs qui manquent. */
	BESTSLAYER_API FBSSaveValue NewBlock(const std::string& ProfileId, const FBSSaveValue& Cfg);
	BESTSLAYER_API FBSSaveValue Block(const FBSSaveValue& Profile, const FBSSaveValue& Cfg);

	/** Objectifs actifs du profil, prêts à afficher. */
	BESTSLAYER_API std::vector<FBSMetaObjective> ActiveObjectives(const FBSSaveValue& Profile, const FBSSaveValue& Cfg);

	/** Entrée de déblocage ; nulle si elle n'existe pas. */
	BESTSLAYER_API const FBSSaveValue& UnlockEntry(const std::string& Id, const FBSSaveValue& Cfg);
	BESTSLAYER_API bool UnlockEarned(const FBSSaveValue& Entry, const FBSSaveValue& Run, int32 Rank);
	/** Le Vestiaire doit verrouiller ce héros (unlock_all_heroes à faux et défi pas encore réussi). */
	BESTSLAYER_API bool IsHeroLocked(const std::string& HeroId, const FBSSaveValue& Unlocks, const FBSSaveValue& Cfg);
	/** HeroId s'il est jouable, sinon le premier héros acquis d'office. */
	BESTSLAYER_API std::string AllowedHero(const std::string& HeroId, const FBSSaveValue& Unlocks, const FBSSaveValue& Cfg);
	/** Titre suivant : aucun, puis les titres possédés dans l'ordre des données, puis aucun. */
	BESTSLAYER_API std::string NextTitle(const std::string& Current, const FBSSaveValue& Owned, const FBSSaveValue& Cfg);

	/** Applique une partie finie au profil (meta, unlocks, titles) et rend le bilan. */
	BESTSLAYER_API FBSMetaReport ApplyMatch(FBSSaveValue& Profile, const FBSSaveValue& Run, const FBSSaveValue& Cfg);
	/** Profil d'avant la maîtrise (v2) : ajoute « meta » ; qui a déjà joué garde tous les héros. */
	BESTSLAYER_API FBSSaveValue MigrateProfile(const FBSSaveValue& Profile, const FBSSaveValue& Cfg);

	/** Contrat « aucune puissance » (CA-01) : erreurs des déblocages de meta.json, vide si tout est conforme. */
	BESTSLAYER_API std::vector<std::string> ContractErrors(const FBSSaveValue& Cfg);
}
