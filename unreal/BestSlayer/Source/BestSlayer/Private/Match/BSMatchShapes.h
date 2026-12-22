#pragma once

// Formes simples du moteur pour les repères de la partie et les silhouettes de repli (moteur seulement).

#include "CoreMinimal.h"

class AActor;
class UMaterialInstanceDynamic;
class USceneComponent;
class UStaticMeshComponent;

namespace BSMatchShapes
{
	/** Forme de /Engine/BasicShapes (100 cm de côté). */
	enum class EForm : uint8 { Cube, Sphere, Cylinder, Cone };

	/**
	 * Ajoute une forme sous Parent, sans collision. Size : dimensions en cm. Glow = 0 : corps mat ; > 0 : énergie lumineuse
	 * (M_Orb, repli mat s'il manque). À appeler après le BeginPlay de l'acteur.
	 */
	UStaticMeshComponent* Add(AActor& Actor, USceneComponent* Parent, EForm Form, const FVector& Location, const FVector& Size,
		const FRotator& Rotation, const FLinearColor& Color, float Glow = 0.f);
	/** Repeint une forme posée par Add. */
	void Paint(UStaticMeshComponent* Mesh, const FLinearColor& Color, float Glow = 0.f);
	/** Taille en cm. */
	void Resize(UStaticMeshComponent* Mesh, const FVector& Size);
}
