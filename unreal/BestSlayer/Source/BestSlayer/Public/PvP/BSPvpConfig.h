#pragma once

#include "CoreMinimal.h"

/**
 * Réglages du mode PvP Débordement (GDD multijoueur-pvp.md, D2 et D3), lus dans les JSON du jeu Godot (une seule source) :
 *  - `pvp.json > modes > debordement` (Fanal, Brèches, fin, économie de Rancune) et `pvp.json > combat` (héros contre héros) ;
 *  - `arena_debordement.json > layout` (zones de l'arène) ;
 *  - `arena_waves.json` (budget des vagues, pour s(w) de l'économie).
 * Les valeurs par défaut sont celles des `.get(clé, défaut)` de Godot (debordement_rules.gd, pvp_economy.gd,
 * pvp_combat_rules.gd) : une clé absente donne le même résultat dans les deux moteurs.
 *
 * Repère : celui de Godot (mètres, sol = (x, z)) ; la conversion vers Unreal passe par BSArenaSpace, comme l'arène.
 */

/** Source de nombres à clés à points (« fanal.health », « troll_costs.pack », « lead_entry.0 »), sans moteur. */
class BESTSLAYER_API IBSPvpNumbers
{
public:
	virtual ~IBSPvpNumbers() = default;
	/** Nombre à Key (booléen = 1 ou 0), en double comme le JSON ; faux si absent ou texte. */
	virtual bool Number(const FString& Key, double& Out) const = 0;
	/** Texte à Key ; faux si absent ou nombre. */
	virtual bool Text(const FString& Key, FString& Out) const = 0;
	/** Noms des champs directs de l'objet Prefix (« troll_costs » → pack, barrage…), dans l'ordre du fichier. */
	virtual TArray<FString> Children(const FString& Prefix) const = 0;
};

/** Valeur nommée (coût d'un envoi, coefficient d'un héros). */
struct BESTSLAYER_API FBSPvpNamed
{
	FString Name;
	float Value = 0.f;
};

/** Valeur de la liste Values au nom Name ; Default si absente (bFound à faux). */
BESTSLAYER_API float BSPvpFindNamed(const TArray<FBSPvpNamed>& Values, const FString& Name, float Default, bool* bFound = nullptr);

/** Envoi de monstres (`pvp.json > modes > debordement > sends > <envoi>`). */
struct BESTSLAYER_API FBSPvpSendSpec
{
	FString Name;
	/** Type d'ennemi (« faucheur », « tireur »…). Défaut de Godot : « faucheur » (« fissureur » pour un mini-boss). */
	FString Type;
	bool bHasType = false;
	bool bElite = false;
	bool bMiniboss = false;
	/** Affixes permis (Champion) ; le premier sert si l'affixe demandé n'y est pas. */
	TArray<FString> Affixes;
	/** Affixes fixes du mini-boss. */
	FString Affix;
	FString Affix2;
	float HpMult = 1.f;
	float ScaleMult = 1.f;
	/** Délai annonce → arrivée (s) ; −1 = délai habituel des apparitions. */
	float ArriveDelayS = -1.f;
	/** Retrait vers le mur central du point d'arrivée (m). */
	float ArriveInsetM = 0.f;
};

/** Règles du Débordement : arène, Brèches, Fanal (debordement_rules.gd). */
struct BESTSLAYER_API FBSDebordementConfig
{
	// arena_debordement.json > layout
	float PitRadius = 8.f;
	float SpawnWallClear = 3.f;
	float SpawnEdge = 1.5f;
	float SpawnPitClear = 3.f;
	float FanalX = 24.f;
	float FanalRadius = 3.4f;
	bool bHasStirrups = false;
	float StirrupRadius = 0.f;
	float StirrupDepth = 0.f;
	float SpawnX = 19.f;
	float SpawnSpread = 2.5f;

	// pvp.json > modes > debordement > breaches, end
	float BreachFirstS = 150.f;
	float BreachEveryS = 180.f;
	float BreachDurationS = 45.f;
	float BreachWarnS = 10.f;
	float BreachSuddenEveryS = 120.f;
	float SuddenDeathS = 1200.f;

	// … > fanal
	float FanalHealth = 1200.f;
	float OverflowThreshold = 18.f;
	float SuddenThresholdDropPerMin = 0.f;
	float SuddenThresholdFloor = 0.f;
	float SuddenDrainPerMin = 0.f;
	bool bHasOverflowCap = false;
	float OverflowCapPerMin = 0.f;
	bool bHasSuddenCap = false;
	float SuddenCapPerMin = 0.f;
	float OverflowPerEnemyS = 0.4f;
	float SuddenDeathMult = 2.f;
	float HeroHitLoss = 1.f;
	float DefendedMult = 0.5f;

	// … > overflow_weight, coque d'ouverture
	float OverflowWeightElite = 2.f;
	float OverflowWeightMiniboss = 4.f;
	float OpeningFanalUntilS = 360.f;
	float OpeningFanalFloor = 0.5f;

	// Fin de partie et réapparition (… > end, breaches)
	float DrawWindowS = 0.f;
	float SuddenRespawnMult = 1.5f;
	float BreachRespawnMult = 1.f;

	// Envois (… > sends, troll_cooldown_s, miniboss_cooldown_s, confirm, curses, gift)
	TArray<FBSPvpSendSpec> Sends;
	float SendsSpread = 2.5f;
	float SendsFanalClearM = 1.5f;
	float SendsArriveEdge = 4.f;
	/** Annonce au sol des monstres envoyés (s) : le camp visé a le temps de se placer ; 0 : celle d'une vague. */
	float SendsArriveDelayS = 0.f;
	float TrollCooldownS = 10.f;
	bool bHasMinibossCooldown = false;
	float MinibossCooldownS = 0.f;
	float ConfirmAboveRancune = 30.f;
	float ConfirmWindowS = 5.f;
	/** Malédictions (`curses`) et leur durée (s). */
	TArray<FBSPvpNamed> CurseDurations;
	bool bHasGift = false;
	float GiftGoldChance = 0.6f;
	float GiftGoldPerLevel = 10.f;
	int32 GiftPetards = 3;
	float GiftDropX = 14.f;
	TArray<float> GiftDropLanesZ = {0.f};

	// Boss commun du centre (… > boss_*, centre_boss)
	TArray<float> BossBreachesS;
	float BossHpPerH = 1750.f;
	float BossRancune = 35.f;
	float BossRepair = 0.06f;
	float CentreTieRatio = 0.05f;
	float CentrePartialRancuneMult = 0.f;
	float CentreLeadRancuneMult = 0.75f;
	float CentreBehindIndex = -10.f;
	float CentreBehindRancuneMult = 1.25f;

	/** Envoi de monstres nommé Kind, ou nullptr. */
	const FBSPvpSendSpec* FindSend(const FString& Kind) const;
};

/** Économie de Rancune et des envois (pvp_economy.gd). */
struct BESTSLAYER_API FBSPvpEconomyConfig
{
	float RancuneFreshS = 6.f;
	float RancuneFreshEliteS = 6.f;
	float RancuneFreshBonus = 0.6f;
	float RancuneEliteMult = 8.f;
	float RancuneCleanS = 25.f;
	float RancuneCleanBonus = 0.3f;
	/** `troll_costs` : prix de base de chaque envoi. */
	TArray<FBSPvpNamed> TrollCosts;
	/** `send_units` : unités de base des envois de monstres (un envoi absent compte 1). */
	TArray<FBSPvpNamed> SendUnits;
	float UnlockSmallS = 0.f;
	float UnlockChampionS = 0.f;
	float UnlockMinibossS = 0.f;
	int32 TrollMaxPer60s = 5;
	int32 MaxSentAlive = 12;
	float LeadLevelWeight = 4.f;
	float LeadEntry[2] = {10.f, 25.f};
	float LeadExit[2] = {6.f, 20.f};
	float CatchupBounty[3] = {0.f, 0.5f, 0.9f};
	float CatchupBountyCap = 0.3f;

	// arena_waves.json (wave_composer.gd > budget), en double : un prix pile sur ,5 (15 × s(5) = 21,5) doit s'arrondir
	// comme dans Godot, ce que 1,3 stocké en float ne permet pas.
	double BudgetBase = 12.0;
	double BudgetGrowth = 1.3;
	double BudgetGrowthLate = 0.0;
	int32 LateFromWave = 999;
};

/** Combat héros contre héros (pvp_combat_rules.gd). */
struct BESTSLAYER_API FBSPvpCombatConfig
{
	float ArmorK = 150.f;
	float ArmorCap = 0.5f;
	/** Part de l'armure qui compte contre le feu, la foudre et la Faille d'un héros ; 0 : aucune. */
	float ArmorNonPhysicalRatio = 0.f;
	/** Rendement décroissant des PV max gagnés par les objets, face à un héros ; 0 : ils comptent en entier. */
	float ItemHealthSoftCapK = 0.f;
	float DamageScale = 0.17f;
	TArray<FBSPvpNamed> HeroDamageDealt;
	TArray<FBSPvpNamed> HeroDamageTaken;
	float PowerSoftCapK = 3.f;
	float PowerFloor = -0.75f;
	bool bPowerIncludesCadence = true;
	float HitSoftShare = 0.2f;
	float HitExcessRatio = 0.5f;
	float HitCapShare = 0.3f;
	float UltCapShare = 0.3f;
	float HeroBurstCapPerS = 0.4f;
	int32 HeroBurstWindowTicks = 60;
	float TenacityWindowS = 3.f;
	float TenacityFactor = 0.5f;
	int32 TenacityImmuneFrom = 2;
	float InterruptMinShare = 0.04f;
	float KnockbackMult = 0.6f;
	float KnockbackMax = 17.f;
	int32 DashInvulnTicks = 6;
	float UltInvulnWindupMaxS = 0.3f;
	/** Préparation d'ultime au moins aussi longue (s) : l'adversaire a le temps de la voir ; 0 : celle du héros. */
	float UltTelegraphMinS = 0.f;
	float UltInvulnTotalMaxS = 0.4f;
	float ReadDodgeDamageBonus = 0.25f;
	float ExecutionBonusMax = 1.25f;
	float UltDamageMult = 1.25f;
	float CritChanceMax = 0.5f;
	/** Invulnérabilité entre héros après un coup reçu (`i_frames_global`). */
	int32 HitInvulnTicks = 0;
	/** Vrai : la protection après un coup de monstre n'arrête pas les héros. */
	bool bMonsterIframesSeparate = true;
	/** Au plus une gerbe grise de coup plafonné en tant de ticks. */
	int32 CappedEveryTicks = 12;
	bool bDashStrikeInvulnerable = false;
	float DashCooldownFloorMult = 0.6f;
	/** Jauge d'ultime : part de PV max qui vaut un point, part des gains pris aux monstres, part gardée à la mort. */
	float UltShareDealt = 0.04f;
	float UltShareTaken = 0.04f;
	float UltMonsterMult = 0.35f;
	float UltKeepOnDeath = 0.75f;
	/** Blessure : soins réduits après un coup de héros. */
	float HealWoundMult = 0.5f;
	float HealWoundTimeS = 4.f;
	/** Emprise du Fantassin sur un héros (s) ; 0 : comme sur un monstre. */
	float RustMarkHeroS = 0.f;
	/** Cape du Dernier Souffle : 0 la coupe dans ce mode ; se réarme à l'élimination d'un héros ou après la recharge (0 : règle du solo). */
	int32 LastBreathPerLife = 1;
	float LastBreathRechargeS = 0.f;
	float LastBreathInvulnS = 0.75f;
	float SpawnInvulnS = 2.f;
	bool bSpawnInvulnBreaks = true;
	/** Garde de Brèche face à un héros ; son stock part des dégâts d'avant l'échelle PvP. */
	float GuardDamageMult = 0.4f;
	bool bGuardStockUnscaled = true;
};

namespace BSPvpConfig
{
	/** Règles du Débordement : Pvp = pvp.json, Arena = arena_debordement.json. */
	BESTSLAYER_API FBSDebordementConfig LoadDebordement(const IBSPvpNumbers& Pvp, const IBSPvpNumbers& Arena);
	/** Économie : Pvp = pvp.json, Waves = arena_waves.json. */
	BESTSLAYER_API FBSPvpEconomyConfig LoadEconomy(const IBSPvpNumbers& Pvp, const IBSPvpNumbers& Waves);
	/** Combat héros contre héros : Pvp = pvp.json. */
	BESTSLAYER_API FBSPvpCombatConfig LoadCombat(const IBSPvpNumbers& Pvp);
}
