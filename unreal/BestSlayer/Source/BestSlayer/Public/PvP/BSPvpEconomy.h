#pragma once

#include "CoreMinimal.h"
#include "PvP/BSPvpConfig.h"

/**
 * Économie du Débordement en fonctions pures (portage de `src/gameplay/pvp/pvp_economy.gd` ; GDD multijoueur-pvp.md,
 * audit `pvp-equilibrage-objets-rancune-2026-12-13.md` §3) : Rancune gagnée, prix et taille des envois, ouverture et
 * plafonds, indice d'écart et rattrapage. Les envois sont nommés comme dans `pvp.json > troll_costs` (« pack »,
 * « barrage », « champion », « miniboss »…).
 * Exemple (données du jeu) : SendPrice(« pack », 9) = 13 (7 × s(9), s(9) = 22,85 / 12 ≈ 1,9).
 */
namespace BSPvpEconomy
{
	/** Budget de la vague W (wave_composer.gd > budget) : base + croissance × (W − 1) + fin de partie × d². */
	BESTSLAYER_API float WaveBudget(int32 W, const FBSPvpEconomyConfig& Cfg);
	/** s(W) = budget(W) / budget(1), W borné à 1. */
	BESTSLAYER_API float Scale(int32 W, const FBSPvpEconomyConfig& Cfg);
	/** Rancune d'un kill : xp × (Élite ? ×mult : 1) × fraîcheur (AgeS = temps entre l'apparition et la mort). */
	BESTSLAYER_API float KillRancune(float Xp, bool bElite, float AgeS, const FBSPvpEconomyConfig& Cfg);
	/** Bonus de vague propre : part de la somme des kills si la vague est vidée assez vite, sinon 0. */
	BESTSLAYER_API float CleanWaveBonus(float KillSum, float ClearedAfterS, const FBSPvpEconomyConfig& Cfg);
	/** Prix d'un envoi à la vague W : base × s(W), arrondi (0 pour un envoi inconnu). */
	BESTSLAYER_API int32 SendPrice(const FString& Kind, int32 W, const FBSPvpEconomyConfig& Cfg);
	/** Unités envoyées : n0 × √s(W), arrondi (n0 = 1 pour un envoi absent de `send_units`). */
	BESTSLAYER_API int32 SendUnits(const FString& Kind, int32 W, const FBSPvpEconomyConfig& Cfg);
	/** Vrai si l'envoi Kind est ouvert à l'horloge TimeS (petits envois, Champion, mini-boss). */
	BESTSLAYER_API bool SendUnlocked(const FString& Kind, float TimeS, const FBSPvpEconomyConfig& Cfg);
	/** Plafonds : au plus TrollMaxPer60s envois sur 60 s glissantes et MaxSentAlive envoyés vivants après l'envoi. */
	BESTSLAYER_API bool SendAllowed(const TArray<float>& RecentTimes, float NowS, int32 AliveAfter, const FBSPvpEconomyConfig& Cfg);
	/** CA-P17 : l'envoi de Units monstres tient dans Room places (Room < 0 = non vérifié ; Units ≤ 0 passe toujours). */
	BESTSLAYER_API bool SendFits(int32 Units, int32 Room);
	/** Indice d'écart de l'équipe A : (PV Fanal A % − B %) + poids × (niveau moyen A − B). */
	BESTSLAYER_API float LeadIndex(float CoreA, float CoreB, float LevelA, float LevelB, const FBSPvpEconomyConfig& Cfg);
	/** Palier de rattrapage (0, 1 ou 2) avec hystérésis (entrée LeadEntry, sortie LeadExit). */
	BESTSLAYER_API int32 LeadTier(float Delta, int32 PreviousTier, const FBSPvpEconomyConfig& Cfg);
	/** Prime à l'équipe visée qui tue un envoi renforcé : κ(palier) × prix, bornée par le plafond sur 60 s. */
	BESTSLAYER_API float Bounty(int32 Tier, float PricePaid, float BountyPaid60s, float OwnIncome60s, const FBSPvpEconomyConfig& Cfg);
}
