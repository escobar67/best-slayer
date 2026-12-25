#pragma once

#include "CoreMinimal.h"
#include "Hero/Common/BSHeroStats.h"
#include "PvP/BSDebordementRules.h"
#include "PvP/BSPvpCombatRules.h"
#include "PvP/BSPvpMatchConfig.h"

/** Un coup de héros sur un héros adverse, tel que le chemin PvE l'a calculé. */
struct BESTSLAYER_API FBSPvpDuelHit
{
	/** Attaquant : son emplacement et son héros. */
	int32 AttackerSlot = 0;
	FString AttackerHero;
	FString VictimHero;
	/** Étiquette de l'action (« combo », « skill », « ultimate »…) : une action = une salve. */
	FString Tag;
	bool bUltimate = false;
	/** Dégâts du chemin PvE (stat, critique et armure compris). */
	float PveDamage = 0.f;
	/** Recul demandé (m/s) et étourdissement PvE du héros (ticks). */
	float KnockbackMS = 0.f;
	int32 BaseStaggerTicks = 0;
	/** Joueur distant : la Brèche était encore ouverte sur son écran quand il a frappé, même si elle vient de se fermer ici. */
	bool bSeenOpen = false;
};

/** Ce que la victime subit vraiment. */
struct BESTSLAYER_API FBSPvpDuelOutcome
{
	/** PV retirés, exacts (`fractional_health`) ; Shown = l'entier affiché (≥ 1 si quelque chose passe). */
	float Damage = 0.f;
	int32 Shown = 0;
	/** Vrai si l'amorti ou le plafond par seconde a tout mangé : gerbe grise (`capped_feedback`). */
	bool bCapped = false;
	/** Coup léger : dégâts seuls, ni recul ni étourdissement. */
	bool bLight = true;
	float KnockbackMS = 0.f;
	int32 StaggerTicks = 0;
	bool bInterrupt = false;
};

/**
 * Combat héros contre héros subi par UNE victime (portage de `pvp_hero_combat.gd`) : elle garde ses salves ouvertes, son
 * plafond de perte par seconde et ses contrôles récents (Ténacité). Un exemplaire par héros, sur le serveur.
 * L'horloge est le tick de la partie. Exemple : Duel.Take(Hit, 100.f, Tick, 60, Combat, Match).Damage.
 */
class BESTSLAYER_API FBSPvpDuelVictim
{
public:
	/** Résout un coup : mise à l'échelle, amorti de la salve, plafond par seconde, puis recul et étourdissement. */
	FBSPvpDuelOutcome Take(const FBSPvpDuelHit& Hit, float MaxHealth, int32 Tick, int32 Tps, const FBSPvpCombatConfig& Cfg, const FBSPvpMatchConfig& Match);
	/** Étourdissement permis à ce tick pour un contrôle de BaseTicks ; il compte pour la Ténacité. 0 : immunisé. */
	int32 Control(int32 BaseTicks, int32 Tick, int32 Tps, const FBSPvpCombatConfig& Cfg);
	/** Contrôles encore comptés par la Ténacité. */
	int32 ControlCount(int32 Tick, int32 Tps, const FBSPvpCombatConfig& Cfg) const;
	/** Facteur de durée d'un ralentissement d'objet : jamais refusé, aucun cran consommé. */
	float SlowScale(int32 Tick, int32 Tps, const FBSPvpCombatConfig& Cfg) const;
	/** Nouvelle vie : tout repart de zéro. */
	void Reset();

private:
	struct FSalvo
	{
		int32 Slot = 0;
		FString Tag;
		int32 StartTick = 0;
		FBSPvpSalvoTracker Tracker;
	};
	FBSPvpSalvoTracker& SalvoFor(const FBSPvpDuelHit& Hit, int32 Tick, int32 Tps, const FBSPvpMatchConfig& Match);

	TArray<FSalvo> Salvos;
	FBSPvpBurstWindow Burst;
	TArray<int32> Controls;
};

namespace BSPvpDuel
{
	/** Un coup passe entre deux héros si les Brèches sont ouvertes et que leurs équipes diffèrent. */
	BESTSLAYER_API bool IsDuel(bool bDuelsOpen, EBSPvpTeam Attacker, EBSPvpTeam Victim);
	/** Multiplicateur d'un critique entre héros : 1 + κ × (C − 1). Exemple : ×2, κ 0,5 → ×1,5. */
	BESTSLAYER_API float CritDamage(float PveCritDamage, const FBSPvpMatchConfig& Match);
	/**
	 * Coup d'un héros tel que la victime le prend, avant l'échelle PvP : armure du mode (`armor_k`, `armor_cap`, et la part
	 * `armor_nonphysical_ratio` contre le feu, la foudre et la Faille), puis PV d'objets pesés par HealthWeight.
	 * Exemple : 100 de feu sur 32 d'armure, sans PV d'objets → 90,4.
	 */
	BESTSLAYER_API float Incoming(float Raw, float Armor, bool bPhysical, float MaxHealth, float ItemHealth, const FBSPvpCombatConfig& Cfg);
	/**
	 * PV gagnés par les objets : leur bonus B = objets / reste ne vaut que B / (1 + B / item_health_soft_cap_k) face à un
	 * héros. La vie affichée ne change pas ; le coup est grossi d'autant. Exemple : 100 PV + 100 d'objets → ×1,25.
	 */
	BESTSLAYER_API float HealthWeight(float MaxHealth, float ItemHealth, const FBSPvpCombatConfig& Cfg);
	/** PV max que ce héros doit à ses objets et transformations (sources « item: » et « transfo: »). */
	BESTSLAYER_API float ItemHealth(const FBSHeroStats& Stats);
	/**
	 * Tous les bonus de dégâts de l'attaquant additionnés (pvp_hero_combat.gd > duel_damage_stat) : couche add telle
	 * quelle, couche mult en m − 1. Exemple : +0,20 et ×1,5 → 0,70.
	 */
	BESTSLAYER_API float PowerBonus(const FBSHeroStats& Stats);
	/** Coup dont la cadence suit la vitesse d'attaque : les coups du combo seulement. */
	BESTSLAYER_API bool IsCadenced(const FString& Tag);
	/** Stat de dégâts d'un coup entre héros : remplace celle du paquet. */
	BESTSLAYER_API float DamageStat(const FBSHeroStats& Stats, const FString& Tag, bool bUltimate, const FBSPvpCombatConfig& Cfg, bool bEmpowered = false, float ArmorBonus = 0.f);
}
