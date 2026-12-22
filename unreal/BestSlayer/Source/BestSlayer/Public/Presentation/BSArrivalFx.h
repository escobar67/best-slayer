#pragma once

#include "CoreMinimal.h"
#include "Vfx/BSVfxConfig.h"

/** Repère de la porte de forge : milieu du seuil, sens de la sortie, travers (cm, à plat, unitaires). */
struct BESTSLAYER_API FBSDoorFrame
{
	FVector Sill = FVector::ZeroVector;
	FVector Out = FVector(0, 1, 0);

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
	BESTSLAYER_API void RiftTremor(FBSVfxSim& Sim, const FBSVfxConfig& Cfg, const FBSVfxSheet& Arrival, const FVector& Foot, const FVector& Side, float K);
	/** Le boss franchit la Faille : éclat et gerbe vers le héros. */
	BESTSLAYER_API void RiftEmerge(FBSVfxSim& Sim, const FBSVfxConfig& Cfg, const FBSVfxSheet& Arrival, const FVector& Foot, const FVector& Toward);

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
