#pragma once

#include "CoreMinimal.h"
#include "Enemies/BSEnemyBase.h"
#include "Enemies/BSEnemyBody.h"
#include "Enemies/BSEnemyCues.h"
#include "Enemies/BSEnemyFx.h"
#include "Enemies/BSEnemySpecialBrains.h"
#include "BSEnemySpecials.generated.h"

class UPointLightComponent;
class UProceduralMeshComponent;

/*
 * Fissureur, Soigneur et Volant : les trois ennemis des étapes 2 à 4 (GDD IA ennemie, § Les types). Les décisions sont dans
 * BSEnemySpecialBrains.h (logique pure, testée dans le cloud), les images dans BSEnemyFx.h ; ici, ce qui touche le monde.
 */

/**
 * Fissureur (fissureur.gd) : s'enfonce sous terre (hors d'atteinte), file vers le héros en ouvrant des fissures devant lui,
 * puis ressort vulnérable. Contre : l'interrompre quand il s'enfonce, sortir du couloir annoncé, le punir à la sortie.
 */
UCLASS(Blueprintable)
class BESTSLAYER_API ABSFissureur : public ABSEnemyBase
{
	GENERATED_BODY()

public:
	ABSFissureur();

	/** Sous terre : ni touchable, ni visible, ni ciblable. */
	virtual bool IsInvulnerableNow() const override { return Phase == EBSEnemyPhase::Active && !IsLateAttacking(); }
	virtual void Tick(float DeltaSeconds) override;
	virtual float StepBodyLift(float Dt) override;
	/** Enfoncement du corps : 0 à la surface, 1 sous terre. */
	UFUNCTION(BlueprintPure, Category = "Best Slayer|Fissureur") float GetDepth() const { return Ground.Depth; }
	/** Fissures ouvertes ou annoncées. */
	UFUNCTION(BlueprintPure, Category = "Best Slayer|Fissureur") int32 GetFissureCount() const { return Fissures.Num(); }
	virtual TArray<FBSAttackZone> DangerZones() const override;

protected:
	virtual void SetupFromData(const FBSEnemyData& InData) override;
	virtual FVector Think(float Dt) override { return RunBrain(Brain, Dt); }
	virtual void PerformAction(const FBSEnemyIntent& Intent) override;
	virtual void OnPhaseEntered(EBSEnemyPhase NewPhase) override;
	virtual void OnStep(float Dt) override;
	virtual void OnExitBegun() override { CloseFissures(); }
	virtual void DrawOmen(const FVector& Camera, float EnergyRef, FBSVfxMesh& Glow, FBSVfxMesh& Dust) const override;

	virtual void PerformLate(const FBSEnemyIntent& Intent) override;
	virtual void ShowLateRelease() override;
	/** Il ressort après une plongée (flaque de l'Élite incendiaire). */
	virtual void OnEmerged() {}
	/** Il disparaît sous terre ou reparaît (étiquette de l'Élite). */
	virtual void OnBuried(bool bBuried) {}
	/**
	 * Annonce une fissure : dalles, lueur, éruption et braises suivent seules. bShowOnly : l'image sans les dégâts (écran
	 * d'un invité, où l'hôte est seul à frapper).
	 */
	void OpenFissure(const FBSFissure& Zone, int32 Seed, bool bShowOnly);

	FBSFissureurBrain Brain;

private:
	struct FOpenFissure
	{
		FBSFissure Zone;
		/** Relief sous le couloir, lu une fois à l'annonce. */
		FBSFloorPatch Floor;
		int32 Seed = 0;
		float CrustLeft = 0.f;
		float EmberLeft = 0.f;
		int32 EmberBeat = 0;
		/** Montrée sans frapper. */
		bool bShowOnly = false;
		/** Déjà frappés par le front : une fois par héros et par fissure. */
		TArray<TWeakObjectPtr<AActor>> Struck;
	};
	TArray<FOpenFissure> Fissures;
	BSEnemyFx::FFissureLook Look;
	int32 FissuresMade = 0;
	/** Dalles du sol que ses fissures soulèvent, dans la matière du sol lui-même. */
	UPROPERTY(VisibleAnywhere, Category = "Best Slayer|Fissureur")
	TObjectPtr<UProceduralMeshComponent> Slabs;
	int32 SlabVertices = 0;
	FBSFissureurBody Ground;
	float TrailLeft = 0.f;
	bool bBuriedNow = false;
	/** Ressorti dans quelqu'un : il le traverse encore, le temps qu'ils se séparent. */
	bool bSlippingOut = false;

	void SetBuried(bool bBuried);
	void SlipOut();
	void StepFissures(float Dt);
	/** Toutes ses fissures s'éteignent, dalles comprises. */
	void CloseFissures();
	void Dig(EBSEnemyCue Kind, float Strength);
	/** Repère et matière du sol visible sous lui (dalles). */
	void DressSlabs();
	void DrawSlabs();
};

/**
 * Soigneur (soigneur.gd) : reste derrière la horde, fuit le héros, et rend des PV aux alliés les plus blessés. Contre : le
 * repérer à sa lanterne et à sa colonne nacrée, l'interrompre ou l'abattre en premier.
 */
UCLASS(Blueprintable)
class BESTSLAYER_API ABSSoigneur : public ABSEnemyBase
{
	GENERATED_BODY()

public:
	ABSSoigneur();

	/** Hauteur de la lanterne au-dessus des pieds (cm) quand le modèle n'a pas d'os « Lantern » (soigneur.gd : 2,4 m). */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Best Slayer|Soigneur")
	float LanternHeightCm = 240.f;

	/** Bout de la perche : départ de la colonne et des filaments. */
	UFUNCTION(BlueprintPure, Category = "Best Slayer|Soigneur") FVector GetLantern() const;

protected:
	virtual void SetupFromData(const FBSEnemyData& InData) override;
	virtual FVector Think(float Dt) override { return RunBrain(Brain, Dt); }
	virtual void FillSense(FBSEnemySense& Sense) override;
	virtual void PerformAction(const FBSEnemyIntent& Intent) override;
	virtual void OnPhaseEntered(EBSEnemyPhase NewPhase) override;
	virtual void OnStep(float Dt) override;
	virtual void OnExitBegun() override { Cares.Reset(); GlowK = 0.f; }
	virtual void DrawOmen(const FVector& Camera, float EnergyRef, FBSVfxMesh& Glow, FBSVfxMesh& Dust) const override;

	virtual void PerformLate(const FBSEnemyIntent& Intent) override;
	virtual void ShowLateRelease() override;
	/** L'impulsion est partie (flaque de l'Élite incendiaire). */
	virtual void OnPulse() {}

	FBSSoigneurBrain Brain;

private:
	/** Lumière de la lanterne : faible en marche, elle monte avec le soin. */
	UPROPERTY(VisibleAnywhere, Category = "Best Slayer|Soigneur")
	TObjectPtr<UPointLightComponent> Lamp;
	/** Cibles du soin en cours, choisies au début de la préparation. */
	TArray<TWeakObjectPtr<ABSEnemyBase>> Cares;
	FLinearColor HealColor = FLinearColor(0.8f, 1.f, 0.92f);
	/** Intensité affichée : monte avec la préparation, s'éteint en un tiers de seconde. */
	float GlowK = 0.f;
	/** Fil tendu : heure (AIClock) à laquelle chaque héros peut de nouveau être brûlé. */
	TMap<TWeakObjectPtr<AActor>, float> WireBurns;

	/** Tous les ennemis du monde, décrits pour BSHealRules ; OutActors suit les mêmes rangs. */
	void Survey(TArray<FBSPatient>& OutPatients, TArray<ABSEnemyBase*>& OutActors) const;
	FBSPatient Describe(const ABSEnemyBase& Enemy) const;
};

/**
 * Volant (volant.gd) : tourne en l'air autour du héros, se cabre, puis pique en ligne droite sur le point annoncé et reste au
 * sol un instant. Contre : l'interrompre en l'air, quitter la ligne, le frapper au sol (dégâts augmentés).
 */
UCLASS(Blueprintable)
class BESTSLAYER_API ABSVolant : public ABSEnemyBase
{
	GENERATED_BODY()

public:
	ABSVolant();

	virtual bool IsFlying() const override { return true; }
	virtual float GetModelTopCm() const override { return WingTopCm; }
	/** Abattu en l'air, son corps tombe. */
	virtual float StepBodyLift(float Dt) override;
	virtual FString StepBodyClip(bool bFinished, bool& bOutHold, bool& bOutLoop) override;
	/** Orbite, préparation, piqué, au sol ou remontée. */
	EBSVolantStage GetStage() const { return IsLateAttacking() ? EBSVolantStage::Orbit : Brain.Stage(Phase, PhaseTime); }
	/** Cloué au sol : la fenêtre de punition. */
	UFUNCTION(BlueprintPure, Category = "Best Slayer|Volant") bool IsGrounded() const { return GetStage() == EBSVolantStage::Ground; }
	virtual TArray<FBSAttackZone> DangerZones() const override;

protected:
	virtual void SetupFromData(const FBSEnemyData& InData) override;
	virtual FVector Think(float Dt) override { return RunBrain(Brain, Dt); }
	virtual FVector NoTarget(float Dt) override;
	virtual void FillSense(FBSEnemySense& Sense) override;
	virtual void PerformAction(const FBSEnemyIntent& Intent) override;
	virtual void OnPhaseEntered(EBSEnemyPhase NewPhase) override;
	virtual void OnStep(float Dt) override;
	virtual float VerticalSpeedCm() const override;
	virtual float IncomingMultiplier(const FVector& From, bool bArea) const override;
	virtual void DrawOmen(const FVector& Camera, float EnergyRef, FBSVfxMesh& Glow, FBSVfxMesh& Dust) const override;

	/** Pointe des ailes relevées en vol, au-dessus des pieds (cm) ; cabré, il monte à 251, dans la marge de l'étiquette. */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Best Slayer|Volant")
	float WingTopCm = 225.f;

	virtual FVector LateOrigin() const override;
	virtual void PerformLate(const FBSEnemyIntent& Intent) override;
	/** Il touche le sol au bout d'un piqué (flaque de l'Élite incendiaire). */
	virtual void OnDiveLanded() {}
	/** Piqué au sol, en dalles brisées, de l'annonce à la fin du vol : tout ce qu'il touche (BSDangerRules::OfDive). */
	void DrawDiveBand(FVector From, const FVector& Aim, float Share, const BSEnemyFx::FView& View, FBSVfxMesh& Glow) const;

	FBSVolantBrain Brain;

private:
	mutable FBSFloorPatch DiveFloor;
	BSEnemyFx::FDiveLook Look;
	float LineTargetCm = 100.f;
	float StreakFadeS = 0.35f;
	float StreakFade = 0.f;
	float GroundZ = 0.f;
	bool bDiving = false;
	/** Chute de la dépouille : descente faite (cm, négative) et vitesse (cm/s). */
	float FallLift = 0.f;
	float FallSpeed = 0.f;
	bool bCorpseLanded = false;
	FBSVolantBody GroundBody;
	float BodyHealth = 0.f;
	/** Héros déjà touchés par ce piqué. */
	TArray<TWeakObjectPtr<AActor>> Struck;

	void ProbeGround();
	/** Centre du corps au-dessus des pieds, dans les coordonnées du monde. */
	FVector BodyCentre(const FVector& Feet) const;
};
