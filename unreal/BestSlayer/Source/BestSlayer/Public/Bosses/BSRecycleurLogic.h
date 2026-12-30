#pragma once

#include "CoreMinimal.h"

/**
 * Logique pure du Grand Recycleur (GDD design/gdd/boss-scriptes.md > Le Grand Recycleur ; reprise de
 * src/gameplay/bosses/grand_recycleur.gd, boss_zones.gd > bounce, src/vfx/boss_assemble_arrival.gd et
 * src/gameplay/bosses/rouages_vivants.gd). Sans acteur ni monde : testée dans le cloud (run.sh) et sur le PC.
 *
 * Repère : positions au sol (X, Y d'Unreal), Z ignoré ; unités au choix de l'appelant tant qu'elles sont cohérentes
 * (l'acteur passe des cm, les tests des m). « Rel » = relatif au centre de l'arène (Godot : l'arène est centrée sur 0).
 * Droite d'une direction F au sol = (−F.Y, F.X) : avec Z en haut et Y à droite d'Unreal, c'est la droite du boss,
 * comme fwd × UP dans Godot.
 */
namespace BSRecycleurMath
{
	/** Droite (au sol, unitaire) d'une direction au sol. */
	BESTSLAYER_API FVector RightOf(const FVector& Fwd);
	/** Tourne une direction au sol de Angle radians (sens trigonométrique vu du dessus d'Unreal). */
	BESTSLAYER_API FVector RotateFlat(const FVector& Dir, float Angle);

	/**
	 * Griffes : [avant-gauche, avant-droite, centre], à Reach devant Here, ±Side sur le côté.
	 * Ex. Here 0, Fwd +X, Reach 4,5, Side 3,2 → (4,5 ; −3,2), (4,5 ; 3,2), (4,5 ; 0).
	 */
	BESTSLAYER_API TArray<FVector> ClawSpots(const FVector& Here, const FVector& Fwd, float Reach, float Side);

	/**
	 * Point de chute d'un cube : Center + (cos A, sin A) × Dist, borné dans le carré [−Limit ; Limit] autour du centre
	 * de l'arène (jamais hors de l'arène ni dans les broyeurs : un cube reste atteignable).
	 */
	BESTSLAYER_API FVector CubeSpot(const FVector& Center, float Angle, float Dist, float Limit, const FVector& ArenaCenter);
	/** Bord utile d'un cube : bord intérieur des broyeurs (phase 2+) ou bord de l'arène, moins le côté du cube. */
	BESTSLAYER_API float CubeLimit(int32 Phase, float ArenaEdge, float EdgeMargin, float CubeSize);

	/**
	 * Scies : Count directions en éventail autour de Fwd, de −Angle à +Angle (grand_recycleur.gd : angle × (i − (n−1)/2)
	 * × 2 / max(n − 1, 1)). Une seule scie part droit devant.
	 */
	BESTSLAYER_API TArray<FVector> SawDirs(const FVector& Fwd, float AngleRad, int32 Count);

	/**
	 * Annonce d'une scie lancée à Launch du boss : longueur parcourue par son centre pour que la bande (bouts ronds de
	 * rayon Reach = scie + corps du héros) finisse à Tip. La bande commence donc à Launch − Reach, là où elle touche.
	 */
	BESTSLAYER_API float SawMarkLength(float Launch, float Tip, float Reach);

	/** Bord intérieur des broyeurs (demi-côté du carré sûr) : arena_edge − edge_margin. */
	BESTSLAYER_API float GrinderInnerEdge(float ArenaEdge, float EdgeMargin);
	/** Vrai si Rel est dans les broyeurs : |x| ou |y| au-delà du bord intérieur. */
	BESTSLAYER_API bool InGrinder(const FVector& Rel, float InnerEdge);
	/** Bord sur lequel les scies rebondissent : bord intérieur des broyeurs en phase 2+, sinon arena_edge − rayon. */
	BESTSLAYER_API float SawEdge(int32 Phase, float ArenaEdge, float EdgeMargin, float SawRadius);

	/** Rebond sur le carré de demi-côté Edge (boss_zones.gd > bounce) : la composante qui sort est inversée. */
	BESTSLAYER_API FVector Bounce(const FVector& Rel, const FVector& Dir, float Edge);

	/**
	 * Scie contre cube (boîte alignée sur les axes, demi-côté HalfCube) : si la scie de rayon Radius en SawPos touche le
	 * cube en CubePos ET va vers lui, sa direction rebondit (réflexion sur la normale centre du cube → scie ; inversée si
	 * la scie est au centre) et bHit passe à vrai. Sinon Dir est rendu tel quel.
	 */
	BESTSLAYER_API FVector SawCubeBounce(const FVector& SawPos, const FVector& Dir, const FVector& CubePos, float HalfCube, float Radius, bool& bHit);

	/**
	 * Aimant : un pas du cube vers le boss à Speed × Dt. bArrived = déjà à Arrive ou moins (le cube est alors détruit
	 * sans bouger, comme grand_recycleur.gd > _tick_pulled).
	 */
	BESTSLAYER_API FVector MagnetStep(const FVector& Cube, const FVector& BossPos, float Speed, float Dt, float Arrive, bool& bArrived);

	/** Couloir de l'Aimant : du cube vers le boss (direction unitaire et longueur, au sol). */
	BESTSLAYER_API void MagnetLane(const FVector& Cube, const FVector& BossPos, FVector& OutDir, float& OutLength);
}

/**
 * Griffes (claws) : gauche à 0 s, droite à Gap, puis la centrale Last plus tard (Last = max(final_delay, min_telegraph))
 * avec une onde à sauter. Avance d'un pas avec Advance ; chaque pas rend les coups à porter.
 * Ex. Gap 0,45, Last 0,6 : coups au 1er pas (gauche), à 0,45 s (droite), à 1,05 s (centre + onde, fin).
 */
struct BESTSLAYER_API FBSClawSequence
{
	float Gap = 0.45f;
	float Last = 0.6f;
	/** 0 : rien porté ; 1 : gauche portée ; 2 : droite portée, centrale annoncée ; 3 : fini. */
	int32 Step = 0;
	float Time = 0.f;

	/** Coups de ce pas : bLeft, bRight, bCenter (la centrale lance l'onde et termine l'attaque). */
	struct FStrikes { bool bLeft = false; bool bRight = false; bool bCenter = false; };

	void Start(float InGap, float InLast) { Gap = InGap; Last = InLast; Step = 0; Time = 0.f; }
	FStrikes Advance(float Dt);
	/** Remplissage du télégraphe de la centrale (0..1), 0 tant qu'elle n'est pas annoncée. */
	float FinalProgress() const;
	bool IsDone() const { return Step >= 3; }
};

/**
 * Fonte (meltdown) : trois ondes de feu à Waves (s), la phase active dure jusqu'à la dernière + Settle, puis le boss
 * évacue la chaleur (exposé Exposed s, dégâts subis × exposed_mult). Ex. [0 ; 0,6 ; 1,5] + 0,5 → fin à 2,0 s.
 */
namespace BSRecycleurMeltdown
{
	BESTSLAYER_API float ActiveDuration(const TArray<float>& Waves, float Settle);
}

/**
 * Calendrier de l'apparition « assemble » (boss_assemble_arrival.gd, refonte du 2026-12-12) : les morceaux posés dans
 * l'arène volent un à un jusqu'au boss, qui se construit pièce par pièce (des pieds aux scies), puis gros plan sur les
 * scies qui montent en régime, cri, carte-titre. Instants en s depuis l'apparition. Valeurs : bosses.json > arrival.
 */
struct BESTSLAYER_API FBSAssembleTiming
{
	float LiftT = 0.8f;
	float FlightS = 1.3f;
	float SnapEveryS = 0.3f;
	float SnapMinS = 0.12f;
	float BuildEndT = 7.f;
	float JoinDelayS = 0.25f;
	float RevealDelayS = 0.3f;
	float SpinInS = 0.6f;
	float SpinRampS = 2.2f;
	float SpinRampPow = 2.f;
	float SpinOutS = 0.5f;

	/** Écart entre deux arrivées : SnapEveryS, resserré pour finir à BuildEndT, jamais sous SnapMinS. */
	float SnapStep(int32 Count) const;
	/** Arrivée du i-ème morceau (ordre d'arrivée). */
	float LandTime(int32 I, int32 Count) const;
	/** Envol du i-ème morceau (FlightS avant son arrivée). */
	float LiftTime(int32 I, int32 Count) const { return LandTime(I, Count) - FlightS; }
	/** Boss complet (vapeur, matière rendue). */
	float JoinTime(int32 Count) const;
	float SpinStart(int32 Count) const { return JoinTime(Count) + SpinInS; }
	float SpinEnd(int32 Count) const { return SpinStart(Count) + SpinRampS; }
	float RoarTime(int32 Count) const { return SpinEnd(Count) + SpinOutS; }
	float RevealTime(int32 Count) const { return RoarTime(Count) + RevealDelayS; }
	/** Régime des scies (0..1) à l'instant Time : 0 avant SpinStart, courbe ^SpinRampPow, 1 à SpinEnd. */
	float SpinPower(float Time, int32 Count) const;
	/** Pièce du boss formée par le i-ème morceau (parts égales, dans l'ordre). */
	static int32 PartOfPiece(int32 I, int32 Count, int32 Parts);
	/** Morceau dont la pose fait apparaître la pièce P (le dernier de ses morceaux). */
	static int32 LastPieceOfPart(int32 P, int32 Count, int32 Parts);
	/** Ordre d'arrivée : indices de Homes triés par angle autour de Spot (atan2 Y, X), en partant de StartAngle. */
	static TArray<int32> ArrivalOrder(const TArray<FVector>& Homes, const FVector& Spot, float StartAngle);
};

/**
 * Rouages vivants (rouages_vivants.gd) : les scies d'épaule tournent tant que le boss vit, avec flou de vitesse,
 * jet d'étincelles et grosses gerbes de temps en temps. Présentation seulement ; valeurs de model > rouages_vivants.
 */
struct BESTSLAYER_API FBSSawSpin
{
	float SparkMinRpm = 200.f;
	float SparkFullRpm = 600.f;
	float BlurMinRpm = 200.f;
	float BlurFullRpm = 600.f;
	float StreamRate = 0.f;
	float SparkEveryMinS = 0.6f;
	float SparkEveryMaxS = 1.6f;

	/** Angle (rad, 0..2π) après Seconds s à Rpm tours/min. */
	static float AngleAfter(float Rpm, float Seconds);
	/** Part (0..1) des étincelles : rien sous SparkMinRpm, tout à SparkFullRpm. */
	float SparkShare(float Rpm) const;
	/** Part (0..1) du flou de vitesse. */
	float BlurShare(float Rpm) const;
	/** Étincelles/s du jet permanent : StreamRate × SparkShare. */
	float StreamRateAt(float Rpm) const { return StreamRate * SparkShare(Rpm); }
	/** Attente (s) avant la grosse gerbe N du rouage I : hachage déterministe (pas de hasard de jeu). */
	float SparkDelay(int32 I, int32 N) const;
};
