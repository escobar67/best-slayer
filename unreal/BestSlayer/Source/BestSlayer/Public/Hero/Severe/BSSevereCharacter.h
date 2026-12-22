#pragma once

#include "CoreMinimal.h"
#include "Combat/BSEnemyHit.h"
#include "GameFramework/Character.h"
#include "BSSevereCharacter.generated.h"

class UBSSevereKitComponent;

/**
 * Personnage de Sévère : porte son kit (UBSSevereKitComponent) et reçoit les coups des ennemis (IBSHeroDamageable). Même
 * contrat que ABSDemain9Character : caméra, entrées et modèle 3D sont branchés par une classe dérivée ou un Blueprint, qui
 * appelle les Press* du kit, SetAttackHeld, SetMoveInput, SetAimYaw, SetAimPitch et lit GetCameraFeedback.
 */
UCLASS()
class BESTSLAYER_API ABSSevereCharacter : public ACharacter, public IBSHeroDamageable
{
	GENERATED_BODY()

public:
	ABSSevereCharacter();

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Best Slayer|Severe")
	TObjectPtr<UBSSevereKitComponent> Kit;

	// IBSHeroDamageable
	virtual float ReceiveEnemyHit(const FBSEnemyHitPacket& Packet) override;
	virtual bool IsTargetable() const override;

	/** Repli : un dégât générique (ApplyDamage) passe par la même règle qu'un coup d'ennemi. */
	virtual float TakeDamage(float DamageAmount, const FDamageEvent& DamageEvent, AController* EventInstigator, AActor* DamageCauser) override;
};
