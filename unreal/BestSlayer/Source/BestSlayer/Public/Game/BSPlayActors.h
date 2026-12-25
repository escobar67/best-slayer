#pragma once

#include "Bosses/BSContremaitre.h"
#include "CoreMinimal.h"
#include "Enemies/BSBestiary.h"
#include "Enemies/BSEnemyProjectile.h"
#include "Enemies/BSEnemySpecials.h"
#include "Enemies/BSEnemyTypes.h"
#include "BSPlayActors.generated.h"

class UBSDangerZoneDecals;
class UBSModelPresenter;
class UMaterialInstanceDynamic;
class UPointLightComponent;
class UStaticMeshComponent;

/*
 * Acteurs de la scène jouable : les ennemis et le boss du gameplay, habillés de leur modèle animé
 * (UBSModelPresenter) et du corps de collision du jeu Godot (presentation.json > models > body).
 * Le gameplay reste celui des classes parentes ; rien ici ne change une règle.
 */

UCLASS()
class BESTSLAYER_API ABSPlayFaucheur : public ABSFaucheur
{
	GENERATED_BODY()
public:
	ABSPlayFaucheur();
	UPROPERTY(VisibleAnywhere, Category = "Best Slayer|Présentation") TObjectPtr<UBSModelPresenter> Model;
};

UCLASS()
class BESTSLAYER_API ABSPlayTireur : public ABSTireur
{
	GENERATED_BODY()
public:
	ABSPlayTireur();
	UPROPERTY(VisibleAnywhere, Category = "Best Slayer|Présentation") TObjectPtr<UBSModelPresenter> Model;
};

UCLASS()
class BESTSLAYER_API ABSPlayTank : public ABSTank
{
	GENERATED_BODY()
public:
	ABSPlayTank();
	UPROPERTY(VisibleAnywhere, Category = "Best Slayer|Présentation") TObjectPtr<UBSModelPresenter> Model;
};

UCLASS()
class BESTSLAYER_API ABSPlayPetard : public ABSPetard
{
	GENERATED_BODY()
public:
	ABSPlayPetard();
	UPROPERTY(VisibleAnywhere, Category = "Best Slayer|Présentation") TObjectPtr<UBSModelPresenter> Model;
};

UCLASS()
class BESTSLAYER_API ABSPlayFissureur : public ABSFissureur
{
	GENERATED_BODY()
public:
	ABSPlayFissureur();
	UPROPERTY(VisibleAnywhere, Category = "Best Slayer|Présentation") TObjectPtr<UBSModelPresenter> Model;
};

UCLASS()
class BESTSLAYER_API ABSPlaySoigneur : public ABSSoigneur
{
	GENERATED_BODY()
public:
	ABSPlaySoigneur();
	UPROPERTY(VisibleAnywhere, Category = "Best Slayer|Présentation") TObjectPtr<UBSModelPresenter> Model;
};

UCLASS()
class BESTSLAYER_API ABSPlayVolant : public ABSVolant
{
	GENERATED_BODY()
public:
	ABSPlayVolant();
	UPROPERTY(VisibleAnywhere, Category = "Best Slayer|Présentation") TObjectPtr<UBSModelPresenter> Model;
};

UCLASS()
class BESTSLAYER_API ABSPlayArpenteur : public ABSArpenteur
{
	GENERATED_BODY()
public:
	ABSPlayArpenteur();
	UPROPERTY(VisibleAnywhere, Category = "Best Slayer|Présentation") TObjectPtr<UBSModelPresenter> Model;
};

UCLASS()
class BESTSLAYER_API ABSPlayBourdon : public ABSBourdon
{
	GENERATED_BODY()
public:
	ABSPlayBourdon();
	UPROPERTY(VisibleAnywhere, Category = "Best Slayer|Présentation") TObjectPtr<UBSModelPresenter> Model;
};

UCLASS()
class BESTSLAYER_API ABSPlayGlaneur : public ABSGlaneur
{
	GENERATED_BODY()
public:
	ABSPlayGlaneur();
	UPROPERTY(VisibleAnywhere, Category = "Best Slayer|Présentation") TObjectPtr<UBSModelPresenter> Model;
};

UCLASS()
class BESTSLAYER_API ABSPlayContremaitre : public ABSContremaitre
{
	GENERATED_BODY()
public:
	ABSPlayContremaitre();
	UPROPERTY(VisibleAnywhere, Category = "Best Slayer|Présentation") TObjectPtr<UBSModelPresenter> Model;
	UPROPERTY(VisibleAnywhere, Category = "Best Slayer|Présentation") TObjectPtr<UBSDangerZoneDecals> ZoneDecals;
};

/**
 * Orbe du Tireur visible : sphère d'énergie vert acide à cœur clair et sa lumière (feedback.json > enemy_orb),
 * or une fois renvoyée. Matériau M_Orb (unreal/tools/setup_play_materials.py ; paramètres Color, Intensity).
 */
UCLASS()
class BESTSLAYER_API ABSPlayOrb : public ABSEnemyProjectile
{
	GENERATED_BODY()
public:
	ABSPlayOrb();
	virtual void Tick(float DeltaSeconds) override;

protected:
	virtual void BeginPlay() override;

	UPROPERTY(VisibleAnywhere, Category = "Best Slayer|Orbe") TObjectPtr<UStaticMeshComponent> Body;
	UPROPERTY(VisibleAnywhere, Category = "Best Slayer|Orbe") TObjectPtr<UStaticMeshComponent> Core;
	UPROPERTY(VisibleAnywhere, Category = "Best Slayer|Orbe") TObjectPtr<UPointLightComponent> Glow;

private:
	UPROPERTY(Transient) TObjectPtr<UMaterialInstanceDynamic> BodyMaterial;
	UPROPERTY(Transient) TObjectPtr<UMaterialInstanceDynamic> CoreMaterial;
	FLinearColor BodyColor = FLinearColor(0.06f, 0.87f, 0.02f);
	FLinearColor CoreColor = FLinearColor(0.58f, 1.f, 0.39f);
	FLinearColor ReflectColor = FLinearColor(1.f, 0.69f, 0.07f);
	bool bShownReflected = false;
	void Paint(const FLinearColor& BodyC, const FLinearColor& CoreC);
};
