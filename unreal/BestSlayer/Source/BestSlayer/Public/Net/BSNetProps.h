#pragma once

#include "CoreMinimal.h"

/** Décor de boss qui bouge (marque au sol, accessoire d'attaque) : position, axes, visibilité, opacité. */
struct BESTSLAYER_API FBSNetPropState
{
	int32 Id = 0;
	FVector Origin = FVector::ZeroVector;
	/** Colonnes de la base (rotation et échelle). */
	FVector AxisX = FVector(1.0, 0.0, 0.0);
	FVector AxisY = FVector(0.0, 1.0, 0.0);
	FVector AxisZ = FVector(0.0, 0.0, 1.0);
	bool bVisible = true;
	/** Opacité 0 à 1 ; −1 : inchangée. */
	float Alpha = -1.f;

	/** Même état à 1 cm et 1 % près (pas d'envoi pour du bruit). */
	bool Same(const FBSNetPropState& Other) const;
};

/** Mises à jour serrées à 28 octets (portage de world_props.gd > pack_update). */
namespace BSNetProps
{
	constexpr int32 UpdateBytes = 28;
	/** Repère de vague (porte, portail) : son état voyage dans l'opacité. Fermé, fermé mais de la Faille, ouvert, ouvert à la lumière
	 *  de la Faille. */
	constexpr float MarkShut = 1.f;
	constexpr float MarkShutRift = 0.75f;
	constexpr float MarkOpen = 0.5f;
	constexpr float MarkOpenRift = 0.f;
	inline float MarkAlpha(bool bOpen, bool bRift) { return bOpen ? (bRift ? MarkOpenRift : MarkOpen) : (bRift ? MarkShutRift : MarkShut); }
	/** Faux si l'opacité ne dit rien (−1). */
	inline bool ReadMark(float Alpha, bool& bOutOpen, bool& bOutRift)
	{
		bOutOpen = Alpha < 0.5f * (MarkShutRift + MarkOpen);
		bOutRift = bOutOpen ? Alpha < 0.5f * (MarkOpen + MarkOpenRift) : Alpha < 0.5f * (MarkShut + MarkShutRift);
		return Alpha >= 0.f;
	}
	/** Réel 16 bits (IEEE 754) : arrondi au plus proche, borné à ±60 000. */
	BESTSLAYER_API int32 ToHalf(double Value);
	BESTSLAYER_API double FromHalf(int32 Bits);
	BESTSLAYER_API void Pack(TArray<uint8>& Out, const FBSNetPropState& State, const FVector& Lo, const FVector& Hi);
	/** Faux si la taille ne tombe pas juste ou qu'un axe n'est pas fini. */
	BESTSLAYER_API bool Unpack(const TArray<uint8>& Bytes, const FVector& Lo, const FVector& Hi, TArray<FBSNetPropState>& Out);
}
