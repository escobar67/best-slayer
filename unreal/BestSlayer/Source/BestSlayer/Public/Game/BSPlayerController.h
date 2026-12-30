#pragma once

#include "Core/BSHoldLatch.h"
#include "CoreMinimal.h"
#include "GameFramework/PlayerController.h"
#include "InputActionValue.h"
#include "BSPlayerController.generated.h"

class ABSPlayableHero;
class FBSHeroKeyWatch;
class UBSInputBinder;
class UInputAction;
class UInputMappingContext;

/**
 * Commandes de la scène jouable (Enhanced Input, créé en C++ : aucun asset à éditer) :
 * clavier + souris — ZQSD/WASD (position des touches), souris pour viser, clic gauche attaque, espace saut,
 * Maj gauche dash ; manette — stick gauche, stick droit, X (attaque), A (saut), B (dash).
 * Fin de partie (victoire ou défaite) : Entrée / Start relance (commande console BSRestart à tout moment).
 * Vitesses de visée du jeu Godot (presentation.json > camera). Le déplacement suit le lacet de la caméra.
 */
UCLASS()
class BESTSLAYER_API ABSPlayerController : public APlayerController
{
	GENERATED_BODY()

public:
	ABSPlayerController();

	virtual void PlayerTick(float DeltaTime) override;

	/** Partie de contrôle (ABSAutoPilot) : les commandes ne pilotent plus le héros. */
	void SetAutoPiloted(bool bOn) { bAutoPiloted = bOn; }

	/** Le jeu reprend la main après un menu : une touche encore tenue ne frappe pas. */
	void ResumeKeys();

	/** Relance la partie (console). */
	UFUNCTION(Exec)
	void BSRestart();

protected:
	virtual void BeginPlay() override;
	virtual void EndPlay(const EEndPlayReason::Type EndPlayReason) override;
	virtual void SetupInputComponent() override;
	virtual void OnPossess(APawn* InPawn) override;

private:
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
	UPROPERTY(Transient) TObjectPtr<UInputAction> RestartAction;

	FVector2D MoveValue = FVector2D::ZeroVector;
	bool bAutoPiloted = false;
	/** Touches réellement tenues, sous les menus comprises. */
	TSharedPtr<FBSHeroKeyWatch> Keys;
	bool AllowsKey(uint32 Button) const;
	FVector2D StickLook = FVector2D::ZeroVector;

	void BuildInput();
	ABSPlayableHero* Hero() const;
	void AddLook(float YawDeg, float PitchDeg);

	void OnMove(const FInputActionValue& Value);
	void OnMoveStop(const FInputActionValue& Value);
	void OnLookMouse(const FInputActionValue& Value);
	void OnLookStick(const FInputActionValue& Value);
	void OnLookStickStop(const FInputActionValue& Value);
	void OnAttack(const FInputActionValue& Value);
	void OnAttackStop(const FInputActionValue& Value);
	/** Attaque tenue sans garder le bouton (option de confort). */
	FBSHoldLatch Latch;
	void OnSkill(const FInputActionValue& Value);
	void OnUltimate(const FInputActionValue& Value);
	void OnJump(const FInputActionValue& Value);
	void OnDash(const FInputActionValue& Value);
	void OnRestart(const FInputActionValue& Value);
};
