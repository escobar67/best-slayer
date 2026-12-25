#pragma once

#include "CoreMinimal.h"
#include "Hero/Control/BSHeroPoseMath.h"

/**
 * Geste propre d'une riposte de boss (`unreal/BestSlayer/Data/boss_gestures.json`) : un morceau d'un clip existant, joué
 * à l'endroit ou à l'envers, et quelques os tournés par-dessus. Chaque riposte a ainsi sa silhouette de préparation sans
 * nouveau clip. Logique pure ; le présentateur ramène les rotations dans le repère des os (UBSModelPresenter).
 */

/** Un os tourné : vecteur de rotation en degrés, X droite, Y avant, Z haut du corps du boss. */
struct BESTSLAYER_API FBSBossTurn
{
	FName Bone;
	FVector Deg = FVector::ZeroVector;
};

struct BESTSLAYER_API FBSBossGesture
{
	/** Clip emprunté (nom de l'asset) ; vide : aucun geste, le clip habituel est joué entier. */
	FString Clip;
	/** Morceau joué, en part du clip ; à l'envers si From > To. */
	float From = 0.f;
	float To = 1.f;
	TArray<FBSBossTurn> Turns;
	/** Temps pour prendre la pose (s) ; la préparation l'ignore : elle y arrive à l'instant du coup. */
	float SettleS = 0.12f;
	/** Tremblement des os tournés : degrés, battements par seconde. */
	float ShakeDeg = 0.f;
	float ShakeHz = 0.f;
	/** Corps soulevé pendant le geste (m à l'écran) : retourné, il ne traverse pas le sol. */
	float LiftM = 0.f;
	/** Temps pour rendre les os au clip suivant (s) ; négatif : celui de tous les gestes. */
	float ReleaseS = -1.f;
	/** Pieds que le geste lève (noms d'os) ; les autres restent où ils sont. */
	TArray<FString> FreeFeet;

	bool IsValid() const { return !Clip.IsEmpty(); }
	float Span() const { return To - From; }
};

/** Mène les os d'un geste au suivant, sans saut ; au bout, il les rend au clip. */
class BESTSLAYER_API FBSBossGesturePlayer
{
public:
	/** Prend la pose de Gesture en RiseS secondes. */
	void Start(const FBSBossGesture& Gesture, float RiseS);
	/** Rend les os au clip, en DefaultS secondes sauf si le geste a son propre temps. */
	void Release(float DefaultS);
	void Tick(float Dt);
	/** Os à tourner maintenant ; vide au repos. */
	const TArray<FBSBossTurn>& GetTurns() const { return Now; }
	/** Corps soulevé maintenant (m). */
	float GetLiftM() const { return Lift; }
	const TArray<FString>& GetFreeFeet() const { return FreeFeet; }

private:
	struct FMove
	{
		FName Bone;
		FVector From = FVector::ZeroVector;
		FVector To = FVector::ZeroVector;
	};
	TArray<FMove> Moves;
	TArray<FBSBossTurn> Now;
	float Clock = 0.f;
	float RiseS = 0.f;
	float ShakeDeg = 0.f;
	float ShakeHz = 0.f;
	float OwnReleaseS = -1.f;
	TArray<FString> FreeFeet;
	float Lift = 0.f, LiftFrom = 0.f, LiftTo = 0.f;

	void Aim(const TArray<FBSBossTurn>& Targets, float InRiseS);
	/** Même rotation, un tour de moins au-delà du demi-tour : un os qui a fait le tour revient au plus court. */
	static FVector Shortest(const FVector& Deg);
};

/** Le geste posé sur le corps : sur le clip et ses fondus, avant le regard, le choc et les pieds tenus. */
namespace BSBossGesturePose
{
	/**
	 * Tourne chaque os autour de son attache. Bones : rangs des os (parent avant enfant dans Locals), −1 : absent ; Turns :
	 * vecteurs de rotation (rad, repère du modèle) ; Lift : corps entier, unités du modèle.
	 */
	BESTSLAYER_API void Apply(const TArray<int32>& Parents, const TArray<int32>& Bones, const TArray<FVector>& Turns, const FVector& Lift, TArray<FBSPoseBone>& Locals);
}
