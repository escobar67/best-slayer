#pragma once

#include "CoreMinimal.h"
#include "UObject/Interface.h"
#include "BSEnemyHit.generated.h"

class AActor;

/**
 * Coup d'un ennemi ou d'un boss sur un héros (sens ennemi → héros).
 * Le sens héros → ennemi est IBSHittable / FBSHitPacket (fil du combat du Fantassin) : les deux restent séparés.
 * Unités : dégâts bruts (avant armure du héros), recul en cm/s, positions en cm.
 */
USTRUCT(BlueprintType)
struct BESTSLAYER_API FBSEnemyHitPacket
{
	GENERATED_BODY()

	/** Dégâts bruts (enemies.json > damage, montée des vagues comprise). */
	UPROPERTY(EditAnywhere, BlueprintReadWrite) float Damage = 0.f;
	/** Recul brut (cm/s), appliqué loin de From. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite) float Knockback = 0.f;
	/** Origine du coup (cm). */
	UPROPERTY(EditAnywhere, BlueprintReadWrite) FVector From = FVector::ZeroVector;
	/** Type de dégât : physique, feu, foudre… (enemies.json > damage_type). */
	UPROPERTY(EditAnywhere, BlueprintReadWrite) FName DamageType;
	/** Coup de zone (explosion, onde) : le Tank ne bloque pas, le couvert du décor compte. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite) bool bArea = false;
	/** Coup doux (brûlure continue de la Coulée) : dégâts sans réaction de coup, sans recul ni interruption. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite) bool bSoft = false;
	/** Étiquette de l'attaque (hook, pilon, shockwave, furnace…) : son et réaction côté héros. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite) FName Tag;
	/**
	 * Coup d'un héros adverse (PvP), déjà jugé par la partie : dégâts définitifs, ni armure ni invulnérabilité du solo, et
	 * aucune invulnérabilité ensuite. DuelBase = dégâts bruts d'avant l'échelle PvP, DuelStaggerTicks = étourdissement (0 :
	 * coup léger, sans recul ni interruption).
	 */
	UPROPERTY(EditAnywhere, BlueprintReadWrite) bool bDuel = false;
	UPROPERTY(EditAnywhere, BlueprintReadWrite) float DuelBase = 0.f;
	UPROPERTY(EditAnywhere, BlueprintReadWrite) int32 DuelStaggerTicks = 0;
	/** Ennemi ou boss qui frappe. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite) TWeakObjectPtr<AActor> Source;
	/** Son identifiant (« tireur »), noté au départ du tir ou de la zone : il reste vrai quand Source est déjà mort. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite) FName SourceId;
};

UINTERFACE(MinimalAPI)
class UBSHeroDamageable : public UInterface
{
	GENERATED_BODY()
};

/** Ce que les ennemis peuvent frapper : le héros. */
class BESTSLAYER_API IBSHeroDamageable
{
	GENERATED_BODY()

public:
	/** Applique le coup ; renvoie les dégâts réellement pris (0 si esquivé, invulnérable ou mort). */
	virtual float ReceiveEnemyHit(const FBSEnemyHitPacket& Packet) = 0;

	/** Faux si le héros est mort : les ennemis ne le visent plus. */
	virtual bool IsTargetable() const = 0;

	/** Tient sa garde (Brèche) : il provoque les monstres proches, qui le visent en priorité. */
	virtual bool IsHoldingGuard() const { return false; }
};
