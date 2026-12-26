#pragma once

#include "CoreMinimal.h"
#include "Enemies/BSEnemyFx.h"
#include "Enemies/BSLateAttack.h"
#include "GameFramework/Actor.h"
#include "BSEliteEcho.generated.h"

/** Entaille du Rémanent : bande au sol, alerte, un seul coup. */
struct BESTSLAYER_API FBSEliteEchoSpec
{
	FBSAttackZone Zone;
	float WarnS = 0.9f;
	/** Montée des vagues comprise ; 0 : image seule (écran d'un invité). */
	float Damage = 0.f;
	float KnockbackMS = 4.f;
	FName DamageType = TEXT("faille");
};

/**
 * Le sol se souvient du coup d'un Élite Rémanent : une fente violette s'ouvre là où il vient de frapper, puis frappe à son
 * tour. Vit sans lui. Pas fixe de 1/60 s ; blesse les héros seulement.
 */
UCLASS(NotBlueprintable)
class BESTSLAYER_API ABSEliteEcho : public AActor
{
	GENERATED_BODY()

public:
	ABSEliteEcho();
	static ABSEliteEcho* Leave(UWorld* World, const FBSEliteEchoSpec& Spec, AActor* SourceElite);
	/** Un pas fixe ; public pour les tests. */
	void StepEcho(float Dt);
	virtual void Tick(float DeltaSeconds) override;

protected:
	virtual void BeginPlay() override;
	virtual void EndPlay(const EEndPlayReason::Type EndPlayReason) override;

private:
	void Strike();
	void Hide();

	FBSEliteEchoSpec Echo;
	FBSFloorPatch Ground;
	TWeakObjectPtr<AActor> SourceActor;
	FName SourceId;
	float Seconds = 0.f;
	float Accumulated = 0.f;
	bool bStruck = false;
	bool bShown = false;
};
