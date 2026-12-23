#pragma once

#include "CoreMinimal.h"
#include "Combat/BSHittable.h"
#include "GameFramework/Actor.h"
#include "GameFramework/GameModeBase.h"
#include "Hub/BSHubPractice.h"
#include "UI/Menus/BSMenuHubLayout.h"
#include "BSMenuHubActor.generated.h"

class UCapsuleComponent;
class UMaterialInstanceDynamic;
class UPointLightComponent;
class UProceduralMeshComponent;

DECLARE_MULTICAST_DELEGATE_TwoParams(FBSMenuDummyHit, int32 /*Damage*/, const FString& /*Tag*/);
DECLARE_MULTICAST_DELEGATE_OneParam(FBSMenuDummyPractice, FBSHubPractice::EBeat);

/** Mannequin d'entraînement : encaisse les coups du héros sans mourir et annonce chacun d'eux ; frappe la garde de Brèche. */
UCLASS()
class BESTSLAYER_API ABSMenuHubDummy : public AActor, public IBSHittable
{
	GENERATED_BODY()

public:
	ABSMenuHubDummy();
	virtual void Tick(float DeltaSeconds) override;
	virtual int32 ReceiveHeroHit(const FBSHitPacket& Packet) override;
	FBSMenuDummyHit OnDummyHit;
	/** Élan, onde bloquée, onde passée : pour les consignes à l'écran. */
	FBSMenuDummyPractice OnPractice;
	/** L'onde ne part que pendant l'atelier, comme dans hub.gd > _physics_process. */
	void SetPractice(bool bOn) { bPracticeOn = bOn; }

protected:
	virtual void BeginPlay() override;

private:
	UPROPERTY(VisibleAnywhere) TObjectPtr<UCapsuleComponent> Capsule;
	UPROPERTY(VisibleAnywhere) TObjectPtr<UProceduralMeshComponent> Body;
	/** Balancement au coup (degrés), amorti. */
	float Swing = 0.f;
	float SwingAge = 10.f;
	FVector SwingAxis = FVector::RightVector;
	/** Cabré de l'élan (degrés) et son axe : il se redresse en douceur si l'élan est abandonné. */
	float Lean = 0.f;
	FVector LeanAxis = FVector::RightVector;
	/** Éclat clair du coup reçu, posé par-dessus les matières. */
	UPROPERTY(Transient) TObjectPtr<UMaterialInstanceDynamic> FlashGlow;
	float FlashAge = 10.f;
	float FlashedAt = -10.f;
	bool bCalmFlash = false;
	bool bFlashOn = false;
	FBSHubPractice Practice;
	bool bPracticeOn = false;
	void TickPractice(float DeltaSeconds);
	void TickFlash(float DeltaSeconds);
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
	/** Flammes et braises des vasques et du foyer, redessinées à chaque image. */
	UPROPERTY(VisibleAnywhere) TObjectPtr<UProceduralMeshComponent> Fires;
	TArray<FBSMenuHubFire> Hearths;
	void TickFires();
	UPROPERTY(Transient) TObjectPtr<UMaterialInstanceDynamic> VeilGlow;
	UPROPERTY(Transient) TObjectPtr<ABSMenuHubDummy> Dummy;
	TArray<FFlame> Flames;
	float Clock = 0.f;
};

/**
 * Mode de jeu du hub : le héros jouable, sans vagues ni HUD de combat. Le parvis est posé loin de l'arène de la
 * carte courante, avec sa propre nuit (ABSHubNight). Ouvert par UBSMenuSubsystem (`?game=/Script/BestSlayer.BSMenuHubGameMode`).
 */
UCLASS()
class BESTSLAYER_API ABSMenuHubGameMode : public AGameModeBase
{
	GENERATED_BODY()

public:
	ABSMenuHubGameMode();
	virtual void RestartPlayer(AController* NewPlayer) override;
	virtual void StartPlay() override;
	virtual void InitGame(const FString& MapName, const FString& Options, FString& ErrorMessage) override;
	virtual UClass* GetDefaultPawnClassForController_Implementation(AController* InController) override;

	const FString& GetHeroId() const { return HeroId; }
	/** Vestiaire : le joueur devient ce héros là où il se tient. Faux si le héros est inconnu ou déjà porté. */
	bool WearHero(const FString& Id);

private:
	/** Héros du hub : celui de l'adresse (BSHero), sinon le dernier choisi. */
	FString HeroId = TEXT("fantassin");
	UPROPERTY(Transient) TObjectPtr<ABSMenuHubActor> HubActor;
	ABSMenuHubActor* EnsureHub();
};
