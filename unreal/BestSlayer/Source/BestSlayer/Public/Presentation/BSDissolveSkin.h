#pragma once

#include "CoreMinimal.h"
#include "Presentation/BSDissolve.h"

class UMaterialInstanceDynamic;
class USkeletalMeshComponent;

/**
 * Un corps qui se défait, dans le moteur : chaque matériau du maillage cède la place à M_BS_Personnage_Dissolution, qui
 * reprend ses textures et ses réglages, puis la matière part de la tête vers les pieds, même sur un corps couché.
 */
class BESTSLAYER_API FBSDissolveSkin
{
public:
	/** À la mort, corps encore debout : retient l'os le plus haut (la tête). */
	void Measure(const USkeletalMeshComponent& Mesh);
	/** Pose les matériaux ; faux si le modèle ou le matériau maître manque (setup_materials.py pas encore passé). */
	bool Wear(USkeletalMeshComponent& Mesh, const FBSDissolveLook& Look, const FLinearColor& Tint);
	/** Avancement de 0 (intact) à 1 (disparu). */
	void Set(const USkeletalMeshComponent& Mesh, float Progress);
	bool IsWorn() const { return Skins.Num() > 0; }

	/** Réglages lus une fois pour tout le jeu. */
	static const FBSDissolveLook& SharedLook();

private:
	TArray<TWeakObjectPtr<UMaterialInstanceDynamic>> Skins;
	FName TopBone;
	float FallbackHeightM = 2.f;
};
