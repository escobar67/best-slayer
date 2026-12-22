#pragma once

#include "CoreMinimal.h"
#include "Combat/BSHittable.h"
#include "GameFramework/Actor.h"
#include "GameFramework/GameModeBase.h"
#include "UI/Menus/BSMenuHubLayout.h"
#include "BSMenuHubActor.generated.h"

class UCapsuleComponent;
class UMaterialInstanceDynamic;
class UPointLightComponent;
class UProceduralMeshComponent;

DECLARE_MULTICAST_DELEGATE_TwoParams(FBSMenuDummyHit, int32 /*Damage*/, const FString& /*Tag*/);

/** Mannequin d'entraînement : encaisse les coups du héros sans mourir et annonce chacun d'eux. */
UCLASS()
class BESTSLAYER_API ABSMenuHubDummy : public AActor, public IBSHittable
{
	GENERATED_BODY()

public:
	ABSMenuHubDummy();
	virtual void Tick(float DeltaSeconds) override;
	virtual int32 ReceiveHeroHit(const FBSHitPacket& Packet) override;
	FBSMenuDummyHit OnDummyHit;

protected:
	virtual void BeginPlay() override;

private:
	UPROPERTY(VisibleAnywhere) TObjectPtr<UCapsuleComponent> Capsule;
	UPROPERTY(VisibleAnywhere) TObjectPtr<UProceduralMeshComponent> Body;
	/** Balancement au coup (degrés), amorti. */
	float Swing = 0.f;
	float SwingAge = 10.f;
	FVector SwingAxis = FVector::RightVector;
};

/** Hub « Parvis des Astres » : décor de BSMenuHubLayout, lumières, collisions et mannequin, posés à l'origine de l'acteur. */
UCLASS()
class BESTSLAYER_API ABSMenuHubActor : public AActor
{
	GENERATED_BODY()

public:
	ABSMenuHubActor();
	virtual void Tick(float DeltaSeconds) override;
	/** Point du hub (m, repère de Godot) → monde (cm). */
	FVector PointToWorld(float X, float Y, float Z) const;
	/** Position au sol d'un point du monde, dans le plan du hub (x, z de Godot, m). */
	FVector2D WorldToPlan(const FVector& World) const;
	/** Départ du héros, face à la Porte de l'Arène. */
	FTransform GetHeroStart() const;
	ABSMenuHubDummy* GetDummy() const { return Dummy; }

	/** Maillage d'une liste de faces : une section par matière. */
	static void BuildMesh(UProceduralMeshComponent* Mesh, const TArray<FBSMenuHubFace>& Faces);

protected:
	virtual void BeginPlay() override;

private:
	struct FFlame
	{
		TWeakObjectPtr<UPointLightComponent> Light;
		float Base = 0.f;
		float Phase = 0.f;
	};
	UPROPERTY(VisibleAnywhere) TObjectPtr<UProceduralMeshComponent> Decor;
	/** Voile de la Porte de l'Arène, qui respire lentement. */
	UPROPERTY(VisibleAnywhere) TObjectPtr<UProceduralMeshComponent> Veil;
	UPROPERTY(Transient) TObjectPtr<UMaterialInstanceDynamic> VeilGlow;
	UPROPERTY(Transient) TObjectPtr<ABSMenuHubDummy> Dummy;
	TArray<FFlame> Flames;
	float Clock = 0.f;
};

/**
 * Mode de jeu du hub : le héros jouable, sans vagues ni HUD de combat. La carte courante sert de ciel, le parvis est posé
 * loin de l'arène. Ouvert par UBSMenuSubsystem (`?game=/Script/BestSlayer.BSMenuHubGameMode`).
 */
UCLASS()
class BESTSLAYER_API ABSMenuHubGameMode : public AGameModeBase
{
	GENERATED_BODY()

public:
	ABSMenuHubGameMode();
	virtual void RestartPlayer(AController* NewPlayer) override;
	virtual void StartPlay() override;

private:
	UPROPERTY(Transient) TObjectPtr<ABSMenuHubActor> HubActor;
	ABSMenuHubActor* EnsureHub();
};
