#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "PvP/BSPvpEndShow.h"
#include "BSPvpEndStage.generated.h"

class ABSPvpDirector;
class ABSPvpEffects;
class ACameraActor;
class ACharacter;
class UPointLightComponent;
class USpotLightComponent;

/**
 * Scène de l'écran de fin du Débordement : mon vrai Fanal, tel que la partie l'a laissé, les gagnants debout devant lui, les miens à terre si j'ai perdu,
 * lumière chaude ou froide. Présentation seule : la mise en scène est dans FBSPvpEndShow. ABSPvpHud le pose au centre de
 * l'arène quand le tableau de fin s'ouvre ; il part avec la carte.
 */
UCLASS(NotBlueprintable)
class BESTSLAYER_API ABSPvpEndStage : public AActor
{
	GENERATED_BODY()

public:
	ABSPvpEndStage();
	virtual ~ABSPvpEndStage() override;

	/** À appeler une fois, partie finie. Faux : rien n'est changé, la caméra du joueur reste. bMotion faux : caméra fixe. */
	bool Build(ABSPvpDirector& Director, EBSPvpEndResult Result, bool bMotion);

	virtual void Tick(float DeltaSeconds) override;

	/** Le tableau entre : l'image se redresse au-dessus de lui, en douceur. */
	void RaiseFor(bool bTable) { bRaised = bTable; }
	/** Signes et noms à poser sur les héros, pour l'image en cours ; Name porte l'identifiant du héros. */
	TArray<FBSPvpEndName> GetNames() const;
	/** Durée de la scène nue (s). */
	float GetTitleDelay() const { return Show ? Show->Cfg.TitleDelayS : 0.f; }
	float GetTableDelay() const { return Show ? Show->Cfg.TableDelayS : -1.f; }

protected:
	virtual void EndPlay(const EEndPlayReason::Type EndPlayReason) override;

private:
	/** Un héros posé sur la scène, debout ou à terre. */
	struct FPosed
	{
		TWeakObjectPtr<ACharacter> Body;
		FString HeroId;
		FBSPvpEndActor Place;
		bool bLocal = false;
		/** Geste de mort, joué d'un trait sous le noir : il est déjà à terre quand l'image vient. */
		FString DownClip;
		/** Geste de victoire : son nom, dû, attente de son tour (l'un après l'autre), puis temps restant (s). */
		FString GestureClip;
		bool bGesture = false;
		float GestureWait = 0.f;
		float GestureLeft = -1.f;
	};
	void PlaceCamera();
	void Grade(ACameraActor& Lens) const;
	/** Geste de victoire de chacun : lancé dès que son modèle est prêt, puis il reprend sa garde. */
	void StepGesture(FPosed& W, float Dt);

	UPROPERTY(VisibleAnywhere, Category = "Best Slayer|PvP") TObjectPtr<USceneComponent> Center;
	UPROPERTY(Transient) TArray<TObjectPtr<USpotLightComponent>> KeyLamps;
	UPROPERTY(Transient) TArray<TObjectPtr<USpotLightComponent>> RimLamps;
	UPROPERTY(Transient) TObjectPtr<UPointLightComponent> WashLamp;

	TUniquePtr<FBSPvpEndShow> Show;
	TArray<FPosed> Posed;
	TWeakObjectPtr<ACameraActor> Camera;
	TWeakObjectPtr<ABSPvpEffects> Effects;
	float CdPerEnergy = 14.f;
	bool bRaised = false;
	float Raise = 0.f;
};
