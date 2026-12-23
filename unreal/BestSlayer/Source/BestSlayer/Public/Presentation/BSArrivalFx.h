#pragma once

#include "CoreMinimal.h"
#include "Vfx/BSVfxConfig.h"

/** Repère de la porte de forge : milieu du seuil, sens de la sortie, travers (cm, à plat, unitaires). */
struct BESTSLAYER_API FBSDoorFrame
{
	FVector Sill = FVector::ZeroVector;
	FVector Out = FVector(0, 1, 0);
	/** Du seuil à la place de combat (m), donné par l'arène ; 0 : `exit_m` de la fiche. */
	double ExitM = 0.0;

	/** Travers de la porte (axe X du modèle). */
	FVector Across() const { return FVector(Out.Y, -Out.X, 0.0); }
	/** Point (travers, côté cour, haut) en m. */
	FVector At(float XM, float OutM, float UpM) const
	{
		return Sill + Across() * (static_cast<double>(XM) * 100.0) + Out * (static_cast<double>(OutM) * 100.0) + FVector(0, 0, static_cast<double>(UpM) * 100.0);
	}
};

/**
 * Effets de l'arrivée des boss, sans moteur : gerbes ajoutées à la simulation Vfx/, et décors de lumière dessinés à chaque
 * image (fond de la forge, très grande Faille). Réglages : `bosses.json > <boss> > arrival`.
 */
namespace BSArrivalFx
{
	/** Poussière du linteau, éclats de rouille, étincelles aux gonds : plus forts à chaque coup. */
	BESTSLAYER_API void DoorStrike(FBSVfxSim& Sim, const FBSVfxConfig& Cfg, const FBSVfxSheet& Look, const FBSDoorFrame& Door, int32 Index);
	/** La porte cède : ferraille, étincelles, vapeur et braises vers l'arène. */
	BESTSLAYER_API void DoorBurst(FBSVfxSim& Sim, const FBSVfxConfig& Cfg, const FBSVfxSheet& Look, const FBSDoorFrame& Door);
	/** Le battant s'abat à plat, de Hinge à Tip. */
	BESTSLAYER_API void DoorLand(FBSVfxSim& Sim, const FBSVfxConfig& Cfg, const FBSVfxSheet& Look, const FVector& Hinge, const FVector& Tip);
	/** Le souffle de la masse qui arrive chasse la poussière en couronne inégale. */
	BESTSLAYER_API void LeapGust(FBSVfxSim& Sim, const FBSVfxConfig& Cfg, const FBSVfxSheet& Arrival, const FVector& Ground);
	/** Impact du saut : dalles et poussière loin autour, bile, éclair, cratère. */
	BESTSLAYER_API void LeapImpact(FBSVfxSim& Sim, const FBSVfxConfig& Cfg, const FBSVfxSheet& Arrival, const FVector& Ground);
	/** Le sol tremble au pied de la Faille (K de 0 à 1). Side : travers de la Faille. */
	/** Sortie de terre : le sol se soulève (K de 0 à 1), puis cède. */
	BESTSLAYER_API void GroundPulse(FBSVfxSim& Sim, const FBSVfxConfig& Cfg, const FBSVfxSheet& Arrival, const FVector& Ground, int32 Index, float K);
	BESTSLAYER_API void GroundBreak(FBSVfxSim& Sim, const FBSVfxConfig& Cfg, const FBSVfxSheet& Arrival, const FVector& Ground);
	BESTSLAYER_API void RiftTremor(FBSVfxSim& Sim, const FBSVfxConfig& Cfg, const FBSVfxSheet& Arrival, const FVector& Foot, const FVector& Side, float K);
	/** Le boss franchit la Faille : éclat et gerbe vers le héros. */
	BESTSLAYER_API void RiftEmerge(FBSVfxSim& Sim, const FBSVfxConfig& Cfg, const FBSVfxSheet& Arrival, const FVector& Foot, const FVector& Toward);

	/** Un morceau de ferraille qui attend son envol frémit : étincelles et poussière à son pied. */
	BESTSLAYER_API void ScrapWait(FBSVfxSim& Sim, const FBSVfxConfig& Cfg, const FBSVfxSheet& Arrival, const FVector& At);
	/** Il s'arrache du sol. */
	BESTSLAYER_API void ScrapLift(FBSVfxSim& Sim, const FBSVfxConfig& Cfg, const FBSVfxSheet& Arrival, const FVector& At, bool bBig);
	/** Braises semées pendant son vol. */
	BESTSLAYER_API void ScrapTrail(FBSVfxSim& Sim, const FBSVfxConfig& Cfg, const FBSVfxSheet& Arrival, const FVector& At);
	/** Il s'accroche au corps : gerbe vers l'extérieur (Out), éclat bref. */
	BESTSLAYER_API void ScrapSnap(FBSVfxSim& Sim, const FBSVfxConfig& Cfg, const FBSVfxSheet& Arrival, const FVector& At, const FVector& Out, bool bBig);
	/** Une pièce du corps se soude : lueur chaude et copeaux. */
	BESTSLAYER_API void PartSet(FBSVfxSim& Sim, const FBSVfxConfig& Cfg, const FBSVfxSheet& Arrival, const FVector& At);
	/** Corps complet : vapeur sous pression par les jointures, éclair du four, poussière au sol. */
	BESTSLAYER_API void Join(FBSVfxSim& Sim, const FBSVfxConfig& Cfg, const FBSVfxSheet& Arrival, const FVector& Feet);
	/** Un morceau retombe dans l'arène. Scraps : bloc `scraps` du boss. */
	BESTSLAYER_API void ScrapLand(FBSVfxSim& Sim, const FBSVfxConfig& Cfg, const FBSVfxSheet& Scraps, const FVector& At);
	/** Jet d'étincelles d'une scie : Count traits du bord At, dans le sens de rotation Along. bBurst : grosse gerbe. Saw : bloc `rouages_vivants`. */
	BESTSLAYER_API void SawSparks(FBSVfxSim& Sim, const FBSVfxConfig& Cfg, const FBSVfxSheet& Saw, const FVector& At, const FVector& Along, int32 Count, bool bBurst);

	/** Une scie d'épaule qui tourne : centre, axe unitaire, rayon (cm), écart de chaque face au centre (cm), angle et sens. */
	struct BESTSLAYER_API FSawDisc
	{
		FVector Center = FVector::ZeroVector;
		FVector Axis = FVector(1, 0, 0);
		float RadiusCm = 44.f;
		float FaceA = 3.f, FaceB = -9.f;
		float AngleRad = 0.f;
		float Dir = 1.f;
		/** Part du flou : 0 lame nette, 1 pleine vitesse. */
		float Share = 0.f;
	};
	/** Flou de vitesse (`scie_flou.gdshader`) : sans lui, des dents qui tournent vite paraissent arrêtées. Blur : bloc `rouages_vivants`. */
	BESTSLAYER_API void DrawSawBlur(FBSVfxMesh& Glow, FBSVfxMesh& Dust, const FBSVfxSheet& Saw, const FSawDisc& Disc, float EnergyRef);

	/** Fond incandescent derrière la porte : blanc-jaune au ras du sol, rouge sombre sous la voûte. */
	BESTSLAYER_API void DrawForgeGlow(FBSVfxMesh& Glow, const FBSVfxSheet& Look, const FBSDoorFrame& Door, float Energy, float EnergyRef);

	/** La très grande Faille à cet instant. */
	struct BESTSLAYER_API FRift
	{
		/** Pied de la Faille au sol, et sens vers le héros (à plat, unitaire). */
		FVector Foot = FVector::ZeroVector;
		FVector Toward = FVector(1, 0, 0);
		float Open = 0.f;
		float TimeS = 0.f;
		float EnergyRef = 4.f;
	};
	/** Entonnoir tourbillonnant, bord déchiré incandescent, filaments, poussière aspirée. Arrival : bloc entier. */
	BESTSLAYER_API void DrawRift(FBSVfxMesh& Glow, FBSVfxMesh& Dust, const FBSVfxSheet& Arrival, const FRift& Rift, const FVector& Camera);
}
