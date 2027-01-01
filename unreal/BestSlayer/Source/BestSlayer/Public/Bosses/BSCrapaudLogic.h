#pragma once

#include "CoreMinimal.h"

/**
 * Logique pure de la Mère-Crachat (« le Crapaud » ; GDD design/gdd/boss-scriptes.md, reprise de mere_crachat.gd,
 * laser_lock.gd et boss_zones.gd). Sans moteur : testée au cloud (module « crapaud ») et sur le PC.
 * Positions au sol (X, Y d'Unreal) ; unités au choix de l'appelant tant qu'elles sont cohérentes (l'acteur passe des cm,
 * les tests des mètres, comme les JSON). Aucun hasard ici : l'acteur tire ses valeurs dans son flux « boss » et les passe.
 */

/** Laser verrouillé (attaque « jet », laser_lock.gd ; bosses.json > mere_crachat > attacks > jet). */
namespace BSLaserLock
{
	/** Héros visé parmi Count vivants, tiré par Roll (0..1, flux du boss) ; −1 s'il n'y en a aucun. */
	BESTSLAYER_API int32 PickIndex(int32 Count, float Roll);
	/** Vrai une fois la cible figée : Elapsed secondes de préparation ≥ LockTime. */
	BESTSLAYER_API bool IsLocked(float Elapsed, float LockTime);
	/** Temps laissé pour sortir de la ligne une fois la cible figée (reste de la préparation), ≥ 0. */
	BESTSLAYER_API float DodgeWindow(float Windup, float LockTime);
	/** Point suivi par la cible : rapproche Current de Target (au sol, Z = 0) de FollowSpeed × Dt au plus. */
	BESTSLAYER_API FVector Follow(const FVector& Current, const FVector& Target, float Dt, float FollowSpeed);
	/** Direction du tir au sol, du boss vers le point visé ; point confondu avec le boss (< 1 cm ou 0,01 m) → Fallback. */
	BESTSLAYER_API FVector AimDir(const FVector& BossPos, const FVector& Point, const FVector& Fallback, float MinDist);
	/** Longueur du faisceau : jusqu'au premier mur (Wall, < 0 = aucun), sans dépasser MaxLength. Ex. (34, 70) → 34 ; (−1, 70) → 70. */
	BESTSLAYER_API float BeamLength(float Wall, float MaxLength);
	/** Vrai si HeroPos est dans le faisceau : axe au sol depuis BossPos selon Dir, de Front à Length, à moins de Width / 2. */
	BESTSLAYER_API bool Hits(const FVector& BossPos, const FVector& Dir, float Length, const FVector& HeroPos, float Front, float Width);
	/** Vrai si un héros touché à LastT (s depuis le tir, < 0 = jamais) peut l'être de nouveau à Now (un coup toutes les Tick s). */
	BESTSLAYER_API bool CanHit(float LastT, float Now, float Tick);
	/** Côté vers lequel éjecter un héros touché (perpendiculaire à Dir, au sol, du côté où il se trouve). */
	BESTSLAYER_API FVector PushDir(const FVector& BossPos, const FVector& Dir, const FVector& HeroPos);
	/** Intensité du tir (0..1) à T sur BeamTime : plein dès le départ, s'éteint sur Fade s à la fin, 0 hors du tir. */
	BESTSLAYER_API float FireEnvelope(float T, float BeamTime, float Fade);
	/** Rayon de la cible verticale : de RadiusStart à RadiusLock en LockTime (lissé), puis tenu. */
	BESTSLAYER_API float ReticleRadius(float Elapsed, float LockTime, float RadiusStart, float RadiusLock);
}

/** Géométrie et règles des autres attaques (mere_crachat.gd, boss_zones.gd). */
namespace BSCrapaudMath
{
	/** Count directions au sol en étoile, régulièrement espacées à partir de l'angle Start (radians). */
	BESTSLAYER_API TArray<FVector> StarDirs(float Start, int32 Count);
	/**
	 * Point d'impact d'un crachat du Mortier : Center + (cos Angle, sin Angle) × Dist, gardé dans le carré de demi-côté
	 * Limit autour de ArenaCenter (arena_edge − radius). Le premier crachat d'une salve tombe sur Center (Dist = 0).
	 */
	BESTSLAYER_API FVector MortarSpot(const FVector& Center, float Angle, float Dist, const FVector& ArenaCenter, float Limit);
	/** Orbes recrachés par la Gorgée : ⌈flaques / PerOrb⌉ borné à [Least, Most]. Ex. 6 flaques, 3 par orbe → 2 ; 0 → 1. */
	BESTSLAYER_API int32 GulpOrbs(int32 Puddles, int32 PerOrb, int32 Least, int32 Most);
	/** Direction du I-ème orbe de la Gorgée parmi Count, en éventail de Spread radians autour de Aim (au sol). */
	BESTSLAYER_API FVector FanDir(const FVector& Aim, float Spread, int32 I, int32 Count);
	/**
	 * Aspiration de la Gorgée : déplacement d'un héros en HeroPos vers BossPos pendant Dt, s'il est entre Stop et Radius
	 * (au sol) ; zéro sinon. Ex. héros à 10 m, vitesse 6 m/s, Dt 0,5 s → 3 m vers le boss.
	 */
	BESTSLAYER_API FVector PullStep(const FVector& BossPos, const FVector& HeroPos, float Dt, float Stop, float Radius, float Speed);
	/** Gueule ouverte : vrai si l'origine du coup est devant le boss (au sol, produit scalaire > 0 avec son avant). */
	BESTSLAYER_API bool IsFrontHit(const FVector& BossForward, const FVector& BossPos, const FVector& Origin, float MinDist);
	/**
	 * Déplacement hors attaque (_idle_move) : recule sous KeepMin, avance au-delà de KeepMax, sinon tourne autour du héros
	 * à 60 % de la vitesse. ToTarget au sol, Dist sa longueur.
	 */
	BESTSLAYER_API FVector IdleMove(const FVector& ToTarget, float Dist, float KeepMin, float KeepMax, float Speed);
	/**
	 * Bond de phase 2 : parmi Points positions en étoile (angle de départ StartRad, rayon Radius autour de ArenaCenter),
	 * celle la plus loin de Target ; sans cible, la première. À égalité, la première.
	 */
	BESTSLAYER_API FVector FarPoint(const FVector& ArenaCenter, float StartRad, int32 Points, float Radius, const FVector& Target, bool bHasTarget);
	/** Position pendant le bond à la part K (0..1) : ligne droite de From à To, arc de hauteur Height (sin(K π)). */
	BESTSLAYER_API FVector HopPosition(const FVector& From, const FVector& To, float K, float Height);
	/** Durée (s) de la chute d'un bond coupé, de HeightCm de haut : lourde, jamais instantanée ni flottante. */
	BESTSLAYER_API float FallSeconds(float HeightCm);
	/** Position pendant cette chute à la part K (0..1) : elle accélère vers le sol. */
	BESTSLAYER_API FVector FallPosition(const FVector& From, const FVector& To, float K);
	/** Où elle retombe : sous elle, écartée du héros d'au moins GapCm (Away s'ils sont confondus), à LimitCm du centre au plus. */
	BESTSLAYER_API FVector FallSpot(const FVector& At, const FVector& Hero, float GapCm, const FVector& Away, const FVector& ArenaCenter, float LimitCm);
}

/**
 * Le sol acide de la Mère-Crachat : crachats du Mortier (annoncés, en vol, posés) et flaques d'acide. Les flaques
 * survivent à l'Étourdi ; au-delà de MaxPuddles, la plus vieille disparaît ; la Gorgée les ravale toutes.
 * Une flaque frappe dès sa naissance puis toutes les TickInterval s (hazard.gd), et disparaît après Duration s.
 * Pas fixe : Tick(Dt) avec le pas de l'IA (1/60 s).
 */
struct BESTSLAYER_API FBSCrapaudAcid
{
	/** Crachat du Mortier : marqué au sol pendant la préparation, puis en vol, puis il s'écrase. */
	struct FShot
	{
		int32 Id = 0;
		FVector At = FVector::ZeroVector;
		/** Rang dans la salve (0 = premier : secousse ; les sons s'égrènent selon ce rang). */
		int32 Order = 0;
		/** Temps écoulé depuis l'annonce et durée totale annoncée (préparation + vol) : remplissage du télégraphe. */
		float Elapsed = 0.f;
		float Total = 1.f;
		bool bReleased = false;
		/** Vol restant (s), une fois craché. */
		float FlightLeft = 0.f;
	};
	struct FPuddle
	{
		int32 Id = 0;
		FVector At = FVector::ZeroVector;
		float Age = 0.f;
		float TickLeft = 0.f;
	};
	/** Ce qu'un pas a produit, pour l'acteur (dégâts, événements de présentation). */
	struct FStepResult
	{
		/** Crachats qui viennent de s'écraser (dans l'ordre de la salve). */
		TArray<FShot> Landed;
		/** Flaques qui frappent à ce pas. */
		TArray<FPuddle> PuddleHits;
		/** Flaques retirées à ce pas (fin de durée). */
		TArray<int32> Expired;
	};

	float Duration = 6.f;
	float TickInterval = 0.5f;
	int32 MaxPuddles = 10;

	/** Annonce un crachat en At (durée du télégraphe Total = préparation + vol) ; renvoie son id. */
	int32 Mark(const FVector& At, int32 Order, float Total);
	/** Les crachats annoncés partent : ils s'écrasent dans Flight s. Ids des crachats partis. */
	TArray<int32> Release(float Flight);
	/** Préparation interrompue (Étourdi, changement de phase) : les crachats pas encore partis n'ont pas lieu. Ids retirés. */
	TArray<int32> DropUnreleased();
	/** Avance d'un pas : vols, télégraphes, flaques. */
	FStepResult Tick(float Dt);
	/** Pose une flaque en At ; Evicted reçoit les ids retirés pour rester sous MaxPuddles. Renvoie l'id. */
	int32 AddPuddle(const FVector& At, TArray<int32>& Evicted);
	/** Gorgée : ravale toutes les flaques (et les crachats en vol) ; renvoie le nombre de flaques ravalées. */
	int32 Swallow();
	/** Tout retirer (mort du boss). */
	void Clear();

	const TArray<FShot>& GetShots() const { return Shots; }
	const TArray<FPuddle>& GetPuddles() const { return Puddles; }

private:
	TArray<FShot> Shots;
	TArray<FPuddle> Puddles;
	int32 NextId = 1;
};
