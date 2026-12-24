#pragma once

#include "CoreMinimal.h"
#include "Components/SceneComponent.h"
#include "Enemies/BSCrowdGrid.h"
#include "Presentation/BSFarCrowd.h"
#include "Subsystems/WorldSubsystem.h"
#include "BSEnemyCrowd.generated.h"

class ABSEnemyBase;
struct FBSSeparation;

/**
 * La vague vue d'ensemble : une grille partagée (FBSCrowdGrid) où chaque ennemi trouve ses voisins, et ce que les plus
 * lointains économisent à l'image (FBSFarCrowd). Un ennemi change de case à l'instant où il bouge, téléportation comprise :
 * la grille n'est jamais en retard d'un pas, et la séparation donne le même résultat qu'en parcourant toute la vague.
 */
UCLASS()
class BESTSLAYER_API UBSEnemyCrowd : public UTickableWorldSubsystem
{
	GENERATED_BODY()

public:
	/** Relève les voisins de Self (vivants, au sol avec au sol, en vol avec en vol) dans Out. */
	static void Sense(const ABSEnemyBase& Self, FBSSeparation& Out, double MinDistCm, double Lookahead);

	virtual void OnWorldBeginPlay(UWorld& InWorld) override;
	virtual void Deinitialize() override;
	virtual void Tick(float DeltaTime) override;
	virtual TStatId GetStatId() const override;

protected:
	virtual bool DoesSupportWorldType(const EWorldType::Type WorldType) const override;

private:
	struct FMember
	{
		TWeakObjectPtr<ABSEnemyBase> Body;
		int32 Level = -1;
		bool bSpaced = false;
	};
	void HandleSpawned(AActor* Spawned);
	void HandleMoved(USceneComponent* Component, EUpdateTransformFlags Flags, ETeleportType Teleport, int32 Id);
	int32 Enter(ABSEnemyBase& Enemy);
	bool Gather(const ABSEnemyBase& Self, double RadiusCm, TArray<FVector>& OutPlaces, TArray<int32>& OutRanks);
	void ShowFar(FMember& Member, ABSEnemyBase& Enemy, const FVector& Eye, float FovDeg) const;

	FBSCrowdGrid Grid;
	TArray<FMember> Members;
	TMap<TWeakObjectPtr<const ABSEnemyBase>, int32> Ids;
	FBSFarCrowd Far;
	FDelegateHandle SpawnHandle;
	/** Contrôle au vol, hors version finale : un relevé sur cent est comparé au parcours complet. */
	int32 Checks = 0;
	bool bMissSaid = false;
};
