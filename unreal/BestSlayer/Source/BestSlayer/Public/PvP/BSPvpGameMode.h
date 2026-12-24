#pragma once

#include "Arena/BSArenaStage.h"
#include "CoreMinimal.h"
#include "GameFramework/GameModeBase.h"
#include "PvP/BSPvpLobby.h"
#include "BSPvpGameMode.generated.h"

class ABSPvpDirector;
class ABSPvpHud;
class ABSPvpLobbyStage;

/**
 * Mode Débordement, jouable contre des bots (GDD multijoueur-pvp D2) : salon, partie et bilan dans la même carte.
 *
 * Lancement : L_Fonderie?game=/Script/BestSlayer.BSPvpGameMode. Options (adresse ou ligne de commande) :
 * BSPvpSeats=fantassin,breche,severe,demain_9 : sans salon (« random » accepté pour un bot) ; BSPvpLobby=… : salon rouvert sur
 * ces choix ; BSSeed=7 ; BSPvpClock=145 : horloge de départ (s). Avec -BSAutoPlay, un bot mène aussi le héros du joueur, le
 * résultat va au journal et le jeu se ferme.
 * BSPvpHumans=1,3 et BSPvpSlot=3 : emplacements tenus par des joueurs et celui d'ici ; posées par la partie en ligne, avec
 * les quatre BSPvpSeats (ABSNetPvpHostGameMode, ABSNetPvpGuestGameMode).
 */
UCLASS()
class BESTSLAYER_API ABSPvpGameMode : public AGameModeBase
{
	GENERATED_BODY()

public:
	ABSPvpGameMode();

	virtual void InitGame(const FString& MapName, const FString& Options, FString& ErrorMessage) override;
	virtual UClass* GetDefaultPawnClassForController_Implementation(AController* InController) override;
	virtual bool PlayerCanRestart_Implementation(APlayerController* Player) override;
	virtual void StartPlay() override;
	virtual void Tick(float DeltaSeconds) override;

	UFUNCTION(BlueprintPure, Category = "Best Slayer|PvP") ABSPvpDirector* GetDirector() const { return Director; }

protected:
	virtual void EndPlay(const EEndPlayReason::Type EndPlayReason) override;

	/** Directeur posé pour la partie. */
	virtual TSubclassOf<ABSPvpDirector> LeadClass() const;
	/** Le héros du joueur est conduit par ses touches, pas par la prédiction du réseau. */
	virtual bool DrivesHero() const { return true; }
	/** Choix du joueur à l'écran de fin, ou sortie forcée (bToHome). Vrai : quelqu'un d'autre s'en charge. */
	virtual bool TakeLeave(bool bToHome) { return false; }

private:
	bool PlaceArena();
	void OpenLobby();
	void BeginMatch(const TArray<FBSPvpSeat>& Seats);
	void WatchLobby();
	void WatchEnd();
	void Again(bool bKeepSeats);
	void GoHome();
	ABSPvpHud* Screens() const;

	UPROPERTY(Transient) TObjectPtr<ABSPvpDirector> Director;
	UPROPERTY(Transient) TObjectPtr<ABSPvpLobbyStage> LobbyStage;
	FBSArenaStage Stage;
	/** Choix des quatre emplacements, « random » compris : le salon rouvre dessus. */
	TArray<FString> Choices;
	/** Héros de la partie en cours, bots tirés au sort compris. */
	TArray<FString> Playing;
	FString LocalHero = TEXT("fantassin");
	int64 MatchSeed = 1;
	float ClockOffset = 0.f;
	bool bDirect = false;
	bool bSeated = false;
	bool bLeaving = false;
	/** Lancement impossible : retour à l'accueil au prochain pas. */
	bool bBroken = false;
	FString Humans;
	int32 HumanSlot = 0;
	bool bAuto = false;
	/** Valeur de bs.Menu.Auto à rendre ; −1 : pas touchée. */
	int32 MenusBefore = -1;
	/** Partie de contrôle finie : temps avant la fermeture du jeu (s). */
	float QuitWait = -1.f;
};
