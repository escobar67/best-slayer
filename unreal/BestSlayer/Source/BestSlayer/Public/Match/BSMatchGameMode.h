#pragma once

#include "Arena/BSArenaStage.h"
#include "CoreMinimal.h"
#include "GameFramework/GameModeBase.h"
#include "BSMatchGameMode.generated.h"

class ABSMatchDirector;

/**
 * Mode de jeu d'une partie complète : héros et boss au choix, vagues, événements, Faille, progression. Il vit à côté de
 * ABSGameMode (partie courte), qui ne change pas. L'arène vient de BSArenaStage : celle demandée (BSMap), sinon celle de la
 * carte ouverte, sinon la Fonderie. Pour le lancer :
 *   L_Fonderie?game=/Script/BestSlayer.BSMatchGameMode -BSHero=severe -BSBoss=crapaud -BSMode=complete -BSSeed=12
 * Héros : fantassin, severe, demain_9, breche. Boss final : contremaitre, crapaud, recycleur, astrarique (sinon celui du mode).
 * Sans -BSHero, le menu de départ propose les héros et les boss.
 * Mode : tranche ou complete. Aussi : -BSMap=radome, -BSDifficulty=normal. Tout est accepté dans l'adresse (?BSHero=severe).
 * -BSEpreuves=t_face_cachee,t_derniers_mots ajoute des épreuves du Banc d'épreuve au tirage.
 * -BSMutators=double_boss,nuit_neon impose les mutateurs de la partie (off : aucun) ; sinon la graine les tire au sort.
 * Avec -BSAutoPlay, ABSMatchPilot joue la partie, prend les captures et écrit le rapport.
 */
UCLASS()
class BESTSLAYER_API ABSMatchGameMode : public AGameModeBase
{
	GENERATED_BODY()

public:
	ABSMatchGameMode();

	virtual void InitGame(const FString& MapName, const FString& Options, FString& ErrorMessage) override;
	virtual UClass* GetDefaultPawnClassForController_Implementation(AController* InController) override;
	virtual void StartPlay() override;

	UFUNCTION(BlueprintPure, Category = "Best Slayer|Partie") ABSMatchDirector* GetDirector() const { return Director; }
	const FString& GetHeroId() const { return HeroId; }
	const FString& GetBossId() const { return BossId; }
	/** Aucun héros demandé en ligne de commande ni dans l'adresse : le menu de départ s'ouvre. */
	bool WantsMenu() const { return bMenu && !MenusInCharge(this); }
	/** Recharge la carte sur le menu de départ, avec le héros et le boss en cours présélectionnés. */
	void BackToMenu();
	/** Choix du menu, pour la prochaine relance. */
	void Choose(const FString& Hero, const FString& Boss, const FString& Arena);
	/** Arène en place, posée par BSArenaStage. */
	const FString& GetArenaId() const { return Stage.MapId; }
	/** Les menus du jeu tiennent la partie (UBSMatchFeed::bMenusInCharge) : ni menu de départ, ni pause, ni écran de fin ici. */
	static bool MenusInCharge(const UObject* Context);
	/** Recharge la carte avec les choix en cours. */
	UFUNCTION(BlueprintCallable, Category = "Best Slayer|Partie") void BSMatchRestart();

protected:
	/** Graine de la partie, lue dans l'adresse ; celle de la sauvegarde pour une partie reprise. */
	int32 GetMatchSeed() const { return MatchSeed; }

private:
	/** Choix lu dans l'adresse de la carte, sinon dans la ligne de commande. */
	static FString ReadChoice(const FString& Options, const TCHAR* Key);
	UPROPERTY(Transient) TObjectPtr<ABSMatchDirector> Director;
	void Reload(bool bToMenu);
	/** Pose le héros du joueur au départ de l'arène, regard compris. */
	void SeatHero();
	bool bMenu = true;
	FString HeroId = TEXT("severe");
	FString BossId;
	FString MatchMode;
	FString Difficulty;
	/** Mutateurs imposés (essai) ; vide : tirage de la partie. */
	FString Mutators;
	FString Epreuves;
	/** Partie en équipe (option BSTeam de l'adresse, posée par le réseau). */
	bool bTeamPlay = false;
	/** Arène demandée, puis choix du menu ; vide : celle de la carte. */
	FString WantedArena;
	FBSArenaStage Stage;
	/** Héros donné dans l'adresse : les menus du jeu ont déjà choisi. */
	bool bHeroInAddress = false;
	/** L'accueil reprend une partie suspendue (BSMenuTravel::ResumeOptions). */
	bool bResume = false;
	int32 MatchSeed = 0;
	/** Graine demandée (et non tirée au sort) : une relance rejoue la même partie. */
	bool bSeedAsked = false;
};
