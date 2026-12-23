#pragma once

#include "CoreMinimal.h"
#include "Vfx/BSVfxConfig.h"

/** Ce que les effets de Demain-9 lisent du kit à chaque image. */
struct BESTSLAYER_API FBSDemainFxFrame
{
	/** Pieds du héros (cm). */
	FVector Feet = FVector::ZeroVector;
	bool bDashing = false;
	/** Ruée en cours (percée ou Élan). */
	bool bLunging = false;
	bool bCharging = false;
	/** Part de charge de l'Élan, 0 à 1 ; −1 sous le seuil. */
	float ChargeRatio = -1.f;
	/** Place libre devant le buste pendant une ruée (cm) : la pointe ne traverse pas les murs. */
	float ClearCm = 100000.f;
	/** Place libre du côté de la lance (cm) : contre un mur, elle se serre contre le corps. */
	float SideCm = 100000.f;
	/** Place libre de l'autre côté, où passe la lance fine (cm). */
	float OtherCm = 100000.f;
	/** Œil du joueur : vue de dos, la traîne centrale s'efface devant ses filets. */
	FVector Camera = FVector::ZeroVector;
	bool bAnchor = false;
	FVector AnchorAt = FVector::ZeroVector;
	/** Part du temps d'ancre qui reste, 0 à 1. */
	float AnchorLeft = 0.f;
};

/**
 * Effets tenus de Demain-9 (portée de `demain_fx.gd > step_aaa`, `hero_moves.gd > charge`) : traîne argentée du dash,
 * lance de temps qui suit la ruée, charge qui monte, temps restant de l'ancre. Sans moteur : ABSVfxWorld le nourrit.
 * Réglages : `demain_9.json > vfx > aaa` et `vfx.json > demain_9`.
 */
class BESTSLAYER_API FBSDemainFx
{
public:
	/** Départ du dash : lances de temps derrière elle ; Step déroule la traîne tant qu'il dure. */
	void Dash(FBSVfxSim& Sim, const FBSVfxConfig& Cfg, const FVector& Feet, const FVector& Dir, float ClearCm = 100000.f, float RightCm = 100000.f, float LeftCm = 100000.f);
	/** Pas instantané (aller, retour, ultime) : la traîne se pose sur tout le trajet. */
	void Leap(FBSVfxSim& Sim, const FBSVfxConfig& Cfg, const FVector& Start, const FVector& Finish);
	/** Départ d'une ruée : dès cette image, la lance s'étire entre ce point et l'héroïne. bHeavy : Élan ; bLeft : la lance maîtresse passe à gauche (voir PassLeft). */
	void LungeStart(const FVector& From, const FVector& Dir, bool bHeavy, bool bLeft = false);
	/** Arrivée : la lance se dissout, et un point d'impact seul marque le bout (la touche, elle, se voit sur l'ennemi). */
	void LungeEnd(FBSVfxSim& Sim, const FBSVfxConfig& Cfg, const FVector& To, float ClearCm = 100000.f);
	/** Chaque image, entre Sim.BeginFrame et Sim.Step. */
	void Step(FBSVfxSim& Sim, const FBSVfxConfig& Cfg, const FBSDemainFxFrame& Frame, float Dt);
	/** Changement de héros ou de partie. */
	void Reset() { *this = FBSDemainFx(); }

	bool IsLunging() const { return bLunge; }
	/** Axe réel de la ruée, pente comprise. */
	FVector Axis(const FVector& Feet) const;
	/** De quel côté passe la lance : à l'opposé de l'œil, sauf si un mur y prend la place (cm libres à droite et à gauche). */
	static bool PassLeft(const FVector& Feet, const FVector& Along, const FVector& Eye, float RightCm, float LeftCm);
	/** Côté où passe la lance maîtresse, à plat. */
	FVector Beside(const FVector& Feet) const;
	/** D'où sort la pointe de la lance maîtresse, le corps étant en Feet. */
	FVector Shoulder(const FVector& Feet) const;

	/** Clé de l'ancre et première clé des traînes dans FBSVfxSim. */
	static constexpr int32 AnchorKey = 5200;
	static constexpr int32 TrailKey = 5300;

private:
	void Trail(const FBSVfxConfig& Cfg, const FVector& InWay);
	/** Un point de plus à la traîne et à ses filets ; Worn : part de vie déjà passée. */
	void FeedTrails(FBSVfxSim& Sim, const FBSVfxConfig& Cfg, const FVector& Feet, float Worn) const;
	/** Une impulsion de la charge : aiguilles de temps aspirées vers le buste, qu'elles suivent s'il marche. */
	struct FPulse { float Age = 0.f; float Ratio = 0.f; int32 Turn = 0; };
	void DrawPulse(FBSVfxSim& Sim, const FBSVfxConfig& Cfg, const FVector& Feet, const FPulse& Pulse) const;
	/** Part de l'écart latéral que le décor permet, 0 à 1. */
	static float Room(float SideCm);
	/** Aiguilles tenues autour d'elle pendant la charge. */
	void ChargeHands(FBSVfxSim& Sim, const FBSVfxConfig& Cfg, const FVector& Feet, float Ratio) const;
	/** Toutes les lances de la ruée, le corps étant en Feet ; bHold : tenues cette image, sinon laissées à se dissoudre. */
	void Lances(FBSVfxSim& Sim, const FBSVfxConfig& Cfg, const FVector& Feet, bool bHold) const;

	FVector From = FVector::ZeroVector;
	FVector Last = FVector::ZeroVector;
	FVector Dir = FVector(1, 0, 0);
	/** Sens de la traîne, à plat. */
	FVector Way = FVector(1, 0, 0);
	bool bLunge = false;
	bool bHeavyLunge = false;
	float TrailS = 0.f;
	float Clear = 100000.f;
	float SpinDeg = 0.f;
	/** 1 : lance à droite ; −1 : à gauche. */
	float Hand = 1.f;
	/** Au-delà, les lances ont toute leur place (cm). */
	static constexpr float SideOpen = 120.f;
	float SideClear = SideOpen;
	float OtherClear = SideOpen;
	FVector Camera = FVector::ZeroVector;
	/** Plus près de l'œil que ceci, lances et filets s'effacent (cm). */
	float NearEye = 370.f;
	TArray<FPulse> Alive;
	float PulseS = 0.f;
	int32 Pulses = 0;
};
