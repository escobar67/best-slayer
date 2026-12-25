#pragma once

#include "CoreMinimal.h"
#include "Subsystems/WorldSubsystem.h"
#include "Match/BSTeamDeeds.h"
#include "Waves/BSWaveDirector.h"
#include "BSMatchFeed.generated.h"

class ABSBossBase;

/** Faits de la partie pour la pause et l'écran de fin, quel que soit le héros. Négatif : inconnu, rien ne s'affiche. */
struct BESTSLAYER_API FBSMatchFeedRun
{
	FString HeroId;
	/** Nom affiché du boss final, et motif d'une défaite déjà écrit pour le joueur. */
	FString BossName;
	FString Cause;
	FString MapId;
	float Health = 0.f;
	float MaxHealth = 0.f;
	int32 Level = 0;
	int64 Gold = -1;
	int64 Taken = -1;
	/** Défaite face à un boss : lequel (« grand_recycleur »), et la vie qui lui restait en % (0 : aucun boss debout). */
	FString BossId;
	int32 BossLeft = 0;
};

/** Tension d'une partie à deux équipes, pour la musique (« audio.json > music > pvp »). */
struct BESTSLAYER_API FBSMatchFeedDuel
{
	/** Pression de sa moitié et de celle d'en face, de 0 à 1. */
	float Mine = 0.f;
	float Theirs = 0.f;
	bool bBreachOpen = false;
	bool bSudden = false;
	/** Partie finie : musique de fin, boss figé muet. bDraw : égalité. */
	bool bOver = false;
	bool bWon = false;
	bool bDraw = false;
};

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
	/** Faits de la partie, quand le directeur les connaît (la partie complète). */
	void SetRun(const FBSMatchFeedRun& NewRun) { Run = NewRun; bHasRun = true; }
	/** Partie en ligne : ce que chaque équipier a fait. Vide en solo. */
	void SetTeam(const TArray<FBSTeamMate>& NewTeam) { Team = NewTeam; }
	const TArray<FBSTeamMate>& GetTeam() const { return Team; }
	/** Dégâts infligés par le joueur, par étiquette de coup (hud.json > end_recap). */
	void NoteDealt(const FString& Tag, int32 Damage);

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

	/** Partie à deux équipes : à chaque pas. Sans cet appel, la musique suit les vagues comme en solo. */
	void SetDuel(const FBSMatchFeedDuel& NewDuel) { Duel = NewDuel; bHasDuel = true; }
	bool HasDuel() const { return bHasDuel; }
	const FBSMatchFeedDuel& GetDuel() const { return Duel; }

	bool HasRun() const { return bHasRun; }
	const FBSMatchFeedRun& GetRun() const { return Run; }
	const TMap<FString, int64>& GetDealt() const { return Dealt; }

	/**
	 * Les menus du jeu (accueil, pause, écran de fin) tiennent la partie : le mode de jeu ne montre pas les siens. Posé par
	 * UBSMenuSubsystem avant le lancement du mode de jeu ; faux tant que les menus sont éteints.
	 */
	bool bMenusInCharge = false;

	/** Thème de l'écran ouvert avant la partie (« pvp_lobby ») ; vide ou sans fichier : celui de l'accueil. */
	FString MenuTheme;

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
	bool bHasDuel = false;
	FBSMatchFeedDuel Duel;
	bool bHasRun = false;
	TArray<FBSTeamMate> Team;
	FBSMatchFeedRun Run;
	TMap<FString, int64> Dealt;
};
