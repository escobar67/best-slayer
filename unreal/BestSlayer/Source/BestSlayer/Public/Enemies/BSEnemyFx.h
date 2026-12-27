#pragma once

#include "CoreMinimal.h"
#include "Enemies/BSArmorPlates.h"
#include "Vfx/BSVfxTypes.h"

class FBSVfxSim;
struct FBSVfxConfig;
struct FBSAttackZone;
struct FBSFissure;
enum class EBSLateKind : uint8;

/**
 * Annonces et impacts des ennemis en images, sans moteur (planches : unreal/tools/enemy-fx-preview/). Positions en cm.
 * Les annonces (Glow, Dust) sont redessinées à chaque image par ABSEnemyBase::DrawOmen ; les gerbes passent par
 * ABSVfxWorld::Play. Jamais de disque plat au sol : la zone exacte se lit par des rideaux de braises et des fêlures.
 * Ref : Budget.EnergyRef des effets (1 = lumière normale).
 */

/**
 * Relief du sol sous une annonce : hauteurs lues à la demande sur une grille (jamais deux fois le même point), puis
 * interpolées. Une case à cheval sur une marche est relue tous les 8 cm : l'annonce s'arrête au pied et reprend dessus.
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
	/** Une case qui penche plus que ça est relue finement : marche, îlot ou pente raide. */
	static constexpr float RoughCm = 12.f;
	static constexpr int32 FineSteps = 5;
	static constexpr float FineCm = CellCm / FineSteps;

	FVector Middle = FVector::ZeroVector;
	FVector Corner = FVector::ZeroVector;
	int32 Side = 0;
	FProbe Probe;
	mutable TArray<float> Heights;
	mutable TArray<uint8> Known;
	/** Début du relevé fin de chaque case dans FineHeights ; -1 tant qu'elle n'en a pas. */
	mutable TArray<int32> FineStart;
	mutable TArray<float> FineHeights;
	mutable TArray<uint8> FineKnown;

	float Read(const FVector& At) const;
	float Node(int32 X, int32 Y) const;
	float FineNode(int32 Cell, int32 X, int32 Y, int32 I, int32 J) const;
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

	/** Un cône annoncé, pour départager ceux qui se recouvrent ; LeftS : temps avant le coup. */
	struct FConeOmen
	{
		FVector Feet = FVector::ZeroVector;
		FVector Fwd = FVector(1, 0, 0);
		float ReachCm = 0.f;
		float LeftS = 0.f;
	};

	/** Force d'un cône (0 à 1) : son voile et son front. */
	struct FConeShare
	{
		float Veil = 1.f;
		float Front = 1.f;
	};

	/**
	 * Part du cône Self parmi Cones : le prochain à tomber passe devant, les autres s'effacent, et les voiles superposés
	 * ne dépassent jamais la force d'un seul. Seul, ou sans voisin qui le touche : tout à 1.
	 */
	BESTSLAYER_API FConeShare ShareCones(const TArray<FConeOmen>& Cones, int32 Self);

	/**
	 * Zone du coup du Tank : secteur EXACT de rayon ReachCm et de demi-angle HalfDeg, son bord brisé visible
	 * en entier dès le début ; ses dalles se lèvent du bord vers le cœur quand Progress va de 0 à 1.
	 */
	BESTSLAYER_API void SlamCone(FBSVfxMesh& Glow, const FBSFloorPatch& Floor, const FVector& Feet, const FVector& Fwd, float ReachCm, float HalfDeg, float Progress,
		const FView& View, const FLinearColor& Color, const FConeShare& Share = FConeShare());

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
		/** Lueurs tenues pendant toute la brûlure ; portée en part de la largeur du couloir. */
		float LightEnergy = 1.1f;
		float LightRange = 2.2f;
		float EmberEvery = 0.07f;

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
			LightEnergy = Get(TEXT("fissure_look.light_energy"), 1.1f);
			LightRange = Get(TEXT("fissure_look.light_range_mult"), 2.2f);
			EmberEvery = FMath::Max(Get(TEXT("fissure_look.ember_every"), 0.07f), 0.02f);
		}
	};
	/**
	 * Fissure : la terre noircit pendant l'annonce (bords exacts du couloir), une lueur sourd de l'axe sans jamais se ramifier,
	 * puis le front ouvre une crevasse de lave qui refroidit pendant la brûlure ; tant que le couloir brûle, sa terre rougeoie
	 * sur toute la largeur dangereuse. Seed : forme de la crevasse.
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
	/** Volant : éclats de pierre semés du corps au point visé, qui filent vers la cible. K : préparation 0 à 1. */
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
	/** Pendant la brûlure, tous les EmberEvery : braises et fumée le long de la crevasse. Beat : numéro de la bouffée. */
	BESTSLAYER_API void FissureEmber(FBSVfxSim& Sim, const FBSVfxConfig& Cfg, const FBSFissure& Zone, const FBSFloorPatch& Floor, int32 Seed, int32 Beat,
		const FFissureLook& Look);

	/** Soigneur : l'impulsion sur la lanterne (bLantern) ou sur un corps soigné. */
	BESTSLAYER_API void HealBurst(FBSVfxSim& Sim, const FBSVfxConfig& Cfg, const FVector& At, bool bLantern, const FLinearColor& Color);

	/** Volant : souffle au départ du piqué, puis écrasement au sol. */
	BESTSLAYER_API void DiveStart(FBSVfxSim& Sim, const FBSVfxConfig& Cfg, const FVector& At, const FVector& Dir);
	/** Strength < 1 : sa dépouille qui retombe, sans éclat ni cratère. */
	BESTSLAYER_API void DiveLand(FBSVfxSim& Sim, const FBSVfxConfig& Cfg, const FVector& At, const FVector& Dir, const FLinearColor& Color, float Strength = 1.f);

	/**
	 * Zone d'une deuxième attaque (BSLateAttack.h) : dalles brisées à la limite EXACTE dès le début ; leur ordre de levée dit le geste.
	 * Fauche : il balaie. Mèches et rappel : il court vers le corps. Coup d'aile : il en part. None : fente qui se ferme sur son axe (Rémanent).
	 * K : préparation 0 à 1 ; le fil du Soigneur brûle à 1.
	 */
	BESTSLAYER_API void AttackZone(FBSVfxMesh& Glow, const FBSAttackZone& Zone, const FBSFloorPatch& Floor, float K, EBSLateKind Kind, const FView& View,
		const FLinearColor& Color);
	/** Le coup part dans ces zones. */
	BESTSLAYER_API void ZoneBurst(FBSVfxSim& Sim, const FBSVfxConfig& Cfg, const TArray<FBSAttackZone>& Zones, const FBSFloorPatch& Floor, EBSLateKind Kind,
		const FLinearColor& Color);

	/** Arpenteur : deux files d'éclats, de son aplomb aux deux bouts de l'entaille ; on sait qui l'ouvre. K : préparation 0 à 1. */
	BESTSLAYER_API void CompassThread(FBSVfxMesh& Glow, const FVector& Hand, const FBSAttackZone& Zone, float K, const FView& View, const FLinearColor& Color);
	/** Glaneur : une plaque morte s'arrache du sol et vole en cloche jusqu'à la hotte. T : 0 à 1. */
	BESTSLAYER_API void ScrapFlight(FBSVfxMesh& Glow, FBSVfxMesh& Dust, const FVector& From, const FVector& To, float T, const FView& View);
	/** Bourdon : le mur d'air de la note, de la cloche au bord exact du cône. */
	BESTSLAYER_API void BellBurst(FBSVfxSim& Sim, const FBSVfxConfig& Cfg, const FBSAttackZone& Zone, const FBSFloorPatch& Floor, const FLinearColor& Color);
	/** Bourdon : le coup donné dans le silence se voit, un éclat d'acier clair vers Out. */
	BESTSLAYER_API void ClearChime(FBSVfxSim& Sim, const FBSVfxConfig& Cfg, const FVector& At, const FVector& Out);
	/** Glaneur : la hotte vidée tout le long du couloir. */
	BESTSLAYER_API void DumpBurst(FBSVfxSim& Sim, const FBSVfxConfig& Cfg, const FBSAttackZone& Zone, const FBSFloorPatch& Floor, const FLinearColor& Color);
	/** Glaneur : la hotte se renverse sur ses voisins, vers Dir d'abord. */
	BESTSLAYER_API void ScrapSpill(FBSVfxSim& Sim, const FBSVfxConfig& Cfg, const FVector& At, const FVector& Dir, int32 Pieces);

	/** Jauge de rupture : quatre plaques d'acier sur le torse, les quatre mêmes dans le dos ; une tombée laisse son creux. Seules
	 *  celles tournées vers la caméra se voient. HalfCm : demi-largeur ; Age : depuis la dernière chute (s). */
	BESTSLAYER_API void PoisePlates(FBSVfxMesh& Glow, FBSVfxMesh& Dust, const TArray<FBSArmorPlate>& Plates, int32 Lost, float Age, double HalfCm, const FView& View);
	/** Une écaille saute ; bBroke : la dernière, il s'ouvre. */
	BESTSLAYER_API void PlateBurst(FBSVfxSim& Sim, const FBSVfxConfig& Cfg, const FVector& At, bool bBroke);

	/** Liens d'Élite : hauteur au-dessus des pieds (cm). */
	inline constexpr double BondLiftCm = 85.0;
	/** Lien d'un affixe d'Élite entre deux corps, au niveau des hanches (From et To : pieds + BondLiftCm). */
	enum class EBond : uint8
	{
		/** Permutant : tirets qui se croisent, de lui à celui dont il prendra la place. */
		Swap,
		/** Parasite : gouttes qui partent de lui vers l'hôte. */
		Leech,
		/** Galvanisant : le voisin est étayé, sans ligne entre les deux corps. */
		Brace
	};
	BESTSLAYER_API void Bond(FBSVfxMesh& Glow, const FVector& From, const FVector& To, EBond Kind, const FView& View, const FLinearColor& Color);
	/** Permutant : deux corps échangent leur place ; la traînée dit qui est où. */
	BESTSLAYER_API void SwapBurst(FBSVfxSim& Sim, const FBSVfxConfig& Cfg, const FVector& From, const FVector& To, const FLinearColor& Color);
}
