#pragma once

#include "Components/ActorComponent.h"
#include "CoreMinimal.h"
#include "Templates/SubclassOf.h"
#include "Waves/BSWaveFlow.h"
#include "BSWaveWorld.generated.h"

class ABSEnemyBase;

/** D'où vient un ennemi des vagues : posé à l'apparition, lu par l'XP, les butins et le comptage des vagues. */
UCLASS(ClassGroup = (BestSlayer))
class BESTSLAYER_API UBSWaveSpawnInfo : public UActorComponent
{
	GENERATED_BODY()

public:
	/** Vague en cours à la sortie. */
	UPROPERTY(BlueprintReadOnly, Category = "Best Slayer|Vagues") int32 Wave = 0;
	/** Vague que cet ennemi retient ; 0 : renfort de boss. */
	UPROPERTY(BlueprintReadOnly, Category = "Best Slayer|Vagues") int32 HoldsWave = 0;
	UPROPERTY(BlueprintReadOnly, Category = "Best Slayer|Vagues") bool bElite = false;
	/** Affixes de l'Élite (rapide, blinde, incendiaire, instable) ; vides sinon. */
	UPROPERTY(BlueprintReadOnly, Category = "Best Slayer|Vagues") FString Affix;
	UPROPERTY(BlueprintReadOnly, Category = "Best Slayer|Vagues") FString Affix2;
	UPROPERTY(BlueprintReadOnly, Category = "Best Slayer|Vagues") bool bAmbush = false;
	UPROPERTY(BlueprintReadOnly, Category = "Best Slayer|Vagues") bool bBossAdd = false;
	/** XP = valeur du type × XpMult (Élite) × XpScale (palier de temps et coop). */
	UPROPERTY(BlueprintReadOnly, Category = "Best Slayer|Vagues") int32 XpMult = 1;
	UPROPERTY(BlueprintReadOnly, Category = "Best Slayer|Vagues") float XpScale = 1.f;
	/** Part d'XP et de butin d'une vague plus peuplée (FBSWaveOrder::Share). */
	UPROPERTY(BlueprintReadOnly, Category = "Best Slayer|Vagues") float Share = 1.f;

	/** Provenance d'un acteur ; nullptr s'il ne vient pas des vagues. */
	static const UBSWaveSpawnInfo* Of(const AActor* Actor);
};

/** Sol de l'arène vu par le placement des vagues (wave_manager.gd > _spawn_floor_free, _boss_point_in_view). */
class BESTSLAYER_API FBSWaveWorldGround final : public IBSWaveGround
{
public:
	/** Origin : centre de l'arène, au sol (position du directeur). Tables doit vivre aussi longtemps que cet objet. */
	FBSWaveWorldGround(const UWorld* InWorld, const FVector& InOrigin, const FBSWaveTables& InTables) : World(InWorld), Origin(InOrigin), Tables(InTables) {}

	virtual bool IsFree(const FVector2D& Point) const override;
	virtual bool IsCalm(const FVector2D& Point) const override;
	virtual bool SeesPoint(const FVector2D& From, const FVector2D& To) const override;

	/** Le sol plat de l'arène sous Point (cm) ; faux sinon. bOutNothing (facultatif) : vrai s'il n'y a aucun sol du tout. */
	bool FindFloor(const FVector2D& Point, FVector& OutFeet, bool* bOutNothing = nullptr) const;

private:
	const UWorld* World;
	FVector Origin = FVector(0.0, 0.0, 0.0);
	const FBSWaveTables& Tables;
};

/** Zone au sol qui blesse (cm) : flaque de l'Incendiaire, éclat de l'Instable, acide du Crapaud. */
struct FBSWaveHazard
{
	FVector Center = FVector::ZeroVector;
	float RadiusCm = 0.f;
};

/**
 * Pont entre les vagues pures (BSWaveFlow.h) et le monde Unreal. Le directeur de partie appelle, à chaque pas :
 *   Input.LivingHeroes = BSWaveWorld::LivingHeroes(World, Origin);
 *   Input.Hazards = BSWaveWorld::CollectHazards(World, Origin);
 *   Input.Ground = &Ground;                                        // FBSWaveWorldGround
 *   … Flow.Step(…), puis sur GroupArrived : BSWaveWorld::SpawnOrder(…) pour chaque FBSWaveOrder.
 * Origin : centre de l'arène, au sol.
 */
namespace BSWaveWorld
{
	/** Point au sol Godot (m) → monde (cm), à la hauteur d'Origin ; et l'inverse. */
	BESTSLAYER_API FVector ToWorld(const FVector2D& Point, const FVector& Origin);
	BESTSLAYER_API FVector2D ToArena(const FVector& Location, const FVector& Origin);

	/** Types que le jeu Unreal sait faire apparaître (FBSWaveSelection::AvailableTypes). */
	BESTSLAYER_API TArray<FString> SpawnableTypes();
	/** Classe d'un ennemi, en version Élite ou non ; nullptr si le type n'est pas porté. */
	BESTSLAYER_API TSubclassOf<ABSEnemyBase> ClassFor(const FString& TypeId, bool bElite);

	/** Lit arena_waves.json, enemies.json et arena_maps.json. AvailableTypes vide : SpawnableTypes(). Les erreurs vont au journal. */
	BESTSLAYER_API bool LoadTables(FBSWaveSelection Selection, FBSWaveTables& Out);

	/** Héros vivants des joueurs, au sol ; OutFacings (facultatif) : le regard de leur caméra, dans le même ordre. */
	BESTSLAYER_API TArray<FVector2D> LivingHeroes(const UWorld* World, const FVector& Origin, TArray<FVector2D>* OutFacings = nullptr);
	/** Zones encore dangereuses, alerte comprise, avec leur vrai rayon. */
	BESTSLAYER_API TArray<FBSWaveHazard> ListHazards(const UWorld* World);
	/** Les mêmes, en points de l'arène. */
	BESTSLAYER_API TArray<FVector2D> CollectHazards(const UWorld* World, const FVector& Origin);

	/** Fin de partie : éteint toutes les zones d'affixe, sans blesser (à appeler avec NotifyMatchOver et à la victoire). */
	BESTSLAYER_API void ClearHazards(const UWorld* World);

	/**
	 * Fait apparaître un ennemi annoncé, face au héros le plus proche, avec sa montée de vague, ses affixes et son
	 * UBSWaveSpawnInfo. nullptr si le type n'est pas porté. SpawnOwner : le directeur.
	 */
	BESTSLAYER_API ABSEnemyBase* SpawnOrder(UWorld* World, const FBSWaveOrder& Order, const FVector& Origin, const FBSWaveWorldGround& Ground,
		const TArray<FVector2D>& Heroes, AActor* SpawnOwner);

	/** Ramène un ennemi sorti de l'arène au point donné par FBSWaveFlow::RecoverEscaped, sans vitesse. */
	BESTSLAYER_API void Bring(ABSEnemyBase* Enemy, const FVector2D& Point, const FVector& Origin, const FBSWaveWorldGround& Ground);
}
