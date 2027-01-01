#pragma once

#include "CoreMinimal.h"

/**
 * Cerveau du pilote de contrôle d'une partie (options -BSAutoPlay…), sans moteur, testé dans le cloud. Il reçoit ce qu'il
 * voit et rend des appuis de joueur : jamais de dégâts, de téléportation ni de triche. Il n'est pas là pour bien jouer mais
 * pour montrer chaque pièce du kit, les événements et le boss, à l'identique d'un lancement à l'autre (aucun hasard).
 * Positions en mètres, au sol.
 */

/** Une cible possible. */
struct BESTSLAYER_API FBSPilotFoe
{
	int32 Id = 0;
	FVector2D At = FVector2D(0.0, 0.0);
	float RadiusM = 0.4f;
	bool bBoss = false;
	/** Prépare une attaque. */
	bool bWinding = false;
};

/** Danger annoncé au sol. */
struct BESTSLAYER_API FBSPilotZone
{
	enum class EShape : uint8 { Disc, Corridor, Annulus };
	EShape Shape = EShape::Disc;
	FVector2D Center = FVector2D(0.0, 0.0);
	/** Couloir : sens, longueur A et largeur B ; disque : rayon A ; couronne : rayons A (intérieur) et B (extérieur). */
	FVector2D Direction = FVector2D(1.0, 0.0);
	float A = 0.f;
	float B = 0.f;
	/** Remplissage de l'annonce : 1 = le coup. */
	float Progress = 0.f;

	/** Point dans la zone, élargie de MarginM. */
	bool Holds(const FVector2D& Point, float MarginM) const;
	/** Sens de la sortie la plus courte depuis Point (unitaire). */
	FVector2D WayOut(const FVector2D& Point) const;
};

/** Façon de jouer d'un héros. */
struct BESTSLAYER_API FBSPilotStyle
{
	/** Distance tenue au contact de la cible (bord de son corps) et portée où il attaque. */
	float KeepM = 1.6f;
	float AttackM = 2.6f;
	float SkillM = 8.f;
	/** Durée du maintien de l'attaque, une fois toutes les HoldEveryS (charge, tir soutenu) ; 0 : jamais. */
	float HoldS = 0.f;
	float HoldEveryS = 9.f;

	static FBSPilotStyle Of(const FString& HeroId);
};

/** Ce que le pilote voit à cet instant. */
struct BESTSLAYER_API FBSPilotView
{
	float Dt = 0.f;
	FVector2D Me = FVector2D(0.0, 0.0);
	bool bDead = false;
	/** A perdu des PV depuis la dernière image. */
	bool bHurt = false;
	bool bDashReady = false;
	bool bSkillReady = false;
	/** Jauge d'ultime (0 à 1), −1 : aucune. */
	float Ultimate = -1.f;
	TArray<FBSPilotFoe> Foes;
	TArray<FBSPilotZone> Zones;
	/** Point d'intérêt, portail ou coffre à rejoindre. */
	bool bGoal = false;
	FVector2D Goal = FVector2D(0.0, 0.0);
	/** Une invite [Interagir] est affichée. */
	bool bPrompt = false;
	/** Carré jouable. */
	FVector2D Center = FVector2D(0.0, 0.0);
	float HalfSizeM = 25.f;
};

/** Les appuis de cette image. */
struct BESTSLAYER_API FBSPilotOrder
{
	/** Direction voulue, longueur ≤ 1. */
	FVector2D Move = FVector2D(0.0, 0.0);
	bool bLook = false;
	FVector2D LookAt = FVector2D(0.0, 0.0);
	int32 TargetId = 0;
	bool bAttack = false;
	bool bHold = false;
	bool bDash = false;
	bool bSkill = false;
	bool bUltimate = false;
	bool bJump = false;
	bool bInteract = false;
};

class BESTSLAYER_API FBSMatchPilotBrain
{
public:
	void Configure(const FString& HeroId) { Style = FBSPilotStyle::Of(HeroId); }
	FBSPilotOrder Think(const FBSPilotView& View);

private:
	const FBSPilotFoe* Choose(const FBSPilotView& View);
	/** Bloqué contre un obstacle bas : il change de côté et saute. */
	bool Unstick(const FBSPilotView& View, bool bWantsMove);

	FBSPilotStyle Style;
	int32 Target = 0;
	/** Sens du contournement, inversé de temps en temps. */
	double Side = 1.0;
	float SideLeft = 2.2f;
	float AttackLeft = 0.f;
	float DashLeft = 0.f;
	float SkillLeft = 0.f;
	float UltimateLeft = 0.f;
	float InteractLeft = 0.f;
	float JumpLeft = 5.f;
	float HoldClock = 0.f;
	/** Temps passé avec un point à rejoindre : au-delà, il y va même au milieu des ennemis. */
	float GoalWait = 0.f;
	FVector2D StuckAt = FVector2D(0.0, 0.0);
	float StuckClock = 0.f;
	float DetourLeft = 0.f;
};
