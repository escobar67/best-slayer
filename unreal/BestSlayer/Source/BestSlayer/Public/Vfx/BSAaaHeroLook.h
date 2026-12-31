#pragma once

#include "CoreMinimal.h"
#include "Components/ActorComponent.h"
#include "Materials/MaterialInterface.h"
#include "UObject/StrongObjectPtr.h"
#include "Vfx/BSAaaHero.h"
#include "Vfx/BSBladeHeat.h"
#include "Vfx/BSVfxTypes.h"
#include "BSAaaHeroLook.generated.h"

class ABSEnemyBase;
class APawn;
class UMaterialInstanceDynamic;
class UMeshComponent;
class UPointLightComponent;
class UPostProcessComponent;
class USkeletalMeshComponent;

/**
 * Lisibilité et lumière du héros local, portée par ABSAaaWorld : contour à la couleur du joueur, silhouette à travers ce
 * qui le cache, ennemis rendus translucides quand ils passent devant lui, aura de l'arme et lueurs de sa fiche.
 * Reprise de player_outline.gd, hero_occlusion.gd, weapon_aura.gd et hero_key_light.gd. Présentation seule.
 *
 * Contour et silhouette passent par la profondeur propre (CustomDepth, étiquette `vfx_aaa.json > xray.stencil`) : aucun
 * matériau du héros n'est touché. Un matériau absent (setup_aaa_materials.py) coupe sa partie seulement.
 */
UCLASS()
class BESTSLAYER_API UBSAaaHeroLook : public UActorComponent
{
	GENERATED_BODY()

public:
	UBSAaaHeroLook();

	void Load(const FBSFlatJson& Feedback, const FBSFlatJson& Aaa, TArray<FString>& OutErrors);
	/** Une image. Pawn nul : tout est rendu. View : caméra de jeu ; TanHalf : tangente du demi-champ vertical. */
	void Step(APawn* Pawn, FName HeroId, const FBSAaaView& View, float TanHalf, float Dt);
	/** Un coup vient de partir : l'aura de l'arme sursaute à peine. */
	void Swing(bool bFinisher);
	/** Endroit du monde où brille l'arme du héros (main qui la tient), à défaut devant son buste. */
	FVector WeaponAt(const APawn& Pawn) const;
	/** Frappe au rebond : la lueur de l'arme monte avec la chaleur (0 à 1) et bat quand elle est pleine. */
	void SetWeaponHeat(float Heat) { WeaponHeat = Heat; }
	/** Lame du Fantassin qui chauffe au fil du combo (vfx.json > blade_heat). Calm : danger annoncé tout près, 0 à 1. */
	FBSBladeHeat Blade;
	void SetCalm(float K) { BladeCalm = K; }
	/** Arrêt sur image : la chaleur attend avec le reste, l'éclat du coup n'est pas perdu. */
	void SetFrozen(bool bOn) { bBladeFrozen = bOn; }
	/** Point de la lame du Fantassin, de la garde (0) à la pointe (1) ; sans elle, l'arme. */
	FVector BladeAt(const APawn& Pawn, float Along) const;

protected:
	virtual void EndPlay(const EEndPlayReason::Type EndPlayReason) override;

private:
	UPROPERTY() TObjectPtr<UPostProcessComponent> Lens;
	UPROPERTY() TObjectPtr<UMaterialInstanceDynamic> LensMaterial;
	UPROPERTY() TObjectPtr<UMaterialInterface> FadeMaster;
	UPROPERTY() TObjectPtr<UMaterialInterface> AuraMaster;
	UPROPERTY() TObjectPtr<UMaterialInstanceDynamic> AuraMaterial;
	UPROPERTY() TArray<TObjectPtr<UPointLightComponent>> Lamps;

	/** Un ennemi qui s'efface : ses matériaux d'origine, rendus dès qu'il redevient opaque. */
	struct FVeil
	{
		TWeakObjectPtr<ABSEnemyBase> Enemy;
		TArray<TStrongObjectPtr<UMaterialInterface>> Originals; // retenue : une matière dynamique n'a plus d'autre porteur sous le voile
		TArray<TWeakObjectPtr<UMaterialInstanceDynamic>> Skins;
		float Now = 0.f;
	};

	FBSFlatJson Shared, Fx;
	FBSAaaOcclusion Occlusion;
	FBSAaaHeroLights Lights;
	FBSAaaAura Aura;
	TArray<FVeil> Veils;
	TArray<TWeakObjectPtr<UMeshComponent>> Worn;
	TWeakObjectPtr<APawn> Shown;
	FName ShownId;
	/** Joueur dont le contour porte la couleur ; un invité apprend le sien après son héros. */
	int32 ShownSlot = 0;
	int32 Stencil = 201;
	int32 WornMeshes = 0;
	float WeaponHeat = 0.f;
	float BladeCalm = 0.f;
	bool bBladeFrozen = false;
	/** Lame à la dernière image (cm, monde) ; longueur nulle : pas de lame. */
	FVector BladeGuard = FVector::ZeroVector, BladeAxis = FVector::ZeroVector;
	float BladeCm = 0.f;
	bool bAura = false;
	float RescanIn = 0.f;

	void Dress(APawn& Pawn, FName HeroId);
	void Undress();
	/** Marque les maillages du héros ; ses armes arrivent parfois après lui. */
	void Tag(APawn& Pawn);
	void StepAura(const APawn& Pawn, float Dt);
	void StepLamps(const APawn& Pawn, const FBSAaaView& View);
	static FVector GlowAt(const APawn& Pawn, const FBSAaaGlowLight& Glow);
	void StepVeils(const APawn& Pawn, const FBSAaaView& View, float TanHalf, float Dt);
	void Wear(FVeil& Veil) const;
	static void Restore(FVeil& Veil);
	int32 PlayerSlot() const;
	FLinearColor PlayerColor() const;
};
