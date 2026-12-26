#pragma once

#include "CoreMinimal.h"
#include "Waves/BSWaveTables.h"

class FBSGameRng;

/** Ce que le placement demande au décor. Points au sol en repère Godot (m). Dans le jeu : FBSWaveWorldGround. */
class BESTSLAYER_API IBSWaveGround
{
public:
	virtual ~IBSWaveGround() = default;
	/** Sol plat, au niveau de l'arène, avec la place d'un ennemi debout. */
	virtual bool IsFree(const FVector2D& Point) const = 0;
	/** Libre, et qu'aucun piège de l'arène ne frappera : pour ce qui y reste (événement, portail) ou un héros qui revient. */
	virtual bool IsCalm(const FVector2D& Point) const { return IsFree(Point); }
	/** Rien du décor entre From et To à hauteur de vue (arrivée d'un boss devant le héros). */
	virtual bool SeesPoint(const FVector2D& /*From*/, const FVector2D& /*To*/) const { return true; }
};

/** Points d'apparition (spawn_placer.gd ; GDD Vagues & apparitions F6, R7, R9). Tous les tirages dans « spawns ». */
namespace BSWavePlacer
{
	BESTSLAYER_API double Distance(const FVector2D& A, const FVector2D& B);
	/** Distance au point le plus proche ; très grande si la liste est vide. */
	BESTSLAYER_API double Nearest(const FVector2D& P, const TArray<FVector2D>& Points);
	BESTSLAYER_API bool InArena(const FVector2D& P, const FBSWaveTables& T);
	BESTSLAYER_API FVector2D ClampToArena(const FVector2D& P, const FBSWaveTables& T);
	/** Sorti de l'arène de plus de escape_margin m : aucun héros ne peut l'atteindre. */
	BESTSLAYER_API bool Escaped(const FVector2D& P, const FBSWaveTables& T);
	/** Écarte P à au moins MinDistance de tout héros, sans hasard (renforts de boss). */
	BESTSLAYER_API FVector2D KeepAway(const FVector2D& P, const TArray<FVector2D>& Heroes, double MinDistance, const FBSWaveTables& T);
	/** R9 : dans l'arène, sol libre, loin des héros et des zones dangereuses. */
	BESTSLAYER_API bool IsValid(const FVector2D& P, const TArray<FVector2D>& Heroes, const TArray<FVector2D>& Hazards,
		const FBSWaveTables& T, const IBSWaveGround& Ground);
	/** F6 : point sur l'anneau autour d'Anchor, sinon le meilleur essai. */
	BESTSLAYER_API FVector2D PickOnRing(const FVector2D& Anchor, const TArray<FVector2D>& Heroes, const TArray<FVector2D>& Hazards,
		const FBSWaveTables& T, FBSGameRng& Spawns, const IBSWaveGround& Ground);
	/** R7 : membre d'un groupe autour de Center ; Center si aucun essai n'est valable. */
	BESTSLAYER_API FVector2D GroupMember(const FVector2D& Center, const TArray<FVector2D>& Heroes, const TArray<FVector2D>& Hazards,
		const FBSWaveTables& T, FBSGameRng& Spawns, const IBSWaveGround& Ground);
	/** Héros d'ancrage à tour de rôle. */
	BESTSLAYER_API int32 AnchorIndex(int32 Cursor, int32 HeroCount);
}

/** Portes des vagues (wave_gates.gd ; GDD Vagues & apparitions R9b, F6b). */
namespace BSWaveGates
{
	/** Nombre de portes de la vague W, jamais plus de gates.max_count. */
	BESTSLAYER_API int32 Count(int32 W, int32 Heroes, const FBSWaveTables& T, bool bRift = false);
	/** Porte utilisable au tirage : sol libre et à pick_hero_clearance m de tout héros. */
	BESTSLAYER_API bool IsUsable(const FVector2D& Gate, const TArray<FVector2D>& Heroes, const FBSWaveTables& T, const IBSWaveGround& Ground);
	/**
	 * Tire N portes (indices triés de GatePoints) : jamais celles de la vague précédente s'il en reste assez, séparées de
	 * min_separation m, et à 3 portes ou plus jamais toutes d'un même côté (pick_attempts essais, le moins mauvais sinon).
	 */
	BESTSLAYER_API TArray<int32> Pick(int32 N, const TArray<int32>& Previous, const TArray<FVector2D>& Heroes, const FBSWaveTables& T,
		FBSGameRng& Spawns, const IBSWaveGround& Ground);
	/** Complète Chosen jusqu'à N portes (vague de Faille). */
	BESTSLAYER_API TArray<int32> PickMore(const TArray<int32>& Chosen, int32 N, const TArray<int32>& Previous, const TArray<FVector2D>& Heroes,
		const FBSWaveTables& T, FBSGameRng& Spawns, const IBSWaveGround& Ground);
	/** Plus grand écart d'angle (°) vu du centre entre portes voisines ; 360 pour une seule. */
	BESTSLAYER_API double WidestGapDegrees(const TArray<FVector2D>& Points, const TArray<int32>& Ids);
	/** Point d'arrivée d'un groupe autour de Gate ; faux si un héros campe dessus. */
	BESTSLAYER_API bool SpawnAt(const FVector2D& Gate, const TArray<FVector2D>& Heroes, const TArray<FVector2D>& Hazards,
		const FBSWaveTables& T, FBSGameRng& Spawns, const IBSWaveGround& Ground, FVector2D& Out);
}
