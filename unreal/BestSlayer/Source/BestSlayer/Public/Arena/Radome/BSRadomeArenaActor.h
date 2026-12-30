#pragma once

#include "CoreMinimal.h"
#include "Arena/Radome/BSRadomeDecor.h"
#include "GameFramework/Actor.h"
#include "BSRadomeArenaActor.generated.h"

class UBoxComponent;
class UDirectionalLightComponent;
class UExponentialHeightFogComponent;
class UMaterialInterface;
class UNavigationInvokerComponent;
class UPostProcessComponent;
class UProceduralMeshComponent;
class USkyAtmosphereComponent;
class USkyLightComponent;

/**
 * Le Radôme 12 dans Unreal : piste ronde de 60 m au pied du dôme percé, au crépuscule. Construit entièrement depuis les
 * JSON du jeu Godot (`arena_radome.json`, `arena_maps.json > maps > radome`, `arena_grade.json`), comme
 * `radome_terrain.gd` + `radome_decor.gd` + `radome_look.gd`.
 *
 * - Collisions (identiques à Godot) : sol, muret rond invisible de 6 m, 9 blocs « jersey » sautables, 4 îlots bas.
 *   Seules ces formes comptent pour la navigation : le décor n'a pas de collision.
 * - Décor : géométrie de FBSRadomeDecor et modules GLB du jeu (importés par `unreal/tools/arena/radome/build_radome.py`) ;
 *   un module absent est remplacé par des volumes simples et signalé dans le journal.
 * - Lumière : soleil rasant, contre-jour froid, ciel peint, brume, projecteurs du bord de piste, exposition fixe.
 *
 * Repère : nord = +X, est = +Y (BSRadomeSpace). L'acteur se pose à l'origine du niveau. Mêmes points de jeu que
 * ABSArenaActor (GetGatePoints, GetHeroStart, GetBossDoor) pour un branchement identique dans le mode de jeu.
 */
UCLASS(Blueprintable)
class BESTSLAYER_API ABSRadomeArenaActor : public AActor
{
	GENERATED_BODY()

public:
	ABSRadomeArenaActor();

	/** Reconstruit l'arène (après un changement des JSON ou un import de modules). */
	UFUNCTION(CallInEditor, BlueprintCallable, Category = "Best Slayer|Radôme")
	void Rebuild();

	/** Portes des vagues (au sol, cm). */
	UFUNCTION(BlueprintPure, Category = "Best Slayer|Radôme")
	TArray<FVector> GetGatePoints() const;

	/** Départ du premier héros (au sol, cm), face au dôme (nord). */
	UFUNCTION(BlueprintPure, Category = "Best Slayer|Radôme")
	FTransform GetHeroStart() const;

	/** Les quatre départs de la coopération, face au dôme. */
	UFUNCTION(BlueprintPure, Category = "Best Slayer|Radôme")
	TArray<FTransform> GetHeroStarts() const;

	/** Anneau d'apparition des ennemis (au sol, cm). */
	UFUNCTION(BlueprintPure, Category = "Best Slayer|Radôme")
	TArray<FVector> GetEnemySpawns() const;

	/** Entrée du boss (au sol, cm), tourné vers le centre : la porte la plus au nord d'où il marche droit sans être gêné. */
	UFUNCTION(BlueprintPure, Category = "Best Slayer|Radôme")
	FTransform GetBossDoor() const;

	/** Rayon jouable (face intérieure du muret), cm. */
	UFUNCTION(BlueprintPure, Category = "Best Slayer|Radôme")
	float GetPlayRadiusCm() const { return Layout.PlayRadius * 100.f; }

	/** Disposition lue dans les JSON (repère de Godot). */
	const FBSRadomeLayout& GetLayout() const { return Layout; }
	bool IsBuilt() const { return bBuilt; }
	/** Erreurs de la dernière construction (JSON, matière ou module manquants). */
	const TArray<FString>& GetBuildErrors() const { return BuildErrors; }

	virtual void OnConstruction(const FTransform& Transform) override;
	virtual void BeginPlay() override;

	/** Construit à partir d'une disposition déjà lue (tests). */
	void BuildFrom(const FBSRadomeLayout& InLayout, const FBSRadomeCalibration& InCalibration);

	/** Matière de l'arène créée par build_radome.py, ex. : « Piste » → /Game/…/MI_Radome_Piste. */
	static FString MaterialPath(const FString& Name);
	/** Maillage d'une pièce de module, ex. : « socle_a », « socle_beton ». */
	static FString ModulePath(const FString& Module, const FString& Node);
	/** `unreal/BestSlayer/Data/arena_render_radome.json`. */
	static FString CalibrationPath();

protected:
	UPROPERTY(VisibleAnywhere, Category = "Best Slayer|Radôme")
	TObjectPtr<USceneComponent> Root;

	/** Décor qui porte ombre, une section par matière. */
	UPROPERTY(VisibleAnywhere, Category = "Best Slayer|Radôme")
	TObjectPtr<UProceduralMeshComponent> Decor;

	/** Sols, lointains : sans ombre portée. */
	UPROPERTY(VisibleAnywhere, Category = "Best Slayer|Radôme")
	TObjectPtr<UProceduralMeshComponent> DecorFlat;

	/** Ciel peint : hors du calcul de lumière indirecte directe, capté par la SkyLight. */
	UPROPERTY(VisibleAnywhere, Category = "Best Slayer|Radôme")
	TObjectPtr<UProceduralMeshComponent> SkyDome;

	/** Poussière dans la lumière : une section par système, animée par sa matière. */
	UPROPERTY(VisibleAnywhere, Category = "Best Slayer|Radôme")
	TObjectPtr<UProceduralMeshComponent> Dust;

	UPROPERTY(VisibleAnywhere, Category = "Best Slayer|Radôme")
	TObjectPtr<UDirectionalLightComponent> Sun;
	UPROPERTY(VisibleAnywhere, Category = "Best Slayer|Radôme")
	TObjectPtr<UDirectionalLightComponent> Rim;

	/** Appoint froid à l'opposé du soleil : les ombres du crépuscule sont bleues, jamais noires. */
	UPROPERTY(VisibleAnywhere, Category = "Radôme")
	TObjectPtr<UDirectionalLightComponent> ColdFill;
	/** Ciel de secours, visible seulement si la matière du ciel peint manque. */
	UPROPERTY(VisibleAnywhere, Category = "Best Slayer|Radôme")
	TObjectPtr<USkyAtmosphereComponent> SkyAtmosphere;
	UPROPERTY(VisibleAnywhere, Category = "Best Slayer|Radôme")
	TObjectPtr<USkyLightComponent> SkyLight;
	UPROPERTY(VisibleAnywhere, Category = "Best Slayer|Radôme")
	TObjectPtr<UExponentialHeightFogComponent> Fog;
	UPROPERTY(VisibleAnywhere, Category = "Best Slayer|Radôme")
	TObjectPtr<UPostProcessComponent> PostProcess;

	/** Navigation autour de l'arène (carte bâtie par invocateur). */
	UPROPERTY(VisibleAnywhere, Category = "Best Slayer|Radôme")
	TObjectPtr<UNavigationInvokerComponent> NavInvoker;

	/** Composants créés à la construction (collisions, modules, lumières locales, repères). */
	UPROPERTY(Transient)
	TArray<TObjectPtr<USceneComponent>> Built;

private:
	void ClearBuilt();
	void BuildCollisions();
	/** Pose les sections et les modules ; vrai si le ciel peint a sa matière. */
	bool BuildDecor(const FBSRadomeDecor& Source);
	void BuildModules(const FBSRadomeDecor& Source);
	void BuildLighting(const FBSRadomeDecor& Source, bool bPaintedSky);
	void BuildDust();
	void BuildMarkers();
	/** Modules dont toutes les pièces sont importées ; les absents sont nommés dans BuildErrors. */
	FBSRadomeModules FindModules();
	UMaterialInterface* LoadRadomeMaterial(EBSRadomeMat Mat);
	/** Composant créé par la construction : rattaché, enregistré, détruit à la reconstruction. */
	void Adopt(USceneComponent* Component);
	FTransform OnGround(const FVector2D& Point, const FVector2D& LookAt) const;

	FBSRadomeLayout Layout;
	FBSRadomeCalibration Calib;
	TArray<FString> BuildErrors;
	bool bBuilt = false;
};
