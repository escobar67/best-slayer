#pragma once

#include "CoreMinimal.h"
#include "Subsystems/WorldSubsystem.h"
#include "Waves/BSWaveDirector.h"
#include "BSMatchFeed.generated.h"

class ABSBossBase;

DECLARE_MULTICAST_DELEGATE_TwoParams(FBSMatchFeedPhase, EBSMatchPhase /*Phase*/, int32 /*Vague*/);
DECLARE_MULTICAST_DELEGATE_OneParam(FBSMatchFeedBoss, ABSBossBase* /*Boss*/);
DECLARE_MULTICAST_DELEGATE(FBSMatchFeedHero);

/**
 * État de la partie en cours, commun à tous les directeurs (ABSWaveDirector, ABSMatchDirector) : le directeur publie, ce
 * qui accompagne la partie (musique, sons, pilote de contrôle) lit ici, sans connaître le directeur. Aucune règle.
 *
 * Côté directeur : UBSMatchFeed::Of(this), puis SetPhase à chaque changement de moment, SetCounts à chaque pas,
 * NotifyBoss à l'arrivée d'un boss, NotifyHeroReturn quand le héros revient en jeu.
 */
UCLASS()
class BESTSLAYER_API UBSMatchFeed : public UWorldSubsystem
{
	GENERATED_BODY()

public:
	/** Le flux du monde de Context ; nul hors d'une partie. */
	static UBSMatchFeed* Of(const UObject* Context);

	/** Moment et vague ; prévient les abonnés seulement si l'un des deux change. */
	void SetPhase(EBSMatchPhase NewPhase, int32 NewWave);
	/** Ennemis en vie, dernière vague, temps avant la suite (s, −1 : aucun). */
	void SetCounts(int32 NewAlive, int32 NewFinalWave, float NewCountdown);
	void NotifyBoss(ABSBossBase* Boss);
	/** Part de vie du héros local (0 à 1) et à terre ou non, à chaque pas ; quel que soit le héros joué. */
	void SetHero(float NewLife, bool bNewDown);
	void NotifyHeroReturn();

	/** Faux tant qu'aucun directeur n'a publié (accueil, hub). */
	bool IsLive() const { return bLive; }
	bool IsOver() const { return bLive && (Phase == EBSMatchPhase::Victory || Phase == EBSMatchPhase::Defeat); }
	EBSMatchPhase GetPhase() const { return Phase; }
	int32 GetWave() const { return Wave; }
	int32 GetFinalWave() const { return FinalWave; }
	int32 GetAlive() const { return Alive; }
	float GetCountdown() const { return Countdown; }
	/** Faux tant que le directeur ne publie pas le héros : la vie se lit alors sur le combat du Fantassin. */
	bool HasHero() const { return bHasHero; }
	float GetHeroLife() const { return HeroLife; }

	FBSMatchFeedPhase OnPhase;
	FBSMatchFeedBoss OnBoss;
	/** Le héros tombe à terre (une fois par chute), puis revient en jeu. */
	FBSMatchFeedHero OnHeroDown;
	FBSMatchFeedHero OnHeroReturn;

private:
	bool bLive = false;
	EBSMatchPhase Phase = EBSMatchPhase::Prep;
	int32 Wave = 0;
	int32 FinalWave = 0;
	int32 Alive = 0;
	float Countdown = -1.f;
	bool bHasHero = false;
	bool bHeroDown = false;
	float HeroLife = 1.f;
};
