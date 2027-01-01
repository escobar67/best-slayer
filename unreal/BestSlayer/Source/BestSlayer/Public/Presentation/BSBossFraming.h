#pragma once

#include "CoreMinimal.h"

/**
 * Cadrage d'un boss géant (propre à Unreal, G12, V14 : tête derrière la barre de vie, ou seulement les jambes à l'écran).
 * Géométrie pure, en mètres et degrés : la caméra recule, descend un peu, relève l'image et élargit le champ, juste assez
 * pour garder à l'écran le sommet du boss, ses mains et ses armes, sous la barre de vie, sans perdre le héros en bas.
 * La visée (rotation de contrôle) ne change pas.
 */
struct BESTSLAYER_API FBSBossFraming
{
	/** Hauteur d'écran où placer le sommet du boss : 0 = centre, 1 = bord haut (la barre de vie est au-dessus de 0,76). */
	float TopScreen = 0.66f;
	/** Limite basse du héros à l'écran (0 = centre, 1 = bord bas), pour un point à HeroKeepM au-dessus de ses pieds. */
	float HeroScreen = 0.88f;
	float HeroKeepM = 0.6f;
	/** Le haut du corps du boss ne descend jamais sous cette hauteur d'écran, si haute que soit son arme : l'image filmerait le ciel. −1 : sans limite. */
	float HeadScreen = -1.f;
	/** Une arme au-dessus de cette part de sa taille sort du cadre plutôt que de l'emporter. Nul : sans limite. */
	float PeakShare = 0.f;
	/** Relevé maximal (degrés). */
	float MaxTiltDeg = 24.f;
	/** Bord de côté à ne pas dépasser (0 = centre, 1 = bord) : l'arme tendue reste dans l'image. */
	float SideScreen = 0.9f;
	/** Recul de plus que celui du combat de boss (m), descente de l'objectif (m), champ vertical de plus (degrés) : au plus. */
	float ExtraArmM = 1.4f;
	float DropM = 0.f;
	float FovAddDeg = 0.f;
	/** Champ vertical jamais dépassé par l'élargissement ; un joueur qui a réglé plus garde le sien. */
	float FovCeilingDeg = 90.f;
	/** Dernier recours, dos au mur : on garde au moins ce point du héros (m), au ras du bas de l'image. */
	float HeroLastKeepM = 1.1f;
	/**
	 * Dos au mur face à un géant : boss de TallFromM à TallFullM de haut, bras libre de CornerFromM à CornerFullM. Les limites
	 * glissent alors vers celles-ci : regard presque sous le menton, champ plus large, objectif plus bas. Nul : jamais.
	 */
	float CornerTiltDeg = 0.f;
	float CornerFovAddDeg = 0.f;
	float CornerCeilingDeg = 0.f;
	float CornerDropM = 0.f;
	/** Épaule gardée dos au mur, en part de celle du jeu, pour tout boss. Nul : le mur la réduit comme le bras. */
	float CornerShoulder = 0.f;
	float TallFromM = 7.f;
	float TallFullM = 8.f;
	float CornerFromM = 4.5f;
	float CornerFullM = 3.2f;
	/** L'objectif ne descend pas sous cette hauteur (m). */
	float FloorM = 0.7f;
	/** Joueur qui baisse les yeux de plus de LookFreeDeg sous RestPitchDeg : l'image le suit pour LookShare de son geste. */
	float RestPitchDeg = -10.f;
	float LookFreeDeg = 4.f;
	float LookShare = 0.5f;
	/** Boss de côté : cadrage entier jusqu'à AsideNearDeg du regard, nul à AsideFarDeg. */
	float AsideNearDeg = 40.f;
	float AsideFarDeg = 75.f;

	/** Un point à garder : hauteur au-dessus des pieds du héros, distance devant lui dans le sens du regard, écart à droite. */
	struct FPoint
	{
		float HeightM = 0.f;
		float AheadM = 0.f;
		float SideM = 0.f;
	};

	/** Ce qu'il y a à cadrer. */
	struct FScene
	{
		float PivotHeightM = 1.6f;
		/** Tangage de la visée (degrés, négatif = vers le bas). */
		float PitchDeg = -10.f;
		float VerticalFovDeg = 70.f;
		float Aspect = 16.f / 9.f;
		float ShoulderM = 1.1f;
		/** Bras voulu avant ce cadrage, et bras possible avant le premier mur (m). */
		float ArmM = 6.5f;
		float FreeArmM = 100.f;
		/** L'objectif ne passe jamais sous cette hauteur, bras relevé compris (m). Très bas : sans limite. */
		float LensFloorM = -100.f;
		/** Taille du boss (m). */
		float TallM = 0.f;
		/** Écart entre le regard et la direction du boss (degrés). */
		float AsideDeg = 0.f;
		/** Boss à terre : le héros entier passe avant tout, même si le joueur regarde trop haut (relevé négatif). */
		bool bWholeHero = false;
		TArray<FPoint> Points;
	};

	/** Réponse : à ajouter à la caméra de jeu. Effort : 0 = rien à faire, 1 = tout donné. */
	struct FShot
	{
		float ExtraArmM = 0.f;
		float DropM = 0.f;
		/** Pas de côté de l'objectif une fois posé : un mur dans le dos réduit l'épaule, et le héros cacherait l'arme du boss. */
		float ShoulderAddM = 0.f;
		float TiltDeg = 0.f;
		float FovAddDeg = 0.f;
		float Effort = 0.f;
	};

	/** Plus petit effort qui fait tenir tous les points ; varie sans saut avec la scène. */
	FShot Solve(const FScene& Scene) const;

	/** Place d'un point à l'écran (X à droite, Y en haut, 1 = bord), pour une caméra ainsi corrigée ; faux s'il est derrière elle. */
	static bool Project(const FScene& Scene, const FShot& Shot, const FPoint& Point, FVector2D& OutScreen);

	/** Relevé (degrés, négatif : vers le bas) qui pose les pieds du héros, à RiseM du sol, en bas de l'image, et y garde un point devant lui. */
	static float BetweenDeg(const FScene& Scene, const FShot& Shot, float RiseM, const FPoint& Point);

	/**
	 * Boss à genoux : seul son buste compte. Ses bras ballants, son arme et sa taille debout ne lèvent plus l'image vers le ciel,
	 * et la caméra, sans rien à rattraper, garde le héros grand. Chest : son torse, tel qu'il est posé.
	 */
	static void Kneel(FScene& Scene, const FPoint& Chest);
	/** Part gardée du recul de combat de boss pendant ce temps. */
	static constexpr float KneelFightShare = 0.3f;

	/** Ce que voit la caméra : hauteurs au-dessus des pieds du héros et distances au sol depuis la caméra, en m. */
	struct FView
	{
		float CameraHeightM = 0.f;
		/** Tangage de la visée (degrés, négatif = vers le bas). */
		float PitchDeg = 0.f;
		float VerticalFovDeg = 70.f;
		float BossTopM = 0.f;
		float BossDistanceM = 0.f;
		float HeroDistanceM = 0.f;
	};

	/** Relevé de l'image (degrés, 0 à MaxTiltDeg) ; 0 si le sommet tient déjà dans le cadre. */
	float TiltDeg(const FView& View) const;

private:
	/** Mêmes règles, limites glissées vers celles du dos au mur selon la scène. */
	FBSBossFraming Cornered(const FScene& Scene) const;
	/** Essaie un effort ; rend vrai si tout tient. */
	bool Try(const FScene& Scene, float Effort, FShot& Out) const;
};

/**
 * Ressort sans rebond, exact quelle que soit la cadence (30, 60 ou 144 images/s donnent la même courbe), à vitesse bornée :
 * aucune oscillation, aucun coup de caméra.
 */
struct BESTSLAYER_API FBSCalmSpring
{
	float Value = 0.f;
	float Speed = 0.f;

	/** K : vivacité (1/s), 90 % du chemin en 3,9 / K secondes. MaxSpeed : unités par seconde. */
	void Step(float Target, float K, float MaxSpeed, float Dt);
	void Snap(float To) { Value = To; Speed = 0.f; }
};

/**
 * Hauteur (ou largeur) tenue d'un corps qui bouge : monte aussitôt avec le bras qui se lève, attend HoldS, puis redescend
 * doucement. Un balancement d'attente ne fait donc pas pomper la caméra.
 */
struct BESTSLAYER_API FBSHeldPeak
{
	float Value = 0.f;
	float BelowS = 0.f;

	void Step(float Seen, float HoldS, float FallPerS, float Dt);
	void Clear() { Value = 0.f; BelowS = 0.f; }
};

/** Cadrage d'un boss dans le temps : hauteurs tenues, puis quatre ressorts bornés. Un par caméra. */
struct BESTSLAYER_API FBSBossLens
{
	struct FPace
	{
		/** Vivacité (1/s) et vitesses au plus : degrés/s du relevé, m/s du bras, degrés/s du champ. */
		float K = 5.f;
		float MaxTiltDegS = 38.f;
		float MaxArmMS = 6.f;
		float MaxFovDegS = 14.f;
		/** Tenue (s) et retombée (m/s) des hauteurs suivies. */
		float HoldS = 1.2f;
		float FallMS = 2.5f;
		/** Dos au mur : une fois raccourci, le bras le reste CornerHoldS, puis se rallonge à CornerBackMS. Des piliers à la suite ne font pas pomper l'image. */
		float CornerHoldS = 0.f;
		float CornerBackMS = 5.f;
	};

	/** Scene : points de l'image, toujours dans le même ordre pour un même boss ; nul s'il n'y a rien à cadrer. */
	void Step(const FBSBossFraming& Rules, const FPace& Pace, const FBSBossFraming::FScene* Scene, float Dt);
	/** Le boss cadré a changé : les hauteurs de l'ancien ne comptent plus. */
	void Forget() { Peaks.Reset(); }

	FBSCalmSpring Arm;
	FBSCalmSpring Drop;
	FBSCalmSpring Shoulder;
	FBSCalmSpring Tilt;
	FBSCalmSpring Fov;
	/** Relevé qu'il faudrait pour le corps au repos, bras baissés : lui seul entraîne le viseur. */
	FBSCalmSpring Steady;
	/** Part du relevé due aux bras levés (degrés) : le viseur descend d'autant dans l'image, le point visé ne bouge pas. */
	float AimDropDeg() const { return FMath::Max(Tilt.Value - Steady.Value, 0.f); }

private:
	TArray<FBSHeldPeak> Peaks;
	/** Ce qui manque au plus long bras (m). */
	FBSHeldPeak Blocked;
};
