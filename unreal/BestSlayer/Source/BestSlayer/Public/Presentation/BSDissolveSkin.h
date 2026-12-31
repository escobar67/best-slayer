#pragma once

#include "CoreMinimal.h"
#include "Presentation/BSDissolve.h"

class AActor;
class ULightComponent;
class UPrimitiveComponent;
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
	/** Corps couché loin de son point d'attache (pantin) : la ligne que suit le front, des pieds à la tête (cm, monde). */
	void Lie(const FVector& InFeet, const FVector& InHead);
	bool IsLying() const { return bLies; }
	/** D'où part la mesure du front : les pieds. */
	FVector FeetOf(const USkeletalMeshComponent& Mesh) const;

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
	bool bLies = false;
	FVector LieFeet = FVector::ZeroVector, LieHead = FVector::ZeroVector;

	FVector HeadOf(const USkeletalMeshComponent& Mesh) const;
};

/** Tout ce que le corps porte en plus de son maillage : lumières et pièces attachées s'éteignent quand le front les atteint. */
struct BESTSLAYER_API FBSDissolveParts
{
	/** Progress : avancement du corps. Size : taille du corps qui s'en va (1 : entière), pour l'éclat des lumières. */
	void Follow(const AActor& Owner, const USkeletalMeshComponent& Body, const FBSDissolveSkin& Skin, float Progress, float Size = 1.f);

private:
	struct FLit { TWeakObjectPtr<ULightComponent> Light; float Power = 0.f, Height = 0.f; };
	struct FWorn { TWeakObjectPtr<UPrimitiveComponent> Piece; FVector Scale = FVector(1.0, 1.0, 1.0); float Height = 0.f; };
	TArray<FLit> Lights;
	TArray<FWorn> Pieces;
	bool bKnown = false;
};

/** Souffle d'un corps qui se défait : son au départ, puis braises et suie qui naissent le long du front, jusqu'au bout. */
struct BESTSLAYER_API FBSDissolveBreath
{
	void Tick(AActor& Owner, const USkeletalMeshComponent& Body, const FBSDissolveLook& Look, const FLinearColor& Tint, float Progress, const FBSDissolveSkin* Skin = nullptr);

private:
	int32 Sent = 0;
};
