#pragma once

#include "CoreMinimal.h"
#include "Bosses/BSRecycleurLogic.h"
#include "Vfx/BSVfxTypes.h"

/** Un morceau à sa place dans l'arène avant l'assemblage (cm). */
struct BESTSLAYER_API FBSScrapHome
{
	FVector At = FVector::ZeroVector;
	/** Épave solide de l'aire de jeu : choc et gerbe plus forts. */
	bool bBig = false;
};

/** Un morceau à cet instant : sa rotation d'origine, tournée de TurnRad autour d'Axis, et sa taille d'origine × Scale. */
struct BESTSLAYER_API FBSScrapPose
{
	FVector At = FVector::ZeroVector;
	FVector Axis = FVector(0, 0, 1);
	float TurnRad = 0.f;
	float Scale = 1.f;
	bool bVisible = true;
	bool bFlying = false;
};

/** Une pièce du corps (groupe d'os) : montrée ou non, hauteur de chute restante (part de drop_m), chaleur de soudure. */
struct BESTSLAYER_API FBSBuildPart
{
	bool bOn = false;
	float Drop = 1.f;
	float Heat = 0.f;
};

/**
 * Assemblage du Grand Recycleur, sans moteur (`boss_assemble_arrival.gd`) : les morceaux tremblent, s'envolent un à un en
 * faisant le tour de l'arène, s'accrochent, et chaque pièce du corps apparaît d'un bloc quand son dernier morceau se
 * pose. Puis gros plan sur les scies qui montent en régime. Temps en s depuis l'apparition. Réglages :
 * `bosses.json > grand_recycleur > arrival`.
 */
class BESTSLAYER_API FBSAssembleModel
{
public:
	/** Facing : sens du regard du boss, à plat ; le premier morceau vient de ce côté. */
	void Setup(const FBSVfxSheet& Arrival, const TArray<FBSScrapHome>& InHomes, const FVector& InSpot, const FVector& Facing);

	int32 PieceNum() const { return Homes.Num(); }
	int32 PartNum() const { return Parts; }
	/** Indice, dans la liste donnée à Setup, du Rank-ième morceau à arriver. */
	int32 SourceOf(int32 Rank) const { return Order[Rank]; }
	const FBSScrapHome& HomeOf(int32 Rank) const { return Homes[Rank]; }
	const FBSAssembleTiming& GetTiming() const { return Timing; }

	/** Centre de chaque pièce du corps (monde), à redonner à chaque image : le corps respire pendant qu'il se forme. */
	void SetPartCenters(const TArray<FVector>& InCenters) { Centers = InCenters; }
	FVector PartCenter(int32 Part) const;
	/** Place d'accroche du morceau : contre sa pièce, du côté d'où il vient. */
	FVector Slot(int32 Rank) const;
	/** Sens (à plat) d'où vient le morceau. */
	const FVector& DirOf(int32 Rank) const { return Dirs[Rank]; }

	FBSScrapPose Pose(int32 Rank, float T) const;
	FBSBuildPart Part(int32 Index, float T) const;
	/** Pièces posées à l'instant T. */
	int32 Built(float T) const;
	/** Pièces qui se posent avec ce morceau : [Out0, Out1[. */
	void PartsLandingWith(int32 Rank, int32& Out0, int32& Out1) const;

	float LiftTime(int32 Rank) const { return Timing.LiftTime(Rank, Homes.Num()); }
	float LandTime(int32 Rank) const { return Timing.LandTime(Rank, Homes.Num()); }
	float JoinTime() const { return Timing.JoinTime(Homes.Num()); }
	float SpinStart() const { return Timing.SpinStart(Homes.Num()); }
	float SpinEnd() const { return Timing.SpinEnd(Homes.Num()); }
	float RoarTime() const { return Timing.RoarTime(Homes.Num()); }
	float RevealTime() const { return Timing.RevealTime(Homes.Num()); }

	/** Caméra du gros plan sur les scies (Saws : leur milieu) ; faux en dehors de [JoinTime, RoarTime[. */
	bool SawShot(float T, const FVector& Saws, FVector& OutEye) const;
	/** Hauteur (m) du sujet à cadrer : large au départ, puis serrée à mesure que le corps se forme. */
	float FrameM(float T) const;

	/** Chute d'une pièce à U = temps / drop_s : 1 → 0, petit rebond sous 0, 0 au-delà de 1,4. */
	static float DropCurve(float U);

private:
	FBSVfxSheet Cfg;
	FBSAssembleTiming Timing;
	TArray<FBSScrapHome> Homes;
	TArray<int32> Order;
	TArray<FVector> Dirs;
	TArray<FVector> Centers;
	FVector Spot = FVector::ZeroVector;
	FVector Front = FVector(1, 0, 0);
	int32 Parts = 1;
	/** Réglages lus à chaque image, gardés à part. */
	float TrembleLeadS = 1.2f, ShakeCm = 5.f, SlotScale = 0.85f, ApexCm = 700.f, AbsorbS = 0.18f, SlotCm = 90.f, DropS = 0.16f, HeatS = 0.6f;
};
