#pragma once

#include "CoreMinimal.h"
#include "UObject/WeakObjectPtr.h"

class AActor;
class UActorComponent;
class UBSBrecheComponent;
class UBSDemain9KitComponent;
class UBSHeroCombatComponent;
class UBSMatchHeroRig;
class UBSSevereKitComponent;
struct FBSHeroInputFrame;

/**
 * Prise commune sur le kit d'un héros, quel qu'il soit : état lu par la caméra et les mises en scène, commandes d'une
 * trame. Passe par le volant de la partie (UBSMatchHeroRig) quand il existe, pour respecter ses verrous. Ne décide rien.
 */
class BESTSLAYER_API FBSHeroKitPort
{
public:
	/** Cherche le kit et le volant de Hero ; à refaire si le pion change. */
	void Bind(AActor* Hero);
	bool IsBound() const;
	/** Vrai si Component est le kit lui-même. */
	bool IsKit(const UActorComponent* Component) const;

	bool IsReady() const;
	bool IsDead() const;
	bool IsAttacking() const;
	bool IsDashing() const;
	/** Force des mouvements d'écran voulue par le joueur (0 à 1). */
	float MotionScale() const;
	/** Vrai si l'attaque de base est lancée de loin (Sévère) : pas d'aimant de mêlée. */
	bool IsRanged() const { return Severe.IsValid(); }
	/** Durée depuis la dernière attaque demandée (s), très grande sans volant. */
	float SinceAttackS() const;
	UBSSevereKitComponent* GetSevere() const { return Severe.Get(); }
	UBSMatchHeroRig* GetRig() const { return Rig.Get(); }

	/** Donne une trame au kit : déplacement, visée, appuis et attaque tenue. */
	void Apply(const FBSHeroInputFrame& Frame) const;
	/** Aucune commande : déplacement nul, attaque relâchée. */
	void Release() const;
	/** Verrou d'entrée du volant (arrivée) ; sans volant, l'appelant ne transmet simplement rien. */
	void SetLocked(bool bLocked) const;

private:
	template <typename TFn> void WithKit(TFn&& Fn) const;

	TWeakObjectPtr<UBSMatchHeroRig> Rig;
	TWeakObjectPtr<UBSSevereKitComponent> Severe;
	TWeakObjectPtr<UBSDemain9KitComponent> Demain9;
	TWeakObjectPtr<UBSBrecheComponent> Breche;
	TWeakObjectPtr<UBSHeroCombatComponent> Fantassin;
};
