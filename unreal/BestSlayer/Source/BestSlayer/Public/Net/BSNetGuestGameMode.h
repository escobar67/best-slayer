#pragma once

#include "Core/BSHoldLatch.h"
#include "CoreMinimal.h"
#include "Match/BSMatchGameMode.h"
#include "Match/BSMatchPlayerController.h"
#include "BSNetGuestGameMode.generated.h"

/**
 * Partie d'un invité : la même arène et le même héros que chez l'hôte, sans directeur. Rien ne s'y décide ; ennemis, vagues
 * et dégâts arrivent de l'hôte par FBSNetGuestWorld. Ouvert par UBSNetSubsystem, jamais à la main :
 *   <carte>?game=/Script/BestSlayer.BSNetGuestGameMode?BSHero=…?BSMap=…?BSNetMatch=N
 */
UCLASS()
class BESTSLAYER_API ABSNetGuestGameMode : public ABSMatchGameMode
{
	GENERATED_BODY()

public:
	ABSNetGuestGameMode();
	virtual void StartPlay() override;
	const FBSArenaStage& GetArena() const { return Arena; }

private:
	FBSArenaStage Arena;
};

/**
 * Commandes d'un invité : lues ici, jouées par la prédiction. Même contrôleur que la partie seule (menus, vibrations,
 * touches choisies par le joueur), sauf que rien ne touche le héros directement : chaque appui part dans la trame du
 * prochain tick, celle que l'hôte rejouera.
 */
UCLASS()
class BESTSLAYER_API ABSNetGuestController : public ABSMatchPlayerController
{
	GENERATED_BODY()

public:
	virtual void PlayerTick(float DeltaTime) override;
	/** Le menu de cartes vient de rendre le jeu : une touche restée enfoncée attend son relâchement. */
	void ResumeGuestKeys();
	/** Touches affichées à l'étal (0, 1, 2) et sur l'invite, celles que le joueur a choisies. */
	FString KeyOfGuestBuy(int32 Index) const;
	FString KeyOfGuestInteract() const;

protected:
	virtual void BeginPlay() override;
	virtual void EndPlay(const EEndPlayReason::Type EndPlayReason) override;
	virtual void SetupInputComponent() override;
	/** Ni menu, ni cartes, ni voile : les gestes comptent. */
	virtual bool MayPlay() const;
	/** « Interagir » sans rien à portée ouvre l'écran du Forgeron. */
	virtual bool OpensForge() const { return true; }

private:
	void BuildGuestInput();
	void ReadLookOptions();
	void TurnLook(float YawDeg, float PitchDeg);
	void Press(int32 Button, uint32 Gate, bool bSkips);
	void StartArrival();
	void FillFrame(float DeltaTime);

	void OnGuestMove(const FInputActionValue& Value);
	void OnGuestMoveStop(const FInputActionValue& Value);
	void OnGuestMouse(const FInputActionValue& Value);
	void OnGuestStick(const FInputActionValue& Value);
	void OnGuestStickStop(const FInputActionValue& Value);
	void OnGuestAttack(const FInputActionValue& Value);
	void OnGuestAttackHold(const FInputActionValue& Value);
	void OnGuestAttackStop(const FInputActionValue& Value);
	void OnGuestJump(const FInputActionValue& Value);
	void OnGuestDash(const FInputActionValue& Value);
	void OnGuestSkill(const FInputActionValue& Value);
	void OnGuestUltimate(const FInputActionValue& Value);
	void OnGuestInteract(const FInputActionValue& Value);
	void OnGuestBuyFirst(const FInputActionValue& Value) { Buy(0); }
	void OnGuestBuySecond(const FInputActionValue& Value) { Buy(1); }
	void OnGuestBuyThird(const FInputActionValue& Value) { Buy(2); }
	void Buy(int32 Index);

	UPROPERTY(Transient) TObjectPtr<UInputMappingContext> GuestMapping;
	UPROPERTY(Transient) TObjectPtr<UBSInputBinder> GuestBinder;
	UPROPERTY(Transient) TObjectPtr<UInputAction> GuestMove;
	UPROPERTY(Transient) TObjectPtr<UInputAction> GuestMouse;
	UPROPERTY(Transient) TObjectPtr<UInputAction> GuestStick;
	UPROPERTY(Transient) TObjectPtr<UInputAction> GuestAttack;
	UPROPERTY(Transient) TObjectPtr<UInputAction> GuestJump;
	UPROPERTY(Transient) TObjectPtr<UInputAction> GuestDash;
	UPROPERTY(Transient) TObjectPtr<UInputAction> GuestSkill;
	UPROPERTY(Transient) TObjectPtr<UInputAction> GuestUltimate;
	UPROPERTY(Transient) TObjectPtr<UInputAction> GuestInteract;
	UPROPERTY(Transient) TObjectPtr<UInputAction> GuestBuyFirst;
	UPROPERTY(Transient) TObjectPtr<UInputAction> GuestBuySecond;
	UPROPERTY(Transient) TObjectPtr<UInputAction> GuestBuyThird;

	TSharedPtr<FBSHeroKeyWatch> GuestKeys;
	/** Appuis lus depuis la dernière trame. */
	int32 Pressed = 0;
	bool bAttackHeld = false;
	/** Attaque tenue sans garder le bouton (option de confort). */
	FBSHoldLatch Latch;
	bool bCouldPlay = false;
	/** Le héros obéissait à l'image d'avant. */
	bool bWasFree = false;
	bool bArrivalDue = true;
	FVector2D GuestWalk = FVector2D(0.0, 0.0);
	FVector2D GuestTurn = FVector2D(0.0, 0.0);
	float MouseSpeed = 1.f;
	float StickSpeed = 1.f;
	float UpSign = 1.f;
};
