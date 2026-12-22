#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "Presentation/BSAssembleModel.h"
#include "Presentation/BSScrapPlan.h"
#include "BSRecyclerScraps.generated.h"

class ABSBossBase;
class UBoxComponent;
class UStaticMesh;
class UStaticMeshComponent;

/**
 * Morceaux du Grand Recycleur posés dans l'arène dès le début de la partie (`recycler_scraps.gd`) : trois épaves solides
 * qu'on contourne, des débris bas au sol et des pièces perchées dans le décor. Tirés de la graine de la partie
 * (BSScrapPlan). À son arrivée ils volent un à un jusqu'à lui (FBSAssembleModel) ; à sa mort ils jaillissent : les épaves
 * retombent ailleurs, solides, les autres regagnent leur place.
 */
UCLASS()
class BESTSLAYER_API ABSRecyclerScraps : public AActor
{
	GENERATED_BODY()

public:
	ABSRecyclerScraps();

	/** Ceux du monde, posés s'ils manquent (Seed : graine de la partie ; EdgeM : demi-côté de l'aire de jeu). Nul si le bloc `scraps` est coupé. */
	static ABSRecyclerScraps* Ensure(UWorld& InWorld, uint64 Seed, const FVector& CenterCm, float EdgeM);

	/** Ceux du monde, sans les créer. */
	static ABSRecyclerScraps* Find(UWorld& InWorld);

	int32 Num() const { return Pieces.Num(); }
	/** Place de chaque morceau, dans l'ordre des pièces. */
	TArray<FBSScrapHome> GetHomes() const;
	/** L'assemblage tient le morceau Index à cette pose ; ses collisions sont coupées tant qu'il est tenu. */
	void Hold(int32 Index, const FBSScrapPose& Pose);
	/** Tous cachés et sans collision : ils sont dans le boss. */
	void Swallow();
	/** Mort du boss : ils jaillissent de Center (cm). */
	void Scatter(const FVector& Center);
	/** Vrai si une épave solide occupe l'arène en ce moment. */
	bool IsSolid() const;
	/** Bloc `bosses.json > grand_recycleur > scraps`. */
	const FBSVfxSheet& GetConfig() const { return Cfg; }

	virtual void Tick(float DeltaSeconds) override;

private:
	struct FPiece
	{
		TWeakObjectPtr<UStaticMeshComponent> Visual;
		/** Épaves seulement. */
		TWeakObjectPtr<UBoxComponent> Solid;
		/** Forme de repli : décalage et taille du cube du moteur. */
		FTransform Local = FTransform::Identity;
		FTransform Rest = FTransform::Identity;
	};
	struct FFlight
	{
		int32 Index = 0;
		FTransform From = FTransform::Identity;
		FTransform To = FTransform::Identity;
		float Age = 0.f;
		float DurationS = 1.f;
		float ApexCm = 600.f;
		float Turns = 1.f;
	};

	UPROPERTY(Transient) TArray<TObjectPtr<UStaticMesh>> Meshes;
	FBSVfxSheet Cfg;
	TArray<FPiece> Pieces;
	TArray<FFlight> Flights;
	uint64 PlanSeed = 0;
	float ArenaEdgeM = 27.f;
	int32 Scatters = 0;

	void Build(uint64 Seed, float EdgeM);
	void AddPiece(const FBSScrapSpot& Spot);
	FTransform PlaceOf(const FBSScrapSpot& Spot) const;
	void SetPose(const FPiece& Piece, const FTransform& Pose) const;
	void SetSolid(const FPiece& Piece, bool bOn) const;
	void Land(const FFlight& Flight);

	bool IsFree(const FVector2D& Pos, const FVector& SizeM, float YawRad) const;
	/** Sol de la cour sous ce point (m, repère de l'arène) ; 0 si rien. */
	float FloorM(const FVector2D& Pos) const;
	bool TopAt(const FVector2D& Pos, float& OutM) const;
};
