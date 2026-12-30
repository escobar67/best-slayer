#pragma once

#include "Core/BSHoldLatch.h"
#include "CoreMinimal.h"
#include "GameFramework/PlayerController.h"
#include "Hero/Control/BSHeroKeyWatch.h"
#include "InputActionValue.h"
#include "BSMatchPlayerController.generated.h"

class ABSMatchDirector;
class UBSInputBinder;
class UBSMatchHeroRig;
class UInputAction;
class UInputMappingContext;

/**
 * Commandes d'une partie, pour les quatre héros (touches de settings_model.gd). Clavier : ZQSD, souris, Espace, Maj, clic
 * gauche, clic droit (compétence), E (ultime), F (interagir), 1 à 3 (étal), Entrée (rejouer). Manette : sticks, A saut,
 * RB ou B dash, RT attaque, LT compétence, Y ultime, X interagir, croix pour l'étal, Start pour la pause.
 *
 * Pause : Échap ou P. Menu de départ et fin de partie partagent le même choix : gauche et droite pour le héros, haut et bas
 * pour le boss, Tab (ou LB) pour l'arène, Entrée (ou Start) pour jouer, Retour arrière deux fois pour quitter. En pause, Entrée
 * ou croix haut, deux fois, revient au menu de départ.
 */
UCLASS()
class BESTSLAYER_API ABSMatchPlayerController : public APlayerController
{
	GENERATED_BODY()

public:
	virtual void PlayerTick(float DeltaTime) override;
	/** Dernière entrée venue d'une manette : le HUD montre ses boutons. */
	bool IsOnGamepad() const;
	/** L'écran des cartes est affiché (des cartes gardées en réserve ne comptent pas). */
	bool IsOfferShown() const { return bOfferShown; }
	/** Touche du moment pour acheter l'article Index de l'étal. */
	FString KeyOfBuy(int32 Index) const;
	ABSMatchDirector* FindDirector() const;

	/** Choix du héros et du boss affiché : au départ, en fin de partie, ou si la partie n'a pas pu démarrer. */
	bool IsChoosing() const;
	/** Menu de départ : la partie n'a pas commencé. */
	bool IsAtStart() const { return bStartMenu; }
	bool IsHalted() const { return bHalted; }
	/** Le stick droit choisit une carte (bande du PvP) : il ne tourne plus la caméra ; la souris, si. */
	bool bStickLookOff = false;
	/** Ordre à confirmer d'un second appui, 3 s au plus. */
	enum class EConfirm : uint8 { None, Quit, NewGame };
	EConfirm GetPendingConfirm() const;
	const FString& GetChosenHero() const { return ChosenHero; }
	const FString& GetChosenBoss() const { return ChosenBoss; }
	/** Arène choisie, sinon celle où la partie est posée. */
	FString GetChosenArena() const;
	/** Options du joueur : sensibilité de la souris et du stick, axe vertical inversé. */
	void SetLookOptions(float Mouse, float Pad, bool bInvertY);

	/**
	 * Ce que la main du joueur a demandé au regard depuis la dernière lecture (degrés, sans signe : lacet, tangage). La
	 * rotation du contrôleur ne le dit pas : l'aide de foule, le verrou et les mises en scène la changent aussi.
	 */
	FVector2D TakeLookAsked();

	/** Le pilote de contrôle tient le héros et la caméra : les commandes du joueur ne les touchent plus. */
	void SetPiloted(bool bOn) { bPiloted = bOn; }
	/** Referme la pause de la partie, comme Échap. */
	void ClosePause() { if (bHalted) { SetHalted(false); } }
	bool IsPiloted() const { return bPiloted; }

	/** Relance la partie (console). */
	UFUNCTION(Exec) void BSMatchRestart();

	/** Relâche déplacement, visée et attaque tenus : à appeler quand les commandes sont coupées. */
	void ReleaseHero();
	/** Le jeu reprend après un menu : une touche restée enfoncée attend son vrai relâchement avant de valoir pour le héros. */
	void ResumeKeys();

protected:
	virtual void BeginPlay() override;
	virtual void EndPlay(const EEndPlayReason::Type EndPlayReason) override;
	virtual void SetupInputComponent() override;

private:
	void BuildInput();
	void AddLook(float YawDeg, float PitchDeg);
	bool AllowsKey(uint32 Button) const;
	void AskSkip() const;
	UBSMatchHeroRig* Rig() const;
	void Buy(int32 Index);
	void SetHalted(bool bOn);
	void Launch();
	/** Vrai au second appui ; le premier arme seulement. */
	bool Confirm(EConfirm What);
	void NewGameFromPause();
	void PlayTick();
	/** Action d'achat de l'article Index, 0 à 2. */
	UInputAction* BuyAction(int32 Index) const;
	void OnAttackHold(const FInputActionValue& Value);
	/** Écran des cartes ouvert ou fermé : aucune touche tenue ne doit survivre au changement. */
	UFUNCTION() void HandleOfferOpen(bool bOpen);
	bool bOfferShown = false;
	void OnBossBack(const FInputActionValue& Value);
	void OnArena(const FInputActionValue& Value);
	void OnPause(const FInputActionValue& Value);
	void OnStart(const FInputActionValue& Value);
	void OnQuit(const FInputActionValue& Value);

	void OnMove(const FInputActionValue& Value);
	void OnMoveStop(const FInputActionValue& Value);
	void OnLookMouse(const FInputActionValue& Value);
	void OnLookStick(const FInputActionValue& Value);
	void OnLookStickStop(const FInputActionValue& Value);
	void OnAttack(const FInputActionValue& Value);
	void OnAttackStop(const FInputActionValue& Value);
	/** Attaque tenue sans garder le bouton (option de confort). */
	FBSHoldLatch Latch;
	void OnJump(const FInputActionValue& Value);
	void OnDash(const FInputActionValue& Value);
	void OnSkill(const FInputActionValue& Value);
	void OnUltimate(const FInputActionValue& Value);
	void OnInteract(const FInputActionValue& Value);
	void OnBuyFirst(const FInputActionValue& Value);
	void OnBuySecond(const FInputActionValue& Value);
	void OnBuyThird(const FInputActionValue& Value);
	void OnRestart(const FInputActionValue& Value);

	UPROPERTY(Transient) TObjectPtr<UInputMappingContext> Mapping;
	UPROPERTY(Transient) TObjectPtr<UBSInputBinder> Binder;
	UPROPERTY(Transient) TObjectPtr<UInputAction> MoveAction;
	UPROPERTY(Transient) TObjectPtr<UInputAction> LookMouseAction;
	UPROPERTY(Transient) TObjectPtr<UInputAction> LookStickAction;
	UPROPERTY(Transient) TObjectPtr<UInputAction> AttackAction;
	UPROPERTY(Transient) TObjectPtr<UInputAction> JumpAction;
	UPROPERTY(Transient) TObjectPtr<UInputAction> DashAction;
	UPROPERTY(Transient) TObjectPtr<UInputAction> SkillAction;
	UPROPERTY(Transient) TObjectPtr<UInputAction> UltimateAction;
	UPROPERTY(Transient) TObjectPtr<UInputAction> InteractAction;
	UPROPERTY(Transient) TObjectPtr<UInputAction> BuyFirstAction;
	UPROPERTY(Transient) TObjectPtr<UInputAction> BuySecondAction;
	UPROPERTY(Transient) TObjectPtr<UInputAction> BuyThirdAction;
	UPROPERTY(Transient) TObjectPtr<UInputAction> RestartAction;

	UPROPERTY(Transient) TObjectPtr<UInputAction> BossBackAction;
	UPROPERTY(Transient) TObjectPtr<UInputAction> ArenaAction;
	UPROPERTY(Transient) TObjectPtr<UInputAction> PauseAction;
	UPROPERTY(Transient) TObjectPtr<UInputAction> StartAction;
	UPROPERTY(Transient) TObjectPtr<UInputAction> QuitAction;

	/** Réglages du regard choisis dans les Options. */
	float MouseScale = 1.f;
	float PadScale = 1.f;
	float LookUpSign = 1.f;
	bool bStartMenu = false;
	EConfirm Armed = EConfirm::None;
	double ArmedAt = 0.0;
	bool bHalted = false;
	bool bOfferBound = false;
	FString ChosenHero;
	FString ChosenBoss;
	FString ChosenArena;
	bool bPiloted = false;
	TSharedPtr<FBSHeroKeyWatch> Keys;
	FVector2D MoveValue = FVector2D::ZeroVector;
	FVector2D StickLook = FVector2D::ZeroVector;
	/** Course du regard demandée à la souris et au stick depuis la dernière lecture (degrés, sans signe). */
	FVector2D LookAsked = FVector2D::ZeroVector;
	void NoteLook(float YawDeg, float PitchDeg);
};
