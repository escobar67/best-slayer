#pragma once

#include "CoreMinimal.h"
#include "Combat/BSHeroCombat.h"
#include "Hero/Common/BSHeroWorld.h"
#include "Hero/Common/BSUltimateGauge.h"

class FBSFlatJson;

/**
 * Kit du Fantassin en logique pure (GDD Héros & compétences) : lame boomerang et son rappel, Emprise (marques), Tempête
 * dévorante et jauge, porté de `hero_skill.gd`, `boomerang.gd`, `hero_emprise.gd`, `rust_mark_state.gd` et
 * `hero_ultimate.gd`. Le combo, la charge et la plongée restent dans FBSHeroCombat, que ce kit commande.
 *
 * Ordre d'un tick (celui de `hero_tick.gd`, les lames bougent après le héros) :
 *   Kit.PreTick → Combat.BeginTick → Kit.Act → Combat.EndTick → coups au corps à corps → Kit.TickBlades.
 * Mètres, Z en haut, pieds du héros. Aucune valeur d'équilibrage ici : tout vient des JSON (FBSFantassinConfig::Load).
 */

/** Réglages lus dans `heroes/fantassin.json`, `feedback.json` et `loot_items.json > special_params`. */
struct BESTSLAYER_API FBSFantassinConfig
{
	// skill
	float Cooldown = 0.f;
	float CatchRefund = 0.f;
	float Damage = 0.f;
	float Range = 0.f;
	int32 ReturnCutTicks = 0;
	float ReturnCutBonus = 0.f;
	float MaxFanDeg = 0.f;
	// passive (Emprise)
	int32 MaxMarks = 3;
	float MarkDuration = 0.f;
	float RipDamagePerMark = 0.f;
	float HealPerMark = 0.f;
	float CooldownCutPerMark = 0.f;
	/** Réduction de recharge au plus par lancer ; négatif = sans plafond. */
	float CooldownCutMaxPerThrow = -1.f;
	float BurstDamage = 0.f;
	float BurstRadius = 0.f;
	// ultimate
	float ChargeMax = 100.f;
	float GainHit = 0.f;
	float GainKill = 0.f;
	float GainBurst = 0.f;
	float GainInterrupt = 0.f;
	float GainPer5DamageTaken = 0.f;
	TArray<FString> UltimateTags;
	float UltWindup = 0.f;
	float UltInvulnerability = 0.f;
	int32 UltBlades = 0;
	float UltDistance = 0.f;
	float UltDamage = 0.f;
	float UltKnockback = 0.f;
	// combos
	int32 ChargeRustMarks = 1;
	int32 MoulinetRustMarks = 1;
	int32 StabRustMarks = 1;
	int32 DevourMinMarks = 0;
	float DashCatchRadius = 0.f;
	float DashCatchMinFlightS = 0.f;
	int32 DashCatchFinisherTicks = 0;
	int32 SpinThrowBlades = 0;
	float SpinThrowDamageMult = 0.f;
	float SpinThrowRange = 0.f;
	int32 SpinThrowLateTicks = 0;
	// loot_items.json > special_params
	int32 RecallBladeCount = 0;
	float RecallBladeSpreadRad = 0.f;
	float TwinAngleDeg = 0.f;
	int32 StormBladesAdd = 0;
	int32 UndertowBlades = 0;
	float UndertowRadius = 0.f;
	float UndertowDamageRatio = 0.f;
	float UndertowPull = 0.f;
	int32 StormRustMarks = 0;
	float StormRustBurstLockS = 0.f;
	float StormRustDamageBonus = 0.f;
	// feedback.json
	int32 HitstopHitMs = 0;
	int32 HitstopHeavyMs = 0;
	int32 HitstopUltimateMs = 0;
	float BladeUltHitstopGapS = 0.f;

	static bool Load(const FBSFlatJson& Hero, const FBSFlatJson& Feedback, const FBSFlatJson& Loot, FBSFantassinConfig& Out,
		TArray<FString>& OutErrors);
};

/** Stats du héros que le kit lit au moment où il agit (`stats.json`, cartes et objets). Valeurs neutres par défaut. */
struct BESTSLAYER_API FBSFantassinStats
{
	float SkillDamageMult = 1.f;
	float SkillCooldownMult = 1.f;
	float BladeCountAdd = 0.f;
	float BladeRangeMult = 1.f;
	float BladeReturnMult = 1.f;
	float RustMarksAdd = 0.f;
	float RecallCutMult = 1.f;
	float RecallRustMarks = 0.f;
};

/** Effets spéciaux d'objets liés au kit (`loot_items.json > special`) : nombre d'exemplaires pris. */
struct BESTSLAYER_API FBSFantassinSpecials
{
	int32 UniqueRecallBlades = 0;
	int32 StormUndertow = 0;
	int32 TwinBoomerang = 0;
	int32 StormBlades = 0;
	int32 StormRust = 0;

	/** Emplacement d'un effet par son nom JSON ; nul si l'effet n'est pas à ce kit. */
	int32* Find(const FString& Name);
};

/** Une lame en vol. */
struct BESTSLAYER_API FBSBlade
{
	int32 Id = 0;
	FVector Position = FVector(0, 0, 0);
	/** Sens du lancer (peut monter vers le viseur). */
	FVector Direction = FVector(1, 0, 0);
	/** Déplacement réel du dernier tick (m/s), pour l'affichage entre deux ticks. */
	FVector Velocity = FVector(0, 0, 0);
	float Damage = 0.f;
	float ReturnMult = 1.f;
	float MaxDistance = 0.f;
	float Knockback = 0.f;
	float Travelled = 0.f;
	float FlightTime = 0.f;
	bool bReturning = false;
	/** Lame principale : cache la croix du dos, rend la recharge et ouvre la Tranche de retour. */
	bool bPrimary = false;
	bool bFromUlt = false;
	/** Lame du Ressac : partie de loin, elle converge vers le héros ; toutes partagent leurs touches. */
	bool bConverging = false;
	TSet<uint64> Hits;
};

enum class EBSFantassinEvent : uint8
{
	/** Lancer (At = poitrine, Dir, Count = lames) ; SpinThrow = lancé en cercle pendant le Moulinet. */
	BladeThrow,
	SpinThrow,
	/** Rappel : la lame principale fait demi-tour sur ordre (Count = lames ajoutées par l'objet). */
	BladeRecall,
	/** Demi-tour d'une lame (BladeId, At, Dir). */
	BladeTurn,
	/** Lame principale rattrapée ; bEmpowered = après un rappel (Tranche de retour prête). */
	BladeCatch,
	/** Une lame a touché (At, bFromUlt). */
	BladeHit,
	/** Une lame a renvoyé une orbe ennemie. */
	OrbReflected,
	/** Emprise posée (TargetId, At, Count = marques sur la cible). */
	EmpriseMark,
	/** Emprise arrachée (TargetId, At = pieds de la cible, Count = marques). */
	EmpriseRip,
	/** Éclat d'Emprise (At, Radius). */
	EmpriseBurst,
	/** Tempête dévorante : préparation (Radius = durée en s), puis départ des lames (Count). */
	UltWindup,
	UltRelease,
	/** Dernière lame de la Tempête revenue au héros (At = main). */
	UltCaught,
	/** Fin de partie pendant la préparation : rien ne part. */
	UltCancel,
	/** Fin de partie : une lame en vol s'éteint (At). */
	BladeFizzle,
};

struct BESTSLAYER_API FBSFantassinEventData
{
	EBSFantassinEvent Type = EBSFantassinEvent::BladeThrow;
	FVector At = FVector(0, 0, 0);
	FVector Dir = FVector(1, 0, 0);
	uint64 TargetId = 0;
	int32 BladeId = 0;
	int32 Count = 0;
	float Radius = 0.f;
	bool bFromUlt = false;
	bool bEmpowered = false;
	/** Lame d'accompagnement (éventail, Moulinet-Lame) : effet allégé. */
	bool bSecondary = false;
	/** Ressenti à jouer avec l'événement. */
	int32 HitstopMs = 0;
	float Trauma = 0.f;
};

class BESTSLAYER_API FBSFantassinKit
{
public:
	// Vol de la lame : codés en dur côté Godot (`boomerang.gd`)
	static constexpr float BladeSpeed = 22.f;
	static constexpr float BladeReturnSpeed = 26.f;
	static constexpr float BladeHitRadius = 1.4f;
	static constexpr float BladeKnockback = 3.f;
	static constexpr float BladeLifeS = 5.f;
	static constexpr float BladeCatchDistance = 1.f;
	/** Hauteur de la main au-dessus des pieds et avance au départ (m). */
	static constexpr float HandHeight = 1.1f;
	static constexpr float BladeStartAhead = 0.8f;
	/** Bond au départ de l'ultime (m/s), recul de l'éclat d'Emprise, secousses (`hero_ultimate.gd`, `hero_emprise.gd`). */
	static constexpr float UltHopSpeed = 5.f;
	static constexpr float BurstKnockback = 4.f;
	static constexpr float BurstTrauma = 0.3f;
	static constexpr float CatchTrauma = 0.1f; // lame rappelée : la main accuse le poids
	static constexpr float UltTrauma = 0.6f;
	static constexpr float BladeHitTrauma = 0.15f;
	static constexpr float StormHitTrauma = 0.05f;

	void Configure(const FBSFantassinConfig& InConfig);
	const FBSFantassinConfig& GetConfig() const { return Config; }
	/** Duel : préparation d'ultime d'au moins MinS secondes, pour qu'un adversaire ait le temps de la voir. */
	void HoldUltWindup(float MinS) { Config.UltWindup = FMath::Max(Config.UltWindup, MinS); }
	/** Duel : durée (s) de l'Emprise posée sur un héros ; 0 : comme sur un monstre. */
	float HeroMarkS = 0.f;

	/** Stats et objets : à poser hors du tick, à chaque carte ou objet pris. */
	FBSFantassinStats Stats;
	FBSFantassinSpecials Specials;

	/** Réapparition ou nouvelle partie : lames, marques et recharge effacées ; la jauge reste si bKeepGauge. */
	void Reset(bool bKeepGauge);

	/** Début du tick : recharges, marques, fin de la préparation de l'ultime. */
	void PreTick(const FVector& Feet, FBSHeroCombat& Combat, IBSHeroWorld& World);
	/** Entre Combat.BeginTick et Combat.EndTick : compétence, ultime, rattrapage en dash. */
	void Act(const FBSCombatTickInput& In, bool bSkillPressed, bool bUltimatePressed, FBSHeroCombat& Combat, IBSHeroWorld& World);
	/** Fin du tick : vol des lames et touches. Feet = pieds du héros après son déplacement. */
	void TickBlades(const FVector& Feet, FBSHeroCombat& Combat, IBSHeroWorld& World);

	/** Estoc plongeant sur une cible pleine : arrache l'Emprise sans réduire la recharge ; renvoie les dégâts ajoutés. */
	float Devour(uint64 TargetId, FBSHeroCombat& Combat, IBSHeroWorld& World);
	/** Un coup au corps à corps a porté : pose les marques de ce coup. */
	void OnMeleeLanded(uint64 TargetId, EBSHitTag Tag, const FBSHeroCombat& Combat, IBSHeroWorld& World);

	/** Jauge : tout coup du héros qui a porté (combo, lames, objets), avec son étiquette Godot. */
	void NoteHit(const FString& Tag, const FBSKitHitResult& Result);
	/** Jauge : dégâts reçus après l'armure et les boucliers. */
	void NoteDamageTaken(float Amount) { Gauge.TakeDamage(Amount); }

	const TArray<FBSFantassinEventData>& GetEvents() const { return Events; }
	void ClearEvents() { Events.Reset(); }
	/** Fin de partie : l'ultime en préparation ne part pas. */
	void StandDown();

	// --- Lecture (HUD, effets) ---
	const TArray<FBSBlade>& GetBlades() const { return Blades; }
	/** Une lame de la compétence vole (celles de l'ultime ne comptent pas). */
	bool HasBladeOut() const;
	/** Part de recharge restante (0 à 1) ; 1 tant qu'une lame vole, comme le HUD de Godot. */
	float CooldownRatio() const;
	float CooldownLeft() const { return static_cast<float>(CooldownTicks) / 60.f; }
	/** Retire Seconds à la recharge (objets, cartes) ; Seconds ≥ recharge = prête. */
	void CutCooldown(float Seconds);
	/** Partie reprise : recharge restante d'avant (s). */
	void RestoreCooldown(float Seconds) { CooldownTicks = FMath::Max(FMath::RoundToInt(Seconds * 60.f), 0); }
	float CooldownTotal() const { return Config.Cooldown * Stats.SkillCooldownMult; }
	int32 MarksOn(uint64 TargetId) const;
	int32 MarkLimit() const { return FMath::Max(Config.MaxMarks + FMath::RoundToInt(Stats.RustMarksAdd), 1); }
	/** Cibles marquées en ce moment. */
	void MarkedTargets(TArray<uint64>& Out) const;
	FBSUltimateGauge& GetGauge() { return Gauge; }
	const FBSUltimateGauge& GetGauge() const { return Gauge; }
	bool IsUltimateWindingUp() const { return UltWindupTicks >= 0; }
	/** Complète FBSHeroCombat::DescribeDuel : ultime et compétence. */
	void DescribeDuel(FBSHeroDuelState& Out) const;

	/** Écart angulaire entre deux lames de l'éventail (degrés), et décalage de la lame Index (0 = centre). */
	static float FanStepDeg(int32 Total, float StepDeg, float MaxSideDeg);
	static float FanOffsetDeg(int32 Index, float StepDeg);

private:
	struct FMark
	{
		uint64 TargetId = 0;
		int32 Count = 0;
		float Left = 0.f;
	};

	void UseSkill(const FBSCombatTickInput& In, FBSHeroCombat& Combat, IBSHeroWorld& World);
	void UseUltimate(const FBSCombatTickInput& In, FBSHeroCombat& Combat);
	void ReleaseUltimate(const FVector& Feet, FBSHeroCombat& Combat, IBSHeroWorld& World);
	void TryDashCatch(const FBSCombatTickInput& In, FBSHeroCombat& Combat);
	FBSBlade& SpawnBlade(const FVector& Feet, const FVector& Dir, bool bPrimary);
	void SpawnStormBlade(const FVector& At, const FVector& Dir, float Power, bool bConverging);
	void StartReturn(FBSBlade& Blade);
	void Caught(const FVector& Feet, FBSHeroCombat& Combat);
	void HitWithBlade(FBSBlade& Blade, const FVector& Prev, const FVector& Feet, FBSHeroCombat& Combat, IBSHeroWorld& World);
	FMark* FindMark(uint64 TargetId);
	void AddMarks(uint64 TargetId, int32 Count, IBSHeroWorld& World);
	/** Arrache les marques ; renvoie les dégâts à ajouter au coup. */
	float Rip(uint64 TargetId, bool bReduceCooldown, FBSHeroCombat& Combat, IBSHeroWorld& World);
	FBSFantassinEventData& Emit(EBSFantassinEvent Type, const FVector& At);

	FBSFantassinConfig Config;
	FBSUltimateGauge Gauge;
	TArray<FBSBlade> Blades;
	TArray<FMark> Marks;
	TArray<FBSFantassinEventData> Events;
	/** Touches partagées par les lames du Ressac : leur convergence ne multiplie pas les dégâts. */
	TSet<uint64> ConvergenceHits;
	int32 NextBladeId = 1;
	int32 CooldownTicks = 0;
	/** Réduction de recharge encore permise pour ce lancer ; négatif = sans plafond. */
	float CutBudget = -1.f;
	bool bManualRecall = false;
	int32 UltWindupTicks = -1;
	int32 BurstGainLockTicks = 0;
	/** Ticks avant qu'une lame de la Tempête puisse refaire un arrêt sur image. */
	int32 StormHitstopTicks = 0;
};
