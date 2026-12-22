#pragma once

#include "CoreMinimal.h"
#include "PvP/BSPvpConfig.h"

/** Invulnérabilité d'un ultime face aux héros, en ticks : pendant la préparation, puis après le départ du coup. */
struct BESTSLAYER_API FBSPvpUltInvuln
{
	int32 BeforeTicks = 0;
	int32 AfterTicks = 0;
};

/**
 * Règles de combat héros contre héros du Débordement (portage de `src/gameplay/pvp/pvp_combat_rules.gd` ; GDD
 * multijoueur-pvp.md D3, F-P4 à F-P7, F-E1 à F-E3 ; audit `pvp-equilibrage-combat-2026-12-13.md`). Fonctions pures.
 * Chaîne d'un paquet : ScaleDamage, puis FBSPvpSalvoTracker (amorti par action), puis FBSPvpBurstWindow (plafond par
 * seconde). Les héros sont nommés comme dans `pvp.json > combat > hero_damage_dealt` (« fantassin », « demain_9»…).
 * Exemple (données du jeu) : ScaleDamage(55, « demain_9 », « fantassin », 10) ≈ 9,38.
 */
namespace BSPvpCombatRules
{
	/** Part de dégâts retirée par l'armure : a / (a + K), plafonnée. */
	BESTSLAYER_API float ArmorReduction(float Armor, const FBSPvpCombatConfig& Cfg);
	/** Dégâts d'un paquet avant l'amorti : brut × échelle × coef. attaquant × coef. victime × (1 − armure). */
	BESTSLAYER_API float ScaleDamage(float Raw, const FString& AttackerHero, const FString& VictimHero, float VictimArmor, const FBSPvpCombatConfig& Cfg);
	/** Puissance PvP : rendement décroissant K des bonus offensifs B ; plancher PowerFloor pour B ≤ 0. */
	BESTSLAYER_API float Power(float B, const FBSPvpCombatConfig& Cfg);
	/** Part retenue d'un cumul Raw d'une même action : intact jusqu'au seuil, moitié au-delà, plafond (ultime : plus haut). */
	BESTSLAYER_API float Soften(float Raw, float MaxHealth, bool bUltimate, const FBSPvpCombatConfig& Cfg);
	/** Contrôles encore dans la fenêtre de Ténacité au tick Tick (Tps = ticks par seconde). */
	BESTSLAYER_API TArray<int32> ControlsInWindow(const TArray<int32>& Ticks, int32 Tick, int32 Tps, const FBSPvpCombatConfig& Cfg);
	/** Ténacité : facteur de durée du prochain contrôle après K contrôles récents (0 = immunité). */
	BESTSLAYER_API float TenacityFactor(int32 K, const FBSPvpCombatConfig& Cfg);
	/** Durée (ticks) d'un contrôle de Base ticks après K contrôles récents (F-P4). */
	BESTSLAYER_API int32 TenacityTicks(int32 Base, int32 K, const FBSPvpCombatConfig& Cfg);
	/** Vrai si une action qui a retiré Damage PV est un coup « lourd » (au moins InterruptMinShare × PV max). */
	BESTSLAYER_API bool IsHeavy(float Damage, float MaxHealth, const FBSPvpCombatConfig& Cfg);
	/** Recul d'un héros par un héros (P-Recul) : min(mult × K ; max). */
	BESTSLAYER_API float Knockback(float K, const FBSPvpCombatConfig& Cfg);
	/** Vrai si un dash commencé depuis AgeTicks protège encore des héros (F-P6). */
	BESTSLAYER_API bool DashInvulnerable(int32 AgeTicks, const FBSPvpCombatConfig& Cfg);
	/** Invulnérabilité d'un ultime (F-P7) : fenêtre d'un seul tenant, bornée par la préparation et le total. */
	BESTSLAYER_API FBSPvpUltInvuln UltInvulnTicks(float WindupS, float InvulnS, int32 Tps, const FBSPvpCombatConfig& Cfg);
	/** F-E1 : multiplicateur d'un coup pour le bonus B et le gain de cadence BCad de l'action. */
	BESTSLAYER_API float PowerFactor(float B, float BCad, const FBSPvpCombatConfig& Cfg);
	/** F-E3 : facteur d'exécution (esquive lue) et d'ultime d'un coup. */
	BESTSLAYER_API float ExecutionFactor(bool bEmpowered, bool bUltimate, const FBSPvpCombatConfig& Cfg);
	/** F-E2 : chance qu'un critique déjà tiré reste critique face à un héros. */
	BESTSLAYER_API float CritKeepChance(float CritChance, const FBSPvpCombatConfig& Cfg);
	/** Jauge d'ultime entre héros : 1 point par tranche PerShare × PV max retirée. */
	BESTSLAYER_API float UltPoints(float Damage, float MaxHealth, float PerShare);
}

/** Cumul d'une salve (une action, quel que soit le nombre de paquets) : chaque paquet reçoit sa part de l'amorti. */
class BESTSLAYER_API FBSPvpSalvoTracker
{
public:
	/** Part retenue du paquet Packet. */
	float Add(float Packet, float MaxHealth, bool bUltimate, const FBSPvpCombatConfig& Cfg);

	/** PV réellement retirés par cette salve après le plafond par seconde (renseigné par l'appelant). */
	float Admitted = 0.f;
	/** Vrai dès que cette salve a contrôlé la victime : une action = un seul contrôle. */
	bool bControlled = false;

private:
	float RawSum = 0.f;
	float KeptSum = 0.f;
};

/** Plafond de perte par seconde d'un héros : au plus HeroBurstCapPerS × PV max sur une fenêtre glissante de ticks. */
class BESTSLAYER_API FBSPvpBurstWindow
{
public:
	/** Part du paquet Packet qui passe au tick Tick ; le reste est « Plafond ». */
	float Admit(float Packet, int32 Tick, float MaxHealth, const FBSPvpCombatConfig& Cfg);

private:
	struct FEntry
	{
		int32 Tick = 0;
		float Lost = 0.f;
	};
	TArray<FEntry> Entries;
};
