#pragma once

#include "CoreMinimal.h"
#include "Presentation/BSDissolveSkin.h"
#include "Presentation/BSEndShot.h"
#include "Presentation/BSFallShot.h"
#include "Subsystems/WorldSubsystem.h"
#include "Waves/BSWaveDirector.h"
#include "BSEndStage.generated.h"

class ABSBossBase;
class ABSEnemyBase;
class ACameraActor;
class APawn;
class APlayerController;
class UMaterialInterface;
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
	/** Une caméra de cinéma tient l'image : chute du boss final, puis plan de fin. */
	bool IsFilming() const { return bActive || FallCamera.IsValid(); }
	/** Attente avant l'écran de fin (s, temps réel) : le moment se regarde d'abord. Négatif : pas de mise en scène. */
	float GetBeatS() const { return bActive ? BeatS : -1.f; }
	/** Vrai si le joueur peut déjà passer la scène (réglage end_stage > skip_after_s). */
	bool CanSkip() const { return bActive && Age >= SkipAfterS; }

protected:
	virtual bool DoesSupportWorldType(const EWorldType::Type WorldType) const override;

private:
	struct FFading
	{
		TWeakObjectPtr<ABSEnemyBase> Enemy;
		FBSDissolveSkin Skin;
		FBSDissolveBreath Breath;
		float At = 0.f;
		bool bStarted = false;
	};
	TArray<FFading> Fading;
	FBSVfxSheet Look;
	/** Plan suivi : celui de Look, ou le plan large quand le héros est à terre. */
	FBSVfxSheet ShotLook;
	FBSEndMotes Air;
	/** Réglages de l'image, interpolés à la main : le poids du post-traitement reste à 1, sinon la netteté passerait par zéro. */
	struct FGrade
	{
		float Saturation = 1.f, Mix = 0.f, Vignette = 0.4f, VignetteBase = 0.4f, Fstop = 0.f, InS = 1.f;
		FLinearColor Lift = FLinearColor(0.f, 0.f, 0.f);
	};
	FGrade Grade;
	/** Gardé en mémoire dès le début de la partie : la première mort ne charge rien. */
	UPROPERTY(Transient) TObjectPtr<UMaterialInterface> DissolveMaster;
	TArray<TWeakObjectPtr<AActor>> Bulky;
	FBSEndShot Shot;
	TWeakObjectPtr<ACameraActor> Camera;
	TWeakObjectPtr<APlayerController> Watcher;
	TArray<TWeakObjectPtr<UPointLightComponent>> Lamps;
	TArray<FVector> LampOffsets;
	TArray<float> LampPower;

	bool bActive = false;
	bool bWonStage = false;
	bool bHeroDown = false;
	bool bFeedBound = false;
	bool bVariantPlayed = false;
	float Age = 0.f;
	double LastRealS = 0.0;
	float BeatS = 0.f;
	float SkipAfterS = 0.8f;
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
	void LoadGrade();
	/** K : 0 image de jeu, 1 étalonnage complet. */
	void GradeCamera(ACameraActor& View, float K, float FocusCm) const;
	/** Part du plan libre entre la visée et l'œil : décor, puis corps des boss. */
	/** bFrank : la dépouille compte en entier (choix du plan) ; sinon elle ne rapproche pas l'œil sous une distance lisible. */
	float FreeView(const FVector& Aim, const FVector& Eye, bool bFrank) const;
	/** Contourne le boss vaincu ou une machine : premier lacet dégagé. */
	void ChooseSide();
	/** Pieds du héros, ramenés au sol s'il est en l'air. */
	FVector GroundedFeet() const;
	/** Un boss abattu tombe sur le héros : il l'écarte de sa dépouille, sans traverser un mur. PushCm : chemin permis à cette image. */
	void ClearCorpse(float PushCm) const;
	void Dissolve(const FVector& Feet);
	void TickDissolve();
	void TickCamera(float Dt);
	void TickLight() const;
	void TickHero();
	/** Le directeur fige les ennemis : ceux qui tombaient déjà finissent de disparaître. */
	void ThawCorpses() const;

	// --- Chute du boss final ---
	FBSFallShot::FRules FallRules;
	FBSFallShot::FScene FallScene;
	FBSFallShot::FPlace FallPlace;
	TWeakObjectPtr<ACameraActor> FallCamera;
	bool bFallRead = false;
	/** Ce plan a déjà été tenté pour cette chute. */
	bool bFallTried = false;
	bool bFallStill = false;
	float FallAge = 0.f;
	/** Part du recul voulu que laissent les murs, adoucie ; 0 : plan pas encore commencé. */
	float FallShare = 0.f;

	/** Boss final abattu par cette partie, tant qu'il tombe ; nul sinon. */
	const ABSBossBase* FallingBoss() const;
	void TickFall(float Dt);
	bool PlaceFall(APlayerController& PC, const ABSBossBase& Boss);
	/** Part de vue libre d'une pose : murs entre le boss et l'œil, puis héros et pieds du boss visibles. */
	float FallView(const FBSEndShot::FPose& Pose, FVector& OutEye, float& OutShare) const;
	void EndFall(bool bGiveBack);
};
