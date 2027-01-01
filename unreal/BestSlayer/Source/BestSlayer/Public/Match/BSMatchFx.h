#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "Presentation/BSCombatFxSim.h"
#include "BSMatchFx.generated.h"

class UBSDamageNumbersWidget;
class UBSMatchHeroRig;
class UPointLightComponent;
class UProceduralMeshComponent;
struct FBSMatchHit;

/**
 * Impacts de Sévère, Demain-9 et Brèche : éclat, étincelles, lumière brève, traînée des coups de pied et chiffres de
 * dégâts, avec les mêmes réglages que ceux du Fantassin (ABSCombatFx, qui n'écoute que lui et les morts d'ennemis).
 * La couleur suit le type de dégâts : orange feu, violet faille, bleu foudre, acier pour le physique.
 */
UCLASS(NotBlueprintable)
class BESTSLAYER_API ABSMatchFx : public AActor
{
	GENERATED_BODY()

public:
	ABSMatchFx();
	virtual void Tick(float DeltaSeconds) override;
	/** Chiffre seul, sans impact : l'hôte confirme un coup que l'invité a déjà vu porter. */
	void ShowNumber(const AActor& Target, int32 Damage, bool bCrit, FName Type, float BlockedWithinS = 0.f, bool bItem = false);

protected:
	virtual void BeginPlay() override;
	virtual void EndPlay(const EEndPlayReason::Type EndPlayReason) override;

private:
	void Bind();
	void ShowHit(const FBSMatchHit& Hit);
	void ShowSwing(const FVector& Dir, float ReachCm, float HalfAngleDeg, int32 Step);
	void ShowHurt(const FVector& From);
	void Flash(const FVector& At, float Energy, const FLinearColor& Color);
	void PushMesh();

	UPROPERTY() TObjectPtr<UProceduralMeshComponent> Mesh;
	UPROPERTY() TArray<TObjectPtr<UPointLightComponent>> Lights;
	UPROPERTY() TObjectPtr<UBSDamageNumbersWidget> NumbersWidget;
	TWeakObjectPtr<UBSMatchHeroRig> Rig;
	TArray<float> LightAges;
	TArray<float> LightPeaks;
	int32 NextLight = 0;
	FBSCombatFxConfig Config;
	FBSCombatFxSim Sim;
	FBSDamageNumbers Numbers;
	FBSFxMesh Buffer;
	bool bDrawn = false;
};
