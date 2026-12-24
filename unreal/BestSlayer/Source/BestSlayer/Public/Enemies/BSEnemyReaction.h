#pragma once

#include "CoreMinimal.h"

/**
 * Ce qu'un ennemi fait d'un coup reçu, en logique pure : sursaut (petits corps), jauge de rupture (Tank, Élites) et poussée.
 * Réglages : enemies.json > ai > hit_reaction et poise (fichier reglages/). Sans ces clés, rien ne change.
 * Vitesses en m/s, durées en s.
 */

/** enemies.json > ai > hit_reaction. */
struct BESTSLAYER_API FBSHitReactionTuning
{
	/** Durée du sursaut : coup léger, coup final. Zéro : pas de sursaut. */
	float LightS = 0.f;
	float HeavyS = 0.f;
	/**
	 * Étiquettes des coups finaux (hit_reaction.heavy_tags) : fin d'enchaînement, coup chargé, plongée, ultime. C'est le rang du
	 * coup qui compte, pas le recul du héros : ceux de Brèche poussent tous fort.
	 */
	TArray<FName> HeavyTags;
	/** Recul brut d'un coup final sans étiquette (explosion, allié), et recul sous lequel un coup ne fait pas sursauter (brûlures). */
	float HeavyKnockback = 5.f;
	float MinKnockback = 0.5f;
	/** Résistance gagnée par sursaut (0 à 1), perdue par seconde. À Steady, il tient bon jusqu'à redescendre à Release. */
	float GainLight = 0.f;
	float GainHeavy = 0.f;
	float DecayPerS = 0.5f;
	float Steady = 0.8f;
	float Release = 0.3f;
	/** Un coup final coupe la préparation d'un petit corps, tant qu'il n'a pas pris le pli. */
	bool bHeavyInterrupts = false;
	/** Un petit coup n'efface plus une grande poussée. */
	bool bStrongestPush = false;

	template <typename FGetter>
	static FBSHitReactionTuning FromData(FGetter&& Get)
	{
		FBSHitReactionTuning T;
		T.LightS = Get(TEXT("hit_reaction.light_s"), 0.f);
		T.HeavyS = Get(TEXT("hit_reaction.heavy_s"), 0.f);
		T.HeavyKnockback = Get(TEXT("hit_reaction.heavy_knockback"), 5.f);
		T.MinKnockback = Get(TEXT("hit_reaction.min_knockback"), 0.5f);
		T.GainLight = Get(TEXT("hit_reaction.resist_light"), 0.f);
		T.GainHeavy = Get(TEXT("hit_reaction.resist_heavy"), 0.f);
		T.DecayPerS = Get(TEXT("hit_reaction.resist_decay_per_s"), 0.5f);
		T.Steady = Get(TEXT("hit_reaction.steady_at"), 0.8f);
		T.Release = Get(TEXT("hit_reaction.steady_until"), 0.3f);
		T.bHeavyInterrupts = Get(TEXT("hit_reaction.heavy_interrupts"), 0.f) > 0.f;
		T.bStrongestPush = Get(TEXT("hit_reaction.strongest_push_wins"), 0.f) > 0.f;
		return T;
	}
	bool IsOn() const { return LightS > 0.f || HeavyS > 0.f; }
	/** Coup final ? Tag vide : le recul tranche. */
	bool IsFinal(FName Tag, float Knockback) const
	{
		return Tag.IsNone() || HeavyTags.Num() == 0 ? Knockback >= HeavyKnockback : HeavyTags.Contains(Tag);
	}
};

/** Sursaut d'un petit corps : il ne marche plus et ne lance rien. Chaque sursaut l'endurcit, l'enchaînement infini n'existe pas. */
class BESTSLAYER_API FBSFlinch
{
public:
	/** Un coup de recul brut Knockback arrive (bFinal : IsFinal) ; renvoie la durée du sursaut (0 : il tient bon). */
	float Take(const FBSHitReactionTuning& T, float Knockback, bool bFinal);
	void Step(const FBSHitReactionTuning& T, float Dt);
	void Clear() { Left = 0.f; }

	bool IsFlinching() const { return Left > 0.f; }
	/** Il a pris le pli : plus aucun sursaut avant qu'on le laisse souffler. */
	bool IsSteady() const { return bSteady; }
	float GetLeft() const { return Left; }
	float GetResist() const { return Resist; }

private:
	float Left = 0.f;
	float Resist = 0.f;
	bool bSteady = false;
};

/** enemies.json > ai > poise, et types > <id> > poise > max. */
struct BESTSLAYER_API FBSPoiseTuning
{
	/** Contenance ; 0 : pas de jauge. */
	float Max = 0.f;
	/** Usure d'un coup : HitCost + recul brut × PerKnockback ; × GuardedShare si le bouclier l'arrête. */
	float HitCost = 4.f;
	float PerKnockback = 3.f;
	/** Bornes de cette usure : au plus LightMax pour un coup courant, entre FinalMin et FinalMax pour un coup final. */
	float LightMax = 16.f;
	float FinalMin = 40.f;
	float FinalMax = 46.f;
	float MinKnockback = 0.5f;
	float GuardedShare = 0.5f;
	/** Sans coup pendant RegenDelay s, elle se reforme en RegenS s. */
	float RegenDelay = 2.5f;
	float RegenS = 3.f;
	/** Rompu : étourdi BreakS s, puis LockS s sans usure. */
	float BreakS = 1.4f;
	float LockS = 3.f;

	/** TypeMax : contenance du type ; une Élite a la sienne, au moins celle du type. */
	template <typename FGetter>
	static FBSPoiseTuning FromData(FGetter&& Get, float TypeMax, bool bElite)
	{
		FBSPoiseTuning T;
		T.Max = bElite ? FMath::Max(TypeMax, Get(TEXT("poise.elite_max"), 0.f)) : TypeMax;
		T.HitCost = Get(TEXT("poise.hit_cost"), 4.f);
		T.PerKnockback = Get(TEXT("poise.per_knockback"), 3.f);
		T.LightMax = Get(TEXT("poise.light_max"), 16.f);
		T.FinalMin = Get(TEXT("poise.final_min"), 40.f);
		T.FinalMax = Get(TEXT("poise.final_max"), 46.f);
		T.MinKnockback = Get(TEXT("hit_reaction.min_knockback"), 0.5f);
		T.GuardedShare = Get(TEXT("poise.guarded_share"), 0.5f);
		T.RegenDelay = Get(TEXT("poise.regen_delay_s"), 2.5f);
		T.RegenS = FMath::Max(Get(TEXT("poise.regen_s"), 3.f), 0.05f);
		T.BreakS = bElite ? Get(TEXT("poise.elite_break_s"), 1.1f) : Get(TEXT("poise.break_s"), 1.4f);
		T.LockS = Get(TEXT("poise.lock_s"), 3.f);
		return T;
	}
};

/** Jauge de rupture : quatre plaques qui sautent une à une. À la dernière, il s'ouvre. */
class BESTSLAYER_API FBSPoise
{
public:
	static constexpr int32 Plates = 4;

	void Begin(const FBSPoiseTuning& T);
	bool IsOn() const { return Tuning.Max > 0.f; }
	/** Un coup l'use ; vrai s'il vient de rompre. */
	bool Take(float Knockback, bool bFinal, bool bGuarded);
	void Step(float Dt);
	/** Part restante, 0 à 1. */
	float Share() const { return IsOn() ? FMath::Clamp(Left / Tuning.Max, 0.f, 1.f) : 1.f; }
	/** Plaques tombées : 0 (intact) à 4 (rompu). */
	int32 LostPlates() const;
	float GetBreakS() const { return Tuning.BreakS; }

private:
	FBSPoiseTuning Tuning;
	float Left = 0.f;
	float Quiet = 0.f;
	float Lock = 0.f;
};

namespace BSEnemyRules
{
	/** Vrai si une poussée Fresh (cm/s) remplace celle en cours : la plus forte gagne ; bStrongest faux : la dernière. */
	BESTSLAYER_API bool PushWins(const FVector& Current, const FVector& Fresh, bool bStrongest);

	/** Sens de la marche par rapport au regard. L'ordre est celui de l'état exposé à l'animation. */
	enum class EGait : uint8 { Still, Forward, Back, Left, Right, TurnLeft, TurnRight };

	/**
	 * Marche d'un corps (cm/s, degrés/s). Was : résultat précédent, gardé près des frontières pour ne pas clignoter.
	 * Au repos, un pivot franc se voit aussi.
	 */
	BESTSLAYER_API EGait GaitOf(const FVector& Velocity, const FVector& Forward, float YawRateDeg, EGait Was);
}
