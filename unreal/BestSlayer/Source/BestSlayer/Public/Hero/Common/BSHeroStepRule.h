#pragma once

#include "CoreMinimal.h"

/** Zone au sol qui blesse (m) : flaque, braise, alerte comprise. */
struct FBSStepHazard
{
	FVector Center = FVector::ZeroVector;
	double Radius = 0.0;
};

/**
 * Pas imposé (`hero_controller.json > aim.step`), règle pure : la place qui reste entre le héros et sa cible une fois
 * comptés les murs, les trous et les zones qui blessent. Mètres. Le moteur et les tests passent leur propre lancer de rayon.
 */
namespace BSHeroStepRule
{
	/** Hauteur du torse, avance regardée pour le sol, et marche ou dénivelé que le héros franchit. */
	constexpr double Chest = 0.9;
	constexpr double FloorAhead = 0.6;
	constexpr double FloorSpan = 0.6;
	/** Marge laissée devant une zone, et hauteur au-delà de laquelle elle ne concerne plus le héros. */
	constexpr double HazardMargin = 0.05;
	constexpr double HazardHeight = 2.4;

	/** Avance permise avant qu'un corps de BodyRadius ne morde sur la zone. Déjà dedans : seulement pour en sortir. */
	inline double BeforeHazard(const FVector& Feet, const FVector& Dir, double Free, double BodyRadius, const FBSStepHazard& Zone)
	{
		const FVector To(Zone.Center.X - Feet.X, Zone.Center.Y - Feet.Y, 0.0);
		if (FMath::Abs(Zone.Center.Z - Feet.Z) > HazardHeight) { return Free; }
		const double Edge = Zone.Radius + BodyRadius + HazardMargin;
		const double Along = To.X * Dir.X + To.Y * Dir.Y;
		if (Along <= 0.0) { return Free; } // elle est derrière, ou il en sort
		const double Dist2 = To.X * To.X + To.Y * To.Y;
		if (Dist2 <= Edge * Edge) { return 0.0; }
		const double Aside2 = Dist2 - Along * Along;
		if (Aside2 >= Edge * Edge) { return Free; }
		return FMath::Min(Free, Along - FMath::Sqrt(Edge * Edge - Aside2));
	}

	/**
	 * Room réduite par un mur ou une zone, à 0 si le sol manque devant ; négative (sans cible) rendue telle quelle.
	 * Blocked(From, To, OutPart) : vrai si le décor coupe le segment, à la part OutPart (0 à 1).
	 */
	template <typename TBlocked>
	float Clip(const FVector& Feet, const FVector& Dir, float Room, float BodyRadius, const TArray<FBSStepHazard>& Hazards, TBlocked&& Blocked)
	{
		if (Room <= 0.f) { return Room; }
		double Free = Room;
		double Part = 1.0;
		const FVector Torso = Feet + FVector(0.0, 0.0, Chest);
		const double Reach = Free + BodyRadius;
		if (Blocked(Torso, Torso + Dir * Reach, Part)) { Free = FMath::Max(Reach * Part - BodyRadius, 0.0); }
		for (const FBSStepHazard& Zone : Hazards) { Free = BeforeHazard(Feet, Dir, Free, BodyRadius, Zone); }
		const FVector Ahead = Feet + Dir * FMath::Min(Free, FloorAhead);
		const FVector Span(0.0, 0.0, FloorSpan);
		return Blocked(Ahead + Span, Ahead - Span, Part) ? static_cast<float>(Free) : 0.f;
	}
}
