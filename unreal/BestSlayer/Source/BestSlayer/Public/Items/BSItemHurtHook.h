#pragma once

#include "CoreMinimal.h"
#include "Hero/Common/BSHeroHurtHooks.h"
#include "Items/BSItemEffects.h"

/**
 * Branche les effets d'objets sur les coups reçus d'un héros du roster (GDD Objets & raretés R16, ordre de
 * `hero_hurt.gd`) : Égide, Second souffle, puis épines, ondes et recharges.
 *
 * Exemple : Component->AddHurtHook(&Hook) (Order 0), et RemoveHurtHook(&Hook) avant de détruire Hook ou Effects.
 * L'hôte des effets traduit SurviveAtOneHealth(s) par SurviveLethalHit(1, s).
 */
class BESTSLAYER_API FBSItemHurtHook : public IBSHeroHurtHook
{
public:
	/** InEffects doit vivre plus longtemps que ce branchement. */
	explicit FBSItemHurtHook(FBSItemEffects& InEffects) : Effects(&InEffects) {}

	virtual float ModifyHeroHurt(const FBSHeroHurtView& Hurt) override { return Effects->Absorb(Hurt.Damage); }
	virtual bool PreventHeroDeath(const FBSHeroHurtView& Hurt) override { return !bToldDeaths && Effects->TrySecondWind(Hurt.Damage); }
	virtual void OnHeroHurt(const FBSHeroHurtView& Hurt) override
	{
		FBSItemHurt Out;
		Out.Lost = Hurt.Damage;
		Out.Base = Hurt.RawDamage;
		Out.HealthBefore = Hurt.HealthBefore;
		// Un tir ennemi n'a pas d'auteur dans Godot (`projectile.gd`) : la carapace ne pique que la mêlée
		Out.AttackerId = Hurt.bFromProjectile ? 0 : Hurt.SourceId;
		Out.bSoft = Hurt.bSoft;
		Effects->OnDamageTaken(Out);
	}

	/** Héros dont un autre poste tient la vie : la cape ne le sauve jamais d'elle-même (FBSItemEffects::Breathe). */
	bool bToldDeaths = false;

private:
	FBSItemEffects* Effects;
};
