#pragma once

#include "CoreMinimal.h"
#include "Vfx/BSVfxTypes.h"

class FBSVfxSim;
struct FBSVfxConfig;
struct FBSFissure;

/**
 * Annonces et impacts des ennemis en images, sans moteur (planches : unreal/tools/enemy-fx-preview/). Positions en cm.
 * Les annonces (Glow, Dust) sont redessinées à chaque image par ABSEnemyBase::DrawOmen ; les gerbes passent par
 * ABSVfxWorld::Play. Jamais de disque plat au sol : la zone exacte se lit par des rideaux de braises et des fêlures.
 * Ref : Budget.EnergyRef des effets (1 = lumière normale).
 */
namespace BSEnemyFx
{
	/** Regard et temps d'une annonce. */
	struct FView
	{
		FVector Camera = FVector::ZeroVector;
		float TimeS = 0.f;
		float Ref = 4.f;
	};

	/**
	 * Zone du coup du Tank : secteur EXACT de rayon ReachCm et de demi-angle HalfDeg, visible en entier dès le début,
	 * rempli depuis le Tank jusqu'au bord quand Progress va de 0 à 1.
	 */
	BESTSLAYER_API void SlamCone(FBSVfxMesh& Glow, const FVector& Feet, const FVector& Fwd, float ReachCm, float HalfDeg, float Progress,
		float TimeS, const FLinearColor& Color, float Ref);

	/** Couleurs d'une fissure. */
	struct FFissureLook
	{
		FLinearColor Omen = FLinearColor(1.f, 0.25f, 0.02f);
		FLinearColor Molten = FLinearColor(0.68f, 0.05f, 0.f);
		FLinearColor Hot = FLinearColor(1.f, 0.25f, 0.02f);
	};
	/**
	 * Fissure : la terre noircit et se fêle pendant l'annonce (bords exacts du couloir), puis le front ouvre une crevasse de
	 * lave qui refroidit pendant la brûlure. Seed : forme de la crevasse.
	 */
	BESTSLAYER_API void Fissure(FBSVfxMesh& Glow, FBSVfxMesh& Dust, const FBSFissure& Zone, int32 Seed, const FView& View, const FFissureLook& Look);

	/** Soigneur : colonne de lumière au-dessus de la lanterne (Top). K : intensité 0 à 1. */
	BESTSLAYER_API void HealColumn(FBSVfxMesh& Glow, const FVector& Top, float K, float Scale, const FView& View, const FLinearColor& Color);
	/** Soigneur : filament torsadé de la lanterne à un allié ; les perles de lumière vont vers l'allié. */
	BESTSLAYER_API void HealFilament(FBSVfxMesh& Glow, const FVector& From, const FVector& To, float K, const FView& View, const FLinearColor& Color);

	/** Réglages d'image du Volant (enemies.json > types > volant > look ; cm). */
	struct FDiveLook
	{
		float LineAlpha = 0.6f;
		float LineRadius = 11.f;
		float TipRadius = 3.f;
		float StreakRadius = 28.f;
	};
	/** Volant : ligne de piqué du corps au point visé, chevrons qui filent vers la cible. K : préparation 0 à 1. */
	BESTSLAYER_API void DiveLine(FBSVfxMesh& Glow, const FVector& From, const FVector& Tip, float K, const FView& View, const FLinearColor& Color,
		const FDiveLook& Look);
	/** Volant : traînée du départ au corps. Fade : 1 pendant le piqué, puis 0. */
	BESTSLAYER_API void DiveStreak(FBSVfxMesh& Glow, const FVector& From, const FVector& Body, float Fade, const FView& View, const FLinearColor& Color,
		const FDiveLook& Look);

	/** Fissureur : terre et braises autour de lui quand il plonge (0,6 puis 1) et ressort (1,4). */
	BESTSLAYER_API void DigBurst(FBSVfxSim& Sim, const FBSVfxConfig& Cfg, const FVector& At, float Strength, const FLinearColor& Hot);
	/** Bosse de terre qui court au-dessus de lui sous le sol. */
	BESTSLAYER_API void TunnelTrail(FBSVfxSim& Sim, const FBSVfxConfig& Cfg, const FVector& At, const FLinearColor& Hot);
	/** La terre se soulève le long de la fissure à venir (Along : 0 à 1 de sa longueur). */
	BESTSLAYER_API void FissureCrust(FBSVfxSim& Sim, const FBSVfxConfig& Cfg, const FBSFissure& Zone, float Along);
	/** Le front court : langues de feu, roche et braises sur toute la longueur, au rythme de la course. */
	BESTSLAYER_API void FissureErupt(FBSVfxSim& Sim, const FBSVfxConfig& Cfg, const FBSFissure& Zone, const FFissureLook& Look);

	/** Soigneur : l'impulsion sur la lanterne (bLantern) ou sur un corps soigné. */
	BESTSLAYER_API void HealBurst(FBSVfxSim& Sim, const FBSVfxConfig& Cfg, const FVector& At, bool bLantern, const FLinearColor& Color);

	/** Volant : souffle au départ du piqué, puis écrasement au sol. */
	BESTSLAYER_API void DiveStart(FBSVfxSim& Sim, const FBSVfxConfig& Cfg, const FVector& At, const FVector& Dir);
	/** Strength < 1 : sa dépouille qui retombe, sans éclat ni cratère. */
	BESTSLAYER_API void DiveLand(FBSVfxSim& Sim, const FBSVfxConfig& Cfg, const FVector& At, const FVector& Dir, const FLinearColor& Color, float Strength = 1.f);
}
