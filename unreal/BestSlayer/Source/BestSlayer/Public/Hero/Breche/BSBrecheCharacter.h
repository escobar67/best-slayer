#pragma once

#include "CoreMinimal.h"
#include "Combat/BSEnemyHit.h"
#include "GameFramework/Character.h"
#include "BSBrecheCharacter.generated.h"

class UBSBrecheComponent;

/**
 * Personnage de Brèche : porte UBSBrecheComponent et reçoit les coups des ennemis (IBSHeroDamageable), comme
 * ABSHeroCharacter pour le Fantassin. Caméra, entrées et modèle 3D sont branchés par un Blueprint ou la scène jouable
 * (Game/) : ils appellent PressAttack / SetAttackHeld / PressDash / PressJump / PressSkill / PressUltimate,
 * SetMoveInput, SetAimYaw et lisent GetCameraFeedback.
 */
UCLASS()
class BESTSLAYER_API ABSBrecheCharacter : public ACharacter, public IBSHeroDamageable
{
	GENERATED_BODY()

public:
	ABSBrecheCharacter();

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Best Slayer|Brèche")
	TObjectPtr<UBSBrecheComponent> Breche;

	// IBSHeroDamageable
	virtual float ReceiveEnemyHit(const FBSEnemyHitPacket& Packet) override;
	virtual bool IsTargetable() const override;
	virtual bool IsHoldingGuard() const override;

	/** Repli : un dégât générique (ApplyDamage) passe par la même règle qu'un coup d'ennemi. */
	virtual float TakeDamage(float DamageAmount, const FDamageEvent& DamageEvent, AController* EventInstigator, AActor* DamageCauser) override;
};
