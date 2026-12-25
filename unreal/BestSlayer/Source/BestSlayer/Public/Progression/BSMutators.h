#pragma once

#include "CoreMinimal.h"
#include "Core/BSLangue.h"
#include "Hero/Common/BSHeroStats.h"
#include "Progression/BSItemCatalog.h"

class FBSFlatJson;
class FBSGameRng;

/**
 * Mutateurs de partie (GDD Mutateurs de partie R1 à R7, F1, F2), portés de `mutator_draw.gd` et `mutator_set.gd`.
 * Tout vient de `mutators.json` : aucun code propre à un mutateur ici.
 */
enum class EBSMutatorSide : uint8 { Players, Enemies };

struct BESTSLAYER_API FBSMutatorModifier
{
	FString Stat;
	EBSStatLayer Layer = EBSStatLayer::Add;
	double Value = 0.0;
	/** `players`, `enemies` ou `both`. */
	FString Scope;
};

struct BESTSLAYER_API FBSMutatorDef
{
	FString Id;
	FString Label;
	FString Description;
	double Weight = 0.0;
	/** Menace, de −2 (aide) à +2 (danger). */
	int32 Threat = 0;
	/** Poinçons du Banc d'épreuve (`epreuve`) ; 0 : mutateur ordinaire. */
	int32 Epreuve = 0;
	FString Scope;
	TArray<FString> Incompatible;
	/** Ce sur quoi il pèse (`pese_sur` : « peau », « boss »…) : deux mutateurs qui pèsent au même endroit ne se cumulent jamais. */
	TArray<FString> Loads;
	TArray<FBSMutatorModifier> Modifiers;
	/** Crochets nommés lus par la partie (boss_count, neon_night, on_kill_heal_pct…). */
	TArray<FBSItemStat> Hooks;
};

class BESTSLAYER_API FBSMutatorCatalog
{
public:
	/** Refuse un catalogue incohérent (menace hors bornes, portée ou couche inconnue, incompatibilité inconnue). */
	bool Load(const FBSFlatJson& MutatorsJson, TArray<FString>& OutErrors);

	/** Triés par identifiant. */
	TArray<FBSMutatorDef> Mutators;
	int32 ThreatMin = -2;
	int32 ThreatMax = 2;
	int32 MaxAttempts = 8;
	/** Bannière d'annonce (s). */
	float BannerDelay = 0.6f;
	float BannerSeconds = 6.f;

	const FBSMutatorDef* Find(const FString& Id) const;
	/** Nombre de mutateurs [min, max] d'un mode ; [0, 0] pour un mode inconnu. */
	void CountBounds(const FString& Mode, int32& OutMin, int32& OutMax) const;
	bool AreIncompatible(const FString& A, const FString& B) const;
	int32 TotalThreat(const TArray<FString>& Ids) const;
	/** Connu, pas déjà pris, compatible, et menace totale dans les bornes. */
	bool CanAdd(const TArray<FString>& Chosen, const FString& Candidate) const;
	/** Tirage d'une partie dans le flux « mutators », sans les verrouillés (Foyer) ; moins de mutateurs si aucun candidat ne convient. */
	TArray<FString> Draw(const FString& Mode, FBSGameRng& Rng, const TArray<FString>& Locked = TArray<FString>()) const;
	/**
	 * Épreuves du Banc d'épreuve parmi ces identifiants (« t_face_cachee,t_derniers_mots »), sans doublon ; le reste est ignoré.
	 * bOneLife : la difficulté ne laisse déjà aucune vie de réserve, l'épreuve qui les retire n'est pas comptée.
	 */
	TArray<FString> Trials(const FString& Ids, bool bOneLife = false) const;

private:
	struct FModeCount { FString Mode; int32 Min = 0; int32 Max = 0; };
	TArray<FModeCount> Counts;
};

/** Effet des mutateurs sur un ennemi : à multiplier à son apparition. */
struct BESTSLAYER_API FBSEnemyMutation
{
	/** PV et PV max. */
	float HealthMult = 1.f;
	/** Durées d'attaque (récupération, intervalle de tir), bornées comme une recharge. */
	float AttackCooldownMult = 1.f;
};

/** Mutateurs actifs d'une partie, dans l'ordre du tirage. */
class BESTSLAYER_API FBSMutatorSet
{
public:
	FBSMutatorSet() = default;
	/** Les identifiants inconnus ou répétés sont ignorés (reprise d'une partie). */
	FBSMutatorSet(const FBSMutatorCatalog& Catalog, const TArray<FString>& Ids);

	const TArray<FBSMutatorDef>& Active() const { return Defs; }
	bool IsActive(const FString& Id) const;
	bool HasHook(const FString& Name) const;
	/** Valeur du crochet du premier mutateur actif qui le porte. */
	double Hook(const FString& Name, double Default = 0.0) const;
	/** Crochets de même nom multipliés (1 sans aucun), ou additionnés (0 sans aucun). */
	double HookProduct(const FString& Name) const;
	double HookSum(const FString& Name) const;
	/** Poinçons mis en jeu dans la partie : somme de ses épreuves. */
	int32 Stamps() const;
	/** « 1 poinçon », « 5 poinçons ». */
	static FString StampText(int32 Stamps) { return Stamps > 1 ? BS_PACK("%d poinçons", Stamps) : BS_PACK("%d poinçon", Stamps); }

	/** Pose les modificateurs de ce camp sous « mutator:<id> » ; rejouable sans doubler. Renvoie le nombre posé. */
	int32 ApplyTo(FBSHeroStats& Stats, EBSMutatorSide Side) const;
	void RemoveFrom(FBSHeroStats& Stats) const;
	/** Effet sur un ennemi. Base : catalogue de `stats.json`, avec les PV de l'ennemi en base de « max_health ». */
	FBSEnemyMutation EnemyEffect(FBSHeroStats Base) const;
	/** PV après un kill (Sang Chaud) : jamais au-delà du maximum, jamais sur un mort. */
	static float KillHeal(float Current, float MaxHealth, float Pct);

private:
	TArray<FBSMutatorDef> Defs;
};
