#pragma once

#include "CoreMinimal.h"
#include "Match/BSMatchHeroes.h"
#include "BSTrainingHeroes.generated.h"

/*
 * Les quatre héros du tutoriel et de l'Entraînement : ceux de la partie, avec une protection que l'on pose et retire
 * (BSTrainingHeroes::SetShield). Protégé, aucun coup ne porte. La stat « damage_taken_mult » s'arrête à 0,25 : elle ne
 * suffit pas. Rien d'autre ne change : ce qu'on apprend ici est ce qu'on joue.
 */

UCLASS(NotBlueprintable)
class BESTSLAYER_API ABSTrainingFantassin : public ABSMatchFantassin
{
	GENERATED_BODY()
public:
	virtual float ReceiveEnemyHit(const FBSEnemyHitPacket& Packet) override;
};

UCLASS(NotBlueprintable)
class BESTSLAYER_API ABSTrainingSevere : public ABSMatchSevere
{
	GENERATED_BODY()
public:
	virtual float ReceiveEnemyHit(const FBSEnemyHitPacket& Packet) override;
};

UCLASS(NotBlueprintable)
class BESTSLAYER_API ABSTrainingDemain9 : public ABSMatchDemain9
{
	GENERATED_BODY()
public:
	virtual float ReceiveEnemyHit(const FBSEnemyHitPacket& Packet) override;
};

UCLASS(NotBlueprintable)
class BESTSLAYER_API ABSTrainingBreche : public ABSMatchBreche
{
	GENERATED_BODY()
public:
	virtual float ReceiveEnemyHit(const FBSEnemyHitPacket& Packet) override;
};

namespace BSTrainingHeroes
{
	/** Classe d'un héros du jeu ; nullptr si l'identifiant est inconnu. */
	BESTSLAYER_API UClass* ClassFor(const FString& HeroId);
	/** Pose ou retire la protection. */
	BESTSLAYER_API void SetShield(AActor* Hero, bool bOn);
	BESTSLAYER_API bool HasShield(const AActor* Hero);
}
