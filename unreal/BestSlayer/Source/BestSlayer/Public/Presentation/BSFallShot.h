#pragma once

#include "CoreMinimal.h"
#include "Presentation/BSEndShot.h"

/**
 * Plan de la chute du boss final, sans moteur : la partie est gagnée, la caméra quitte l'épaule du héros et montre le
 * géant qui tombe en entier, le héros de trois quarts dos devant lui. Au corps à corps, contre un mur, la caméra de jeu ne
 * montrait que ses jambes (relecture AAA du 2026-12-31). Longueurs en cm, temps réel en secondes.
 */
struct BESTSLAYER_API FBSFallShot
{
	/** Réglages : presentation.json > end_stage > fall. */
	struct FRules
	{
		/** Attente après le coup de grâce (s) : son arrêt sur image se voit de la caméra de jeu. Négatif : jamais de plan. */
		float DelayS = -1.f;
		/** Champ vertical (degrés). */
		float FovDeg = 42.f;
		/** Air autour du boss debout (1 : il touche les bords de l'image). */
		float Air = 1.35f;
		/** Hauteur visée, en part de sa taille : debout, puis à terre au bout de DropS secondes. */
		float AimUp = 0.46f;
		float AimDown = 0.22f;
		float DropS = 2.2f;
		/** Chemin parcouru vers lui pendant la chute (part de la distance). */
		float PushIn = 0.14f;
		/** Écart gardé entre l'objectif et le héros (cm). */
		float HeroRoomCm = 330.f;
		/** L'objectif ne descend pas sous cette hauteur (cm). */
		float FloorCm = 110.f;
		/** Champ le plus ouvert (degrés) : une caméra arrêtée par un mur élargit son champ au lieu de couper la tête du géant. */
		float FovMaxDeg = 62.f;
		/** Boss le plus petit et le plus grand cadrés (cm) : un os projeté au loin ne recule pas l'image. */
		float TallMinCm = 260.f;
		float TallMaxCm = 950.f;
	};

	/** Ce qu'il y a à filmer, relevé au dernier coup. */
	struct FScene
	{
		FVector Hero = FVector::ZeroVector;
		FVector Boss = FVector::ZeroVector;
		float GroundZ = 0.f;
		float TallCm = 400.f;
	};

	/** Un placement : écart au côté du héros (degrés) et hauteur (degrés). */
	struct FPlace
	{
		float SwingDeg = 32.f;
		float LiftDeg = -5.f;
	};

	/** Placements essayés, du plus beau au dernier recours. */
	static TArray<FPlace> Places();
	/** Préférence pour un placement (0 à 1), à multiplier par la part de vue libre. */
	static float Taste(const FPlace& Place);
	/** Champ vertical quand l'objectif n'est qu'à Share (0 à 1) du recul voulu : le géant garde sa place dans l'image. */
	static float Widened(const FRules& Rules, float Share);
	/** Part du cadrage voulu gardée malgré ce recul écourté (0 à 1), champ élargi compris. */
	static float Framed(const FRules& Rules, float Share);
	/** Pose à T secondes du début du plan ; bStill : image fixe (« Plans cinématiques : réduits »). */
	static FBSEndShot::FPose At(const FRules& Rules, const FScene& Scene, const FPlace& Place, float T, bool bStill);
};
