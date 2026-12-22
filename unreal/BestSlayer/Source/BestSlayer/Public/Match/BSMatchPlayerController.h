#pragma once

#include "CoreMinimal.h"
#include "GameFramework/PlayerController.h"
#include "InputActionValue.h"
#include "BSMatchPlayerController.generated.h"

class ABSMatchDirector;
class UBSMatchHeroRig;
class UInputAction;
class UInputMappingContext;

/**
 * Commandes d'une partie, pour les quatre héros (touches de settings_model.gd). Clavier : ZQSD, souris, Espace, Maj, clic
 * gauche, clic droit (compétence), E (ultime), F (interagir), 1 à 3 (étal), Entrée (rejouer). Manette : sticks, A saut,
 * RB ou B dash, RT attaque, LT compétence, Y ultime, X interagir, croix pour l'étal, Start pour rejouer.
 */
UCLASS()
class BESTSLAYER_API ABSMatchPlayerController : public APlayerController
{
	GENERATED_BODY()

public:
	virtual void PlayerTick(float DeltaTime) override;
	/** Dernière entrée venue d'une manette : le HUD montre ses boutons. */
	bool IsOnGamepad() const { return bGamepad; }
	ABSMatchDirector* FindDirector() const;

	/** Relance la partie (console). */
	UFUNCTION(Exec) void BSMatchRestart();

protected:
	virtual void BeginPlay() override;
	virtual void SetupInputComponent() override;

private:
	void BuildInput();
	void AddLook(float YawDeg, float PitchDeg);
	UBSMatchHeroRig* Rig() const;
	void Buy(int32 Index);

	void OnMove(const FInputActionValue& Value);
	void OnMoveStop(const FInputActionValue& Value);
	void OnLookMouse(const FInputActionValue& Value);
	void OnLookStick(const FInputActionValue& Value);
	void OnLookStickStop(const FInputActionValue& Value);
	void OnAttack(const FInputActionValue& Value);
	void OnAttackStop(const FInputActionValue& Value);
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

	FVector2D MoveValue = FVector2D::ZeroVector;
	FVector2D StickLook = FVector2D::ZeroVector;
	bool bGamepad = false;
};
