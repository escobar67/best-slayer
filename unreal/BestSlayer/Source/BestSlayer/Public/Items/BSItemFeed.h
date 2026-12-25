#pragma once

#include "CoreMinimal.h"
#include "Items/BSItemEffects.h"

/** Ce que chaque héros compte comme attaque pour les effets d'objets (`hero_attack.gd`, `hero_rush.gd`, `breche_kit.gd`). */
struct BESTSLAYER_API FBSItemFeedRules
{
	/** Coups de mêlée : toutes les touches d'une image font un seul appel. */
	TArray<FString> Grouped;
	/** Tirs : un appel par touche. */
	TArray<FString> Each;
	/** Ruées qui ne chargent pas le Gant de Surcharge (`start_lunge`). */
	TArray<FString> Rush;
	/** Brèche : tout coup compte comme un tir, sauf ces étiquettes de compétence et d'ultime. */
	TArray<FString> Excluded;
	bool bEachByDefault = false;

	/** Règles du héros (fantassin, severe, demain_9, breche) ; un héros inconnu ne compte aucune attaque. */
	static FBSItemFeedRules ForHero(const FString& HeroId);
};

/** État du héros à la fin de l'image (m, s). */
struct BESTSLAYER_API FBSItemFeedFrame
{
	FVector Feet = FVector(0, 0, 0);
	/** Axe de l'attaque en cours, à plat. */
	FVector AttackDir = FVector(1, 0, 0);
	bool bDashing = false;
	/** Percée ou Élan : un dash qui y passe n'a pas de fin de dash. */
	bool bLunging = false;
	bool bDead = false;
	/** Recharge restante de la compétence (s) ; 0 si le héros n'en a pas. */
	float SkillLeft = 0.f;
};

/**
 * Traduit la vie d'un héros en appels de FBSItemEffects : coups, finisher, compétence, dash, éliminations. Le composant
 * note les coups pendant le tick du kit, puis appelle Advance une fois par image : un effet ne frappe donc jamais au
 * milieu d'un tick de combat. Les coups des effets eux-mêmes, notés pendant Advance, attendent l'image suivante.
 */
class BESTSLAYER_API FBSItemFeed
{
public:
	/** InEffects doit vivre plus longtemps que l'objet. */
	FBSItemFeed(FBSItemEffects& InEffects, const FBSItemFeedRules& InRules) : Effects(&InEffects), Rules(InRules) {}

	/** Un coup du héros ou d'un effet a porté. Feet = pieds de la cible au moment du coup ; Blow = FBSKitHit::Blow. */
	void NoteHit(uint64 TargetId, const FVector& Feet, const FString& Tag, int32 Final, bool bKilled, int32 Blow = 0);
	/** Mort annoncée après son coup, déjà noté (copie d'un ennemi, tué chez l'hôte) : seuls les effets à l'élimination partent. */
	void NoteKill(uint64 TargetId, const FVector& Feet, const FString& Tag);
	/** Première frappe du finisher. bAddToHits : mêlée, les ennemis soufflés comptent avec ceux du coup. */
	void NoteFinisher(const FVector& Center, bool bAddToHits);
	/** Compétence relancée sans nouvelle recharge (rappel de l'ancre de Demain-9). */
	void NoteSkillRecast() { bRecast = true; }
	void Advance(const FBSItemFeedFrame& Frame);

private:
	struct FNote
	{
		uint64 Id = 0;
		FVector Feet = FVector(0, 0, 0);
		FString Tag;
		int32 Final = 0;
		bool bKilled = false;
		int32 Blow = 0;
	};
	struct FBlast
	{
		FVector Center = FVector(0, 0, 0);
		bool bAddToHits = false;
	};

	void RunAttacks(const TArray<FNote>& Hits, const TArray<FBlast>& Blasts, const FBSItemFeedFrame& Frame);

	FBSItemEffects* Effects;
	FBSItemFeedRules Rules;
	TArray<FNote> Notes;
	TArray<FNote> Kills;
	TArray<FBlast> Finishers;
	bool bRecast = false;
	bool bStarted = false;
	bool bWasDashing = false;
	FVector DashFrom = FVector(0, 0, 0);
	FVector LastFeet = FVector(0, 0, 0);
	float LastSkillLeft = 0.f;
};

/** Recharge du dash. */
namespace BSItemFeedRules
{
	/**
	 * Ticks restants après une coupe de CutS secondes : jamais prêt avant la durée du dash + ExtraS, comptées depuis son
	 * départ il y a AgeTicks (`hero_rush.gd > floor_left`). Une coupe n'allonge jamais la recharge.
	 */
	BESTSLAYER_API int32 DashTicksAfterCut(int32 LeftTicks, float CutS, int32 DurationTicks, float ExtraS, int32 AgeTicks);
}
