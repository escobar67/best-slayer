#pragma once

#include "CoreMinimal.h"
#include "Components/SceneComponent.h"
#include "Enemies/BSCrowdGrid.h"
#include "Presentation/BSCrowdRank.h"
#include "Presentation/BSFarCrowd.h"
#include "Presentation/BSLentSkins.h"
#include "UObject/StrongObjectPtr.h"
#include "Subsystems/WorldSubsystem.h"
#include "BSEnemyCrowd.generated.h"

class ABSBossBase;
class ABSEnemyBase;
class UMaterialInterface;
class UMeshComponent;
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
		/** Rang de lumière montré, et envoyé à la matière ; lumière tenue après un coup (s). */
		float Rank = 0.f, SentRank = 0.f, ReadyLeftS = 0.f, SentLift = 0.f;
		/** Clarté envoyée au trophée d'un Élite. */
		float SentTrophy = 1.f;
		FBSCrowdVeil Veil;
		float SentVeil = 0.f;
		/** Place du boss qu'il cache, envoyée à la matière. */
		FBSCrowdWindow Window;
		TBSLentSkins<TWeakObjectPtr<UMeshComponent>, TStrongObjectPtr<UMaterialInterface>> Worn;
		/** Vie au dernier relevé (-1 : pas encore lue) et temps depuis le dernier coup reçu (s). */
		float Health = -1.f, StruckAgoS = 1.0e6f;
	};
	void HandleSpawned(AActor* Spawned);
	void HandleMoved(USceneComponent* Component, EUpdateTransformFlags Flags, ETeleportType Teleport, int32 Id);
	int32 Enter(ABSEnemyBase& Enemy);
	bool Gather(const ABSEnemyBase& Self, double RadiusCm, TArray<FVector>& OutPlaces, TArray<int32>& OutRanks);
	/** Éclat d'un boss dans la foule : sa propre matière, plus claire. */
	struct FLitBoss
	{
		TWeakObjectPtr<ABSBossBase> Body;
		float Shown = 0.f, Sent = 0.f;
		TArray<float> Own;
	};
	/** Range la foule en rangs de lumière et efface ce qui cache le boss (FBSCrowdRank). */
	void ShowRanks(const FVector& Eye, const FVector& Ahead, float FovDeg, float DeltaTime);
	/** Pose sur le corps et ses trophées la donnée par primitive que lit la matière. */
	static void Send(ABSEnemyBase& Enemy, int32 Slot, float Value);
	/** Clarté du trophée d'un Élite, dans sa propre matière : les accessoires ne lisent pas le rang. */
	static void SendTrophy(FMember& Member, ABSEnemyBase& Enemy, float Light);
	/** Suit à l'écran le boss qu'un corps effacé laisse voir : seul l'endroit qui le couvre s'ouvre. */
	static void SendWindow(FMember& Member, ABSEnemyBase& Enemy, const FBSCrowdWindow& Now);
	/** L'effacement a besoin d'une matière découpée : le corps la porte seulement pendant ce temps. */
	static void WearVeil(FMember& Member, ABSEnemyBase& Enemy);
	/** Rend au corps ses matières et les lâche : fin de l'effacement, mort, ou fin du niveau. */
	static void DropVeil(FMember& Member);
	void LightBoss(ABSBossBase& Boss, float Wanted, float DeltaTime);
	void ShowFar(FMember& Member, ABSEnemyBase& Enemy, const FVector& Eye, float FovDeg) const;

	FBSCrowdGrid Grid;
	TArray<FMember> Members;
	TMap<TWeakObjectPtr<const ABSEnemyBase>, int32> Ids;
	TArray<FLitBoss> Bosses;
	FBSFarCrowd Far;
	FBSCrowdRank Rank;
	/** Clarté de la foule montrée (FBSCrowdRank::Force). */
	float Lift = 0.f;
	FDelegateHandle SpawnHandle;
	/** Contrôle au vol, hors version finale : un relevé sur cent est comparé au parcours complet. */
	int32 Checks = 0;
	bool bMissSaid = false;
};
