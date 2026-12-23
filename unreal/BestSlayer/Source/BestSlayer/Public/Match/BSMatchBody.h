#pragma once

#include "Components/ActorComponent.h"
#include "CoreMinimal.h"
#include "Vfx/BSAaaZone.h"
#include "BSMatchBody.generated.h"

class USceneComponent;
class UDecalComponent;
class UMaterialInterface;
class UStaticMeshComponent;

/**
 * Corps visible d'un héros ou d'un boss dont le modèle n'est pas encore importé : silhouette de formes simples,
 * reconnaissable de loin, qui s'efface d'elle-même dès que UBSModelPresenter trouve le vrai modèle. Il montre aussi ce
 * que les kits décrivent et que personne ne dessine encore : croissants, éclats et Sceau de Sévère, ancre de Demain-9,
 * remparts de Brèche. Aucune règle de jeu.
 */
UCLASS(ClassGroup = (BestSlayer))
class BESTSLAYER_API UBSMatchBody : public UActorComponent
{
	GENERATED_BODY()

public:
	UBSMatchBody();

	/** severe, demain_9, breche, contremaitre, mere_crachat, grand_recycleur, astrarique. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Best Slayer|Présentation") FName BodyId;
	/** Boss de mi-parcours : PV voulus par la partie, lus par le boss à son apparition ; 0 = PV propres. */
	UPROPERTY(BlueprintReadWrite, Category = "Best Slayer|Partie") float WantedHealth = 0.f;
	/** Part des PV (mutateur Double Boss), sur ceux de la partie comme sur les siens. */
	UPROPERTY(BlueprintReadWrite, Category = "Best Slayer|Partie") float HealthMult = 1.f;

	/** Le corps vole en éclats : la silhouette disparaît d'un coup au lieu de tomber. */
	void Vanish();

	virtual void BeginPlay() override;
	virtual void TickComponent(float DeltaTime, ELevelTick TickType, FActorComponentTickFunction* ThisTickFunction) override;

private:
	/** Formes posées dans le monde, réemployées d'une image à l'autre. */
	void BeginPool() { Used = 0; }
	UStaticMeshComponent* Next(int32 Form, const FVector& Location, const FRotator& Rotation, const FVector& Size, const FLinearColor& Color, float Glow);
	void EndPool();

	void BuildSilhouette();
	void TickSilhouette(float Dt);
	void DrawKit();
	/** Pieds de l'acteur (cm). */
	FVector Feet() const;

	UPROPERTY(Transient) TObjectPtr<USceneComponent> Pivot;
	struct FPooled
	{
		TWeakObjectPtr<UStaticMeshComponent> Mesh;
		int32 Form = 0;
		bool bGlow = false;
	};
	TArray<FPooled> Pool;
	int32 Used = 0;
	float Clock = 0.f;
	/** Chute du corps à la mort (0 debout, 1 à terre). */
	float Fallen = 0.f;
};

/**
 * Dangers de la Mère-Crachat, invisibles sans Blueprint : crachats annoncés et en vol, flaques d'acide, couloir et
 * faisceau du laser. Sans eux ses attaques seraient injustes. Mêmes décalques au bord organique que les zones des boss.
 */
UCLASS(ClassGroup = (BestSlayer))
class BESTSLAYER_API UBSMatchCrapaudFx : public UActorComponent
{
	GENERATED_BODY()

public:
	UBSMatchCrapaudFx();

	virtual void BeginPlay() override;
	virtual void EndPlay(const EEndPlayReason::Type EndPlayReason) override;
	virtual void TickComponent(float DeltaTime, ELevelTick TickType, FActorComponentTickFunction* ThisTickFunction) override;

private:
	struct FMark
	{
		/** Genre × 100000 + identifiant du boss. */
		int32 Key = 0;
		TWeakObjectPtr<UDecalComponent> Decal;
		/** Crachat en vol. */
		TWeakObjectPtr<UStaticMeshComponent> Drop;
		float FlightFrom = -1.f;
		bool bSeen = false;
		/** Flaque : temps depuis son dernier dégât (s), négatif pour les autres marques, et son dernier état. */
		float DryS = -1.f;
		FBSAaaZoneMark Last;
	};
	/** Séchage d'une flaque après son dernier dégât (s). */
	static constexpr float DryingS = 0.7f;
	FMark& MarkOf(int32 Key);
	/** Décalque de la zone et, si elle va frapper, son rideau de lumière. */
	void Place(FMark& Mark, FBSAaaZoneMark Zone);

	TArray<FMark> Marks;
	UPROPERTY(Transient) TObjectPtr<UMaterialInterface> ZoneMaterial;
	UPROPERTY(Transient) TObjectPtr<UStaticMeshComponent> Beam;
	UPROPERTY(Transient) TObjectPtr<UStaticMeshComponent> BeamCore;
};
