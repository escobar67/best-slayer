#pragma once

#include "CoreMinimal.h"
#include "Enemies/Elites/BSEliteRules.h"
#include "GameFramework/Actor.h"
#include "BSEliteZone.generated.h"

class UDecalComponent;
class UMaterialInstanceDynamic;
class UPointLightComponent;
class USceneComponent;

/** Temps forts d'une zone d'affixe, pour les effets et les sons. */
enum class EBSEliteZoneMoment : uint8
{
	/** L'alerte commence. */
	Warned,
	/** La flaque s'allume, ou l'éclat tombe. */
	Struck,
	/** Elle ne blesse plus : le décalque s'efface. */
	Ended
};

/**
 * Zone au sol laissée par un Élite (hazard.gd) : flaque de l'Incendiaire, éclat de l'Instable. Télégraphiée, puis blesse
 * les HÉROS seulement, dans un cylindre de Radius m et 2,4 m de haut (un héros en l'air assez haut y échappe). Pas fixe de
 * 1/60 s. Rien n'apparaît dessus : les vagues relèvent ces zones (BSWaveWorld::CollectHazards, étiquette « Hazard »).
 * Visuel de base : le décalque de danger commun (presentation.json > zone_material) et une lumière de sa couleur ; les
 * effets en couches (ABSVfxWorld) se branchent sur OnAnyZone, et le décalque s'efface alors à la frappe.
 */
UCLASS()
class BESTSLAYER_API ABSEliteZone : public AActor
{
	GENERATED_BODY()

public:
	ABSEliteZone();

	/** Pose une zone au sol sous At (cm). SourceElite : l'Élite, pour l'attribution du coup (peut mourir avant). */
	static ABSEliteZone* SpawnZone(UWorld* World, const FBSEliteZoneSpec& Spec, const FVector& At, AActor* SourceElite);

	const FBSEliteZoneSpec& GetSpec() const { return Clock.GetSpec(); }
	/** Vrai tant qu'elle peut encore blesser (alerte comprise). */
	bool IsDangerous() const { return !Clock.IsDone(); }
	bool IsWarning() const { return Clock.IsWarning(); }
	float GetRadiusCm() const { return static_cast<float>(GetSpec().Radius * 100.0); }

	DECLARE_MULTICAST_DELEGATE_TwoParams(FOnAnyZone, ABSEliteZone*, EBSEliteZoneMoment);
	/** Toutes les zones de tous les mondes : filtrer par GetWorld(). */
	static FOnAnyZone& OnAnyZone();

	/** Éteint la zone sans blesser (fin de partie). */
	void Extinguish();

	/** Un pas fixe ; public pour les tests. */
	void StepZone(float Dt);

	virtual void Tick(float DeltaSeconds) override;

protected:
	virtual void BeginPlay() override;

	UPROPERTY(VisibleAnywhere, Category = "Best Slayer|Élite") TObjectPtr<USceneComponent> Root;
	UPROPERTY(VisibleAnywhere, Category = "Best Slayer|Élite") TObjectPtr<UDecalComponent> Decal;
	UPROPERTY(VisibleAnywhere, Category = "Best Slayer|Élite") TObjectPtr<UPointLightComponent> Glow;

	/** Lumière de la zone active (cd) et à l'éclat de l'Instable. */
	UPROPERTY(EditDefaultsOnly, Category = "Best Slayer|Présentation") float GlowCandelas = 14.f;
	UPROPERTY(EditDefaultsOnly, Category = "Best Slayer|Présentation") float FlashCandelas = 90.f;
	/** Effacement du décalque une fois la zone éteinte (s). */
	UPROPERTY(EditDefaultsOnly, Category = "Best Slayer|Présentation") float FadeSeconds = 0.35f;

private:
	void HurtHeroes(double Amount);
	void Finish();
	void Paint();

	UPROPERTY(Transient) TObjectPtr<UMaterialInstanceDynamic> ZoneInstance;
	TWeakObjectPtr<AActor> SourceActor;
	FName SourceId;
	FBSEliteZoneClock Clock;
	FLinearColor ZoneColor = FLinearColor::White;
	float Accumulated = 0.f;
	/** Temps depuis la fin (s) ; négatif tant que la zone est vivante. */
	float FadeClock = -1.f;
	bool bStruck = false;
};
