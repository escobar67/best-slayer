#pragma once

#include "CoreMinimal.h"
#include "Presentation/BSDissolveSkin.h"
#include "Presentation/BSEndShot.h"
#include "Subsystems/WorldSubsystem.h"
#include "Waves/BSWaveDirector.h"
#include "BSEndStage.generated.h"

class ABSEnemyBase;
class ACameraActor;
class APawn;
class APlayerController;
class UPointLightComponent;

/**
 * Fin de partie mise en scène, quel que soit le mode de jeu : la partie est jouée et figée, la caméra quitte l'épaule du
 * héros et vient le cadrer. Victoire : ennemis restants qui se défont en vague, contre-jour doré, braises qui montent,
 * image chaude. Défaite : il finit de tomber, la caméra descend sur lui, lumière froide et cendres. Portage de
 * `victory_stage.gd` ; réglages : `feedback.json > victory_stage` et `defeat_stage`, `presentation.json > end_stage`.
 *
 * Présentation (ADR-0005) : aucune règle ne change. Écoute seul UBSMatchFeed. « bs.End.Staging 0 » garde la caméra de jeu.
 */
UCLASS()
class BESTSLAYER_API UBSEndStage : public UTickableWorldSubsystem
{
	GENERATED_BODY()

public:
	virtual void Tick(float DeltaTime) override;
	virtual TStatId GetStatId() const override;
	virtual bool IsTickableWhenPaused() const override { return true; }
	virtual void Deinitialize() override;

	/** Lance la fin sur le héros local (sans effet si elle court déjà) ; faux si rien n'est à montrer. */
	bool Begin(bool bWon);
	/** Rend la caméra de jeu, lumières et braises éteintes (essai par la console, retour au hub). */
	void Stop();
	bool IsActive() const { return bActive; }
	/** Attente avant l'écran de fin (s, temps réel) : le moment se regarde d'abord. Négatif : pas de mise en scène. */
	float GetBeatS() const { return bActive ? BeatS : -1.f; }

protected:
	virtual bool DoesSupportWorldType(const EWorldType::Type WorldType) const override;

private:
	struct FFading
	{
		TWeakObjectPtr<ABSEnemyBase> Enemy;
		FBSDissolveSkin Skin;
		float At = 0.f;
		bool bStarted = false;
	};
	TArray<FFading> Fading;
	FBSVfxSheet Look;
	FBSEndShot Shot;
	TWeakObjectPtr<ACameraActor> Camera;
	TWeakObjectPtr<APlayerController> Watcher;
	TArray<TWeakObjectPtr<UPointLightComponent>> Lamps;
	TArray<FVector> LampOffsets;
	TArray<float> LampPower;

	bool bActive = false;
	bool bWonStage = false;
	bool bFeedBound = false;
	bool bVariantPlayed = false;
	float Age = 0.f;
	double LastRealS = 0.0;
	float BeatS = 0.f;
	float Room = 1.f;
	/** Réglages propres à Unreal (presentation.json > end_stage). */
	FBSFlatJson Scene;
	TWeakObjectPtr<APawn> HeroPawn;
	/** Clip de victoire du héros (heroes/<id>.json > poses > victory_variant), et la fin de ce clip. */
	FString VariantClip;
	float VariantEnd = -1.f;

	void HandlePhase(EBSMatchPhase NewPhase, int32 Wave);
	bool PlaceCamera(APlayerController& PC, const APawn& Hero);
	void PlaceLamps(AActor& Holder);
	void GradeCamera(ACameraActor& View) const;
	void Dissolve(const FVector& Feet);
	void TickDissolve();
	void TickCamera(float Dt);
	void TickLight() const;
	void TickHero();
	/** Le directeur fige les ennemis : ceux qui tombaient déjà finissent de disparaître. */
	void ThawCorpses() const;
};
