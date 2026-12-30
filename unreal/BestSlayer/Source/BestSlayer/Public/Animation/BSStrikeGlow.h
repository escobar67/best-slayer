#pragma once

#include "CoreMinimal.h"

class FBSFlatJson;

/**
 * Annonce portée par le membre qui frappe (V6, G13) : au lieu d'allumer tout le corps, la lumière monte le long de l'arme ou
 * du membre pendant la préparation et arrive au bout quand le coup part. Données : `animation.json > strike_glow > <id>`.
 */
struct BESTSLAYER_API FBSStrikeLimb
{
	/** Os de la racine et du bout, et leur point (cm, axes de l'os). */
	FString From, To;
	FVector A = FVector::ZeroVector;
	FVector B = FVector::ZeroVector;
	float RadiusCm = 0.f;
};

struct BESTSLAYER_API FBSStrikeGlow
{
	/** Un matériau ne reçoit que deux membres. */
	static constexpr int32 MaxLimbs = 2;

	struct FMove
	{
		FString Attack;
		TArray<FBSStrikeLimb> Limbs;
	};
	TArray<FMove> Moves;

	static bool Load(const FBSFlatJson& Json, const FString& Prefix, const FString& Id, FBSStrikeGlow& Out);
	/** Membres d'une attaque ; attaque inconnue (ajoutée depuis) : ceux de « default ». Nul : tout le contour, comme avant. */
	const TArray<FBSStrikeLimb>* Find(const FString& Attack) const;
};

/** La formule du matériau M_TelegraphOverlay (setup_play_materials.py > LIMB_LIGHT), pour la vérifier au cloud. */
namespace BSStrikeGlowMath
{
	/** Lumière en un point : P, A, B dans le même repère, Rim = contour vu de la caméra, Amount = force 0..1, Climb = avancée vraie de l'annonce 0..1. */
	BESTSLAYER_API double Light(const FVector& P, const FVector& A, const FVector& B, double Radius, double Rim, double Amount, double Climb);
	/** L'ancienne : tout le corps. */
	BESTSLAYER_API double OldLight(double Rim, double Amount);
}
