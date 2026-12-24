#pragma once

#include "Components/ActorComponent.h"
#include "CoreMinimal.h"
#include "Net/BSNetBossFx.h"
#include "BSNetBossDangers.generated.h"

struct FBSBossZone;
class ABSBossBase;
class UProceduralMeshComponent;
class UStaticMeshComponent;

/**
 * Hôte : dangers propres à un boss, que ses zones communes (ABSBossBase::Zones) ne décrivent pas : crachats, flaques et
 * laser de la Mère-Crachat, broyeurs du Grand Recycleur, lunes, poids, rayon et cadran de l'Astrarique. Sans eux, un
 * invité serait frappé par des attaques qu'il ne voit pas. Ils voyagent comme les autres zones, sous leur propre nom.
 */
namespace BSNetBossDangers
{
	BESTSLAYER_API void Gather(const ABSBossBase& Boss, int32 NetId, TArray<FBSNetZone>& Out);
	/** Zone commune d'un boss, telle qu'elle voyage. */
	BESTSLAYER_API FBSNetZone Convert(const FBSBossZone& Zone, int32 NetId);
}

/**
 * Invité : montre les dangers d'un boss. Ceux qui se lisent au sol remplissent ABSBossBase::Zones, que les décalques du
 * jeu dessinent déjà ; les autres (lunes, poids, laser, crachat en vol, quartiers du cadran) ont leur volume ici.
 */
UCLASS(ClassGroup = (BestSlayer))
class BESTSLAYER_API UBSNetDangerView : public UActorComponent
{
	GENERATED_BODY()

public:
	UBSNetDangerView();
	/** Zones connues à cet instant (tous boss confondus) ; ne garde que celles de NetId. */
	void Show(const TArray<FBSNetZone>& All, int32 NetId, float DeltaSeconds);

private:
	struct FShape
	{
		int32 Id = 0;
		TWeakObjectPtr<UStaticMeshComponent> Outer;
		TWeakObjectPtr<UStaticMeshComponent> Inner;
		TWeakObjectPtr<UProceduralMeshComponent> Fan;
		FVector At = FVector::ZeroVector;
		float FlightFrom = -1.f;
		int32 Sectors = 0;
		float Grow = 0.f;
		bool bSeen = false;
	};
	FShape& ShapeOf(int32 Id);
	void Drop(FShape& Shape);
	void ShowBall(const FBSNetZone& Zone, const FVector& At, float RadiusCm, float DeltaSeconds);
	void ShowSpit(const FBSNetZone& Zone);
	void ShowBeam(const FBSNetZone& Zone, float WidthCm, float HeightCm, bool bCore);
	void ShowDial(const FBSNetZone& Zone);
	UStaticMeshComponent* Put(int32 Form, const FLinearColor& Color, float Glow);

	TArray<FShape> Shapes;
};
