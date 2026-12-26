#pragma once

#include "CoreMinimal.h"
// Types complets exigés par le code généré (paramètres d'UFUNCTION)
#include "Combat/BSHeroCombatComponent.h"
#include "Subsystems/WorldSubsystem.h"
#include "Hub/BSHubComboCue.h"
#include "Hub/BSHubMoves.h"
#include "Hub/BSHubPractice.h"
#include "UI/Menus/BSMenuEnd.h"
#include "UI/Menus/BSMenuHome.h"
#include "UI/Menus/BSMenuHub.h"
#include "UI/Menus/BSMenuOnline.h"
#include "UI/Menus/BSMenuOptions.h"
#include "UI/Menus/BSMenuPause.h"
#include "Waves/BSMatchFeed.h"
#include "Core/BSLangue.h"
#include "BSMenuSubsystem.generated.h"

class ABSEnemyBase;
class ABSMatchDirector;
class ABSMenuHubActor;
class APlayerController;
class UBSHeroCombatComponent;
class UBSMenuTextures;
class UBSMenuWidget;
struct FBSMenuLoadCard;

/** Écran ouvert, du plus ancien au plus récent : les options et les crédits se posent par-dessus et rendent la main. */
enum class EBSMenuScreenKind : uint8 { Home, Pause, End, Options, Credits, Records, Hearth, Guide, Online, Reconnect,
	/** Écran d'un autre système (la forge) : ses demandes lui reviennent. */
	Guest };

/**
 * Menus de la partie : accueil, pause, victoire, défaite, options, hub. Ouvre et ferme les écrans, met la partie en pause,
 * prend puis rend la souris et le clavier, compte ce que l'écran de fin affiche.
 *
 * Sert la partie courte (ABSGameMode) et la partie complète (ABSMatchGameMode) : l'état vient d'UBSMatchFeed, publié par les
 * deux directeurs.
 *
 * `bs.Menu.Auto` vaut 1 dans le jeu (DefaultEngine.ini), sauf avec -BSNoMenu ou -BSAutoPlay : accueil au lancement, Échap / Start
 * pour la pause, écran de fin après la victoire ou la défaite.
 * Console : bs.Menu accueil | heros | pause | victoire | defaite | options | credits | records | guide | hub | coop | reconnexion | fermer.
 */
UCLASS()
class BESTSLAYER_API UBSMenuSubsystem : public UTickableWorldSubsystem
{
	GENERATED_BODY()

public:
	/** Rejoue la même partie derrière le voile de chargement (touche Entrée en fin de partie courte). */
	void Replay() { Restart(false); }
	virtual void OnWorldBeginPlay(UWorld& InWorld) override;
	virtual void Deinitialize() override;
	virtual void Tick(float DeltaTime) override;
	virtual TStatId GetStatId() const override;
	virtual bool IsTickableWhenPaused() const override { return true; }

	void OpenHome(EBSMenuHomePhase Phase = EBSMenuHomePhase::Main);
	void OpenPause();
	/** Échap ou Start devant les cartes : la pause passe par-dessus, elles restent telles quelles dessous. */
	void OpenPauseOverCards();
	/** Le joueur ne tient plus la partie (fenêtre quittée, manette coupée) : pause, avec sa raison. Rien au parvis ni sur l'écran de fin. */
	void PauseAway(const FString& Why);
	bool CanPauseAway() const;
	/** Partie en ligne ouverte ou en cours : elle n'attend personne. */
	static bool IsOnline();
	/** Quelques mots par-dessus la partie, qui s'effacent seuls. */
	void ShowNote(const FString& Text);
	void OpenEnd(bool bWon, const FString& Cause = FString());
	void Open(EBSMenuScreenKind Kind);
	void CloseAll();
	bool IsMenuOpen() const { return Stack.Num() > 0; }
	/** L'accueil est l'écran du dessus. */
	bool IsHomeOnTop() const { return Stack.Num() > 0 && Stack.Last().Kind == EBSMenuScreenKind::Home; }
	/** « Lancer » de l'accueil, avec les choix affichés : le chemin du joueur. Faux : l'accueil n'est pas à l'écran. */
	bool PressLaunch();
	/** La touche de cette action vient de fermer un écran et reste tenue : sa répétition n'est pas un nouvel appui. */
	bool IsHeldSinceClose(const TCHAR* Action) const;
	/** Curseur que le dernier menu rendra en se fermant ; l'écran des cartes le corrige s'il s'ouvre ou se ferme dessous. */
	bool GetCursorBefore() const { return bCursorBefore; }
	void SetCursorBefore(bool bShown) { bCursorBefore = bShown; }
	/** Écran d'un autre système : même pause, même souris, mêmes sons. Handler reçoit ses demandes, sauf « close ». */
	bool OpenGuest(const TSharedPtr<FBSMenuScreen>& Screen, TFunction<void(const FBSMenuEvent&)> Handler);
	/** Cet écran est encore ouvert (au-dessus ou sous un autre). */
	bool HasScreen(const FBSMenuScreen* Screen) const;
	/** Referme l'écran d'un autre système, même sous une pause ou un avis. */
	void CloseGuest() { Remove(EBSMenuScreenKind::Guest); }
	/** Lit une image d'écran à l'avance (chemin relatif à assets/ui) : l'écran s'ouvre sans à-coup. */
	void Preload(const FString& Image);
	/** Images d'assets/ui du monde, partagées par le HUD, les cartes et les menus : chacune n'est lue qu'une fois. */
	UBSMenuTextures* Pictures();
	/** Les mêmes, ou une réserve à part si ce monde n'a pas de menus. */
	static UBSMenuTextures* PicturesFor(AActor& Owner);
	void RunCommand(const FString& Name);

	/** Partie choisie à l'accueil (héros, carte, mode, difficulté, graine) ; survit au rechargement de la carte. */
	static const FBSMenuLaunch& GetLaunch();
	/** Cartes et niveau de la partie, donnés par la progression ; sans appel, la pause et la fin n'en montrent aucun. */
	void SetBuild(int32 Level, const TArray<FBSMenuPicked>& Picked);
	/** Partie reprise : éliminations et temps d'avant la suspension, pour la pause et l'écran de fin. */
	void ResumeRun(int32 Kills, float Seconds) { KillCount = Kills; RunTime = Seconds; }
	/** Complète la pause à son ouverture (stats, transformations, mutateurs) ; posé par le HUD de la partie. */
	TFunction<void(FBSMenuRun&)> DescribeBuild;

	// --- Coop en ligne (UI/Menus/BSMenuOnline) : l'écran ne connaît pas le réseau, le réseau ne dessine rien ---
	/**
	 * Demande d'un joueur : host, join (adresse), name (24 caractères au plus, avant host ou join), kick (emplacement), leave, hero (id), ready (0 ou 1), mode, difficulty, map (id), start,
	 * give_up. Commun à tous les mondes : à lier une fois. Sans abonné, l'accueil ne propose pas la coop en ligne.
	 */
	DECLARE_MULTICAST_DELEGATE_TwoParams(FOnOnlineRequest, const FString& /*Id*/, const FString& /*Arg*/);
	static FOnOnlineRequest& OnOnlineRequest();
	/** État de la session, à donner à chaque changement ; gardé d'une carte à l'autre. Playing ferme l'écran. */
	void SetOnlineView(const FBSMenuOnlineView& View);
	/** Montre la porte ou le salon (retour de partie, avis à lire). Un salon ouvert revient seul avec l'accueil. */
	void OpenOnline();
	/** L'écran « Coop en ligne » est affiché : le réseau cherche les salons voisins. */
	bool IsOnlineShown() const { return Shown(EBSMenuScreenKind::Online) != nullptr; }
	/** Invité dont la liaison est coupée : secondes avant l'abandon, à redonner aussi souvent que voulu ; faux : revenue. */
	void SetReconnect(bool bLost, float Seconds = 0.f);

	/** Retour à l'accueil sans compter la partie : elle attend sur le disque. */
	void LeaveUnplayed();
	/** Quitte le tutoriel ou l'entraînement pour l'accueil. */
	void ReturnHome();
	/** La prochaine carte ouverte montre l'accueil. */
	static void WantHome();
	/** Quitte la partie complète pour une autre (ou pour l'accueil) derrière le fondu commun. */
	void LeaveMatch(const FBSMenuLaunch& Launch, bool bToHome, const FString& Level, const FString& Options);
	/** Rouvre l'accueil depuis un mode qui tient ses propres écrans (Débordement) : focus sur FocusId, et Notice dite au joueur. */
	void GoHome(const FString& FocusId = FString(), const FString& Notice = FString());

protected:
	virtual bool DoesSupportWorldType(const EWorldType::Type WorldType) const override;

private:
	/** Le test du menu pause (BSMenuPauseWorldTest) passe par la vraie prise de commandes. */
	friend struct FBSMenuPauseProbe;

	struct FEntry
	{
		EBSMenuScreenKind Kind = EBSMenuScreenKind::Home;
		TSharedPtr<FBSMenuScreen> Screen;
		TFunction<void(const FBSMenuEvent&)> Handler;
	};

	UPROPERTY(Transient) TObjectPtr<UBSMenuWidget> Widget;
	UPROPERTY(Transient) TObjectPtr<UBSMenuTextures> Textures;
	FBSMenuCatalog Catalog;
	bool bCatalogTried = false;
	/** Langue des noms du catalogue (BSLangue::Revision). */
	int32 CatalogLangue = 0;
	bool bCatalogOk = false;
	FBSMenuSettings Settings;
	FBSMenuProfile Profile;
	TArray<FEntry> Stack;

	// Ce que le menu a pris au jeu et doit rendre
	bool bCursorBefore = false;
	bool bPausedByMenu = false;

	// Partie en cours
	bool bFeedBound = false;
	/** Les réglages gardés ont été rendus au HUD du joueur. */
	bool bHudReady = false;
	TWeakObjectPtr<UBSHeroCombatComponent> HeroCombat;
	FDelegateHandle SpawnHandle;
	FBSMenuRun Run;
	TArray<FBSMenuTagDamage> ByTag;
	int64 Dealt = 0;
	int32 KillCount = 0;
	float RunTime = 0.f;
	/** ≥ 0 : temps restant avant l'écran de fin (la chute du boss se regarde). */
	float EndWait = -1.f;
	bool bEndWon = false;
	/** Raison de la pause qui s'ouvre, quand le joueur ne l'a pas demandée. */
	FString AwayWhy;
	bool bRecorded = false;
	bool bHomeWanted = false;
	/** « Lancer » montre l'écran de chargement tout de suite ; les autres trajets, seulement s'ils durent. */
	bool bShowLoading = false;
	/** Le voile cache la carte : commandes du héros et des menus coupées. */
	bool bVeiled = false;
	/** Part du volume laissée par le voile d'un changement de carte. */
	float VolumeShare = 1.f;

	// Hub
	TWeakObjectPtr<ABSMenuHubActor> Hub;
	TSharedPtr<FBSMenuHubOverlay> Overlay;
	FBSMenuDummyMeter Meter;
	/** Enchaînements du Fantassin pour l'atelier. */
	FBSHubMoves Moves;
	/** Repères d'enchaînement du héros porté. */
	UPROPERTY(Transient) TObjectPtr<UBSHubComboCue> ComboCue;
	void HandleComboCue(const FString& Kind);
	/** Au hub, l'ultime se recharge dès qu'il part ; SetCharge borne la valeur au plafond du héros. */
	static constexpr float UltFull = 1000000.f;
	/** L'ultime se joue jusqu'au bout avant que sa jauge ne se remplisse (s). */
	static constexpr float UltRefillS = 4.f;
	/** Instant (horloge du hub) où la jauge s'est vidée ; négatif : pleine ou jamais remplie. */
	float UltSpentAt = -1.f;
	bool bUltSeenFull = false;
	/** La Veilleuse a déjà parlé depuis l'arrivée au hub. */
	bool bHubGreeted = false;
	/** Une partie vient de finir : ce qu'elle a rallumé reste à montrer au hub. */
	bool bFreshGain = false;
	/** Corps qui porte déjà la lueur choisie au Foyer. */
	TWeakObjectPtr<APawn> GlowOn;
	void DressGlow();
	/** Touche qui vient de fermer le dernier écran, encore tenue : sa répétition ne rouvre rien. */
	FKey ClosingKey;
	double ClosingAt = 0.0;
	void TickClosingKey(const APlayerController& PC);
	class FBSUltimateGauge* Ultimate() const;

	bool EnsureReady();
	/** Ce que la pause affiche de la partie, à l'instant. */
	FBSMenuRun PauseFacts();
	/** Langue changée dans les options : noms, profil et écrans ouverts se relisent. */
	void Reword();
	APlayerController* Player() const;
	void Push(EBSMenuScreenKind Kind, const TSharedPtr<FBSMenuScreen>& Screen);
	void Pop();
	/** Écran ouvert de ce genre ; nul sinon. */
	/** Plus de retour possible : l'écran de reconnexion dit pourquoi, puis ramène à l'accueil. */
	void EndReconnect(const FBSMenuOnlineNotice& Notice);
	FBSMenuScreen* Shown(EBSMenuScreenKind Kind) const;
	/** Ferme un écran où qu'il soit dans la pile. */
	void Remove(EBSMenuScreenKind Kind);
	void TakeInput();
	void GiveInputBack();
	void ShowHud(bool bShow);
	void Dispatch();
	void OnMenuEvent(EBSMenuScreenKind Kind, const FBSMenuEvent& Event);
	void PlaySound(EBSMenuSound Sound);
	void ApplySettings();
	void ApplyVolumes(float Share);
	void GoBehind(const FBSMenuLoadCard& Card, TFunction<void()> OpenMap);
	/** Ouvre une carte derrière le fondu commun. */
	void Leave(const FBSMenuLoadCard& Card, const FString& Level, const FString& Options);
	void Record(bool bWon, bool bAbandon);
	void Restart(bool bToHome);
	void GoToHub();
	void OpenTraining(bool bPractice);
	void OpenVersus();
	/** « Cour des Astres Morts » : duel d'essai contre l'Astrarique dans l'observatoire. */
	void OpenCourt();
	void SayHomeNotice();
	float StageEnd();
	void TickHub();
	void BindWorld();
	void HandleActorSpawned(AActor* Actor);
	FString HeroId() const;
	/** État de la partie en cours ; nul hors d'une partie. */
	const UBSMatchFeed* LiveFeed() const;
	/** Ce monde joue la partie complète (BSMatchGameMode), ou le parvis ouvert depuis elle. */
	bool IsFullGame() const;
	/** Charge la carte de la partie choisie. */
	void Travel(const FBSMenuLaunch& Launch, bool bResume = false);
	/** Accueil, « Reprendre la partie ». */
	void ResumeSuspended();
	/** Relit le profil et redessine l'accueil, avec le son de refus. */
	void RefreshHome();
	/** Pause, « Suspendre et quitter ». */
	void SuspendMatch();
	/** Directeur de la partie complète de ce monde ; nul ailleurs. */
	ABSMatchDirector* MatchDirector() const;
	void TakeFeedDamage();
	void HandlePhase(EBSMatchPhase NewPhase, int32 WaveNumber);

	UFUNCTION() void HandleEnemyDied(ABSEnemyBase* Enemy, bool bKilledByHero);
	UFUNCTION() void HandleHit(const FBSHitLandedInfo& Hit);
	void HandleDummyHit(int32 Damage, const FString& Tag);
	void HandlePractice(FBSHubPractice::EBeat Beat);
	/** Partie passée (rang dans l'historique) : réglages repris, graine déjà saisie. */
	void ReplayRun(int32 Row);
	/** Vestiaire : habille le joueur au hub et garde ce choix pour la prochaine partie. */
	void WearHero(const FString& Id);
};
