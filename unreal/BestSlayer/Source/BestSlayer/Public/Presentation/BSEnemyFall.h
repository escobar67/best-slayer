#pragma once

#include "CoreMinimal.h"
#include "Presentation/BSBodyFall.h"

class ABSEnemyBase;
struct FHitResult;
class USkeletalMeshComponent;
class UWorld;

/**
 * Dépouille d'un petit ennemi dans le moteur (enemy_ragdoll.gd, `feedback.json > enemy_ragdoll`) : le coup fatal emporte son
 * corps, qui bascule, heurte les murs, se pose sur les morts d'avant lui, puis se défait. Tenue par UBSModelPresenter ; calcul de
 * FBSBodyFall, sans collision ni effet sur le jeu. Un type sans pantin, ou un mort de trop (`max` par qualité des effets),
 * garde son clip de mort.
 */
class BESTSLAYER_API FBSEnemyFall
{
public:
	FBSEnemyFall() = default;
	~FBSEnemyFall() { End(); }
	FBSEnemyFall(const FBSEnemyFall&) = delete;
	FBSEnemyFall& operator=(const FBSEnemyFall&) = delete;

	/** Coup fatal : sens (monde), force, et vitesse du corps vivant (cm/s). Id : tirage propre à cet ennemi. */
	bool Begin(ABSEnemyBase& Enemy, const FVector& Blow, bool bHeavy, const FVector& Carried, int64 Id);
	void Tick(ABSEnemyBase& Enemy, float Dt);
	/** Le corps quitte la scène : il ne porte plus personne. */
	void End();

	bool IsOn() const { return bOn; }
	/** Lit ses réglages à l'arrivée de l'ennemi, pas en plein combat. */
	static void Preload(const FString& Kind);
	/** Il commence à se défaire au plus tard à cet âge (s depuis la mort) ; plus tôt s'il gît déjà (MayDissolve). */
	static float LatestDissolveS();
	bool MayDissolve(float AgeS) const;
	/** Un coup plus vieux n'est pas celui qui l'a tué (s). */
	static float FreshBlowS();
	/** Le corps se défait assez pour ne plus porter ceux qui reposent sur lui : ils retombent. */
	void LetGo();
	/** Ligne du corps couché, du bout qui part en dernier (les pieds) à celui qui part d'abord (la tête). */
	void Line(FVector& OutFeet, FVector& OutHead) const;

private:
	FBSBodyFall Fall;
	TWeakObjectPtr<UWorld> World;
	/** Os de chaque point et sa place dans le repère de l'os (cm). */
	TArray<FName> Bones;
	TArray<FVector> Tips;
	/** Os posés par la chute, et leur place au départ. */
	TArray<FName> Laid;
	TArray<FTransform> LaidFrom;
	FString Sound;
	int32 Feet = 0, Head = 0;
	double FloorZ = 0.0;
	float SinceFloor = 0.f;
	/** Depuis quand il gît sans bouger (s). */
	float LainS = 0.f;
	bool bFloor = false;
	float BoundsScale = 1.f;
	/** Tué sous terre : ses os partent de la surface, l'image les y rejoint (cm restants, et part du départ). */
	double BuriedCm = 0.0, BuriedFromCm = 0.0;
	bool bOn = false;
	bool bHolds = false;

	FVector Middle() const;
	/** Murs autour de lui : loin dans le sens du coup (Away), près dans son dos. */
	TArray<FBSFallWall> WallsAround(const ABSEnemyBase& Enemy, const FVector& Away) const;
	/** Unknown : At est dans le décor, le rayon ne dit rien. */
	enum class EFloor : uint8 { Found, Void, Unknown };
	EFloor FloorBelow(const ABSEnemyBase& Enemy, const FVector& At, double DownCm, FHitResult& Hit) const;
	void FollowFloor(const ABSEnemyBase& Enemy, const FVector& At);
	void Lean(TArray<FBSFallBump>& Out) const;
	/** Son du choc, et poussière si c'est le sol. */
	void Land(ABSEnemyBase& Enemy, const FVector& At, bool bGround) const;
	void Pose(USkeletalMeshComponent& Mesh);
};
