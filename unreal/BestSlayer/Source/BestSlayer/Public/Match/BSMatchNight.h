#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "Match/BSMatchShow.h"
#include "BSMatchNight.generated.h"

class ABSMatchDirector;
class UDirectionalLightComponent;
class UExponentialHeightFogComponent;
class UMaterialInstanceDynamic;
class UPointLightComponent;
class UPostProcessComponent;
class USkyLightComponent;

/**
 * Mutateur « Nuit Néon » : l'arène plonge dans le noir et les ennemis luisent. Assombrit les lumières de l'arène en place
 * (soleil ou lune, ciel, brume, exposition, ciel peint) en partant de leurs réglages, sans rien savoir de l'arène, et
 * suit le héros et les ennemis les plus proches avec des lampes. Aucune règle du jeu ne change.
 */
UCLASS(NotBlueprintable)
class BESTSLAYER_API ABSMatchNight : public AActor
{
	GENERATED_BODY()

public:
	ABSMatchNight();

	/** La nuit tombe en FadeS secondes sur l'arène de Director. */
	static ABSMatchNight* Fall(ABSMatchDirector& Director, const FBSFlatJson& MutatorsJson, const FBSFlatJson& BossesJson, float FadeS = 1.5f);
	/** La même nuit dans l'arène d'un invité, qui n'a pas de directeur : suit HeroBody et les ennemis présents dans le monde. */
	static ABSMatchNight* FallFor(UWorld& World, AActor& HeroBody, const FBSFlatJson& MutatorsJson, const FBSFlatJson& BossesJson, float FadeS = 1.5f);
	virtual void Tick(float DeltaSeconds) override;

private:
	/** Relève les lumières de l'arène et leurs valeurs de jour. */
	void Gather();
	void Dim(float K);
	void TickLamps(float Dt);
	UPointLightComponent* MakeLamp(float RangeCm);
	FLinearColor GlowOf(const AActor& Foe);

	struct FSun { TWeakObjectPtr<UDirectionalLightComponent> Light; float Day = 0.f; };
	struct FSky { TWeakObjectPtr<USkyLightComponent> Light; float Day = 0.f; };
	struct FFog { TWeakObjectPtr<UExponentialHeightFogComponent> Fog; float Density = 0.f; FLinearColor Color = FLinearColor(0.f, 0.f, 0.f); FLinearColor Albedo = FLinearColor(0.f, 0.f, 0.f); };
	struct FEye { TWeakObjectPtr<UPostProcessComponent> Volume; float Day = 0.f; };
	struct FPaint { FName Name; FLinearColor Day = FLinearColor(0.f, 0.f, 0.f); };
	struct FRebound { TWeakObjectPtr<UPointLightComponent> Light; float Day = 0.f; };
	TArray<FSun> Suns;
	TArray<FRebound> Rebounds;
	TArray<FSky> Skies;
	TArray<FFog> Fogs;
	TArray<FEye> Eyes;
	UPROPERTY(Transient) TArray<TObjectPtr<UMaterialInstanceDynamic>> SkyPaints;
	/** Matières à part de jour (« Nuit ») : ciel et brume de La Fonderie. */
	UPROPERTY(Transient) TArray<TObjectPtr<UMaterialInstanceDynamic>> Glows;
	/** Couleurs de jour de chaque matériau du ciel peint, dans l'ordre de SkyPaints. */
	TArray<TArray<FPaint>> SkyColors;
	/** Part que la capture du ciel perd d'elle-même. */
	float Captured = 1.f;

	UPROPERTY(Transient) TObjectPtr<UPointLightComponent> HeroLamp;
	UPROPERTY(Transient) TArray<TObjectPtr<UPointLightComponent>> Lamps;
	FBSMatchLampPool Pool;
	TMap<FName, FLinearColor> BossColors;
	TWeakObjectPtr<ABSMatchDirector> Match;
	/** Héros éclairé quand il n'y a pas de directeur. */
	TWeakObjectPtr<AActor> Lone;
	FBSMatchNightTuning Tuning;
	float FadeTime = 1.5f;
	float Age = 0.f;
	float CandelaPerEnergy = 12.f;
	bool bSettled = false;
};
