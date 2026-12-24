#pragma once

#include "CoreMinimal.h"
#include "Hero/Common/BSHeroDuelState.h"
#include "Hero/Common/BSHeroHurtHooks.h"
#include "PvP/BSPvpConfig.h"

/**
 * Protections d'un héros face aux autres héros (portage de `hero_hurt.gd > invulnerable_to_heroes`, GDD multijoueur-pvp D3,
 * F-P6, F-P7, P-Réapparition). Elles remplacent celles du solo : pas d'invulnérabilité après un coup, dash protégé quelques
 * ticks, percée vulnérable, ultime borné, retour au jeu protégé jusqu'à la première attaque. Horloge en ticks de 60 Hz.
 * Exemple : dash de 9 ticks → Blocks vrai du tick 0 au tick 5, faux ensuite.
 */
class BESTSLAYER_API FBSPvpDuelGuard
{
public:
	static constexpr int32 Tps = 60;

	/** Retour au jeu : protégé `spawn_invuln_s`, plus aucune blessure. */
	void Respawn(int32 Tick, const FBSPvpCombatConfig& Cfg);
	/** À chaque pas : fin d'ultime, protection rompue. Vrai si le héros vient de rompre sa protection en attaquant. */
	bool Watch(const FBSHeroDuelState& State, int32 Tick, const FBSPvpCombatConfig& Cfg);
	/** Vrai si un héros adverse ne peut pas le toucher à ce tick. */
	bool Blocks(const FBSHeroDuelState& State, int32 Tick, const FBSPvpCombatConfig& Cfg) const;
	/** Un coup de héros l'a blessé : soins réduits pendant `heal_wound_time_s`. */
	void Struck(int32 Tick, const FBSPvpCombatConfig& Cfg);
	/** Sauvé d'un coup mortel (Second souffle) : protégé `last_breath_invuln_s`. */
	void Spared(int32 Tick, const FBSPvpCombatConfig& Cfg);
	/** Part des soins reçus à ce tick. */
	float HealShare(int32 Tick, const FBSPvpCombatConfig& Cfg) const;

private:
	int32 SafeUntil = 0;
	int32 WoundUntil = 0;
	/** Fin de la protection de réapparition que la première attaque rompt ; 0 : aucune. */
	int32 SpawnUntil = 0;
	bool bWasCasting = false;
};

/**
 * Relève ce qu'un coup de héros prend vraiment, une fois les boucliers d'objets passés (`hero_hurt.gd > on_damage` : la jauge
 * d'ultime de la victime ne compte que cela). Branché le temps d'un seul coup, après tous les autres modificateurs ; ne change rien.
 */
class BESTSLAYER_API FBSPvpHurtMeter : public IBSHeroHurtHook
{
public:
	static constexpr int32 Order = 1000;

	/** Seul le premier coup vu compte : une riposte imbriquée a son propre relevé. */
	virtual float ModifyHeroHurt(const FBSHeroHurtView& Hurt) override
	{
		if (!bSeen) { Passed = Hurt.Damage; }
		bSeen = true;
		return Hurt.Damage;
	}
	/** Dégâts passés ; Whole si le kit a remis le coup à la fin de son pas : il n'a encore rien montré. */
	float Taken(float Whole) const { return bSeen ? Passed : Whole; }

private:
	float Passed = 0.f;
	bool bSeen = false;
};

/**
 * Auteur d'une mise à terre (`debordement_director.gd > _on_killed`) : seul le coup de héros qui a pris les derniers PV
 * compte. Un monstre qui achève un héros déjà blessé par l'adversaire ne lui rapporte rien.
 */
struct BESTSLAYER_API FBSPvpKoCredit
{
	/** Emplacement de l'auteur ; 0 : personne. */
	int32 Slot = 0;

	/** Un coup du héros FoeSlot vient d'être subi. */
	void Struck(int32 FoeSlot, float Before, float After) { Slot = Before > 0.f && After <= 0.f ? FoeSlot : 0; }
	/** Nouvelle vie. */
	void Forget() { Slot = 0; }
};
