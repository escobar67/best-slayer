#pragma once

#include "CoreMinimal.h"
#include "Combat/BSEnemyHit.h"
#include "GameFramework/Character.h"
#include "BSDemain9Character.generated.h"

class UBSDemain9KitComponent;

/**
 * Personnage de Demain-9 : porte son kit (UBSDemain9KitComponent) et reçoit les coups des ennemis (IBSHeroDamageable).
 * Même contrat que ABSHeroCharacter (Fantassin) : caméra, entrées et modèle 3D sont branchés par une classe dérivée ou
 * un Blueprint, qui appelle les Press* du kit, SetAttackHeld, SetMoveInput, SetAimYaw, SetAimPitch et lit
 * GetCameraFeedback.
 */
UCLASS()
class BESTSLAYER_API ABSDemain9Character : public ACharacter, public IBSHeroDamageable
{
	GENERATED_BODY()

public:
	ABSDemain9Character();

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Best Slayer|Demain-9")
	TObjectPtr<UBSDemain9KitComponent> Kit;

	// IBSHeroDamageable
	virtual float ReceiveEnemyHit(const FBSEnemyHitPacket& Packet) override;
	virtual bool IsTargetable() const override;

	/** Repli : un dégât générique (ApplyDamage) passe par la même règle qu'un coup d'ennemi. */
	virtual float TakeDamage(float DamageAmount, const FDamageEvent& DamageEvent, AController* EventInstigator, AActor* DamageCauser) override;
};
