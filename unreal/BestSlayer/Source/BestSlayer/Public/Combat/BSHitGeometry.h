#pragma once

#include "CoreMinimal.h"

/**
 * Formes de coup du héros (ADR-0004), en logique pure : le composant ramasse les candidats par une requête de
 * recouvrement large, puis chaque cible (centre + rayon de sa capsule) est jugée ici. Mètres, Z en haut, lacet Unreal
 * (angle positif = à droite). Repris de `src/gameplay/combat/hit_query.gd` (secteur, disque, capsule balayée).
 */
namespace BSHitGeometry
{
	/** Direction à plat pour un lacet (degrés). */
	BESTSLAYER_API FVector DirFromYaw(float YawDeg);

	/** Lacet (degrés) d'une direction à plat. */
	BESTSLAYER_API float YawFromDir(const FVector& Dir);

	/** Tourne une direction à plat de DeltaDeg degrés (positif = à droite). */
	BESTSLAYER_API FVector RotateYaw(const FVector& Dir, float DeltaDeg);

	/** La cible (centre au sol `TargetFeet`, rayon `TargetRadius`, hauteur `TargetHeight`) recoupe-t-elle la bande verticale [MinZ, MaxZ] au-dessus de `OriginFeet` ? */
	BESTSLAYER_API bool InVerticalBand(const FVector& OriginFeet, float MinZ, float MaxZ, const FVector& TargetFeet, float TargetHeight);

	/**
	 * Secteur devant OriginFeet orienté selon Dir, portée Reach, demi-angle HalfAngleDeg (≤ 89°) ; bande verticale
	 * de MinZ à MaxZ au-dessus des pieds (Godot : hauteur 2,6 m depuis −0,4 m).
	 */
	BESTSLAYER_API bool WedgeHits(const FVector& OriginFeet, const FVector& Dir, float Reach, float HalfAngleDeg, float MinZ, float MaxZ,
		const FVector& TargetFeet, float TargetRadius, float TargetHeight);

	/**
	 * Même secteur incliné vers le viseur de PitchDeg (positif = vers le haut) autour d'un axe horizontal passant à
	 * PivotHeight au-dessus des pieds (`hit_query.gd > wedge_transform`, pitch et pivot_height). PitchDeg = 0 : WedgeHits.
	 * La cible est testée en 9 points le long de son axe vertical.
	 */
	BESTSLAYER_API bool PitchedWedgeHits(const FVector& OriginFeet, const FVector& Dir, float Reach, float HalfAngleDeg, float MinZ, float MaxZ,
		float PitchDeg, float PivotHeight, const FVector& TargetFeet, float TargetRadius, float TargetHeight);

	/**
	 * Renvoi d'un orbe : le secteur du coup, plus large de 15° de chaque côté (89° au plus) et plus long de 0,5 m
	 * (`hero_attack.gd > deal_hits`). HalfAngleDeg et Reach sont ceux du coup.
	 */
	BESTSLAYER_API bool OrbWedgeHits(const FVector& OriginFeet, const FVector& Dir, float Reach, float HalfAngleDeg, float MinZ, float MaxZ,
		const FVector& TargetFeet, float TargetRadius, float TargetHeight);
	/** Portée ajoutée au renvoi d'un orbe (m). */
	inline constexpr float OrbExtraReach = 0.5f;

	/** Disque au sol (cylindre de hauteur Height posé sur les pieds). */
	BESTSLAYER_API bool DiscHits(const FVector& CenterFeet, float Radius, float Height, const FVector& TargetFeet, float TargetRadius, float TargetHeight);

	/**
	 * Aide à la visée de la mêlée (`hero_controller.json > aim > assist`) : la frappe s'aimante vers l'ennemi le plus
	 * proche de l'axe visé, s'il est à moins de ConeDeg et de MaxM. Seule la frappe tourne, jamais la caméra.
	 */
	BESTSLAYER_API float MeleeSnapYaw(const FVector& Origin, float AimYawDeg, const TArray<FVector>& Points, float ConeDeg, float MaxM);

	/**
	 * Place (m) jusqu'à la cible la plus proche dans le demi-angle ConeDeg autour de Dir, moins GapM entre le héros et sa
	 * surface : le pas d'attaque s'arrête là. −1 sans cible à SeekM ou à portée de marche verticale (2 m).
	 */
	BESTSLAYER_API float StepRoom(const FVector& Feet, const FVector& Dir, const TArray<FVector>& TargetFeet, const TArray<float>& TargetRadii,
		float ConeDeg, float SeekM, float GapM);

	/** Cible ramassée pour l'aide à la visée : pieds (m) et nature. */
	struct FAimCandidate
	{
		FVector Feet = FVector(0, 0, 0);
		/** Orbe ennemie (étiquette « EnemyProjectile ») : on la renvoie d'un coup, la visée ne s'y aimante pas. */
		bool bEnemyProjectile = false;
	};

	/** Points qui aimantent la frappe : les ennemis seulement, jamais les orbes (`hero_attack.gd > melee_yaw`). */
	BESTSLAYER_API TArray<FVector> AimAssistPoints(const TArray<FAimCandidate>& Candidates);

	/** Capsule balayée entre deux points (ruée) : rien ne passe entre deux ticks. */
	BESTSLAYER_API bool SweepHits(const FVector& From, const FVector& To, float Radius, const FVector& TargetFeet, float TargetRadius, float TargetHeight);
}
