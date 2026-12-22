#pragma once

#include "CoreMinimal.h"
#include "Vfx/BSVfxTypes.h"

/** Un morceau du Grand Recycleur posé dans l'arène. Positions en m, relatives au centre de l'arène (x, y à plat, z haut). */
struct BESTSLAYER_API FBSScrapSpot
{
	/** « scrap_jaw », « scrap_four », « scrap_roller » ou « scrap_claw ». */
	FString Model;
	FVector AtM = FVector::ZeroVector;
	/** Emprise d'une épave solide (x, y à plat, z haut) ; nulle pour un débris sans collision. */
	FVector SizeM = FVector::ZeroVector;
	float YawRad = 0.f;
	float TiltRad = 0.f;
	float Scale = 1.f;
	bool bBig = false;
};

/**
 * Places des morceaux du Grand Recycleur (`recycler_scraps.gd`), sans moteur : tirées de la graine de la partie, donc les
 * mêmes chez tous les joueurs et à chaque rejeu. Réglages : `bosses.json > grand_recycleur > scraps`.
 */
namespace BSScrapPlan
{
	/** Emprise libre et sol plat ? Position (m), taille (m), lacet (rad). */
	using FFree = TFunctionRef<bool(const FVector2D&, const FVector&, float)>;
	/** Surface la plus haute à cette place : vrai et sa hauteur (m) si on peut y poser un morceau. */
	using FTop = TFunctionRef<bool(const FVector2D&, float&)>;

	/** Contraintes d'une retombée : autour de CenterM, entre R0 et R1, à plus d'AvoidM des points donnés. */
	struct BESTSLAYER_API FAround
	{
		FVector2D CenterM = FVector2D(0.0, 0.0);
		/** R1 = 0 : bandes de chaque épave (`big > radius`). */
		float R0 = 0.f, R1 = 0.f;
		TArray<FVector2D> Avoid;
		float AvoidM = 0.f;
		/** Aucune emprise à moins de ClearM du centre de l'arène. */
		float ClearM = 0.f;
	};

	/** Graine des places, dérivée de celle de la partie sans décaler les tirages du jeu. */
	BESTSLAYER_API uint64 SeedOf(uint64 MatchSeed);
	/** Épaves solides (une par entrée de `big` si la place existe). */
	BESTSLAYER_API TArray<FBSScrapSpot> PlanBig(uint64 Seed, const FBSVfxSheet& Scraps, const FAround& Around, FFree IsFree);
	/** Débris bas de l'aire de jeu, un par secteur, loin des épaves (Avoid). */
	BESTSLAYER_API TArray<FBSScrapSpot> PlanFloor(uint64 Seed, const FBSVfxSheet& Scraps, const TArray<FVector2D>& Avoid, FFree IsFree);
	/** Morceaux perchés dans le décor, un par secteur, au-delà du bord EdgeM de l'aire de jeu (carrée). */
	BESTSLAYER_API TArray<FBSScrapSpot> PlanDecor(uint64 Seed, const FBSVfxSheet& Scraps, float EdgeM, FTop TopAt);
}
