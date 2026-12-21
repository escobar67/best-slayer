#pragma once

#include "Combat/BSHittable.h"
#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "BSRecycleurProps.generated.h"

class UBoxComponent;
class USceneComponent;
class UStaticMeshComponent;
class UStaticMesh;

/**
 * Cube de ferraille du Grand Recycleur (attaque Compactage ; reprise de boss_egg.gd utilisé par grand_recycleur.gd).
 * Reste dans l'arène comme obstacle : les héros, les scies et les ennemis butent dessus, le boss le traverse (retour de
 * Juan David du 2026-12-12 : « le boss flotte » quand il montait dessus). Le héros peut le casser (PV : cubes > health),
 * une scie qui le heurte l'abîme (saws > cube_damage), l'Aimant le rappelle contre le boss.
 * Positions en cm ; l'acteur est posé au sol (pivot au centre de sa face du bas).
 */
UCLASS()
class BESTSLAYER_API ABSRecycleurCube : public AActor, public IBSHittable
{
	GENERATED_BODY()

public:
	ABSRecycleurCube();

	/** Taille (côté, m), PV, et modèle (props > cube ; cube du moteur si absent). Appelé avant FinishSpawning. */
	void Setup(float SizeMeters, float MaxHealthPoints, UStaticMesh* Mesh);

	virtual int32 ReceiveHeroHit(const FBSHitPacket& Packet) override;
	virtual bool CanReceiveHeroHit() const override { return !bBroken; }

	/** Dégâts hors héros (scie qui le heurte) ; renvoie les dégâts pris. */
	float ApplyDamage(float Damage, const FVector& From);
	/** Cassé par les dégâts (bShattered) ou retiré sans éclats (trop de cubes, rappel de l'Aimant arrivé, mort du boss). */
	void Break(bool bShattered);

	UFUNCTION(BlueprintPure, Category = "Best Slayer|Boss") bool IsBroken() const { return bBroken; }
	UFUNCTION(BlueprintPure, Category = "Best Slayer|Boss") float GetHealthFraction() const;
	/** Demi-côté (cm). */
	float GetHalfSizeCm() const { return HalfSizeCm; }
	/** Rappelé par l'Aimant (traîné au sol vers le boss). */
	void SetPulled(bool bInPulled);
	UFUNCTION(BlueprintPure, Category = "Best Slayer|Boss") bool IsPulled() const { return bPulled; }

	/** Chute du cube recraché (poussière, choc métallique) ; la boîte de collision est déjà en place. */
	UFUNCTION(BlueprintImplementableEvent, Category = "Best Slayer|Présentation") void BP_OnLanded(float SideCm);
	/** Coup reçu : étincelles, tôle qui se froisse ; Remaining = part de PV restante (0..1). */
	UFUNCTION(BlueprintImplementableEvent, Category = "Best Slayer|Présentation") void BP_OnCubeDamaged(float Applied, FVector HitFrom, float Remaining);
	/** Rappel de l'Aimant : raclement au sol, traînée d'étincelles (bOn = début, faux = fin). */
	UFUNCTION(BlueprintImplementableEvent, Category = "Best Slayer|Présentation") void BP_OnPulled(bool bOn);
	/** Cassé (éclats de ferraille) ou retiré (bShattered faux : il s'enfonce, avalé). L'acteur disparaît 2 s après. */
	UFUNCTION(BlueprintImplementableEvent, Category = "Best Slayer|Présentation") void BP_OnBroken(bool bShattered);

protected:
	virtual void BeginPlay() override;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Best Slayer|Boss") TObjectPtr<UBoxComponent> Box;
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Best Slayer|Boss") TObjectPtr<UStaticMeshComponent> Visual;

private:
	/** Devient solide pour les pions dès qu'aucun héros n'est plus dedans. */
	void TrySolidify();
	FTimerHandle SolidifyTimer;
	float HalfSizeCm = 100.f;
	float HealthLeft = 600.f;
	float HealthMax = 600.f;
	bool bBroken = false;
	bool bPulled = false;
	bool bUsesEngineCube = false;
};

/**
 * Scie du Grand Recycleur (attaque Scies, phase 2+) : disque qui roule au sol, rebondit sur les bords et les cubes,
 * se saute. Le boss la déplace à pas fixe ; l'acteur ne fait que l'afficher (modèle props > saw ou cylindre du moteur).
 */
UCLASS()
class BESTSLAYER_API ABSRecycleurSaw : public AActor
{
	GENERATED_BODY()

public:
	ABSRecycleurSaw();

	/** Rayon (m) et modèle (props > saw ; cylindre du moteur si absent). Appelé avant FinishSpawning. */
	void Setup(float RadiusMeters, UStaticMesh* Mesh);
	/** Place la scie (centre du disque) face à sa direction, et la fait rouler de RollRad. */
	void Place(const FVector& Location, const FVector& Dir, float RollRad);

	/** Lancée par le boss (souffle, sifflement qui démarre). */
	UFUNCTION(BlueprintImplementableEvent, Category = "Best Slayer|Présentation") void BP_OnLaunched(FVector Dir);
	/** Rebond : bOnCube = contre un cube (gerbe d'étincelles, choc), sinon contre le bord de l'arène ou un broyeur. */
	UFUNCTION(BlueprintImplementableEvent, Category = "Best Slayer|Présentation") void BP_OnBounce(FVector Normal, bool bOnCube);
	/** Fin de vie (elle se couche et s'arrête), puis l'acteur disparaît 1,5 s après. */
	UFUNCTION(BlueprintImplementableEvent, Category = "Best Slayer|Présentation") void BP_OnSawEnd();

	/** Fin de vie : BP_OnSawEnd puis destruction différée. */
	void Retire();

protected:
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Best Slayer|Boss") TObjectPtr<USceneComponent> Pivot;
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Best Slayer|Boss") TObjectPtr<UStaticMeshComponent> Disc;

private:
	bool bRetired = false;
};
