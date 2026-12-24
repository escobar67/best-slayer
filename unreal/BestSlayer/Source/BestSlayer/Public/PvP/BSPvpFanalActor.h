#pragma once

#include "Combat/BSHittable.h"
#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "PvP/BSDebordementRules.h"
#include "PvP/BSPvpFanalModel.h"
#include "BSPvpFanalActor.generated.h"

struct FBSDebordementLayout;
class ABSPvpEffects;
class UPointLightComponent;
class UProceduralMeshComponent;

/** Coup d'un héros sur un Fanal : le directeur juge et rend les PV retirés (0 : refusé). */
DECLARE_DELEGATE_RetVal_TwoParams(float, FBSOnPvpFanalStruck, EBSPvpTeam /*Fanal*/, AActor* /*Attaquant*/);

/**
 * Fanal d'une équipe (portage de `fanal.gd` et `fanal_look.gd`) : le vrai modèle du jeu, lu dans le dépôt, ses
 * collisions, ses lampes et sa pose animée. Il ne décide rien : le directeur lui pousse PV et pression, et juge les
 * coups. Seul un héros adverse le blesse, Brèches ouvertes (GDD multijoueur-pvp D2 R5).
 */
UCLASS(NotBlueprintable)
class BESTSLAYER_API ABSPvpFanal : public AActor, public IBSHittable
{
	GENERATED_BODY()

public:
	ABSPvpFanal();

	/** Pose le Fanal de InTeam à sa place dans l'arène. À appeler une fois, après l'apparition. */
	void Raise(EBSPvpTeam InTeam, const FBSDebordementLayout& Layout, const FBSFanalLookConfig& InLook);

	EBSPvpTeam GetTeam() const { return Team; }
	bool IsFallen() const { return bFallen; }
	/** Flamme de veille, en haut de la tour ; l'acteur, lui, est au pied (AddColliders l'y déplace). */
	FVector GetFlamePoint() const;
	/** PV restants (0 à 1) et pression de sa moitié (monstres pondérés / seuil). */
	void SetState(float HealthRatio, float Pressure);
	/** Vrai tant qu'un coup peut compter : Brèches ouvertes, tour debout. */
	void SetOpen(bool bInOpen) { bOpen = bInOpen; }
	/** Un coup a compté. */
	void Flinch() { Animator.Hit(); }
	void Fall();
	/** Écran de fin : flamme haute, ou soufflée. */
	void SetVigil(bool bLit) { Animator.SetVigil(bLit); }

	FBSOnPvpFanalStruck OnStruck;

	virtual int32 ReceiveHeroHit(const FBSHitPacket& Packet) override;
	virtual bool CanReceiveHeroHit() const override { return bOpen && !bFallen; }
	virtual bool CanReceiveHitFrom(const AActor& Attacker) const override;
	virtual bool GetStrikePoint(const FVector& From, FVector& OutAt) const override;
	virtual bool IsStone() const override { return true; }
	virtual void Tick(float DeltaSeconds) override;

private:
	EBSPvpTeam Team = EBSPvpTeam::Rouge;
	bool bOpen = false;
	bool bFallen = false;
	bool bCrumbled = false;
	float LastPressure = 0.f;
	/** Rayon du fût (cm). */
	float DrumCm = 0.f;
	FBSFanalLookConfig Look;
	FBSFanalModel Model;
	FBSFanalAnimator Animator;

	/** Un maillage par groupe mobile du modèle, dans l'ordre d'EBSFanalGroup. */
	UPROPERTY() TArray<TObjectPtr<UProceduralMeshComponent>> Groups;
	UPROPERTY() TObjectPtr<UPointLightComponent> FlameLamp;
	UPROPERTY() TObjectPtr<UPointLightComponent> RiftLamp;
	UPROPERTY() TObjectPtr<UPointLightComponent> PoolLamp;
	UPROPERTY() TObjectPtr<UPointLightComponent> FillLamp;
	UPROPERTY() TObjectPtr<UPointLightComponent> RimLamp;
	TWeakObjectPtr<ABSPvpEffects> Effects;

	void AddColliders(const FBSDebordementLayout& Layout);
	void AddMeshes();
	void ApplyPose();
};
