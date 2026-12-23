#pragma once

#include "CoreMinimal.h"
#include "Vfx/BSVfxConfig.h"

/** Corps touché par un coup (cm). */
struct BESTSLAYER_API FBSDemainTarget
{
	FVector Feet = FVector::ZeroVector;
	float RadiusCm = 40.f;
	float HeightCm = 180.f;
};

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
	/** Départ d'une ruée : dès cette image, la lance s'étire entre ce point et l'héroïne. bHeavy : Élan ; RadiusCm : rayon frappé ; bLeft : la lance maîtresse passe à gauche (voir PassLeft). */
	void LungeStart(const FVector& From, const FVector& Dir, bool bHeavy, float RadiusCm = 90.f, bool bLeft = false, float RightCm = 100000.f, float LeftCm = 100000.f);
	/**
	 * Une cible touchée par la ruée, l'héroïne étant en Feet : l'étoile éclate sur elle, au contact (voir Contact), avec la
	 * seule lumière de la ruée ; les cibles suivantes ont une étoile plus petite, sans lumière. C'est le seul éclat du coup :
	 * ABSMatchFx pose le sien pour tous les autres. HitDir et RadiusCm : axe et rayon du coup, si la ruée n'est pas encore annoncée.
	 */
	void LungeHit(FBSVfxSim& Sim, const FBSVfxConfig& Cfg, const FVector& Feet, const FVector& HitDir, const FBSDemainTarget& Target, const FVector& Eye, float RadiusCm, bool bHeavy, bool bCrit = false);
	/** Une cible touchée par un écho : des éclats de temps sur elle, là où l'œil les voit. */
	static void EchoHit(FBSVfxSim& Sim, const FBSVfxConfig& Cfg, const FVector& HitDir, const FBSDemainTarget& Target, const FVector& Eye);
	/** Où la lance entre dans ce corps : à hauteur du pied, du côté de la lance et vers l'œil, pour que l'héroïne ne le cache pas. */
	FVector Contact(const FBSVfxConfig& Cfg, const FVector& Feet, const FBSDemainTarget& Target, const FVector& Eye) const;
	/** Coups dont LungeHit dessine l'éclat à la place de l'impact commun. */
	static bool OwnsImpact(const FString& Tag) { return Tag == TEXT("dash_attack") || Tag == TEXT("elan"); }
	/** Arrivée : la lance se dissout ; rien ne marque le bout, seule une touche se voit (LungeHit). */
	void LungeEnd(FBSVfxSim& Sim, const FBSVfxConfig& Cfg, const FVector& To, float ClearCm = 100000.f);
	/** Écho de l'Élan : la même lance rejouée, plus pâle. */
	void Echo(FBSVfxSim& Sim, const FBSVfxConfig& Cfg, const FVector& From, const FVector& To, float RadiusCm, float ClearCm = 100000.f,
		float RightCm = 100000.f, float LeftCm = 100000.f) const;
	/** Chaque image, entre Sim.BeginFrame et Sim.Step. */
	void Step(FBSVfxSim& Sim, const FBSVfxConfig& Cfg, const FBSDemainFxFrame& Frame, float Dt);
	/** Changement de héros ou de partie. */
	void Reset() { *this = FBSDemainFx(); }

	bool IsLunging() const { return bLunge; }
	/** Axe réel de la ruée, pente comprise. */
	FVector Axis(const FVector& Feet) const;
	/** De quel côté part la lance : celui où elle ne barre pas le corps, sauf si un mur y prend la place (cm libres à droite et à gauche). */
	static bool PassLeft(const FVector& Feet, const FVector& Along, const FVector& Eye, float RadiusCm, float RightCm, float LeftCm);
	/** Côté où passe la lance maîtresse, à plat. */
	FVector Beside(const FVector& Feet) const;
	/** Pied tendu, d'où sort la pointe de la lance maîtresse, le corps étant en Feet. */
	FVector Foot(const FBSVfxConfig& Cfg, const FVector& Feet) const;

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
	/** Écart d'une lance de bord : son flanc est à la limite du rayon frappé, ou devant le mur (cm). */
	float Edge(float FreeCm, float WidthCm) const;
	/** Aiguilles tenues autour d'elle pendant la charge. */
	void ChargeHands(FBSVfxSim& Sim, const FBSVfxConfig& Cfg, const FVector& Feet, float Ratio) const;
	/** Toutes les lances de la ruée, le corps étant en Feet ; bHold : tenues cette image, sinon laissées à se dissoudre ; Fade : force de l'ensemble. */
	void Lances(FBSVfxSim& Sim, const FBSVfxConfig& Cfg, const FVector& Feet, bool bHold, float Fade = 1.f) const;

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
	static constexpr float SideOpen = 160.f;
	float SideClear = SideOpen;
	float OtherClear = SideOpen;
	/** Rayon frappé par la ruée en cours (cm). */
	float HitRadius = 90.f;
	/** Dernier Élan : ses échos repassent du même côté. */
	float HeavyHand = 1.f;
	/** La ruée en cours a déjà montré sa touche. */
	bool bStruck = false;
	FVector Camera = FVector::ZeroVector;
	/** Plus près de l'œil que ceci, lances et filets s'effacent (cm). */
	float NearEye = 370.f;
	TArray<FPulse> Alive;
	float PulseS = 0.f;
	int32 Pulses = 0;
};
