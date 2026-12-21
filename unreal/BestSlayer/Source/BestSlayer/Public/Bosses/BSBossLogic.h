#pragma once

#include "CoreMinimal.h"
#include "Data/BSGameDataTypes.h"

/**
 * Logique pure des boss (GDD design/gdd/boss-scriptes.md), reprise du jeu Godot :
 * boss_rules.gd, boss_phases.gd, boss_attack_selector.gd, boss_stagger.gd. En ticks de 60 Hz (ADR-0006).
 */
namespace BSBossRules
{
	constexpr int32 TicksPerSecond = 60;

	/** Durée (s) → ticks entiers, jamais négatif. */
	BESTSLAYER_API int32 ToTicks(float Seconds);
	/** R3 : préparation en ticks, jamais sous le télégraphe minimal. */
	BESTSLAYER_API int32 TelegraphTicks(float WindupS, float MinTelegraphS);
	/** R5 : récupération plus courte à chaque phase (× mult^(phase − 1)). */
	BESTSLAYER_API int32 RecoverTicks(float RecoverS, int32 Phase, float PhaseRecoverMult);
	/** Dégâts d'une attaque : base × boss × créneau × rage. */
	BESTSLAYER_API float ScaledDamage(float Base, float BossMult, float SlotMult, float Rage);
	/** Onde de choc à sauter : touche un héros au sol dans la bande [rayon ± demi-largeur]. */
	BESTSLAYER_API bool RingHits(float FlatDist, float Radius, float HalfWidth, float HeroHeight, float JumpHeight);
}

/**
 * Phases par seuils de PV (R5). Pas de saut de phase : un coup s'arrête au prochain seuil.
 * Seuil atteint pendant l'Étourdi : changement différé (Pending) ; les dégâts passent alors jusqu'au seuil suivant,
 * ou s'arrêtent à 1 PV avant la dernière phase (le boss ne meurt pas sans avoir joué sa phase).
 */
struct BESTSLAYER_API FBSBossPhases
{
	TArray<float> Thresholds;
	int32 Phase = 1;
	bool bPending = false;
	static constexpr float MinPendingHP = 1.f;

	FBSBossPhases() = default;
	explicit FBSBossPhases(const TArray<float>& InThresholds) : Thresholds(InThresholds) {}

	int32 PhaseCount() const { return Thresholds.Num() + 1; }
	/** PV du prochain seuil, ou −1 en dernière phase. */
	float NextThresholdHP(float MaxHealth) const;
	/** Dégâts réellement retirés (plafonnés au prochain seuil). */
	float ClampDamage(float Health, float MaxHealth, float Damage) const;
	/** Vrai si les PV sont au prochain seuil ou dessous. */
	bool Reached(float Health, float MaxHealth) const;
	/** Passe à la phase suivante ; renvoie son numéro. */
	int32 Advance();
};

/**
 * Sélection pondérée des attaques (R4, F3). Prête si : phase dans [min, max], recharge écoulée, distance dans
 * [min_range, max_range], pas MaxRepeats fois de suite. Poids × RepeatWeightMult si c'était la dernière.
 * Ids triés : l'ordre des données ne change pas le tirage.
 */
class BESTSLAYER_API FBSBossAttackSelector
{
public:
	FBSBossAttackSelector() = default;
	FBSBossAttackSelector(const TMap<FName, FBSBossAttackData>& InAttacks, float InRepeatWeightMult, int32 InMaxRepeats);

	/** Avance les recharges d'un tick. */
	void Tick();
	/** Attaques prêtes (triées) pour cette phase et cette distance (m). */
	TArray<FName> ReadyAttacks(int32 Phase, float DistM) const;
	float WeightOf(FName Id) const;
	/** Tire une attaque prête et l'enregistre ; NAME_None si aucune n'est prête (pas de tirage consommé). */
	FName Choose(FRandomStream& Rng, int32 Phase, float DistM);
	/** Enregistre une attaque lancée hors tirage (enchaînement scripté). */
	void Record(FName Id);

	const TArray<FName>& GetHistory() const { return History; }
	int32 GetCooldownTicks(FName Id) const { const int32* C = Cooldowns.Find(Id); return C ? *C : 0; }

private:
	bool WouldExceedRepeats(FName Id) const;

	TMap<FName, FBSBossAttackData> Attacks;
	float RepeatWeightMult = 0.5f;
	int32 MaxRepeats = 2;
	TArray<FName> History;
	TMap<FName, int32> Cooldowns;
};

/**
 * Jauge de déséquilibre (R6, F2). Gains : normal, finisher, lame (dos), renvoi ; par étiquette des autres kits.
 * Pleine → Étourdi StunTicks, dégâts × DamageTakenMult, puis jauge à 0. Hors attaque (DecayDelay), elle baisse.
 */
class BESTSLAYER_API FBSBossStagger
{
public:
	FBSBossStagger() = default;
	FBSBossStagger(const FBSBossCommonData& Common, int32 Heroes, float PerExtraHero);

	static float ThresholdFor(float Base, float PerExtraHero, int32 Heroes);
	/** Vrai si l'impact vient du dos du boss (angle > AngleDeg avec son avant, au sol). */
	static bool IsBackHit(const FVector& BossForward, const FVector& BossPos, const FVector& Origin, float AngleDeg);

	float GainFor(FName Tag, bool bFromBack) const;
	bool IsStunned() const { return StunLeft > 0; }
	float TakenMult() const { return IsStunned() ? DamageTakenMult : 1.f; }
	/** Ajoute un coup ; vrai si la jauge vient de se remplir (début de l'Étourdi). */
	bool AddHit(FName Tag, bool bFromBack = false);
	/** Avance d'un tick ; vrai au tick où l'Étourdi se termine. */
	bool Tick(bool bAllowDecay = true);

	float GetValue() const { return Value; }
	float GetThreshold() const { return Threshold; }
	float GetBackAngleDeg() const { return BackAngleDeg; }

private:
	float Threshold = 100.f;
	float Value = 0.f;
	float DecayPerTick = 5.f / 60.f;
	int32 DecayDelayTicks = 60;
	int32 TicksSinceHit = 1 << 30;
	int32 StunTicks = 180;
	int32 StunLeft = 0;
	float DamageTakenMult = 1.25f;
	float BackAngleDeg = 120.f;
	TMap<FName, float> Gains;
	TMap<FName, float> TagGains;
};
