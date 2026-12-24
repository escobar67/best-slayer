#pragma once

#include "CoreMinimal.h"
#include "Arena/BSArenaLayout.h"
#include "GameFramework/Actor.h"
#include "BSArenaActor.generated.h"

class UBoxComponent;
class UProceduralMeshComponent;
class UDirectionalLightComponent;
class USkyLightComponent;
class USkyAtmosphereComponent;
class UExponentialHeightFogComponent;
class UPostProcessComponent;
class UPointLightComponent;
class UMaterialInterface;
class UNavigationInvokerComponent;

/**
 * Réglages propres au rendu d'Unreal (`unreal/BestSlayer/Data/arena_render.json`) : conversion des énergies de
 * lumière de Godot (unités arbitraires) vers les unités physiques d'Unreal, exposition, brouillard. Les valeurs de
 * l'arène elles-mêmes (couleurs, énergies, portées) restent celles des JSON du jeu Godot.
 */
struct BESTSLAYER_API FBSArenaRenderCalibration
{
	/** Exposition manuelle (EV100) : fixe, comme le jeu Godot (pas d'adaptation automatique). */
	float ExposureEV100 = 0.f;
	/** Lux par unité d'énergie de la lune de Godot. */
	float MoonLuxPerEnergy = 3.14f;
	/** Candelas par unité d'énergie des feux, du haut-fourneau, des lampes d'alcôve, de la porte. */
	float BrazierCdPerEnergy = 14.f;
	float FocalCdPerEnergy = 27.f;
	float AlcoveCdPerEnergy = 4.4f;
	float DoorCdPerEnergy = 30.f;
	/** Intensité de la lumière du ciel (multiplie `physique.sky_energy`). */
	float SkyLightPerEnergy = 1.f;
	/** Densité du brouillard d'Unreal par unité de `fog_density` de Godot, et chute avec la hauteur. */
	float FogDensityScale = 4.f;
	float FogHeightFalloff = 0.2f;
	float VolumetricExtinctionScale = 1.f;
	/** Luminance (nits) des braises et de la gueule du haut-fourneau. */
	float EmberEmissive = 40.f;
	float MoltenEmissive = 80.f;
	/** Rayon de la source des feux (cm) : ombres douces. */
	float FireSourceRadiusCm = 25.f;
	/** Correction de lacet (degrés) du modèle de la porte de forge importé, si l'import l'a tourné. */
	float DoorMeshYawDeg = 0.f;
	/** Énergie (unités de Godot) de la lueur du seuil de la porte au repos (`bosses.json > … > door > sill_rest`). */
	float DoorSillEnergy = 1.6f;
	/** Lampe froide d'appoint au fond de chaque arcade sans feu (machines) : candelas (0 = aucune), portée (m), teinte.
	 *  Propre à Unreal : sous Lumen, ces fonds et le flanc des socles tombaient au noir pur (relecture du 2026-12-22). */
	float BayFillCd = 0.f;
	float BayFillRangeM = 9.f;
	FLinearColor BayFillColor = FLinearColor(0.55f, 0.64f, 0.8f);
	/** Appoint froid de la bande de cour à l'ombre des murs : candelas, portée (m). Part des reflets de la lune (1 = physique). */
	float CourtFillCd = 0.f;
	float CourtFillRangeM = 14.f;
	float MoonSpecularScale = 1.f;
	/** Azimut de la lune avec le décor modélisé (degrés, repère de Godot) ; hors de [-360, 360] : celui de arena_<carte>.json. */
	float MoonYawDeg = 1000.f;
	/** Contre-lumière des personnages dans cette arène (lux) ; négatif : valeur commune de presentation.json > character_fill. */
	float CharacterFillLux = -1.f;
	/** Appoint des personnages seuls, dans le sens de la lune (`character_key_lux`, lux) ; 0 = aucun. */
	float CharacterKeyLux = 0.f;
	/** Teinte des lampes d'arcade avec le décor modélisé (`alcove_color`) ; alpha 0 = celle de arena_<carte>.json. */
	FLinearColor AlcoveColor = FLinearColor(0.f, 0.f, 0.f, 0.f);
	/** Même règle pour les feux (`fire_color` : braseros et haut-fourneau) et la porte du boss (`door_color`). */
	FLinearColor FireColor = FLinearColor(0.f, 0.f, 0.f, 0.f);
	FLinearColor DoorColor = FLinearColor(0.f, 0.f, 0.f, 0.f);
	/** Silhouettes de la forteresse derrière les murs (tours, flèches, cheminées) : 0 = aucune. */
	int32 BackdropTowers = 0;
	/** Couleur du brouillard (linéaire) quand le ciel est peint : explicite, plus de teinte bleue de l'atmosphère du moteur. */
	FLinearColor FogColor = FLinearColor(0.045f, 0.05f, 0.058f);
	/** Distance (m) où le brouillard du moteur s'arrête : le ciel peint, plus loin, porte déjà le sien. */
	float FogSkyDistanceM = 850.f;
	/** Brouillard volumétrique (halos des feux) : éteint tant qu'il n'a pas été vu sur PC (valeurs réglées sans lui). */
	bool bVolumetricFog = false;
	/** Post-traitement : dose du halo, saturation et contraste (autour du gris moyen). */
	float BloomScale = 1.f;
	float GradeSaturation = 1.f;
	float GradeContrast = 1.f;

	/**
	 * Lit le fichier. bKitValues : l'objet « kit » (décor modélisé) remplace les valeurs de l'ancien décor. Garde les valeurs par défaut pour une
	 * clé absente. Faux si le fichier ne se lit pas.
	 */
	static bool Load(const FString& Path, FBSArenaRenderCalibration& Out, TArray<FString>& OutErrors, bool bKitValues = true);
	/** Prend les clés présentes dans Values. */
	void Take(const class FJsonObject& Values);
	static FString DefaultPath();
};

/**
 * La Fonderie dans Unreal : construite entièrement depuis les JSON du jeu Godot (`arena_fonderie.json`,
 * `arena_maps.json`), comme `fonderie_terrain.gd` + `fonderie_decor.gd`.
 *
 * - Collisions (identiques à Godot) : sol, muret invisible tout autour (face intérieure à `half`), 2 socles
 *   sautables, 4 îlots bas. Seules ces formes comptent pour la navigation (le décor n'a pas de collision).
 * - Points d'apparition : `gate_points` (vagues), départ du héros (9 m au sud), porte du boss.
 * - Décor : modules Blender (arcades, machines, haut-fourneau, sol, forteresse, ciel) posés par FBSFonderieKit ; tant
 *   qu'ils ne sont pas importés, décor procédural de repli et erreur de construction.
 * - Éclairage : lune couverte, ciel, brouillard bas et volumétrique, feux et haut-fourneau qui portent ombre,
 *   lampes d'alcôve, exposition fixe, vignette.
 *
 * Repère : nord = +X, est = +Y (voir BSArenaSpace). L'acteur se pose à l'origine du niveau.
 */
UCLASS(Blueprintable)
class BESTSLAYER_API ABSArenaActor : public AActor
{
	GENERATED_BODY()

public:
	ABSArenaActor();

	/** Carte lue dans `arena_maps.json > maps` (et `arena_<id>.json`). */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Best Slayer|Arène")
	FName MapId = TEXT("fonderie");

	/** Reconstruit l'arène (après un changement des JSON). */
	UFUNCTION(CallInEditor, BlueprintCallable, Category = "Best Slayer|Arène")
	void Rebuild();

	/** Points d'apparition des vagues, en cm d'Unreal (au sol). */
	UFUNCTION(BlueprintPure, Category = "Best Slayer|Arène")
	TArray<FVector> GetGatePoints() const;

	/** Départ du héros (au sol, cm) et son orientation (face au haut-fourneau, au nord). */
	UFUNCTION(BlueprintPure, Category = "Best Slayer|Arène")
	FTransform GetHeroStart() const;

	/** Seuil de la porte de forge du boss (au sol, cm), tourné vers la cour. */
	UFUNCTION(BlueprintPure, Category = "Best Slayer|Arène")
	FTransform GetBossDoor() const;

	/** Demi-côté jouable (face intérieure du muret), cm. */
	UFUNCTION(BlueprintPure, Category = "Best Slayer|Arène")
	float GetHalfCm() const { return Layout.Half * 100.f; }

	/** Forme lue dans les JSON (repère de Godot). */
	const FBSArenaLayout& GetLayout() const { return Layout; }
	bool IsBuilt() const { return bBuilt; }
	/** Contre-lumière des personnages propre à cette arène (lux) ; négatif : valeur commune. */
	float GetCharacterFillLux() const { return Calib.CharacterFillLux; }
	float GetCharacterKeyLux() const { return Calib.CharacterKeyLux; }

	/** Erreurs de la dernière construction (JSON manquant…). */
	const TArray<FString>& GetBuildErrors() const { return BuildErrors; }

	virtual void OnConstruction(const FTransform& Transform) override;
	virtual void BeginPlay() override;

	/**
	 * Construit à partir d'une forme déjà lue (tests) : collisions, décor, lumières. Calibration par défaut si nulle.
	 * Les matériaux manquants (avant l'import des textures) laissent le matériau par défaut du moteur.
	 */
	void BuildFrom(const FBSArenaLayout& InLayout, const FBSArenaRenderCalibration* Calibration = nullptr,
		const FBSArenaRenderCalibration* Fallback = nullptr);

	/** Chemins des matériaux de l'arène (créés par `unreal/tools/arena/build_fonderie.py`). */
	static FString MaterialPath(const TCHAR* Name);
	/** Chemin d'un élément du kit (`SM_Fonderie_<module>`, `MI_FonderieKit_<matière>`), même script. */
	static FString KitPath(const FString& Name);
	/** Vrai si le décor vient des modules importés (faux : décor procédural de repli). */
	bool UsesKit() const { return bKit; }

protected:
	UPROPERTY(VisibleAnywhere, Category = "Best Slayer|Arène")
	TObjectPtr<USceneComponent> Root;

	/** Décor (sans collision), une section par matière. */
	UPROPERTY(VisibleAnywhere, Category = "Best Slayer|Arène")
	TObjectPtr<UProceduralMeshComponent> Decor;

	/** Socles : maillage visible + collision convexe (cylindre de Godot). */
	UPROPERTY(VisibleAnywhere, Category = "Best Slayer|Arène")
	TObjectPtr<UProceduralMeshComponent> PlinthCollision;

	UPROPERTY(VisibleAnywhere, Category = "Best Slayer|Arène")
	TObjectPtr<UDirectionalLightComponent> Moon;
	UPROPERTY(VisibleAnywhere, Category = "Best Slayer|Arène")
	TObjectPtr<USkyAtmosphereComponent> SkyAtmosphere;
	UPROPERTY(VisibleAnywhere, Category = "Best Slayer|Arène")
	TObjectPtr<USkyLightComponent> SkyLight;
	UPROPERTY(VisibleAnywhere, Category = "Best Slayer|Arène")
	TObjectPtr<UExponentialHeightFogComponent> Fog;
	UPROPERTY(VisibleAnywhere, Category = "Best Slayer|Arène")
	TObjectPtr<UPostProcessComponent> PostProcess;
	/** Navigation générée autour de l'arène (projet en génération dynamique autour des invocateurs). */
	UPROPERTY(VisibleAnywhere, Category = "Best Slayer|Arène")
	TObjectPtr<UNavigationInvokerComponent> NavInvoker;

	/** Composants créés à la construction (collisions, lumières locales, repères) : détruits à la reconstruction. */
	UPROPERTY(Transient)
	TArray<TObjectPtr<USceneComponent>> Built;

private:
	FBSArenaLayout Layout;
	FBSArenaRenderCalibration Calib;
	TArray<FString> BuildErrors;
	bool bBuilt = false;
	bool bKit = false;

	void ClearBuilt();
	/** Rattache un composant construit : jamais enregistré dans la carte, détruit à la reconstruction. */
	void Keep(USceneComponent* Component);
	UBoxComponent* AddCollisionBox(const FName& Name, const FVector& Center, const FVector& HalfExtent, float YawDeg);
	UPointLightComponent* AddPointLight(const FName& Name, const FVector& Location, const FBSArenaLightSpec& Spec,
		float CdPerEnergy, bool bShadows);
	void BuildCollisions();
	/** Pose les modules importés. Faux (rien posé, erreur notée) s'il en manque un. */
	bool BuildKit();
	/** Décor procédural de repli. */
	void BuildDecor();
	void BuildLighting();
	/**
	 * Porte de forge du boss : pièces du modèle du jeu (SM_Porte_*), seuil Sill (cm), tournée vers Court (unitaire).
	 * Composants étiquetés « PorteForge », nommés PorteCadre, PorteBattantG/D, PorteBarreG/D (pour l'apparition).
	 * Faux (rien posé) si le modèle n'est pas importé.
	 */
	bool BuildForgeDoor(const FVector& Sill, const FVector& Court);
	void BuildMarkers();
};
