#pragma once

#include "CoreMinimal.h"
#include "Arena/Cour/BSCourDecor.h"
#include "GameFramework/Actor.h"
#include "BSCourArenaActor.generated.h"

class UDirectionalLightComponent;
class UExponentialHeightFogComponent;
class UMaterialInterface;
class UNavigationInvokerComponent;
class UPointLightComponent;
class UPostProcessComponent;
class UProceduralMeshComponent;
class USkyAtmosphereComponent;
class USkyLightComponent;

/**
 * La Cour des Astres Morts dans Unreal : de nuit (`cour`), en plein jour (`cour_jour`), et l'observatoire
 * (`astres_morts`). Construite entièrement depuis les JSON du jeu Godot (`arena_layout.json`, `arena_waves.json`,
 * `arena_maps.json`, `arena_grade.json`) et `Data/arena_render_cour.json`, comme `arena_terrain.gd`, `arena_cour.gd`,
 * `arena_look.gd` et la scène `src/levels/astres_morts`.
 *
 * - Relief : tiré de la graine de la partie, identique à Godot (estrades, bassins, socles, fûts, terrasses).
 * - Collisions : mêmes formes que Godot ; le décor n'en a pas et ne compte pas pour la navigation.
 * - Décor : FBSCourDecor, en morceaux (BSDecorCells) ; maillages Nanite si build_cour.py les a fabriqués ; les anneaux de l'astrolabe tournent.
 * - Lumière : astre, contre-jour qui suit la caméra, lumière du héros, braseros qui vacillent, brume, exposition fixe.
 *
 * Repère : nord = +X, est = +Y (BSRadomeSpace). Mêmes points de jeu que ABSRadomeArenaActor.
 */
UCLASS(Blueprintable)
class BESTSLAYER_API ABSCourArenaActor : public AActor
{
	GENERATED_BODY()

public:
	ABSCourArenaActor();

	/** Carte tenue : cour, cour_jour ou astres_morts. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Best Slayer|Cour")
	FName MapId = TEXT("cour");

	/** Graine de la partie dont le relief est tiré (0 : relief de la graine 0). Voir SetMatchSeed. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Best Slayer|Cour")
	int32 MatchSeed = 0;

	/** Reconstruit l'arène (après un changement des JSON). */
	UFUNCTION(CallInEditor, BlueprintCallable, Category = "Best Slayer|Cour")
	void Rebuild();

	/**
	 * Fabrique les maillages du décor fixe qui manquent et rend le nom de tous ceux de cette carte. Éditeur seulement :
	 * build_cour.py y allume Nanite, les enregistre et retire les anciens.
	 */
	UFUNCTION(BlueprintCallable, Category = "Best Slayer|Cour")
	TArray<FString> BakeDecor();

	/** Morceaux du décor fixe posés en Nanite ; construits au lancement faute de maillage à jour. */
	int32 GetNanitePieces() const { return NanitePieces; }
	int32 GetClassicPieces() const { return ClassicPieces; }

	/** Prend la graine de la partie : relief refait seulement s'il change. Sans effet sur l'observatoire. */
	void SetMatchSeed(int32 Seed);

	/** Portes des vagues (hauteur où l'on marche, cm). */
	UFUNCTION(BlueprintPure, Category = "Best Slayer|Cour")
	TArray<FVector> GetGatePoints() const;

	/** Départ du premier héros, face au nord (astrolabe). */
	UFUNCTION(BlueprintPure, Category = "Best Slayer|Cour")
	FTransform GetHeroStart() const;

	/** Les quatre départs de la coopération. */
	UFUNCTION(BlueprintPure, Category = "Best Slayer|Cour")
	TArray<FTransform> GetHeroStarts() const;

	/** Points d'apparition des ennemis hors vagues. */
	UFUNCTION(BlueprintPure, Category = "Best Slayer|Cour")
	TArray<FVector> GetEnemySpawns() const;

	/** Place de combat du boss à son arrivée, tourné vers le centre. */
	UFUNCTION(BlueprintPure, Category = "Best Slayer|Cour")
	FTransform GetBossDoor() const;

	/** Du seuil de la porte de forge à la place de combat (m) ; 0 : pas de porte. */
	double GetBossExitM() const { return Layout.Door.bPresent ? Layout.Door.SillX - Layout.BossEntry().X : 0.0; }

	/** Contre-lumière des personnages de cette ambiance (lux) ; négatif : valeur commune. */
	float GetCharacterFillLux() const { return Layout.Look.bDay ? Calib.DayCharacterFillLux : Calib.NightCharacterFillLux; }

	/** Demi-côté jouable (nu intérieur des murs), cm. */
	UFUNCTION(BlueprintPure, Category = "Best Slayer|Cour")
	float GetPlayHalfCm() const { return static_cast<float>(Layout.InnerHalf() * 100.0); }

	/** Disposition lue dans les JSON (repère de Godot). */
	const FBSCourLayout& GetLayout() const { return Layout; }
	bool IsBuilt() const { return bBuilt; }
	/** Erreurs de la dernière construction (JSON, matière ou pièce manquants). */
	const TArray<FString>& GetBuildErrors() const { return BuildErrors; }

	virtual void OnConstruction(const FTransform& Transform) override;
	virtual void BeginPlay() override;
	virtual void Tick(float DeltaSeconds) override;

	/** Matière créée par build_cour.py, ex. : (« Nuit », « Sol ») → /Game/…/MI_Cour_Nuit_Sol. */
	static FString MaterialPath(const FString& Place, const FString& Name);
	/** `unreal/BestSlayer/Data/arena_render_cour.json`. */
	static FString CalibrationPath();

protected:
	UPROPERTY(VisibleAnywhere, Category = "Best Slayer|Cour")
	TObjectPtr<USceneComponent> Root;

	/** Astre (lune ou soleil) : première lumière directionnelle, lue par BSArenaStage. */
	UPROPERTY(VisibleAnywhere, Category = "Best Slayer|Cour")
	TObjectPtr<UDirectionalLightComponent> Star;
	UPROPERTY(VisibleAnywhere, Category = "Best Slayer|Cour")
	TObjectPtr<UDirectionalLightComponent> Rim;
	/** Appoint à l'opposé de l'astre : ni ombre ni reflet. */
	UPROPERTY(VisibleAnywhere, Category = "Best Slayer|Cour")
	TObjectPtr<UDirectionalLightComponent> Fill;
	/** Accompagne le héros local, au-dessus de lui, côté caméra. */
	UPROPERTY(VisibleAnywhere, Category = "Best Slayer|Cour")
	TObjectPtr<UPointLightComponent> HeroLight;
	/** Ciel de secours, visible seulement si la matière du ciel peint manque. */
	UPROPERTY(VisibleAnywhere, Category = "Best Slayer|Cour")
	TObjectPtr<USkyAtmosphereComponent> SkyAtmosphere;
	UPROPERTY(VisibleAnywhere, Category = "Best Slayer|Cour")
	TObjectPtr<USkyLightComponent> SkyLight;
	UPROPERTY(VisibleAnywhere, Category = "Best Slayer|Cour")
	TObjectPtr<UExponentialHeightFogComponent> Fog;
	UPROPERTY(VisibleAnywhere, Category = "Best Slayer|Cour")
	TObjectPtr<UPostProcessComponent> PostProcess;
	UPROPERTY(VisibleAnywhere, Category = "Best Slayer|Cour")
	TObjectPtr<UNavigationInvokerComponent> NavInvoker;

	/** Composants créés à la construction (collisions, décor, lumières locales, porte, repères). */
	UPROPERTY(Transient)
	TArray<TObjectPtr<USceneComponent>> Built;
	/** Ceux de Built que la graine de la partie change. */
	UPROPERTY(Transient)
	TArray<TObjectPtr<USceneComponent>> SeedBound;
	/** Braseros, dans l'ordre de leur vacillement. */
	UPROPERTY(Transient)
	TArray<TObjectPtr<UPointLightComponent>> Braziers;
	/** Pièces qui tournent. */
	UPROPERTY(Transient)
	TArray<TObjectPtr<USceneComponent>> Spinners;

private:
	void ClearBuilt();
	/** Relief, collisions et repères d'une nouvelle graine ; le reste de l'arène ne bouge pas. */
	void RebuildRelief();
	void BuildCollisions();
	/** Pose les blocs ; vrai si le ciel peint a sa matière. */
	bool BuildDecor(const FBSCourDecor& Source);
	/** Range dans SeedBound les composants posés depuis First. */
	void MarkSeedBound(int32 First);
	void BuildLighting(const FBSCourDecor& Source, bool bPaintedSky);
	/** Porte de forge du Contremaître (pièces de la Fonderie) ; faux si une pièce n'est pas importée. */
	bool BuildForgeDoor();
	void BuildMarkers();
	UMaterialInterface* LoadCourMaterial(EBSCourMat Mat);
	void Adopt(USceneComponent* Component);
	/** Contre-jour et lumière du héros, selon la caméra. */
	void FollowCamera();
	FTransform OnGround(const FVector2D& Point, const FVector2D& LookAt) const;

	FBSCourLayout Layout;
	FBSCourCalibration Calib;
	TArray<FString> BuildErrors;
	/** Pose de repos et vitesse de chaque pièce de Spinners. */
	TArray<FQuat> SpinRest;
	TArray<double> SpinSpeed;
	double Clock = 0.0;
	int32 NanitePieces = 0;
	int32 ClassicPieces = 0;
	bool bBuilt = false;
};
