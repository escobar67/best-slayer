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

/**
 * Relief du sol sous une annonce : hauteurs lues à la demande sur une grille (jamais deux fois le même point), puis
 * interpolées. Au bord d'une marche, la hauteur du dessus gagne : l'annonce peut flotter d'une main, jamais s'enterrer.
 */
class BESTSLAYER_API FBSFloorPatch
{
public:
	/** Hauteur du sol sous At ; faux s'il n'y en a pas (vide, mur). */
	using FProbe = TFunction<bool(const FVector& /*At*/, float& /*OutZ*/)>;

	/** Autour de Centre (au sol), sur ReachCm. Sans sonde : sol plat à la hauteur de Centre. */
	void Open(const FVector& Centre, float ReachCm, const FProbe& InProbe);
	void Close() { Side = 0; }
	/** Ouvert ici ; faux dès que Centre s'est déplacé d'un pas. */
	bool IsAround(const FVector& Centre) const;
	float Z(const FVector& At) const;
	/** At posé au sol, LiftCm au-dessus. */
	FVector On(const FVector& At, float LiftCm) const { return FVector(At.X, At.Y, static_cast<double>(Z(At) + LiftCm)); }

private:
	static constexpr float CellCm = 40.f;
	/** Écart de hauteur d'une case au-delà duquel c'est une marche et non une pente (45°). */
	static constexpr float StepCm = 40.f;

	FVector Middle = FVector::ZeroVector;
	FVector Corner = FVector::ZeroVector;
	int32 Side = 0;
	FProbe Probe;
	mutable TArray<float> Heights;
	mutable TArray<uint8> Known;

	float Node(int32 X, int32 Y) const;
};

namespace BSEnemyFx
{
	/** Sonde du sol d'une annonce : du haut d'une estrade franchissable au bas d'un quai (cm autour des pieds). */
	constexpr double FloorProbeUpCm = 120.0;
	constexpr double FloorProbeDownCm = 300.0;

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
	BESTSLAYER_API void SlamCone(FBSVfxMesh& Glow, const FBSFloorPatch& Floor, const FVector& Feet, const FVector& Fwd, float ReachCm, float HalfDeg, float Progress,
		float TimeS, const FLinearColor& Color, float Ref);

	/** Couleurs et dalles d'une fissure (enemies.json > types > fissureur, « fissure_look » compris ; cm, degrés). */
	struct FFissureLook
	{
		FLinearColor Omen = FLinearColor(1.f, 0.25f, 0.02f);
		FLinearColor Molten = FLinearColor(0.68f, 0.05f, 0.f);
		FLinearColor Hot = FLinearColor(1.f, 0.25f, 0.02f);
		FLinearColor Rock = FLinearColor(0.434f, 0.397f, 0.361f);
		/** Écart de la crevasse à l'axe, en part de la largeur. */
		float AxisAmp = 0.12f;
		float SlabStep = 42.f;
		/** Le long, en travers, épaisseur. */
		FVector SlabSize = FVector(55.0, 42.0, 18.0);
		float TiltMin = 22.f;
		float TiltMax = 42.f;
		float SlabRise = 16.f;
		float RiseTime = 0.14f;
		/** Les dalles retombent sous cette part de chaleur. */
		float SinkFrom = 0.3f;

		template <typename FGetter>
		void Read(FGetter&& Get)
		{
			AxisAmp = Get(TEXT("fissure_look.axis_amp"), 0.12f);
			SlabStep = FMath::Max(Get(TEXT("fissure_look.slab_step"), 0.42f), 0.15f) * 100.f;
			SlabSize = FVector(Get(TEXT("fissure_look.slab_size_0"), 0.55f), Get(TEXT("fissure_look.slab_size_1"), 0.42f),
				Get(TEXT("fissure_look.slab_size_2"), 0.18f)) * 100.0;
			TiltMin = Get(TEXT("fissure_look.slab_tilt_deg_0"), 22.f);
			TiltMax = Get(TEXT("fissure_look.slab_tilt_deg_1"), 42.f);
			SlabRise = Get(TEXT("fissure_look.slab_rise"), 0.16f) * 100.f;
			RiseTime = FMath::Max(Get(TEXT("fissure_look.slab_rise_time"), 0.14f), 0.01f);
			SinkFrom = FMath::Max(Get(TEXT("fissure_look.sink_from_heat"), 0.3f), 0.01f);
		}
	};
	/**
	 * Fissure : la terre noircit pendant l'annonce (bords exacts du couloir), une lueur sourd de l'axe sans jamais se ramifier,
	 * puis le front ouvre une crevasse de lave qui refroidit pendant la brûlure. Seed : forme de la crevasse.
	 */
	BESTSLAYER_API void Fissure(FBSVfxMesh& Glow, FBSVfxMesh& Dust, const FBSFissure& Zone, const FBSFloorPatch& Floor, int32 Seed, const FView& View, const FFissureLook& Look);

	/**
	 * Dalles du sol de part et d'autre de la crevasse (fissure_fx.gd) : elles se soulèvent avec l'annonce, sur toute la largeur
	 * du couloir, se dressent au passage du front et retombent en refroidissant. Rock : la pierre, faces tournées vers
	 * l'extérieur ; Glow : la tranche rougie côté lave. L'un ou l'autre peut manquer. Toujours le même nombre de sommets.
	 */
	BESTSLAYER_API void FissureSlabs(FBSVfxMesh* Rock, FBSVfxMesh* Glow, const FBSFissure& Zone, const FBSFloorPatch& Floor, int32 Seed, float Ref,
		const FFissureLook& Look);
	/** Hauteur de sortie d'une dalle : 0 enfouie, 1 dressée (dépasse un peu à la fin de la poussée). Along : 0 à 1. */
	BESTSLAYER_API float SlabUp(const FBSFissure& Zone, float Along, const FFissureLook& Look);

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
	BESTSLAYER_API void FissureCrust(FBSVfxSim& Sim, const FBSVfxConfig& Cfg, const FBSFissure& Zone, const FBSFloorPatch& Floor, float Along);
	/** Le front court : langues de feu, roche et braises sur toute la longueur, au rythme de la course. */
	BESTSLAYER_API void FissureErupt(FBSVfxSim& Sim, const FBSVfxConfig& Cfg, const FBSFissure& Zone, const FBSFloorPatch& Floor, const FFissureLook& Look);

	/** Soigneur : l'impulsion sur la lanterne (bLantern) ou sur un corps soigné. */
	BESTSLAYER_API void HealBurst(FBSVfxSim& Sim, const FBSVfxConfig& Cfg, const FVector& At, bool bLantern, const FLinearColor& Color);

	/** Volant : souffle au départ du piqué, puis écrasement au sol. */
	BESTSLAYER_API void DiveStart(FBSVfxSim& Sim, const FBSVfxConfig& Cfg, const FVector& At, const FVector& Dir);
	/** Strength < 1 : sa dépouille qui retombe, sans éclat ni cratère. */
	BESTSLAYER_API void DiveLand(FBSVfxSim& Sim, const FBSVfxConfig& Cfg, const FVector& At, const FVector& Dir, const FLinearColor& Color, float Strength = 1.f);
}
