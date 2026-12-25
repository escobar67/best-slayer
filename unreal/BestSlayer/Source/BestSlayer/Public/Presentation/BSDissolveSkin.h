#pragma once

#include "CoreMinimal.h"
#include "Presentation/BSDissolve.h"

class AActor;
class UMaterialInstanceDynamic;
class UMaterialInterface;
class UMeshComponent;
class USkeletalMeshComponent;

/**
 * Un corps qui se défait, dans le moteur : chaque matériau du maillage cède la place à M_BS_Personnage_Dissolution, qui
 * reprend ses textures et ses réglages, puis la matière part de la tête vers les pieds, même sur un corps couché.
 */
class BESTSLAYER_API FBSDissolveSkin
{
public:
	/** Retient l'os le plus haut de la pose de repos (la tête, jamais une arme levée). */
	void Measure(const USkeletalMeshComponent& Mesh);
	/** Pose les matériaux ; faux si le modèle ou le matériau maître manque (setup_materials.py pas encore passé). */
	bool Wear(USkeletalMeshComponent& Mesh, const FBSDissolveLook& Look, const FLinearColor& Tint);
	/** Un objet porté par le corps part avec lui (trophées d'un Élite) ; à appeler après Wear. */
	void WearAlso(UMeshComponent& Rider, const FBSDissolveLook& Look, const FLinearColor& Tint);
	/** Avancement de 0 (intact) à 1 (disparu). */
	void Set(const USkeletalMeshComponent& Mesh, float Progress);
	bool IsWorn() const { return Skins.Num() > 0; }

	/** Réglages lus une fois pour tout le jeu. */
	static const FBSDissolveLook& SharedLook();
	/** Matériau maître, chargé une fois ; nul si setup_materials.py n'est pas passé. */
	static UMaterialInterface* SharedMaterial();
	/** Point du front de matière qui part (cm). */
	FVector FrontOf(const USkeletalMeshComponent& Mesh, float Progress) const;

private:
	void Cover(UMeshComponent& Mesh, UMaterialInterface& Master, const FBSDissolveLook& Look, const FLinearColor& Tint);

	TArray<TWeakObjectPtr<UMaterialInstanceDynamic>> Skins;
	FName TopBone;
	float FallbackHeightM = 2.f;
};

/** Souffle d'un corps qui se défait : son au départ, puis braises et suie qui naissent le long du front, jusqu'au bout. */
struct BESTSLAYER_API FBSDissolveBreath
{
	void Tick(AActor& Owner, const USkeletalMeshComponent& Body, const FBSDissolveLook& Look, const FLinearColor& Tint, float Progress, const FBSDissolveSkin* Skin = nullptr);

private:
	int32 Sent = 0;
};
