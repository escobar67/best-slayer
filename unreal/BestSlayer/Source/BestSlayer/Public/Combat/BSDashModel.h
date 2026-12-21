#pragma once

#include "CoreMinimal.h"

/**
 * Dash du héros (GDD Contrôleur du héros, règle 3 et F4), porté de `src/gameplay/player/hero_dash.gd`.
 * Machine d'états en ticks de 60 Hz, sans Timer : testable seule.
 *
 * | État     | Entrée                                        | Sortie                     |
 * |----------|-----------------------------------------------|----------------------------|
 * | Prêt     | recharge à 0 et (au sol ou dash aérien dispo) | → Dash (`TryStart`)        |
 * | Dash     | `DurationTicks` ticks, invulnérable           | → Recharge (fin des ticks) |
 * | Recharge | démarre AU DÉBUT du dash                      | → Prêt (recharge à 0)      |
 */
class BESTSLAYER_API FBSDashModel
{
public:
	static constexpr float TicksPerSecond = 60.f;

	/** Vitesse (m/s), `hero_controller.json > dash > speed`. */
	float Speed = 0.f;
	int32 DurationTicks = 0;
	/** Recharge propre au héros (s), `heroes/<id>.json > stats > dash_cooldown`. */
	float CooldownSeconds = 0.f;
	float CooldownMultFloor = 0.f;
	/** Plancher : la recharge dure au moins le dash + ces secondes. */
	float CooldownMinExtraSeconds = 0.f;
	int32 AirDashes = 0;

	/** Direction à plat (lacet Unreal, Z en haut). */
	FVector Direction = FVector(1, 0, 0);
	int32 TicksLeft = 0;
	int32 CooldownTicksLeft = 0;
	int32 CooldownTicksTotal = 1;
	int32 AirDashesUsed = 0;

	bool IsDashing() const { return TicksLeft > 0; }
	/** F4 : recharge en ticks = recharge × max(mult, plancher), jamais sous durée + extra. */
	int32 CooldownTicksFor(float CooldownMult) const;
	bool CanStart(bool bGrounded, bool bStaggered) const;
	/** Démarre le dash si possible ; la recharge démarre tout de suite (F4). */
	bool TryStart(const FVector& Dir, bool bGrounded, bool bStaggered, float CooldownMult);
	/** Avance d'un tick ; vrai si le dash vient de se terminer. */
	bool Tick();
	/** Fin anticipée (attaque en dash, saut) : la recharge continue. */
	void Stop() { TicksLeft = 0; }
	void OnFloorContact() { AirDashesUsed = 0; }
	/** Vitesse imposée (m/s), horizontale. */
	FVector DashVelocity() const { return Direction * Speed; }
	/** Distance d'un dash complet (m). */
	float Distance() const { return Speed * DurationTicks / TicksPerSecond; }
	/** Ratio 0..1 de recharge restante, pour le HUD. */
	float CooldownRatio() const;
	void Reset();
};
