#pragma once

#include "CoreMinimal.h"

/**
 * Ce qu'un héros est en train de faire, vu par les règles d'un combat entre héros (PvP). Chaque kit le décrit
 * (DescribeDuel) sans rien décider : les protections d'un duel ne sont pas celles du solo (`hero_hurt.gd >
 * invulnerable_to_heroes`), et c'est le mode de jeu qui les juge. Ticks de 60 Hz.
 */
struct BESTSLAYER_API FBSHeroDuelState
{
	bool bDead = false;
	/** Âge du dash en cours ; négatif : pas de dash. */
	int32 DashAgeTicks = -1;
	/** Attaque qui prolonge le dash (percée). */
	bool bDashStrike = false;
	/** Premiers ticks invulnérables d'un Estoc chargé armé. */
	bool bLungeGuard = false;
	/** Temps écoulé de la préparation d'ultime ; négatif : aucune. */
	int32 UltElapsedTicks = -1;
	float UltWindupS = 0.f;
	float UltInvulnS = 0.f;
	/** Une attaque, une compétence ou un ultime est parti : la protection d'une réapparition tombe. */
	bool bActing = false;
	/** Le kit ignorerait un coup de monstre à cet instant. */
	bool bSoloInvulnerable = false;
	/** Même chose par un geste du joueur (dash, percée, ultime), sans compter la protection d'après-coup. */
	bool bDodging = false;
	/** Prochain coup renforcé par une esquive lue. */
	bool bEmpowered = false;
	/** Garde levée (Brèche) ; elle n'est pas comptée dans IncomingMult. */
	bool bGuarding = false;
	/** Multiplicateur des dégâts subis (mutateurs, coup bloqué de face), hors garde. */
	float IncomingMult = 1.f;
	float Armor = 0.f;
	/** Étourdissement ordinaire d'un coup reçu. */
	int32 HurtStaggerTicks = 0;
};
