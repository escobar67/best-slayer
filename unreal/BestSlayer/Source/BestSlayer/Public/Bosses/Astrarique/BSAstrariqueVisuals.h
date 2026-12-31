#pragma once

#include "Bosses/Astrarique/BSAstrariqueLogic.h"
#include "Components/SceneComponent.h"
#include "CoreMinimal.h"
#include "BSAstrariqueVisuals.generated.h"

class ABSAstrarique;
class UMaterialInstanceDynamic;
class UMaterialInterface;
class UPointLightComponent;
class UProceduralMeshComponent;
class UStaticMesh;
class UStaticMeshComponent;

/**
 * Effets de l'Astrarique, sans Blueprint ni asset neuf (formes du moteur, matériaux M_Orb et M_TelegraphOverlay de
 * unreal/tools/setup_play_materials.py) :
 *  - coque de garde violette, présente fermée, éclat à l'ouverture et à chaque coup encaissé fermé ;
 *  - Orbites : bandes au sol à la portée exacte, lunes sombres cernées de violet qui s'en lèvent, traînée courbe et courte ;
 *  - Pendule : le poids suspendu à son fil, qui passe au milieu de la ligne à l'instant du coup ;
 *  - Alignement : une colonne de lumière par marque, un fil de visée, puis le laser ;
 *  - Cadran : quartiers semés d'éclats, front qui avance avec le télégraphe, gerbe de pierres et de braises à la détonation ;
 *  - chaque coup au sol laisse une fissure brève et jette des débris ; mort en éclats de Faille.
 * Présentation seulement : lit le boss à chaque image et ne décide rien. Les zones au sol des autres attaques passent par
 * ABSBossBase::Zones.
 */
UCLASS(ClassGroup = "Best Slayer", meta = (BlueprintSpawnableComponent))
class BESTSLAYER_API UBSAstrariqueVisuals : public USceneComponent
{
	GENERATED_BODY()

public:
	UBSAstrariqueVisuals();

	/** Faux : un Blueprint dessine tout lui-même (événements et accesseurs d'ABSAstrarique). */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Best Slayer|Présentation")
	bool bShowEffects = true;

	/** Branche les effets sur le boss, une fois ses données lues. */
	void Begin(ABSAstrarique& InBoss);
	/** Les quartiers de l'étape Stage détonent maintenant. */
	void DialBlast(int32 Stage);
	/** Une ligne vient de frapper (Pendule, laser) : fissure, pierres et braises tout du long. */
	void LineBlast(const FVector& From, const FVector& Dir, float LengthCm, float Power);
	/** Changement de phase : la coque éclate et le sol s'éclaire. */
	void PhasePulse();
	/** Vrai si les bandes des Orbites sont dessinées ici ; sinon le boss les annonce par ses zones communes. */
	bool DrawsOrbitBands() const;
	/** Mort : elle vole en éclats. */
	void Shatter();

	virtual void TickComponent(float DeltaTime, ELevelTick TickType, FActorComponentTickFunction* ThisTickFunction) override;

private:
	UStaticMeshComponent* MakeShape(UStaticMesh* Mesh, UMaterialInterface* Material);
	UProceduralMeshComponent* MakeSculpt();
	/** Gain ≤ 0 : celui du matériau. */
	UMaterialInstanceDynamic* MakeGlow(UMaterialInterface* Parent, const FLinearColor& Color, float Gain = 0.f) const;
	void PlaceShape(UStaticMeshComponent* Shape, const FVector& At, const FRotator& Rotation, const FVector& SizeCm) const;
	/** Cylindre entre deux points, de rayon RadiusCm (caché si le rayon est nul). */
	/** Part de sa taille que garde une forme (de From à To) selon sa distance à l'objectif : 0 contre lui, 1 au loin. */
	float LensRoom(const FVector& From, const FVector& To, float RadiusCm) const;
	void PlaceRod(UStaticMeshComponent* Rod, const FVector& From, const FVector& To, float RadiusCm) const;
	void Strobe(const FVector& At, float Candelas);

	/** Annonces dans les couleurs du joueur, même quand l'option daltonienne change en plein combat. */
	void TintOmens();
	int32 OmenMode = 0;
	void TickShell(float Dt);
	void TickMoons(float Dt);
	void TickWeight(float Dt);
	void TickAlignment(float Dt);
	void TickDial(float Dt);
	void TickLight(float Dt);
	void TickDebris(float Dt);
	void BuildShellLattice();
	void BuildOrbitBands();
	void DrawDebris(int32 Section, const FBSAstrariqueDebris& Source, UMaterialInterface* Material);
	void ThrowDebris(const FVector& At, float Power, int32 Seed);
	void BuildDial();
	void BuildDialStage(int32 Stage, float RadiusCm);

	TWeakObjectPtr<ABSAstrarique> Boss;

	UPROPERTY(Transient) TObjectPtr<UStaticMesh> SphereMesh;
	UPROPERTY(Transient) TObjectPtr<UStaticMesh> RodMesh;
	UPROPERTY(Transient) TObjectPtr<UMaterialInterface> GlowParent;
	UPROPERTY(Transient) TObjectPtr<UMaterialInterface> RimParent;
	UPROPERTY(Transient) TObjectPtr<UMaterialInstanceDynamic> StoneMaterial;
	UPROPERTY(Transient) TObjectPtr<UMaterialInstanceDynamic> RubbleMaterial;

	// Coque
	FBSAstrariqueShell Shell;
	FVector ShellSizeCm = FVector(580.f, 580.f, 700.f);
	float ShellHeightCm = 290.f;
	float ShellEnergy = 1.2f;
	float LastHealth = 0.f;
	/** Temps depuis l'ouverture : la coque gonfle en éclatant. */
	float ShellOpenAge = 0.f;
	float ShellYaw = 0.f;
	/** Reste du gonflement d'un changement de phase (1 → 0). */
	float PhaseSwell = 0.f;
	UPROPERTY(Transient) TObjectPtr<UProceduralMeshComponent> ShellLattice;
	UPROPERTY(Transient) TObjectPtr<UMaterialInstanceDynamic> LatticeMaterial;
	UPROPERTY(Transient) TObjectPtr<UStaticMeshComponent> ShellShape;
	UPROPERTY(Transient) TObjectPtr<UMaterialInstanceDynamic> ShellMaterial;

	// Orbites : deux formes par lune (corps, halo) ; une sculpture de traînées par anneau, qui tourne avec lui
	TArray<FVector> Moons;
	TArray<float> TailSpeeds;
	float BandGrow = 0.f;
	float TailGrow = 0.f;
	float TailClock = 0.f;
	float MoonGrow = 0.f;
	float MoonRise = 1.f;
	float MoonRiseS = 0.8f;
	UPROPERTY(Transient) TArray<TObjectPtr<UStaticMeshComponent>> MoonBodies;
	UPROPERTY(Transient) TArray<TObjectPtr<UStaticMeshComponent>> MoonHalos;
	UPROPERTY(Transient) TArray<TObjectPtr<UProceduralMeshComponent>> MoonTails;
	UPROPERTY(Transient) TObjectPtr<UProceduralMeshComponent> OrbitBands;
	UPROPERTY(Transient) TObjectPtr<UMaterialInstanceDynamic> BandVeilMaterial;
	UPROPERTY(Transient) TObjectPtr<UMaterialInstanceDynamic> BandRimMaterial;
	UPROPERTY(Transient) TObjectPtr<UMaterialInstanceDynamic> MoonHaloMaterial;
	UPROPERTY(Transient) TObjectPtr<UMaterialInstanceDynamic> MoonTailMaterial;

	// Pendule
	float WeightGrow = 0.f;
	FQuat WeightSpin = FQuat::Identity;
	FVector WeightAt = FVector::ZeroVector;
	FVector WeightPivot = FVector::ZeroVector;
	bool bWeightIsProp = false;
	UPROPERTY(Transient) TObjectPtr<UStaticMeshComponent> WeightShape;
	UPROPERTY(Transient) TObjectPtr<UStaticMeshComponent> WeightHalo;
	/** Fil en deux brins : le haut, plus fin, se perd dans le ciel. */
	UPROPERTY(Transient) TObjectPtr<UStaticMeshComponent> WeightCord;
	UPROPERTY(Transient) TObjectPtr<UStaticMeshComponent> WeightCordTop;
	UPROPERTY(Transient) TObjectPtr<UMaterialInstanceDynamic> WeightGlow;

	// Alignement
	float BeamAge = 0.f;
	float BeamFade = 0.f;
	bool bBeamWasOn = false;
	/** Temps avant le prochain lambeau de Faille du laser, et leur numéro. */
	float BeamTearIn = 0.f;
	int32 BeamTears = 0;
	TArray<float> PillarGrow;
	UPROPERTY(Transient) TArray<TObjectPtr<UStaticMeshComponent>> Pillars;
	/** Traits qui relient sa couronne aux colonnes : c'est elle qui aligne les astres. */
	UPROPERTY(Transient) TArray<TObjectPtr<UStaticMeshComponent>> Links;
	UPROPERTY(Transient) TArray<TObjectPtr<UStaticMeshComponent>> BeamEnds;
	UPROPERTY(Transient) TObjectPtr<UStaticMeshComponent> AimThread;
	UPROPERTY(Transient) TObjectPtr<UStaticMeshComponent> BeamCore;
	UPROPERTY(Transient) TObjectPtr<UStaticMeshComponent> BeamSheath;
	UPROPERTY(Transient) TObjectPtr<UMaterialInstanceDynamic> PillarMaterial;
	UPROPERTY(Transient) TObjectPtr<UMaterialInstanceDynamic> BeamCoreMaterial;
	UPROPERTY(Transient) TObjectPtr<UMaterialInstanceDynamic> BeamSheathMaterial;

	// Cadran : par étape, corps des quartiers (voile, éclats du bord) et front du télégraphe
	int32 DialShown = -1;
	float DialBuiltAngle = -1.f;
	float DialBlastLeft[2] = {0.f, 0.f};
	/** Présence d'une étape annoncée : interrompue, elle s'éteint en douceur. */
	float DialLevel[2] = {0.f, 0.f};
	UPROPERTY(Transient) TArray<TObjectPtr<UProceduralMeshComponent>> DialBodies;
	UPROPERTY(Transient) TArray<TObjectPtr<UProceduralMeshComponent>> DialFronts;
	UPROPERTY(Transient) TArray<TObjectPtr<UMaterialInstanceDynamic>> DialVeils;
	UPROPERTY(Transient) TArray<TObjectPtr<UMaterialInstanceDynamic>> DialRims;

	// Débris
	FBSAstrariqueDebris Rubble;
	FBSAstrariqueDebris Embers;
	int32 DebrisSeed = 1;
	UPROPERTY(Transient) TObjectPtr<UProceduralMeshComponent> DebrisSculpt;
	UPROPERTY(Transient) TObjectPtr<UMaterialInstanceDynamic> EmberMaterial;

	UPROPERTY(Transient) TObjectPtr<UPointLightComponent> StrikeLight;
	float StrobeCandelas = 0.f;
};
