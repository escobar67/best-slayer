#pragma once

#include "CoreMinimal.h"
#include "Enemies/BSEnemyFx.h"

/**
 * La carte volée : ton bourreau la traîne au-dessus de lui, au bout d'un fil de cuivre barbelé, comme un cerf-volant. Le fil
 * casse à sa mort et la carte vole vers le héros. Géométrie pure (cm), dessinée dans les couches Glow et Dust.
 */
namespace BSNemesisFx
{
	/** Demi-taille de la carte, et distance entre le haut du corps et son milieu : l'étiquette tient entre les deux. */
	constexpr float HalfWidthCm = 25.f;
	constexpr float HalfHeightCm = 36.f;
	constexpr float LiftCm = 98.f;
	/** Vol de la carte rendue, de la mort au héros (s). */
	constexpr float FlightS = 0.85f;

	/** Losange d'une carte sans rareté connue : l'or du cadre. */
	BESTSLAYER_API FLinearColor PlainTint();
	/** Milieu de la carte au-dessus de Head, en retard sur la marche (Velocity, cm/s). */
	BESTSLAYER_API FVector Aloft(const FVector& Head, const FVector& Velocity, float TimeS);
	/** Tenue : At vient d'Aloft, Hand est l'épaule où le fil est noué, Tint la couleur de sa rareté (losange seulement). */
	BESTSLAYER_API void Held(FBSVfxMesh& Glow, FBSVfxMesh& Dust, const FVector& At, const FVector& Hand, const FLinearColor& Tint, const BSEnemyFx::FView& View);
	/** Rendue : Age (s) depuis la mort, de From à la poitrine du héros. */
	BESTSLAYER_API void Freed(FBSVfxMesh& Glow, FBSVfxMesh& Dust, const FVector& From, const FVector& To, float Age, const FLinearColor& Tint, const BSEnemyFx::FView& View);
}
