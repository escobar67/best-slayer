#pragma once

#include "CoreMinimal.h"
#include "Combat/BSEnemyHit.h"
#include "GameFramework/Character.h"
#include "BSHeroCharacter.generated.h"

class UBSHeroCombatComponent;

/**
 * Personnage du héros (Fantassin dans la partie courte) : porte le combat (UBSHeroCombatComponent) et reçoit les coups
 * des ennemis (IBSHeroDamageable). Caméra, entrées et modèle 3D sont branchés par les classes dérivées ou un Blueprint :
 * ils appellent PressAttack / PressDash / PressJump, SetMoveInput, SetAimYaw, SetAimPitch et lisent GetCameraFeedback.
 */
UCLASS()
class BESTSLAYER_API ABSHeroCharacter : public ACharacter, public IBSHeroDamageable
{
	GENERATED_BODY()

public:
	ABSHeroCharacter();

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Best Slayer|Héros")
	TObjectPtr<UBSHeroCombatComponent> Combat;

	// IBSHeroDamageable
	virtual float ReceiveEnemyHit(const FBSEnemyHitPacket& Packet) override;
	virtual bool IsTargetable() const override;

	/** Repli : un dégât générique (ApplyDamage) passe par la même règle qu'un coup d'ennemi. */
	virtual float TakeDamage(float DamageAmount, const FDamageEvent& DamageEvent, AController* EventInstigator, AActor* DamageCauser) override;
};
