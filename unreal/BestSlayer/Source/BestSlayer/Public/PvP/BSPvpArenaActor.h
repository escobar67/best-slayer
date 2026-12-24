#pragma once

#include "Arena/BSArenaActor.h"
#include "CoreMinimal.h"
#include "PvP/BSDebordementLayout.h"
#include "BSPvpArenaActor.generated.h"

class ABSPvpEffects;
struct FBSPvpFrame;

/**
 * Cour du Débordement (portage de `debordement_arena.gd` ; GDD multijoueur-pvp D2 R1) : La Fonderie agrandie de
 * `arena_debordement.json`, son mur bas, ses Brèches, la fosse du boss commun et les bannières des équipes. Les
 * Fanaux sont des acteurs à part (ABSPvpFanal). Le directeur ouvre et ferme les Brèches ; l'arène les montre.
 *
 * Une Brèche ouverte ne laisse passer que les héros déclarés par LetThrough : les monstres restent dans leur moitié.
 */
UCLASS(NotBlueprintable)
class BESTSLAYER_API ABSPvpArena : public ABSArenaActor
{
	GENERATED_BODY()

public:
	ABSPvpArena();

	/** Plan complet, en mètres dans le repère de Godot ; vide si les données ne se lisent pas. */
	const FBSDebordementLayout& GetPlan() const { return Plan; }
	bool HasPlan() const { return Plan.Gates.Num() > 0; }

	/** Équipe du joueur de cette machine : elle donne la forme des bannières (écusson pour les siennes, losange en face). */
	void SetViewer(EBSPvpTeam InViewer) { Viewer = InViewer; }

	/** Brèches ouvertes, ou annoncées. */
	void SetBreaches(bool bOpen, bool bWarn);
	/** Corps d'un héros : il passe les Brèches ouvertes. */
	void LetThrough(UPrimitiveComponent* Body);

	virtual void OnConstruction(const FTransform& Transform) override;
	virtual void BeginPlay() override;
	virtual void Tick(float DeltaSeconds) override;

private:
	FBSDebordementLayout Plan;
	FBSPvpGateAnimator Gates;
	EBSPvpTeam Viewer = EBSPvpTeam::Rouge;
	bool bBreachesOpen = false;
	TArray<TWeakObjectPtr<UPrimitiveComponent>> Bodies;
	TWeakObjectPtr<ABSPvpEffects> Effects;
	/** Filets lumineux des herses, en cm, avec leur Brèche (−1 : fixe). */
	struct FNet
	{
		FVector A = FVector::ZeroVector, B = FVector::ZeroVector, C = FVector::ZeroVector;
		int32 Gate = -1;
	};
	TArray<FNet> Nets;

	/** Mobilier fixe, puis une herse par Brèche. */
	UPROPERTY(Transient) TObjectPtr<UProceduralMeshComponent> Furniture;
	UPROPERTY(Transient) TArray<TObjectPtr<UProceduralMeshComponent>> Portcullis;
	UPROPERTY(Transient) TArray<TObjectPtr<UBoxComponent>> Barriers;
	UPROPERTY(Transient) TArray<TObjectPtr<UPointLightComponent>> GateLamps;
	UPROPERTY(Transient) TArray<TObjectPtr<UPointLightComponent>> PitLamps;

	void BuildCourt();
	void BuildFurniture();
	void BuildWalls();
	void CalmFonderie();
	/** Éteint les foyers (four, vasque, coulée) d'un module à moins de `forge_cold_m` d'un Fanal. */
	void CoolForges(class UInstancedStaticMeshComponent& Set);
	void CalmFloor(const IBSPvpNumbers& Court, const IBSPvpNumbers& Forge);
	UMaterialInterface* Matter(EBSPvpMat Mat);
	UProceduralMeshComponent* NewMesh(const TCHAR* Name);
	void Paint(const FVector& Eye, float Now, struct FBSVfxMesh& Solid, struct FBSVfxMesh& Glow);
};
