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

/** Souffles d'attaque : jamais sur un coup isolé, et pas plus d'un par écart tiré (10 à 15 par minute de combat). */
struct BESTSLAYER_API FBSEffortCounter
{
	int32 Chain = 0;
	/** SinceAttackS : temps depuis la dernière attaque, tel que le volant du héros le donne. Vrai : ce coup souffle. */
	bool Tick(float SinceAttackS, float Dt, const FBSHeroVoiceRules& Rules);

private:
	float Before = 100.f;
	float SinceBreathS = 100.f;
	int32 Drawn = 0;
};

enum class EBSReadyTell : uint8 { None, Soft, Full };

/**
 * Une jauge qui se remplit : le dit une seule fois, quand elle devient pleine après avoir été entamée. Toujours dit, pour
 * qu'on puisse s'y fier : à pleine voix au répit, plus bas en plein enchaînement ou juste après l'avoir déjà dit.
 */
struct BESTSLAYER_API FBSReadyWatch
{
	/** LeftShare : part de recharge restante (1 vient de partir, 0 prêt, négatif : pas de capacité). */
	EBSReadyTell Tick(float LeftShare, float SinceAttackS, float Dt, const FBSReadyRules& Rules);

private:
	bool bSpent = false;
	float SpentS = 0.f;
	float SinceFullS = 1000.f;
};

/**
 * Frappe évitée de peu, une montre par ennemi : armée quand le coup part vers moi, elle suit l'ennemi tant qu'il frappe
 * (un Volant plonge de 10 m) et parle si son point le plus proche était sous ReachM sans que rien ne m'ait touché.
 */
struct BESTSLAYER_API FBSMissWatch
{
	/** La frappe part à DistanceM de moi ; ToHeroDot : cosinus entre le regard de l'ennemi et moi. */
	void Strike(float DistanceM, float ToHeroDot, const FBSNearMissRules& Rules);
	/** Un coup m'a touché, ou l'ennemi est mort : il n'y a plus de raté. */
	void Cancel() { bArmed = false; }
	/** bStriking : la frappe est encore en cours. */
	bool Tick(float DistanceM, bool bStriking, float Dt, float ReachM);
	bool IsArmed() const { return bArmed; }

private:
	bool bArmed = false;
	float NearestM = 0.f;
	float LeftS = 0.f;
};

/** Un tir qui me croise : vrai une fois, quand il s'éloigne encore en vol après être passé à moins de ShotM. */
struct BESTSLAYER_API FBSPassBy
{
	/**
	 * bFlying : ni éclaté, ni renvoyé ; un tir arrêté ne « frôle » plus jamais. TouchM : chez un invité, un tir passé
	 * plus près que ça a peut-être touché, seul l'hôte le sait : on se tait (0 : le tir dit lui-même qu'il a touché).
	 */
	bool Tick(float DistanceM, bool bFlying, float Dt, float ShotM, float TouchM = 0.f);
	/** Un coup m'a touché pendant qu'il passait. */
	void Cancel() { bOver = true; }

private:
	float NearestM = 1e6f;
	float SinceNearS = 0.f;
	/** Vu venir de loin : un tir né contre moi (le mien, renvoyé) ne me frôle pas. */
	bool bComing = false;
	bool bOver = false;
};

/**
 * Creux de la musique devant les coups : attaque, tenue, relâche (`music_push`). Une annonce seule a tout son creux ;
 * quand elles pleuvent, le budget l'use et la musique revient porter la mêlée au lieu de s'effacer.
 */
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
	/** Creux récent (dB·s), oublié en BudgetS. */
	float SpentDbS = 0.f;
};

struct BESTSLAYER_API FBSWorldSoundRules
{
	/** Passe-bas de la musique grand ouvert (Hz). */
	static constexpr float OpenHz = 18000.f;
	/** Passe-bas du moment : glisse vers Filter.Hz quand la vie est basse, se rouvre sinon ; en octaves, donc sans marche. */
	static float LowLifeHz(float NowHz, bool bLow, const FBSLowLifeFilter& Filter, float Dt);
	/** `pas_<sol>_<poids>` ; "" si le sol ou le poids manque. */
	static FString StepEvent(const FBSBodyRules& Rules, const FString& MapId, const FBSWalkerDef& Walker);
	/** Le même, au point P (mètres depuis le centre de l'arène, axes d'Unreal) : fer du moule et des grilles, pierre autour. */
	static FString StepEvent(const FBSBodyRules& Rules, const FString& MapId, const FBSWalkerDef& Walker, const FVector& P);
	/** Un pas d'ennemi s'entend-il : Closer ennemis vivants sont plus près du héros que lui. */
	static bool FoeHeard(const FBSBodyRules& Rules, int32 Closer) { return Rules.FoesMax <= 0 || Closer < Rules.FoesMax; }
	/** Attente avant l'événement rare N du point Index (s) : hachage dans [MinS, MaxS], sans hasard de jeu. */
	static float RareDelay(const FBSPlacePoint& Point, int32 Index, int32 N);
	/** Ancien ducking des télégraphes (−4 dB sans rampe, tout le son) : éteint dès que l'enveloppe et son budget font ce travail. */
	static float DuckDb(const FBSMusicPushRules& Push, float ModelDb) { return Push.bOn ? 0.f : ModelDb; }
	/** Creux de la musique : le plus profond des deux, jamais leur somme. DuckDb : ducking des télégraphes de boss. */
	static float MusicDipDb(float PushDb, float DuckDb) { return FMath::Min(PushDb, DuckDb) - DuckDb; }
	/** Creux gardé sous le passe-bas de vie basse : PushShare filtre fermé, entier filtre ouvert ; plus MusicDb, qui laisse son grave au cœur. */
	static float PushUnderFilter(float PushDb, float FilterHz, const FBSLowLifeFilter& Filter);
	/** Passe-bas d'un thème. En pause, un thème en couches est déjà allégé : il reste clair ; une piste unique s'étouffe. */
	static float MusicHz(bool bPaused, bool bLayered, float LowLife, float PauseHz) { return !bPaused ? LowLife : (bLayered ? OpenHz : PauseHz); }
	/** Deux sons d'une même bouche : le nouveau la prend s'il compte autant ou plus (P1 le plus fort). */
	static bool MouthTakes(int32 NewPriority, int32 HeldPriority) { return NewPriority <= HeldPriority; }
};
