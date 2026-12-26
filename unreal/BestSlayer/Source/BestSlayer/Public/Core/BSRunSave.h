#pragma once

#include "CoreMinimal.h"
#include "Bosses/BSBossAdaptive.h"
#include "Core/BSSaveJson.h"
#include "Items/BSWeaponForge.h"
#include "Match/BSMatchEvents.h"
#include "Progression/BSGameRng.h"
#include "Progression/BSItemCatalog.h"
#include "Progression/BSWallet.h"
#include "Waves/BSWaveFlow.h"
#include <map>

/** Héros d'une partie suspendue. */
struct FBSRunHeroSave
{
	double Health = 0.0;
	int32 Level = 1;
	int32 Xp = 0;
	/** Jauge d'ultime. */
	double Ultimate = 0.0;
	/** Temps de recharge restant de la compétence (s). */
	double SkillCooldown = 0.0;
	/** Kills à faire avant que Second souffle revienne. */
	int32 BreathKillsLeft = 0;
	/** Dettes de la Faille déjà consommées. */
	int32 DebtsUsed = 0;
	/** Garde de Brèche. */
	double GuardArmor = 0.0;
	/** Offres complètes de suite sans carte rare (garantie). */
	int32 PityMisses = 0;
	/** Dans l'ordre de prise : les rejouer recalcule les stats. Entiers, car un Unique n'est pas dans le catalogue. */
	TArray<FBSItemDef> Items;
};

/** Offre gagnée et pas encore ouverte. Niveau 0 : récompense de boss ou d'événement, de rareté MinRarity au moins. */
struct FBSRunOfferSave
{
	int32 Level = 0;
	FString MinRarity;
};

/**
 * Partie solo suspendue entre deux vagues (wave_manager.gd suspend, GDD Profil R10 à R12) : tout ce qu'il faut pour la
 * reprendre à l'identique, tirages compris. FBSProfileStore::SaveSuspend garde le texte, ReadSuspend le rend, StartSuspend l'efface au premier pas.
 *
 *   Store.SaveSuspend(BSRunSave::Encode(Save));
 *   FBSRunSave Save;
 *   if (BSRunSave::Decode(Store.ReadSuspend(), Save)) { ... }
 */
struct FBSRunSave
{
	int64 Seed = 0;
	std::string Mode;
	std::string Hero;
	std::string Map;
	std::string Difficulty = "normal";

	/** Boss final tiré au lancement : ne change pas si le mode change de liste. */
	std::string FinalBoss;

	/** Flux de la partie (vagues, événements, boss), et ceux de la progression (butin, cartes, Uniques). */
	FBSRngSnapshot Rng;
	FBSRngSnapshot LootRng;
	FBSWaveSave Waves;
	/** Horloge de la partie, en ticks de 60 Hz : pas d'arrondi. */
	int64 Ticks = 0;

	int32 Kills = 0;
	int64 DamageDealt = 0;
	/** Dégâts reçus par le héros. */
	int64 DamageTaken = 0;
	/** Dégâts par source, pour l'écran de fin. */
	std::map<std::string, double> DamageSources;
	int32 RespawnsUsed = 0;
	int32 RerollsUsed = 0;
	/** Relances achetées à la forge, pas encore jouées. */
	int32 RerollsBonus = 0;
	/** Mesures des objectifs de maîtrise. */
	int32 MaxStreak = 0;
	int32 BossesKilled = 0;
	double BestBossTime = 0.0;
	/** Vitesse de jeu la plus lente employée : suspendre ne l'efface pas. */
	double Pace = 1.0;

	FBSRunHeroSave Player;
	FBSWallet::FSnapshot Wallet;
	FBSForgeSnapshot Forge;
	std::vector<std::string> Mutators;
	/** Boss intermédiaires déjà vus. */
	std::vector<std::string> UsedBosses;
	/** Pièges laissés dans l'arène, dans l'ordre des morts (FBSArenaShift::Pack) ; vide : aucun, ou partie gardée avant eux. */
	std::string Traps;
	TArray<FBSPactCount> Pacts;
	FBSRiftCounters Rift;
	/** Épreuves « La relève » et « Derniers mots » : ennemis abattus depuis la dernière fois. */
	int32 RelayCount = 0;
	int32 WordCount = 0;
	/** Dans l'ordre où elles s'ouvriront. */
	TArray<FBSRunOfferSave> Offers;
	/** Esquives que les boss ont retenues. */
	FBSBossMemorySave Habits;
};

namespace BSRunSave
{
	BESTSLAYER_API FBSSaveValue Encode(const FBSRunSave& Save);
	/** Faux si une partie essentielle manque (mode, héros, flux de hasard, vague) ; Out est alors inutilisable. */
	BESTSLAYER_API bool Decode(const FBSSaveValue& V, FBSRunSave& Out);
}
