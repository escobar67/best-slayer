#pragma once

#include "CoreMinimal.h"
#include "Audio/BSAudioTypes.h"

/**
 * Le corps, le danger et les lieux qu'on entend (audit du 2026-12-24, S1, S2, S9, S10, S13, S14) : règles pures, testées
 * dans le cloud. Elles observent ce que tout joueur voit déjà (place, vitesse, pieds, jauges) : rien ne passe par le réseau
 * et rien n'est écrit dans le jeu. UBSWorldSoundSubsystem les nourrit et joue ce qu'elles disent.
 */

/** Ce qu'on voit d'un corps pendant une image. */
struct BESTSLAYER_API FBSBodyFrame
{
	float Dt = 0.f;
	/** Vitesse à plat et verticale (m/s). */
	float SpeedMs = 0.f;
	float RiseMs = 0.f;
	bool bGrounded = true;
	/** Direction de marche (degrés), pour les demi-tours. */
	float HeadingDeg = 0.f;
	/** Hauteur des deux pieds au-dessus du sol du corps (m) ; bFeet faux : l'animation ne les donne pas. */
	bool bFeet = false;
	float FootM[2] = {0.f, 0.f};
};

/** Ce qu'il fait entendre pendant cette image. */
struct BESTSLAYER_API FBSBodySounds
{
	bool bStep = false;
	bool bJump = false;
	bool bLand = false;
	bool bHardLand = false;
	/** Départ, arrêt net ou demi-tour : le tissu suit. */
	bool bRustle = false;
};

/** Suit un corps : le pied qui se pose, le saut, la réception, le tissu. */
class BESTSLAYER_API FBSBodyTracker
{
public:
	/** Pas au contact du pied ; sans pied, ou si l'animation n'en pose plus, à la distance StrideM. */
	FBSBodySounds Tick(const FBSBodyFrame& In, float StrideM, float HardLandMs, float DashMs);

private:
	bool FootDown(int32 Foot, float HeightM, float Dt);

	float Height[2] = {0.f, 0.f};
	bool bFalling[2] = {false, false};
	bool bSeenFeet = false;
	float Lowest[2] = {0.f, 0.f};
	float SinceStepS = 1.f;
	float SinceStepM = 0.f;
	float SinceRustleS = 1.f;
	float WasSpeed = 0.f;
	float WasHeading = 0.f;
	float FallMs = 0.f;
	bool bWasGrounded = true;
	bool bStarted = false;
	float AirS = 0.f;
};

/** Souffles d'attaque : le premier d'un enchaînement se tait, un sur EffortEvery souffle. */
struct BESTSLAYER_API FBSEffortCounter
{
	int32 Chain = 0;
	/** SinceAttackS : temps depuis la dernière attaque, tel que le volant du héros le donne. Vrai : ce coup souffle. */
	bool Tick(float SinceAttackS, const FBSHeroVoiceRules& Rules);

private:
	float Before = 100.f;
};

/** Une jauge qui se remplit : vrai une seule fois, quand elle devient pleine après avoir été entamée. */
struct BESTSLAYER_API FBSReadyWatch
{
	/** LeftShare : part de recharge restante (1 vient de partir, 0 prêt, négatif : pas de capacité). */
	bool Tick(float LeftShare);

private:
	bool bSpent = false;
};

/** Frappe évitée de peu : armée quand le coup part tout près, dite si rien n'a touché WindowS plus tard. */
struct BESTSLAYER_API FBSMissWatch
{
	/** La frappe part à DistanceM de moi ; ToHeroDot : cosinus entre le regard de l'ennemi et moi. */
	void Strike(const FVector& At, float DistanceM, float ToHeroDot, const FBSNearMissRules& Rules);
	/** Un coup m'a touché : plus rien n'est « raté ». */
	void Struck() { LeftS = 0.f; }
	bool Tick(float Dt);
	FVector Where = FVector::ZeroVector;

private:
	float LeftS = 0.f;
};

/** Un tir qui me croise : vrai une fois, au plus près, s'il passe à moins de ShotM sans toucher. */
struct BESTSLAYER_API FBSPassBy
{
	bool Tick(float DistanceM, float ShotM);

private:
	float Before = 1e6f;
	bool bTold = false;
	bool bCloser = false;
};

/** Creux de la musique devant les coups : attaque, tenue, relâche (`music_push`). */
class BESTSLAYER_API FBSMusicPush
{
public:
	/** Un son part : EventId, sa priorité et ce que la distance lui retire (dB ≤ 0) : un coup lointain n'écarte rien. */
	void Feed(const FBSMusicPushRules& Rules, const FString& EventId, int32 Priority, float DistanceDb);
	/** Creux du moment (dB ≤ 0), Dt s plus tard. */
	float Tick(const FBSMusicPushRules& Rules, float Dt);

private:
	float NowDb = 0.f;
	float WantDb = 0.f;
	float HoldS = 0.f;
};

struct BESTSLAYER_API FBSWorldSoundRules
{
	/** `pas_<sol>_<poids>` ; "" si le sol ou le poids manque. */
	static FString StepEvent(const FBSBodyRules& Rules, const FString& MapId, const FBSWalkerDef& Walker);
	/** Attente avant l'événement rare N du point Index (s) : hachage dans [MinS, MaxS], sans hasard de jeu. */
	static float RareDelay(const FBSPlacePoint& Point, int32 Index, int32 N);
	/** Creux de la musique : le plus profond des deux, jamais leur somme. DuckDb : ducking des télégraphes de boss. */
	static float MusicDipDb(float PushDb, float DuckDb) { return FMath::Min(PushDb, DuckDb) - DuckDb; }
	/** Deux sons d'une même bouche : le nouveau la prend s'il compte autant ou plus (P1 le plus fort). */
	static bool MouthTakes(int32 NewPriority, int32 HeldPriority) { return NewPriority <= HeldPriority; }
};
